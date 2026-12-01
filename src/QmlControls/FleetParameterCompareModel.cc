#include "FleetParameterCompareModel.h"

#include <algorithm>

#include "Fact.h"
#include "FactMetaData.h"
#include "FleetParameterController.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

namespace {

QString compareValueText(Fact* fact)
{
    if (!fact) {
        return QString();
    }

    const QString units = fact->cookedUnits();
    return units.isEmpty() ? fact->cookedValueString() : (fact->cookedValueString() + QStringLiteral(" ") + units);
}

bool compareRawEqual(Fact* a, Fact* b)
{
    const FactMetaData::ValueType_t type = a->type();
    if ((type == FactMetaData::valueTypeFloat) || (type == FactMetaData::valueTypeDouble)) {
        return qFuzzyCompare(1.0 + a->rawValue().toDouble(), 1.0 + b->rawValue().toDouble());
    }

    return a->rawValue() == b->rawValue();
}

}  // namespace

FleetParameterCompareModel::FleetParameterCompareModel(QObject* parent)
    : QAbstractListModel(parent)
{
    _refreshTimer.setSingleShot(true);
    _refreshTimer.setInterval(kRefreshDelayMs);
    (void) connect(&_refreshTimer, &QTimer::timeout, this, &FleetParameterCompareModel::refresh);

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    (void) connect(manager, &MultiVehicleManager::vehicleAdded, this, &FleetParameterCompareModel::_scheduleRefresh);
    (void) connect(manager, &MultiVehicleManager::vehicleRemoved, this, &FleetParameterCompareModel::_scheduleRefresh);
}

int FleetParameterCompareModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }

    return static_cast<int>(_rows.size());
}

QVariant FleetParameterCompareModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || (index.row() < 0) || (index.row() >= _rows.size())) {
        return QVariant();
    }

    const Row& row = _rows.at(index.row());
    switch (role) {
        case NameRole:
            return row.name;
        case SourceValueRole:
            return row.sourceValueText;
        case CellsRole: {
            QVariantList cells;
            for (const Cell& cell : row.cells) {
                cells.append(QVariantMap{
                    {QStringLiteral("vehicleId"), cell.vehicleId},
                    {QStringLiteral("valueText"), cell.valueText},
                    {QStringLiteral("parameterName"), cell.parameterName},
                    {QStringLiteral("state"), static_cast<int>(cell.state)},
                    {QStringLiteral("note"), cell.note},
                });
            }
            return cells;
        }
        default:
            return QVariant();
    }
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
        _watchParametersReady();
        emit sourceVehicleChanged();
        _scheduleRefresh();
    }
}

void FleetParameterCompareModel::setSearchText(const QString& searchText)
{
    if (_searchText != searchText) {
        _searchText = searchText;
        emit searchTextChanged();
        _scheduleRefresh();
    }
}

void FleetParameterCompareModel::setProfileName(const QString& profileName)
{
    if (_profileName != profileName) {
        _profileName = profileName;
        emit profileNameChanged();
    }
}

void FleetParameterCompareModel::setComponentId(int componentId)
{
    if (_componentId != componentId) {
        _componentId = componentId;
        emit componentIdChanged();
    }
}

void FleetParameterCompareModel::setOnlyDifferences(bool onlyDifferences)
{
    if (_onlyDifferences != onlyDifferences) {
        _onlyDifferences = onlyDifferences;
        emit onlyDifferencesChanged();
        _scheduleRefresh();
    }
}

Fact* FleetParameterCompareModel::fact(int row, int vehicleId) const
{
    if ((row < 0) || (row >= _rows.size())) {
        return nullptr;
    }

    const Row& rowData = _rows.at(row);
    if (_sourceVehicle && (static_cast<int>(_sourceVehicle->id()) == vehicleId)) {
        return rowData.sourceFact;
    }

    for (const Cell& cell : rowData.cells) {
        if (cell.vehicleId == vehicleId) {
            return (cell.state != CellState::NotComparable) ? cell.fact.data() : nullptr;
        }
    }

    return nullptr;
}

void FleetParameterCompareModel::_watchParametersReady()
{
    for (const QMetaObject::Connection& connection : std::as_const(_readyConnections)) {
        QObject::disconnect(connection);
    }
    _readyConnections.clear();

    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        const Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle && vehicle->parameterManager()) {
            _readyConnections.append(connect(vehicle->parameterManager(), &ParameterManager::parametersReadyChanged,
                                             this, [this]() { _scheduleRefresh(); }));
        }
    }
}

FleetParameterCompareModel::Cell FleetParameterCompareModel::_makeCell(Vehicle* source, Fact* sourceFact,
                                                                       Vehicle* target, const QString& rowName) const
{
    using Controller = FleetParameterController;

    Cell cell;
    cell.vehicleId = static_cast<int>(target->id());

    Fact* targetFact = nullptr;
    const Controller::Mismatch mismatch = Controller::checkTarget(source, sourceFact, target, &targetFact);
    if (targetFact && (targetFact->name() != rowName)) {
        cell.parameterName = targetFact->name();
    }

    switch (mismatch) {
        case Controller::Mismatch::None:
        case Controller::Mismatch::ReadOnly:
            cell.fact = targetFact;
            cell.valueText = compareValueText(targetFact);
            cell.state = compareRawEqual(sourceFact, targetFact) ? CellState::Same : CellState::Different;
            break;
        case Controller::Mismatch::DifferentUnits:
            cell.fact = targetFact;
            cell.valueText = compareValueText(targetFact);
            cell.note = tr("different units");
            break;
        case Controller::Mismatch::Missing:
            cell.note = tr("not on this vehicle");
            break;
        case Controller::Mismatch::ParametersNotLoaded:
            cell.note = tr("not loaded");
            break;
        case Controller::Mismatch::DifferentAutopilot:
            cell.note = tr("different autopilot");
            break;
        case Controller::Mismatch::DifferentVehicleType:
            cell.note = tr("different vehicle type");
            break;
    }

    return cell;
}

void FleetParameterCompareModel::refresh()
{
    _refreshTimer.stop();
    for (const QMetaObject::Connection& connection : std::as_const(_factConnections)) {
        QObject::disconnect(connection);
    }
    _factConnections.clear();

    QVariantList columns;
    QList<QPointer<Vehicle>> targets;
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (!vehicle || (vehicle == _sourceVehicle)) {
            continue;
        }

        targets.append(vehicle);
        columns.append(QVariantMap{
            {QStringLiteral("vehicleId"), static_cast<int>(vehicle->id())},
            {QStringLiteral("label"), tr("Vehicle %1").arg(vehicle->id())},
            {QStringLiteral("differences"), 0},
        });
    }

    QList<Row> rows;
    Vehicle* const source = _sourceVehicle;
    ParameterManager* const sourceParameters = source ? source->parameterManager() : nullptr;
    if (sourceParameters && sourceParameters->parametersReady()) {
        QStringList names = sourceParameters->parameterNames(ParameterManager::defaultComponentId);
        std::sort(names.begin(), names.end());

        for (const QString& name : std::as_const(names)) {
            if (!_searchText.isEmpty() && !name.contains(_searchText, Qt::CaseInsensitive)) {
                continue;
            }

            Fact* const sourceFact =
                sourceParameters->getParameter(ParameterManager::defaultComponentId, QStringLiteral("noremap.") + name);
            Row row;
            row.name = name;
            row.sourceFact = sourceFact;
            row.sourceValueText = compareValueText(sourceFact);

            bool hasDifference = false;
            for (const QPointer<Vehicle>& target : std::as_const(targets)) {
                if (!target) {
                    continue;
                }

                const Cell cell = _makeCell(source, sourceFact, target, name);
                hasDifference = hasDifference || (cell.state == CellState::Different);
                row.cells.append(cell);
            }

            if (!_onlyDifferences || hasDifference) {
                rows.append(row);
            }
        }
    }

    const bool columnsChange = (_columns != columns);

    beginResetModel();
    _rows = rows;
    _columns = columns;
    endResetModel();

    for (const Row& row : std::as_const(_rows)) {
        if (row.sourceFact) {
            _factConnections.append(
                connect(row.sourceFact, &Fact::rawValueChanged, this, [this]() { _scheduleRefresh(); }));
        }
        for (const Cell& cell : row.cells) {
            if (cell.fact) {
                _factConnections.append(
                    connect(cell.fact, &Fact::rawValueChanged, this, [this]() { _scheduleRefresh(); }));
            }
        }
    }

    _watchParametersReady();

    if (columnsChange) {
        emit columnsChanged();
    }
    emit countChanged();
}

void FleetParameterCompareModel::_scheduleRefresh()
{
    _refreshTimer.start();
}
