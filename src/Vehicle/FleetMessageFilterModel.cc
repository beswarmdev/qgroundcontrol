#include "FleetMessageFilterModel.h"

#include "FleetMessageModel.h"
#include "MultiVehicleManager.h"

FleetMessageFilterModel::FleetMessageFilterModel(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    setSourceModel(MultiVehicleManager::instance()->fleetMessages());
}

void FleetMessageFilterModel::setVehicleId(int vehicleId)
{
    if (_vehicleId != vehicleId) {
        _vehicleId = vehicleId;
        emit vehicleIdChanged();
    }
}

void FleetMessageFilterModel::setMaxSeverity(int maxSeverity)
{
    if (_maxSeverity != maxSeverity) {
        _maxSeverity = maxSeverity;
        emit maxSeverityChanged();
    }
}

void FleetMessageFilterModel::setTextFilter(const QString& textFilter)
{
    if (_textFilter != textFilter) {
        _textFilter = textFilter;
        emit textFilterChanged();
    }
}

QList<int> FleetMessageFilterModel::hiddenVehicleIds() const
{
    return {};
}

bool FleetMessageFilterModel::vehicleShown(int /*vehicleId*/) const
{
    return true;
}

void FleetMessageFilterModel::setVehicleShown(int /*vehicleId*/, bool /*shown*/)
{
    qCDebug(FleetMessageModelLog) << "not implemented";
}

void FleetMessageFilterModel::showOnlyVehicle(int /*vehicleId*/)
{
    qCDebug(FleetMessageModelLog) << "not implemented";
}

void FleetMessageFilterModel::showAllVehicles()
{
    qCDebug(FleetMessageModelLog) << "not implemented";
}

bool FleetMessageFilterModel::filterAcceptsRow(int /*sourceRow*/, const QModelIndex& /*sourceParent*/) const
{
    return true;
}
