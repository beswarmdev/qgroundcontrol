#include "FleetLogDownloaderTest.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QLocale>
#include <QtCore/QRegularExpression>
#include <QtNetwork/QTcpServer>
#include <QtNetwork/QTcpSocket>
#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"
#include "FleetLogDownloader.h"
#include "MockLink.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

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

UT_REGISTER_TEST(FleetLogDownloaderTest, TestLabel::Integration, TestLabel::Vehicle)
