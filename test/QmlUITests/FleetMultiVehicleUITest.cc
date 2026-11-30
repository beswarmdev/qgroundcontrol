#include "FleetMultiVehicleUITest.h"

#include <algorithm>

#include <QtCore/QAbstractItemModel>
#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QScopeGuard>
#include <QtCore/QSettings>
#include <QtGui/QGuiApplication>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QTest>

#include "Fact.h"
#include "FleetCommandController.h"
#include "FleetMessageModel.h"
#include "FleetParameterCompareModel.h"
#include "FlyViewSettings.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"

UT_REGISTER_TEST(FleetMultiVehicleUITest, TestLabel::Integration)

namespace {

// Where QGroundControl.saveGlobalSetting() keeps the window state (QGroundControlQmlGlobal, private), next to the
// state FlyViewFleetPanelUITest saves for the panel
constexpr const char* kFleetUiSettingsGroup = "QGCQml";
constexpr const char* kFleetUiGeometryKey = "FleetMessagesWindowGeometry";
constexpr const char* kFleetUiTabKey = "FleetMessagesWindowTab";

QVariant fleetUiStoredValue(const char* key)
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetUiSettingsGroup));
    return settings.value(QLatin1String(key));
}

/// Stores \a value, or removes the key when \a value is invalid.
void fleetUiStoreValue(const char* key, const QVariant& value)
{
    QSettings settings;
    settings.beginGroup(QLatin1String(kFleetUiSettingsGroup));
    if (value.isValid()) {
        settings.setValue(QLatin1String(key), value);
    } else {
        settings.remove(QLatin1String(key));
    }
}

/// The parameter used by the parameter tests: the ArduCopter 4.7 name of the waypoint speed.
const QString kFleetUiParameter = QStringLiteral("WP_SPD");

Fact* fleetUiParameter(Vehicle* vehicle)
{
    return vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, kFleetUiParameter);
}

}  // namespace

void FleetMultiVehicleUITest::init()
{
    VehicleConfigUITestBase::init();

    _savedGeometry = fleetUiStoredValue(kFleetUiGeometryKey);
    _savedTab = fleetUiStoredValue(kFleetUiTabKey);

    // A command to a vehicle without a link keeps retrying, so Restart All finds it busy
    FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
    _savedAttempts = settings->fleetCommandAttempts()->rawValue();
    _savedInterval = settings->fleetCommandIntervalSec()->rawValue();
    settings->fleetCommandAttempts()->setRawValue(5);
    settings->fleetCommandIntervalSec()->setRawValue(2);
}

void FleetMultiVehicleUITest::cleanup()
{
    VehicleConfigUITestBase::cleanup();

    fleetUiStoreValue(kFleetUiGeometryKey, _savedGeometry);
    fleetUiStoreValue(kFleetUiTabKey, _savedTab);

    FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
    settings->fleetCommandAttempts()->setRawValue(_savedAttempts);
    settings->fleetCommandIntervalSec()->setRawValue(_savedInterval);
}

void FleetMultiVehicleUITest::_connectExtraVehicle(const std::function<MockLink*()>& factory,
                                                   QPointer<MockLink>& linkOut, Vehicle*& vehicleOut)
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
    // The connection notice is a modal dialog that would swallow the clicks of the test
    QVERIFY2(acceptDialog(TestTimeout::mediumMs()), "Connection notice not shown");
    vehicleOut = MultiVehicleManager::instance()->getVehicleById(vehicleId);
    QTRY_VERIFY_WITH_TIMEOUT(vehicleOut->isInitialConnectComplete(), TestTimeout::longMs());
    QTRY_VERIFY_WITH_TIMEOUT(vehicleOut->parameterManager()->parametersReady(), TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->vehicles()->count(), connectedCount + 1,
                              TestTimeout::shortMs());
}

void FleetMultiVehicleUITest::_disconnectExtraVehicle(const QPointer<MockLink>& link, int remainingCount)
{
    if (link) {
        link->disconnect();
    }
    QVERIFY2(QTest::qWaitFor(
                 [remainingCount] { return MultiVehicleManager::instance()->vehicles()->count() == remainingCount; },
                 TestTimeout::mediumMs()),
             "Timeout waiting for an extra vehicle to disconnect");
}

QString FleetMultiVehicleUITest::_visibleItemText(const QString& objectName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? item->property("text").toString() : QString();
}

QQuickWindow* FleetMultiVehicleUITest::_messagesWindow()
{
    for (QWindow* const window : QGuiApplication::topLevelWindows()) {
        if (window->objectName() == QLatin1String("fleetMessagesWindow")) {
            return qobject_cast<QQuickWindow*>(window);
        }
    }
    return nullptr;
}

QQuickItem* FleetMultiVehicleUITest::_windowItem(const QString& objectName, int timeoutMs)
{
    QQuickWindow* const window = _messagesWindow();
    return window ? findVisibleItem(window->contentItem(), objectName, timeoutMs) : nullptr;
}

bool FleetMultiVehicleUITest::_clickInWindow(const QString& objectName)
{
    QQuickItem* const item = _windowItem(objectName, TestTimeout::shortMs());
    return item && QMetaObject::invokeMethod(item, "clicked");
}

bool FleetMultiVehicleUITest::_setCheckedInWindow(const QString& objectName, bool checked)
{
    QQuickItem* const item = _windowItem(objectName, TestTimeout::shortMs());
    return item && item->setProperty("checked", checked) && QMetaObject::invokeMethod(item, "clicked");
}

void FleetMultiVehicleUITest::_openMessagesWindow()
{
    QVERIFY(clickButton(QStringLiteral("fleetMessagesButton")));
    QTRY_VERIFY_WITH_TIMEOUT(_messagesWindow() && _messagesWindow()->isVisible(), TestTimeout::mediumMs());
}

QAbstractItemModel* FleetMultiVehicleUITest::_windowListModel(const QString& objectName)
{
    const QQuickItem* const list = _windowItem(objectName);
    return list ? qobject_cast<QAbstractItemModel*>(list->property("model").value<QObject*>()) : nullptr;
}

QList<int> FleetMultiVehicleUITest::_rowVehicleIds(const QAbstractItemModel* model)
{
    QList<int> ids;
    for (int row = 0; row < model->rowCount(); row++) {
        ids.append(model->data(model->index(row, 0), FleetMessageModel::VehicleIdRole).toInt());
    }
    return ids;
}

QList<int> FleetMultiVehicleUITest::_rowSeverities(const QAbstractItemModel* model)
{
    QList<int> severities;
    for (int row = 0; row < model->rowCount(); row++) {
        severities.append(model->data(model->index(row, 0), FleetMessageModel::SeverityRole).toInt());
    }
    return severities;
}

void FleetMultiVehicleUITest::_openParameterEditor()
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

void FleetMultiVehicleUITest::_testMessagesWindowListTab()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink> firstLink, Vehicle* firstVehicle) {
            QPointer<MockLink> secondLink;
            Vehicle* secondVehicle = nullptr;
            _connectExtraVehicle([] { return MockLink::startAPMArduCopterMockLink(); }, secondLink, secondVehicle);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectSecondLink =
                qScopeGuard([this, secondLink] { _disconnectExtraVehicle(secondLink, 1); });

            // Start from an empty list so that the boot messages cannot change the counts below
            MultiVehicleManager::instance()->fleetMessages()->clearAll();

            _openMessagesWindow();
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto closeWindow = qScopeGuard([] {
                if (QQuickWindow* const window = _messagesWindow()) {
                    window->close();
                }
            });
            QVERIFY(_clickInWindow(QStringLiteral("fleetMessagesTabList")));

            QQuickItem* const list = _windowItem(QStringLiteral("fleetMessagesList"), TestTimeout::mediumMs());
            QVERIFY2(list, "Message list not shown");
            const int firstCount = list->property("count").toInt();

            firstLink->sendStatusTextMessage(MAV_SEVERITY_WARNING, QStringLiteral("fleet ui one"));
            secondLink->sendStatusTextMessage(MAV_SEVERITY_ERROR, QStringLiteral("fleet ui two"));
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), firstCount + 2, TestTimeout::mediumMs());
            const QString firstId = QString::number(firstVehicle->id());
            const QString secondId = QString::number(secondVehicle->id());
            QTRY_VERIFY_WITH_TIMEOUT(_windowItem(QStringLiteral("fleetMessagesErrors_") + secondId),
                                     TestTimeout::shortMs());

            // Hiding a vehicle takes its messages out of the list
            QVERIFY(_setCheckedInWindow(QStringLiteral("fleetMessagesFilter_") + firstId, false));
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), firstCount + 1, TestTimeout::shortMs());
            QVERIFY(_clickInWindow(QStringLiteral("fleetMessagesShowAllButton")));
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), firstCount + 2, TestTimeout::shortMs());

            QVERIFY(_clickInWindow(QStringLiteral("fleetMessagesOnly_") + secondId));
            const QAbstractItemModel* const model = _windowListModel(QStringLiteral("fleetMessagesList"));
            QVERIFY(model);
            const auto onlySecondVehicleShown = [model, secondVehicle] {
                const QList<int> ids = _rowVehicleIds(model);
                return !ids.isEmpty() && std::all_of(ids.cbegin(), ids.cend(), [secondVehicle](int id) {
                    return id == int(secondVehicle->id());
                });
            };
            QTRY_VERIFY_WITH_TIMEOUT(onlySecondVehicleShown(), TestTimeout::shortMs());
            QVERIFY(_clickInWindow(QStringLiteral("fleetMessagesShowAllButton")));
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), firstCount + 2, TestTimeout::shortMs());

            // Errors only: the warning of the first vehicle is gone
            QVERIFY(_setCheckedInWindow(QStringLiteral("fleetMessagesSeverityErrors"), true));
            const auto onlyErrorsShown = [model] {
                const QList<int> severities = _rowSeverities(model);
                return !severities.isEmpty() &&
                       std::all_of(severities.cbegin(), severities.cend(), [](int severity) { return severity <= 3; });
            };
            QTRY_VERIFY_WITH_TIMEOUT(onlyErrorsShown(), TestTimeout::shortMs());
            const auto listHasText = [model](const QString& text) {
                for (int row = 0; row < model->rowCount(); row++) {
                    if (model->data(model->index(row, 0), FleetMessageModel::PlainTextRole).toString().contains(text)) {
                        return true;
                    }
                }
                return false;
            };
            QVERIFY(!listHasText(QStringLiteral("fleet ui one")));
            QVERIFY(listHasText(QStringLiteral("fleet ui two")));
            QVERIFY(_setCheckedInWindow(QStringLiteral("fleetMessagesSeverityAll"), true));
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), firstCount + 2, TestTimeout::shortMs());

            // The text filter keeps the rows which contain the text
            QQuickItem* const textFilter =
                _windowItem(QStringLiteral("fleetMessagesTextFilter"), TestTimeout::shortMs());
            QVERIFY2(textFilter, "Text filter not shown");
            QVERIFY(textFilter->setProperty("text", QStringLiteral("ui one")));
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), 1, TestTimeout::shortMs());
            QVERIFY(textFilter->setProperty("text", QString()));
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), firstCount + 2, TestTimeout::shortMs());

            QVERIFY(_clickInWindow(QStringLiteral("fleetMessagesClearAllButton")));
            QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), 0, TestTimeout::shortMs());
            QVERIFY(_windowItem(QStringLiteral("fleetMessagesEmptyLabel"), TestTimeout::shortMs()));
            QVERIFY(firstVehicle->formattedMessages().isEmpty());
        });
}

void FleetMultiVehicleUITest::_testMessagesWindowColumnsTab()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink> firstLink, Vehicle* firstVehicle) {
            QPointer<MockLink> secondLink;
            Vehicle* secondVehicle = nullptr;
            _connectExtraVehicle([] { return MockLink::startAPMArduCopterMockLink(); }, secondLink, secondVehicle);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectSecondLink =
                qScopeGuard([this, secondLink] { _disconnectExtraVehicle(secondLink, 1); });
            const auto closeWindow = qScopeGuard([] {
                if (QQuickWindow* const window = _messagesWindow()) {
                    window->close();
                }
            });

            // One message each, on an otherwise empty list
            MultiVehicleManager::instance()->fleetMessages()->clearAll();
            firstLink->sendStatusTextMessage(MAV_SEVERITY_WARNING, QStringLiteral("fleet ui one"));
            secondLink->sendStatusTextMessage(MAV_SEVERITY_WARNING, QStringLiteral("fleet ui two"));
            QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->fleetMessages()->count(), 2,
                                      TestTimeout::mediumMs());

            _openMessagesWindow();
            if (QTest::currentTestFailed()) {
                return;
            }
            QVERIFY(_clickInWindow(QStringLiteral("fleetMessagesTabColumns")));

            const QString firstId = QString::number(firstVehicle->id());
            const QString secondId = QString::number(secondVehicle->id());
            QVERIFY(_windowItem(QStringLiteral("fleetMessagesColumn_") + firstId, TestTimeout::mediumMs()));
            QVERIFY(_windowItem(QStringLiteral("fleetMessagesColumn_") + secondId, TestTimeout::mediumMs()));
            const QString firstList = QStringLiteral("fleetMessagesColumnList_") + firstId;
            const QString secondList = QStringLiteral("fleetMessagesColumnList_") + secondId;
            const auto listCount = [this](const QString& objectName) {
                const QQuickItem* const list = _windowItem(objectName);
                return list ? list->property("count").toInt() : -1;
            };
            QTRY_COMPARE_WITH_TIMEOUT(listCount(firstList), 1, TestTimeout::mediumMs());

            QVERIFY(_clickInWindow(QStringLiteral("fleetMessagesColumnClear_") + firstId));
            QTRY_COMPARE_WITH_TIMEOUT(listCount(firstList), 0, TestTimeout::shortMs());
            QCOMPARE(listCount(secondList), 1);
            QVERIFY(firstVehicle->formattedMessages().isEmpty());

            // The window opens on the tab it was closed on
            _messagesWindow()->close();
            QTRY_VERIFY_WITH_TIMEOUT(!_messagesWindow()->isVisible(), TestTimeout::shortMs());
            _openMessagesWindow();
            if (QTest::currentTestFailed()) {
                return;
            }
            QTRY_VERIFY_WITH_TIMEOUT(_windowItem(QStringLiteral("fleetMessagesColumn_") + secondId),
                                     TestTimeout::mediumMs());
        });
}

void FleetMultiVehicleUITest::_testMessagesWindowIgnoresOffscreenGeometry()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    fleetUiStoreValue(kFleetUiGeometryKey, QStringLiteral("-30000,-30000,800,600"));

    runWithMockLink([] { return MockLink::startAPMArduCopterMockLink(); },
                    [this](QPointer<MockLink>, Vehicle*) {
                        const auto closeWindow = qScopeGuard([] {
                            if (QQuickWindow* const window = _messagesWindow()) {
                                window->close();
                            }
                        });

                        _openMessagesWindow();
                        if (QTest::currentTestFailed()) {
                            return;
                        }

                        // The saved position is on no screen, so the window opens over the main window instead
                        const auto onSomeScreen = [] {
                            const QQuickWindow* const window = _messagesWindow();
                            if (!window) {
                                return false;
                            }
                            const QList<QScreen*> screens = QGuiApplication::screens();
                            return std::any_of(screens.cbegin(), screens.cend(), [window](const QScreen* screen) {
                                return screen->geometry().contains(window->position());
                            });
                        };
                        QTRY_VERIFY_WITH_TIMEOUT(onSomeScreen(), TestTimeout::mediumMs());
                    });
}

void FleetMultiVehicleUITest::_testVehicleMessagesTabOpensFleetWindow()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle*) {
            const auto closeWindow = qScopeGuard([] {
                if (QQuickWindow* const window = _messagesWindow()) {
                    window->close();
                }
            });

            const QString indicatorName = QStringLiteral("toolbar_mainStatusIndicator");
            QQuickItem* const indicator = findVisibleItem(_rootItem, indicatorName, TestTimeout::mediumMs());
            QVERIFY2(indicator, "Main status indicator not visible");
            QVERIFY(_clickItemAt(indicator, 0.5, 0.5, indicatorName));

            const QString messagesTabName = QStringLiteral("mainStatusMessagesTab");
            QQuickItem* const messagesTab = findVisibleItem(_rootItem, messagesTabName, TestTimeout::mediumMs());
            QVERIFY2(messagesTab, "Vehicle Messages tab not shown");
            QVERIFY(_clickItemAt(messagesTab, 0.5, 0.5, messagesTabName));

            QVERIFY2(
                findVisibleItem(_rootItem, QStringLiteral("vehicleMessagesAllVehiclesButton"), TestTimeout::mediumMs()),
                "All vehicles button not shown");
            QVERIFY(clickButton(QStringLiteral("vehicleMessagesAllVehiclesButton")));
            QTRY_VERIFY_WITH_TIMEOUT(_messagesWindow() && _messagesWindow()->isVisible(), TestTimeout::mediumMs());
        });
}

void FleetMultiVehicleUITest::_testRestartAllFromMenu()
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

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink> mockLink, Vehicle* vehicle) {
            vehicle->setArmed(true, false /* showError */);
            QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::mediumMs());
            mockLink->setCommLost(true);

            QQuickItem* const panel =
                findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs());
            QVERIFY2(panel, "Fleet panel not visible");
            const QPointer<FleetCommandController> controller =
                qobject_cast<FleetCommandController*>(panel->property("controller").value<QObject*>());
            QVERIFY(controller);

            // A command is still being sent and a confirmation is open when Restart All starts
            controller->rtlAll();
            QVERIFY(controller->busy());
            QVERIFY(clickButton(QStringLiteral("fleetLandAllButton")));
            const QPointer<QQuickItem> overlay =
                findVisibleItem(_rootItem, QStringLiteral("fleetConfirmOverlay"), TestTimeout::mediumMs());
            QVERIFY2(overlay, "LAND ALL did not open the confirmation overlay");

            QVERIFY(clickToolSelectDropdownButton(QStringLiteral("toolbar_restartAll")));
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
            QTRY_COMPARE_WITH_TIMEOUT(overlay->property("currentStep").toInt(), 0, TestTimeout::shortMs());
            // The notice follows the last vehicle leaving, one poll later
            QVERIFY2(waitForDialog(QStringLiteral("BeSwarm"), TestTimeout::longMs()), "Restart notice not shown");
            verifyExpectedLogMessage();
        });
}

void FleetMultiVehicleUITest::_testParameterEditorSwitchesVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink([] { return MockLink::startAPMArduCopterMockLink(); },
                    [this](QPointer<MockLink>, Vehicle* vehicleA) {
                        QPointer<MockLink> linkB;
                        Vehicle* vehicleB = nullptr;
                        _connectExtraVehicle([] { return MockLink::startAPMArduCopterMockLink(); }, linkB, vehicleB);
                        if (QTest::currentTestFailed()) {
                            return;
                        }
                        const auto disconnectLinkB = qScopeGuard([this, linkB] { _disconnectExtraVehicle(linkB, 1); });

                        _openParameterEditor();
                        if (QTest::currentTestFailed()) {
                            return;
                        }

                        QQuickItem* const combo = findVisibleItem(
                            _rootItem, QStringLiteral("parameterEditor_vehicleCombo"), TestTimeout::mediumMs());
                        QVERIFY2(combo, "Vehicle combo not shown with two vehicles");
                        QCOMPARE(combo->property("count").toInt(), 2);

                        QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
                        int indexB = -1;
                        for (int i = 0; i < vehicles->count(); i++) {
                            if (vehicles->value<Vehicle*>(i) == vehicleB) {
                                indexB = i;
                            }
                        }
                        QVERIFY(indexB >= 0);
                        QCOMPARE(MultiVehicleManager::instance()->activeVehicle(), vehicleA);

                        QVERIFY(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, indexB)));
                        QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->activeVehicle(), vehicleB,
                                                  TestTimeout::mediumMs());
                        const auto editorVehicleId = [this] {
                            const QQuickItem* const editor =
                                findVisibleItem(_rootItem, QStringLiteral("parameterEditor"), 0);
                            return editor ? editor->property("vehicleId").toInt() : -1;
                        };
                        QTRY_COMPARE_WITH_TIMEOUT(editorVehicleId(), int(vehicleB->id()), TestTimeout::mediumMs());
                    });
}

void FleetMultiVehicleUITest::_testParameterAppliedToChosenVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle* vehicleA) {
            QPointer<MockLink> linkB;
            Vehicle* vehicleB = nullptr;
            _connectExtraVehicle([] { return MockLink::startAPMArduCopterMockLink(); }, linkB, vehicleB);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectLinkB = qScopeGuard([this, linkB] { _disconnectExtraVehicle(linkB, 1); });
            // A PX4 vehicle is never offered as a target for an ArduPilot parameter
            QPointer<MockLink> linkC;
            Vehicle* vehicleC = nullptr;
            _connectExtraVehicle([] { return MockLink::startPX4MockLink(); }, linkC, vehicleC);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectLinkC = qScopeGuard([this, linkC] { _disconnectExtraVehicle(linkC, 2); });

            _openParameterEditor();
            if (QTest::currentTestFailed()) {
                return;
            }

            QQuickItem* const editor = findVisibleItem(_rootItem, QStringLiteral("parameterEditor"), 0);
            QVERIFY(editor);
            QVariant opened;
            QVERIFY(QMetaObject::invokeMethod(editor, "editParameter", Q_RETURN_ARG(QVariant, opened),
                                              Q_ARG(QVariant, kFleetUiParameter)));
            QVERIFY2(opened.toBool(), "The parameter editor does not know WP_SPD");

            QVERIFY2(
                findVisibleItem(_rootItem, QStringLiteral("parameterEditor_fleetSection"), TestTimeout::mediumMs()),
                "Fleet section not shown in the edit dialog");
            const QString targetB = QStringLiteral("parameterEditor_fleetTarget_%1").arg(vehicleB->id());
            const QString targetC = QStringLiteral("parameterEditor_fleetTarget_%1").arg(vehicleC->id());
            QQuickItem* const checkBoxB = findVisibleItem(_rootItem, targetB, TestTimeout::shortMs());
            QQuickItem* const checkBoxC = findVisibleItem(_rootItem, targetC, TestTimeout::shortMs());
            QVERIFY2(checkBoxB && checkBoxC, "A target is not listed");
            QVERIFY(checkBoxB->isEnabled());
            QVERIFY(!checkBoxB->property("checked").toBool());
            QVERIFY(!checkBoxC->isEnabled());
            QCOMPARE(_visibleItemText(QStringLiteral("parameterEditor_fleetTargetInfo_%1").arg(vehicleC->id())),
                     QStringLiteral("Different autopilot"));

            QVERIFY(clickButton(targetB));
            QTRY_VERIFY_WITH_TIMEOUT(checkBoxB->property("checked").toBool(), TestTimeout::shortMs());

            QQuickItem* const valueField =
                findVisibleItem(_rootItem, QStringLiteral("parameterEditor_valueField"), TestTimeout::shortMs());
            QVERIFY2(valueField, "Value field not shown");
            QVERIFY(valueField->setProperty("text", QStringLiteral("11.5")));

            expectAppMessage(QRegularExpression(QStringLiteral("\"WP_SPD set on 1 of 1 vehicles\\.\"")));
            QVERIFY(acceptDialog());

            QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(fleetUiParameter(vehicleA)->rawValue().toDouble(), 11.5),
                                     TestTimeout::longMs());
            QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(fleetUiParameter(vehicleB)->rawValue().toDouble(), 11.5),
                                     TestTimeout::longMs());
            // The vehicles confirm the writes some time after the values change, and only then is the summary shown
            QVERIFY2(waitForDialog(QStringLiteral("BeSwarm"), TestTimeout::longMs()), "Summary not shown");
            verifyExpectedLogMessage();
        });
}

void FleetMultiVehicleUITest::_testCompareTabAndSetOnAll()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle* vehicleA) {
            QPointer<MockLink> linkB;
            Vehicle* vehicleB = nullptr;
            _connectExtraVehicle([] { return MockLink::startAPMArduCopterMockLink(); }, linkB, vehicleB);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectLinkB = qScopeGuard([this, linkB] { _disconnectExtraVehicle(linkB, 1); });

            // Vehicle B starts with another speed than vehicle A
            fleetUiParameter(vehicleB)->setRawValue(12.0);
            QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(fleetUiParameter(vehicleB)->rawValue().toDouble(), 12.0) &&
                                         !vehicleB->parameterManager()->pendingWrites(),
                                     TestTimeout::longMs());

            _openParameterEditor();
            if (QTest::currentTestFailed()) {
                return;
            }

            QQuickItem* const searchField =
                findVisibleItem(_rootItem, QStringLiteral("parameterEditor_searchField"), TestTimeout::mediumMs());
            QVERIFY2(searchField, "Search field not shown");
            QVERIFY(searchField->setProperty("text", kFleetUiParameter));
            QVERIFY(clickButton(QStringLiteral("parameterEditor_compareTab")));

            const QString cellName =
                QStringLiteral("parameterEditor_compareCell_%1_%2").arg(kFleetUiParameter).arg(vehicleB->id());
            const auto cellState = [this, &cellName] {
                const QQuickItem* const cell = findVisibleItem(_rootItem, cellName, 0);
                return cell ? cell->property("cellState").toInt() : -1;
            };
            QTRY_COMPARE_WITH_TIMEOUT(cellState(), int(FleetParameterCompareModel::CellState::Different),
                                      TestTimeout::longMs());

            QVERIFY(clickButton(QStringLiteral("parameterEditor_setOnAll_%1").arg(kFleetUiParameter)));
            QVERIFY2(waitForDialog(QStringLiteral("Set WP_SPD on all vehicles")), "Set on all dialog not shown");
            QQuickItem* const targetA =
                findVisibleItem(_rootItem, QStringLiteral("parameterEditor_setOnAllTarget_%1").arg(vehicleA->id()),
                                TestTimeout::shortMs());
            QQuickItem* const targetB =
                findVisibleItem(_rootItem, QStringLiteral("parameterEditor_setOnAllTarget_%1").arg(vehicleB->id()),
                                TestTimeout::shortMs());
            QVERIFY2(targetA && targetB, "A vehicle is not listed in the dialog");
            QVERIFY(targetA->property("checked").toBool());
            QVERIFY(targetB->property("checked").toBool());
            QCOMPARE(_visibleItemText(QStringLiteral("parameterEditor_setOnAllCount")),
                     QStringLiteral("Saves on 2 vehicles"));

            QQuickItem* const valueField =
                findVisibleItem(_rootItem, QStringLiteral("parameterEditor_setOnAllValue"), TestTimeout::shortMs());
            QVERIFY2(valueField, "Value field not shown");
            QVERIFY(valueField->setProperty("text", QStringLiteral("8.5")));

            expectAppMessage(QRegularExpression(QStringLiteral("\"WP_SPD set on 2 of 2 vehicles\\.\"")));
            QVERIFY(acceptDialog());

            QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(fleetUiParameter(vehicleA)->rawValue().toDouble(), 8.5),
                                     TestTimeout::longMs());
            QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(fleetUiParameter(vehicleB)->rawValue().toDouble(), 8.5),
                                     TestTimeout::longMs());
            QTRY_COMPARE_WITH_TIMEOUT(cellState(), int(FleetParameterCompareModel::CellState::Same),
                                      TestTimeout::longMs());
            verifyExpectedLogMessage();
        });
}
