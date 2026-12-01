#include "FleetParameterCompareModel.h"

#include <algorithm>

#include "Fact.h"
#include "FactMetaData.h"
#include "FleetParameterController.h"
#include "FleetParameterProfiles.h"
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
    _rowsTimer.setSingleShot(true);
    _rowsTimer.setInterval(kRefreshDelayMs);
    (void) connect(&_rowsTimer, &QTimer::timeout, this, &FleetParameterCompareModel::_updateChangedRows);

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
        _scheduleRefresh();
    }
}

void FleetParameterCompareModel::setComponentId(int componentId)
{
    if (_componentId != componentId) {
        _componentId = componentId;
        emit componentIdChanged();
        _scheduleRefresh();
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

void FleetParameterCompareModel::setActive(bool active)
{
    if (_active == active) {
        return;
    }

    _active = active;
    if (!_active) {
        _refreshTimer.stop();
        _rowsTimer.stop();
        _changedRows.clear();
        for (const QMetaObject::Connection& connection : std::as_const(_factConnections)) {
            QObject::disconnect(connection);
        }
        _factConnections.clear();
        _stale = true;
    }
    emit activeChanged();
    if (_active && _stale) {
        refresh();
    }
}

Fact* FleetParameterCompareModel::fact(int row, int vehicleId) const
{
    if ((row < 0) || (row >= _rows.size())) {
        return nullptr;
    }

    // Against a profile the vehicle on screen is a column like any other: the first column has no vehicle's fact
    const Row& rowData = _rows.at(row);
    if (_profileName.isEmpty() && _sourceVehicle && (static_cast<int>(_sourceVehicle->id()) == vehicleId)) {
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

FleetParameterCompareModel::Cell FleetParameterCompareModel::_makeProfileCell(
    Vehicle* target, const FleetParameterProfiles::Entry& entry, const QString& blocked) const
{
    Cell cell;
    cell.vehicleId = static_cast<int>(target->id());

    if (!blocked.isEmpty()) {
        cell.note = blocked.toLower();
        return cell;
    }

    const FleetParameterProfiles::Resolution resolution = FleetParameterProfiles::resolveEntry(target, entry);
    if (resolution.fact && (resolution.parameterName != entry.name)) {
        cell.parameterName = resolution.parameterName;
    }

    switch (resolution.status) {
        case FleetParameterProfiles::Resolution::Status::Same:
        case FleetParameterProfiles::Resolution::Status::Different:
            cell.fact = resolution.fact;
            cell.valueText = compareValueText(resolution.fact);
            cell.state = (resolution.status == FleetParameterProfiles::Resolution::Status::Same) ? CellState::Same
                                                                                                 : CellState::Different;
            break;
        case FleetParameterProfiles::Resolution::Status::NotApplicable:
            if (resolution.fact) {
                cell.fact = resolution.fact;
                cell.valueText = compareValueText(resolution.fact);
            }
            cell.note = resolution.reason.startsWith(QStringLiteral("Different units")) ? tr("different units")
                                                                                        : resolution.reason.toLower();
            break;
    }

    return cell;
}

QList<FleetParameterCompareModel::Row> FleetParameterCompareModel::_buildRows(
    Vehicle* source, const QList<QPointer<Vehicle>>& targets) const
{
    QList<Row> rows;
    ParameterManager* const sourceParameters = source ? source->parameterManager() : nullptr;
    if (!sourceParameters || !sourceParameters->parametersReady()) {
        return rows;
    }

    const int parameterComponent = (_componentId == MAV_COMP_ID_ONBOARD_COMPUTER)
                                       ? static_cast<int>(MAV_COMP_ID_ONBOARD_COMPUTER)
                                       : ParameterManager::defaultComponentId;
    if ((parameterComponent != ParameterManager::defaultComponentId) &&
        !sourceParameters->componentIds().contains(parameterComponent)) {
        return rows;
    }

    QStringList names = sourceParameters->parameterNames(parameterComponent);
    std::sort(names.begin(), names.end());

    for (const QString& name : std::as_const(names)) {
        if (!_searchText.isEmpty() && !name.contains(_searchText, Qt::CaseInsensitive)) {
            continue;
        }

        Row row;
        row.name = name;
        row.sourceFact = sourceParameters->getParameter(parameterComponent, QStringLiteral("noremap.") + name);
        _fillRow(&row, source, targets, {});
        rows.append(row);
    }

    return rows;
}

QList<FleetParameterCompareModel::Row> FleetParameterCompareModel::_buildProfileRows(
    const QList<QPointer<Vehicle>>& targets) const
{
    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();

    QList<FleetParameterProfiles::Entry> entries = profiles->entries(_profileName, _componentId);
    std::sort(
        entries.begin(), entries.end(),
        [](const FleetParameterProfiles::Entry& a, const FleetParameterProfiles::Entry& b) { return a.name < b.name; });

    const QStringList blocked = _blockedReasons(targets);
    QList<Row> rows;
    for (const FleetParameterProfiles::Entry& entry : std::as_const(entries)) {
        if (profiles->isExcluded(entry.name) ||
            (!_searchText.isEmpty() && !entry.name.contains(_searchText, Qt::CaseInsensitive))) {
            continue;
        }

        Row row;
        row.name = entry.name;
        row.entry = entry;
        _fillRow(&row, nullptr, targets, blocked);
        rows.append(row);
    }

    return rows;
}

QStringList FleetParameterCompareModel::_blockedReasons(const QList<QPointer<Vehicle>>& targets) const
{
    QStringList blocked;
    if (!_profileName.isEmpty()) {
        FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();
        for (const QPointer<Vehicle>& target : targets) {
            blocked.append(target ? profiles->vehicleBlockedReason(_profileName, target) : QString());
        }
    }
    return blocked;
}

void FleetParameterCompareModel::_fillRow(Row* row, Vehicle* source, const QList<QPointer<Vehicle>>& targets,
                                          const QStringList& blocked) const
{
    row->cells.clear();
    if (_profileName.isEmpty()) {
        row->sourceValueText = compareValueText(row->sourceFact);
        for (const QPointer<Vehicle>& target : targets) {
            if (target) {
                row->cells.append(_makeCell(source, row->sourceFact, target, row->name));
            }
        }
        return;
    }

    row->sourceValueText = row->entry.rawUnits.isEmpty()
                               ? row->entry.rawValue.toString()
                               : (row->entry.rawValue.toString() + QStringLiteral(" ") + row->entry.rawUnits);
    for (qsizetype i = 0; i < targets.size(); i++) {
        if (targets.at(i)) {
            row->cells.append(_makeProfileCell(targets.at(i), row->entry, blocked.value(i)));
        }
    }
}

QList<QPointer<Vehicle>> FleetParameterCompareModel::_targets() const
{
    const bool profileMode = !_profileName.isEmpty();

    QList<QPointer<Vehicle>> targets;
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle && (profileMode || (vehicle != _sourceVehicle))) {
            targets.append(vehicle);
        }
    }
    return targets;
}

bool FleetParameterCompareModel::_hasDifference(const Row& row)
{
    return std::any_of(row.cells.cbegin(), row.cells.cend(),
                       [](const Cell& cell) { return cell.state == CellState::Different; });
}

QVariantList FleetParameterCompareModel::_makeColumns(const QList<QPointer<Vehicle>>& targets,
                                                      const QList<Row>& rows) const
{
    QVariantList columns;
    for (qsizetype column = 0; column < targets.size(); column++) {
        int differences = 0;
        for (const Row& row : rows) {
            if ((column < row.cells.size()) && (row.cells.at(column).state == CellState::Different)) {
                differences++;
            }
        }
        columns.append(QVariantMap{
            {QStringLiteral("vehicleId"), targets.at(column) ? static_cast<int>(targets.at(column)->id()) : 0},
            {QStringLiteral("label"), tr("Vehicle %1").arg(targets.at(column) ? targets.at(column)->id() : 0)},
            {QStringLiteral("differences"), differences},
        });
    }
    return columns;
}

void FleetParameterCompareModel::refresh()
{
    _refreshTimer.stop();
    _rowsTimer.stop();
    _changedRows.clear();
    for (const QMetaObject::Connection& connection : std::as_const(_factConnections)) {
        QObject::disconnect(connection);
    }
    _factConnections.clear();

    if (!_active) {
        _stale = true;
        return;
    }
    _stale = false;

    const bool profileMode = !_profileName.isEmpty();
    const QList<QPointer<Vehicle>> targets = _targets();
    const QList<Row> allRows = profileMode ? _buildProfileRows(targets) : _buildRows(_sourceVehicle, targets);
    const QVariantList columns = _makeColumns(targets, allRows);

    QList<Row> rows;
    for (const Row& row : allRows) {
        if (!_onlyDifferences || _hasDifference(row)) {
            rows.append(row);
        }
    }

    const bool columnsChange = (_columns != columns);

    beginResetModel();
    _rows = rows;
    _columns = columns;
    endResetModel();

    _watchFacts();
    _watchParametersReady();

    if (columnsChange) {
        emit columnsChanged();
    }
    emit countChanged();
}

void FleetParameterCompareModel::_watchFacts()
{
    for (int r = 0; r < _rows.size(); r++) {
        const Row& row = _rows.at(r);
        if (row.sourceFact) {
            _factConnections.append(
                connect(row.sourceFact, &Fact::rawValueChanged, this, [this, r]() { _rowFactChanged(r); }));
        }
        for (const Cell& cell : row.cells) {
            if (cell.fact) {
                _factConnections.append(
                    connect(cell.fact, &Fact::rawValueChanged, this, [this, r]() { _rowFactChanged(r); }));
            }
        }
    }
}

void FleetParameterCompareModel::_rowFactChanged(int row)
{
    _changedRows.insert(row);
    _rowsTimer.start();
}

void FleetParameterCompareModel::_updateChangedRows()
{
    const QSet<int> changed = _changedRows;
    _changedRows.clear();

    const QList<QPointer<Vehicle>> targets = _targets();
    if (targets.size() != _columns.size()) {
        refresh();
        return;
    }

    // Only the rows of the facts that changed are rebuilt; the rest of the table stays as it is
    const QStringList blocked = _blockedReasons(targets);
    bool differenceChanged = false;
    for (const int r : changed) {
        if ((r < 0) || (r >= _rows.size())) {
            continue;
        }

        Row& row = _rows[r];
        const bool hadDifference = _hasDifference(row);
        _fillRow(&row, _sourceVehicle, targets, blocked);
        differenceChanged = differenceChanged || (hadDifference != _hasDifference(row));
        emit dataChanged(index(r, 0), index(r, 0));
    }

    if (_onlyDifferences && differenceChanged) {
        // A row has to appear or disappear
        refresh();
        return;
    }

    const QVariantList columns = _makeColumns(targets, _rows);
    if (columns != _columns) {
        _columns = columns;
        emit columnsChanged();
    }
}

void FleetParameterCompareModel::_scheduleRefresh()
{
    if (!_active) {
        _stale = true;
        return;
    }

    _refreshTimer.start();
}
