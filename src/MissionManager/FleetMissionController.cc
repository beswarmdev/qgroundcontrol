#include "FleetMissionController.h"

#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"

QGC_LOGGING_CATEGORY(FleetMissionControllerLog, "MissionManager.FleetMissionController")

FleetMissionResult::FleetMissionResult(QObject* parent)
    : QObject(parent)
{}

FleetMissionController::FleetMissionController(QObject* parent)
    : QObject(parent)
    , _results(new QmlObjectListModel(this))
{}

void FleetMissionController::sendToFleet() {}

void FleetMissionController::retry(int vehicleId)
{
    Q_UNUSED(vehicleId);
}

void FleetMissionController::setPlan(PlanMasterController* plan)
{
    if (_plan != plan) {
        _plan = plan;
        emit planChanged();
    }
}

void FleetMissionController::setTargetVehicleIds(const QVariantList& vehicleIds)
{
    if (_targetVehicleIds != vehicleIds) {
        _targetVehicleIds = vehicleIds;
        emit rowsChanged();
    }
}

void FleetMissionController::setRestrictToTargets(bool restrict)
{
    if (_restrictToTargets != restrict) {
        _restrictToTargets = restrict;
        emit rowsChanged();
    }
}

QVariantList FleetMissionController::rows() const
{
    return {};
}

QVariantList FleetMissionController::checks() const
{
    return {};
}

bool FleetMissionController::canSend() const
{
    return false;
}

int FleetMissionController::sendCount() const
{
    return 0;
}

QVariantList FleetMissionController::profile() const
{
    return {};
}

QVariantList FleetMissionController::movedPaths() const
{
    return {};
}

QMap<int, QVector3D> FleetMissionController::offsetsFor(const QList<int>& sortedIds)
{
    Q_UNUSED(sortedIds);
    return {};
}

QList<MissionItem*> FleetMissionController::movedItems(const QList<MissionItem*>& items, const QVector3D& offset,
                                                       QObject* parent)
{
    Q_UNUSED(items);
    Q_UNUSED(offset);
    Q_UNUSED(parent);
    return {};
}

double FleetMissionController::minPathDistance(const QList<QVector3D>& a, const QList<QVector3D>& b)
{
    Q_UNUSED(a);
    Q_UNUSED(b);
    return 0.0;
}
