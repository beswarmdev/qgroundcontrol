#include "FleetGeoController.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include <QtCore/QMap>
#include <QtCore/QPointer>
#include <QtCore/QTimer>

#include "AppMessages.h"
#include "BeSwarmFleetSettings.h"
#include "FleetOperatorLog.h"
#include "FleetParameterController.h"
#include "GeoFenceController.h"
#include "GeoFenceManager.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "PlanMasterController.h"
#include "QGCFenceCircle.h"
#include "QGCFencePolygon.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "RallyPoint.h"
#include "RallyPointController.h"
#include "RallyPointManager.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(FleetGeoLog, "MissionManager.FleetGeoController")

namespace {

/// What this session sent to each vehicle, by system id
QMap<int, QGeoCoordinate>& geoSentRallySlots()
{
    static QMap<int, QGeoCoordinate> slotPoints;
    return slotPoints;
}

QMap<int, int>& geoSentFenceStates()
{
    static QMap<int, int> states;
    return states;
}

/// The point `distance` metres from `from` on `bearing`; a negative distance goes the opposite way
QGeoCoordinate geoOffset(const QGeoCoordinate& from, double distance, double bearing)
{
    if (distance < 0) {
        return from.atDistanceAndAzimuth(-distance, std::fmod(bearing + 180.0, 360.0));
    }
    return from.atDistanceAndAzimuth(distance, std::fmod(bearing, 360.0));
}

/// Calls done(false) when the manager reports an error or nothing comes within timeoutMs, else done(true)
template <typename Manager, typename Done>
void geoWaitForSend(Manager* manager, QObject* context, int timeoutMs, Done done)
{
    auto* const timer = new QTimer(context);
    timer->setSingleShot(true);
    const auto finished = std::make_shared<bool>(false);
    auto finish = [timer, finished, done](bool succeeded) {
        if (*finished) {
            return;
        }
        *finished = true;
        timer->stop();
        timer->deleteLater();
        done(succeeded);
    };

    QObject::connect(
        manager, &Manager::sendComplete, timer, [finish](bool error) { finish(!error); }, Qt::SingleShotConnection);
    QObject::connect(timer, &QTimer::timeout, timer, [finish]() { finish(false); });
    timer->start(timeoutMs);
}

}  // namespace

FleetGeoController::FleetGeoController(QObject* parent)
    : QObject(parent)
    , _results(new QmlObjectListModel(this))
    , _polygons(new QmlObjectListModel(this))
    , _circles(new QmlObjectListModel(this))
{}

QList<QGeoCoordinate> FleetGeoController::slotCoordinates(const QGeoCoordinate& center, int count, double spacingM,
                                                          bool grid, double directionDeg, double altitudeM)
{
    QList<QGeoCoordinate> slotPoints;
    if (count <= 0) {
        return slotPoints;
    }

    const int columns = grid ? static_cast<int>(std::ceil(std::sqrt(static_cast<double>(count)))) : count;
    const int rows = grid ? static_cast<int>(std::ceil(static_cast<double>(count) / columns)) : 1;

    for (int k = 0; k < count; k++) {
        const int column = grid ? (k % columns) : k;
        const int row = grid ? (k / columns) : 0;

        const double along = (column - ((columns - 1) / 2.0)) * spacingM;
        QGeoCoordinate slot = geoOffset(center, along, directionDeg);
        if (grid) {
            const double across = (row - ((rows - 1) / 2.0)) * spacingM;
            slot = geoOffset(slot, across, directionDeg + 90.0);
        }
        slot.setAltitude(altitudeM);
        slotPoints.append(slot);
    }

    return slotPoints;
}

QVariantList FleetGeoController::rallySlots(const QGeoCoordinate& center, int count) const
{
    const BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const QList<QGeoCoordinate> slotPoints =
        slotCoordinates(center, count, settings->rallySpacingM(), settings->rallyLayout() == QStringLiteral("grid"),
                        settings->rallyDirectionDeg(), settings->rallyAltitudeM());

    QVariantList list;
    for (const QGeoCoordinate& slot : slotPoints) {
        list.append(QVariant::fromValue(slot));
    }
    return list;
}

QGeoCoordinate FleetGeoController::expectedRallySlot(int sysId)
{
    return geoSentRallySlots().value(sysId);
}

int FleetGeoController::fenceSentState(int sysId)
{
    return geoSentFenceStates().value(sysId, -1);
}

void FleetGeoController::forgetSent()
{
    geoSentRallySlots().clear();
    geoSentFenceStates().clear();
}

void FleetGeoController::_setBusy(bool busy)
{
    if (_busy != busy) {
        _busy = busy;
        emit busyChanged();
    }
}

FleetGeoResult* FleetGeoController::_resultFor(int vehicleId) const
{
    for (int i = 0; i < _results->count(); i++) {
        auto* const result = qobject_cast<FleetGeoResult*>(_results->get(i));
        if (result && (result->vehicleId() == vehicleId)) {
            return result;
        }
    }
    return nullptr;
}

void FleetGeoController::sendToFleet(PlanMasterController* plan, bool enableFence)
{
    if (_busy || !plan) {
        return;
    }

    RallyPointController* const rallyController = plan->rallyPointController();
    const RallyPoint* const centerPoint = (rallyController->points()->count() > 0)
                                              ? qobject_cast<RallyPoint*>(rallyController->points()->get(0))
                                              : nullptr;
    if (!centerPoint) {
        QGC::showAppMessage(tr("Place one rally point in the plan as the centre of the fleet rally points."));
        return;
    }

    QList<Vehicle*> vehicles;
    const QmlObjectListModel* const fleet = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < fleet->count(); i++) {
        Vehicle* const vehicle = fleet->value<Vehicle*>(i);
        if (vehicle) {
            vehicles.append(vehicle);
        }
    }
    if (vehicles.isEmpty()) {
        return;
    }
    std::sort(vehicles.begin(), vehicles.end(), [](const Vehicle* a, const Vehicle* b) { return a->id() < b->id(); });

    const BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const QList<QGeoCoordinate> slotPoints = slotCoordinates(
        centerPoint->coordinate(), static_cast<int>(vehicles.size()), settings->rallySpacingM(),
        settings->rallyLayout() == QStringLiteral("grid"), settings->rallyDirectionDeg(), settings->rallyAltitudeM());

    // Copies of the fence, so retry() works after the plan changes
    _polygons->clearAndDeleteContents();
    _circles->clearAndDeleteContents();
    GeoFenceController* const fenceController = plan->geoFenceController();
    for (int i = 0; i < fenceController->polygons()->count(); i++) {
        _polygons->append(new QGCFencePolygon(*fenceController->polygons()->value<QGCFencePolygon*>(i), _polygons));
    }
    for (int i = 0; i < fenceController->circles()->count(); i++) {
        _circles->append(new QGCFenceCircle(*fenceController->circles()->value<QGCFenceCircle*>(i), _circles));
    }
    _breachReturn = fenceController->breachReturnPoint();
    _enableFence = enableFence;

    _results->clearAndDeleteContents();
    QList<FleetGeoResult*> results;
    for (qsizetype i = 0; i < vehicles.size(); i++) {
        auto* const result = new FleetGeoResult(_results);
        result->_vehicleId = static_cast<int>(vehicles.at(i)->id());
        result->_slot = static_cast<int>(i) + 1;
        result->_slotCoordinate = slotPoints.at(i);
        _results->append(result);
        results.append(result);
    }

    _start(results);
}

void FleetGeoController::retry(int vehicleId)
{
    if (_busy) {
        return;
    }

    FleetGeoResult* const result = _resultFor(vehicleId);
    if (result) {
        _start({result});
    }
}

void FleetGeoController::_start(const QList<FleetGeoResult*>& results)
{
    _pending = static_cast<int>(results.size());
    _total = _pending;
    _setBusy(true);

    for (FleetGeoResult* const result : results) {
        result->_fenceState = FleetGeoResult::State::Waiting;
        result->_rallyState = FleetGeoResult::State::Waiting;
        result->_detail.clear();
        emit result->changed();
    }
    for (FleetGeoResult* const result : results) {
        _runFence(result);
    }
}

void FleetGeoController::_runFence(FleetGeoResult* result)
{
    const QPointer<FleetGeoResult> guard(result);
    Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(result->vehicleId()));
    if (!vehicle || !vehicle->geoFenceManager()) {
        result->_fenceState = FleetGeoResult::State::Failed;
        result->_detail = tr("Vehicle disconnected");
        geoSentFenceStates().insert(result->vehicleId(), 0);
        emit result->changed();
        _runRally(result);
        return;
    }

    // A new fence takes effect at once, so a vehicle in the air would run its breach action on the spot
    if (vehicle->armed()) {
        result->_fenceState = FleetGeoResult::State::Skipped;
        result->_rallyState = FleetGeoResult::State::Skipped;
        result->_detail = tr("skipped: armed, land first");
        emit result->changed();
        _vehicleDone();
        return;
    }

    // Sending nothing would erase the fences of the vehicles, which is not what a plan without one asks for
    if ((_polygons->count() == 0) && (_circles->count() == 0)) {
        result->_fenceState = FleetGeoResult::State::Skipped;
        result->_detail = tr("no fence in this plan: fence left unchanged");
        emit result->changed();
        _runRally(result);
        return;
    }

    result->_fenceState = FleetGeoResult::State::Sending;
    emit result->changed();

    GeoFenceManager* const manager = vehicle->geoFenceManager();
    geoWaitForSend(manager, this, kSendTimeoutMs, [this, guard](bool succeeded) {
        if (!guard) {
            return;
        }
        geoSentFenceStates().insert(guard->vehicleId(), succeeded ? 1 : 0);
        if (!succeeded) {
            guard->_fenceState = FleetGeoResult::State::Failed;
            guard->_detail = tr("The fence was not accepted");
            emit guard->changed();
            _runRally(guard);
        } else if (_enableFence) {
            _runFenceEnable(guard);
        } else {
            guard->_fenceState = FleetGeoResult::State::Done;
            emit guard->changed();
            _runRally(guard);
        }
    });
    manager->sendToVehicle(_breachReturn, *_polygons, *_circles);
}

void FleetGeoController::_runFenceEnable(FleetGeoResult* result)
{
    const QPointer<FleetGeoResult> guard(result);
    Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(result->vehicleId()));

    FleetParameterWriter::write(vehicle, ParameterManager::defaultComponentId, QStringLiteral("FENCE_ENABLE"), 1,
                                kSendTimeoutMs, this, [this, guard](bool succeeded, const QString& reason) {
                                    if (!guard) {
                                        return;
                                    }
                                    if (succeeded) {
                                        guard->_fenceState = FleetGeoResult::State::Done;
                                    } else {
                                        guard->_fenceState = FleetGeoResult::State::Failed;
                                        guard->_detail = tr("FENCE_ENABLE: %1").arg(reason);
                                    }
                                    emit guard->changed();
                                    _runRally(guard);
                                });
}

void FleetGeoController::_runRally(FleetGeoResult* result)
{
    const QPointer<FleetGeoResult> guard(result);
    Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(result->vehicleId()));
    if (!vehicle || !vehicle->rallyPointManager()) {
        result->_rallyState = FleetGeoResult::State::Failed;
        if (result->_detail.isEmpty()) {
            result->_detail = tr("Vehicle disconnected");
        }
        emit result->changed();
        _vehicleDone();
        return;
    }

    result->_rallyState = FleetGeoResult::State::Sending;
    emit result->changed();
    geoSentRallySlots().insert(result->vehicleId(), result->_slotCoordinate);

    RallyPointManager* const manager = vehicle->rallyPointManager();
    geoWaitForSend(manager, this, kSendTimeoutMs, [this, guard](bool succeeded) {
        if (guard) {
            guard->_rallyState = succeeded ? FleetGeoResult::State::Done : FleetGeoResult::State::Failed;
            if (!succeeded && guard->_detail.isEmpty()) {
                guard->_detail = tr("The rally point was not accepted");
            }
            emit guard->changed();
        }
        _vehicleDone();
    });

    RallyPointData point;
    point.coordinate = result->_slotCoordinate;
    manager->sendToVehicle({point});
}

void FleetGeoController::_vehicleDone()
{
    _pending--;
    if (_pending <= 0) {
        _finish();
    }
}

void FleetGeoController::_finish()
{
    int succeeded = 0;
    int failed = 0;
    int skipped = 0;
    bool noFence = false;
    QStringList failures;
    QList<int> ids;
    for (int i = 0; i < _results->count(); i++) {
        const auto* const result = qobject_cast<FleetGeoResult*>(_results->get(i));
        if (!result) {
            continue;
        }
        ids.append(result->vehicleId());
        if (result->rallyState() == FleetGeoResult::State::Skipped) {
            skipped++;
        } else if (((result->fenceState() == FleetGeoResult::State::Done) ||
                    (result->fenceState() == FleetGeoResult::State::Skipped)) &&
                   (result->rallyState() == FleetGeoResult::State::Done)) {
            noFence = noFence || (result->fenceState() == FleetGeoResult::State::Skipped);
            succeeded++;
        } else {
            failed++;
            failures.append(tr("Vehicle %1: %2").arg(result->vehicleId()).arg(result->detail()));
        }
    }

    _setBusy(false);
    qCDebug(FleetGeoLog) << "succeeded:" << succeeded << "failed:" << failed << "skipped:" << skipped;
    QString logResult = tr("%1 of %2 vehicles").arg(succeeded).arg(succeeded + failed);
    if (skipped > 0) {
        logResult += tr(", %1 skipped (armed)").arg(skipped);
    }
    if (noFence) {
        logResult += tr(", no fence in the plan");
    }
    FleetOperatorLog::instance()->record(QStringLiteral("Fence and rally"), ids, logResult);
    emit finished(succeeded, failed, skipped);

    QString text = tr("Fence and rally: %1 of %2 vehicles.").arg(succeeded).arg(succeeded + failed);
    if (skipped > 0) {
        text += QStringLiteral("\n") + tr("%1 armed vehicles were skipped: land them and send again.").arg(skipped);
    }
    if (noFence) {
        text += QStringLiteral("\n") +
                tr("There is no fence in this plan: the fences of the vehicles were left unchanged.");
    }
    for (const QString& failure : std::as_const(failures)) {
        text += QStringLiteral("\n") + failure;
    }
    QGC::showAppMessage(text);
}

FleetGeoResult::FleetGeoResult(QObject* parent)
    : QObject(parent)
{}
