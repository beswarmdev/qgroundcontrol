#include "FleetRestartController.h"

#include <QtCore/QTimer>

#include "AppMessages.h"
#include "FleetDuplicateIdDetector.h"
#include "FleetGeoController.h"
#include "FleetMessageModel.h"
#include "FleetOperatorLog.h"
#include "LinkInterface.h"
#include "LinkManager.h"
#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"

QGC_LOGGING_CATEGORY(FleetRestartControllerLog, "Vehicle.FleetRestartController")

FleetRestartController::FleetRestartController(QObject* parent)
    : QObject(parent)
    , _pollTimer(new QTimer(this))
{
    _pollTimer->setInterval(kPollIntervalMs);
    (void) connect(_pollTimer, &QTimer::timeout, this, &FleetRestartController::_pollVehicles);
}

void FleetRestartController::restartAll()
{
    if (_restarting) {
        qCDebug(FleetRestartControllerLog) << "restart already running";
        return;
    }

    _restarting = true;
    emit restartingChanged();
    emit restartStarted();

    // Dynamic links (auto-connect, UDP listeners) come back by themselves
    _reconnectConfigs.clear();
    const QList<SharedLinkInterfacePtr> links = LinkManager::instance()->links();
    for (const SharedLinkInterfacePtr& link : links) {
        if (!link) {
            continue;
        }

        const SharedLinkConfigurationPtr config = link->linkConfiguration();
        if (config && !config->isDynamic()) {
            _reconnectConfigs.append(config);
        }
    }

    LinkManager::instance()->setConnectionsSuspended(tr("Restarting"));
    LinkManager::instance()->disconnectAll();

    _waitClock.start();
    _pollTimer->start();
}

void FleetRestartController::_pollVehicles()
{
    if (!_restarting) {
        return;
    }

    if (MultiVehicleManager::instance()->vehicles()->count() == 0) {
        _finish();
        return;
    }

    if (_waitClock.elapsed() >= kVehicleRemovalTimeoutMs) {
        qCWarning(FleetRestartControllerLog) << "vehicles still connected after" << kVehicleRemovalTimeoutMs << "ms";
        _finish();
    }
}

void FleetRestartController::_finish()
{
    _pollTimer->stop();

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    manager->clearVehicleAudioMutes();
    manager->fleetMessages()->reset();
    manager->duplicateDetector()->reset();
    FleetGeoController::forgetSent();

    LinkManager::instance()->setConnectionsAllowed();
    int reconnected = 0;
    for (SharedLinkConfigurationPtr& config : _reconnectConfigs) {
        if (!config->link() && LinkManager::instance()->createConnectedLink(config)) {
            reconnected++;
        }
    }
    _reconnectConfigs.clear();

    _restarting = false;
    emit restartingChanged();
    FleetOperatorLog::instance()->record(QStringLiteral("Restart All"), {}, tr("all vehicles forgotten"));
    emit restartFinished(reconnected);
    QGC::showAppMessage(
        tr("All vehicles forgotten. Vehicles that are still transmitting will show up again by themselves."));
    qCDebug(FleetRestartControllerLog) << "links reconnected:" << reconnected;
}
