#include "FleetGoNoGoModel.h"

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(FleetGoNoGoLog, "Vehicle.FleetGoNoGoModel")

FleetGoNoGoModel::FleetGoNoGoModel(QObject* parent)
    : QAbstractListModel(parent)
{}

int FleetGoNoGoModel::rowCount(const QModelIndex& parent) const
{
    Q_UNUSED(parent);
    return 0;
}

QVariant FleetGoNoGoModel::data(const QModelIndex& index, int role) const
{
    Q_UNUSED(index);
    Q_UNUSED(role);
    return {};
}

QHash<int, QByteArray> FleetGoNoGoModel::roleNames() const
{
    return {
        {VehicleIdRole, "vehicleId"},
        {ColorRole, "color"},
        {ResultRole, "result"},
        {ChecksRole, "checks"},
    };
}

QStringList FleetGoNoGoModel::checkKeys() const
{
    return {
        QStringLiteral("link"), QStringLiteral("id"),      QStringLiteral("firmware"), QStringLiteral("sbc"),
        QStringLiteral("gps"),  QStringLiteral("battery"), QStringLiteral("sensors"),  QStringLiteral("arming"),
        QStringLiteral("home"), QStringLiteral("params"),  QStringLiteral("fence"),    QStringLiteral("rally"),
    };
}

void FleetGoNoGoModel::refresh()
{
    qCDebug(FleetGoNoGoLog) << "not implemented";
}
