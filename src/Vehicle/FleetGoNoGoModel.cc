#include "FleetGoNoGoModel.h"

#include <algorithm>
#include <cmath>

#include <QtCore/QHash>
#include <QtCore/QMap>
#include <QtCore/QTimer>
#include <QtCore/QVariantMap>

#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FactGroup.h"
#include "FleetDuplicateIdDetector.h"
#include "FleetGeoController.h"
#include "FleetParameterProfiles.h"
#include "GeoFenceManager.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QGCLoggingCategory.h"
#include "QGCMAVLink.h"
#include "QmlObjectListModel.h"
#include "RallyPointManager.h"
#include "Vehicle.h"
#include "VehicleGPSFactGroup.h"
#include "VehicleLinkManager.h"
#include "VehicleReadiness.h"
#include "VehicleSbc.h"

QGC_LOGGING_CATEGORY(FleetGoNoGoLog, "Vehicle.FleetGoNoGoModel")

namespace {

using CheckState = FleetGoNoGoModel::CheckState;

constexpr double kRallyMatchToleranceM = 0.5;

QVariantMap makeCheck(const QString& key, CheckState state, const QString& text, const QString& detail = QString())
{
    return {
        {QStringLiteral("key"), key},
        {QStringLiteral("state"), static_cast<int>(state)},
        {QStringLiteral("text"), text},
        {QStringLiteral("detail"), detail},
    };
}

QVariantMap unknownCheck(const QString& key)
{
    return makeCheck(key, CheckState::Unknown, QStringLiteral("—"));
}

double goNoGoFactValue(const FactGroup* group, const QString& name)
{
    const Fact* const fact = group ? group->getFact(name) : nullptr;
    if (!fact) {
        return std::nan("");
    }

    bool ok = false;
    const double value = fact->rawValue().toDouble(&ok);
    return ok ? value : std::nan("");
}

/// The value held by the most vehicles; empty when two or more values tie for the most
QString commonValue(const QStringList& values)
{
    QHash<QString, int> counts;
    for (const QString& value : values) {
        counts[value]++;
    }

    int best = 0;
    int bestCount = 0;
    QString bestValue;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
        if (it.value() > best) {
            best = it.value();
            bestValue = it.key();
            bestCount = 1;
        } else if (it.value() == best) {
            bestCount++;
        }
    }
    return (bestCount == 1) ? bestValue : QString();
}

QString firmwareVersionText(const Vehicle* vehicle)
{
    if (vehicle->firmwareMajorVersion() < 0) {
        return QStringLiteral("—");
    }
    return QStringLiteral("%1.%2.%3")
        .arg(vehicle->firmwareMajorVersion())
        .arg(vehicle->firmwareMinorVersion())
        .arg(vehicle->firmwarePatchVersion());
}

}  // namespace

FleetGoNoGoModel::FleetGoNoGoModel(QObject* parent)
    : QAbstractListModel(parent)
    , _timer(new QTimer(this))
{
    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    (void) connect(manager, &MultiVehicleManager::vehicleAdded, this, &FleetGoNoGoModel::_rebuild);
    (void) connect(manager, &MultiVehicleManager::vehicleRemoved, this, &FleetGoNoGoModel::_rebuild);
    (void) connect(BeSwarmFleetSettings::instance(), &BeSwarmFleetSettings::thresholdsChanged, this,
                   &FleetGoNoGoModel::refresh);

    _timer->setInterval(kRefreshIntervalMs);
    (void) connect(_timer, &QTimer::timeout, this, &FleetGoNoGoModel::refresh);

    _rebuild();
}

int FleetGoNoGoModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }

    return static_cast<int>(_rows.size());
}

QVariant FleetGoNoGoModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || (index.row() < 0) || (index.row() >= _rows.size())) {
        return {};
    }

    const Row& row = _rows.at(index.row());
    switch (role) {
        case VehicleIdRole:
            return row.vehicleId;
        case ColorRole:
            return BeSwarmFleetSettings::instance()->vehicleColor(row.vehicleId);
        case ResultRole:
            return static_cast<int>(row.result);
        case ChecksRole:
            return row.checks;
        default:
            return {};
    }
}

QHash<int, QByteArray> FleetGoNoGoModel::roleNames() const
{
    return {
        {VehicleIdRole, "vehicleId"},
        {ColorRole, "color"},
        {ResultRole, "result"},
        {ChecksRole, "checks"},
    };
}

QStringList FleetGoNoGoModel::checkKeys() const
{
    return {
        QStringLiteral("link"), QStringLiteral("id"),      QStringLiteral("firmware"), QStringLiteral("sbc"),
        QStringLiteral("gps"),  QStringLiteral("battery"), QStringLiteral("sensors"),  QStringLiteral("arming"),
        QStringLiteral("home"), QStringLiteral("params"),  QStringLiteral("fence"),    QStringLiteral("rally"),
    };
}

void FleetGoNoGoModel::setActive(bool active)
{
    if (_active == active) {
        return;
    }

    _active = active;
    if (_active) {
        refresh();
        _timer->start();
    } else {
        _timer->stop();
    }
    emit activeChanged();
}

void FleetGoNoGoModel::_rebuild()
{
    beginResetModel();
    _rows.clear();

    QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        const Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle) {
            Row row;
            row.vehicleId = static_cast<int>(vehicle->id());
            _rows.append(row);
        }
    }
    endResetModel();

    refresh();
}

void FleetGoNoGoModel::refresh()
{
    MultiVehicleManager* const manager = MultiVehicleManager::instance();

    QList<Vehicle*> fleet;
    QmlObjectListModel* const vehicles = manager->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle) {
            fleet.append(vehicle);
        }
    }

    // Rows follow the manager's order; a refresh before the reset slot ran must not show a stale row
    bool sameFleet = (fleet.size() == _rows.size());
    for (qsizetype i = 0; sameFleet && (i < fleet.size()); i++) {
        sameFleet = (static_cast<int>(fleet.at(i)->id()) == _rows.at(i).vehicleId);
    }
    if (!sameFleet) {
        _rebuild();
        return;
    }

    QStringList firmwareLabels;
    QStringList sbcVersions;
    QList<int> sortedIds;
    for (const Vehicle* const vehicle : std::as_const(fleet)) {
        firmwareLabels.append(vehicle->firmwareLabel());
        const VehicleSbc* const sbc = vehicle->sbc();
        if (sbc && !sbc->softwareVersion().isEmpty()) {
            sbcVersions.append(sbc->softwareVersion());
        }
        sortedIds.append(static_cast<int>(vehicle->id()));
    }
    std::sort(sortedIds.begin(), sortedIds.end());

    const QString commonFirmware = commonValue(firmwareLabels);
    const QString commonSbcVersion = commonValue(sbcVersions);

    int go = 0;
    int check = 0;
    int noGo = 0;
    int inFlight = 0;
    for (qsizetype i = 0; i < fleet.size(); i++) {
        Row& row = _rows[i];
        row.checks =
            _evaluate(fleet.at(i), commonFirmware, firmwareLabels.count(commonFirmware) < firmwareLabels.size(),
                      commonSbcVersion, static_cast<int>(sortedIds.indexOf(row.vehicleId)) + 1, &row.result);
        switch (row.result) {
            case Result::Go:
                go++;
                break;
            case Result::Check:
                check++;
                break;
            case Result::NoGo:
                noGo++;
                break;
            case Result::InFlight:
                inFlight++;
                break;
        }
    }

    _goCount = go;
    _checkCount = check;
    _noGoCount = noGo;
    _inFlightCount = inFlight;
    if (fleet.isEmpty()) {
        _fleetResult = Result::Check;
    } else if (noGo > 0) {
        _fleetResult = Result::NoGo;
    } else if (check > 0) {
        _fleetResult = Result::Check;
    } else if (go > 0) {
        _fleetResult = Result::Go;
    } else {
        _fleetResult = Result::InFlight;
    }
    _updated = QDateTime::currentDateTime();

    if (!_rows.isEmpty()) {
        emit dataChanged(index(0), index(static_cast<int>(_rows.size()) - 1));
    }
    emit resultsChanged();
}

QVariantList FleetGoNoGoModel::_evaluate(Vehicle* vehicle, const QString& commonFirmware, bool fleetMixed,
                                         const QString& commonSbcVersion, int slot, Result* result) const
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const int sysId = static_cast<int>(vehicle->id());
    QMap<QString, QVariantMap> checks;

    // link
    const bool commLost = vehicle->vehicleLinkManager()->communicationLost();
    const double loss = vehicle->mavlinkLossPercent();
    if (commLost) {
        checks.insert(QStringLiteral("link"),
                      makeCheck(QStringLiteral("link"), CheckState::Fail, tr("lost"), tr("Communication lost")));
    } else {
        const QString text = QStringLiteral("%1%").arg(qRound(loss));
        const QString detail = tr("Message loss %1%").arg(loss, 0, 'f', 1);
        if (loss >= settings->linkLossFailPct()) {
            checks.insert(QStringLiteral("link"), makeCheck(QStringLiteral("link"), CheckState::Fail, text, detail));
        } else if (loss >= settings->linkLossWarnPct()) {
            checks.insert(QStringLiteral("link"), makeCheck(QStringLiteral("link"), CheckState::Warn, text, detail));
        } else {
            checks.insert(QStringLiteral("link"), makeCheck(QStringLiteral("link"), CheckState::Ok, text, detail));
        }
    }

    const QStringList keys = checkKeys();
    if (commLost) {
        for (const QString& key : keys) {
            if (!checks.contains(key)) {
                checks.insert(key, unknownCheck(key));
            }
        }
        *result = vehicle->armed() ? Result::InFlight : Result::NoGo;
        QVariantList list;
        for (const QString& key : keys) {
            list.append(checks.value(key));
        }
        return list;
    }

    // id
    if (MultiVehicleManager::instance()->duplicateDetector()->isDuplicate(sysId)) {
        checks.insert(QStringLiteral("id"), makeCheck(QStringLiteral("id"), CheckState::Fail, tr("duplicate"),
                                                      tr("Another vehicle uses MAV_SYSID %1").arg(sysId)));
    } else {
        checks.insert(QStringLiteral("id"), makeCheck(QStringLiteral("id"), CheckState::Ok, tr("unique")));
    }

    // firmware
    const QString label = vehicle->firmwareLabel();
    const QString version = firmwareVersionText(vehicle);
    if (!vehicle->fleetFirmwareSupported()) {
        checks.insert(QStringLiteral("firmware"), makeCheck(QStringLiteral("firmware"), CheckState::Fail, version,
                                                            tr("%1 is not supported by the fleet tools").arg(label)));
    } else if (fleetMixed && (label != commonFirmware)) {
        checks.insert(QStringLiteral("firmware"), makeCheck(QStringLiteral("firmware"), CheckState::Warn, version,
                                                            tr("%1 differs from the rest of the fleet").arg(label)));
    } else {
        checks.insert(QStringLiteral("firmware"),
                      makeCheck(QStringLiteral("firmware"), CheckState::Ok, version, label));
    }

    // sbc
    const VehicleSbc* const sbc = vehicle->sbc();
    if (!sbc) {
        checks.insert(QStringLiteral("sbc"), makeCheck(QStringLiteral("sbc"), CheckState::Warn, tr("no SBC")));
    } else {
        switch (sbc->state()) {
            case VehicleSbc::State::Lost:
                checks.insert(QStringLiteral("sbc"), makeCheck(QStringLiteral("sbc"), CheckState::Fail, tr("SBC lost"),
                                                               tr("The SBC stopped sending its heartbeat")));
                break;
            case VehicleSbc::State::Error:
                checks.insert(QStringLiteral("sbc"),
                              makeCheck(QStringLiteral("sbc"), CheckState::Fail, tr("error"), sbc->lastMessage()));
                break;
            case VehicleSbc::State::None:
                checks.insert(QStringLiteral("sbc"), makeCheck(QStringLiteral("sbc"), CheckState::Warn, tr("no SBC"),
                                                               tr("No heartbeat from the onboard SBC")));
                break;
            default: {
                const QString text = (sbc->state() == VehicleSbc::State::Running) ? tr("running") : tr("idle");
                const bool hot =
                    !std::isnan(sbc->cpuTemperatureC()) && (sbc->cpuTemperatureC() >= settings->sbcTemperatureWarnC());
                const bool otherVersion = !commonSbcVersion.isEmpty() && !sbc->softwareVersion().isEmpty() &&
                                          (sbc->softwareVersion() != commonSbcVersion);
                if (hot) {
                    checks.insert(QStringLiteral("sbc"), makeCheck(QStringLiteral("sbc"), CheckState::Warn,
                                                                   tr("%1 °C").arg(qRound(sbc->cpuTemperatureC())),
                                                                   tr("SBC temperature is high")));
                } else if (otherVersion) {
                    checks.insert(QStringLiteral("sbc"),
                                  makeCheck(QStringLiteral("sbc"), CheckState::Warn, sbc->softwareVersion(),
                                            tr("SBC software differs from the rest of the fleet")));
                } else {
                    checks.insert(QStringLiteral("sbc"),
                                  makeCheck(QStringLiteral("sbc"), CheckState::Ok, text, sbc->softwareVersion()));
                }
                break;
            }
        }
    }

    // gps
    {
        const FactGroup* const gps = vehicle->gpsFactGroup();
        const double lock = goNoGoFactValue(gps, QStringLiteral("lock"));
        const double count = goNoGoFactValue(gps, QStringLiteral("count"));
        const double hdop = goNoGoFactValue(gps, QStringLiteral("hdop"));
        const QString detail = tr("Fix type %1, %2 satellites, HDOP %3")
                                   .arg(std::isnan(lock) ? 0 : static_cast<int>(lock))
                                   .arg(std::isnan(count) ? 0 : static_cast<int>(count))
                                   .arg(std::isnan(hdop) ? QStringLiteral("—") : QString::number(hdop, 'f', 1));
        const int satellites = std::isnan(count) ? 0 : static_cast<int>(count);
        const QString text = tr("%1 sats").arg(satellites);
        if (std::isnan(lock) || (lock < 3) || (satellites < settings->warnSatellites()) ||
            (!std::isnan(hdop) && (hdop > settings->failHdop()))) {
            checks.insert(QStringLiteral("gps"), makeCheck(QStringLiteral("gps"), CheckState::Fail, text, detail));
        } else if ((satellites < settings->minSatellites()) || (!std::isnan(hdop) && (hdop > settings->maxHdop()))) {
            checks.insert(QStringLiteral("gps"), makeCheck(QStringLiteral("gps"), CheckState::Warn, text, detail));
        } else {
            checks.insert(QStringLiteral("gps"), makeCheck(QStringLiteral("gps"), CheckState::Ok, text, detail));
        }
    }

    // battery
    {
        const FactGroup* battery = nullptr;
        QmlObjectListModel* const batteries = vehicle->batteries();
        if (batteries && (batteries->count() > 0)) {
            battery = qobject_cast<FactGroup*>(batteries->get(0));
        }
        const double percent = goNoGoFactValue(battery, QStringLiteral("percentRemaining"));
        const double chargeState = goNoGoFactValue(battery, QStringLiteral("chargeState"));
        if (std::isnan(percent)) {
            checks.insert(QStringLiteral("battery"), unknownCheck(QStringLiteral("battery")));
        } else {
            const QString text = QStringLiteral("%1%").arg(qRound(percent));
            if ((percent < settings->batteryFailPct()) ||
                (!std::isnan(chargeState) && (chargeState >= static_cast<double>(MAV_BATTERY_CHARGE_STATE_CRITICAL)))) {
                checks.insert(QStringLiteral("battery"),
                              makeCheck(QStringLiteral("battery"), CheckState::Fail, text, tr("Battery is too low")));
            } else if (percent < settings->batteryWarnPct()) {
                checks.insert(QStringLiteral("battery"),
                              makeCheck(QStringLiteral("battery"), CheckState::Warn, text, tr("Battery is not full")));
            } else {
                checks.insert(QStringLiteral("battery"), makeCheck(QStringLiteral("battery"), CheckState::Ok, text));
            }
        }
    }

    // sensors
    {
        const uint32_t ignored = MAV_SYS_STATUS_PREARM_CHECK;
        const uint32_t unhealthy = static_cast<uint32_t>(vehicle->sensorsPresentBits()) &
                                   static_cast<uint32_t>(vehicle->sensorsEnabledBits()) &
                                   ~static_cast<uint32_t>(vehicle->sensorsHealthBits()) & ~ignored;
        if (unhealthy != 0) {
            QStringList names;
            for (int bit = 0; bit < 32; bit++) {
                const uint32_t mask = 1u << bit;
                if (unhealthy & mask) {
                    names.append(QGCMAVLink::mavSysStatusSensorToString(static_cast<MAV_SYS_STATUS_SENSOR>(mask)));
                }
            }
            checks.insert(QStringLiteral("sensors"),
                          makeCheck(QStringLiteral("sensors"), CheckState::Fail, tr("%1 unhealthy").arg(names.size()),
                                    names.join(QStringLiteral(", "))));
        } else {
            checks.insert(QStringLiteral("sensors"), makeCheck(QStringLiteral("sensors"), CheckState::Ok, tr("OK")));
        }
    }

    // arming
    switch (vehicle->readiness()->status()) {
        case VehicleReadiness::Status::NotReady:
            checks.insert(QStringLiteral("arming"),
                          makeCheck(QStringLiteral("arming"), CheckState::Fail, tr("not ready"),
                                    vehicle->prearmReasons().join(QStringLiteral("; "))));
            break;
        case VehicleReadiness::Status::Ready:
            checks.insert(QStringLiteral("arming"), makeCheck(QStringLiteral("arming"), CheckState::Ok, tr("ready")));
            break;
        default:
            checks.insert(QStringLiteral("arming"), unknownCheck(QStringLiteral("arming")));
            break;
    }

    // home
    if (vehicle->homePosition().isValid()) {
        checks.insert(QStringLiteral("home"), makeCheck(QStringLiteral("home"), CheckState::Ok, tr("set")));
    } else {
        checks.insert(QStringLiteral("home"), makeCheck(QStringLiteral("home"), CheckState::Fail, tr("no home"),
                                                        tr("Home position is not set")));
    }

    // params
    {
        const QString profile = settings->currentProfile();
        if (profile.isEmpty()) {
            checks.insert(QStringLiteral("params"),
                          makeCheck(QStringLiteral("params"), CheckState::Ok, tr("no profile")));
        } else {
            const int differences = FleetParameterProfiles::instance()->differenceCount(profile, vehicle);
            if (differences > 0) {
                checks.insert(QStringLiteral("params"),
                              makeCheck(QStringLiteral("params"), CheckState::Warn, tr("%1 differ").arg(differences),
                                        tr("%1 parameters differ from profile \"%2\"").arg(differences).arg(profile)));
            } else {
                checks.insert(QStringLiteral("params"),
                              makeCheck(QStringLiteral("params"), CheckState::Ok, tr("= profile"), profile));
            }
        }
    }

    // fence
    {
        QStringList problems;
        ParameterManager* const parameters = vehicle->parameterManager();
        const bool enabled =
            parameters &&
            parameters->parameterExists(ParameterManager::defaultComponentId, QStringLiteral("FENCE_ENABLE")) &&
            (parameters->getParameter(ParameterManager::defaultComponentId, QStringLiteral("FENCE_ENABLE"))
                 ->rawValue()
                 .toInt() == 1);
        if (!enabled) {
            problems.append(tr("Fence is not enabled"));
        }
        GeoFenceManager* const fence = vehicle->geoFenceManager();
        if (!fence || (fence->polygons().isEmpty() && fence->circles().isEmpty())) {
            problems.append(tr("No fence on the vehicle"));
        }
        if (FleetGeoController::fenceSentState(sysId) == 0) {
            problems.append(tr("The last fence sent failed"));
        }
        if (problems.isEmpty()) {
            checks.insert(QStringLiteral("fence"), makeCheck(QStringLiteral("fence"), CheckState::Ok, tr("on")));
        } else {
            checks.insert(QStringLiteral("fence"), makeCheck(QStringLiteral("fence"), CheckState::Warn, tr("check"),
                                                             problems.join(QStringLiteral("; "))));
        }
    }

    // rally
    {
        const QGeoCoordinate expected = FleetGeoController::expectedRallySlot(sysId);
        if (!expected.isValid()) {
            checks.insert(QStringLiteral("rally"), makeCheck(QStringLiteral("rally"), CheckState::Ok, tr("not used")));
        } else {
            const RallyPointManager* const rally = vehicle->rallyPointManager();
            const QList<RallyPointData> points = rally ? rally->points() : QList<RallyPointData>();
            const bool matches =
                (points.size() == 1) && (points.first().coordinate.distanceTo(expected) <= kRallyMatchToleranceM);
            if (matches) {
                checks.insert(QStringLiteral("rally"),
                              makeCheck(QStringLiteral("rally"), CheckState::Ok, tr("slot %1").arg(slot)));
            } else {
                checks.insert(QStringLiteral("rally"),
                              makeCheck(QStringLiteral("rally"), CheckState::Warn, tr("slot %1").arg(slot),
                                        tr("The rally point on the vehicle is not the one sent")));
            }
        }
    }

    bool anyFail = false;
    bool anyWarnOrUnknown = false;
    QVariantList list;
    for (const QString& key : keys) {
        const QVariantMap entry = checks.value(key);
        const CheckState state = static_cast<CheckState>(entry.value(QStringLiteral("state")).toInt());
        anyFail = anyFail || (state == CheckState::Fail);
        anyWarnOrUnknown = anyWarnOrUnknown || (state == CheckState::Warn) || (state == CheckState::Unknown);
        list.append(entry);
    }

    if (vehicle->armed()) {
        *result = Result::InFlight;
    } else if (anyFail) {
        *result = Result::NoGo;
    } else if (anyWarnOrUnknown) {
        *result = Result::Check;
    } else {
        *result = Result::Go;
    }
    return list;
}
