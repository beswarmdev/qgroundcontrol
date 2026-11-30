#include "FleetMessageModel.h"

#include <QtCore/QRegularExpression>
#include <QtCore/QSet>

#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(FleetMessageModelLog, "Vehicle.FleetMessageModel")

FleetMessageModel::FleetMessageModel(MultiVehicleManager* manager)
    : QAbstractListModel(manager)
    , _manager(manager)
{
    (void) connect(_manager, &MultiVehicleManager::vehicleAdded, this, &FleetMessageModel::_vehicleAdded);
    (void) connect(_manager, &MultiVehicleManager::vehicleRemoved, this, &FleetMessageModel::vehicleSummariesChanged);
}

int FleetMessageModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }

    return static_cast<int>(_entries.size());
}

QVariant FleetMessageModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || (index.row() < 0) || (index.row() >= _entries.size())) {
        return QVariant();
    }

    const Entry& entry = _entries.at(index.row());
    switch (role) {
        case VehicleIdRole:
            return entry.vehicleId;
        case ComponentIdRole:
            return entry.componentId;
        case SeverityRole:
            return entry.severity;
        case TextRole:
            return entry.text;
        case PlainTextRole:
            return entry.plainText;
        case TimeRole:
            return entry.time.toString(QStringLiteral("hh:mm:ss"));
        default:
            return QVariant();
    }
}

QHash<int, QByteArray> FleetMessageModel::roleNames() const
{
    return {
        {VehicleIdRole, "vehicleId"}, {ComponentIdRole, "componentId"}, {SeverityRole, "severity"},
        {TextRole, "text"},           {PlainTextRole, "plainText"},     {TimeRole, "time"},
    };
}

QList<int> FleetMessageModel::knownVehicleIds() const
{
    QSet<int> ids;
    QmlObjectListModel* const vehicles = _manager->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        const Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle) {
            ids.insert(static_cast<int>(vehicle->id()));
        }
    }
    for (const Entry& entry : _entries) {
        ids.insert(static_cast<int>(entry.vehicleId));
    }

    QList<int> sorted = ids.values();
    std::sort(sorted.begin(), sorted.end());
    return sorted;
}

QVariantList FleetMessageModel::vehicleSummaries() const
{
    QVariantList summaries;
    for (const int vehicleId : knownVehicleIds()) {
        int total = 0;
        int warnings = 0;
        int errors = 0;
        for (const Entry& entry : _entries) {
            if (static_cast<int>(entry.vehicleId) != vehicleId) {
                continue;
            }
            total++;
            if (entry.severity <= 3) {
                errors++;
            } else if (entry.severity <= 5) {
                warnings++;
            }
        }

        summaries.append(QVariantMap{
            {QStringLiteral("vehicleId"), vehicleId},
            {QStringLiteral("total"), total},
            {QStringLiteral("warnings"), warnings},
            {QStringLiteral("errors"), errors},
        });
    }

    return summaries;
}

void FleetMessageModel::clearAll()
{
    QmlObjectListModel* const vehicles = _manager->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle) {
            vehicle->clearMessages();
        }
    }

    beginResetModel();
    _entries.clear();
    endResetModel();
    emit countChanged();
    emit vehicleSummariesChanged();
}

void FleetMessageModel::clearVehicle(int vehicleId)
{
    Vehicle* const vehicle = _manager->getVehicleById(static_cast<quint32>(vehicleId));
    if (vehicle) {
        vehicle->clearMessages();
    }

    beginResetModel();
    _entries.removeIf([vehicleId](const Entry& entry) { return static_cast<int>(entry.vehicleId) == vehicleId; });
    endResetModel();
    emit countChanged();
    emit vehicleSummariesChanged();
}

void FleetMessageModel::reset()
{
    beginResetModel();
    _entries.clear();
    endResetModel();
    emit wasReset();
    emit countChanged();
    emit vehicleSummariesChanged();
}

void FleetMessageModel::_vehicleAdded(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    (void) connect(vehicle, &Vehicle::statusTextLogged, this,
                   [this, vehicleId = vehicle->id()](int componentId, int severity, const QString& htmlText) {
                       _append(vehicleId, componentId, severity, htmlText);
                   });
    emit vehicleSummariesChanged();
}

void FleetMessageModel::_append(quint32 vehicleId, int componentId, int severity, const QString& htmlText)
{
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));

    Entry entry;
    entry.vehicleId = vehicleId;
    entry.componentId = componentId;
    entry.severity = severity;
    entry.text = htmlText;
    entry.plainText = QString(htmlText)
                          .remove(tags)
                          .replace(QStringLiteral("&lt;"), QStringLiteral("<"))
                          .replace(QStringLiteral("&gt;"), QStringLiteral(">"))
                          .replace(QStringLiteral("&quot;"), QStringLiteral("\""))
                          .replace(QStringLiteral("&#39;"), QStringLiteral("'"))
                          .replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    entry.time = QTime::currentTime();

    beginInsertRows(QModelIndex(), 0, 0);
    _entries.prepend(entry);
    endInsertRows();

    if (_entries.size() > kMaxMessages) {
        const int last = static_cast<int>(_entries.size()) - 1;
        beginRemoveRows(QModelIndex(), last, last);
        _entries.removeLast();
        endRemoveRows();
    }

    emit countChanged();
    emit vehicleSummariesChanged();
}
