#include "FleetRtlLayers.h"

#include <cmath>

#include <QtCore/QCoreApplication>
#include <QtQml/QJSEngine>

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(FleetRtlLayersLog, "Vehicle.FleetRtlLayers")

FleetRtlLayers::FleetRtlLayers(QObject* parent)
    : QObject(parent)
{}

FleetRtlLayers* FleetRtlLayers::instance()
{
    static FleetRtlLayers* const layers = new FleetRtlLayers(QCoreApplication::instance());
    return layers;
}

FleetRtlLayers* FleetRtlLayers::create(QQmlEngine*, QJSEngine*)
{
    FleetRtlLayers* const layers = instance();
    QJSEngine::setObjectOwnership(layers, QJSEngine::CppOwnership);
    return layers;
}

void FleetRtlLayers::enable(double baseM, double stepM)
{
    Q_UNUSED(baseM);
    Q_UNUSED(stepM);
    qCDebug(FleetRtlLayersLog) << "not implemented";
}

void FleetRtlLayers::disable()
{
    qCDebug(FleetRtlLayersLog) << "not implemented";
}

double FleetRtlLayers::layerFor(int sysId) const
{
    Q_UNUSED(sysId);
    return std::nan("");
}
