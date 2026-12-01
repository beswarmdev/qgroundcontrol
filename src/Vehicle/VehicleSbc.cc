#include "VehicleSbc.h"

#include "QGCLoggingCategory.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(VehicleSbcLog, "Vehicle.VehicleSbc")

VehicleSbc::VehicleSbc(Vehicle* vehicle)
    : QObject(vehicle)
    , _vehicle(vehicle)
{}

void VehicleSbc::handleMessage(const mavlink_message_t& message)
{
    Q_UNUSED(message);
    qCDebug(VehicleSbcLog) << "not implemented";
}

void VehicleSbc::setLastMessage(const QString& text)
{
    if (_lastMessage != text) {
        _lastMessage = text;
        emit lastMessageChanged();
    }
}

void VehicleSbc::startScript()
{
    qCDebug(VehicleSbcLog) << "not implemented";
}

void VehicleSbc::stopScript()
{
    qCDebug(VehicleSbcLog) << "not implemented";
}

void VehicleSbc::restartScript()
{
    qCDebug(VehicleSbcLog) << "not implemented";
}

void VehicleSbc::reboot()
{
    qCDebug(VehicleSbcLog) << "not implemented";
}
