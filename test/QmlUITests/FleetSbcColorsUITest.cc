#include "FleetSbcColorsUITest.h"

#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QScopeGuard>
#include <QtCore/QSettings>
#include <QtGui/QColor>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QTest>

#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FleetCommandController.h"
#include "FleetDuplicateIdDetector.h"
#include "FleetRtlLayers.h"
#include "FlyViewSettings.h"
#include "MAVLinkLib.h"
#include "MockConfiguration.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"
#include "VehicleSbc.h"

UT_REGISTER_TEST(FleetSbcColorsUITest, TestLabel::Integration)

namespace {

constexpr int kFleetWindowWidth = 1280;
constexpr int kFleetWindowHeight = 720;

// The preferences of the fleet live in this QSettings group, written by BeSwarmFleetSettings
constexpr const char* kFleetSettingsGroup = "BeSwarmFleet";

constexpr quint32 kDuplicateSystemId = 77;
constexpr quint64 kFirstBoardUid = 0x1111;
constexpr quint64 kSecondBoardUid = 0x2222;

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

/// An ArduCopter MockLink with the system id \a systemId and the board uid \a boardUid.
MockLink* startArduCopterWithId(quint32 systemId, quint64 boardUid)
{
    auto* const config = new MockConfiguration(QStringLiteral("Fleet duplicate id %1").arg(boardUid));
    config->setFirmwareType(MAV_AUTOPILOT_ARDUPILOTMEGA);
    config->setVehicleType(MAV_TYPE_QUADROTOR);
    config->setSystemId(systemId);
    config->setBoardUid(boardUid);
    return MockLink::startMockLink(config);
}

}  // namespace

QString FleetSbcColorsUITest::_visibleItemText(const QString& objectName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? item->property("text").toString() : QString();
}

QVariant FleetSbcColorsUITest::_visibleItemProperty(const QString& objectName, const char* propertyName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? item->property(propertyName) : QVariant();
}

QString FleetSbcColorsUITest::_vehicleObjectName(const QString& prefix, const Vehicle* vehicle)
{
    return prefix + QString::number(vehicle->id());
}

void FleetSbcColorsUITest::_connectSecondArduCopter(QPointer<MockLink>& linkOut, Vehicle*& vehicleOut)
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

void FleetSbcColorsUITest::_disconnectSecondArduCopter(const QPointer<MockLink>& link)
{
    if (link) {
        link->disconnect();
    }
    QVERIFY2(QTest::qWaitFor([] { return MultiVehicleManager::instance()->vehicles()->count() == 1; },
                             TestTimeout::mediumMs()),
             "Timeout waiting for the second vehicle to disconnect");
}

void FleetSbcColorsUITest::_chooseOption(const QString& chipObjectName, const QString& optionObjectName)
{
    const auto menuOpen = [this] {
        const QObject* const popup = _window->findChild<QObject*>(QStringLiteral("fleetOptionsPopup"));
        return popup && popup->property("visible").toBool();
    };

    // The menu entries live in the overlay of the window, next to the main content. A click on a button right after
    // the menu closed is ignored (the press that closes a menu must not reopen it), so click again until it opens.
    QQuickItem* entry = nullptr;
    QVERIFY2(QTest::qWaitFor(
                 [&] {
                     entry = findVisibleItem(_window->contentItem(), optionObjectName, 0);
                     if (entry) {
                         return true;
                     }
                     if (!menuOpen()) {
                         static_cast<void>(clickButton(chipObjectName));
                     }
                     return false;
                 },
                 TestTimeout::mediumMs()),
             qPrintable(QStringLiteral("Menu entry %1 not shown").arg(optionObjectName)));
    QVERIFY(_clickItemAt(entry, 0.5, 0.5, optionObjectName));
}

void FleetSbcColorsUITest::init()
{
    QmlUITestBase::init();

    _savedSettingsKeys = fleetSettingsKeys();
    BeSwarmFleetSettings* const fleet = BeSwarmFleetSettings::instance();
    _savedColorEntries = fleet->colorEntries();
    _savedAutoColors = fleet->autoColors();
    _savedTarget = fleet->target();
    _savedReturnMode = fleet->returnMode();
    _savedTakeoffLandMode = fleet->takeoffLandMode();
    _savedLayerBaseM = fleet->layerBaseM();
    _savedLayerStepM = fleet->layerStepM();
    _savedCommLostGraceSec = fleet->commLostGraceSec();

    // One send per vehicle, one second apart, so a command reaches its final status within a second
    FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
    _savedAttempts = settings->fleetCommandAttempts()->rawValue();
    _savedInterval = settings->fleetCommandIntervalSec()->rawValue();
    settings->fleetCommandAttempts()->setRawValue(1);
    settings->fleetCommandIntervalSec()->setRawValue(1);
}

void FleetSbcColorsUITest::cleanup()
{
    QmlUITestBase::cleanup();

    // Put the preferences back in memory first, then the keys they wrote
    BeSwarmFleetSettings* const fleet = BeSwarmFleetSettings::instance();
    for (const QVariant& entry : fleet->colorEntries()) {
        fleet->removeVehicleColor(entry.toMap().value(QStringLiteral("sysId")).toInt());
    }
    for (const QVariant& entry : std::as_const(_savedColorEntries)) {
        const QVariantMap map = entry.toMap();
        fleet->setVehicleColor(map.value(QStringLiteral("sysId")).toInt(),
                               map.value(QStringLiteral("color")).value<QColor>());
    }
    fleet->setAutoColors(_savedAutoColors);
    fleet->setTarget(_savedTarget);
    fleet->setReturnMode(_savedReturnMode);
    fleet->setTakeoffLandMode(_savedTakeoffLandMode);
    fleet->setLayerBaseM(_savedLayerBaseM);
    fleet->setLayerStepM(_savedLayerStepM);
    fleet->setCommLostGraceSec(_savedCommLostGraceSec);
    restoreFleetSettingsKeys(_savedSettingsKeys);

    FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
    settings->fleetCommandAttempts()->setRawValue(_savedAttempts);
    settings->fleetCommandIntervalSec()->setRawValue(_savedInterval);
}

void FleetSbcColorsUITest::runWithMockLink(const std::function<MockLink*()>& factory,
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

void FleetSbcColorsUITest::_testSbcLabelAndBalloon()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(MockConfiguration::OptionCompanionParams); },
        [this](QPointer<MockLink> link, Vehicle* vehicle) {
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs()),
                     "Fleet panel not visible");

            const QString dotName = _vehicleObjectName(QStringLiteral("fleetSbcDot_"), vehicle);
            const auto sbcStatus = [this, &dotName] { return _visibleItemProperty(dotName, "sbcStatus").toString(); };
            QTRY_COMPARE_WITH_TIMEOUT(sbcStatus(), QStringLiteral("running"), TestTimeout::longMs());

            link->setSbcSystemStatus(MAV_STATE_CRITICAL);
            QTRY_COMPARE_WITH_TIMEOUT(sbcStatus(), QStringLiteral("warning"), TestTimeout::longMs());

            const auto popup = [this]() -> QObject* {
                return _window->findChild<QObject*>(QStringLiteral("fleetSbcPopup"));
            };
            const auto popupOpen = [&popup] {
                const QObject* const object = popup();
                return object && object->property("visible").toBool();
            };

            QVERIFY(clickButtonScrolled(_vehicleObjectName(QStringLiteral("fleetSbcButton_"), vehicle),
                                        QStringLiteral("fleetVehicleList")));
            QTRY_VERIFY_WITH_TIMEOUT(popupOpen(), TestTimeout::shortMs());
            QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(QStringLiteral("fleetSbcTitle")),
                                      QStringLiteral("Vehicle %1 · SBC").arg(vehicle->id()), TestTimeout::shortMs());

            link->clearReceivedMavCommandCounts();
            QVERIFY(clickButton(QStringLiteral("fleetSbcRestart")));
            QTRY_COMPARE_WITH_TIMEOUT(link->receivedMavCommandCount(MAV_CMD_USER_3, MAV_COMP_ID_ONBOARD_COMPUTER), 1,
                                      TestTimeout::mediumMs());

            // A silent SBC is lost after its timeout, and its script can no longer be driven
            link->setSbcSilent(true);
            QTRY_COMPARE_WITH_TIMEOUT(sbcStatus(), QStringLiteral("lost"),
                                      VehicleSbc::kLostTimeoutMs + TestTimeout::longMs());
            const QQuickItem* const restart =
                findVisibleItem(_rootItem, QStringLiteral("fleetSbcRestart"), TestTimeout::shortMs());
            QVERIFY2(restart, "Restart button not shown");
            QTRY_VERIFY_WITH_TIMEOUT(!restart->isEnabled(), TestTimeout::shortMs());
        });
}

void FleetSbcColorsUITest::_testVehicleColor()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink([] { return MockLink::startAPMArduCopterMockLink(); },
                    [this](QPointer<MockLink>, Vehicle* vehicle) {
                        QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs()),
                                 "Fleet panel not visible");

                        const QColor color(QStringLiteral("#ffd24d"));
                        BeSwarmFleetSettings::instance()->setVehicleColor(static_cast<int>(vehicle->id()), color);

                        const QString stripeName = _vehicleObjectName(QStringLiteral("fleetColorStripe_"), vehicle);
                        QTRY_VERIFY_WITH_TIMEOUT(findVisibleItem(_rootItem, stripeName, 0), TestTimeout::shortMs());
                        QTRY_COMPARE_WITH_TIMEOUT(_visibleItemProperty(stripeName, "color").value<QColor>(), color,
                                                  TestTimeout::shortMs());
                    });
}

void FleetSbcColorsUITest::_testMapIconColors()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle* active) {
            BeSwarmFleetSettings* const fleet = BeSwarmFleetSettings::instance();
            fleet->setAutoColors(true);
            fleet->removeVehicleColor(static_cast<int>(active->id()));

            QPointer<MockLink> secondLink;
            Vehicle* other = nullptr;
            _connectSecondArduCopter(secondLink, other);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectSecond = qScopeGuard([this, &secondLink] { _disconnectSecondArduCopter(secondLink); });
            fleet->removeVehicleColor(static_cast<int>(other->id()));
            MultiVehicleManager::instance()->setActiveVehicle(active);

            const auto property = [this](const QString& prefix, const Vehicle* vehicle, const char* name) {
                return _visibleItemProperty(_vehicleObjectName(prefix, vehicle), name);
            };
            const QString fill = QStringLiteral("vehicleMapIconFill_");
            const QString outline = QStringLiteral("vehicleMapIconOutline_");
            const QString icon = QStringLiteral("vehicleMapIcon_");
            const QString plain = QStringLiteral("vehicleMapIconPlain_");
            const QColor light(QStringLiteral("#ffffff"));
            const QColor dark(QStringLiteral("#000000"));

            // Every vehicle shows its exact fleet color, opaque, and the active one has the white outline
            for (const Vehicle* const vehicle : {active, other}) {
                QTRY_COMPARE_WITH_TIMEOUT(property(fill, vehicle, "color").value<QColor>(),
                                          fleet->vehicleColor(static_cast<int>(vehicle->id())),
                                          TestTimeout::mediumMs());
                QTRY_COMPARE_WITH_TIMEOUT(property(icon, vehicle, "opacity").toReal(), 1.0, TestTimeout::shortMs());
                QVERIFY2(!property(plain, vehicle, "visible").isValid(), "The plain icon shows over the fleet color");
            }
            QTRY_COMPARE_WITH_TIMEOUT(property(outline, active, "color").value<QColor>(), light,
                                      TestTimeout::shortMs());
            QTRY_COMPARE_WITH_TIMEOUT(property(outline, other, "color").value<QColor>(), dark, TestTimeout::shortMs());

            // A chosen color shows on the map at once
            const QColor chosen(QStringLiteral("#ffd24d"));
            fleet->setVehicleColor(static_cast<int>(other->id()), chosen);
            QTRY_COMPARE_WITH_TIMEOUT(property(fill, other, "color").value<QColor>(), chosen, TestTimeout::shortMs());

            // The white outline follows the active vehicle
            MultiVehicleManager::instance()->setActiveVehicle(other);
            QTRY_COMPARE_WITH_TIMEOUT(property(outline, other, "color").value<QColor>(), light, TestTimeout::shortMs());
            QTRY_COMPARE_WITH_TIMEOUT(property(outline, active, "color").value<QColor>(), dark, TestTimeout::shortMs());

            // Without a fleet color a vehicle keeps the QGC icon, half transparent when it is not the active one
            MultiVehicleManager::instance()->setActiveVehicle(active);
            fleet->setAutoColors(false);
            fleet->removeVehicleColor(static_cast<int>(other->id()));
            QTRY_VERIFY_WITH_TIMEOUT(property(plain, other, "visible").isValid(), TestTimeout::shortMs());
            QVERIFY2(!property(fill, other, "visible").isValid(), "The fleet color shows without a fleet color");
            QTRY_COMPARE_WITH_TIMEOUT(property(icon, other, "opacity").toReal(), 0.5, TestTimeout::shortMs());
            QTRY_COMPARE_WITH_TIMEOUT(property(icon, active, "opacity").toReal(), 1.0, TestTimeout::shortMs());
        });
}

void FleetSbcColorsUITest::_testDuplicateBanner()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return startArduCopterWithId(kDuplicateSystemId, kFirstBoardUid); },
        [this](QPointer<MockLink>, Vehicle* vehicle) {
            QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs()),
                     "Fleet panel not visible");
            QCOMPARE(vehicle->id(), int(kDuplicateSystemId));

            // Another board that answers to the same MAV_SYSID, on another link
            expectAppMessage(QRegularExpression(
                QStringLiteral("\"Two vehicles are using MAV_SYSID %1\\. Change SYSID_THISMAV on one of them\\.\"")
                    .arg(kDuplicateSystemId)));
            const QPointer<MockLink> secondLink = startArduCopterWithId(kDuplicateSystemId, kSecondBoardUid);
            QVERIFY(secondLink);
            // The vehicle only goes away when its last link does, so the second one must be gone before the first
            const auto disconnectSecondLink = qScopeGuard([&secondLink] {
                if (secondLink) {
                    secondLink->disconnect();
                }
            });

            const FleetDuplicateIdDetector* const detector = MultiVehicleManager::instance()->duplicateDetector();
            QTRY_VERIFY_WITH_TIMEOUT(detector->isDuplicate(int(kDuplicateSystemId)), TestTimeout::longMs());
            QVERIFY2(waitForDialog(QStringLiteral("BeSwarm"), TestTimeout::longMs()), "Duplicate notice not shown");
            QVERIFY(acceptDialog());
            verifyExpectedLogMessage();

            QTRY_VERIFY_WITH_TIMEOUT(findVisibleItem(_rootItem, QStringLiteral("fleetDuplicateBanner"), 0),
                                     TestTimeout::mediumMs());
            QTRY_VERIFY_WITH_TIMEOUT(
                findVisibleItem(_rootItem, _vehicleObjectName(QStringLiteral("fleetDuplicateText_"), vehicle), 0),
                TestTimeout::mediumMs());
        });
}

void FleetSbcColorsUITest::_testTargetGroupAndLayers()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this](QPointer<MockLink>, Vehicle* vehicleA) {
            QPointer<MockLink> linkB;
            Vehicle* vehicleB = nullptr;
            _connectSecondArduCopter(linkB, vehicleB);
            if (QTest::currentTestFailed()) {
                return;
            }
            const auto disconnectLinkB = qScopeGuard([this, linkB] { _disconnectSecondArduCopter(linkB); });

            // Layers write RTL_ALT_M on the vehicles; always leave them as they were
            const auto layersOff = qScopeGuard([] {
                FleetRtlLayers* const layers = FleetRtlLayers::instance();
                if (layers->enabled()) {
                    layers->disable();
                    static_cast<void>(QTest::qWaitFor([layers] { return !layers->enabled() && !layers->busy(); },
                                                      TestTimeout::longMs()));
                }
            });

            BeSwarmFleetSettings* const fleet = BeSwarmFleetSettings::instance();
            fleet->setTarget(QStringLiteral("all"));
            fleet->setVehicleGroup(static_cast<int>(vehicleA->id()), QStringLiteral("A"));
            const auto clearGroup =
                qScopeGuard([fleet, vehicleA] { fleet->setVehicleGroup(static_cast<int>(vehicleA->id()), QString()); });

            QQuickItem* const panel =
                findVisibleItem(_rootItem, QStringLiteral("flyViewFleetPanel"), TestTimeout::longMs());
            QVERIFY2(panel, "Fleet panel not visible");
            const QPointer<FleetCommandController> controller =
                qobject_cast<FleetCommandController*>(panel->property("controller").value<QObject*>());
            QVERIFY(controller);

            _chooseOption(QStringLiteral("fleetTargetChip"), QStringLiteral("fleetOption_target_A"));
            if (QTest::currentTestFailed()) {
                return;
            }
            QTRY_COMPARE_WITH_TIMEOUT(controller->targetVehicleIds(), QVariantList{QVariant(int(vehicleA->id()))},
                                      TestTimeout::shortMs());
            QTRY_COMPARE_WITH_TIMEOUT(_visibleItemText(QStringLiteral("fleetRtlAllButton")),
                                      QStringLiteral("RTL GROUP A"), TestTimeout::shortMs());

            // Every vehicle gets its own return altitude, the lowest id first
            _chooseOption(QStringLiteral("fleetReturnChip"), QStringLiteral("fleetOption_return_layers"));
            if (QTest::currentTestFailed()) {
                return;
            }
            QTRY_VERIFY_WITH_TIMEOUT(FleetRtlLayers::instance()->enabled(), TestTimeout::longMs());
            // The vehicles confirm the RTL_ALT_M writes some time later; the vehicles must not go away before that
            QTRY_VERIFY_WITH_TIMEOUT(!FleetRtlLayers::instance()->busy(), TestTimeout::longMs());
            QTRY_VERIFY_WITH_TIMEOUT(_visibleItemText(_vehicleObjectName(QStringLiteral("fleetLayerText_"), vehicleA))
                                         .contains(QStringLiteral("RTL 20 m")),
                                     TestTimeout::shortMs());

            _chooseOption(QStringLiteral("fleetReturnChip"), QStringLiteral("fleetOption_return_same"));
            if (QTest::currentTestFailed()) {
                return;
            }
            QTRY_VERIFY_WITH_TIMEOUT(!FleetRtlLayers::instance()->enabled(), TestTimeout::longMs());
            QTRY_VERIFY_WITH_TIMEOUT(!FleetRtlLayers::instance()->busy(), TestTimeout::longMs());
        });
}

void FleetSbcColorsUITest::_testFleetSettingsPage()
{
    BeSwarmFleetSettings::instance()->setAutoColors(true);
    // A stored color gives MAV_SYSID 255, the longest id, its rows on the page
    constexpr int kLongestSysId = 255;
    BeSwarmFleetSettings::instance()->setVehicleColor(kLongestSysId, BeSwarmFleetSettings::autoPalette().at(1));
    BeSwarmFleetSettings::instance()->setCommLostGraceSec(BeSwarmFleetSettings::kDefaultCommLostGraceSec);

    startUI();
    if (QTest::currentTestFailed()) {
        return;
    }

    QVERIFY(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewSettings")));

    const QString buttonName = QStringLiteral("settingsButton_BeSwarm Fleet");
    QQuickItem* const button = findVisibleItem(_rootItem, buttonName);
    QVERIFY2(button, "BeSwarm Fleet settings button not found");
    scrollIntoView(button, QStringLiteral("settings_buttonList"));
    QVERIFY(_clickItemAt(button, 0.5, 0.5, buttonName));

    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("settingsPage_BeSwarmFleet"), TestTimeout::mediumMs()),
             "BeSwarm Fleet settings page not shown");
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetColorTable"), TestTimeout::mediumMs()),
             "Color table not shown");
    const QQuickItem* const autoColors =
        findVisibleItem(_rootItem, QStringLiteral("fleetAutoColorsCheck"), TestTimeout::shortMs());
    QVERIFY2(autoColors, "Automatic colors check box not shown");
    QVERIFY(autoColors->property("checked").toBool());

    // The MAV_SYSID labels show whole, clear of the color swatch and of the SBC log address field next to them
    const QString idText = QStringLiteral("MAV_SYSID %1").arg(kLongestSysId);
    QQuickItem* const colorRow =
        findVisibleItem(_rootItem, QStringLiteral("fleetColorRow_%1").arg(kLongestSysId), TestTimeout::shortMs());
    QVERIFY2(colorRow, "Color row not shown");
    QQuickItem* const swatch = findVisibleItem(_rootItem, QStringLiteral("fleetColorSwatch_%1").arg(kLongestSysId), 0);
    QQuickItem* const overrideField =
        findVisibleItem(_rootItem, QStringLiteral("fleetSbcLogOverride_%1").arg(kLongestSysId), 0);
    QVERIFY2(swatch && overrideField, "Swatch or SBC log address field not shown");
    const auto labelIn = [&idText](QQuickItem* row) -> QQuickItem* {
        for (QQuickItem* const child : row->childItems()) {
            if (child->property("text").toString() == idText) {
                return child;
            }
        }
        return nullptr;
    };
    const QList<QPair<QQuickItem*, QQuickItem*>> labelsAndNeighbours = {
        {labelIn(colorRow), swatch}, {labelIn(overrideField->parentItem()), overrideField}};
    for (const auto& [label, neighbour] : labelsAndNeighbours) {
        QVERIFY2(label, qPrintable(idText + QStringLiteral(" label not found")));
        const auto textRight = [label] {
            label->ensurePolished();
            return label
                ->mapToScene(
                    QPointF(label->property("leftPadding").toReal() + label->property("contentWidth").toReal(), 0))
                .x();
        };
        const auto neighbourLeft = [neighbour] {
            neighbour->ensurePolished();
            return neighbour->mapToScene(QPointF(0, 0)).x();
        };
        QTRY_VERIFY2_WITH_TIMEOUT(
            textRight() <= neighbourLeft() && textRight() <= label->mapToScene(QPointF(label->width(), 0)).x() + 0.5,
            qPrintable(QStringLiteral("%1 ends at x %2, its label at %3, %4 starts at x %5")
                           .arg(idText)
                           .arg(textRight())
                           .arg(label->mapToScene(QPointF(label->width(), 0)).x())
                           .arg(neighbour->objectName())
                           .arg(neighbourLeft())),
            TestTimeout::shortMs());
    }

    // The wait for a lost link takes whole seconds from 10 to 600 and turns down anything else
    QQuickItem* const graceField =
        findVisibleItem(_rootItem, QStringLiteral("fleetSettings_commLostGrace"), TestTimeout::shortMs());
    QVERIFY2(graceField, "Lost link wait field not shown");
    QCOMPARE(graceField->property("text").toString(), QStringLiteral("60"));
    const auto enterGrace = [graceField](const QString& text) {
        return graceField->setProperty("text", text) && QMetaObject::invokeMethod(graceField, "editingFinished");
    };
    QVERIFY(enterGrace(QStringLiteral("30")));
    QCOMPARE(BeSwarmFleetSettings::instance()->commLostGraceSec(), 30);
    for (const QString& rejected : {QStringLiteral("5"), QStringLiteral("601"), QStringLiteral("45.5")}) {
        QVERIFY(enterGrace(rejected));
        QCOMPARE(BeSwarmFleetSettings::instance()->commLostGraceSec(), 30);
        QCOMPARE(graceField->property("text").toString(), QStringLiteral("30"));
    }
}
