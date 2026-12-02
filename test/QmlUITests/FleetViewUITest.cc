#include "FleetViewUITest.h"

#include <tuple>

#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QScopeGuard>
#include <QtCore/QVariantMap>
#include <QtGui/QGuiApplication>
#include <QtGui/QWindow>
#include <QtPositioning/QGeoCoordinate>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QTest>

#include "AppSettings.h"
#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FleetFlightRecorder.h"
#include "FleetProximityMonitor.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"

UT_REGISTER_TEST(FleetViewUITest, TestLabel::Integration)

namespace {

constexpr int kFleetViewWindowWidth = 1280;
constexpr int kFleetViewWindowHeight = 720;

const QStringList kFleetViewStatusColumns = {
    QStringLiteral("mode"),     QStringLiteral("alt"),    QStringLiteral("speed"),    QStringLiteral("battery"),
    QStringLiteral("timeLeft"), QStringLiteral("gps"),    QStringLiteral("waypoint"), QStringLiteral("linkLoss"),
    QStringLiteral("home"),     QStringLiteral("nearest")};

const QStringList kFleetViewSummaryTotals = {QStringLiteral("duration"), QStringLiteral("vehicles"),
                                             QStringLiteral("closest"), QStringLiteral("proximity"),
                                             QStringLiteral("operator")};

/// A fleet flight of vehicles 1 and 2 in the format FleetFlightRecorder saves: vehicle 1 landed, vehicle 2 was lost.
constexpr const char* kFleetViewSampleFlight = R"json({
  "start": "2026-12-01T14:31:02", "end": "2026-12-01T14:52:10", "durationSec": 1268, "incomplete": false,
  "totals": { "flew": 2, "landed": 1, "lost": 1, "proximityAlerts": 1, "operatorCommands": 1,
              "closest": { "vehicleA": 1, "vehicleB": 2, "distance": 1.6, "time": "14:39:12" } },
  "vehicles": [
    { "vehicleId": 1, "flightTimeSec": 1122, "maxAltM": 30.4, "maxHomeDistM": 412, "distanceM": 2900,
      "batteryStartPct": 96, "batteryEndPct": 31, "minVoltage": 14.9, "waypointsReached": 9, "waypointsTotal": 9,
      "ended": "RTL, landed", "closestM": 1.6, "closestId": 2, "warnings": 2, "linkLossPct": 0, "lost": false,
      "lostAt": "",
      "modes": [ { "mode": "Auto", "start": 30, "end": 492 }, { "mode": "RTL", "start": 492, "end": 1152 } ] },
    { "vehicleId": 2, "flightTimeSec": 545, "maxAltM": 28.1, "maxHomeDistM": 380, "distanceM": 1400,
      "batteryStartPct": 95, "batteryEndPct": null, "minVoltage": null, "waypointsReached": 4, "waypointsTotal": 9,
      "ended": "Comm lost at 14:40:07", "closestM": 1.6, "closestId": 1, "warnings": 0, "linkLossPct": 12,
      "lost": true, "lostAt": "14:40:07", "modes": [ { "mode": "Auto", "start": 30, "end": 545 } ] } ],
  "events": [
    { "time": "14:31:32", "sec": 30, "vehicleId": 0, "otherId": null, "kind": "operator",
      "text": "START MISSION ALL: sent", "level": "info" },
    { "time": "14:39:12", "sec": 490, "vehicleId": 1, "otherId": 2, "kind": "proximity",
      "text": "Proximity alert: 1.6 m (limit 2 m)", "level": "error" },
    { "time": "14:40:07", "sec": 545, "vehicleId": 2, "otherId": null, "kind": "commLost",
      "text": "Comm lost", "level": "warning" } ] })json";

/// A fleet flight of vehicles 128 and 255, whose names and closest approaches are the longest the tables show.
constexpr const char* kFleetViewWideIdsFlight = R"json({
  "start": "2026-12-02T00:38:45", "end": "2026-12-02T00:39:07", "durationSec": 22, "incomplete": false,
  "totals": { "flew": 2, "landed": 0, "lost": 0, "proximityAlerts": 1, "operatorCommands": 2,
              "closest": { "vehicleA": 128, "vehicleB": 255, "distance": 13.4, "time": "00:38:46" } },
  "vehicles": [
    { "vehicleId": 128, "flightTimeSec": 22, "maxAltM": 5.0, "maxHomeDistM": 0, "distanceM": 0,
      "batteryStartPct": 83, "batteryEndPct": 62, "minVoltage": 12.6, "waypointsReached": 0, "waypointsTotal": 5,
      "ended": "Disarmed in the air", "closestM": 13.4, "closestId": 255, "warnings": 0, "linkLossPct": 69,
      "lost": false, "lostAt": "",
      "modes": [ { "mode": "Guided", "start": 0, "end": 11 }, { "mode": "Brake", "start": 11, "end": 22 } ] },
    { "vehicleId": 255, "flightTimeSec": 22, "maxAltM": 5.0, "maxHomeDistM": 0, "distanceM": 0,
      "batteryStartPct": 87, "batteryEndPct": 65, "minVoltage": 12.6, "waypointsReached": 0, "waypointsTotal": 5,
      "ended": "Disarmed in the air", "closestM": 13.4, "closestId": 128, "warnings": 0, "linkLossPct": 73,
      "lost": false, "lostAt": "",
      "modes": [ { "mode": "Guided", "start": 0, "end": 11 }, { "mode": "Brake", "start": 11, "end": 22 } ] } ],
  "events": [] })json";

/// Position and size of \a item in window coordinates, after its layout has been polished.
QRectF fleetViewSceneRect(QQuickItem* item)
{
    for (QQuickItem* ancestor = item; ancestor; ancestor = ancestor->parentItem()) {
        ancestor->ensurePolished();
    }
    return QRectF(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height()));
}

/// The visible texts at or below \a item that do not show whole: elided, or wider than their label.
QStringList fleetViewCutTexts(QQuickItem* item)
{
    QStringList cut;
    if (!item->isVisible()) {
        return cut;
    }
    item->ensurePolished();
    if (item->inherits("QQuickText")) {
        const qreal shownWidth =
            item->width() - item->property("leftPadding").toReal() - item->property("rightPadding").toReal();
        const qreal contentWidth = item->property("contentWidth").toReal();
        if (item->property("truncated").toBool() || (contentWidth > shownWidth + 0.5)) {
            const qreal neededWidth = item->implicitWidth() - item->property("leftPadding").toReal() -
                                      item->property("rightPadding").toReal();
            cut.append(QStringLiteral("\"%1\" (%2 px for %3 px)")
                           .arg(item->property("text").toString())
                           .arg(neededWidth)
                           .arg(shownWidth));
        }
    }
    for (QQuickItem* const child : item->childItems()) {
        cut.append(fleetViewCutTexts(child));
    }
    return cut;
}

/// The first visible item at or below \a root whose text is \a text.
QQuickItem* fleetViewItemWithText(QQuickItem* root, const QString& text)
{
    if (!root->isVisible()) {
        return nullptr;
    }
    if (root->property("text").toString() == text) {
        return root;
    }
    for (QQuickItem* const child : root->childItems()) {
        if (QQuickItem* const found = fleetViewItemWithText(child, text)) {
            return found;
        }
    }
    return nullptr;
}

/// Vehicle 1 flies and vehicle 2 stands on the ground at the same height, \a distance east of it. Without vehicles
/// the monitor's own evaluation clears the pairs every half second, so every check feeds the pair again.
void fleetViewFeedPair(double distance)
{
    const QGeoCoordinate position(47.397, 8.5455);
    const FleetProximityMonitor::Sample flying{
        .vehicleId = 1, .coordinate = position, .altitudeAmsl = 500.0, .underway = true};
    const FleetProximityMonitor::Sample landed{
        .vehicleId = 2, .coordinate = position.atDistanceAndAzimuth(distance, 90.0), .altitudeAmsl = 500.0};
    FleetProximityMonitor::instance()->evaluateSamples({flying, landed}, QDateTime::currentMSecsSinceEpoch());
}

}  // namespace

void FleetViewUITest::init()
{
    QmlUITestBase::init();

    const BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    _savedProximityEnabled = settings->proximityAlertEnabled();
    _savedProximityRadius = settings->proximityRadiusM();
}

void FleetViewUITest::cleanup()
{
    QmlUITestBase::cleanup();

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setProximityAlertEnabled(_savedProximityEnabled);
    settings->setProximityRadiusM(_savedProximityRadius);

    if (_saveDir) {
        SettingsManager::instance()->appSettings()->savePath()->setRawValue(_savedSavePath);
        _saveDir.reset();
    }
}

void FleetViewUITest::runWithMockLink(const std::function<MockLink*()>& factory,
                                      const std::function<void(QPointer<MockLink>, Vehicle*)>& body)
{
    QmlUITestBase::runWithMockLink(factory, [this, &body](QPointer<MockLink> mockLink, Vehicle* vehicle) {
        _resizeWindow();
        if (QTest::currentTestFailed()) {
            return;
        }
        body(mockLink, vehicle);
    });
}

void FleetViewUITest::_startFleetUI()
{
    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }
    _resizeWindow();
}

void FleetViewUITest::_resizeWindow()
{
    // MainWindowSavedState sets a minimum size that onscreen platforms enforce
    _window->setMinimumWidth(0);
    _window->setMinimumHeight(0);
    _window->resize(kFleetViewWindowWidth, kFleetViewWindowHeight);
    QTRY_COMPARE_WITH_TIMEOUT(_window->height(), kFleetViewWindowHeight, TestTimeout::shortMs());
}

void FleetViewUITest::_connectExtraVehicle(QPointer<MockLink>& linkOut, Vehicle*& vehicleOut)
{
    linkOut = nullptr;
    vehicleOut = nullptr;

    const int connectedCount = MultiVehicleManager::instance()->vehicles()->count();
    expectAppMessage(QRegularExpression(QStringLiteral("Connected to Vehicle [0-9]+")));
    linkOut = MockLink::startAPMArduCopterMockLink();
    QVERIFY(linkOut);
    const quint32 vehicleId = linkOut->vehicleId();
    QTRY_VERIFY_WITH_TIMEOUT(MultiVehicleManager::instance()->getVehicleById(vehicleId), TestTimeout::longMs());
    verifyExpectedLogMessage();
    // The connection notice is a modal dialog that would swallow the clicks of the test
    QVERIFY2(acceptDialog(TestTimeout::mediumMs()), "Connection notice not shown");
    vehicleOut = MultiVehicleManager::instance()->getVehicleById(vehicleId);
    QTRY_VERIFY_WITH_TIMEOUT(vehicleOut->isInitialConnectComplete(), TestTimeout::longMs());
    QTRY_VERIFY_WITH_TIMEOUT(vehicleOut->parameterManager()->parametersReady(), TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->vehicles()->count(), connectedCount + 1,
                              TestTimeout::shortMs());
}

void FleetViewUITest::_disconnectExtraVehicle(const QPointer<MockLink>& link, int remainingCount)
{
    if (link) {
        link->disconnect();
    }
    QVERIFY2(QTest::qWaitFor(
                 [remainingCount] { return MultiVehicleManager::instance()->vehicles()->count() == remainingCount; },
                 TestTimeout::mediumMs()),
             "Timeout waiting for an extra vehicle to disconnect");
}

bool FleetViewUITest::_openFleetSection(const QString& key)
{
    if (!findVisibleItem(_rootItem, QStringLiteral("fleetView"), 0)) {
        if (!clickToolSelectDropdownButton(QStringLiteral("toolbar_viewFleet"))) {
            return false;
        }
        if (!findVisibleItem(_rootItem, QStringLiteral("fleetView"), TestTimeout::mediumMs())) {
            QTest::qFail("Fleet view not shown", __FILE__, __LINE__);
            return false;
        }
    }

    // The side menu scrolls when the window is short
    const QString itemName = QStringLiteral("fleetView_nav_") + key;
    QQuickItem* const item = findVisibleItem(_rootItem, itemName, TestTimeout::shortMs());
    if (!item || !scrollIntoAncestorFlickable(item) || !clickButton(itemName)) {
        QTest::qFail(qPrintable(QStringLiteral("Fleet view item not clickable: %1").arg(itemName)), __FILE__, __LINE__);
        return false;
    }
    return true;
}

QString FleetViewUITest::_itemTexts(const QString& objectName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? _descendantTexts(item).join(QLatin1Char(' ')) : QString();
}

QStringList FleetViewUITest::_descendantTexts(const QQuickItem* item)
{
    QStringList texts;
    const QVariant text = item->property("text");
    if (text.isValid() && !text.toString().isEmpty()) {
        texts.append(text.toString());
    }
    for (const QQuickItem* const child : item->childItems()) {
        texts.append(_descendantTexts(child));
    }
    return texts;
}

QQuickWindow* FleetViewUITest::_topLevelWindow(const QString& objectName)
{
    for (QWindow* const window : QGuiApplication::topLevelWindows()) {
        if (window->objectName() == objectName) {
            return qobject_cast<QQuickWindow*>(window);
        }
    }
    return nullptr;
}

void FleetViewUITest::_useTemporarySavePath()
{
    _saveDir = std::make_unique<QTemporaryDir>();
    QVERIFY(_saveDir->isValid());
    Fact* const savePath = SettingsManager::instance()->appSettings()->savePath();
    _savedSavePath = savePath->rawValue();
    savePath->setRawValue(_saveDir->path());
}

void FleetViewUITest::_writeFlight(const QString& fileName, const char* json)
{
    const QString folder = FleetFlightRecorder::instance()->folder();
    QVERIFY2(folder.startsWith(_saveDir->path()), qPrintable(folder));
    QVERIFY(QDir().mkpath(folder));
    QFile file(QDir(folder).filePath(fileName));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write(json) > 0);
}

QRectF FleetViewUITest::_bannerRectAt(double distance)
{
    fleetViewFeedPair(distance);
    QQuickItem* const banner = findVisibleItem(_rootItem, QStringLiteral("fleetProximityBanner"), 0);
    return banner ? fleetViewSceneRect(banner) : QRectF();
}

void FleetViewUITest::_testMenuHasFleet()
{
    // The entry is there even before any vehicle connects
    _startFleetUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    QVERIFY(clickButton(QStringLiteral("toolbar_qgcLogo")));
    QQuickItem* const fleetButton =
        findVisibleItem(_rootItem, QStringLiteral("toolbar_viewFleet"), TestTimeout::mediumMs());
    QVERIFY2(fleetButton, "Fleet is not in the main menu");
    QQuickItem* const planButton = findVisibleItem(_rootItem, QStringLiteral("toolbar_viewPlan"), 0);
    QVERIFY2(planButton, "Plan is not in the main menu");
    QCOMPARE(fleetButton->property("text").toString(), QStringLiteral("Fleet"));

    QCOMPARE(fleetButton->parentItem(), planButton->parentItem());
    const QList<QQuickItem*> menuItems = planButton->parentItem()->childItems();
    QCOMPARE(menuItems.indexOf(fleetButton), menuItems.indexOf(planButton) + 1);

    // These moved into the Fleet view
    for (const QString& name : {QStringLiteral("toolbar_restartAll"), QStringLiteral("toolbar_fleetLogs"),
                                QStringLiteral("toolbar_operatorLog")}) {
        QVERIFY2(!findItem(_rootItem, name), qPrintable(name + QStringLiteral(" is still in the main menu")));
    }

    QVERIFY(clickButton(QStringLiteral("toolbar_viewFleet")));
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetView_flightStatusPage"), TestTimeout::mediumMs()),
             "Fleet did not open the Flight status page");

    stopUI();
}

void FleetViewUITest::_testNavigation()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle*) {
            // The Plan view shows its fleet panels only with more than one vehicle
            QPointer<MockLink> linkB;
            Vehicle* vehicleB = nullptr;
            _connectExtraVehicle(linkB, vehicleB);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectLinkB = qScopeGuard([this, linkB] { _disconnectExtraVehicle(linkB, 1); });

            const QStringList windowNames = {QStringLiteral("fleetMessagesWindow"), QStringLiteral("fleetGoNoGoWindow"),
                                             QStringLiteral("fleetLogsWindow"),
                                             QStringLiteral("fleetOperatorLogWindow")};
            const auto closeWindows = qScopeGuard([&windowNames] {
                for (const QString& name : windowNames) {
                    if (QQuickWindow* const window = _topLevelWindow(name)) {
                        window->close();
                    }
                }
            });

            // The two pages of the view itself
            QVERIFY(_openFleetSection(QStringLiteral("flightSummary")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetView_flightSummaryPage"), TestTimeout::mediumMs()),
                     "Flight summary page not shown");
            QVERIFY(_openFleetSection(QStringLiteral("flightStatus")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetView_flightStatusPage"), TestTimeout::mediumMs()),
                     "Flight status page not shown");

            // The items that open a window of their own leave the Fleet view where it is
            const QList<QPair<QString, QString>> windowItems = {
                {QStringLiteral("messages"), QStringLiteral("fleetMessagesWindow")},
                {QStringLiteral("goNoGo"), QStringLiteral("fleetGoNoGoWindow")},
                {QStringLiteral("fleetLogs"), QStringLiteral("fleetLogsWindow")},
                {QStringLiteral("operatorLog"), QStringLiteral("fleetOperatorLogWindow")}};
            for (const auto& [key, windowName] : windowItems) {
                QVERIFY(_openFleetSection(key));
                QTRY_VERIFY2_WITH_TIMEOUT(_topLevelWindow(windowName) && _topLevelWindow(windowName)->isVisible(),
                                          qPrintable(windowName + QStringLiteral(" not shown")),
                                          TestTimeout::mediumMs());
            }

            QVERIFY(_openFleetSection(QStringLiteral("restartAll")));
            QVERIFY2(waitForDialog(QStringLiteral("Restart All"), TestTimeout::mediumMs()),
                     "Restart All dialog not shown");
            QVERIFY(rejectDialog());
            QTRY_VERIFY_WITH_TIMEOUT(!dialogVisible(QStringLiteral("Restart All")), TestTimeout::shortMs());
            QCOMPARE(MultiVehicleManager::instance()->vehicles()->count(), 2);

            // The Plan view opens with the fleet panel of the item
            const QList<QPair<QString, QString>> planItems = {
                {QStringLiteral("fleetMission"), QStringLiteral("fleetMissionPanel")},
                {QStringLiteral("fenceRally"), QStringLiteral("fleetGeoPanel")}};
            for (const auto& [key, panelName] : planItems) {
                QVERIFY(_openFleetSection(key));
                QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("mainView_plan"), TestTimeout::mediumMs()),
                         qPrintable(key + QStringLiteral(" did not open the Plan view")));
                QVERIFY2(findVisibleItem(_rootItem, panelName, TestTimeout::mediumMs()),
                         qPrintable(key + QStringLiteral(" did not open ") + panelName));
            }

            QVERIFY(_openFleetSection(QStringLiteral("parameters")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("parameterEditor"), TestTimeout::longMs()),
                     "Parameters did not open the parameter editor");

            QVERIFY(_openFleetSection(QStringLiteral("parameterProfiles")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("parameterEditor"), TestTimeout::longMs()),
                     "Parameter profiles did not open the parameter editor");
            // The item may also open the profile manager of the editor, which is modal
            if (QTest::qWaitFor([this] { return dialogVisible(QStringLiteral("Fleet parameter profiles")); },
                                TestTimeout::shortMs())) {
                QVERIFY(rejectDialog());
            }

            QVERIFY(_openFleetSection(QStringLiteral("fleetSettings")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("settingsPage_BeSwarmFleet"), TestTimeout::mediumMs()),
                     "Fleet settings did not open Settings > BeSwarm Fleet");
        });
}

void FleetViewUITest::_testFlightStatusTable()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle* vehicleA) {
            QPointer<MockLink> linkB;
            Vehicle* vehicleB = nullptr;
            _connectExtraVehicle(linkB, vehicleB);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectLinkB = qScopeGuard([this, linkB] { _disconnectExtraVehicle(linkB, 1); });

            QVERIFY(_openFleetSection(QStringLiteral("flightStatus")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetStatus_table"), TestTimeout::mediumMs()),
                     "Telemetry table not shown");
            const QString summaryName = QStringLiteral("fleetStatus_summary");
            const QString summaryText = QStringLiteral("2 vehicles · 0 flying · 0 lost");
            QTRY_VERIFY2_WITH_TIMEOUT(_itemTexts(summaryName).contains(summaryText),
                                      qPrintable(_itemTexts(summaryName)), TestTimeout::mediumMs());

            for (const Vehicle* const vehicle : {vehicleA, vehicleB}) {
                const QString rowName = QStringLiteral("fleetStatus_row_%1").arg(vehicle->id());
                QVERIFY2(findVisibleItem(_rootItem, rowName, TestTimeout::mediumMs()),
                         qPrintable(rowName + QStringLiteral(" not listed")));
            }
            for (const QString& column : kFleetViewStatusColumns) {
                const QString cellName = QStringLiteral("fleetStatus_cell_%1_%2").arg(vehicleA->id()).arg(column);
                QVERIFY2(findItem(_rootItem, cellName), qPrintable(cellName + QStringLiteral(" missing")));
            }

            QVERIFY(!vehicleA->flightMode().isEmpty());
            const QString modeCellName = QStringLiteral("fleetStatus_cell_%1_mode").arg(vehicleA->id());
            QTRY_VERIFY2_WITH_TIMEOUT(_itemTexts(modeCellName).contains(vehicleA->flightMode()),
                                      qPrintable(_itemTexts(modeCellName)), TestTimeout::mediumMs());

            // The names and the nearest vehicle show whole, so the rows can be told apart without their colors
            for (const Vehicle* const vehicle : {vehicleA, vehicleB}) {
                const QString nearestName = QStringLiteral("fleetStatus_cell_%1_nearest").arg(vehicle->id());
                QTRY_VERIFY2_WITH_TIMEOUT(_itemTexts(nearestName).contains(QStringLiteral("Vehicle")),
                                          qPrintable(_itemTexts(nearestName)), TestTimeout::mediumMs());
                QQuickItem* const row =
                    findVisibleItem(_rootItem, QStringLiteral("fleetStatus_row_%1").arg(vehicle->id()), 0);
                QVERIFY(row);
                QVERIFY2(fleetViewItemWithText(row, QStringLiteral("Vehicle %1").arg(vehicle->id())),
                         "The row does not name its vehicle");
                QTRY_VERIFY2_WITH_TIMEOUT(fleetViewCutTexts(row).isEmpty(),
                                          qPrintable(fleetViewCutTexts(row).join(QStringLiteral(", "))),
                                          TestTimeout::shortMs());
            }
        });
}

void FleetViewUITest::_testModeMenuReachesEveryMode()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink([] { return MockLink::startAPMArduCopterMockLink(); },
                    [this](QPointer<MockLink>, Vehicle* vehicle) {
                        QVERIFY(_openFleetSection(QStringLiteral("flightStatus")));
                        QQuickItem* const modeAll =
                            findVisibleItem(_rootItem, QStringLiteral("fleetStatus_modeAll"), TestTimeout::mediumMs());
                        QVERIFY2(modeAll, "Mode for ALL not shown");
                        QTRY_VERIFY_WITH_TIMEOUT(modeAll->isEnabled(), TestTimeout::mediumMs());
                        const QStringList modes = vehicle->flightModes();
                        QVERIFY2(modes.count() > 20, qPrintable(modes.join(QStringLiteral(", "))));

                        // ArduCopter has more modes than the window has room for: the list scrolls to the last one
                        QVERIFY(clickButton(QStringLiteral("fleetStatus_modeAll")));
                        const QString lastName = QStringLiteral("fleetStatus_mode_") + modes.last();
                        QQuickItem* const lastMode = findVisibleItem(_rootItem, lastName, TestTimeout::shortMs());
                        QVERIFY2(lastMode, qPrintable(lastName + QStringLiteral(" not listed")));
                        QVERIFY(scrollIntoAncestorFlickable(lastMode));
                        const QRectF windowRect(0, 0, _rootItem->width(), _rootItem->height());
                        QTRY_VERIFY2_WITH_TIMEOUT(windowRect.contains(fleetViewSceneRect(lastMode)),
                                                  qPrintable(QStringLiteral("%1 at y %2 to %3 of %4")
                                                                 .arg(lastName)
                                                                 .arg(fleetViewSceneRect(lastMode).top())
                                                                 .arg(fleetViewSceneRect(lastMode).bottom())
                                                                 .arg(windowRect.height())),
                                                  TestTimeout::shortMs());

                        QVERIFY(clickButton(lastName));
                        QVERIFY2(
                            findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs()),
                            "The last mode did not open the confirmation");
                        QVERIFY(_itemTexts(QStringLiteral("fleetConfirmTitle")).startsWith(modes.last().toUpper()));
                        QVERIFY(clickButton(QStringLiteral("fleetConfirmCancelButton")));
                        QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), 0),
                                                 TestTimeout::shortMs());
                    });
}

void FleetViewUITest::_testProximityBanner()
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setProximityAlertEnabled(true);
    settings->setProximityRadiusM(2.0);

    FleetProximityMonitor* const monitor = FleetProximityMonitor::instance();
    // The alert also speaks, which this test leaves out
    monitor->setSpeakerForTest([](const QString&) {});
    const auto restoreMonitor = qScopeGuard([monitor] {
        monitor->evaluateSamples({}, QDateTime::currentMSecsSinceEpoch());
        monitor->setSpeakerForTest({});
    });

    _startFleetUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    const QString bannerName = QStringLiteral("fleetProximityBanner");
    const auto bannerTextAt = [this, &bannerName](double distance) {
        fleetViewFeedPair(distance);
        return _itemTexts(bannerName);
    };

    const QString expected = QStringLiteral("Vehicle 1 and Vehicle 2 are 1.6 m apart (limit 2 m)");
    QTRY_VERIFY2_WITH_TIMEOUT(bannerTextAt(1.6).contains(expected), qPrintable(bannerTextAt(1.6)),
                              TestTimeout::mediumMs());

    // A strip in the middle under the toolbar, as wide as its text: it covers no control and moves none
    const auto rectText = [](const QRectF& rect) {
        return QStringLiteral("(%1, %2, %3 x %4)").arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
    };
    const auto bannerClearOf = [this, &rectText](QQuickItem* item, const QString& name) {
        const QRectF itemRect = fleetViewSceneRect(item);
        QTRY_VERIFY2_WITH_TIMEOUT(
            !_bannerRectAt(1.6).isEmpty() && !_bannerRectAt(1.6).intersects(itemRect),
            qPrintable(
                QStringLiteral("banner %1 covers %2 %3").arg(rectText(_bannerRectAt(1.6)), name, rectText(itemRect))),
            TestTimeout::shortMs());
    };
    const qreal windowCenter = _rootItem->width() / 2;
    QTRY_VERIFY2_WITH_TIMEOUT(
        qAbs(_bannerRectAt(1.6).center().x() - windowCenter) <= 1.0 && _bannerRectAt(1.6).width() < windowCenter,
        qPrintable(
            QStringLiteral("banner %1 in a window %2 wide").arg(rectText(_bannerRectAt(1.6))).arg(_rootItem->width())),
        TestTimeout::shortMs());

    // Fly view: the tool strip, the map scale and the panels on the right
    QQuickItem* const widgetLayer =
        findVisibleItem(_rootItem, QStringLiteral("flyViewWidgetLayer"), TestTimeout::mediumMs());
    QVERIFY2(widgetLayer, "Fly view widgets not shown");
    const QObject* const occluders = widgetLayer->property("occluders").value<QObject*>();
    QVERIFY(occluders);
    const QRectF toolStrip = widgetLayer->mapRectToScene(occluders->property("toolStrip").toRectF());
    QVERIFY2(!toolStrip.isEmpty(), "Tool strip not shown");
    for (const char* const type : {"toolStrip", "mapScale", "topRight"}) {
        const QRectF covered = widgetLayer->mapRectToScene(occluders->property(type).toRectF());
        QTRY_VERIFY2_WITH_TIMEOUT(
            covered.isEmpty() || !_bannerRectAt(1.6).intersects(covered),
            qPrintable(
                QStringLiteral("banner %1 covers %2 %3").arg(rectText(_bannerRectAt(1.6)), type, rectText(covered))),
            TestTimeout::shortMs());
    }

    // The notice of a fleet flight that ended keeps its place when the banner comes, which goes below it
    QQuickItem* const notice = findItem(_rootItem, QStringLiteral("fleetFlightEndedNotice"));
    QVERIFY(notice);
    const QVariantMap totals = {{QStringLiteral("durationSec"), 22}};
    QVERIFY(QMetaObject::invokeMethod(notice, "showFlight", Q_ARG(QVariant, QString()), Q_ARG(QVariant, totals)));
    QTRY_VERIFY_WITH_TIMEOUT(bannerTextAt(3.0).isEmpty() && notice->isVisible(), TestTimeout::mediumMs());
    const QRectF noticeRect = fleetViewSceneRect(notice);
    QTRY_VERIFY2_WITH_TIMEOUT(
        !_bannerRectAt(1.6).isEmpty() && !_bannerRectAt(1.6).intersects(noticeRect) &&
            fleetViewSceneRect(notice) == noticeRect,
        qPrintable(QStringLiteral("banner %1, notice %2 moved to %3")
                       .arg(rectText(_bannerRectAt(1.6)), rectText(noticeRect), rectText(fleetViewSceneRect(notice)))),
        TestTimeout::shortMs());
    QVERIFY(QMetaObject::invokeMethod(notice, "dismiss"));

    // Flight status: its title and the summary line
    QVERIFY(_openFleetSection(QStringLiteral("flightStatus")));
    QQuickItem* const statusPage =
        findVisibleItem(_rootItem, QStringLiteral("fleetView_flightStatusPage"), TestTimeout::mediumMs());
    QVERIFY2(statusPage, "Flight status page not shown");
    QQuickItem* const title = fleetViewItemWithText(statusPage, QStringLiteral("Flight status"));
    QVERIFY2(title, "Flight status title not shown");
    bannerClearOf(title, QStringLiteral("the Flight status title"));
    QQuickItem* const summary = findVisibleItem(_rootItem, QStringLiteral("fleetStatus_summary"), 0);
    QVERIFY(summary);
    bannerClearOf(summary, QStringLiteral("the Flight status summary"));
    const QRectF titleWithBanner = fleetViewSceneRect(title);

    // Settings: the search field
    QVERIFY(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewSettings")));
    QQuickItem* const searchField =
        findVisibleItem(_rootItem, QStringLiteral("settings_searchField"), TestTimeout::mediumMs());
    QVERIFY2(searchField, "Settings search field not shown");
    bannerClearOf(searchField, QStringLiteral("the settings search field"));

    // Beyond the radius and its hysteresis the alert ends and the banner goes away
    QTRY_VERIFY_WITH_TIMEOUT(bannerTextAt(3.0).isEmpty(), TestTimeout::mediumMs());

    // Nothing moved for the banner
    QVERIFY(_openFleetSection(QStringLiteral("flightStatus")));
    QQuickItem* const titleWithoutBanner = fleetViewItemWithText(
        findVisibleItem(_rootItem, QStringLiteral("fleetView_flightStatusPage"), TestTimeout::mediumMs()),
        QStringLiteral("Flight status"));
    QVERIFY(titleWithoutBanner);
    QCOMPARE(fleetViewSceneRect(titleWithoutBanner), titleWithBanner);

    stopUI();
}

void FleetViewUITest::_testFlightEndedNotice()
{
    _startFleetUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    // The totals of the flight the recorder hands over when the save failed, so no file is read
    QQuickItem* const notice = findItem(_rootItem, QStringLiteral("fleetFlightEndedNotice"));
    QVERIFY(notice);
    const auto showFlight = [notice](int seconds, int proximityAlerts) {
        const QVariantMap totals = {{QStringLiteral("durationSec"), seconds},
                                    {QStringLiteral("landed"), 2},
                                    {QStringLiteral("lost"), 0},
                                    {QStringLiteral("proximityAlerts"), proximityAlerts}};
        return QMetaObject::invokeMethod(notice, "showFlight", Q_ARG(QVariant, QString()), Q_ARG(QVariant, totals));
    };
    const QString totalsName = QStringLiteral("fleetFlightEndedNotice_totals");
    const QList<std::tuple<int, int, QString>> flights = {
        {22, 1, QStringLiteral("0 min 22 s · 2 landed · 0 lost · 1 proximity alert")},
        {1268, 2, QStringLiteral("21 min 8 s · 2 landed · 0 lost · 2 proximity alerts")},
        {60, 0, QStringLiteral("1 min 0 s · 2 landed · 0 lost · 0 proximity alerts")}};
    for (const auto& [seconds, proximityAlerts, expected] : flights) {
        QVERIFY(showFlight(seconds, proximityAlerts));
        QTRY_COMPARE_WITH_TIMEOUT(_itemTexts(totalsName), expected, TestTimeout::shortMs());
    }

    stopUI();
}

void FleetViewUITest::_testFlightSummary()
{
    _useTemporarySavePath();
    if (QTest::currentTestFailed()) {
        return;
    }

    _startFleetUI();
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(_openFleetSection(QStringLiteral("flightSummary")));
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetSummary_empty"), TestTimeout::mediumMs()),
             "Empty summary not shown without a saved flight");
    QVERIFY(_itemTexts(QStringLiteral("fleetSummary_empty")).contains(QStringLiteral("No fleet flight recorded yet")));
    stopUI();

    // The saved flights are listed when the page is built
    _writeFlight(QStringLiteral("fleet-flight-20261201-143102.json"), kFleetViewSampleFlight);
    if (QTest::currentTestFailed()) {
        return;
    }

    _startFleetUI();
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(_openFleetSection(QStringLiteral("flightSummary")));
    for (const int vehicleId : {1, 2}) {
        const QString rowName = QStringLiteral("fleetSummary_row_%1").arg(vehicleId);
        QVERIFY2(findVisibleItem(_rootItem, rowName, TestTimeout::mediumMs()),
                 qPrintable(rowName + QStringLiteral(" not listed")));
    }
    for (const QString& total : kFleetViewSummaryTotals) {
        const QString totalName = QStringLiteral("fleetSummary_total_") + total;
        QVERIFY2(findVisibleItem(_rootItem, totalName, 0), qPrintable(totalName + QStringLiteral(" not shown")));
    }
    QVERIFY(!findVisibleItem(_rootItem, QStringLiteral("fleetSummary_empty"), 0));

    // The events belong to the Table tab, the mode bands to the Timeline tab
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetSummary_events"), 0), "Events not shown");
    QVERIFY(clickButton(QStringLiteral("fleetSummary_tabTimeline")));
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetSummary_timeline"), TestTimeout::shortMs()),
             "Timeline not shown");
    QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetSummary_events"), 0),
                             TestTimeout::shortMs());

    QVERIFY(clickButton(QStringLiteral("fleetSummary_tabTable")));
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetSummary_events"), TestTimeout::shortMs()),
             "Events not shown back on the Table tab");
    QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetSummary_timeline"), 0),
                             TestTimeout::shortMs());

    stopUI();
}

void FleetViewUITest::_testSummaryShowsWholeTexts()
{
    _useTemporarySavePath();
    if (QTest::currentTestFailed()) {
        return;
    }
    _writeFlight(QStringLiteral("fleet-flight-20261202-003845.json"), kFleetViewWideIdsFlight);
    if (QTest::currentTestFailed()) {
        return;
    }

    _startFleetUI();
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(_openFleetSection(QStringLiteral("flightSummary")));

    // Titles, names and closest approaches show whole in both tabs
    const auto expectWholeTexts = [this](const QString& objectName) {
        QQuickItem* const item = findVisibleItem(_rootItem, objectName, TestTimeout::mediumMs());
        QVERIFY2(item, qPrintable(objectName + QStringLiteral(" not shown")));
        QTRY_VERIFY2_WITH_TIMEOUT(
            fleetViewCutTexts(item).isEmpty(),
            qPrintable(objectName + QStringLiteral(": ") + fleetViewCutTexts(item).join(QStringLiteral(", "))),
            TestTimeout::shortMs());
    };
    expectWholeTexts(QStringLiteral("fleetSummary_table"));
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY(_itemTexts(QStringLiteral("fleetSummary_row_255")).contains(QStringLiteral("13.4 m (Vehicle 128)")));

    QVERIFY(clickButton(QStringLiteral("fleetSummary_tabTimeline")));
    for (const QString& name :
         {QStringLiteral("fleetSummary_timelineTable"), QStringLiteral("fleetSummary_timelineBand_128"),
          QStringLiteral("fleetSummary_timelineBand_255")}) {
        expectWholeTexts(name);
        if (QTest::currentTestFailed()) {
            return;
        }
    }

    stopUI();
}

void FleetViewUITest::_testEmptyFleet()
{
    _useTemporarySavePath();
    if (QTest::currentTestFailed()) {
        return;
    }

    // Any QML warning on the way fails the test in strict log mode
    _startFleetUI();
    if (QTest::currentTestFailed()) {
        return;
    }
    QCOMPARE(MultiVehicleManager::instance()->vehicles()->count(), 0);

    QVERIFY(_openFleetSection(QStringLiteral("flightStatus")));
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetStatus_empty"), TestTimeout::mediumMs()),
             "Empty fleet not announced on the Flight status page");
    QVERIFY(_itemTexts(QStringLiteral("fleetStatus_empty")).contains(QStringLiteral("No vehicles connected")));

    QVERIFY(_openFleetSection(QStringLiteral("flightSummary")));
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetView_flightSummaryPage"), TestTimeout::mediumMs()),
             "Flight summary page not shown");

    stopUI();
}
