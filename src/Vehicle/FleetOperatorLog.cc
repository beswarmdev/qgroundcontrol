#include "FleetOperatorLog.h"

#include <QtCore/QCoreApplication>
#include <QtQml/QJSEngine>

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(FleetOperatorLogLog, "Vehicle.FleetOperatorLog")

FleetOperatorLog::FleetOperatorLog(QObject* parent)
    : QAbstractListModel(parent)
{}

FleetOperatorLog* FleetOperatorLog::instance()
{
    static FleetOperatorLog* const log = new FleetOperatorLog(QCoreApplication::instance());
    return log;
}

FleetOperatorLog* FleetOperatorLog::create(QQmlEngine*, QJSEngine*)
{
    FleetOperatorLog* const log = instance();
    QJSEngine::setObjectOwnership(log, QJSEngine::CppOwnership);
    return log;
}

int FleetOperatorLog::rowCount(const QModelIndex& parent) const
{
    Q_UNUSED(parent);
    return 0;
}

QVariant FleetOperatorLog::data(const QModelIndex& index, int role) const
{
    Q_UNUSED(index);
    Q_UNUSED(role);
    return {};
}

QHash<int, QByteArray> FleetOperatorLog::roleNames() const
{
    return {
        {TimeRole, "time"},
        {ActionRole, "action"},
        {VehiclesRole, "vehicles"},
        {ResultRole, "result"},
    };
}

void FleetOperatorLog::record(const QString& action, const QList<int>& vehicleIds, const QString& result)
{
    Q_UNUSED(action);
    Q_UNUSED(vehicleIds);
    Q_UNUSED(result);
    qCDebug(FleetOperatorLogLog) << "not implemented";
}

void FleetOperatorLog::recordFromQml(const QString& action, const QVariantList& vehicleIds, const QString& result)
{
    Q_UNUSED(action);
    Q_UNUSED(vehicleIds);
    Q_UNUSED(result);
    qCDebug(FleetOperatorLogLog) << "not implemented";
}

QString FleetOperatorLog::exportCsv(const QString& path) const
{
    Q_UNUSED(path);
    qCDebug(FleetOperatorLogLog) << "not implemented";
    return {};
}
