#include "FleetParameterCompareModel.h"

#include "Fact.h"
#include "FleetParameterController.h"
#include "Vehicle.h"

FleetParameterCompareModel::FleetParameterCompareModel(QObject* parent)
    : QAbstractListModel(parent)
{
    _refreshTimer.setSingleShot(true);
    _refreshTimer.setInterval(kRefreshDelayMs);
    (void) connect(&_refreshTimer, &QTimer::timeout, this, &FleetParameterCompareModel::refresh);
}

int FleetParameterCompareModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }

    return static_cast<int>(_rows.size());
}

QVariant FleetParameterCompareModel::data(const QModelIndex& /*index*/, int /*role*/) const
{
    return QVariant();
}

QHash<int, QByteArray> FleetParameterCompareModel::roleNames() const
{
    return {
        {NameRole, "name"},
        {SourceValueRole, "sourceValue"},
        {CellsRole, "cells"},
    };
}

void FleetParameterCompareModel::setSourceVehicle(Vehicle* vehicle)
{
    if (_sourceVehicle != vehicle) {
        _sourceVehicle = vehicle;
        emit sourceVehicleChanged();
    }
}

void FleetParameterCompareModel::setSearchText(const QString& searchText)
{
    if (_searchText != searchText) {
        _searchText = searchText;
        emit searchTextChanged();
    }
}

void FleetParameterCompareModel::setOnlyDifferences(bool onlyDifferences)
{
    if (_onlyDifferences != onlyDifferences) {
        _onlyDifferences = onlyDifferences;
        emit onlyDifferencesChanged();
    }
}

Fact* FleetParameterCompareModel::fact(int /*row*/, int /*vehicleId*/) const
{
    return nullptr;
}

void FleetParameterCompareModel::refresh()
{
    qCDebug(FleetParameterControllerLog) << "not implemented";
}

void FleetParameterCompareModel::_scheduleRefresh() {}
