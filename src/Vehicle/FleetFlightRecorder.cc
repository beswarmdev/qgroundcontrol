#include "FleetFlightRecorder.h"

#include <algorithm>

#include <QtCore/QCoreApplication>
#include <QtCore/QDate>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QSaveFile>
#include <QtCore/QTextStream>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtQml/QJSEngine>

#include "AppSettings.h"
#include "Fact.h"
#include "FactGroup.h"
#include "FirmwarePlugin.h"
#include "FleetFlightLog.h"
#include "FleetOperatorLog.h"
#include "FleetProximityMonitor.h"
#include "MissionManager.h"
#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

QGC_LOGGING_CATEGORY(FleetFlightRecorderLog, "Vehicle.FleetFlightRecorder")

namespace {

const QString kFlightRecorderPrefix = QStringLiteral("fleet-flight-");

qint64 flightRecorderNow()
{
    return QDateTime::currentMSecsSinceEpoch();
}

double flightRecorderFact(const FactGroup* group, const QString& name)
{
    const Fact* const fact = group ? group->getFact(name) : nullptr;
    return fact ? fact->rawValue().toDouble() : qQNaN();
}

/// Fields of one operator log line: ';' between fields, '"' around a field that holds one of them
QStringList flightRecorderOperatorFields(const QString& line)
{
    QStringList fields;
    QString field;
    bool quoted = false;
    for (qsizetype i = 0; i < line.size(); i++) {
        const QChar c = line.at(i);
        if (quoted) {
            if (c != QLatin1Char('"')) {
                field += c;
            } else if (((i + 1) < line.size()) && (line.at(i + 1) == QLatin1Char('"'))) {
                field += c;
                i++;
            } else {
                quoted = false;
            }
        } else if (c == QLatin1Char('"')) {
            quoted = true;
        } else if (c == QLatin1Char(';')) {
            fields.append(field);
            field.clear();
        } else {
            field += c;
        }
    }
    fields.append(field);
    return fields;
}

}  // namespace

FleetFlightRecorder::FleetFlightRecorder(QObject* parent)
    : QObject(parent)
    , _sampleTimer(new QTimer(this))
    , _graceTimer(new QTimer(this))
{
    _sampleTimer->setInterval(kSampleIntervalMs);
    (void) connect(_sampleTimer, &QTimer::timeout, this, &FleetFlightRecorder::_sample);
    _graceTimer->setSingleShot(true);
    (void) connect(_graceTimer, &QTimer::timeout, this, &FleetFlightRecorder::_endIfOver);

    FleetProximityMonitor* const monitor = FleetProximityMonitor::instance();
    (void) connect(monitor, &FleetProximityMonitor::pairEntered, this,
                   [this](int vehicleA, int vehicleB, double distance) {
                       if (_log) {
                           _log->proximity(vehicleA, vehicleB, flightRecorderNow(), distance);
                       }
                   });
    // A pair can come closer during the alert than when it entered it
    (void) connect(monitor, &FleetProximityMonitor::pairLeft, this,
                   [this](int vehicleA, int vehicleB, double closestDistance) {
                       if (_log) {
                           _log->closestApproach(vehicleA, vehicleB, flightRecorderNow(), closestDistance);
                       }
                   });

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    (void) connect(manager, &MultiVehicleManager::vehicleAdded, this, &FleetFlightRecorder::_connectVehicle);
    (void) connect(manager, &MultiVehicleManager::vehicleRemoved, this, [this](Vehicle* vehicle) {
        // A vehicle whose links closed counts as lost, as when its link goes
        if (_log && vehicle) {
            _log->vehicleCommLost(static_cast<int>(vehicle->id()), flightRecorderNow());
            _endIfOver();
        }
    });

    const QmlObjectListModel* const vehicles = manager->vehicles();
    for (int i = 0; vehicles && (i < vehicles->count()); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        _connectVehicle(vehicle);
        if (vehicle && vehicle->armed()) {
            _armedChanged(vehicle, true);
        }
    }

    QCoreApplication* const app = QCoreApplication::instance();
    if (app) {
        (void) connect(app, &QCoreApplication::aboutToQuit, this, &FleetFlightRecorder::saveIncompleteFlight);
    }
}

FleetFlightRecorder::~FleetFlightRecorder()
{
    // Normally saved by saveIncompleteFlight() before the links close; here only the log and the folder kept at the
    // start are safe to use
    if (_log) {
        (void) _write(_log->toJson(true));
    }
}

FleetFlightRecorder* FleetFlightRecorder::instance()
{
    static FleetFlightRecorder* const recorder = new FleetFlightRecorder(QCoreApplication::instance());
    return recorder;
}

FleetFlightRecorder* FleetFlightRecorder::create(QQmlEngine*, QJSEngine*)
{
    FleetFlightRecorder* const recorder = instance();
    QJSEngine::setObjectOwnership(recorder, QJSEngine::CppOwnership);
    return recorder;
}

bool FleetFlightRecorder::flightActive() const
{
    return static_cast<bool>(_log);
}

QStringList FleetFlightRecorder::savedFlights() const
{
    // The names carry the start time, so the newest comes last in name order
    QStringList names =
        QDir(folder()).entryList({kFlightRecorderPrefix + QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    std::reverse(names.begin(), names.end());
    return names;
}

QString FleetFlightRecorder::folder() const
{
    const QString savePath = SettingsManager::instance()->appSettings()->savePath()->rawValueString();
    return QDir(savePath).filePath(QStringLiteral("BeSwarm/FleetFlights"));
}

QJsonObject FleetFlightRecorder::_readFlight(const QString& fileName) const
{
    // Only a file of the flights folder, never a path
    if (fileName.isEmpty() || (QFileInfo(fileName).fileName() != fileName)) {
        return {};
    }

    QFile file(QDir(folder()).filePath(fileName));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &error);
    if ((error.error != QJsonParseError::NoError) || !document.isObject()) {
        qCWarning(FleetFlightRecorderLog) << "cannot read" << fileName << error.errorString();
        return {};
    }
    return document.object();
}

QVariantMap FleetFlightRecorder::loadFlight(const QString& fileName) const
{
    return _readFlight(fileName).toVariantMap();
}

bool FleetFlightRecorder::exportCsv(const QString& fileName, const QString& path) const
{
    const QJsonObject flight = _readFlight(fileName);
    if (flight.isEmpty()) {
        return false;
    }

    const QString target = path.startsWith(QStringLiteral("file:")) ? QUrl(path).toLocalFile() : path;
    QFile file(target);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        qCWarning(FleetFlightRecorderLog) << "cannot write" << target << file.errorString();
        return false;
    }
    return file.write(FleetFlightLog::csv(flight).toUtf8()) >= 0;
}

void FleetFlightRecorder::saveIncompleteFlight()
{
    // Closing the links next removes every vehicle, which must not end the flight as if they were all lost
    _stopped = true;
    if (_log) {
        _endFlight(true);
    }
}

void FleetFlightRecorder::_connectVehicle(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    const int id = static_cast<int>(vehicle->id());
    (void) connect(vehicle, &Vehicle::armedChanged, this,
                   [this, vehicle](bool armed) { _armedChanged(vehicle, armed); });
    (void) connect(vehicle, &Vehicle::flightModeChanged, this, [this, id](const QString& mode) {
        if (_log) {
            _log->vehicleMode(id, flightRecorderNow(), mode);
        }
    });
    (void) connect(vehicle->vehicleLinkManager(), &VehicleLinkManager::communicationLostChanged, this,
                   [this, vehicle](bool lost) { _communicationLostChanged(vehicle, lost); });
    (void) connect(vehicle, &Vehicle::textMessageReceived, this,
                   [this, id](quint32, int, int severity, const QString& text, const QString&) {
                       if (_log) {
                           _log->vehicleWarning(id, flightRecorderNow(), severity, text);
                       }
                   });
}

void FleetFlightRecorder::_startFlight(Vehicle* vehicle, qint64 ms)
{
    if (_stopped) {
        return;
    }

    if (!_log) {
        _log = std::make_unique<FleetFlightLog>();
        _flightStartMs = ms;
        _flightFolder = folder();
        _sampleTimer->start();
        qCDebug(FleetFlightRecorderLog) << "fleet flight started by vehicle" << vehicle->id();
        emit flightActiveChanged();
    }

    const int id = static_cast<int>(vehicle->id());
    _log->vehicleMode(id, ms, vehicle->flightMode());
    _log->vehicleArmed(id, ms);
    // The state at arming: battery at the start and the vehicles around it
    _sample();
}

void FleetFlightRecorder::_armedChanged(Vehicle* vehicle, bool armed)
{
    const qint64 now = flightRecorderNow();
    if (armed) {
        // A flight starts when a vehicle with a link arms
        if (_log || !vehicle->vehicleLinkManager()->communicationLost()) {
            _startFlight(vehicle, now);
        }
        return;
    }

    if (_log) {
        // The heartbeat that disarms a vehicle in the air still reports it underway
        _log->vehicleDisarmed(static_cast<int>(vehicle->id()), now, !vehicle->underway());
        _endIfOver();
    }
}

void FleetFlightRecorder::_communicationLostChanged(Vehicle* vehicle, bool lost)
{
    const qint64 now = flightRecorderNow();
    const int id = static_cast<int>(vehicle->id());
    if (!_log) {
        // Back armed after the flight it belonged to was over: a new flight
        if (!lost && vehicle->armed()) {
            _startFlight(vehicle, now);
        }
        return;
    }

    if (lost) {
        _log->vehicleCommLost(id, now);
        _endIfOver();
    } else {
        _log->vehicleCommRegained(id, now);
    }
}

void FleetFlightRecorder::_endIfOver()
{
    if (!_log) {
        return;
    }

    const qint64 now = flightRecorderNow();
    if (_log->over(now)) {
        _endFlight(false);
    } else if (!_log->active()) {
        // Only armed vehicles without a link are left: they may still be flying, and their link may come back
        _graceTimer->start(static_cast<int>(qMax<qint64>(0, _log->graceEndMs() - now)));
    }
}

void FleetFlightRecorder::_endFlight(bool incomplete)
{
    if (!_log) {
        return;
    }

    _sampleTimer->stop();
    _graceTimer->stop();
    _addOperatorCommands(_flightStartMs, flightRecorderNow());
    const QJsonObject flight = _log->toJson(incomplete);
    _log.reset();
    const QString fileName = _write(flight);
    qCDebug(FleetFlightRecorderLog) << "fleet flight saved:" << fileName << "incomplete:" << incomplete;

    emit flightActiveChanged();
    if (!fileName.isEmpty()) {
        emit savedFlightsChanged();
    }
    if (!incomplete) {
        QVariantMap totals = flight.value(QStringLiteral("totals")).toObject().toVariantMap();
        totals.insert(QStringLiteral("durationSec"), flight.value(QStringLiteral("durationSec")).toInteger());
        emit flightEnded(fileName, totals);
    }
}

void FleetFlightRecorder::_sample()
{
    if (!_log) {
        return;
    }

    const qint64 now = flightRecorderNow();
    const QVariantMap nearest = FleetProximityMonitor::instance()->nearest();
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; vehicles && (i < vehicles->count()); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (!vehicle || !vehicle->armed() || vehicle->vehicleLinkManager()->communicationLost()) {
            continue;
        }

        const int id = static_cast<int>(vehicle->id());
        const QVariantMap closest = nearest.value(QString::number(id)).toMap();
        if (!closest.isEmpty()) {
            const int otherId = closest.value(QStringLiteral("vehicleId")).toInt();
            const Vehicle* const other = MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(otherId));
            // As for the alert, one of the two must fly: the spacing of parked vehicles is no approach
            if (vehicle->underway() || (other && other->underway())) {
                _log->closestApproach(id, otherId, now, closest.value(QStringLiteral("distance")).toDouble());
            }
        }

        FleetFlightLog::VehicleSample sample;
        sample.coordinate = vehicle->coordinate();
        sample.altitudeRelative = flightRecorderFact(vehicle->vehicleFactGroup(), QStringLiteral("altitudeRelative"));
        sample.distanceToHome = flightRecorderFact(vehicle->vehicleFactGroup(), QStringLiteral("distanceToHome"));
        QmlObjectListModel* const batteries = vehicle->batteries();
        if (batteries && (batteries->count() > 0)) {
            const FactGroup* const battery = qobject_cast<FactGroup*>(batteries->get(0));
            sample.batteryPct = flightRecorderFact(battery, QStringLiteral("percentRemaining"));
            sample.voltage = flightRecorderFact(battery, QStringLiteral("voltage"));
        }
        MissionManager* const missionManager = vehicle->missionManager();
        if (missionManager) {
            int count = static_cast<int>(missionManager->missionItems().count());
            if ((count > 0) && vehicle->firmwarePlugin()->sendHomePositionToVehicle()) {
                count--;  // home
            }
            sample.missionIndex = missionManager->currentIndex();
            sample.missionCount = count;
        }
        sample.linkLossPct = vehicle->mavlinkLossPercent();
        _log->vehicleSample(id, now, sample);
    }
}

void FleetFlightRecorder::_addOperatorCommands(qint64 startMs, qint64 endMs)
{
    // The operator log keeps one CSV file per day; its times have whole seconds
    const QDir directory = QFileInfo(FleetOperatorLog::instance()->filePath()).absoluteDir();
    const qint64 fromMs = (startMs / 1000) * 1000;
    const QDate lastDate = QDateTime::fromMSecsSinceEpoch(endMs).date();
    for (QDate date = QDateTime::fromMSecsSinceEpoch(startMs).date(); date <= lastDate; date = date.addDays(1)) {
        QFile file(directory.filePath(date.toString(QStringLiteral("yyyy-MM-dd")) + QStringLiteral(".csv")));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }

        QTextStream stream(&file);
        while (!stream.atEnd()) {
            const QStringList fields = flightRecorderOperatorFields(stream.readLine());
            if (fields.size() < 4) {
                continue;
            }
            const QDateTime time = QDateTime::fromString(fields.at(0), Qt::ISODate);
            const qint64 ms = time.isValid() ? time.toMSecsSinceEpoch() : -1;
            if ((ms >= fromMs) && (ms <= endMs)) {
                _log->operatorCommand(ms, fields.at(1), fields.at(3));
            }
        }
    }
}

QString FleetFlightRecorder::_write(const QJsonObject& flight) const
{
    if (_flightFolder.isEmpty() || !QDir().mkpath(_flightFolder)) {
        qCWarning(FleetFlightRecorderLog) << "cannot create" << _flightFolder;
        return QString();
    }

    const QDir directory(_flightFolder);
    const QString stamp = QDateTime::fromMSecsSinceEpoch(_flightStartMs).toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QString fileName = kFlightRecorderPrefix + stamp + QStringLiteral(".json");
    for (int n = 2; QFile::exists(directory.filePath(fileName)); n++) {
        fileName = kFlightRecorderPrefix + stamp + QStringLiteral("-%1.json").arg(n);
    }

    // Written whole or not at all: a crash in the middle leaves no truncated flight behind
    QSaveFile file(directory.filePath(fileName));
    if (!file.open(QIODevice::WriteOnly)) {
        qCWarning(FleetFlightRecorderLog) << "cannot write" << file.fileName() << file.errorString();
        return QString();
    }
    if ((file.write(QJsonDocument(flight).toJson(QJsonDocument::Indented)) < 0) || !file.commit()) {
        qCWarning(FleetFlightRecorderLog) << "cannot write" << file.fileName() << file.errorString();
        return QString();
    }
    return fileName;
}
