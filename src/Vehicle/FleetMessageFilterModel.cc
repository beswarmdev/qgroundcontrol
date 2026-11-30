#include "FleetMessageFilterModel.h"

#include "FleetMessageModel.h"
#include "MultiVehicleManager.h"

FleetMessageFilterModel::FleetMessageFilterModel(QObject* parent)
    : QSortFilterProxyModel(parent)
{
    FleetMessageModel* const source = MultiVehicleManager::instance()->fleetMessages();
    setSourceModel(source);

    (void) connect(this, &QAbstractItemModel::rowsInserted, this, &FleetMessageFilterModel::countChanged);
    (void) connect(this, &QAbstractItemModel::rowsRemoved, this, &FleetMessageFilterModel::countChanged);
    (void) connect(this, &QAbstractItemModel::modelReset, this, &FleetMessageFilterModel::countChanged);
    (void) connect(this, &QAbstractItemModel::layoutChanged, this, &FleetMessageFilterModel::countChanged);
    (void) connect(source, &FleetMessageModel::wasReset, this, &FleetMessageFilterModel::showAllVehicles);
}

void FleetMessageFilterModel::setVehicleId(int vehicleId)
{
    if (_vehicleId != vehicleId) {
        beginFilterChange();
        _vehicleId = vehicleId;
        endFilterChange();
        emit vehicleIdChanged();
    }
}

void FleetMessageFilterModel::setMaxSeverity(int maxSeverity)
{
    if (_maxSeverity != maxSeverity) {
        beginFilterChange();
        _maxSeverity = maxSeverity;
        endFilterChange();
        emit maxSeverityChanged();
    }
}

void FleetMessageFilterModel::setTextFilter(const QString& textFilter)
{
    if (_textFilter != textFilter) {
        beginFilterChange();
        _textFilter = textFilter;
        endFilterChange();
        emit textFilterChanged();
    }
}

QList<int> FleetMessageFilterModel::hiddenVehicleIds() const
{
    QList<int> ids = _hiddenVehicleIds.values();
    std::sort(ids.begin(), ids.end());
    return ids;
}

bool FleetMessageFilterModel::vehicleShown(int vehicleId) const
{
    return !_hiddenVehicleIds.contains(vehicleId);
}

void FleetMessageFilterModel::setVehicleShown(int vehicleId, bool shown)
{
    if (shown == !_hiddenVehicleIds.contains(vehicleId)) {
        return;
    }

    beginFilterChange();
    if (shown) {
        _hiddenVehicleIds.remove(vehicleId);
    } else {
        _hiddenVehicleIds.insert(vehicleId);
    }
    endFilterChange();
    emit hiddenVehicleIdsChanged();
}

void FleetMessageFilterModel::showOnlyVehicle(int vehicleId)
{
    QSet<int> hidden;
    for (const int id : MultiVehicleManager::instance()->fleetMessages()->knownVehicleIds()) {
        if (id != vehicleId) {
            hidden.insert(id);
        }
    }

    if (hidden == _hiddenVehicleIds) {
        return;
    }

    beginFilterChange();
    _hiddenVehicleIds = hidden;
    endFilterChange();
    emit hiddenVehicleIdsChanged();
}

void FleetMessageFilterModel::showAllVehicles()
{
    if (_hiddenVehicleIds.isEmpty()) {
        return;
    }

    beginFilterChange();
    _hiddenVehicleIds.clear();
    endFilterChange();
    emit hiddenVehicleIdsChanged();
}

bool FleetMessageFilterModel::filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const
{
    const QAbstractItemModel* const source = sourceModel();
    const QModelIndex index = source->index(sourceRow, 0, sourceParent);
    const int rowVehicleId = source->data(index, FleetMessageModel::VehicleIdRole).toInt();

    const bool vehicleAccepted =
        (_vehicleId == -1) ? !_hiddenVehicleIds.contains(rowVehicleId) : (rowVehicleId == _vehicleId);
    if (!vehicleAccepted) {
        return false;
    }

    if (source->data(index, FleetMessageModel::SeverityRole).toInt() > _maxSeverity) {
        return false;
    }

    return _textFilter.isEmpty() ||
           source->data(index, FleetMessageModel::PlainTextRole).toString().contains(_textFilter, Qt::CaseInsensitive);
}
