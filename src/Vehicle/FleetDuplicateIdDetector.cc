#include "FleetDuplicateIdDetector.h"

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(FleetDuplicateIdLog, "Vehicle.FleetDuplicateIdDetector")

FleetDuplicateIdDetector::FleetDuplicateIdDetector(QObject* parent)
    : QObject(parent)
{}

bool FleetDuplicateIdDetector::isDuplicate(int sysId) const
{
    return _duplicateIds.contains(sysId);
}

bool FleetDuplicateIdDetector::HeartbeatCounter::add(quint8 sequence, qint64 msecs)
{
    Q_UNUSED(sequence);
    Q_UNUSED(msecs);
    qCDebug(FleetDuplicateIdLog) << "not implemented";
    return false;
}
