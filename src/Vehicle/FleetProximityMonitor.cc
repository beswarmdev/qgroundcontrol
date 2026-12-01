#include "FleetProximityMonitor.h"

#include <algorithm>
#include <cmath>

#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QSet>
#include <QtCore/QTimer>
#include <QtQml/QJSEngine>

#include "AudioOutput.h"
#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FactGroup.h"
#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

QGC_LOGGING_CATEGORY(FleetProximityMonitorLog, "Vehicle.FleetProximityMonitor")

namespace {

/// A vehicle without a position, an altitude or a link is left out of every pair
bool proximityUsable(const FleetProximityMonitor::Sample& sample)
{
    return sample.coordinate.isValid() && !std::isnan(sample.altitudeAmsl) && !sample.commLost;
}

}  // namespace

FleetProximityMonitor::FleetProximityMonitor(QObject* parent)
    : QObject(parent)
    , _timer(new QTimer(this))
{
    _timer->setInterval(kIntervalMs);
    (void) connect(_timer, &QTimer::timeout, this, &FleetProximityMonitor::_evaluate);
    _timer->start();
}

FleetProximityMonitor* FleetProximityMonitor::instance()
{
    static FleetProximityMonitor* const monitor = new FleetProximityMonitor(QCoreApplication::instance());
    return monitor;
}

FleetProximityMonitor* FleetProximityMonitor::create(QQmlEngine*, QJSEngine*)
{
    FleetProximityMonitor* const monitor = instance();
    QJSEngine::setObjectOwnership(monitor, QJSEngine::CppOwnership);
    return monitor;
}

QVariantList FleetProximityMonitor::alertPairs() const
{
    return _alertPairs;
}

QVariantMap FleetProximityMonitor::nearest() const
{
    return _nearest;
}

double FleetProximityMonitor::distance3D(const QGeoCoordinate& a, double amslA, const QGeoCoordinate& b, double amslB)
{
    if (!a.isValid() || !b.isValid() || std::isnan(amslA) || std::isnan(amslB)) {
        return qQNaN();
    }

    const double horizontal = a.distanceTo(b);
    const double vertical = amslA - amslB;
    return std::sqrt((horizontal * horizontal) + (vertical * vertical));
}

void FleetProximityMonitor::evaluateSamples(const QList<Sample>& samples, qint64 nowMs)
{
    const BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const bool enabled = settings->proximityAlertEnabled();
    const double radius = settings->proximityRadiusM();

    QList<Sample> usable;
    for (const Sample& sample : samples) {
        if (proximityUsable(sample)) {
            usable.append(sample);
        }
    }
    std::sort(usable.begin(), usable.end(), [](const Sample& a, const Sample& b) { return a.vehicleId < b.vehicleId; });

    QMap<int, QPair<int, double>> closestOf;  ///< id → (closest other id, distance)
    QMap<QPair<int, int>, Alert> alerts;
    QList<QPair<int, int>> entered;
    for (qsizetype i = 0; i < usable.size(); i++) {
        for (qsizetype j = i + 1; j < usable.size(); j++) {
            const Sample& a = usable.at(i);
            const Sample& b = usable.at(j);
            if (a.vehicleId == b.vehicleId) {
                continue;
            }

            const double distance = distance3D(a.coordinate, a.altitudeAmsl, b.coordinate, b.altitudeAmsl);
            for (const auto& [id, otherId] :
                 {std::pair(a.vehicleId, b.vehicleId), std::pair(b.vehicleId, a.vehicleId)}) {
                const auto closest = closestOf.constFind(id);
                if ((closest == closestOf.cend()) || (distance < closest->second)) {
                    closestOf.insert(id, qMakePair(otherId, distance));
                }
            }

            // Two vehicles on the ground side by side are no danger
            if (!enabled || (!a.underway && !b.underway)) {
                continue;
            }

            const QPair<int, int> key(a.vehicleId, b.vehicleId);
            const auto previous = _alerts.constFind(key);
            if (previous != _alerts.cend()) {
                if (distance <= (radius + kHysteresisM)) {
                    alerts.insert(key, Alert{distance, qMin(previous->closest, distance)});
                }
            } else if (distance < radius) {
                alerts.insert(key, Alert{distance, distance});
                entered.append(key);
            }
        }
    }

    QList<QPair<QPair<int, int>, double>> left;
    for (auto it = _alerts.cbegin(); it != _alerts.cend(); ++it) {
        if (!alerts.contains(it.key())) {
            left.append(qMakePair(it.key(), it->closest));
        }
    }
    _alerts = alerts;

    QList<QPair<int, int>> ordered = _alerts.keys();
    std::stable_sort(ordered.begin(), ordered.end(), [this](const QPair<int, int>& a, const QPair<int, int>& b) {
        return _alerts.value(a).distance < _alerts.value(b).distance;
    });
    QVariantList pairs;
    QSet<int> inAlert;
    for (const QPair<int, int>& key : std::as_const(ordered)) {
        pairs.append(QVariantMap{
            {QStringLiteral("vehicleA"), key.first},
            {QStringLiteral("vehicleB"), key.second},
            {QStringLiteral("distance"), _alerts.value(key).distance},
        });
        inAlert.insert(key.first);
        inAlert.insert(key.second);
    }

    QVariantMap nearest;
    for (auto it = closestOf.cbegin(); it != closestOf.cend(); ++it) {
        nearest.insert(QString::number(it.key()), QVariantMap{
                                                      {QStringLiteral("vehicleId"), it->first},
                                                      {QStringLiteral("distance"), it->second},
                                                      {QStringLiteral("inAlert"), inAlert.contains(it.key())},
                                                  });
    }

    if (_alertPairs != pairs) {
        _alertPairs = pairs;
        emit alertPairsChanged();
    }
    if (_nearest != nearest) {
        _nearest = nearest;
        emit nearestChanged();
    }

    for (const auto& [key, closest] : std::as_const(left)) {
        qCDebug(FleetProximityMonitorLog) << "pair left:" << key.first << key.second << "closest:" << closest;
        emit pairLeft(key.first, key.second, closest);
    }
    for (const QPair<int, int>& key : std::as_const(entered)) {
        const double distance = _alerts.value(key).distance;
        qCDebug(FleetProximityMonitorLog) << "pair entered:" << key.first << key.second << "distance:" << distance;
        emit pairEntered(key.first, key.second, distance);
    }

    if (_alerts.isEmpty()) {
        _spoken = false;
        return;
    }
    if (!entered.isEmpty() || !_spoken || ((nowMs - _lastSpokenMs) >= kSpeakIntervalMs)) {
        const QPair<int, int>& closestPair = ordered.first();
        _speak(tr("Vehicle %1 and vehicle %2 too close").arg(closestPair.first).arg(closestPair.second));
        _lastSpokenMs = nowMs;
        _spoken = true;
    }
}

void FleetProximityMonitor::setSpeakerForTest(std::function<void(const QString&)> speaker)
{
    _speaker = std::move(speaker);
}

void FleetProximityMonitor::_speak(const QString& text)
{
    if (_speaker) {
        _speaker(text);
        return;
    }

    // Only the application's own mute silences it: the per-vehicle mute does not apply
    AudioOutput::instance()->say(text);
}

void FleetProximityMonitor::_evaluate()
{
    QList<Sample> samples;
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; vehicles && (i < vehicles->count()); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (!vehicle) {
            continue;
        }

        Sample sample;
        sample.vehicleId = static_cast<int>(vehicle->id());
        sample.coordinate = vehicle->coordinate();
        const Fact* const amsl = vehicle->vehicleFactGroup()->getFact(QStringLiteral("altitudeAMSL"));
        sample.altitudeAmsl = amsl ? amsl->rawValue().toDouble() : qQNaN();
        sample.underway = vehicle->underway();
        sample.commLost = vehicle->vehicleLinkManager()->communicationLost();
        samples.append(sample);
    }

    evaluateSamples(samples, QDateTime::currentMSecsSinceEpoch());
}
