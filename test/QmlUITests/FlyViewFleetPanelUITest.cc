#include "FlyViewFleetPanelUITest.h"

#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QScopeGuard>
#include <QtCore/QSettings>
#include <QtCore/QVariant>
#include <QtGui/QGuiApplication>
#include <QtGui/QWindow>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QTest>

#include "AppSettings.h"
#include "Fact.h"
#include "FleetCommandController.h"
#include "FlyViewSettings.h"
#include "LinkManager.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"
#include "VehicleReadiness.h"

UT_REGISTER_TEST(FlyViewFleetPanelUITest, TestLabel::Integration)

namespace {

constexpr int kFleetPanelWindowWidth = 1280;
constexpr int kFleetPanelWindowHeight = 720;
constexpr int kFleetPanelCompactWindowHeight = 560;
constexpr int kFleetPanelCameraControlsMinHeight = 100;

// Where QGroundControl.saveBoolGlobalSetting() keeps the panel's expanded state (QGroundControlQmlGlobal, private)
constexpr const char* kFleetPanelSettingsGroup = "QGCQml";
constexpr const char* kFleetPanelExpandedKey = "FlyViewFleetPanelExpanded";

/// Raw stored value: invalid while the panel never saved its state.
QVariant fleetPanelStoredExpanded()
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetPanelSettingsGroup));
    return settings.value(QLatin1String(kFleetPanelExpandedKey));
}

/// Stores \a value, or removes the key when \a value is invalid.
void fleetPanelStoreExpanded(const QVariant& value)
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetPanelSettingsGroup));
    if (value.isValid()) {
        settings.setValue(QLatin1String(kFleetPanelExpandedKey), value);
    } else {
        settings.remove(QLatin1String(kFleetPanelExpandedKey));
    }
}

/// The state the panel restores on its next start (expanded when nothing was saved).
bool fleetPanelPersistedExpanded()
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetPanelSettingsGroup));
    return settings.value(QLatin1String(kFleetPanelExpandedKey), true).toBool();
}

/// Position and size of \a item in window coordinates, after its layout has been polished.
QRectF fleetPanelSceneRect(QQuickItem* item)
{
    for (QQuickItem* ancestor = item; ancestor; ancestor = ancestor->parentItem()) {
        ancestor->ensurePolished();
    }
    return QRectF(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height()));
}

/// Raw stored value of a global setting of the fleet windows: invalid while the key was never saved.
QVariant fleetPanelStoredGlobal(const char* key)
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetPanelSettingsGroup));
    return settings.value(QLatin1String(key));
}

/// Stores \a value, or removes the key when \a value is invalid.
void fleetPanelStoreGlobal(const char* key, const QVariant& value)
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetPanelSettingsGroup));
    if (value.isValid()) {
        settings.setValue(QLatin1String(key), value);
    } else {
        settings.remove(QLatin1String(key));
    }
}

/// The fleet messages window, which is a window of its own next to the main window.
QQuickWindow* fleetPanelMessagesWindow()
{
    for (QWindow* const window : QGuiApplication::topLevelWindows()) {
        if (window->objectName() == QLatin1String("fleetMessagesWindow")) {
            return qobject_cast<QQuickWindow*>(window);
        }
    }
    return nullptr;
}

/// Where the popup \a popup sits in window coordinates.
QRectF fleetPanelPopupRect(const QObject* popup)
{
    const auto* const parentItem = qobject_cast<const QQuickItem*>(popup->property("parent").value<QObject*>());
    const QPointF topLeft =
        parentItem ? parentItem->mapToScene(QPointF(popup->property("x").toReal(), popup->property("y").toReal()))
                   : QPointF();
    return QRectF(topLeft, QSizeF(popup->property("width").toReal(), popup->property("height").toReal()));
}

}  // namespace

QString FlyViewFleetPanelUITest::_visibleItemText(const QString& objectName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? item->property("text").toString() : QString();
}

QVariant FlyViewFleetPanelUITest::_visibleItemProperty(const QString& objectName, const char* propertyName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? item->property(propertyName) : QVariant();
}

QStringList FlyViewFleetPanelUITest::_descendantTexts(const QQuickItem* item)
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

void FlyViewFleetPanelUITest::_connectSecondArduCopter(QPointer<MockLink>& linkOut, Vehicle*& vehicleOut)
{
    linkOut = nullptr;
    vehicleOut = nullptr;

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
    QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->vehicles()->count(), 2, TestTimeout::shortMs());
}

void FlyViewFleetPanelUITest::_disconnectSecondArduCopter(const QPointer<MockLink>& link)
{
    if (link) {
        link->disconnect();
    }
    QVERIFY2(QTest::qWaitFor([] { return MultiVehicleManager::instance()->vehicles()->count() == 1; },
                             TestTimeout::mediumMs()),
             "Timeout waiting for the second vehicle to disconnect");
}

QString FlyViewFleetPanelUITest::_vehicleObjectName(const QString& prefix, const Vehicle* vehicle)
{
    return prefix + QString::number(vehicle->id());
}

void FlyViewFleetPanelUITest::_ignorePressureSensorNoise()
{
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Failed to connect to pressure backend")));
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Error Initializing Pressure Sensor")));
}

void FlyViewFleetPanelUITest::init()
{
    QmlUITestBase::init();

    // One send per vehicle, one second apart, so a command reaches its final status within a second
    FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
    _savedAttempts = settings->fleetCommandAttempts()->rawValue();
    _savedInterval = settings->fleetCommandIntervalSec()->rawValue();
    settings->fleetCommandAttempts()->setRawValue(1);
    settings->fleetCommandIntervalSec()->setRawValue(1);
}

void FlyViewFleetPanelUITest::runWithMockLink(const std::function<MockLink*()>& factory,
                                              const std::function<void(QPointer<MockLink>, Vehicle*)>& body)
{
    QmlUITestBase::runWithMockLink(factory, [this, &body](QPointer<MockLink> mockLink, Vehicle* vehicle) {
        // The default window follows the screen, and the scaled panel needs the same room on every machine
        _window->setMinimumWidth(0);
        _window->setMinimumHeight(0);
        _window->resize(kFleetPanelWindowWidth, kFleetPanelWindowHeight);
        QTRY_COMPARE_WITH_TIMEOUT(_window->height(), kFleetPanelWindowHeight, TestTimeout::shortMs());

        body(mockLink, vehicle);
    });
}

void FlyViewFleetPanelUITest::cleanup()
{
    QmlUITestBase::cleanup();

    FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
    settings->fleetCommandAttempts()->setRawValue(_savedAttempts);
    settings->fleetCommandIntervalSec()->setRawValue(_savedInterval);
}

void FlyViewFleetPanelUITest::_testPanelListsVehiclesAndCollapses()
{
    // The panel starts expanded when nothing was saved; leave the stored state as found
    const QVariant savedExpanded = fleetPanelStoredExpanded();
    const auto restoreExpanded = qScopeGuard([savedExpanded] { fleetPanelStoreExpanded(savedExpanded); });
    fleetPanelStoreExpanded(QVariant());

    // The gimbal probe goes unanswered once the link is cut, and the queue gives up on it. So does the request for
    // the available modes when the link is cut before the vehicle has answered it.
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_REQUEST_MESSAGE message: GIMBAL_MANAGER_INFORMATION")));
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_REQUEST_MESSAGE message: AVAILABLE_MODES")));
    ignoreLogMessage("Vehicle.StandardModes", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Failed to retrieve available modes")));

    runWithMockLink(
        [] { return MockLink::startPX4MockLink(); },
        [this](QPointer<MockLink> mockLink, Vehicle* vehicle) {
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs()),
                     "Fleet panel not visible");
            QVERIFY2(findVisibleItem(_rootItem, _vehicleObjectName(QStringLiteral("fleetVehicleRow_"), vehicle),
                                     TestTimeout::longMs()),
                     "Vehicle row not listed");

            const QString linkTextName = _vehicleObjectName(QStringLiteral("fleetLinkText_"), vehicle);
            QVERIFY2(findVisibleItem(_rootItem, linkTextName, TestTimeout::longMs()), "Link text not visible");
            QVERIFY(!_visibleItemText(linkTextName).isEmpty());
            QVERIFY(!_visibleItemText(linkTextName).contains(QStringLiteral("Comm Lost")));

            mockLink->setCommLost(true);
            QTRY_VERIFY_WITH_TIMEOUT(_visibleItemText(linkTextName).contains(QStringLiteral("Comm Lost")),
                                     TestTimeout::longMs());

            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetForceArmAllButton"), 0),
                     "FORCE ARM ALL not shown with the panel expanded");

            QVERIFY(clickButton(QStringLiteral("fleetPanelToggle")));
            QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetVehicleList"), 0),
                                     TestTimeout::shortMs());
            QVERIFY(findVisibleItem(_rootItem, QStringLiteral("fleetPanelHeader"), 0));
            QVERIFY2(!findVisibleItem(_rootItem, QStringLiteral("fleetForceArmAllButton"), 0),
                     "FORCE ARM ALL still shown with the panel collapsed");
            QVERIFY(!fleetPanelPersistedExpanded());

            QVERIFY(clickButton(QStringLiteral("fleetPanelToggle")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetVehicleList"), TestTimeout::shortMs()),
                     "Vehicle list not shown after expanding");
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetForceArmAllButton"), TestTimeout::shortMs()),
                     "FORCE ARM ALL not shown after expanding");
            QVERIFY(fleetPanelPersistedExpanded());
        });
}

void FlyViewFleetPanelUITest::_testRtlAllSendsWithoutConfirmation()
{
    runWithMockLink([] { return MockLink::startPX4MockLink(); },
                    [this](QPointer<MockLink>, Vehicle* vehicle) {
                        vehicle->setArmed(true, false /* showError */);
                        QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::mediumMs());
                        QVERIFY(vehicle->flightMode() != vehicle->rtlFlightMode());

                        // No click on the confirmation slider: RTL ALL must go out on its own
                        QVERIFY(clickButton(QStringLiteral("fleetRtlAllButton")));

                        QTRY_COMPARE_WITH_TIMEOUT(vehicle->flightMode(), vehicle->rtlFlightMode(),
                                                  TestTimeout::longMs());
                        const QString statusName = _vehicleObjectName(QStringLiteral("fleetCommandStatus_"), vehicle);
                        QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(statusName), QStringLiteral("RTL: confirmed"),
                                                  TestTimeout::longMs());
                        QVERIFY2(!findVisibleItem(_rootItem, QStringLiteral("guidedActionConfirmButton"), 0),
                                 "RTL ALL asked for a confirmation");
                        QVERIFY2(!findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), 0),
                                 "RTL ALL opened the confirmation overlay");
                    });
}

void FlyViewFleetPanelUITest::_testLandAllConfirmsInCenterOverlay()
{
    runWithMockLink(
        [] { return MockLink::startPX4MockLink(); },
        [this](QPointer<MockLink>, Vehicle* vehicle) {
            vehicle->setArmed(true, false /* showError */);
            QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::mediumMs());

            QVERIFY(clickButton(QStringLiteral("fleetLandAllButton")));

            QQuickItem* const overlay =
                findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs());
            QVERIFY2(overlay, "LAND ALL did not open the confirmation overlay");
            QQuickItem* const card =
                findVisibleItem(_rootItem, QStringLiteral("fleetConfirmCard"), TestTimeout::mediumMs());
            QVERIFY2(card, "Confirmation card not visible");

            // The card sits in the middle of the screen
            const QPointF overlayCenter = fleetPanelSceneRect(overlay).center();
            const QPointF cardCenter = fleetPanelSceneRect(card).center();
            QVERIFY2(qAbs(cardCenter.x() - overlayCenter.x()) <= 1.0 && qAbs(cardCenter.y() - overlayCenter.y()) <= 1.0,
                     qPrintable(QStringLiteral("Card centered at %1,%2 instead of %3,%4")
                                    .arg(cardCenter.x())
                                    .arg(cardCenter.y())
                                    .arg(overlayCenter.x())
                                    .arg(overlayCenter.y())));
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmTitle")), QStringLiteral("LAND ALL VEHICLES"));
            QVERIFY(
                _visibleItemText(QStringLiteral("fleetConfirmMessage")).startsWith(QStringLiteral("1 armed vehicles")));

            // Nothing is sent before the confirmation: the vehicle never reaches Land and no command status appears
            const QString statusName = _vehicleObjectName(QStringLiteral("fleetCommandStatus_"), vehicle);
            QVERIFY2(!QTest::qWaitFor([vehicle] { return vehicle->flightMode() == vehicle->landFlightMode(); },
                                      TestTimeout::shortMs()),
                     "Land was sent before the confirmation");
            QVERIFY(!findVisibleItem(_rootItem, statusName, 0));

            QVERIFY(clickButton(QStringLiteral("fleetConfirmAcceptButton")));

            QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), 0),
                                     TestTimeout::shortMs());
            QTRY_COMPARE_WITH_TIMEOUT(vehicle->flightMode(), vehicle->landFlightMode(), TestTimeout::longMs());
            QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(statusName), QStringLiteral("Land: confirmed"),
                                      TestTimeout::longMs());
        });
}

void FlyViewFleetPanelUITest::_testLandOverlayCancelSendsNothing()
{
    runWithMockLink(
        [] { return MockLink::startPX4MockLink(); },
        [this](QPointer<MockLink>, Vehicle* vehicle) {
            vehicle->setArmed(true, false /* showError */);
            QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::mediumMs());

            QVERIFY(clickButton(QStringLiteral("fleetLandAllButton")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs()),
                     "LAND ALL did not open the confirmation overlay");

            QVERIFY(clickButton(QStringLiteral("fleetConfirmCancelButton")));
            QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), 0),
                                     TestTimeout::shortMs());

            QVERIFY2(!QTest::qWaitFor([vehicle] { return vehicle->flightMode() == vehicle->landFlightMode(); },
                                      TestTimeout::shortMs()),
                     "Land was sent after the confirmation was cancelled");
            QVERIFY(!findVisibleItem(_rootItem, _vehicleObjectName(QStringLiteral("fleetCommandStatus_"), vehicle), 0));
        });
}

void FlyViewFleetPanelUITest::_testTakeoffAllSendsWithoutConfirmation()
{
    _ignorePressureSensorNoise();

    runWithMockLink([] { return MockLink::startPX4MockLink(); },
                    [this](QPointer<MockLink>, Vehicle* vehicle) {
                        QVERIFY(!vehicle->armed());

                        // No overlay and no slider: TAKEOFF ALL goes out on its own
                        QVERIFY(clickButton(QStringLiteral("fleetTakeoffAllButton")));
                        QVERIFY2(!findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), 0),
                                 "TAKEOFF ALL opened the confirmation overlay");
                        QVERIFY2(!findVisibleItem(_rootItem, QStringLiteral("guidedActionConfirmButton"), 0),
                                 "TAKEOFF ALL asked for a confirmation");

                        const int timeoutMs = 2 * FleetCommandController::kTakeoffStepTimeoutMs +
                                              FleetCommandController::kTakeoffClimbTimeoutMs;
                        QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed() && vehicle->airborne(), timeoutMs);
                        const QString statusName = _vehicleObjectName(QStringLiteral("fleetCommandStatus_"), vehicle);
                        QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(statusName), QStringLiteral("Takeoff: airborne"),
                                                  TestTimeout::mediumMs());
                    });
}

void FlyViewFleetPanelUITest::_testRebootNeedsTwoConfirmations()
{
    runWithMockLink(
        [] { return MockLink::startPX4MockLink(); },
        [this](QPointer<MockLink> mockLink, Vehicle* vehicle) {
            // The reboot ack is handled inside MockLink and makes the vehicle close its link, which drops the last
            // reference to the MockLink while the MockLink is still running
            const SharedLinkInterfacePtr keepLinkAlive =
                LinkManager::instance()->sharedLinkInterfacePointerForLink(mockLink.data());
            QVERIFY(keepLinkAlive);

            vehicle->setArmed(true, false /* showError */);
            QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::mediumMs());

            QVERIFY(clickButton(QStringLiteral("fleetRebootAllButton")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs()),
                     "REBOOT ALL did not open the confirmation overlay");
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmTitle")), QStringLiteral("REBOOT ALL AUTOPILOTS"));
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmStep")), QStringLiteral("Step 1 of 2"));
            QVERIFY(_visibleItemText(QStringLiteral("fleetConfirmMessage"))
                        .contains(QStringLiteral("1 of them are ARMED")));

            // The first confirmation only brings up the second one
            QVERIFY(clickButton(QStringLiteral("fleetConfirmAcceptButton")));
            QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(QStringLiteral("fleetConfirmTitle")),
                                      QStringLiteral("CONFIRM REBOOT"), TestTimeout::shortMs());
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmStep")), QStringLiteral("Step 2 of 2"));
            QQuickItem* const acceptButton = findVisibleItem(_rootItem, QStringLiteral("fleetConfirmAcceptButton"), 0);
            QVERIFY(acceptButton);
            QVERIFY2(!acceptButton->isEnabled(), "Second step accepts right away");

            // A tap on the disabled button changes nothing
            QVERIFY(clickButton(QStringLiteral("fleetConfirmAcceptButton")));
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmTitle")), QStringLiteral("CONFIRM REBOOT"));
            QVERIFY(MultiVehicleManager::instance()->activeVehicle() != nullptr);

            // After the delay the second step accepts, and the vehicle is restarted
            QTRY_VERIFY_WITH_TIMEOUT(acceptButton->isEnabled(), 1500 + TestTimeout::shortMs());
            QVERIFY(clickButton(QStringLiteral("fleetConfirmAcceptButton")));
            QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), 0),
                                     TestTimeout::shortMs());
            QTRY_VERIFY_WITH_TIMEOUT(MultiVehicleManager::instance()->activeVehicle() == nullptr,
                                     TestTimeout::longMs());
        });
}

void FlyViewFleetPanelUITest::_testResendFieldsEditSettings()
{
    runWithMockLink([] { return MockLink::startPX4MockLink(); },
                    [this](QPointer<MockLink>, Vehicle*) {
                        FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
                        QQuickItem* const attemptsField =
                            findVisibleItem(_rootItem, QStringLiteral("fleetAttemptsField"), TestTimeout::longMs());
                        QVERIFY2(attemptsField, "Sends field not visible");
                        QQuickItem* const intervalField =
                            findVisibleItem(_rootItem, QStringLiteral("fleetIntervalField"), TestTimeout::longMs());
                        QVERIFY2(intervalField, "Interval field not visible");

                        const auto edit = [](QQuickItem* field, const QString& text) {
                            field->setProperty("text", text);
                            return QMetaObject::invokeMethod(field, "editingFinished");
                        };

                        // A valid value is stored, and the fields refuse anything outside the Fact's range
                        QVERIFY(edit(attemptsField, QStringLiteral("5")));
                        QTRY_COMPARE_WITH_TIMEOUT(settings->fleetCommandAttempts()->rawValue().toInt(), 5,
                                                  TestTimeout::shortMs());
                        for (const QString& invalid : {QStringLiteral("0"), QStringLiteral("21")}) {
                            QVERIFY(edit(attemptsField, invalid));
                            QCOMPARE(settings->fleetCommandAttempts()->rawValue().toInt(), 5);
                        }

                        QVERIFY(edit(intervalField, QStringLiteral("7")));
                        QTRY_COMPARE_WITH_TIMEOUT(settings->fleetCommandIntervalSec()->rawValue().toInt(), 7,
                                                  TestTimeout::shortMs());
                        for (const QString& invalid : {QStringLiteral("0"), QStringLiteral("61")}) {
                            QVERIFY(edit(intervalField, invalid));
                            QCOMPARE(settings->fleetCommandIntervalSec()->rawValue().toInt(), 7);
                        }
                    });
}

void FlyViewFleetPanelUITest::_testConfirmOverlayClosesWhenFleetEmpty()
{
    runWithMockLink([] { return MockLink::startPX4MockLink(); },
                    [this](QPointer<MockLink> mockLink, Vehicle* vehicle) {
                        vehicle->setArmed(true, false /* showError */);
                        QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::mediumMs());

                        QVERIFY(clickButton(QStringLiteral("fleetLandAllButton")));
                        const QPointer<QQuickItem> overlay =
                            findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs());
                        QVERIFY2(overlay, "LAND ALL did not open the confirmation overlay");

                        // The last vehicle goes away while the overlay is open: it closes without running the command
                        disconnectMockLink(mockLink);
                        QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), 0),
                                                 TestTimeout::longMs());
                        QCOMPARE(overlay->property("currentStep").toInt(), 0);
                    });
}

void FlyViewFleetPanelUITest::_testFleetPanelLayoutWithMultiVehiclePanel()
{
    Fact* const multiVehiclePanel = SettingsManager::instance()->appSettings()->enableMultiVehiclePanel();
    const QVariant savedMultiVehiclePanel = multiVehiclePanel->rawValue();
    const auto restoreMultiVehiclePanel = qScopeGuard(
        [multiVehiclePanel, savedMultiVehiclePanel] { multiVehiclePanel->setRawValue(savedMultiVehiclePanel); });
    multiVehiclePanel->setRawValue(true);

    runWithMockLink(
        [] { return MockLink::startPX4MockLink(); },
        [this](QPointer<MockLink>, Vehicle* firstVehicle) {
            // MainWindowSavedState sets a minimum size that onscreen platforms enforce
            _window->setMinimumWidth(0);
            _window->setMinimumHeight(0);
            _window->resize(kFleetPanelWindowWidth, kFleetPanelWindowHeight);
            QTRY_COMPARE_WITH_TIMEOUT(_rootItem->width(), qreal(kFleetPanelWindowWidth), TestTimeout::shortMs());
            QTRY_COMPARE_WITH_TIMEOUT(_rootItem->height(), qreal(kFleetPanelWindowHeight), TestTimeout::shortMs());

            // The multi-vehicle panel only shows with at least two vehicles
            expectAppMessage(QRegularExpression(QStringLiteral("Connected to Vehicle [0-9]+")));
            const QPointer<MockLink> secondLink = MockLink::startPX4MockLink();
            QVERIFY(secondLink);
            const auto disconnectSecondLink = qScopeGuard([secondLink] {
                if (secondLink) {
                    secondLink->disconnect();
                }
                QVERIFY2(QTest::qWaitFor([] { return MultiVehicleManager::instance()->vehicles()->count() == 1; },
                                         TestTimeout::mediumMs()),
                         "Timeout waiting for the second vehicle to disconnect");
            });
            QTRY_VERIFY_WITH_TIMEOUT(MultiVehicleManager::instance()->getVehicleById(secondLink->vehicleId()),
                                     TestTimeout::longMs());
            verifyExpectedLogMessage();
            Vehicle* const secondVehicle = MultiVehicleManager::instance()->getVehicleById(secondLink->vehicleId());
            QVERIFY(secondVehicle != firstVehicle);
            QTRY_VERIFY_WITH_TIMEOUT(secondVehicle->isInitialConnectComplete(), TestTimeout::longMs());
            QCOMPARE(MultiVehicleManager::instance()->vehicles()->count(), 2);

            QQuickItem* const topRightPanel =
                findVisibleItem(_rootItem, QStringLiteral("flyViewTopRightPanel"), TestTimeout::longMs());
            QVERIFY2(topRightPanel, "Multi-vehicle panel not visible with two vehicles");
            QQuickItem* const fleetPanel =
                findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs());
            QVERIFY2(fleetPanel, "Fleet panel not visible");
            QQuickItem* const bottomRightRow =
                findVisibleItem(_rootItem, QStringLiteral("flyViewBottomRightRowLayout"), TestTimeout::longMs());
            QVERIFY2(bottomRightRow, "Bottom right instrument row not visible");

            const auto sceneRect = [](QQuickItem* item) {
                for (QQuickItem* ancestor = item; ancestor; ancestor = ancestor->parentItem()) {
                    ancestor->ensurePolished();
                }
                return QRectF(item->mapToScene(QPointF(0, 0)), QSizeF(item->width(), item->height()));
            };
            const auto windowRect = [this] { return QRectF(0, 0, _rootItem->width(), _rootItem->height()); };
            const auto panelsAreClear = [&] {
                const QRectF topRight = sceneRect(topRightPanel);
                const QRectF fleet = sceneRect(fleetPanel);
                const QRectF bottomRow = sceneRect(bottomRightRow);
                return topRight.bottom() <= fleet.top() && fleet.bottom() <= bottomRow.top() &&
                       windowRect().contains(topRight) && windowRect().contains(fleet) &&
                       windowRect().contains(bottomRow);
            };
            const auto panelsDescription = [&] {
                const auto text = [](const QRectF& rect) {
                    return QStringLiteral("(%1, %2, %3 x %4)")
                        .arg(rect.x())
                        .arg(rect.y())
                        .arg(rect.width())
                        .arg(rect.height());
                };
                return QStringLiteral("window %1, top right %2, fleet %3, bottom right %4")
                    .arg(text(windowRect()), text(sceneRect(topRightPanel)), text(sceneRect(fleetPanel)),
                         text(sceneRect(bottomRightRow)));
            };
            QTRY_VERIFY2_WITH_TIMEOUT(panelsAreClear(), qPrintable(panelsDescription()), TestTimeout::mediumMs());
        });
}

void FlyViewFleetPanelUITest::_testFleetPanelStaysBelowCameraControls()
{
    // With one vehicle the top right column holds the camera controls instead of the multi-vehicle panel
    runWithMockLink(
        [] { return MockLink::startPX4MockLink(MockConfiguration::OptionEnableCamera); },
        [this](QPointer<MockLink>, Vehicle* vehicle) {
            _window->setMinimumWidth(0);
            _window->setMinimumHeight(0);
            _window->resize(kFleetPanelWindowWidth, kFleetPanelCompactWindowHeight);
            QTRY_COMPARE_WITH_TIMEOUT(_rootItem->height(), qreal(kFleetPanelCompactWindowHeight),
                                      TestTimeout::shortMs());

            QQuickItem* const column =
                findVisibleItem(_rootItem, QStringLiteral("flyViewTopRightColumn"), TestTimeout::longMs());
            QVERIFY2(column, "Top right column not visible with one vehicle");
            QQuickItem* const fleetPanel =
                findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs());
            QVERIFY2(fleetPanel, "Fleet panel not visible");

            QVERIFY(vehicle->cameraManager());
            QTRY_VERIFY_WITH_TIMEOUT(fleetPanelSceneRect(column).height() > kFleetPanelCameraControlsMinHeight,
                                     TestTimeout::longMs());

            const auto description = [&] {
                const auto text = [](const QRectF& rect) {
                    return QStringLiteral("(%1, %2, %3 x %4)")
                        .arg(rect.x())
                        .arg(rect.y())
                        .arg(rect.width())
                        .arg(rect.height());
                };
                return QStringLiteral("top right column %1, fleet panel %2")
                    .arg(text(fleetPanelSceneRect(column)), text(fleetPanelSceneRect(fleetPanel)));
            };
            QTRY_VERIFY2_WITH_TIMEOUT(!fleetPanelSceneRect(column).intersects(fleetPanelSceneRect(fleetPanel)),
                                      qPrintable(description()), TestTimeout::mediumMs());
        });
}

void FlyViewFleetPanelUITest::_testActionButtonsStayPutWhileRetrying()
{
    // The link is cut below, and the queue gives up on the unanswered gimbal probe
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_REQUEST_MESSAGE message: GIMBAL_MANAGER_INFORMATION")));

    // Five sends keep the command busy long enough to look at the panel
    SettingsManager::instance()->flyViewSettings()->fleetCommandAttempts()->setRawValue(5);

    runWithMockLink(
        [] { return MockLink::startPX4MockLink(); },
        [this](QPointer<MockLink> mockLink, Vehicle* vehicle) {
            vehicle->setArmed(true, false /* showError */);
            QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::mediumMs());

            QList<QQuickItem*> buttons;
            QList<qreal> tops;
            for (const QString& name : {QStringLiteral("fleetTakeoffAllButton"), QStringLiteral("fleetRebootAllButton"),
                                        QStringLiteral("fleetForceArmAllButton"), QStringLiteral("fleetRtlAllButton"),
                                        QStringLiteral("fleetLandAllButton")}) {
                QQuickItem* const button = findVisibleItem(_rootItem, name, TestTimeout::longMs());
                QVERIFY2(button, qPrintable(name + QStringLiteral(" not visible")));
                buttons.append(button);
                tops.append(fleetPanelSceneRect(button).top());
            }

            // Without a link the command keeps retrying, which brings up the Stop button and the summary
            mockLink->setCommLost(true);
            QVERIFY(clickButton(QStringLiteral("fleetRtlAllButton")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetStopButton"), TestTimeout::mediumMs()),
                     "Stop retries not shown while retrying");
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetSummary"), TestTimeout::mediumMs()),
                     "Summary not shown while retrying");

            // A second tap on the same spot must hit the same action again, not Stop
            // The layout rounds fractional heights, which moves a button by half a pixel at most
            const auto buttonsStayPut = [&buttons, &tops] {
                for (int i = 0; i < buttons.count(); i++) {
                    if (qAbs(fleetPanelSceneRect(buttons[i]).top() - tops[i]) > 1.0) {
                        return false;
                    }
                }
                return true;
            };
            const auto describeButtons = [&buttons, &tops] {
                QStringList moves;
                for (int i = 0; i < buttons.count(); i++) {
                    moves.append(QStringLiteral("%1 from %2 to %3")
                                     .arg(buttons[i]->objectName())
                                     .arg(tops[i])
                                     .arg(fleetPanelSceneRect(buttons[i]).top()));
                }
                return moves.join(QStringLiteral(", "));
            };
            QTRY_VERIFY2_WITH_TIMEOUT(buttonsStayPut(), qPrintable(describeButtons()), TestTimeout::shortMs());

            QVERIFY(clickButton(QStringLiteral("fleetStopButton")));
        });
}

void FlyViewFleetPanelUITest::_testPanelIsScaledUp()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink([] { return MockLink::startAPMArduCopterMockLink(); },
                    [this](QPointer<MockLink>, Vehicle*) {
                        QQuickItem* const panel =
                            findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs());
                        QVERIFY2(panel, "Fleet panel not visible");
                        QQuickItem* const rtlButton =
                            findVisibleItem(_rootItem, QStringLiteral("fleetRtlAllButton"), TestTimeout::longMs());
                        QVERIFY2(rtlButton, "RTL ALL not visible");

                        const qreal contentScale = panel->property("contentScale").toReal();
                        QVERIFY2(qFuzzyCompare(contentScale, qreal(1.5)),
                                 qPrintable(QStringLiteral("contentScale is %1").arg(contentScale)));

                        const qreal baseFontPointSize = panel->property("baseFontPointSize").toReal();
                        const qreal buttonPointSize = rtlButton->property("pointSize").toReal();
                        QVERIFY2(baseFontPointSize > 0, "baseFontPointSize missing");
                        QVERIFY2(qFuzzyCompare(buttonPointSize, baseFontPointSize * 1.5),
                                 qPrintable(QStringLiteral("RTL ALL font is %1 pt instead of %2 pt")
                                                .arg(buttonPointSize)
                                                .arg(baseFontPointSize * 1.5)));
                    });
}

void FlyViewFleetPanelUITest::_testButtonRowsOrder()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle*) {
            const auto button = [this](const char* objectName) {
                return findVisibleItem(_rootItem, QLatin1String(objectName), TestTimeout::longMs());
            };
            QQuickItem* const rtl = button("fleetRtlAllButton");
            QQuickItem* const takeoff = button("fleetTakeoffAllButton");
            QQuickItem* const land = button("fleetLandAllButton");
            QQuickItem* const forceArm = button("fleetForceArmAllButton");
            QQuickItem* const reboot = button("fleetRebootAllButton");
            QQuickItem* const resend = button("fleetResendRow");
            QVERIFY2(rtl && takeoff && land && forceArm && reboot && resend, "A panel button is not visible");

            // The layout rounds fractional heights, which moves an item by half a pixel at most
            const qreal rtlTop = fleetPanelSceneRect(rtl).top();
            const qreal takeoffTop = fleetPanelSceneRect(takeoff).top();
            const qreal landTop = fleetPanelSceneRect(land).top();
            const qreal forceArmTop = fleetPanelSceneRect(forceArm).top();
            const qreal rebootTop = fleetPanelSceneRect(reboot).top();
            const qreal resendTop = fleetPanelSceneRect(resend).top();
            QVERIFY2(rtlTop < takeoffTop, "RTL ALL is not above TAKEOFF ALL");
            QVERIFY2(qAbs(takeoffTop - landTop) <= 1.0, "TAKEOFF ALL and LAND ALL are not in the same row");
            QVERIFY2(takeoffTop < forceArmTop, "TAKEOFF ALL is not above FORCE ARM ALL");
            QVERIFY2(qAbs(forceArmTop - rebootTop) <= 1.0, "FORCE ARM ALL and REBOOT ALL are not in the same row");
            QVERIFY2(forceArmTop < resendTop, "FORCE ARM ALL is not above the resend row");

            QVERIFY2(rtl->width() >= takeoff->width() + land->width(),
                     qPrintable(QStringLiteral("RTL ALL is %1 wide, narrower than TAKEOFF ALL (%2) plus LAND ALL (%3)")
                                    .arg(rtl->width())
                                    .arg(takeoff->width())
                                    .arg(land->width())));
        });
}

void FlyViewFleetPanelUITest::_testArmablePillFollowsReadiness()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink> mockLink, Vehicle* vehicle) {
            QVERIFY2(findVisibleItem(_rootItem, _vehicleObjectName(QStringLiteral("fleetArmableButton_"), vehicle),
                                     TestTimeout::longMs()),
                     "Readiness pill not shown");
            const QString dotName = _vehicleObjectName(QStringLiteral("fleetArmableDot_"), vehicle);
            const QString textName = _vehicleObjectName(QStringLiteral("fleetArmableText_"), vehicle);
            const auto expectStatus = [&](const QString& status, const QString& text) {
                QTRY_COMPARE_WITH_TIMEOUT(_visibleItemProperty(dotName, "armableStatus").toString(), status,
                                          TestTimeout::longMs());
                QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(textName), text, TestTimeout::shortMs());
            };

            mockLink->setPrearmCheck(true, false);
            expectStatus(QStringLiteral("notReady"), QStringLiteral("Not ready"));
            if (QTest::currentTestFailed()) {
                return;
            }

            mockLink->setPrearmCheck(true, true);
            expectStatus(QStringLiteral("ready"), QStringLiteral("Ready"));
            if (QTest::currentTestFailed()) {
                return;
            }

            vehicle->setArmed(true, false /* showError */);
            expectStatus(QStringLiteral("armed"), QStringLiteral("Armed"));
        });
}

void FlyViewFleetPanelUITest::_testArmReasonBalloon()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // The window opened by the Messages button saves its geometry and tab when it closes
    const QVariant savedGeometry = fleetPanelStoredGlobal("FleetMessagesWindowGeometry");
    const QVariant savedTab = fleetPanelStoredGlobal("FleetMessagesWindowTab");
    const auto restoreSettings = qScopeGuard([savedGeometry, savedTab] {
        fleetPanelStoreGlobal("FleetMessagesWindowGeometry", savedGeometry);
        fleetPanelStoreGlobal("FleetMessagesWindowTab", savedTab);
    });

    runWithMockLink([] { return MockLink::startAPMArduCopterMockLink(); },
                    [this](QPointer<MockLink> mockLink, Vehicle* vehicle) {
                        const auto closeMessagesWindow = qScopeGuard([] {
                            if (QQuickWindow* const window = fleetPanelMessagesWindow()) {
                                window->close();
                            }
                        });

                        mockLink->setPrearmCheck(true, false);
                        mockLink->sendStatusTextMessage(MAV_SEVERITY_CRITICAL,
                                                        QStringLiteral("PreArm: Compass not calibrated"));
                        QTRY_COMPARE_WITH_TIMEOUT(vehicle->prearmReasons().size(), 1, TestTimeout::longMs());

                        QQuickItem* const panel =
                            findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs());
                        QVERIFY2(panel, "Fleet panel not visible");
                        const auto popup = [this]() -> QObject* {
                            return _window->findChild<QObject*>(QStringLiteral("fleetArmReasonPopup"));
                        };
                        const auto popupOpen = [&popup] {
                            const QObject* const object = popup();
                            return object && object->property("visible").toBool();
                        };

                        // The options row leaves the list of vehicles little room, so its row needs a scroll
                        QVERIFY(clickButtonScrolled(_vehicleObjectName(QStringLiteral("fleetArmableButton_"), vehicle),
                                                    QStringLiteral("fleetVehicleList")));
                        QTRY_VERIFY_WITH_TIMEOUT(popupOpen(), TestTimeout::shortMs());
                        QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(QStringLiteral("fleetArmReasonTitle")),
                                                  QStringLiteral("Vehicle %1 · Not ready to arm").arg(vehicle->id()),
                                                  TestTimeout::shortMs());

                        QQuickItem* const reasonList =
                            findVisibleItem(_rootItem, QStringLiteral("fleetArmReasonList"), TestTimeout::shortMs());
                        QVERIFY2(reasonList, "Reason list not shown");
                        const QString reasonText = QStringLiteral("• Compass not calibrated");
                        QTRY_VERIFY2_WITH_TIMEOUT(_descendantTexts(reasonList).contains(reasonText),
                                                  qPrintable(_descendantTexts(reasonList).join(QStringLiteral(" | "))),
                                                  TestTimeout::shortMs());

                        // The balloon sits to the left of the panel
                        const QRectF popupRect = fleetPanelPopupRect(popup());
                        const QRectF panelRect = fleetPanelSceneRect(panel);
                        QVERIFY2(popupRect.right() <= panelRect.left() + 1.0,
                                 qPrintable(QStringLiteral("Balloon right edge %1, panel left edge %2")
                                                .arg(popupRect.right())
                                                .arg(panelRect.left())));

                        mockLink->clearReceivedMavCommandCounts();
                        QVERIFY(clickButton(QStringLiteral("fleetArmReasonCheckAgain")));
                        QTRY_COMPARE_WITH_TIMEOUT(mockLink->receivedMavCommandCount(MAV_CMD_RUN_PREARM_CHECKS), 1,
                                                  TestTimeout::mediumMs());

                        QVERIFY(clickButton(QStringLiteral("fleetArmReasonMessages")));
                        QTRY_VERIFY_WITH_TIMEOUT(!popupOpen(), TestTimeout::shortMs());
                        QTRY_VERIFY_WITH_TIMEOUT(fleetPanelMessagesWindow() && fleetPanelMessagesWindow()->isVisible(),
                                                 TestTimeout::mediumMs());
                    });
}

void FlyViewFleetPanelUITest::_testMuteButtonsMuteChosenVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // Mutes belong to the vehicle ids for the rest of the session
    const auto clearMutes = qScopeGuard([] { MultiVehicleManager::instance()->clearVehicleAudioMutes(); });

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle* firstVehicle) {
            QPointer<MockLink> secondLink;
            Vehicle* secondVehicle = nullptr;
            _connectSecondArduCopter(secondLink, secondVehicle);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectSecondLink =
                qScopeGuard([this, secondLink] { _disconnectSecondArduCopter(secondLink); });

            const QString firstMute = _vehicleObjectName(QStringLiteral("fleetMuteButton_"), firstVehicle);
            const QString secondMute = _vehicleObjectName(QStringLiteral("fleetMuteButton_"), secondVehicle);
            const QString muteAll = QStringLiteral("fleetMuteAllButton");
            QQuickItem* const firstButton = findVisibleItem(_rootItem, firstMute, TestTimeout::longMs());
            QQuickItem* const secondButton = findVisibleItem(_rootItem, secondMute, TestTimeout::longMs());
            QVERIFY2(firstButton && secondButton, "Mute buttons not shown");
            QCOMPARE(MultiVehicleManager::instance()->activeVehicle(), firstVehicle);

            const auto buttonSays = [](const QQuickItem* button, const QString& text) {
                return _descendantTexts(button).contains(text);
            };

            // The options row leaves the list of vehicles little room, so its rows need a scroll
            QVERIFY(clickButtonScrolled(firstMute, QStringLiteral("fleetVehicleList")));
            QTRY_VERIFY_WITH_TIMEOUT(firstVehicle->audioMuted(), TestTimeout::shortMs());
            QVERIFY(!secondVehicle->audioMuted());
            QTRY_VERIFY_WITH_TIMEOUT(firstButton->property("muted").toBool(), TestTimeout::shortMs());
            QVERIFY(buttonSays(firstButton, QStringLiteral("Muted")));
            QVERIFY(!secondButton->property("muted").toBool());
            QVERIFY(buttonSays(secondButton, QStringLiteral("Sound")));

            QVERIFY(clickButton(muteAll));
            QTRY_VERIFY_WITH_TIMEOUT(firstVehicle->audioMuted() && secondVehicle->audioMuted(), TestTimeout::shortMs());
            QTRY_VERIFY_WITH_TIMEOUT(_visibleItemProperty(muteAll, "allMuted").toBool(), TestTimeout::shortMs());

            QVERIFY(clickButton(muteAll));
            QTRY_VERIFY_WITH_TIMEOUT(!firstVehicle->audioMuted() && !secondVehicle->audioMuted(),
                                     TestTimeout::shortMs());
            QTRY_VERIFY_WITH_TIMEOUT(!_visibleItemProperty(muteAll, "allMuted").toBool(), TestTimeout::shortMs());
            QTRY_VERIFY_WITH_TIMEOUT(buttonSays(firstButton, QStringLiteral("Sound")), TestTimeout::shortMs());

            // Muting the other vehicle does not make it the active one
            QVERIFY(clickButtonScrolled(secondMute, QStringLiteral("fleetVehicleList")));
            QTRY_VERIFY_WITH_TIMEOUT(secondVehicle->audioMuted(), TestTimeout::shortMs());
            QCOMPARE(MultiVehicleManager::instance()->activeVehicle(), firstVehicle);
        });
}

void FlyViewFleetPanelUITest::_testFirmwareLabelsAndWarnings()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle* firstVehicle) {
            const QString firstIncompatible =
                _vehicleObjectName(QStringLiteral("fleetIncompatibleText_"), firstVehicle);
            QTRY_COMPARE_WITH_TIMEOUT(
                _visibleItemText(_vehicleObjectName(QStringLiteral("fleetFirmwareText_"), firstVehicle)),
                QStringLiteral("ArduCopter 4.7.0"), TestTimeout::longMs());
            QVERIFY(!findVisibleItem(_rootItem, firstIncompatible, 0));
            QVERIFY(!findVisibleItem(_rootItem, QStringLiteral("fleetMixedFirmwareLabel"), 0));

            QPointer<MockLink> secondLink;
            Vehicle* secondVehicle = nullptr;
            _connectSecondArduCopter(secondLink, secondVehicle);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectSecondLink =
                qScopeGuard([this, secondLink] { _disconnectSecondArduCopter(secondLink); });

            // The same firmware on both vehicles needs no warning
            QVERIFY(!findVisibleItem(_rootItem, QStringLiteral("fleetMixedFirmwareLabel"), 0));

            secondVehicle->setFirmwareVersion(4, 6, 2);
            const QString secondIncompatible =
                _vehicleObjectName(QStringLiteral("fleetIncompatibleText_"), secondVehicle);
            QTRY_VERIFY_WITH_TIMEOUT(findVisibleItem(_rootItem, secondIncompatible, 0), TestTimeout::mediumMs());
            QCOMPARE(_visibleItemText(secondIncompatible),
                     QStringLiteral("Not compatible: needs ArduPilot 4.7 or newer"));
            QTRY_VERIFY_WITH_TIMEOUT(findVisibleItem(_rootItem, QStringLiteral("fleetMixedFirmwareLabel"), 0),
                                     TestTimeout::shortMs());
            QVERIFY(!findVisibleItem(_rootItem, firstIncompatible, 0));
        });
}

void FlyViewFleetPanelUITest::_testForceArmChoosesVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink> firstLink, Vehicle* vehicleA) {
            QPointer<MockLink> secondLink;
            Vehicle* vehicleB = nullptr;
            _connectSecondArduCopter(secondLink, vehicleB);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectSecondLink =
                qScopeGuard([this, secondLink] { _disconnectSecondArduCopter(secondLink); });

            // Only vehicle A fails its pre-arm checks
            firstLink->setPrearmCheck(true, false);
            QTRY_VERIFY_WITH_TIMEOUT(!vehicleA->readiness()->canArm(), TestTimeout::longMs());

            QVERIFY(clickButton(QStringLiteral("fleetForceArmAllButton")));
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs()),
                     "FORCE ARM ALL did not open the confirmation overlay");
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmTitle")), QStringLiteral("FORCE ARM VEHICLES"));
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmStep")), QStringLiteral("Step 1 of 2"));

            const QString checkA = _vehicleObjectName(QStringLiteral("fleetConfirmVehicle_"), vehicleA);
            const QString checkB = _vehicleObjectName(QStringLiteral("fleetConfirmVehicle_"), vehicleB);
            QQuickItem* const checkBoxA = findVisibleItem(_rootItem, checkA, TestTimeout::shortMs());
            QQuickItem* const checkBoxB = findVisibleItem(_rootItem, checkB, TestTimeout::shortMs());
            QVERIFY2(checkBoxA && checkBoxB, "A vehicle row has no check box");
            QVERIFY(checkBoxA->property("checked").toBool());
            QVERIFY(checkBoxB->property("checked").toBool());
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmAcceptButton")), QStringLiteral("FORCE ARM 2"));

            // Taking vehicle B off the list leaves only vehicle A to arm
            QVERIFY(checkBoxB->setProperty("checked", false));
            QVERIFY(QMetaObject::invokeMethod(checkBoxB, "clicked"));
            QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(QStringLiteral("fleetConfirmAcceptButton")),
                                      QStringLiteral("FORCE ARM 1"), TestTimeout::shortMs());
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmSelectedCount")),
                     QStringLiteral("1 of 2 disarmed vehicles selected"));

            QVERIFY(clickButton(QStringLiteral("fleetConfirmAcceptButton")));
            QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(QStringLiteral("fleetConfirmTitle")),
                                      QStringLiteral("CONFIRM FORCE ARM"), TestTimeout::shortMs());
            QCOMPARE(_visibleItemText(QStringLiteral("fleetConfirmMessage")),
                     QStringLiteral("Second confirmation: force arm 1 vehicles now?"));
            QQuickItem* const acceptButton = findVisibleItem(_rootItem, QStringLiteral("fleetConfirmAcceptButton"), 0);
            QVERIFY(acceptButton);
            QVERIFY2(!acceptButton->isEnabled(), "Second step accepts right away");

            QTRY_VERIFY_WITH_TIMEOUT(acceptButton->isEnabled(), 1500 + TestTimeout::shortMs());
            QVERIFY(clickButton(QStringLiteral("fleetConfirmAcceptButton")));

            QTRY_VERIFY_WITH_TIMEOUT(vehicleA->armed(), TestTimeout::longMs());
            QTRY_COMPARE_WITH_TIMEOUT(
                _visibleItemText(_vehicleObjectName(QStringLiteral("fleetCommandStatus_"), vehicleA)),
                QStringLiteral("Force arm: armed"), TestTimeout::mediumMs());
            QVERIFY2(!vehicleB->armed(), "FORCE ARM armed a vehicle that was taken off the list");
        });
}
