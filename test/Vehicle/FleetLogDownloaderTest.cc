#include "FleetLogDownloaderTest.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QLocale>
#include <QtCore/QRegularExpression>
#include <QtCore/QTimer>
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>
#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"
#include "FleetLogDownloader.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

namespace {

using LogState = FleetLogVehicle::State;

/// A web server that lists and serves a few files, like `python -m http.server` on the SBC
class FleetLogTestServer : public QObject
{
public:
    explicit FleetLogTestServer(const QMap<QString, QByteArray>& files)
        : _files(files)
    {
        connect(&_server, &QTcpServer::newConnection, this, [this]() {
            while (QTcpSocket* const socket = _server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket]() { _answer(socket); });
                connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            }
        });
        _server.listen(QHostAddress::LocalHost);
    }

    bool listening() const { return _server.isListening(); }

    QString url() const { return QStringLiteral("http://127.0.0.1:%1/").arg(_server.serverPort()); }

private:
    void _answer(QTcpSocket* socket)
    {
        const QByteArray request = socket->readAll();
        if (!request.contains("\r\n\r\n")) {
            return;
        }

        const QList<QByteArray> parts = request.left(request.indexOf("\r\n")).split(' ');
        const QByteArray method = parts.value(0);
        const QString path = QString::fromUtf8(parts.value(1));

        QByteArray body;
        int status = 200;
        if (path == QStringLiteral("/")) {
            body = "<html><body>";
            for (auto it = _files.cbegin(); it != _files.cend(); ++it) {
                body += "<a href=\"" + it.key().toUtf8() + "\">" + it.key().toUtf8() + "</a>\n";
            }
            body += "<a href=\"sub/\">sub/</a></body></html>";
        } else if (_files.contains(path.mid(1))) {
            body = _files.value(path.mid(1));
        } else {
            status = 404;
        }

        const QString modified =
            QLocale::c().toString(QDateTime::currentDateTimeUtc(), QStringLiteral("ddd, dd MMM yyyy HH:mm:ss 'GMT'"));
        QByteArray response = "HTTP/1.1 " + QByteArray::number(status) + (status == 200 ? " OK" : " Not Found") +
                              "\r\nContent-Length: " + QByteArray::number(body.size()) +
                              "\r\nLast-Modified: " + modified.toUtf8() + "\r\nConnection: close\r\n\r\n";
        if (method != "HEAD") {
            response += body;
        }
        socket->write(response);
        socket->disconnectFromHost();
    }

    QTcpServer _server;
    QMap<QString, QByteArray> _files;
};

QString flightFolder(const QString& root)
{
    const QStringList folders = QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    return folders.isEmpty() ? QString() : QDir(root).filePath(folders.first());
}

}  // namespace

void FleetLogDownloaderTest::init()
{
    FleetTestBase::init();

    // A MockLink without log files answers the log list in a way the controller warns about
    ignoreLogMessage("AnalyzeView.OnboardLogController", QtWarningMsg,
                     QRegularExpression(QStringLiteral("out-of-bound index|Too many errors retreiving log list")));
    ignoreLogMessage("Comms.MockLink.MockLink", QtWarningMsg,
                     QRegularExpression(QStringLiteral("_handleLogRequestList cannot handle partial requests")));
}

void FleetLogDownloaderTest::_letTimersRun()
{
    QTimer timer;
    timer.setSingleShot(true);
    QSignalSpy elapsed(&timer, &QTimer::timeout);
    timer.start(1200);
    QVERIFY(elapsed.wait(5000));
}

FleetLogVehicle* FleetLogDownloaderTest::_row(const FleetLogDownloader& downloader, int index)
{
    return qobject_cast<FleetLogVehicle*>(downloader.vehicles()->get(index));
}

QStringList FleetLogDownloaderTest::_files(const QString& root, int vehicleId, const QString& part) const
{
    const QString folder = flightFolder(root);
    return QDir(QDir(folder).filePath(QStringLiteral("Vehicle_%1/%2").arg(vehicleId).arg(part)))
        .entryList(QDir::Files, QDir::Name);
}

void FleetLogDownloaderTest::_testSbcFilesOverHttp()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    FleetLogTestServer server({{QStringLiteral("a.log"), "x"}});
    QVERIFY(server.listening());
    QTemporaryDir root;
    QVERIFY(root.isValid());

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    const int sysId = static_cast<int>(vehicle->id());
    BeSwarmFleetSettings::instance()->setSbcLogUrlOverride(sysId, server.url());

    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();
    QVERIFY(downloader.busy());
    QCOMPARE(downloader.vehicles()->count(), 1);

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3 * FleetLogDownloader::kListTimeoutMs);
    BeSwarmFleetSettings::instance()->setSbcLogUrlOverride(sysId, QString());
    QVERIFY(!downloader.busy());

    QCOMPARE(_row(downloader, 0)->sbcState(), LogState::Done);
    QCOMPARE(_files(root.path(), sysId, QStringLiteral("sbc")), QStringList{QStringLiteral("a.log")});
    QFile file(QDir(flightFolder(root.path())).filePath(QStringLiteral("Vehicle_%1/sbc/a.log").arg(sysId)));
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), QByteArray("x"));
    QVERIFY(_files(root.path(), sysId, QStringLiteral("autopilot")).isEmpty());
}

void FleetLogDownloaderTest::_testNoSbcAddressIsSkipped()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    QTemporaryDir root;
    QVERIFY(root.isValid());
    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);

    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3 * FleetLogDownloader::kListTimeoutMs);
    QCOMPARE(_row(downloader, 0)->sbcState(), LogState::Skipped);
    QCOMPARE(_row(downloader, 0)->sbcText(), QStringLiteral("no SBC log address"));
    QVERIFY(_row(downloader, 0)->autopilotState() != LogState::Waiting);
}

void FleetLogDownloaderTest::_testBinFromSbcSkipsMavlinkDownload()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    FleetLogTestServer server({{QStringLiteral("00012.BIN"), "bin"}, {QStringLiteral("a.log"), "x"}});
    QVERIFY(server.listening());
    QTemporaryDir root;
    QVERIFY(root.isValid());

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    const int sysId = static_cast<int>(vehicle->id());
    BeSwarmFleetSettings::instance()->setSbcLogUrlOverride(sysId, server.url());

    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3 * FleetLogDownloader::kListTimeoutMs);
    BeSwarmFleetSettings::instance()->setSbcLogUrlOverride(sysId, QString());

    QCOMPARE(_row(downloader, 0)->autopilotState(), LogState::Done);
    QVERIFY(_row(downloader, 0)->autopilotText().endsWith(QStringLiteral(" · via SBC")));
    QCOMPARE(_files(root.path(), sysId, QStringLiteral("autopilot")), QStringList{QStringLiteral("00012.BIN")});
    QCOMPARE(_files(root.path(), sysId, QStringLiteral("sbc")), QStringList{QStringLiteral("a.log")});
}

void FleetLogDownloaderTest::_testTlogWithoutRecording()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    QTemporaryDir root;
    QVERIFY(root.isValid());
    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);

    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3 * FleetLogDownloader::kListTimeoutMs);
    QVERIFY(!downloader.tlogDone());
    QCOMPARE(downloader.tlogText(), QStringLiteral("no telemetry log is being recorded"));
}

void FleetLogDownloaderTest::_testOnlySimpleFileNamesAreDownloaded()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // What the listing offers becomes a file name here, so nothing may lead out of the vehicle's folder
    FleetLogTestServer server({{QStringLiteral("ok.log"), "x"},
                               {QStringLiteral("../x"), "1"},
                               {QStringLiteral("..%2Fx"), "2"},
                               {QStringLiteral("a%2F..%2Fb.log"), "3"},
                               {QStringLiteral("sub%5Cevil.log"), "4"},
                               {QStringLiteral("c%3Aevil.log"), "5"},
                               {QStringLiteral("http://127.0.0.2/other.log"), "6"}});
    QVERIFY(server.listening());
    QTemporaryDir root;
    QVERIFY(root.isValid());

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    const int sysId = static_cast<int>(vehicle->id());
    BeSwarmFleetSettings::instance()->setSbcLogUrlOverride(sysId, server.url());

    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3 * FleetLogDownloader::kListTimeoutMs);
    BeSwarmFleetSettings::instance()->setSbcLogUrlOverride(sysId, QString());

    QCOMPARE(_files(root.path(), sysId, QStringLiteral("sbc")), QStringList{QStringLiteral("ok.log")});
    QCOMPARE(QDir(root.path()).entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot).size(), 1);
    QCOMPARE(QDir(flightFolder(root.path())).entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot),
             QStringList{QStringLiteral("Vehicle_%1").arg(sysId)});
}

void FleetLogDownloaderTest::_testSameFlightIsNotOverwritten()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    FleetLogTestServer server({{QStringLiteral("a.log"), "x"}});
    QVERIFY(server.listening());
    QTemporaryDir root;
    QVERIFY(root.isValid());

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    const int sysId = static_cast<int>(vehicle->id());
    BeSwarmFleetSettings::instance()->setSbcLogUrlOverride(sysId, server.url());

    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 3 * FleetLogDownloader::kListTimeoutMs);
    const QString first = downloader.folder();
    QVERIFY(QFile::exists(QDir(first).filePath(QStringLiteral("Vehicle_%1/sbc/a.log").arg(sysId))));

    // The flight without a time stamp gets the same folder name again within the minute
    downloader.downloadLatestFlight();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 3 * FleetLogDownloader::kListTimeoutMs);
    BeSwarmFleetSettings::instance()->setSbcLogUrlOverride(sysId, QString());

    QVERIFY(downloader.folder() != first);
    QCOMPARE(QDir(root.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size(), 2);
    QVERIFY(QFile::exists(QDir(first).filePath(QStringLiteral("Vehicle_%1/sbc/a.log").arg(sysId))));
}

void FleetLogDownloaderTest::_testCancelDuringListingStartsNoDownload()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    QTemporaryDir root;
    QVERIFY(root.isValid());
    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);
    MockLink* const link = _link(vehicle);
    QVERIFY(link);

    // A mute vehicle keeps the listing open, with the link's communication lost detection switched off
    link->setCommLost(true);
    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();
    QCOMPARE(_row(downloader, 0)->autopilotState(), LogState::Listing);
    QVERIFY(!vehicle->vehicleLinkManager()->communicationLostEnabled());

    downloader.cancel();
    QVERIFY(!downloader.busy());
    QCOMPARE(finished.count(), 1);
    QVERIFY(downloader.folder().isEmpty());
    QVERIFY(vehicle->vehicleLinkManager()->communicationLostEnabled());
    QCOMPARE(_row(downloader, 0)->autopilotState(), LogState::Skipped);

    link->setCommLost(false);
    _letTimersRun();
    QVERIFY(!downloader.busy());
    QVERIFY(downloader.folder().isEmpty());
    QVERIFY(QDir(root.path()).entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot).isEmpty());
    QCOMPARE(finished.count(), 1);
}

void FleetLogDownloaderTest::_testVehicleRemovedWhileListing()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    QTemporaryDir root;
    QVERIFY(root.isValid());
    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);
    const quint32 vehicleId = vehicle->id();
    MockLink* const link = _link(vehicle);
    QVERIFY(link);

    link->setCommLost(true);
    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();
    QCOMPARE(_row(downloader, 0)->autopilotState(), LogState::Listing);

    link->disconnect();
    QTRY_VERIFY_WITH_TIMEOUT(MultiVehicleManager::instance()->getVehicleById(vehicleId) == nullptr,
                             TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, TestTimeout::longMs());
    QVERIFY(!downloader.busy());
    QCOMPARE(_row(downloader, 0)->autopilotState(), LogState::Failed);
    QCOMPARE(_row(downloader, 0)->autopilotText(), QStringLiteral("Vehicle disconnected"));

    // The controller's timers must not reach for the vehicle that is gone
    _letTimersRun();
    QCOMPARE(finished.count(), 1);
}

void FleetLogDownloaderTest::_testVehicleRemovedWhileDownloading()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    // The PX4 MockLink lists its simulated log in a way the controller accepts; the ArduPilot one does not
    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_PX4);
    QVERIFY(vehicle);
    const quint32 vehicleId = vehicle->id();
    MockLink* const link = _link(vehicle);
    QVERIFY(link);

    FleetLogDownloader downloader;
    downloader.setRootForTest(root.path());
    QSignalSpy finished(&downloader, &FleetLogDownloader::finished);
    downloader.downloadLatestFlight();

    // The log list is answered; the vehicle goes mute as the transfer starts, so it is still running when it leaves
    FleetLogVehicle* const row = _row(downloader, 0);
    bool downloading = false;
    const QMetaObject::Connection watch = connect(row, &FleetLogVehicle::changed, this, [&]() {
        if (!downloading && (row->autopilotState() == LogState::Downloading)) {
            downloading = true;
            link->setCommLost(true);
        }
    });
    QTRY_VERIFY_WITH_TIMEOUT(downloading, TestTimeout::longMs());
    QObject::disconnect(watch);
    QVERIFY(downloader.busy());

    link->disconnect();
    QTRY_VERIFY_WITH_TIMEOUT(MultiVehicleManager::instance()->getVehicleById(vehicleId) == nullptr,
                             TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, TestTimeout::longMs());
    QCOMPARE(row->autopilotState(), LogState::Failed);
    QCOMPARE(row->autopilotText(), QStringLiteral("Vehicle disconnected"));

    _letTimersRun();
    QCOMPARE(finished.count(), 1);
}

UT_REGISTER_TEST(FleetLogDownloaderTest, TestLabel::Integration, TestLabel::Vehicle)
