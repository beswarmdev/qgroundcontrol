#include "FleetFlightRecorder.h"

#include <QtCore/QCoreApplication>
#include <QtQml/QJSEngine>

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(FleetFlightRecorderLog, "Vehicle.FleetFlightRecorder")

FleetFlightRecorder::FleetFlightRecorder(QObject* parent)
    : QObject(parent)
{}

FleetFlightRecorder* FleetFlightRecorder::instance()
{
    static FleetFlightRecorder* const recorder = new FleetFlightRecorder(QCoreApplication::instance());
    return recorder;
}

FleetFlightRecorder* FleetFlightRecorder::create(QQmlEngine*, QJSEngine*)
{
    FleetFlightRecorder* const recorder = instance();
    QJSEngine::setObjectOwnership(recorder, QJSEngine::CppOwnership);
    return recorder;
}

bool FleetFlightRecorder::flightActive() const
{
    return false;
}

QStringList FleetFlightRecorder::savedFlights() const
{
    return {};
}

QVariantMap FleetFlightRecorder::loadFlight(const QString& fileName) const
{
    Q_UNUSED(fileName);
    return {};
}

bool FleetFlightRecorder::exportCsv(const QString& fileName, const QString& path) const
{
    Q_UNUSED(fileName);
    Q_UNUSED(path);
    return false;
}

QString FleetFlightRecorder::folder() const
{
    return {};
}

void FleetFlightRecorder::saveIncompleteFlight() {}
