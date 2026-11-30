#include "FleetMessageModel.h"

#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(FleetMessageModelLog, "Vehicle.FleetMessageModel")

FleetMessageModel::FleetMessageModel(MultiVehicleManager* manager)
    : QAbstractListModel(manager)
    , _manager(manager)
{}

int FleetMessageModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }

    return static_cast<int>(_entries.size());
}

QVariant FleetMessageModel::data(const QModelIndex& /*index*/, int /*role*/) const
{
    return QVariant();
}

QHash<int, QByteArray> FleetMessageModel::roleNames() const
{
    return {
        {VehicleIdRole, "vehicleId"}, {ComponentIdRole, "componentId"}, {SeverityRole, "severity"},
        {TextRole, "text"},           {PlainTextRole, "plainText"},     {TimeRole, "time"},
    };
}

QVariantList FleetMessageModel::vehicleSummaries() const
{
    return {};
}

QList<int> FleetMessageModel::knownVehicleIds() const
{
    return {};
}

void FleetMessageModel::clearAll()
{
    qCDebug(FleetMessageModelLog) << "not implemented";
}

void FleetMessageModel::clearVehicle(int /*vehicleId*/)
{
    qCDebug(FleetMessageModelLog) << "not implemented";
}

void FleetMessageModel::reset()
{
    qCDebug(FleetMessageModelLog) << "not implemented";
}

void FleetMessageModel::_vehicleAdded(Vehicle* /*vehicle*/)
{
    qCDebug(FleetMessageModelLog) << "not implemented";
}

void FleetMessageModel::_append(quint32 /*vehicleId*/, int /*componentId*/, int /*severity*/,
                                const QString& /*htmlText*/)
{}
