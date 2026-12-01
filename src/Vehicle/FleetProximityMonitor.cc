#include "FleetProximityMonitor.h"

#include <QtCore/QCoreApplication>
#include <QtQml/QJSEngine>

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(FleetProximityMonitorLog, "Vehicle.FleetProximityMonitor")

FleetProximityMonitor::FleetProximityMonitor(QObject* parent)
    : QObject(parent)
{}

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
    return {};
}

QVariantMap FleetProximityMonitor::nearest() const
{
    return {};
}

double FleetProximityMonitor::distance3D(const QGeoCoordinate& a, double amslA, const QGeoCoordinate& b, double amslB)
{
    Q_UNUSED(a);
    Q_UNUSED(amslA);
    Q_UNUSED(b);
    Q_UNUSED(amslB);
    return 0.0;
}

void FleetProximityMonitor::evaluateSamples(const QList<Sample>& samples, qint64 nowMs)
{
    Q_UNUSED(samples);
    Q_UNUSED(nowMs);
}

void FleetProximityMonitor::setSpeakerForTest(std::function<void(const QString&)> speaker)
{
    Q_UNUSED(speaker);
}

void FleetProximityMonitor::_evaluate() {}
