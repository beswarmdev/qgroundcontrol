#include "FleetGeoController.h"

#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"

QGC_LOGGING_CATEGORY(FleetGeoLog, "MissionManager.FleetGeoController")

FleetGeoController::FleetGeoController(QObject* parent)
    : QObject(parent)
    , _results(new QmlObjectListModel(this))
{}

QVariantList FleetGeoController::rallySlots(const QGeoCoordinate& center, int count) const
{
    Q_UNUSED(center);
    Q_UNUSED(count);
    return {};
}

void FleetGeoController::sendToFleet(PlanMasterController* plan, bool enableFence)
{
    Q_UNUSED(plan);
    Q_UNUSED(enableFence);
    qCDebug(FleetGeoLog) << "not implemented";
}

void FleetGeoController::retry(int vehicleId)
{
    Q_UNUSED(vehicleId);
    qCDebug(FleetGeoLog) << "not implemented";
}

QList<QGeoCoordinate> FleetGeoController::slotCoordinates(const QGeoCoordinate& center, int count, double spacingM,
                                                          bool grid, double directionDeg, double altitudeM)
{
    Q_UNUSED(center);
    Q_UNUSED(count);
    Q_UNUSED(spacingM);
    Q_UNUSED(grid);
    Q_UNUSED(directionDeg);
    Q_UNUSED(altitudeM);
    return {};
}

QGeoCoordinate FleetGeoController::expectedRallySlot(int sysId)
{
    Q_UNUSED(sysId);
    return {};
}

int FleetGeoController::fenceSentState(int sysId)
{
    Q_UNUSED(sysId);
    return -1;
}

FleetGeoResult::FleetGeoResult(QObject* parent)
    : QObject(parent)
{}
