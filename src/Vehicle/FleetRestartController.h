#pragma once

#include <QtCore/QElapsedTimer>
#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtQmlIntegration/QtQmlIntegration>

#include "LinkConfiguration.h"

class QTimer;

Q_DECLARE_LOGGING_CATEGORY(FleetRestartControllerLog)

/// Makes the application forget every vehicle: disconnects every link and connects the links again
class FleetRestartController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool restarting READ restarting NOTIFY restartingChanged)

public:
    explicit FleetRestartController(QObject* parent = nullptr);

    Q_INVOKABLE void restartAll();

    bool restarting() const { return _restarting; }

    static constexpr int kVehicleRemovalTimeoutMs = 10000;
    static constexpr int kPollIntervalMs = 100;

signals:
    void restartingChanged();
    void restartStarted();
    void restartFinished(int reconnectedLinks);

private:
    void _pollVehicles();
    void _finish();

    bool _restarting = false;
    QList<SharedLinkConfigurationPtr> _reconnectConfigs;
    QTimer* _pollTimer = nullptr;
    QElapsedTimer _waitClock;
};
