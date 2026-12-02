#include "FleetToolsUITest.h"

#include <utility>

#include <QtCore/QAbstractItemModel>
#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QScopeGuard>
#include <QtCore/QSettings>
#include <QtGui/QGuiApplication>
#include <QtGui/QWindow>
#include <QtPositioning/QGeoCoordinate>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QTest>

#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FleetCommandController.h"
#include "FleetOperatorLog.h"
#include "FleetParameterProfiles.h"
#include "FlyViewSettings.h"
#include "GeoFenceController.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "PlanMasterController.h"
#include "QmlObjectListModel.h"
#include "RallyPointController.h"
#include "SettingsManager.h"
#include "Vehicle.h"

UT_REGISTER_TEST(FleetToolsUITest, TestLabel::Integration)

namespace {

constexpr int kFleetWindowWidth = 1280;
constexpr int kFleetWindowHeight = 720;

// The preferences of the fleet live in this QSettings group, written by BeSwarmFleetSettings
constexpr const char* kFleetSettingsGroup = "BeSwarmFleet";

// Where QGroundControl.saveGlobalSetting() keeps the window state (QGroundControlQmlGlobal, private)
constexpr const char* kFleetGlobalSettingsGroup = "QGCQml";
const QStringList kFleetWindowGeometryKeys = {QStringLiteral("FleetGoNoGoWindowGeometry"),
                                              QStringLiteral("FleetLogsWindowGeometry"),
                                              QStringLiteral("FleetOperatorLogWindowGeometry")};

const QString kProfileName = QStringLiteral("T");

/// The parameter used by the profile test: the ArduCopter 4.7 name of the waypoint speed.
const QString kProfileParameter = QStringLiteral("WP_SPD");

QMap<QString, QVariant> fleetSettingsKeys()
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetSettingsGroup));
    QMap<QString, QVariant> keys;
    for (const QString& key : settings.allKeys()) {
        keys.insert(key, settings.value(key));
    }
    return keys;
}

void restoreFleetSettingsKeys(const QMap<QString, QVariant>& keys)
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetSettingsGroup));
    settings.remove(QString());
    for (auto it = keys.cbegin(); it != keys.cend(); ++it) {
        settings.setValue(it.key(), it.value());
    }
}

/// The stored value of each of the fleet window keys; a key that was never saved is missing from the map.
QMap<QString, QVariant> fleetGlobalKeys()
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetGlobalSettingsGroup));
    QMap<QString, QVariant> keys;
    for (const QString& key : kFleetWindowGeometryKeys) {
        if (settings.contains(key)) {
            keys.insert(key, settings.value(key));
        }
    }
    return keys;
}

void restoreFleetGlobalKeys(const QMap<QString, QVariant>& keys)
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetGlobalSettingsGroup));
    for (const QString& key : kFleetWindowGeometryKeys) {
        if (keys.contains(key)) {
            settings.setValue(key, keys.value(key));
        } else {
            settings.remove(key);
        }
    }
}

Fact* profileParameter(Vehicle* vehicle)
{
    return vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, kProfileParameter);
}

}  // namespace

QString FleetToolsUITest::_visibleItemText(const QString& objectName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? item->property("text").toString() : QString();
}

QStringList FleetToolsUITest::_descendantTexts(const QQuickItem* item)
{
    QStringList texts;
    const QVariant text = item->property("text");
    if (text.isValid()) {
        texts.append(text.toString());
    }
    for (const QQuickItem* const child : item->childItems()) {
        texts.append(_descendantTexts(child));
    }
    return texts;
}

QQuickWindow* FleetToolsUITest::_topLevelWindow(const QString& objectName)
{
    for (QWindow* const window : QGuiApplication::topLevelWindows()) {
        if (window->objectName() == objectName) {
            return qobject_cast<QQuickWindow*>(window);
        }
    }
    return nullptr;
}

QQuickItem* FleetToolsUITest::_windowItem(QQuickWindow* window, const QString& objectName, int timeoutMs)
{
    return window ? findVisibleItem(window->contentItem(), objectName, timeoutMs) : nullptr;
}

void FleetToolsUITest::_clickWindowItem(QQuickWindow* window, QQuickItem* item)
{
    const QPointF center = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
}

void FleetToolsUITest::_connectExtraVehicle(QPointer<MockLink>& linkOut, Vehicle*& vehicleOut)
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

void FleetToolsUITest::_disconnectExtraVehicle(const QPointer<MockLink>& link, int remainingCount)
{
    if (link) {
        link->disconnect();
    }
    QVERIFY2(QTest::qWaitFor(
                 [remainingCount] { return MultiVehicleManager::instance()->vehicles()->count() == remainingCount; },
                 TestTimeout::mediumMs()),
             "Timeout waiting for an extra vehicle to disconnect");
}

void FleetToolsUITest::_openParameterEditor()
{
    navigateToConfigureView();
    if (QTest::currentTestFailed()) {
        return;
    }
    clickSidebarButton(QStringLiteral("vehicleConfig_parametersButton"));
    if (QTest::currentTestFailed()) {
        return;
    }
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("parameterEditor"), TestTimeout::longMs()),
             "Parameter editor not shown");
}

bool FleetToolsUITest::_openFleetSection(const QString& key)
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

void FleetToolsUITest::init()
{
    VehicleConfigUITestBase::init();

    _savedSettingsKeys = fleetSettingsKeys();
    _savedGlobalKeys = fleetGlobalKeys();
    _savedProfile = BeSwarmFleetSettings::instance()->currentProfile();

    // One send per vehicle, one second apart, so a command reaches its final status within a second
    FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
    _savedAttempts = settings->fleetCommandAttempts()->rawValue();
    _savedInterval = settings->fleetCommandIntervalSec()->rawValue();
    settings->fleetCommandAttempts()->setRawValue(1);
    settings->fleetCommandIntervalSec()->setRawValue(1);
}

void FleetToolsUITest::cleanup()
{
    VehicleConfigUITestBase::cleanup();

    // The profile file lives under the save path of the user
    FleetParameterProfiles::instance()->remove(kProfileName);
    BeSwarmFleetSettings::instance()->setCurrentProfile(_savedProfile);
    restoreFleetSettingsKeys(_savedSettingsKeys);
    restoreFleetGlobalKeys(_savedGlobalKeys);

    FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
    settings->fleetCommandAttempts()->setRawValue(_savedAttempts);
    settings->fleetCommandIntervalSec()->setRawValue(_savedInterval);
}

void FleetToolsUITest::runWithMockLink(const std::function<MockLink*()>& factory,
                                       const std::function<void(QPointer<MockLink>, Vehicle*)>& body)
{
    QmlUITestBase::runWithMockLink(factory, [this, &body](QPointer<MockLink> mockLink, Vehicle* vehicle) {
        // The default window follows the screen, and the scaled panel needs the same room on every machine
        _window->setMinimumWidth(0);
        _window->setMinimumHeight(0);
        _window->resize(kFleetWindowWidth, kFleetWindowHeight);
        QTRY_COMPARE_WITH_TIMEOUT(_window->height(), kFleetWindowHeight, TestTimeout::shortMs());

        body(mockLink, vehicle);
    });
}

void FleetToolsUITest::_testGoNoGoWindow()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink> linkA, Vehicle* vehicleA) {
            QPointer<MockLink> linkB;
            Vehicle* vehicleB = nullptr;
            _connectExtraVehicle(linkB, vehicleB);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectLinkB = qScopeGuard([this, linkB] { _disconnectExtraVehicle(linkB, 1); });
            const auto closeWindow = qScopeGuard([] {
                if (QQuickWindow* const window = _topLevelWindow(QStringLiteral("fleetGoNoGoWindow"))) {
                    window->close();
                }
            });

            // Only vehicle A fails its pre-arm checks
            linkA->setPrearmCheck(true, false);
            linkA->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Compass not calibrated"));
            QTRY_COMPARE_WITH_TIMEOUT(vehicleA->prearmReasons().size(), 1, TestTimeout::longMs());

            QVERIFY(clickButton(QStringLiteral("fleetGoNoGoButton")));
            QTRY_VERIFY_WITH_TIMEOUT(_topLevelWindow(QStringLiteral("fleetGoNoGoWindow")) &&
                                         _topLevelWindow(QStringLiteral("fleetGoNoGoWindow"))->isVisible(),
                                     TestTimeout::mediumMs());
            QQuickWindow* const window = _topLevelWindow(QStringLiteral("fleetGoNoGoWindow"));

            const QString resultName = QStringLiteral("fleetGoNoGoResult_%1").arg(vehicleA->id());
            const auto resultText = [this, window, &resultName] {
                // The chip is a rectangle; its label is the only text below it
                const QQuickItem* const item = _windowItem(window, resultName, 0);
                return item ? _descendantTexts(item).join(QString()) : QString();
            };
            QTRY_COMPARE_WITH_TIMEOUT(resultText(), QStringLiteral("NO-GO"), TestTimeout::longMs());

            // A click on a cell explains the check
            const QString cellName = QStringLiteral("fleetGoNoGoCell_%1_arming").arg(vehicleA->id());
            QQuickItem* const cell = _windowItem(window, cellName, TestTimeout::shortMs());
            QVERIFY2(cell, "Arming cell not shown");
            _clickWindowItem(window, cell);
            QTRY_VERIFY_WITH_TIMEOUT(
                [window] {
                    const QObject* const detail = window->findChild<QObject*>(QStringLiteral("fleetGoNoGoDetail"));
                    return detail && detail->property("visible").toBool();
                }(),
                TestTimeout::shortMs());

            // Opening the board is written to the operator log
            const FleetOperatorLog* const log = FleetOperatorLog::instance();
            QVERIFY(log->rowCount() > 0);
            const QModelIndex last = log->index(log->rowCount() - 1);
            QCOMPARE(log->data(last, FleetOperatorLog::ActionRole).toString(), QStringLiteral("Go/No-Go"));
        });
}

void FleetToolsUITest::_testProfileCompareAndApply()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // The compare table rebuilds when a vehicle goes away, and takes longer than the end of the test in a Debug build
    ignoreLogMessage("default", QtInfoMsg, QRegularExpression(QStringLiteral("Cannot create delegate")));
    // Cutting the links of both vehicles leaves their message interval requests unanswered
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_SET_MESSAGE_INTERVAL message: "
                                                       "(EXTENDED_SYS_STATE|HOME_POSITION)")));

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

            // Vehicle B starts with another speed than vehicle A
            const double profileValue = profileParameter(vehicleA)->rawValue().toDouble();
            profileParameter(vehicleB)->setRawValue(12.0);
            QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(profileParameter(vehicleB)->rawValue().toDouble(), 12.0) &&
                                         !vehicleB->parameterManager()->pendingWrites(),
                                     TestTimeout::longMs());

            _openParameterEditor();
            if (QTest::currentTestFailed()) {
                return;
            }
            QVERIFY(clickButton(QStringLiteral("parameterEditor_compareTab")));

            // The profile is a copy of vehicle A
            QVERIFY(clickButton(QStringLiteral("parameterEditor_manageProfiles")));
            QVERIFY2(waitForDialog(QStringLiteral("Fleet parameter profiles"), TestTimeout::mediumMs()),
                     "Profiles dialog not shown");
            QVERIFY(rejectDialog());
            QVERIFY2(FleetParameterProfiles::instance()->createFromVehicle(kProfileName, vehicleA).isEmpty(),
                     "The profile was not created");

            QQuickItem* const compareWith =
                findVisibleItem(_rootItem, QStringLiteral("parameterEditor_compareWith"), TestTimeout::mediumMs());
            QVERIFY2(compareWith, "Compare with combo not shown");
            const QString profileText = QStringLiteral("Profile \"%1\"").arg(kProfileName);
            int profileIndex = -1;
            const auto findProfileIndex = [compareWith, &profileText, &profileIndex] {
                return QMetaObject::invokeMethod(compareWith, "find", Q_RETURN_ARG(int, profileIndex),
                                                 Q_ARG(QString, profileText)) &&
                       profileIndex >= 0;
            };
            QTRY_VERIFY_WITH_TIMEOUT(findProfileIndex(), TestTimeout::shortMs());
            QVERIFY(compareWith->setProperty("currentIndex", profileIndex));
            QVERIFY(QMetaObject::invokeMethod(compareWith, "activated", Q_ARG(int, profileIndex)));

            // The differences row counts the values that are not the profile's, one count per vehicle
            const auto differencesTexts = [this] {
                const QQuickItem* const row =
                    findVisibleItem(_rootItem, QStringLiteral("parameterEditor_compareDifferences"), 0);
                return row ? _descendantTexts(row) : QStringList();
            };
            QTRY_VERIFY2_WITH_TIMEOUT(differencesTexts().contains(QStringLiteral("1")),
                                      qPrintable(differencesTexts().join(QStringLiteral(" | "))),
                                      TestTimeout::longMs());

            QVERIFY(clickButton(QStringLiteral("parameterEditor_applyProfile")));
            QVERIFY2(waitForDialog(QStringLiteral("Apply profile"), TestTimeout::mediumMs()),
                     "Apply profile dialog not shown");
            const QQuickItem* const applyB =
                findVisibleItem(_rootItem, QStringLiteral("parameterEditor_profileApplyVehicle_%1").arg(vehicleB->id()),
                                TestTimeout::shortMs());
            QVERIFY2(applyB, "Vehicle B not listed in the dialog");
            QVERIFY(applyB->property("checked").toBool());
            QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(QStringLiteral("parameterEditor_profileApplyCount")),
                                      QStringLiteral("Saves 1 values on 1 vehicles"), TestTimeout::shortMs());

            // The quotes of the profile name may be escaped in the log line
            expectAppMessage(QRegularExpression(
                QStringLiteral("Profile \\\\?\"%1\\\\?\": 1 of 1 values set on 1 vehicles\\.").arg(kProfileName)));
            QVERIFY(acceptDialog());

            QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(profileParameter(vehicleB)->rawValue().toDouble(), profileValue),
                                     TestTimeout::longMs());
            // The vehicles confirm the writes some time after the values change, and only then is the summary shown
            QVERIFY2(waitForDialog(QStringLiteral("BeSwarm"), TestTimeout::longMs()), "Summary not shown");
            verifyExpectedLogMessage();
        });
}

void FleetToolsUITest::_testFleetGeoFromPlan()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle*) {
            QPointer<MockLink> linkB;
            Vehicle* vehicleB = nullptr;
            _connectExtraVehicle(linkB, vehicleB);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectLinkB = qScopeGuard([this, linkB] { _disconnectExtraVehicle(linkB, 1); });

            QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewPlan")),
                     "Failed to navigate to Plan view");
            QQuickItem* const planView = findVisibleItem(_rootItem, QStringLiteral("mainView_plan"), 2000);
            QVERIFY2(planView, "Plan view did not appear");
            auto* const planController =
                qvariant_cast<PlanMasterController*>(planView->property("_planMasterController"));
            QVERIFY2(planController, "Plan view has no PlanMasterController");

            // A fence and the one rally point that is the centre of the fleet rally points
            const QGeoCoordinate center(47.3977, 8.5456);
            planController->geoFenceController()->addInclusionPolygon(
                QGeoCoordinate(center.latitude() + 0.001, center.longitude() - 0.001),
                QGeoCoordinate(center.latitude() - 0.001, center.longitude() + 0.001));
            planController->rallyPointController()->addPoint(center);

            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("planView_fleetGeoButton"), TestTimeout::mediumMs()),
                     "Fleet fence and rally button not shown with two vehicles");
            QVERIFY(clickButton(QStringLiteral("planView_fleetGeoButton")));

            QQuickItem* const sendButton =
                findVisibleItem(_rootItem, QStringLiteral("fleetGeoSendButton"), TestTimeout::mediumMs());
            QVERIFY2(sendButton, "Send button not shown");
            QTRY_VERIFY_WITH_TIMEOUT(sendButton->isEnabled(), TestTimeout::shortMs());
            QCOMPARE(_visibleItemText(QStringLiteral("fleetGeoSendButton")),
                     QStringLiteral("Send fence and rally to 2 drones"));

            expectAppMessage(QRegularExpression(QStringLiteral("\"Fence and rally: 2 of 2 vehicles\\.\"")));
            QVERIFY(clickButton(QStringLiteral("fleetGeoSendButton")));
            QVERIFY2(waitForDialog(QStringLiteral("Fence and rally: 2 of 2 drones"), TestTimeout::longMs()),
                     "Result dialog not shown");
            verifyExpectedLogMessage();
        });
}

void FleetToolsUITest::_testFleetLogsWindow()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // The default SBC log address is on the fleet network (100 + MAV_SYSID): the download must not reach it
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const QString savedLogUrlTemplate = settings->sbcLogUrlTemplate();
    settings->setSbcLogUrlTemplate(QString());
    const auto restoreTemplate =
        qScopeGuard([settings, savedLogUrlTemplate] { settings->setSbcLogUrlTemplate(savedLogUrlTemplate); });

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle* vehicle) {
            const auto closeWindows = qScopeGuard([] {
                for (const QString& name :
                     {QStringLiteral("fleetLogsWindow"), QStringLiteral("fleetOperatorLogWindow")}) {
                    if (QQuickWindow* const window = _topLevelWindow(name)) {
                        window->close();
                    }
                }
            });

            QVERIFY(_openFleetSection(QStringLiteral("fleetLogs")));
            QTRY_VERIFY_WITH_TIMEOUT(_topLevelWindow(QStringLiteral("fleetLogsWindow")) &&
                                         _topLevelWindow(QStringLiteral("fleetLogsWindow"))->isVisible(),
                                     TestTimeout::mediumMs());
            QQuickWindow* const logsWindow = _topLevelWindow(QStringLiteral("fleetLogsWindow"));

            // A MockLink without log files answers the log list in a way the controller warns about
            ignoreLogMessage(
                "AnalyzeView.OnboardLogController", QtWarningMsg,
                QRegularExpression(QStringLiteral("out-of-bound index|Too many errors retreiving log list")));
            ignoreLogMessage(
                "Comms.MockLink.MockLink", QtWarningMsg,
                QRegularExpression(QStringLiteral("_handleLogRequestList cannot handle partial requests")));

            // The rows are listed when the download starts
            QQuickItem* const downloadButton =
                _windowItem(logsWindow, QStringLiteral("fleetLogsDownloadButton"), TestTimeout::shortMs());
            QVERIFY2(downloadButton, "Download button not shown");
            _clickWindowItem(logsWindow, downloadButton);
            QVERIFY2(
                _windowItem(logsWindow, QStringLiteral("fleetLogsRow_%1").arg(vehicle->id()), TestTimeout::mediumMs()),
                "Vehicle row not listed in the fleet logs window");

            // The whole drone name fits its column instead of running into the autopilot log column
            const QQuickItem* const droneName =
                _windowItem(logsWindow, QStringLiteral("fleetLogsDrone_%1").arg(vehicle->id()), TestTimeout::shortMs());
            QVERIFY2(droneName, "Drone name not shown");
            QTRY_VERIFY2_WITH_TIMEOUT(droneName->implicitWidth() <= droneName->width(),
                                      qPrintable(QStringLiteral("The name is %1 px wide, its column %2 px")
                                                     .arg(droneName->implicitWidth())
                                                     .arg(droneName->width())),
                                      TestTimeout::shortMs());

            // Each column title sits over the column of the rows
            const auto sceneX = [this, logsWindow](const QString& objectName) {
                const QQuickItem* const item = _windowItem(logsWindow, objectName);
                return item ? item->mapToScene(QPointF()).x() : -1.0;
            };
            for (const auto& [title, column] :
                 {std::pair{QStringLiteral("fleetLogsDroneTitle"), QStringLiteral("fleetLogsDrone_%1")},
                  std::pair{QStringLiteral("fleetLogsAutopilotTitle"), QStringLiteral("fleetLogsAutopilot_%1")},
                  std::pair{QStringLiteral("fleetLogsSbcTitle"), QStringLiteral("fleetLogsSbc_%1")}}) {
                const QString columnName = column.arg(vehicle->id());
                QVERIFY2(_windowItem(logsWindow, title) && _windowItem(logsWindow, columnName),
                         qPrintable(title + QStringLiteral(" or ") + columnName + QStringLiteral(" not shown")));
                QTRY_COMPARE_WITH_TIMEOUT(sceneX(title), sceneX(columnName), TestTimeout::shortMs());
            }
            QTRY_VERIFY_WITH_TIMEOUT(downloadButton->isEnabled(), TestTimeout::longMs());

            QVERIFY(_openFleetSection(QStringLiteral("operatorLog")));
            QTRY_VERIFY_WITH_TIMEOUT(_topLevelWindow(QStringLiteral("fleetOperatorLogWindow")) &&
                                         _topLevelWindow(QStringLiteral("fleetOperatorLogWindow"))->isVisible(),
                                     TestTimeout::mediumMs());
        });
}

void FleetToolsUITest::_testRestartAllFromFleetView()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // Cutting the link of an armed vehicle in the middle of its start-up leaves these requests unanswered
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_REQUEST_MESSAGE message: GIMBAL_MANAGER_INFORMATION")));
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_REQUEST_MESSAGE message: AVAILABLE_MODES")));
    ignoreLogMessage("Vehicle.StandardModes", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Failed to retrieve available modes")));

    // A command to a vehicle without a link keeps retrying, so Restart All finds it busy
    FlyViewSettings* const flyViewSettings = SettingsManager::instance()->flyViewSettings();
    flyViewSettings->fleetCommandAttempts()->setRawValue(5);
    flyViewSettings->fleetCommandIntervalSec()->setRawValue(2);

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink> mockLink, Vehicle* vehicle) {
            vehicle->setArmed(true, false /* showError */);
            QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::mediumMs());
            mockLink->setCommLost(true);

            // The fleet panel and the Fleet view share the controller of the main window
            const QPointer<FleetCommandController> controller =
                qobject_cast<FleetCommandController*>(_window->property("fleetController").value<QObject*>());
            QVERIFY2(controller, "The main window has no fleet controller");
            controller->rtlAll();
            QVERIFY(controller->busy());

            QVERIFY(_openFleetSection(QStringLiteral("restartAll")));
            QVERIFY2(waitForDialog(QStringLiteral("Restart All")), "Restart All dialog not shown");
            QQuickItem* const warning =
                findVisibleItem(_rootItem, QStringLiteral("restartAllArmedWarning"), TestTimeout::shortMs());
            QVERIFY2(warning, "Armed warning not shown");
            QVERIFY2(warning->property("text").toString().startsWith(
                         QStringLiteral("Vehicle %1 is ARMED").arg(vehicle->id())),
                     qPrintable(warning->property("text").toString()));

            expectAppMessage(QRegularExpression(
                QStringLiteral("\"All vehicles forgotten\\. Vehicles that are still transmitting will show up again "
                               "by themselves\\.\"")));
            QVERIFY(acceptDialog());

            QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->vehicles()->count(), 0, TestTimeout::longMs());
            QTRY_VERIFY_WITH_TIMEOUT(!controller->busy(), TestTimeout::shortMs());
            // The notice follows the last vehicle leaving, one poll later
            QVERIFY2(waitForDialog(QStringLiteral("BeSwarm"), TestTimeout::longMs()), "Restart notice not shown");
            verifyExpectedLogMessage();
        });
}
