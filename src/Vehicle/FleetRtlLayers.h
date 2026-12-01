#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QStringList>
#include <QtQmlIntegration/QtQmlIntegration>

class QJSEngine;
class QQmlEngine;
class Vehicle;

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

    bool busy() const { return _pending > 0; }

    Q_INVOKABLE void enable(double baseM, double stepM);
    Q_INVOKABLE void disable();
    /// Layer altitude of the vehicle in metres; NaN when it has none
    Q_INVOKABLE double layerFor(int sysId) const;
    /// RTL_ALT_M the vehicle holds now, in metres; NaN when it is not connected or has no such parameter
    Q_INVOKABLE double currentAltitude(int sysId) const;

#ifdef QGC_UNITTEST_BUILD
    /// Forgets the layers without touching any vehicle
    void resetForTest();
    /// Starts over from what the settings hold, as the program does when it starts
    void reloadForTest();
#endif

    static constexpr int kWriteTimeoutMs = 5000;

signals:
    void enabledChanged();
    void busyChanged();
    void layersChanged();
    void finished(int succeeded, int failed);

private:
    explicit FleetRtlLayers(QObject* parent = nullptr);

    struct Job
    {
        int sysId = 0;
        double meters = 0;
        bool restore = false;  ///< Puts the stored altitude back instead of setting a layer
    };

    void _vehicleAdded(Vehicle* vehicle);
    void _vehicleReady(Vehicle* vehicle);
    void _whenReady(Vehicle* vehicle);
    void _loadSettings();
    int _indexFor(int sysId) const;
    void _run(const QList<Job>& jobs);
    void _write(const Job& job);
    void _jobFinished(const Job& job, bool succeeded, const QString& reason);
    void _setEnabled(bool enabled);

    bool _enabled = false;
    int _pending = 0;
    int _succeeded = 0;
    int _failed = 0;
    QStringList _failures;
    QList<int> _batchIds;
    double _baseM = 20;
    double _stepM = 5;
    QMap<int, int> _indexes;  ///< Layer index of each vehicle id, this session
};
