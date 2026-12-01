#include "FleetLogDownloader.h"

#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"

QGC_LOGGING_CATEGORY(FleetLogDownloaderLog, "AnalyzeView.FleetLogDownloader")

FleetLogDownloader::FleetLogDownloader(QObject* parent)
    : QObject(parent)
    , _vehicles(new QmlObjectListModel(this))
{}

void FleetLogDownloader::downloadLatestFlight()
{
    qCDebug(FleetLogDownloaderLog) << "not implemented";
}

void FleetLogDownloader::cancel()
{
    qCDebug(FleetLogDownloaderLog) << "not implemented";
}

FleetLogVehicle::FleetLogVehicle(QObject* parent)
    : QObject(parent)
{}
