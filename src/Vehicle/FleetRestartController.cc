#include "FleetRestartController.h"

#include <QtCore/QTimer>

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(FleetRestartControllerLog, "Vehicle.FleetRestartController")

FleetRestartController::FleetRestartController(QObject* parent)
    : QObject(parent)
    , _pollTimer(new QTimer(this))
{
    _pollTimer->setInterval(kPollIntervalMs);
}

void FleetRestartController::restartAll()
{
    qCDebug(FleetRestartControllerLog) << "not implemented";
}

void FleetRestartController::_pollVehicles() {}

void FleetRestartController::_finish() {}
