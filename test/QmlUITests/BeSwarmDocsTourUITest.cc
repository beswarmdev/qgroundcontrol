#include "BeSwarmDocsTourUITest.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QRegularExpression>
#include <QtCore/QScopeGuard>
#include <QtCore/QTextStream>
#include <QtCore/QTime>
#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>
#include <QtPositioning/QGeoCoordinate>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

#include "AppSettings.h"
#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FactGroup.h"
#include "FleetCommandController.h"
#include "FleetDuplicateIdDetector.h"
#include "FleetFlightRecorder.h"
#include "FleetParameterCompareModel.h"
#include "FleetParameterProfiles.h"
#include "FleetProximityMonitor.h"
#include "FleetRtlLayers.h"
#include "FlightMapSettings.h"
#include "GeoFenceController.h"
#include "LogEntry.h"
#include "LogManager.h"
#include "MissionController.h"
#include "MockConfiguration.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "PlanMasterController.h"
#include "QGCMapEngine.h"
#include "QGCMapUrlEngine.h"
#include "QGCNetworkHelper.h"
#include "QGeoTileFetcherQGC.h"
#include "QmlObjectListModel.h"
#include "RallyPointController.h"
#include "SettingsManager.h"
#include "UnitTestTileGenerator.h"
#include "Vehicle.h"
#include "VehicleReadiness.h"
#include "VehicleSbc.h"

UT_REGISTER_TEST_STANDALONE(BeSwarmDocsTourUITest, TestLabel::Integration)

namespace {

constexpr const char* kDocsTourShotsDirVariable = "BESWARM_DOCS_SHOTS_DIR";

/// The screens of the guide, in a fixed order: the number in each file name is the position in this list, so a new
/// screen goes at the end and the existing file names keep their numbers.
const QStringList kDocsTourScreens = {
    QStringLiteral("menu-principal"),
    QStringLiteral("painel-solo"),
    QStringLiteral("mapa-cores"),
    QStringLiteral("painel-opcoes"),
    QStringLiteral("painel-grupos"),
    QStringLiteral("painel-sbc"),
    QStringLiteral("painel-motivos-armar"),
    QStringLiteral("fleet-goNoGo"),
    QStringLiteral("fleet-messages"),
    QStringLiteral("painel-mavsysid-repetido"),
    QStringLiteral("fleet-parameters"),
    QStringLiteral("parametros-comparar"),
    QStringLiteral("parametros-definir-em-todos"),
    QStringLiteral("fleet-parameterProfiles"),
    QStringLiteral("config-beswarm-fleet"),
    QStringLiteral("config-beswarm-fleet-proximidade"),
    QStringLiteral("config-fly-view"),
    QStringLiteral("fleet-fleetSettings"),
    QStringLiteral("fleet-restartAll"),
    QStringLiteral("fleet-fleetMission"),
    QStringLiteral("plan-fleet-mission"),
    QStringLiteral("plan-bloqueio"),
    QStringLiteral("fleet-fenceRally"),
    QStringLiteral("plan-fence-rally"),
    QStringLiteral("painel-confirmacao"),
    QStringLiteral("painel-voando-cards"),
    QStringLiteral("painel-voando-tabela"),
    QStringLiteral("painel-720p"),
    QStringLiteral("painel-modo-para-todos"),
    QStringLiteral("fleet-flightStatus"),
    QStringLiteral("proximidade"),
    QStringLiteral("fim-de-voo"),
    QStringLiteral("fleet-flightSummary-tabela"),
    QStringLiteral("fleet-flightSummary-linha-do-tempo"),
    QStringLiteral("fleet-operatorLog"),
    QStringLiteral("fleet-fleetLogs"),
};

constexpr int kDocsTourWidth = 1600;
constexpr int kDocsTourHeight = 900;
constexpr int kDocsTourSmallWidth = 1280;
constexpr int kDocsTourSmallHeight = 720;

/// Room around the subject of a cut image, in window points.
constexpr qreal kDocsTourCropMargin = 40.0;
constexpr QSizeF kDocsTourMapCrop(560.0, 360.0);
constexpr QSize kDocsTourBoardSize(1300, 320);
constexpr double kDocsTourIconZoom = 19.0;
constexpr double kDocsTourProximityZoom = 19.0;

/// An image is still once its thumbnail stops changing for this long.
constexpr int kDocsTourStillMs = 1000;
constexpr int kDocsTourTileWaitMs = 15000;
constexpr QSize kDocsTourThumbSize(160, 90);

/// QImage quality 0 is the strongest PNG compression.
constexpr int kDocsTourPngQuality = 0;

/// The grey swissTLM3D map of swisstopo, the Swiss federal mapping office: open data that may be published with the
/// credit "© swisstopo", over Zurich, where the MockLink vehicles start. The grey keeps the fleet colors in front, and
/// its PNG tiles keep the screenshots small (the JPEG tiles of the other maps and aerial imagery take the images past
/// the size budget of the guide); its tiles go up to zoom 19.
constexpr const char* kDocsTourMapProvider = "CustomURL";
constexpr const char* kDocsTourMapType = "Custom";
constexpr const char* kDocsTourTileUrl =
    "https://wmts.geo.admin.ch/1.0.0/ch.swisstopo.swisstlm3d-karte-grau/default/current/3857/{z}/{x}/{y}.png";
constexpr double kDocsTourProbeLatitude = 47.3977;
constexpr double kDocsTourProbeLongitude = 8.5456;
constexpr int kDocsTourProbeZoom = 17;
constexpr int kDocsTourForcedTileMisses = 1000000;

/// The windows show the save folder, so it sits at the root of the drive, away from the name of the user.
constexpr const char* kDocsTourSaveFolderName = "BeSwarmDocsTour";
constexpr const char* kDocsTourNotesFolderName = "BeSwarmDocsTour-notes";

constexpr quint32 kDocsTourFirstId = 128;
constexpr quint32 kDocsTourSecondId = 129;
constexpr quint32 kDocsTourDuplicateId = 77;
constexpr quint64 kDocsTourFirstBoardUid = 0x1111;
constexpr quint64 kDocsTourSecondBoardUid = 0x2222;

/// A flight mode a vehicle on the ground really reports, instead of the "Unknown" of a fresh MockLink.
const QString kDocsTourGroundMode = QStringLiteral("Loiter");

const QString kDocsTourParameter = QStringLiteral("WP_SPD");
const QString kDocsTourParameterSearch = QStringLiteral("WP_");
const QString kDocsTourProfileName = QStringLiteral("Survey");

/// Go/No-Go limits that the simulator passes: MockLink reports 70-85 % message loss, 8 satellites and HDOP 3.0, and its
/// battery drains one percent a second.
constexpr double kDocsTourLinkLossWarnPct = 95.0;
constexpr double kDocsTourLinkLossFailPct = 99.0;
constexpr int kDocsTourMinSatellites = 8;
constexpr int kDocsTourWarnSatellites = 6;
constexpr double kDocsTourMaxHdop = 3.5;
constexpr double kDocsTourFailHdop = 5.0;
constexpr int kDocsTourBatteryWarnPct = 30;
constexpr int kDocsTourBatteryFailPct = 15;

/// An ArduCopter MockLink with its onboard computer, the system id \a systemId and the board uid \a boardUid.
MockLink* docsTourArduCopter(quint32 systemId, quint64 boardUid = 0)
{
    auto* const config = new MockConfiguration(QStringLiteral("ArduCopter MockLink"));
    config->setFirmwareType(MAV_AUTOPILOT_ARDUPILOTMEGA);
    config->setVehicleType(MAV_TYPE_QUADROTOR);
    config->setSystemId(systemId);
    config->setBoardUid(boardUid);
    config->setCompanionParams(true);
    return MockLink::startMockLink(config);
}

double docsTourAltitudeAmsl(Vehicle* vehicle)
{
    const Fact* const amsl = vehicle->vehicleFactGroup()->getFact(QStringLiteral("altitudeAMSL"));
    return amsl ? amsl->rawValue().toDouble() : qQNaN();
}

/// Where the popup \a popup sits in window coordinates.
QRectF docsTourPopupRect(const QObject* popup)
{
    if (!popup) {
        return QRectF();
    }
    const auto* const parentItem = qobject_cast<const QQuickItem*>(popup->property("parent").value<QObject*>());
    const QPointF topLeft =
        parentItem ? parentItem->mapToScene(QPointF(popup->property("x").toReal(), popup->property("y").toReal()))
                   : QPointF();
    return QRectF(topLeft, QSizeF(popup->property("width").toReal(), popup->property("height").toReal()));
}

/// The nearest Flickable that holds \a item.
QQuickItem* docsTourFlickableOf(QQuickItem* item)
{
    for (QQuickItem* ancestor = item ? item->parentItem() : nullptr; ancestor; ancestor = ancestor->parentItem()) {
        if (ancestor->inherits("QQuickFlickable")) {
            return ancestor;
        }
    }
    return nullptr;
}

/// True when the two thumbnails differ in no more than one pixel in two hundred.
bool docsTourThumbsMatch(const QImage& before, const QImage& after)
{
    if (before.isNull() || (before.size() != after.size())) {
        return false;
    }
    qsizetype changed = 0;
    for (int y = 0; y < before.height(); y++) {
        const auto* const lineBefore = reinterpret_cast<const QRgb*>(before.constScanLine(y));
        const auto* const lineAfter = reinterpret_cast<const QRgb*>(after.constScanLine(y));
        for (int x = 0; x < before.width(); x++) {
            const QRgb a = lineBefore[x];
            const QRgb b = lineAfter[x];
            const int delta =
                std::max({qAbs(qRed(a) - qRed(b)), qAbs(qGreen(a) - qGreen(b)), qAbs(qBlue(a) - qBlue(b))});
            if (delta > 24) {
                changed++;
            }
        }
    }
    return changed <= (qsizetype(before.width()) * before.height() / 200);
}

}  // namespace

void BeSwarmDocsTourUITest::init()
{
    QmlUITestBase::init();

    _screen.clear();
    _captured.clear();
    _failures.clear();
    _realTiles = false;
    _cachedTiles = 0;
    _saveFolder.clear();

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    _savedTarget = settings->target();
    _savedOffsetMode = settings->missionOffsetMode();
    _savedStepX = settings->missionStepX();
    _savedStepY = settings->missionStepY();
    _savedStepZ = settings->missionStepZ();
    _savedProximityEnabled = settings->proximityAlertEnabled();
    _savedProximityRadius = settings->proximityRadiusM();
    _savedCurrentProfile = settings->currentProfile();
    _savedSbcLogUrlTemplate = settings->sbcLogUrlTemplate();
    _savedLinkLossWarnPct = settings->linkLossWarnPct();
    _savedLinkLossFailPct = settings->linkLossFailPct();
    _savedMinSatellites = settings->minSatellites();
    _savedWarnSatellites = settings->warnSatellites();
    _savedMaxHdop = settings->maxHdop();
    _savedFailHdop = settings->failHdop();
    _savedBatteryWarnPct = settings->batteryWarnPct();
    _savedBatteryFailPct = settings->batteryFailPct();

    // The defaults of the product, which the guide describes
    settings->setTarget(QStringLiteral("all"));
    settings->setProximityAlertEnabled(true);
    settings->setProximityRadiusM(BeSwarmFleetSettings::kDefaultProximityRadiusM);
    settings->setMissionOffsetMode(QStringLiteral("step"));
    settings->setMissionStepX(0.0);
    settings->setMissionStepY(0.0);
    settings->setMissionStepZ(BeSwarmFleetSettings::kDefaultMissionStepZ);

    // The proximity alert speaks; nothing speaks during the tour
    FleetProximityMonitor::instance()->setSpeakerForTest([](const QString&) {});

    AppSettings* const appSettings = SettingsManager::instance()->appSettings();
    _savedSavePath = appSettings->savePath()->rawValue();
    _savedMultiVehiclePanel = appSettings->enableMultiVehiclePanel()->rawValue();
    _savedMapProvider = SettingsManager::instance()->flightMapSettings()->mapProvider()->rawValue();
    _savedMapType = SettingsManager::instance()->flightMapSettings()->mapType()->rawValue();
    _savedCustomUrl = appSettings->customURL()->rawValue();
}

void BeSwarmDocsTourUITest::cleanup()
{
    QmlUITestBase::cleanup();

    _dumpCapturedLog();
    UnitTestTileGenerator::setForcedMissCount(0);
    SettingsManager::instance()->flightMapSettings()->mapProvider()->setRawValue(_savedMapProvider);
    SettingsManager::instance()->flightMapSettings()->mapType()->setRawValue(_savedMapType);
    SettingsManager::instance()->appSettings()->customURL()->setRawValue(_savedCustomUrl);

    FleetParameterProfiles::instance()->remove(kDocsTourProfileName);

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setTarget(_savedTarget);
    settings->setMissionOffsetMode(_savedOffsetMode);
    settings->setMissionStepX(_savedStepX);
    settings->setMissionStepY(_savedStepY);
    settings->setMissionStepZ(_savedStepZ);
    settings->setProximityAlertEnabled(_savedProximityEnabled);
    settings->setProximityRadiusM(_savedProximityRadius);
    settings->setCurrentProfile(_savedCurrentProfile);
    settings->setSbcLogUrlTemplate(_savedSbcLogUrlTemplate);
    settings->setLinkLossWarnPct(_savedLinkLossWarnPct);
    settings->setLinkLossFailPct(_savedLinkLossFailPct);
    settings->setMinSatellites(_savedMinSatellites);
    settings->setWarnSatellites(_savedWarnSatellites);
    settings->setMaxHdop(_savedMaxHdop);
    settings->setFailHdop(_savedFailHdop);
    settings->setBatteryWarnPct(_savedBatteryWarnPct);
    settings->setBatteryFailPct(_savedBatteryFailPct);
    FleetProximityMonitor::instance()->setSpeakerForTest({});

    AppSettings* const appSettings = SettingsManager::instance()->appSettings();
    appSettings->savePath()->setRawValue(_savedSavePath);
    appSettings->enableMultiVehiclePanel()->setRawValue(_savedMultiVehiclePanel);
    if (!_saveFolder.isEmpty()) {
        (void) QDir(_saveFolder).removeRecursively();
        _saveFolder.clear();
    }
}

void BeSwarmDocsTourUITest::_tour()
{
#ifndef Q_OS_WIN
    QSKIP("Windows only: the save folder of the tour sits at the root of the drive");
#endif
    _outDir = qEnvironmentVariable(kDocsTourShotsDirVariable);
    if (_outDir.isEmpty()) {
        QSKIP("BESWARM_DOCS_SHOTS_DIR names no folder for the screenshots");
    }
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }
    QVERIFY2(QDir().mkpath(_outDir), qPrintable(_outDir));
    _notesDir = QDir::temp().filePath(QString::fromLatin1(kDocsTourNotesFolderName));
    QVERIFY2(QDir().mkpath(_notesDir), qPrintable(_notesDir));
    // A save folder left by an earlier run fails the tour before any image of the guide is deleted
    if (!_useSaveFolder()) {
        return;
    }
    _clearShotsFolder();

    // The window is moved and resized past what the screen allows, which Windows reports
    ignoreLogMessage("default", QtWarningMsg,
                     QRegularExpression(QStringLiteral("^QWindowsWindow::setGeometry: Unable to set geometry")));
    // Takeoff makes the vehicles airborne, which creates QGCPressure and warns on hosts without a pressure backend
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Failed to connect to pressure backend")));
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Error Initializing Pressure Sensor")));
    // The fresh links of the flight replace vehicles that were still asking for these streams
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_SET_MESSAGE_INTERVAL message: "
                                                       "(EXTENDED_SYS_STATE|HOME_POSITION)")));

    // The upstream multi-vehicle panel takes the room the fleet panel needs to keep one vehicle whole in a short window
    SettingsManager::instance()->appSettings()->enableMultiVehiclePanel()->setRawValue(false);

    _useRealMapTiles();
    const QMetaObject::Connection tileTotals = connect(
        getQGCMapEngine(), &QGCMapEngine::updateTotals, this,
        [this](quint32 totalTiles, quint64, quint32, quint64) { _cachedTiles = qMax(_cachedTiles, totalTiles); });

    startUI();
    if (!QTest::currentTestFailed()) {
        const auto teardown = qScopeGuard([this] {
            _disconnectFleet();
            // Late tile replies must not outlive the map
            UnitTestTileGenerator::setForcedMissCount(0);
            (void) _stillImage(_window, kDocsTourTileWaitMs);
            closeUIWindow();
            destroyUIEngine();
        });
        (void) _resize(kDocsTourWidth, kDocsTourHeight);
        _controller = qobject_cast<FleetCommandController*>(_window->property("fleetController").value<QObject*>());
        (void) _check(_controller, QStringLiteral("main window has the fleet controller"));

        if (_connectFleet()) {
            _sectionMainMenu();
            _sectionGroundPanel();
            _sectionOptionsAndGroups();
            _sectionSbc();
            _sectionArmReasons();
            _sectionFenceRally();
            _sectionGoNoGo();
            _sectionDuplicateId();
            _sectionParameters();
            _sectionSettings();
            _sectionRestartAll();

            // MockLink drains its battery one percent a second from the start of its link, so the flight gets two
            // fresh links with the same ids, before the mission is planned (the Plan view asks what to do with a plan
            // when the vehicle changes)
            _startScreen(QStringLiteral("fresh links for the flight"));
            _clearPlan();
            _disconnectFleet();
            if (_connectFleet()) {
                _sectionMission();
                _sectionStartMissionConfirm();
                _sectionTakeoffAndPanel();
                _sectionFlightStatus();
                _sectionProximity();
                _sectionFlightEnd();
                _sectionAfterFlightWindows();
            }
        }
        _note(QStringLiteral("===== tour done"));
    }

    disconnect(tileTotals);
    _note(QStringLiteral("map tiles: %1, %2 tiles in the cache")
              .arg(_realTiles ? QStringLiteral("downloaded") : QStringLiteral("simulator placeholders"))
              .arg(_cachedTiles));

    for (const QString& slug : kDocsTourScreens) {
        if (!_captured.contains(slug)) {
            _failures.append(QStringLiteral("%1: not captured").arg(slug));
        }
    }
    if (!_failures.isEmpty()) {
        QFAIL(qPrintable(QStringLiteral("Screens of the guide failed:\n%1").arg(_failures.join(QLatin1Char('\n')))));
    }
}

void BeSwarmDocsTourUITest::_clearShotsFolder()
{
    // Images of an earlier run whose names changed would stay behind
    const QDir dir(_outDir);
    const QRegularExpression shotName(QStringLiteral("^[0-9]{2}-.+\\.png$"));
    for (const QString& name : dir.entryList({QStringLiteral("*.png")}, QDir::Files)) {
        if (shotName.match(name).hasMatch()) {
            (void) QFile::remove(dir.filePath(name));
        }
    }
    (void) QFile::remove(QDir(_notesDir).filePath(QStringLiteral("tour-notes.txt")));
}

bool BeSwarmDocsTourUITest::_useSaveFolder()
{
    // The fleet flights, the operator log and the parameter profile go to this folder, which the windows show
    const QString folder = QDir(QDir::rootPath()).filePath(QString::fromLatin1(kDocsTourSaveFolderName));
    QString problem;
    if (QDir::cleanPath(folder).startsWith(QDir::cleanPath(QDir::homePath()), Qt::CaseInsensitive)) {
        problem = QStringLiteral("the save folder %1 would show the home folder of the user").arg(folder);
    } else if (QDir(folder).exists()) {
        problem = QStringLiteral("%1 exists: remove the folder an earlier run left").arg(folder);
    } else if (!QDir().mkpath(folder)) {
        problem = QStringLiteral("%1 cannot be created").arg(folder);
    }
    if (!problem.isEmpty()) {
        QTest::qFail(qPrintable(problem), __FILE__, __LINE__);
        return false;
    }
    _saveFolder = folder;
    SettingsManager::instance()->appSettings()->savePath()->setRawValue(folder);
    return true;
}

void BeSwarmDocsTourUITest::_useRealMapTiles()
{
    FlightMapSettings* const mapSettings = SettingsManager::instance()->flightMapSettings();
    const QString provider = QString::fromLatin1(kDocsTourMapProvider);
    const QString mapType = QString::fromLatin1(kDocsTourMapType);
    const QString type = QStringLiteral("%1 %2").arg(provider, mapType);
    if (!UrlFactory::getProviderTypes().contains(type)) {
        _note(QStringLiteral("map type '%1' unknown: simulator placeholder tiles").arg(type));
        return;
    }
    SettingsManager::instance()->appSettings()->customURL()->setRawValue(QString::fromLatin1(kDocsTourTileUrl));
    mapSettings->mapProvider()->setRawValue(provider);
    mapSettings->mapType()->setRawValue(mapType);

    // One tile of the map tells whether this host can download them
    const int zoom = kDocsTourProbeZoom;
    const QNetworkRequest request = QGeoTileFetcherQGC::getNetworkRequest(
        UrlFactory::getQtMapIdFromProviderType(type), UrlFactory::long2tileX(type, kDocsTourProbeLongitude, zoom),
        UrlFactory::lat2tileY(type, kDocsTourProbeLatitude, zoom), zoom);
    QNetworkAccessManager network;
    const std::unique_ptr<QNetworkReply> reply(network.get(request));
    const bool finished = QTest::qWaitFor([&reply] { return reply->isFinished(); }, TestTimeout::longMs());
    if (!finished) {
        reply->abort();
    }
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    _realTiles = finished && (reply->error() == QNetworkReply::NoError) && (status >= 200) && (status < 300) &&
                 !reply->readAll().isEmpty() && QGCNetworkHelper::isInternetAvailable();
    _note(QStringLiteral("map '%1': probe of %2 finished=%3 status=%4 %5-> %6")
              .arg(type, request.url().host())
              .arg(finished)
              .arg(status)
              .arg((reply->error() == QNetworkReply::NoError) ? QString()
                                                              : QStringLiteral("error '%1' ").arg(reply->errorString()),
                   _realTiles ? QStringLiteral("real tiles") : QStringLiteral("simulator placeholder tiles")));

    // Every cache miss then goes to the network instead of the synthetic tiles of the unit tests. A tile the server
    // does not deliver in time is fetched again with the next view, and only warns.
    if (_realTiles) {
        UnitTestTileGenerator::setForcedMissCount(kDocsTourForcedTileMisses);
        ignoreLogMessage("QtLocationPlugin.QGeoTiledMapReplyQGC", QtWarningMsg,
                         QRegularExpression(QStringLiteral("Error transferring")));
    }
}

bool BeSwarmDocsTourUITest::_connectFleet()
{
    _first = nullptr;
    _second = nullptr;
    // The first vehicle becomes the active one, without a connection notice. Its state is polled: a signal spy would
    // also catch the late activeVehicleChanged of the vehicles that just left.
    _firstLink = docsTourArduCopter(kDocsTourFirstId);
    Vehicle* first = nullptr;
    const bool firstReady = QTest::qWaitFor(
        [&first] {
            MultiVehicleManager* const manager = MultiVehicleManager::instance();
            first = manager->getVehicleById(kDocsTourFirstId);
            return first && (manager->activeVehicle() == first) && first->isInitialConnectComplete() &&
                   first->parameterManager()->parametersReady();
        },
        TestTimeout::longMs());
    if (!_check(_firstLink && firstReady, QStringLiteral("vehicle %1 connected").arg(kDocsTourFirstId))) {
        return false;
    }
    Vehicle* second = nullptr;
    _connectExtraVehicle([] { return docsTourArduCopter(kDocsTourSecondId); }, _secondLink, second);
    if (!_check(second, QStringLiteral("vehicle %1 connected").arg(kDocsTourSecondId))) {
        return false;
    }
    _first = first;
    _second = second;

    for (Vehicle* const vehicle : {_first, _second}) {
        vehicle->setFlightMode(kDocsTourGroundMode);
    }
    return _check(QTest::qWaitFor(
                      [this] {
                          return (_first->flightMode() == kDocsTourGroundMode) &&
                                 (_second->flightMode() == kDocsTourGroundMode);
                      },
                      TestTimeout::longMs()),
                  QStringLiteral("both vehicles in %1").arg(kDocsTourGroundMode));
}

void BeSwarmDocsTourUITest::_disconnectFleet()
{
    for (const QPointer<MockLink>& link : {_secondLink, _firstLink}) {
        if (link) {
            link->disconnect();
        }
    }
    (void) _check(QTest::qWaitFor(
                      [] {
                          MultiVehicleManager* const manager = MultiVehicleManager::instance();
                          return (manager->vehicles()->count() == 0) && !manager->activeVehicle();
                      },
                      TestTimeout::mediumMs()),
                  QStringLiteral("every vehicle disconnected"));
    _first = nullptr;
    _second = nullptr;
}

void BeSwarmDocsTourUITest::_clearPlan()
{
    QQuickItem* const planView = findItem(_rootItem, QStringLiteral("mainView_plan"));
    auto* const plan =
        planView ? qvariant_cast<PlanMasterController*>(planView->property("_planMasterController")) : nullptr;
    if (_check(plan, QStringLiteral("Plan view has its PlanMasterController"))) {
        plan->removeAll();
    }
}

void BeSwarmDocsTourUITest::_restoreReadiness()
{
    if (!_first) {
        return;
    }
    if (_firstLink) {
        _firstLink->setPrearmCheck(true, true);
    }
    _first->runPrearmChecks();
    // Neither the warning of QGC on the map nor the unread critical message may stay over the next screens
    _first->setPrearmError(QString());
    _first->markMessagesRead();
    (void) _check(QTest::qWaitFor([this] { return _first->readiness()->canArm(); }, TestTimeout::longMs()),
                  QStringLiteral("vehicle %1 ready to arm again").arg(_first->id()));
}

void BeSwarmDocsTourUITest::_dumpCapturedLog()
{
    if (_notesDir.isEmpty()) {
        return;
    }
    QFile file(QDir(_notesDir).filePath(QStringLiteral("tour-log.txt")));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return;
    }
    QTextStream out(&file);
    for (const LogEntry& entry : LogManager::capturedMessages()) {
        out << entry.levelLabel() << " [" << entry.category << "] " << entry.message << '\n';
    }
}

void BeSwarmDocsTourUITest::_startScreen(const QString& slug)
{
    _screen = slug;
    _note(QStringLiteral("===== %1").arg(slug));
    _closeStrayDialogs();
}

void BeSwarmDocsTourUITest::_note(const QString& line)
{
    if (_notesDir.isEmpty()) {
        return;
    }
    QFile file(QDir(_notesDir).filePath(QStringLiteral("tour-notes.txt")));
    if (file.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream(&file) << QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")) << ' ' << line << '\n';
    }
}

bool BeSwarmDocsTourUITest::_check(bool condition, const QString& what)
{
    _note(QStringLiteral("%1 %2").arg(condition ? QStringLiteral("OK  ") : QStringLiteral("FAIL"), what));
    if (!condition) {
        _failures.append(QStringLiteral("%1: %2").arg(_screen.isEmpty() ? QStringLiteral("setup") : _screen, what));
    }
    return condition;
}

bool BeSwarmDocsTourUITest::_resize(int width, int height)
{
    // MainWindowSavedState sets a minimum size that onscreen platforms enforce
    _window->setMinimumWidth(0);
    _window->setMinimumHeight(0);
    // Keep the whole window on the primary screen so that its scale never changes during the tour
    const QRect available = QGuiApplication::primaryScreen()->availableGeometry();
    _window->setPosition(available.topLeft() + QPoint(60, 80));
    _window->resize(width, height);
    const bool resized = QTest::qWaitFor(
        [this, width, height] {
            return (qAbs(_window->width() - width) <= 2) && (qAbs(_window->height() - height) <= 2) &&
                   (qAbs(_rootItem->width() - width) <= 2) && (qAbs(_rootItem->height() - height) <= 2);
        },
        TestTimeout::mediumMs());
    return _check(resized, QStringLiteral("window resized to %1x%2 (is %3x%4, scale %5)")
                               .arg(width)
                               .arg(height)
                               .arg(_window->width())
                               .arg(_window->height())
                               .arg(_window->devicePixelRatio()));
}

QRectF BeSwarmDocsTourUITest::_sceneRect(QQuickItem* item) const
{
    for (QQuickItem* ancestor = item; ancestor; ancestor = ancestor->parentItem()) {
        ancestor->ensurePolished();
    }
    return QRectF(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height()));
}

QRectF BeSwarmDocsTourUITest::_sceneRectOf(const QString& objectName)
{
    QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? _sceneRect(item) : QRectF();
}

QRectF BeSwarmDocsTourUITest::_dialogRect()
{
    QQuickItem* const title = findVisibleItem(_rootItem, QStringLiteral("popupDialog_title"), 0);
    if (!title) {
        return QRectF();
    }
    // The box of the dialog is its largest ancestor below the popup, which covers the window but for its padding
    QRectF box = _sceneRect(title);
    for (QQuickItem* ancestor = title->parentItem(); ancestor && (ancestor != _rootItem);
         ancestor = ancestor->parentItem()) {
        const QRectF rect = _sceneRect(ancestor);
        if ((rect.width() >= _rootItem->width() * 0.95) && (rect.height() >= _rootItem->height() * 0.95)) {
            break;
        }
        box = rect;
    }
    return box;
}

QRectF BeSwarmDocsTourUITest::_cropAround(const QList<QRectF>& rects, qreal margin) const
{
    QRectF united;
    for (const QRectF& rect : rects) {
        if (rect.isValid()) {
            united = united.isValid() ? united.united(rect) : rect;
        }
    }
    const QRectF window(0, 0, _rootItem->width(), _rootItem->height());
    return united.isValid() ? united.adjusted(-margin, -margin, margin, margin).intersected(window) : QRectF();
}

bool BeSwarmDocsTourUITest::_settle(QQuickItem* item)
{
    if (!item) {
        return false;
    }
    const QPointer<QQuickItem> guarded(item);
    QString last;
    int stablePasses = 0;
    return QTest::qWaitFor(
        [&] {
            if (!guarded) {
                return false;
            }
            qreal opacity = 1.0;
            bool visible = true;
            for (QQuickItem* ancestor = guarded; ancestor; ancestor = ancestor->parentItem()) {
                opacity *= ancestor->opacity();
                visible = visible && ancestor->isVisible();
            }
            const QRectF rect = _sceneRect(guarded);
            const QString state = QStringLiteral("%1 %2 %3 %4 %5 %6")
                                      .arg(rect.x())
                                      .arg(rect.y())
                                      .arg(rect.width())
                                      .arg(rect.height())
                                      .arg(opacity)
                                      .arg(visible);
            if (state == last) {
                stablePasses++;
            } else {
                stablePasses = 0;
                last = state;
            }
            return visible && (stablePasses >= 10);
        },
        TestTimeout::mediumMs());
}

QImage BeSwarmDocsTourUITest::_stillImage(QQuickWindow* window, int timeoutMs)
{
    // Map tiles arrive over the network some time after the screen shows
    QImage image;
    QImage lastThumb;
    QElapsedTimer still;
    const bool settled = QTest::qWaitFor(
        [&] {
            image = window->grabWindow();
            if (image.isNull()) {
                return false;
            }
            const QImage thumb = image.scaled(kDocsTourThumbSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                     .convertToFormat(QImage::Format_RGB32);
            if (!docsTourThumbsMatch(lastThumb, thumb)) {
                lastThumb = thumb;
                still.start();
                return false;
            }
            return still.elapsed() >= kDocsTourStillMs;
        },
        timeoutMs);
    if (!settled) {
        _note(QStringLiteral("image of '%1' still changing at the end of the wait").arg(window->objectName()));
    }
    return image;
}

void BeSwarmDocsTourUITest::_grab(const QString& slug, const QString& settleObjectName,
                                  const std::function<QRectF()>& crop, int stillTimeoutMs)
{
    QQuickItem* const settleItem =
        settleObjectName.isEmpty() ? _rootItem : findVisibleItem(_rootItem, settleObjectName, TestTimeout::mediumMs());
    if (!settleItem) {
        _failures.append(QStringLiteral("%1: %2 not visible").arg(slug, settleObjectName));
        _note(QStringLiteral("FAIL grab %1: %2 not visible").arg(slug, settleObjectName));
        return;
    }
    // No control under the mouse, so no hover highlight or tooltip
    QTest::mouseMove(_window, QPoint(-10, -10));
    (void) _settle(settleItem);
    const int timeoutMs =
        (stillTimeoutMs > 0) ? stillTimeoutMs : (_realTiles ? kDocsTourTileWaitMs : TestTimeout::mediumMs());
    const QImage image = _stillImage(_window, timeoutMs);
    _save(slug, image, _window->size(), crop ? crop() : QRectF());
}

void BeSwarmDocsTourUITest::_grabTopLevel(const QString& slug, QQuickWindow* window)
{
    if (!window) {
        _failures.append(QStringLiteral("%1: window not shown").arg(slug));
        return;
    }
    QTest::mouseMove(window, QPoint(-10, -10));
    (void) _settle(window->contentItem());
    _save(slug, _stillImage(window, TestTimeout::mediumMs()), window->size(), QRectF());
}

void BeSwarmDocsTourUITest::_save(const QString& slug, QImage image, const QSize& logicalSize, const QRectF& crop)
{
    const qsizetype number = kDocsTourScreens.indexOf(slug) + 1;
    if ((number == 0) || _captured.contains(slug)) {
        _failures.append(QStringLiteral("%1: not a screen of the guide, or captured twice").arg(slug));
        return;
    }
    if (image.isNull()) {
        _failures.append(QStringLiteral("%1: empty grab").arg(slug));
        return;
    }

    // One image pixel per window point, whatever the scale of the screen the tour runs on
    const QSize grabbed = image.size();
    if (image.size() != logicalSize) {
        image = image.scaled(logicalSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    image.setDevicePixelRatio(1.0);
    if (crop.isValid()) {
        image = image.copy(crop.toAlignedRect().intersected(image.rect()));
    }
    // The windows are opaque: without the alpha channel the files are smaller
    image = image.convertToFormat(QImage::Format_RGB888);

    const QString fileName = QStringLiteral("%1-%2.png").arg(number, 2, 10, QLatin1Char('0')).arg(slug);
    const bool saved = image.save(QDir(_outDir).filePath(fileName), "PNG", kDocsTourPngQuality);
    _note(QStringLiteral("GRAB %1 %2x%3 (grabbed %4x%5, window %6x%7) saved=%8")
              .arg(fileName)
              .arg(image.width())
              .arg(image.height())
              .arg(grabbed.width())
              .arg(grabbed.height())
              .arg(logicalSize.width())
              .arg(logicalSize.height())
              .arg(saved));
    if (saved) {
        _captured.append(slug);
    } else {
        _failures.append(QStringLiteral("%1: %2 not saved").arg(slug, fileName));
    }
}

bool BeSwarmDocsTourUITest::_click(const QString& objectName, int timeoutMs)
{
    QQuickItem* const item = findVisibleItem(_rootItem, objectName, timeoutMs);
    if (!item) {
        return _check(false, QStringLiteral("click %1: not visible").arg(objectName));
    }
    if (!scrollIntoAncestorFlickable(item)) {
        return _check(false, QStringLiteral("click %1: not scrolled into view").arg(objectName));
    }
    return _check(clickButton(objectName), QStringLiteral("click %1").arg(objectName));
}

bool BeSwarmDocsTourUITest::_openView(const QString& viewObjectName)
{
    return _click(QStringLiteral("toolbar_qgcLogo")) && _click(viewObjectName, TestTimeout::mediumMs());
}

bool BeSwarmDocsTourUITest::_goFly()
{
    const auto flyShown = [this] {
        const QQuickItem* const fly = findItem(_rootItem, QStringLiteral("mainView_fly"));
        const QQuickItem* const drawer = findItem(_rootItem, QStringLiteral("mainView_toolDrawer"));
        return fly && fly->isVisible() && !(drawer && drawer->isVisible());
    };
    if (flyShown()) {
        return true;
    }
    if (!_openView(QStringLiteral("toolbar_viewFly"))) {
        return false;
    }
    return _check(QTest::qWaitFor(flyShown, TestTimeout::mediumMs()), QStringLiteral("Fly view shown"));
}

bool BeSwarmDocsTourUITest::_openFleetSection(const QString& key)
{
    if (!findVisibleItem(_rootItem, QStringLiteral("fleetView"), 0)) {
        if (!_openView(QStringLiteral("toolbar_viewFleet"))) {
            return false;
        }
        if (!_check(findVisibleItem(_rootItem, QStringLiteral("fleetView"), TestTimeout::mediumMs()),
                    QStringLiteral("Fleet view shown"))) {
            return false;
        }
    }
    return _click(QStringLiteral("fleetView_nav_") + key);
}

bool BeSwarmDocsTourUITest::_openSettingsPage(const QString& buttonName, const QString& pageName)
{
    if (!findVisibleItem(_rootItem, QStringLiteral("settings_buttonList"), 0) &&
        !_openView(QStringLiteral("toolbar_viewSettings"))) {
        return false;
    }
    QQuickItem* const button = findVisibleItem(_rootItem, buttonName, TestTimeout::mediumMs());
    if (!_check(button, QStringLiteral("%1 listed").arg(buttonName))) {
        return false;
    }
    (void) scrollIntoView(button, QStringLiteral("settings_buttonList"));
    if (!_check(_clickItemAt(button, 0.5, 0.5, buttonName), QStringLiteral("click %1").arg(buttonName))) {
        return false;
    }
    return _check(findVisibleItem(_rootItem, pageName, TestTimeout::mediumMs()),
                  QStringLiteral("%1 shown").arg(pageName));
}

bool BeSwarmDocsTourUITest::_openOptions(const QString& chipObjectName, const QString& optionObjectName)
{
    const auto menuOpen = [this] {
        const QObject* const popup = _window->findChild<QObject*>(QStringLiteral("fleetOptionsPopup"));
        return popup && popup->property("visible").toBool();
    };
    // A click on a chip right after its menu closed is ignored (the press that closes a menu must not reopen it), so
    // click again until the menu opens
    const bool shown = QTest::qWaitFor(
        [&] {
            if (findVisibleItem(_rootItem, optionObjectName, 0)) {
                return true;
            }
            if (!menuOpen()) {
                (void) clickButton(chipObjectName);
            }
            return false;
        },
        TestTimeout::mediumMs());
    return _check(shown, QStringLiteral("%1 opens its menu").arg(chipObjectName));
}

bool BeSwarmDocsTourUITest::_chooseOption(const QString& chipObjectName, const QString& optionObjectName)
{
    if (!_openOptions(chipObjectName, optionObjectName)) {
        return false;
    }
    QQuickItem* const entry = findVisibleItem(_rootItem, optionObjectName, 0);
    return _check(entry && _clickItemAt(entry, 0.5, 0.5, optionObjectName),
                  QStringLiteral("choose %1").arg(optionObjectName));
}

bool BeSwarmDocsTourUITest::_editField(const QString& objectName, const QString& text)
{
    QQuickItem* const field = findVisibleItem(_rootItem, objectName, TestTimeout::shortMs());
    if (field) {
        (void) scrollIntoAncestorFlickable(field);
    }
    return _check(field && field->setProperty("text", text) && QMetaObject::invokeMethod(field, "editingFinished"),
                  QStringLiteral("type '%1' into %2").arg(text, objectName));
}

bool BeSwarmDocsTourUITest::_scrollNearTop(QQuickItem* item)
{
    QQuickItem* const flickable = docsTourFlickableOf(item);
    const auto* const content = flickable ? flickable->property("contentItem").value<QQuickItem*>() : nullptr;
    if (!content) {
        return false;
    }
    const qreal itemY = item->mapToItem(content, QPointF(0, 0)).y();
    const qreal maxY = qMax(0.0, flickable->property("contentHeight").toReal() - flickable->height());
    const qreal contentY = qBound(0.0, itemY - (flickable->height() / 20.0), maxY);
    return flickable->setProperty("contentY", contentY + flickable->property("originY").toReal());
}

void BeSwarmDocsTourUITest::_scrollPanelListsToTop()
{
    // The clicks of earlier screens leave the lists of the fleet panel scrolled down to the vehicle they reached
    for (const QString& name : {QStringLiteral("fleetVehicleList"), QStringLiteral("fleetPanel_table")}) {
        QQuickItem* const item = findVisibleItem(_rootItem, name, 0);
        QQuickItem* const flickable = (item && item->inherits("QQuickFlickable")) ? item : docsTourFlickableOf(item);
        if (flickable) {
            (void) flickable->setProperty("contentY", flickable->property("originY"));
        }
    }
}

QQuickWindow* BeSwarmDocsTourUITest::_openTopLevel(const QString& key, const QString& windowName)
{
    if (!_openFleetSection(key)) {
        return nullptr;
    }
    QQuickWindow* window = nullptr;
    const bool shown = QTest::qWaitFor(
        [&] {
            window = _topLevelWindow(windowName);
            return window && window->isVisible() && window->isExposed();
        },
        TestTimeout::mediumMs());
    return _check(shown, QStringLiteral("%1 shown").arg(windowName)) ? window : nullptr;
}

void BeSwarmDocsTourUITest::_clickWindowItem(QQuickWindow* window, QQuickItem* item)
{
    const QPointF center = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
}

bool BeSwarmDocsTourUITest::_closeTopDialog(const QString& noteLabel)
{
    // Dialogs stack (an app message opens over the window that sent it), and a modal dialog takes the clicks meant
    // for the ones below: the last title in the tree belongs to the dialog on top, and its own buttons close it
    QList<QQuickItem*> titles;
    const std::function<void(QQuickItem*)> collect = [&titles, &collect](QQuickItem* item) {
        if (!item->isVisible()) {
            return;
        }
        if (item->objectName() == QLatin1String("popupDialog_title")) {
            titles.append(item);
        }
        for (QQuickItem* const child : item->childItems()) {
            collect(child);
        }
    };
    collect(_rootItem);
    if (titles.isEmpty()) {
        return false;
    }
    const QPointer<QQuickItem> title = titles.constLast();
    _note(QStringLiteral("%1 '%2'").arg(noteLabel, title->property("text").toString()));
    QQuickItem* button = nullptr;
    for (const QString& name :
         {QStringLiteral("popupDialog_rejectButton"), QStringLiteral("popupDialog_acceptButton")}) {
        for (QQuickItem* const sibling : title->parentItem()->childItems()) {
            if (!button && sibling->isVisible() && (sibling->objectName() == name)) {
                button = sibling;
            }
        }
    }
    if (!button || !_clickItemAt(button, 0.5, 0.5, button->objectName())) {
        return false;
    }
    return QTest::qWaitFor([&title] { return !title || !title->isVisible(); }, TestTimeout::shortMs());
}

void BeSwarmDocsTourUITest::_closeStrayDialogs()
{
    for (int i = 0; (i < 5) && _closeTopDialog(QStringLiteral("STRAY DIALOG")); i++) {
    }
}

void BeSwarmDocsTourUITest::_zoomMapOnVehicles(double zoomLevel)
{
    QQuickItem* const map = findVisibleItem(_rootItem, QStringLiteral("flyViewMap"), TestTimeout::shortMs());
    if (!_check(map, QStringLiteral("Fly view map shown"))) {
        return;
    }
    _savedMapZoom = map->property("zoomLevel");
    _savedMapCenter = map->property("center");
    const QGeoCoordinate first = _first->coordinate();
    const QGeoCoordinate second = _second->coordinate();
    const QGeoCoordinate middle = first.atDistanceAndAzimuth(first.distanceTo(second) / 2.0, first.azimuthTo(second));
    (void) _check(map->setProperty("zoomLevel", zoomLevel) && map->setProperty("center", QVariant::fromValue(middle)),
                  QStringLiteral("map zoomed to %1 on the two vehicles").arg(zoomLevel));
}

void BeSwarmDocsTourUITest::_restoreMapView()
{
    QQuickItem* const map = findVisibleItem(_rootItem, QStringLiteral("flyViewMap"), 0);
    if (map && _savedMapZoom.isValid()) {
        (void) map->setProperty("zoomLevel", _savedMapZoom);
        (void) map->setProperty("center", _savedMapCenter);
    }
    _savedMapZoom.clear();
    _savedMapCenter.clear();
}

QString BeSwarmDocsTourUITest::_itemTexts(const QString& objectName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? _descendantTexts(item).join(QLatin1Char(' ')) : QString();
}

QString BeSwarmDocsTourUITest::_windowItemTexts(QQuickWindow* window, const QString& objectName)
{
    const QQuickItem* const item = window ? findVisibleItem(window->contentItem(), objectName, 0) : nullptr;
    return item ? _descendantTexts(item).join(QString()) : QString();
}

QStringList BeSwarmDocsTourUITest::_descendantTexts(const QQuickItem* item)
{
    QStringList texts;
    if (!item->isVisible()) {
        return texts;
    }
    const QVariant text = item->property("text");
    if (text.isValid() && !text.toString().isEmpty()) {
        texts.append(text.toString());
    }
    for (const QQuickItem* const child : item->childItems()) {
        texts.append(_descendantTexts(child));
    }
    return texts;
}

QQuickItem* BeSwarmDocsTourUITest::_visibleTextItem(QQuickItem* root,
                                                    const std::function<bool(const QString&)>& matches)
{
    if (!root || !root->isVisible()) {
        return nullptr;
    }
    if (matches(root->property("text").toString())) {
        return root;
    }
    for (QQuickItem* const child : root->childItems()) {
        if (QQuickItem* const found = _visibleTextItem(child, matches)) {
            return found;
        }
    }
    return nullptr;
}

QQuickItem* BeSwarmDocsTourUITest::_firstVisibleWithPrefix(QQuickItem* root, const QString& prefix)
{
    if (!root || !root->isVisible()) {
        return nullptr;
    }
    if (root->objectName().startsWith(prefix)) {
        return root;
    }
    for (QQuickItem* const child : root->childItems()) {
        if (QQuickItem* const found = _firstVisibleWithPrefix(child, prefix)) {
            return found;
        }
    }
    return nullptr;
}

QQuickWindow* BeSwarmDocsTourUITest::_topLevelWindow(const QString& objectName)
{
    for (QWindow* const window : QGuiApplication::topLevelWindows()) {
        if (window->objectName() == objectName) {
            return qobject_cast<QQuickWindow*>(window);
        }
    }
    return nullptr;
}

void BeSwarmDocsTourUITest::_connectExtraVehicle(const std::function<MockLink*()>& factory, QPointer<MockLink>& linkOut,
                                                 Vehicle*& vehicleOut)
{
    linkOut = nullptr;
    vehicleOut = nullptr;

    const int connectedCount = MultiVehicleManager::instance()->vehicles()->count();
    expectAppMessage(QRegularExpression(QStringLiteral("Connected to Vehicle [0-9]+")));
    linkOut = factory();
    QVERIFY(linkOut);
    const quint32 vehicleId = linkOut->vehicleId();
    QTRY_VERIFY_WITH_TIMEOUT(MultiVehicleManager::instance()->getVehicleById(vehicleId), TestTimeout::longMs());
    verifyExpectedLogMessage();
    // The connection notice is a modal dialog that would swallow the clicks of the tour
    QVERIFY2(acceptDialog(TestTimeout::mediumMs()), "Connection notice not shown");
    Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(vehicleId);
    QTRY_VERIFY_WITH_TIMEOUT(vehicle->isInitialConnectComplete(), TestTimeout::longMs());
    QTRY_VERIFY_WITH_TIMEOUT(vehicle->parameterManager()->parametersReady(), TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->vehicles()->count(), connectedCount + 1,
                              TestTimeout::shortMs());
    vehicleOut = vehicle;
}

void BeSwarmDocsTourUITest::_disconnectExtraVehicle(const QPointer<MockLink>& link, int remainingCount)
{
    if (link) {
        link->disconnect();
    }
    (void) _check(
        QTest::qWaitFor(
            [remainingCount] { return MultiVehicleManager::instance()->vehicles()->count() == remainingCount; },
            TestTimeout::mediumMs()),
        QStringLiteral("%1 vehicles left after a disconnect").arg(remainingCount));
}

void BeSwarmDocsTourUITest::_sectionMainMenu()
{
    _startScreen(QStringLiteral("menu-principal"));
    if (!_click(QStringLiteral("toolbar_qgcLogo"))) {
        return;
    }
    QQuickItem* const fleet = findVisibleItem(_rootItem, QStringLiteral("toolbar_viewFleet"), TestTimeout::mediumMs());
    QQuickItem* const version =
        _visibleTextItem(_rootItem, [](const QString& text) { return text.endsWith(QStringLiteral(" Version")); });
    if (_check(fleet && version, QStringLiteral("menu with the Fleet entry and the version of the app"))) {
        _grab(QStringLiteral("menu-principal"), QStringLiteral("toolbar_viewFleet"), [this, fleet, version] {
            const QRectF menu = _sceneRect(fleet->parentItem()).united(_sceneRect(version));
            return QRectF(0, 0, menu.right() + kDocsTourCropMargin, menu.bottom() + (2 * kDocsTourCropMargin));
        });
    }
    (void) _click(QStringLiteral("toolbar_viewFly"));
    (void) _goFly();
}

void BeSwarmDocsTourUITest::_sectionGroundPanel()
{
    _startScreen(QStringLiteral("painel-solo"));
    if (!_goFly() || !_check(findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs()),
                             QStringLiteral("fleet panel shown"))) {
        return;
    }
    for (const Vehicle* const vehicle : {_first, _second}) {
        const QString dotName = QStringLiteral("fleetSbcDot_%1").arg(vehicle->id());
        (void) _check(QTest::qWaitFor(
                          [this, &dotName] {
                              const QQuickItem* const dot = findVisibleItem(_rootItem, dotName, 0);
                              return dot && (dot->property("sbcStatus").toString() == QStringLiteral("running"));
                          },
                          TestTimeout::longMs()),
                      QStringLiteral("SBC of vehicle %1 running").arg(vehicle->id()));
    }
    _scrollPanelListsToTop();
    _grab(QStringLiteral("painel-solo"), QStringLiteral("flyViewFleetPanel"));

    _startScreen(QStringLiteral("mapa-cores"));
    _zoomMapOnVehicles(kDocsTourIconZoom);
    const QString firstIcon = QStringLiteral("vehicleMapIcon_%1").arg(_first->id());
    const QString secondIcon = QStringLiteral("vehicleMapIcon_%1").arg(_second->id());
    if (_check(findVisibleItem(_rootItem, secondIcon, TestTimeout::mediumMs()),
               QStringLiteral("both vehicle icons on the map"))) {
        _grab(QStringLiteral("mapa-cores"), firstIcon, [this, &firstIcon, &secondIcon] {
            const QPoint center = _sceneRectOf(firstIcon).united(_sceneRectOf(secondIcon)).center().toPoint();
            const QPointF halfSize(kDocsTourMapCrop.width() / 2.0, kDocsTourMapCrop.height() / 2.0);
            return QRectF(QPointF(center) - halfSize, kDocsTourMapCrop);
        });
    }
    _restoreMapView();
}

void BeSwarmDocsTourUITest::_sectionOptionsAndGroups()
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const auto restore = qScopeGuard([this, settings] {
        settings->setVehicleGroup(static_cast<int>(_first->id()), QString());
        settings->setVehicleGroup(static_cast<int>(_second->id()), QString());
        // Layers write RTL_ALT_M on the vehicles; "Same altitude" puts the old values back
        FleetRtlLayers* const layers = FleetRtlLayers::instance();
        if (layers->enabled()) {
            layers->disable();
        }
        (void) _check(
            QTest::qWaitFor([layers] { return !layers->enabled() && !layers->busy(); }, TestTimeout::longMs()),
            QStringLiteral("RTL layers off"));
    });
    const auto panelAnd = [this](const QRectF& rect) {
        return _cropAround({_sceneRectOf(QStringLiteral("flyViewFleetPanel")), rect}, kDocsTourCropMargin);
    };

    _startScreen(QStringLiteral("painel-opcoes"));
    if (!_goFly()) {
        return;
    }
    _scrollPanelListsToTop();
    if (!_openOptions(QStringLiteral("fleetTargetChip"), QStringLiteral("fleetOption_target_all"))) {
        return;
    }
    _grab(QStringLiteral("painel-opcoes"), QStringLiteral("fleetEditGroupsButton"), [this, &panelAnd] {
        return panelAnd(docsTourPopupRect(_window->findChild<QObject*>(QStringLiteral("fleetOptionsPopup"))));
    });

    _startScreen(QStringLiteral("painel-grupos"));
    const QString groupsTitle = QStringLiteral("Fleet groups");
    if (!_click(QStringLiteral("fleetEditGroupsButton")) ||
        !_check(waitForDialog(groupsTitle, TestTimeout::mediumMs()), QStringLiteral("groups dialog shown"))) {
        return;
    }
    (void) _click(QStringLiteral("fleetGroup_%1_A").arg(_first->id()));
    (void) _click(QStringLiteral("fleetGroup_%1_B").arg(_second->id()));
    (void) _check(QTest::qWaitFor(
                      [this, settings] {
                          return (settings->vehicleGroup(static_cast<int>(_first->id())) == QStringLiteral("A")) &&
                                 (settings->vehicleGroup(static_cast<int>(_second->id())) == QStringLiteral("B"));
                      },
                      TestTimeout::shortMs()),
                  QStringLiteral("vehicles in groups A and B"));
    (void) _check(rejectDialog(), QStringLiteral("groups dialog closed"));

    // Every vehicle returns at its own altitude
    if (!_chooseOption(QStringLiteral("fleetReturnChip"), QStringLiteral("fleetOption_return_layers"))) {
        return;
    }
    FleetRtlLayers* const layers = FleetRtlLayers::instance();
    (void) _check(QTest::qWaitFor([layers] { return layers->enabled() && !layers->busy(); }, TestTimeout::longMs()),
                  QStringLiteral("RTL layers written"));
    (void) _check(QTest::qWaitFor(
                      [this] {
                          return _itemTexts(QStringLiteral("fleetLayerText_%1").arg(_first->id()))
                              .contains(QStringLiteral("RTL"));
                      },
                      TestTimeout::mediumMs()),
                  QStringLiteral("layer and group on the rows: %1")
                      .arg(_itemTexts(QStringLiteral("fleetLayerText_%1").arg(_first->id()))));
    _closeStrayDialogs();

    _scrollPanelListsToTop();
    if (!_openOptions(QStringLiteral("fleetTargetChip"), QStringLiteral("fleetOption_target_all")) ||
        !_click(QStringLiteral("fleetEditGroupsButton")) ||
        !_check(waitForDialog(groupsTitle, TestTimeout::mediumMs()), QStringLiteral("groups dialog shown again"))) {
        return;
    }
    _grab(QStringLiteral("painel-grupos"), QStringLiteral("fleetGroup_%1_A").arg(_first->id()),
          [this, &panelAnd] { return panelAnd(_dialogRect()); });
    (void) _check(rejectDialog(), QStringLiteral("groups dialog closed"));
}

void BeSwarmDocsTourUITest::_sectionSbc()
{
    _startScreen(QStringLiteral("painel-sbc"));
    if (!_goFly() || !_check(_firstLink, QStringLiteral("link of vehicle %1").arg(_first->id()))) {
        return;
    }

    // What a running SBC reports: its load and temperature, its software and a message of its script
    const QString lastMessage = QStringLiteral("mission.py started");
    _firstLink->sendSbcStatus(48, 23);
    _firstLink->sendSbcInfo(QStringLiteral("1.4.2"), QStringLiteral("sbc-%1").arg(_first->id()),
                            QStringLiteral("0000000000000080"));
    _firstLink->sendSbcStatusText(lastMessage);
    const VehicleSbc* const sbc = _first->sbc();
    (void) _check(sbc && QTest::qWaitFor(
                             [sbc, &lastMessage] {
                                 return (sbc->cpuLoadPct() == 23) &&
                                        (sbc->softwareVersion() == QStringLiteral("1.4.2")) &&
                                        (sbc->lastMessage() == lastMessage);
                             },
                             TestTimeout::longMs()),
                  QStringLiteral("SBC status, software and last message received"));

    _scrollPanelListsToTop();
    const QString button = QStringLiteral("fleetSbcButton_%1").arg(_first->id());
    if (!_check(clickButtonScrolled(button, QStringLiteral("fleetVehicleList")),
                QStringLiteral("click %1").arg(button))) {
        return;
    }
    QPointer<QObject> popup;
    const bool open = QTest::qWaitFor(
        [this, &popup] {
            popup = _window->findChild<QObject*>(QStringLiteral("fleetSbcPopup"));
            return popup && popup->property("visible").toBool();
        },
        TestTimeout::shortMs());
    if (!_check(open, QStringLiteral("SBC balloon open"))) {
        return;
    }
    (void) _check(QTest::qWaitFor(
                      [this] {
                          return _itemTexts(QStringLiteral("fleetSbcTitle")) ==
                                 QStringLiteral("Vehicle %1 · SBC").arg(_first->id());
                      },
                      TestTimeout::shortMs()),
                  QStringLiteral("SBC balloon title"));
    _grab(QStringLiteral("painel-sbc"), QStringLiteral("fleetSbcTitle"), [this, &popup] {
        return _cropAround({_sceneRectOf(QStringLiteral("flyViewFleetPanel")), docsTourPopupRect(popup)},
                           kDocsTourCropMargin);
    });
    (void) _click(QStringLiteral("fleetSbcClose"));
    (void) _check(
        QTest::qWaitFor([&popup] { return !popup || !popup->property("visible").toBool(); }, TestTimeout::shortMs()),
        QStringLiteral("SBC balloon closed"));
}

void BeSwarmDocsTourUITest::_sectionArmReasons()
{
    _startScreen(QStringLiteral("painel-motivos-armar"));
    if (!_goFly() || !_check(_firstLink, QStringLiteral("link of vehicle %1").arg(_first->id()))) {
        return;
    }

    // Vehicle 1 stays unable to arm until the Go/No-Go board and the messages have been captured
    _firstLink->setPrearmCheck(true, false);
    _firstLink->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Compass not calibrated"));
    _scrollPanelListsToTop();
    const QString button = QStringLiteral("fleetArmableButton_%1").arg(_first->id());
    if (!_check(QTest::qWaitFor([this] { return !_first->prearmReasons().isEmpty(); }, TestTimeout::longMs()),
                QStringLiteral("pre-arm reason received")) ||
        !_check(clickButtonScrolled(button, QStringLiteral("fleetVehicleList")),
                QStringLiteral("click %1").arg(button))) {
        return;
    }
    QPointer<QObject> popup;
    const bool open = QTest::qWaitFor(
        [this, &popup] {
            popup = _window->findChild<QObject*>(QStringLiteral("fleetArmReasonPopup"));
            return popup && popup->property("visible").toBool();
        },
        TestTimeout::shortMs());
    if (!_check(open, QStringLiteral("reasons balloon open"))) {
        return;
    }
    (void) _check(QTest::qWaitFor(
                      [this] {
                          return _itemTexts(QStringLiteral("fleetArmReasonList"))
                              .contains(QStringLiteral("Compass not calibrated"));
                      },
                      TestTimeout::shortMs()),
                  QStringLiteral("reason listed"));
    _grab(QStringLiteral("painel-motivos-armar"), QStringLiteral("fleetArmReasonList"), [this, &popup] {
        return _cropAround({_sceneRectOf(QStringLiteral("flyViewFleetPanel")), docsTourPopupRect(popup)},
                           kDocsTourCropMargin);
    });
    (void) _click(QStringLiteral("fleetArmReasonClose"));
    (void) _check(
        QTest::qWaitFor([&popup] { return !popup || !popup->property("visible").toBool(); }, TestTimeout::shortMs()),
        QStringLiteral("reasons balloon closed"));
}

void BeSwarmDocsTourUITest::_sectionFenceRally()
{
    _startScreen(QStringLiteral("fleet-fenceRally"));
    if (!_openFleetSection(QStringLiteral("fenceRally")) ||
        !_check(findVisibleItem(_rootItem, QStringLiteral("fleetGeoPanel"), TestTimeout::mediumMs()),
                QStringLiteral("Fleet fence & rally panel shown"))) {
        return;
    }
    _grab(QStringLiteral("fleet-fenceRally"), QStringLiteral("fleetGeoPanel"));

    _startScreen(QStringLiteral("plan-fence-rally"));
    QQuickItem* const planView = findVisibleItem(_rootItem, QStringLiteral("mainView_plan"), 0);
    auto* const plan =
        planView ? qvariant_cast<PlanMasterController*>(planView->property("_planMasterController")) : nullptr;
    if (!_check(plan && _firstLink, QStringLiteral("Plan view has its PlanMasterController"))) {
        return;
    }
    // A fence around the field, and the rally point the fleet rally points spread from
    const QGeoCoordinate home = _firstLink->homeCoordinate();
    plan->geoFenceController()->addInclusionPolygon(home.atDistanceAndAzimuth(140.0, 315.0),
                                                    home.atDistanceAndAzimuth(140.0, 135.0));
    plan->rallyPointController()->addPoint(home.atDistanceAndAzimuth(40.0, 250.0));
    const QPointer<QQuickItem> sendButton =
        findVisibleItem(_rootItem, QStringLiteral("fleetGeoSendButton"), TestTimeout::mediumMs());
    if (!_check(sendButton && QTest::qWaitFor([&sendButton] { return sendButton && sendButton->isEnabled(); },
                                              TestTimeout::shortMs()),
                QStringLiteral("fence and rally ready to send: %1")
                    .arg(sendButton ? sendButton->property("text").toString() : QString()))) {
        return;
    }
    _grab(QStringLiteral("plan-fence-rally"), QStringLiteral("fleetGeoPanel"));

    // The Go/No-Go board reads the fence and the rally point on the vehicles
    expectAppMessage(QRegularExpression(QStringLiteral("\"Fence and rally: 2 of 2 vehicles\\.\"")));
    if (!_click(QStringLiteral("fleetGeoSendButton")) ||
        !_check(waitForDialog(QStringLiteral("Fence and rally: 2 of 2 drones"), TestTimeout::longMs()),
                QStringLiteral("fence and rally sent to both vehicles"))) {
        return;
    }
    verifyExpectedLogMessage();
    // The app message opens over the result window
    (void) _check(_closeTopDialog(QStringLiteral("close")) && _closeTopDialog(QStringLiteral("close")),
                  QStringLiteral("app message and result window closed"));
}

void BeSwarmDocsTourUITest::_sectionGoNoGo()
{
    const auto readyAgain = qScopeGuard([this] { _restoreReadiness(); });

    _startScreen(QStringLiteral("fleet-goNoGo"));
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setLinkLossWarnPct(kDocsTourLinkLossWarnPct);
    settings->setLinkLossFailPct(kDocsTourLinkLossFailPct);
    settings->setMinSatellites(kDocsTourMinSatellites);
    settings->setWarnSatellites(kDocsTourWarnSatellites);
    settings->setMaxHdop(kDocsTourMaxHdop);
    settings->setFailHdop(kDocsTourFailHdop);
    settings->setBatteryWarnPct(kDocsTourBatteryWarnPct);
    settings->setBatteryFailPct(kDocsTourBatteryFailPct);
    if (QQuickWindow* const board = _openTopLevel(QStringLiteral("goNoGo"), QStringLiteral("fleetGoNoGoWindow"))) {
        // Vehicle 1 cannot arm; vehicle 2 passes every check
        const QString firstResult = QStringLiteral("fleetGoNoGoResult_%1").arg(_first->id());
        const QString secondResult = QStringLiteral("fleetGoNoGoResult_%1").arg(_second->id());
        (void) _check(QTest::qWaitFor(
                          [this, board, &firstResult, &secondResult] {
                              return (_windowItemTexts(board, firstResult) == QStringLiteral("NO-GO")) &&
                                     (_windowItemTexts(board, secondResult) == QStringLiteral("GO"));
                          },
                          TestTimeout::longMs()),
                      QStringLiteral("vehicle %1 %2 and vehicle %3 %4 on the board")
                          .arg(_first->id())
                          .arg(_windowItemTexts(board, firstResult))
                          .arg(_second->id())
                          .arg(_windowItemTexts(board, secondResult)));
        // Wide enough for every column of the board
        board->resize(kDocsTourBoardSize);
        (void) _check(QTest::qWaitFor([board] { return board->size() == kDocsTourBoardSize; }, TestTimeout::shortMs()),
                      QStringLiteral("board resized"));
        _grabTopLevel(QStringLiteral("fleet-goNoGo"), board);
        board->close();
    }

    _startScreen(QStringLiteral("fleet-messages"));
    if (QQuickWindow* const messages =
            _openTopLevel(QStringLiteral("messages"), QStringLiteral("fleetMessagesWindow"))) {
        _grabTopLevel(QStringLiteral("fleet-messages"), messages);
        messages->close();
    }
}

void BeSwarmDocsTourUITest::_sectionDuplicateId()
{
    _startScreen(QStringLiteral("painel-mavsysid-repetido"));
    if (!_goFly()) {
        return;
    }

    // A third vehicle, then another board that answers to the same MAV_SYSID on another link
    QPointer<MockLink> firstBoard;
    QPointer<MockLink> secondBoard;
    Vehicle* duplicated = nullptr;
    // The vehicle only goes away when its last link does, so the second board must be gone before the first
    const auto disconnectBoards = qScopeGuard([this, &firstBoard, &secondBoard] {
        if (secondBoard) {
            secondBoard->disconnect();
        }
        _disconnectExtraVehicle(firstBoard, 2);
    });
    _connectExtraVehicle([] { return docsTourArduCopter(kDocsTourDuplicateId, kDocsTourFirstBoardUid); }, firstBoard,
                         duplicated);
    if (!_check(duplicated, QStringLiteral("vehicle %1 connected").arg(kDocsTourDuplicateId))) {
        return;
    }
    duplicated->setFlightMode(kDocsTourGroundMode);
    (void) _check(QTest::qWaitFor([duplicated] { return duplicated->flightMode() == kDocsTourGroundMode; },
                                  TestTimeout::longMs()),
                  QStringLiteral("vehicle %1 in %2").arg(kDocsTourDuplicateId).arg(kDocsTourGroundMode));

    expectAppMessage(
        QRegularExpression(QStringLiteral("Two vehicles are using MAV_SYSID %1").arg(kDocsTourDuplicateId)));
    secondBoard = docsTourArduCopter(kDocsTourDuplicateId, kDocsTourSecondBoardUid);
    const FleetDuplicateIdDetector* const detector = MultiVehicleManager::instance()->duplicateDetector();
    if (!_check(QTest::qWaitFor([detector] { return detector->isDuplicate(int(kDocsTourDuplicateId)); },
                                TestTimeout::longMs()),
                QStringLiteral("MAV_SYSID %1 flagged twice").arg(kDocsTourDuplicateId)) ||
        !_check(waitForDialog(QStringLiteral("BeSwarm"), TestTimeout::longMs()) && acceptDialog(),
                QStringLiteral("duplicate notice shown and closed"))) {
        return;
    }
    verifyExpectedLogMessage();

    const QString rowText = QStringLiteral("fleetDuplicateText_%1").arg(kDocsTourDuplicateId);
    (void) _check(findVisibleItem(_rootItem, QStringLiteral("fleetDuplicateBanner"), TestTimeout::mediumMs()),
                  QStringLiteral("duplicate banner shown"));
    _scrollPanelListsToTop();
    (void) _check(findVisibleItemScrolled(rowText, QStringLiteral("fleetVehicleList")),
                  QStringLiteral("duplicate warning on the row of vehicle %1").arg(kDocsTourDuplicateId));
    _grab(QStringLiteral("painel-mavsysid-repetido"), rowText, [this] {
        const QRectF banner = _sceneRectOf(QStringLiteral("fleetDuplicateBanner"));
        return _cropAround(
            {_sceneRectOf(QStringLiteral("flyViewFleetPanel")), banner, QRectF(banner.left(), 0, banner.width(), 1)},
            kDocsTourCropMargin);
    });
}

void BeSwarmDocsTourUITest::_sectionParameters()
{
    _startScreen(QStringLiteral("fleet-parameters"));
    // Vehicle 2 flies faster than vehicle 1, so the comparison has a difference to show
    Fact* const secondSpeed =
        _second->parameterManager()->getParameter(ParameterManager::defaultComponentId, kDocsTourParameter);
    secondSpeed->setRawValue(12.0);
    (void) _check(QTest::qWaitFor(
                      [this, secondSpeed] {
                          return qFuzzyCompare(secondSpeed->rawValue().toDouble(), 12.0) &&
                                 !_second->parameterManager()->pendingWrites();
                      },
                      TestTimeout::longMs()),
                  QStringLiteral("%1 of vehicle %2 set to 12").arg(kDocsTourParameter).arg(_second->id()));
    if (!_openFleetSection(QStringLiteral("parameters")) ||
        !_check(findVisibleItem(_rootItem, QStringLiteral("parameterEditor"), TestTimeout::longMs()),
                QStringLiteral("parameter editor shown"))) {
        return;
    }
    _grab(QStringLiteral("fleet-parameters"), QStringLiteral("parameterEditor"));

    _startScreen(QStringLiteral("parametros-comparar"));
    QQuickItem* const search =
        findVisibleItem(_rootItem, QStringLiteral("parameterEditor_searchField"), TestTimeout::mediumMs());
    if (!_check(search && search->setProperty("text", kDocsTourParameterSearch),
                QStringLiteral("search '%1'").arg(kDocsTourParameterSearch)) ||
        !_click(QStringLiteral("parameterEditor_compareTab"))) {
        return;
    }
    const QString cellName =
        QStringLiteral("parameterEditor_compareCell_%1_%2").arg(kDocsTourParameter).arg(_second->id());
    (void) _check(QTest::qWaitFor(
                      [this, &cellName] {
                          const QQuickItem* const cell = findVisibleItem(_rootItem, cellName, 0);
                          return cell && (cell->property("cellState").toInt() ==
                                          int(FleetParameterCompareModel::CellState::Different));
                      },
                      TestTimeout::longMs()),
                  QStringLiteral("%1 differs on vehicle %2").arg(kDocsTourParameter).arg(_second->id()));
    _grab(QStringLiteral("parametros-comparar"), cellName);

    _startScreen(QStringLiteral("parametros-definir-em-todos"));
    if (_click(QStringLiteral("parameterEditor_setOnAll_%1").arg(kDocsTourParameter)) &&
        _check(waitForDialog(QStringLiteral("Set %1 on all vehicles").arg(kDocsTourParameter), TestTimeout::mediumMs()),
               QStringLiteral("set on all dialog shown"))) {
        _grab(QStringLiteral("parametros-definir-em-todos"), QStringLiteral("parameterEditor_setOnAllValue"),
              [this] { return _cropAround({_dialogRect()}, kDocsTourCropMargin); });
        (void) _check(rejectDialog(), QStringLiteral("set on all dialog closed"));
    }

    _startScreen(QStringLiteral("fleet-parameterProfiles"));
    (void) _check(FleetParameterProfiles::instance()->createFromVehicle(kDocsTourProfileName, _first).isEmpty(),
                  QStringLiteral("profile '%1' made from vehicle %2").arg(kDocsTourProfileName).arg(_first->id()));
    if (!_openFleetSection(QStringLiteral("parameterProfiles")) ||
        !_check(findVisibleItem(_rootItem, QStringLiteral("parameterEditor"), TestTimeout::longMs()),
                QStringLiteral("parameter editor shown"))) {
        return;
    }
    if (!findVisibleItem(_rootItem, QStringLiteral("parameterEditor_manageProfiles"), TestTimeout::shortMs())) {
        (void) _click(QStringLiteral("parameterEditor_compareTab"));
    }
    if (_click(QStringLiteral("parameterEditor_manageProfiles")) &&
        _check(waitForDialog(QStringLiteral("Fleet parameter profiles"), TestTimeout::mediumMs()),
               QStringLiteral("profiles dialog shown"))) {
        _grab(QStringLiteral("fleet-parameterProfiles"), QStringLiteral("popupDialog_title"),
              [this] { return _cropAround({_dialogRect()}, kDocsTourCropMargin); });
        (void) _check(rejectDialog(), QStringLiteral("profiles dialog closed"));
    }
}

void BeSwarmDocsTourUITest::_sectionSettings()
{
    _startScreen(QStringLiteral("config-beswarm-fleet"));
    if (_openSettingsPage(QStringLiteral("settingsButton_BeSwarm Fleet"),
                          QStringLiteral("settingsPage_BeSwarmFleet"))) {
        _grab(QStringLiteral("config-beswarm-fleet"), QStringLiteral("fleetColorTable"));

        _startScreen(QStringLiteral("config-beswarm-fleet-proximidade"));
        QQuickItem* const proximity =
            findVisibleItem(_rootItem, QStringLiteral("fleetSettings_proximityEnabled"), TestTimeout::shortMs());
        if (_check(proximity && _scrollNearTop(proximity), QStringLiteral("proximity settings scrolled into view"))) {
            _grab(QStringLiteral("config-beswarm-fleet-proximidade"), QStringLiteral("fleetSettings_commLostGrace"));
        }
    }

    _startScreen(QStringLiteral("config-fly-view"));
    if (_openSettingsPage(QStringLiteral("settingsButton_Fly View"), QStringLiteral("settingsPage_FlyView"))) {
        QQuickItem* const group =
            findVisibleItem(_rootItem, QStringLiteral("settingsGroup_FleetPanel"), TestTimeout::shortMs());
        if (_check(group && _scrollNearTop(group), QStringLiteral("Fleet Panel settings scrolled into view"))) {
            _grab(QStringLiteral("config-fly-view"), QStringLiteral("settingsTextField_fleetCommandAttempts"));
        }
    }

    _startScreen(QStringLiteral("fleet-fleetSettings"));
    if (_openFleetSection(QStringLiteral("fleetSettings")) &&
        _check(findVisibleItem(_rootItem, QStringLiteral("settingsPage_BeSwarmFleet"), TestTimeout::mediumMs()),
               QStringLiteral("Settings > BeSwarm Fleet shown"))) {
        // The page may keep the scroll of the earlier visit
        QQuickItem* const flickable =
            docsTourFlickableOf(findVisibleItem(_rootItem, QStringLiteral("fleetColorTable"), TestTimeout::shortMs()));
        if (flickable) {
            (void) flickable->setProperty("contentY", flickable->property("originY"));
        }
        _grab(QStringLiteral("fleet-fleetSettings"), QStringLiteral("fleetColorTable"));
    }
}

void BeSwarmDocsTourUITest::_sectionRestartAll()
{
    _startScreen(QStringLiteral("fleet-restartAll"));
    const QString title = QStringLiteral("Restart All");
    if (_openFleetSection(QStringLiteral("restartAll")) &&
        _check(waitForDialog(title, TestTimeout::mediumMs()), QStringLiteral("Restart All dialog shown"))) {
        _grab(QStringLiteral("fleet-restartAll"), QStringLiteral("popupDialog_title"),
              [this] { return _cropAround({_dialogRect()}, kDocsTourCropMargin); });
        (void) _check(rejectDialog(), QStringLiteral("Restart All cancelled"));
        (void) _check(QTest::qWaitFor([this, &title] { return !dialogVisible(title); }, TestTimeout::shortMs()),
                      QStringLiteral("Restart All dialog closed"));
    }
    (void) _check(MultiVehicleManager::instance()->vehicles()->count() == 2,
                  QStringLiteral("both vehicles still connected"));
}

void BeSwarmDocsTourUITest::_sectionMission()
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const auto clearOffsets = qScopeGuard([this, settings] {
        settings->setMissionOffset(static_cast<int>(_first->id()), 0.0, 0.0, 0.0);
        settings->setMissionOffset(static_cast<int>(_second->id()), 0.0, 0.0, 0.0);
    });

    _startScreen(QStringLiteral("fleet-fleetMission"));
    if (!_openFleetSection(QStringLiteral("fleetMission"))) {
        return;
    }
    QQuickItem* const planView = findVisibleItem(_rootItem, QStringLiteral("mainView_plan"), TestTimeout::mediumMs());
    auto* const plan =
        planView ? qvariant_cast<PlanMasterController*>(planView->property("_planMasterController")) : nullptr;
    if (!_check(plan, QStringLiteral("Plan view shown with its PlanMasterController")) ||
        !_check(findVisibleItem(_rootItem, QStringLiteral("fleetMissionPanel"), TestTimeout::mediumMs()),
                QStringLiteral("Fleet mission panel shown"))) {
        return;
    }
    _grab(QStringLiteral("fleet-fleetMission"), QStringLiteral("fleetMissionPanel"));

    // The default Step mode: each vehicle 5 m above the one before it
    _startScreen(QStringLiteral("plan-fleet-mission"));
    MissionController* const mission = plan->missionController();
    const QGeoCoordinate home = _firstLink->homeCoordinate();
    (void) mission->insertTakeoffItem(home, mission->visualItems()->count());
    const QList<QPair<double, double>> waypoints = {{60.0, 0.0}, {85.0, 45.0}, {60.0, 90.0}, {30.0, 150.0}};
    for (const auto& [distance, azimuth] : waypoints) {
        (void) mission->insertSimpleMissionItem(home.atDistanceAndAzimuth(distance, azimuth),
                                                mission->visualItems()->count());
    }
    if (plan->metaObject()->indexOfMethod("fitViewportToItems()") >= 0) {
        (void) QMetaObject::invokeMethod(plan, "fitViewportToItems");
    }
    (void) _check((settings->missionOffsetMode() == QStringLiteral("step")) &&
                      qFuzzyCompare(settings->missionStepZ(), BeSwarmFleetSettings::kDefaultMissionStepZ),
                  QStringLiteral("Step mode with Z %1 m").arg(settings->missionStepZ()));
    for (const Vehicle* const vehicle : {_first, _second}) {
        const QString pathName = QStringLiteral("planView_fleetMissionPath_%1").arg(vehicle->id());
        (void) _check(findVisibleItem(_rootItem, pathName, TestTimeout::mediumMs()),
                      pathName + QStringLiteral(" on the map"));
    }
    _grab(QStringLiteral("plan-fleet-mission"), QStringLiteral("fleetMission_profile"));

    // Per vehicle, two offsets 1.5 m apart
    _startScreen(QStringLiteral("plan-bloqueio"));
    settings->setMissionOffset(static_cast<int>(_first->id()), 0.0, 0.0, 0.0);
    settings->setMissionOffset(static_cast<int>(_second->id()), 0.0, 0.0, 10.0);
    (void) _click(QStringLiteral("fleetMission_modePerVehicle"));
    (void) _editField(QStringLiteral("fleetMission_offset_%1_z").arg(_second->id()), QStringLiteral("1.5"));
    (void) _check(
        QTest::qWaitFor(
            [this] { return _itemTexts(QStringLiteral("fleetMission_checks")).contains(QStringLiteral("are only")); },
            TestTimeout::mediumMs()),
        QStringLiteral("block for offsets 1.5 m apart"));
    const QPointer<QQuickItem> send =
        findVisibleItem(_rootItem, QStringLiteral("fleetMission_send"), TestTimeout::shortMs());
    (void) _check(send && QTest::qWaitFor([&send] { return send && !send->isEnabled(); }, TestTimeout::shortMs()),
                  QStringLiteral("Send disabled with offsets 1.5 m apart"));
    _grab(QStringLiteral("plan-bloqueio"), QStringLiteral("fleetMission_checks"));

    // Back to Step: the mission goes to both vehicles for START MISSION ALL
    (void) _click(QStringLiteral("fleetMission_modeStep"));
    (void) _check(send && QTest::qWaitFor([&send] { return send && send->isEnabled(); }, TestTimeout::mediumMs()),
                  QStringLiteral("Send enabled in Step mode"));
    // A MockLink in a busy Debug run can time out a mission upload; the operator then sends again. A failed attempt
    // warns and shows an app message.
    ignoreLogMessage("Vehicle.Vehicle", QtWarningMsg, QRegularExpression(QStringLiteral("^Mission transfer failed")));
    ignoreLogMessage("Comms.MockLink.MockLinkMissionItemHandler", QtWarningMsg,
                     QRegularExpression(QStringLiteral("^Timeout waiting for next MISSION_ITEM_INT")));
    ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg,
                     QRegularExpression(QStringLiteral("Mission transfer failed")));
    const auto resultOf = [this](const Vehicle* vehicle) {
        return _itemTexts(QStringLiteral("fleetMissionResult_%1").arg(vehicle->id()));
    };
    bool sent = false;
    for (int attempt = 1; (attempt <= 3) && !sent; attempt++) {
        _closeStrayDialogs();
        if (!_click(QStringLiteral("fleetMission_send")) ||
            !_check(waitForDialog(QStringLiteral("Fleet mission:"), TestTimeout::longMs()),
                    QStringLiteral("per-vehicle result window"))) {
            return;
        }
        const bool finished = QTest::qWaitFor(
            [this, &resultOf] {
                for (const Vehicle* const vehicle : {_first, _second}) {
                    const QString result = resultOf(vehicle);
                    if (!result.contains(QStringLiteral("sent")) && !result.contains(QStringLiteral("failed"))) {
                        return false;
                    }
                }
                return true;
            },
            TestTimeout::longMs());
        sent = finished && resultOf(_first).contains(QStringLiteral("sent")) &&
               resultOf(_second).contains(QStringLiteral("sent"));
        _note(QStringLiteral("mission send %1: %2 | %3").arg(attempt).arg(resultOf(_first), resultOf(_second)));
    }
    (void) _check(sent, QStringLiteral("mission sent to both vehicles"));
    _closeStrayDialogs();
}

void BeSwarmDocsTourUITest::_sectionStartMissionConfirm()
{
    _startScreen(QStringLiteral("painel-confirmacao"));
    if (!_goFly()) {
        return;
    }
    _scrollPanelListsToTop();
    if (!_click(QStringLiteral("fleetStartMissionAllButton"))) {
        return;
    }
    if (!_check(findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs()),
                QStringLiteral("START MISSION ALL opens the confirmation"))) {
        return;
    }
    // The border of the card pulses, so the image never stays still
    _grab(
        QStringLiteral("painel-confirmacao"), QStringLiteral("fleetConfirmCard"),
        [this] {
            return _cropAround(
                {_sceneRectOf(QStringLiteral("flyViewFleetPanel")), _sceneRectOf(QStringLiteral("fleetConfirmCard"))},
                kDocsTourCropMargin);
        },
        TestTimeout::shortMs());
    (void) _click(QStringLiteral("fleetConfirmCancelButton"));
    (void) _check(
        QTest::qWaitFor([this] { return !findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), 0); },
                        TestTimeout::shortMs()),
        QStringLiteral("confirmation closed"));
}

void BeSwarmDocsTourUITest::_sectionTakeoffAndPanel()
{
    _startScreen(QStringLiteral("painel-voando-cards"));
    if (!_goFly() || !_click(QStringLiteral("fleetTakeoffAllButton"))) {
        return;
    }
    const int takeoffTimeoutMs = (2 * FleetCommandController::kTakeoffStepTimeoutMs) +
                                 FleetCommandController::kTakeoffClimbTimeoutMs + TestTimeout::mediumMs();
    if (!_check(QTest::qWaitFor(
                    [this] { return _first->armed() && _first->airborne() && _second->armed() && _second->airborne(); },
                    takeoffTimeoutMs),
                QStringLiteral("both vehicles armed and airborne after TAKEOFF ALL"))) {
        return;
    }
    (void) _check(QTest::qWaitFor([this] { return _controller && !_controller->busy(); }, TestTimeout::longMs()),
                  QStringLiteral("TAKEOFF ALL finished"));
    _scrollPanelListsToTop();
    _grab(QStringLiteral("painel-voando-cards"), QStringLiteral("flyViewFleetPanel"));

    _startScreen(QStringLiteral("painel-voando-tabela"));
    const QString tableRow = QStringLiteral("fleetPanel_tableRow_%1").arg(_first->id());
    if (_click(QStringLiteral("fleetPanel_layoutTable")) &&
        _check(findVisibleItem(_rootItem, tableRow, TestTimeout::shortMs()), QStringLiteral("table layout shown"))) {
        _scrollPanelListsToTop();
        _grab(QStringLiteral("painel-voando-tabela"), QStringLiteral("flyViewFleetPanel"));
    }

    _startScreen(QStringLiteral("painel-720p"));
    if (_resize(kDocsTourSmallWidth, kDocsTourSmallHeight)) {
        _scrollPanelListsToTop();
        _note(QStringLiteral("rows created at %1x%2 (the panel may clip them): %3, %4")
                  .arg(kDocsTourSmallWidth)
                  .arg(kDocsTourSmallHeight)
                  .arg(findVisibleItem(_rootItem, tableRow, 0) != nullptr)
                  .arg(findVisibleItem(_rootItem, QStringLiteral("fleetPanel_tableRow_%1").arg(_second->id()), 0) !=
                       nullptr));
        _grab(QStringLiteral("painel-720p"), QStringLiteral("flyViewFleetPanel"));
    }
    (void) _resize(kDocsTourWidth, kDocsTourHeight);
    if (findVisibleItem(_rootItem, tableRow, 0)) {
        (void) _click(QStringLiteral("fleetPanel_layoutCards"));
    }

    _startScreen(QStringLiteral("painel-modo-para-todos"));
    _scrollPanelListsToTop();
    QQuickItem* const combo = findVisibleItem(_rootItem, QStringLiteral("fleetModeCombo"), TestTimeout::mediumMs());
    if (!_check(combo && scrollIntoAncestorFlickable(combo), QStringLiteral("Mode for ALL shown")) ||
        !_click(QStringLiteral("fleetModeCombo"))) {
        return;
    }
    const QPointer<QObject> popup = combo->property("popup").value<QObject*>();
    if (!_check(popup && QTest::qWaitFor([&popup] { return popup && popup->property("opened").toBool(); },
                                         TestTimeout::shortMs()),
                QStringLiteral("Mode for ALL list open"))) {
        return;
    }
    _grab(QStringLiteral("painel-modo-para-todos"), QStringLiteral("fleetModeCombo"), [this, &popup] {
        return _cropAround({_sceneRectOf(QStringLiteral("flyViewFleetPanel")), docsTourPopupRect(popup)},
                           kDocsTourCropMargin);
    });
    if (popup) {
        (void) QMetaObject::invokeMethod(popup.data(), "close");
    }
    (void) _check(
        QTest::qWaitFor([&popup] { return !popup || !popup->property("visible").toBool(); }, TestTimeout::shortMs()),
        QStringLiteral("Mode for ALL list closed"));
}

void BeSwarmDocsTourUITest::_sectionFlightStatus()
{
    _startScreen(QStringLiteral("fleet-flightStatus"));
    if (!_openFleetSection(QStringLiteral("flightStatus")) ||
        !_check(findVisibleItem(_rootItem, QStringLiteral("fleetStatus_table"), TestTimeout::mediumMs()),
                QStringLiteral("telemetry table shown"))) {
        return;
    }
    (void) _check(QTest::qWaitFor(
                      [this] {
                          return _itemTexts(QStringLiteral("fleetStatus_summary"))
                              .contains(QStringLiteral("2 vehicles · 2 flying · 0 lost"));
                      },
                      TestTimeout::mediumMs()),
                  QStringLiteral("summary: %1").arg(_itemTexts(QStringLiteral("fleetStatus_summary"))));
    _grab(QStringLiteral("fleet-flightStatus"), QStringLiteral("fleetStatus_table"));
}

void BeSwarmDocsTourUITest::_sectionProximity()
{
    _startScreen(QStringLiteral("proximidade"));
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const auto defaultRadius = qScopeGuard([this, settings] {
        settings->setProximityRadiusM(BeSwarmFleetSettings::kDefaultProximityRadiusM);
        (void) _check(
            QTest::qWaitFor([this] { return !findVisibleItem(_rootItem, QStringLiteral("fleetProximityBanner"), 0); },
                            TestTimeout::mediumMs()),
            QStringLiteral("banner gone with the default radius"));
    });

    // A radius a little wider than the distance between the two vehicles
    const double distance = FleetProximityMonitor::distance3D(_first->coordinate(), docsTourAltitudeAmsl(_first),
                                                              _second->coordinate(), docsTourAltitudeAmsl(_second));
    if (!_check(std::isfinite(distance) && (distance < BeSwarmFleetSettings::kMaxProximityRadiusM),
                QStringLiteral("vehicles %1 m apart, closer than the widest radius").arg(distance))) {
        return;
    }
    settings->setProximityRadiusM(qMin(BeSwarmFleetSettings::kMaxProximityRadiusM, std::ceil(distance) + 5.0));
    if (!_goFly()) {
        return;
    }
    _zoomMapOnVehicles(kDocsTourProximityZoom);
    const auto restoreMap = qScopeGuard([this] { _restoreMapView(); });
    (void) _check(findVisibleItem(_rootItem, QStringLiteral("fleetProximityBanner"), TestTimeout::mediumMs()),
                  QStringLiteral("red band shown"));
    (void) _check(
        QTest::qWaitFor(
            [this] { return _firstVisibleWithPrefix(_rootItem, QStringLiteral("fleetProximityMapItem_")) != nullptr; },
            TestTimeout::mediumMs()),
        QStringLiteral("proximity circle on the map"));
    _scrollPanelListsToTop();
    _grab(QStringLiteral("proximidade"), QStringLiteral("fleetProximityBanner"));
}

void BeSwarmDocsTourUITest::_sectionFlightEnd()
{
    _startScreen(QStringLiteral("fim-de-voo"));
    if (!_goFly()) {
        return;
    }

    // LAND ALL, as at the end of a flight
    if (!_click(QStringLiteral("fleetLandAllButton")) ||
        !_check(findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs()),
                QStringLiteral("LAND ALL opens the confirmation")) ||
        !_click(QStringLiteral("fleetConfirmAcceptButton"))) {
        return;
    }
    (void) _check(QTest::qWaitFor(
                      [this] {
                          return (_first->flightMode() == _first->landFlightMode()) &&
                                 (_second->flightMode() == _second->landFlightMode());
                      },
                      TestTimeout::longMs()),
                  QStringLiteral("both vehicles in %1").arg(_first->landFlightMode()));
    (void) _check(QTest::qWaitFor([this] { return _controller && !_controller->busy(); }, TestTimeout::longMs()),
                  QStringLiteral("LAND ALL finished"));

    // MockLink does not descend: a takeoff to 0 m puts it back on the ground, and the test disarms the vehicles as
    // ArduPilot would after landing
    QSignalSpy endedSpy(FleetFlightRecorder::instance(), &FleetFlightRecorder::flightEnded);
    for (Vehicle* const vehicle : {_first, _second}) {
        vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_NAV_TAKEOFF, false /* showError */);
    }
    (void) _check(
        QTest::qWaitFor([this] { return !_first->underway() && !_second->underway(); }, TestTimeout::longMs()),
        QStringLiteral("both vehicles on the ground"));
    for (Vehicle* const vehicle : {_first, _second}) {
        vehicle->setArmed(false, false /* showError */);
    }
    (void) _check(QTest::qWaitFor([this] { return !_first->armed() && !_second->armed(); }, TestTimeout::mediumMs()),
                  QStringLiteral("both vehicles disarmed"));
    if (_check(QTest::qWaitFor([&endedSpy] { return endedSpy.count() > 0; }, TestTimeout::longMs()),
               QStringLiteral("fleet flight ended"))) {
        _note(QStringLiteral("totals %1")
                  .arg(QString::fromUtf8(
                      QJsonDocument::fromVariant(endedSpy.at(0).at(1)).toJson(QJsonDocument::Compact))));
    }
    if (!_check(findVisibleItem(_rootItem, QStringLiteral("fleetFlightEndedNotice"), TestTimeout::mediumMs()),
                QStringLiteral("Fleet flight ended notice shown"))) {
        return;
    }
    _grab(QStringLiteral("fim-de-voo"), QStringLiteral("fleetFlightEndedNotice"), [this] {
        const QRectF notice = _sceneRectOf(QStringLiteral("fleetFlightEndedNotice"));
        return _cropAround({notice, QRectF(notice.left(), 0, notice.width(), 1)}, kDocsTourCropMargin);
    });

    _startScreen(QStringLiteral("fleet-flightSummary-tabela"));
    if (!_click(QStringLiteral("fleetFlightEndedNotice_open")) ||
        !_check(findVisibleItem(_rootItem, QStringLiteral("fleetSummary_table"), TestTimeout::mediumMs()),
                QStringLiteral("summary table shown"))) {
        return;
    }
    _grab(QStringLiteral("fleet-flightSummary-tabela"), QStringLiteral("fleetSummary_table"));

    _startScreen(QStringLiteral("fleet-flightSummary-linha-do-tempo"));
    if (_click(QStringLiteral("fleetSummary_tabTimeline")) &&
        _check(findVisibleItem(_rootItem, QStringLiteral("fleetSummary_timeline"), TestTimeout::shortMs()),
               QStringLiteral("timeline shown"))) {
        _grab(QStringLiteral("fleet-flightSummary-linha-do-tempo"), QStringLiteral("fleetSummary_timeline"));
    }
}

void BeSwarmDocsTourUITest::_sectionAfterFlightWindows()
{
    _startScreen(QStringLiteral("fleet-operatorLog"));
    if (QQuickWindow* const log =
            _openTopLevel(QStringLiteral("operatorLog"), QStringLiteral("fleetOperatorLogWindow"))) {
        _grabTopLevel(QStringLiteral("fleet-operatorLog"), log);
        log->close();
    }

    _startScreen(QStringLiteral("fleet-fleetLogs"));
    // The default SBC log address is on the fleet network (100 + MAV_SYSID): the download must not reach it
    BeSwarmFleetSettings::instance()->setSbcLogUrlTemplate(QString());
    // MockLink numbers its log 0 where ArduPilot starts at 1, so the controller drops the entry with a warning, and no
    // vehicle lists a log
    ignoreLogMessage("AnalyzeView.OnboardLogController", QtWarningMsg,
                     QRegularExpression(QStringLiteral("out-of-bound index|Too many errors retreiving log list")));
    ignoreLogMessage("Comms.MockLink.MockLink", QtWarningMsg,
                     QRegularExpression(QStringLiteral("_handleLogRequestList cannot handle partial requests")));
    QQuickWindow* const logs = _openTopLevel(QStringLiteral("fleetLogs"), QStringLiteral("fleetLogsWindow"));
    if (!logs) {
        return;
    }
    QQuickItem* const download =
        findVisibleItem(logs->contentItem(), QStringLiteral("fleetLogsDownloadButton"), TestTimeout::shortMs());
    if (_check(download, QStringLiteral("download button shown"))) {
        _clickWindowItem(logs, download);
        (void) _check(findVisibleItem(logs->contentItem(), QStringLiteral("fleetLogsRow_%1").arg(_first->id()),
                                      TestTimeout::mediumMs()),
                      QStringLiteral("vehicles listed in the fleet logs window"));
        (void) _check(QTest::qWaitFor([download] { return download->isEnabled(); }, TestTimeout::longMs()),
                      QStringLiteral("download finished"));
        _note(QStringLiteral("fleet logs: %1 | %2")
                  .arg(_windowItemTexts(logs, QStringLiteral("fleetLogsRow_%1").arg(_first->id())),
                       _windowItemTexts(logs, QStringLiteral("fleetLogsRow_%1").arg(_second->id()))));
    }
    _grabTopLevel(QStringLiteral("fleet-fleetLogs"), logs);
    logs->close();
}
