#pragma once

#include <functional>

#include <QtCore/QElapsedTimer>
#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QPair>
#include <QtCore/QString>
#include <QtCore/QVariantList>
#include <QtCore/QVariantMap>
#include <QtCore/QtNumeric>
#include <QtPositioning/QGeoCoordinate>
#include <QtQmlIntegration/QtQmlIntegration>

class QJSEngine;
class QQmlEngine;
class QTimer;

Q_DECLARE_LOGGING_CATEGORY(FleetProximityMonitorLog)

/// Distance between every pair of vehicles; raises the proximity alert (BeSwarmFleetSettings.proximity*)
class FleetProximityMonitor : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    /// [{ vehicleA, vehicleB, distance }] in alert, closest first (vehicleA < vehicleB)
    Q_PROPERTY(QVariantList alertPairs READ alertPairs NOTIFY alertPairsChanged)
    /// "<id>": { vehicleId: closest other id, distance: metres, inAlert: bool }, only for vehicles with a position
    Q_PROPERTY(QVariantMap nearest READ nearest NOTIFY nearestChanged)

public:
    struct Sample
    {
        int vehicleId = 0;
        QGeoCoordinate coordinate;  ///< horizontal position
        double altitudeAmsl = qQNaN();
        bool underway = false;
        bool commLost = false;
    };

    static FleetProximityMonitor* instance();
    static FleetProximityMonitor* create(QQmlEngine*, QJSEngine*);

    QVariantList alertPairs() const;
    QVariantMap nearest() const;

    static double distance3D(const QGeoCoordinate& a, double amslA, const QGeoCoordinate& b, double amslB);
    /// The core of evaluate(): public so that tests can feed it positions. nowMs: a clock that never goes back
    void evaluateSamples(const QList<Sample>& samples, qint64 nowMs);
    /// Replaces the speech output in tests
    void setSpeakerForTest(std::function<void(const QString&)> speaker);

    static constexpr int kIntervalMs = 500;
    static constexpr double kHysteresisM = 0.5;
    static constexpr int kSpeakIntervalMs = 5000;

signals:
    void alertPairsChanged();
    void nearestChanged();
    void pairEntered(int vehicleA, int vehicleB, double distance);
    void pairLeft(int vehicleA, int vehicleB, double closestDistance);

private:
    friend class FleetProximityMonitorTest;

    struct Alert
    {
        double distance = 0;
        double closest = 0;  ///< Smallest distance since the pair entered the alert
    };

    explicit FleetProximityMonitor(QObject* parent = nullptr);

    void _evaluate();  ///< timer: builds the samples from MultiVehicleManager and calls evaluateSamples
    void _speak(const QString& text);

    QTimer* _timer = nullptr;
    /// The time of the evaluations, so that a step of the wall clock does not silence the repeated speech
    QElapsedTimer _clock;
    QMap<QPair<int, int>, Alert> _alerts;  ///< Key: (vehicleA, vehicleB), vehicleA < vehicleB
    QVariantList _alertPairs;
    QVariantMap _nearest;
    qint64 _lastSpokenMs = 0;
    bool _spoken = false;  ///< Something was said in the alert that is going on
    std::function<void(const QString&)> _speaker;
};
