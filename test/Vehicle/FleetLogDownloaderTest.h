#pragma once

#include <QtCore/QTemporaryDir>

#include "FleetTestBase.h"

class FleetLogDownloader;
class FleetLogVehicle;

/// FleetLogDownloader against MockLink ArduCopter vehicles and a local HTTP server that plays the SBC
class FleetLogDownloaderTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;

    void _testSbcFilesOverHttp();
    void _testNoSbcAddressIsSkipped();
    void _testBinFromSbcSkipsMavlinkDownload();
    void _testTlogWithoutRecording();

private:
    static FleetLogVehicle* _row(const FleetLogDownloader& downloader, int index);
    /// The files in <root>/<flight folder>/Vehicle_<id>/<part>/
    QStringList _files(const QString& root, int vehicleId, const QString& part) const;
};
