#pragma once

#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtQmlIntegration/QtQmlIntegration>

class QJSEngine;
class QQmlEngine;

Q_DECLARE_LOGGING_CATEGORY(FleetRtlLayersLog)

/// Gives every vehicle its own RTL altitude (RTL_ALT_M) and puts the old values back when turned off
class FleetRtlLayers : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    static FleetRtlLayers* instance();
    static FleetRtlLayers* create(QQmlEngine*, QJSEngine*);

    bool enabled() const { return _enabled; }

    bool busy() const { return _busy; }

    Q_INVOKABLE void enable(double baseM, double stepM);
    Q_INVOKABLE void disable();
    /// Layer altitude of the vehicle in metres; NaN when it has none
    Q_INVOKABLE double layerFor(int sysId) const;

    static constexpr int kWriteTimeoutMs = 5000;

signals:
    void enabledChanged();
    void busyChanged();
    void layersChanged();
    void finished(int succeeded, int failed);

private:
    explicit FleetRtlLayers(QObject* parent = nullptr);

    bool _enabled = false;
    bool _busy = false;
};
