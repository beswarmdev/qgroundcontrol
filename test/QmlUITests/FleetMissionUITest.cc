#include "FleetMissionUITest.h"

#include <utility>

#include <QtCore/QPointer>
#include <QtCore/QRegularExpression>
#include <QtCore/QScopeGuard>
#include <QtPositioning/QGeoCoordinate>
#include <QtQuick/QQuickItem>
#include <QtQuick/QQuickWindow>
#include <QtTest/QTest>

#include "BeSwarmFleetSettings.h"
#include "MissionController.h"
#include "MissionItem.h"
#include "MissionManager.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "PlanMasterController.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

UT_REGISTER_TEST(FleetMissionUITest, TestLabel::Integration)

namespace {

constexpr int kFleetMissionWindowWidth = 1280;
constexpr int kFleetMissionWindowHeight = 720;

/// The visible texts at or below \a item that do not show whole: elided, or wider than their label, which draws
/// them into the next column.
QStringList fleetMissionCutTexts(QQuickItem* item)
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
        cut.append(fleetMissionCutTexts(child));
    }
    return cut;
}

}  // namespace

void FleetMissionUITest::init()
{
    QmlUITestBase::init();

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    _savedTarget = settings->target();
    _savedOffsetMode = settings->missionOffsetMode();
    _savedStepX = settings->missionStepX();
    _savedStepY = settings->missionStepY();
    _savedStepZ = settings->missionStepZ();
    _savedProximityRadius = settings->proximityRadiusM();

    // Every connected vehicle is a target, and offsets closer than 2 m block the send
    settings->setTarget(QStringLiteral("all"));
    settings->setProximityRadiusM(2.0);
}

void FleetMissionUITest::cleanup()
{
    QmlUITestBase::cleanup();

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setTarget(_savedTarget);
    settings->setMissionOffsetMode(_savedOffsetMode);
    settings->setMissionStepX(_savedStepX);
    settings->setMissionStepY(_savedStepY);
    settings->setMissionStepZ(_savedStepZ);
    settings->setProximityRadiusM(_savedProximityRadius);
}

void FleetMissionUITest::_runWithTwoVehicles(const std::function<void(QPointer<MockLink>, Vehicle*, Vehicle*)>& body)
{
    runWithMockLink(
        [] { return MockLink::startAPMArduCopterMockLink(); },
        [this, &body](QPointer<MockLink> linkA, Vehicle* vehicleA) {
            // MainWindowSavedState sets a minimum size that onscreen platforms enforce
            _window->setMinimumWidth(0);
            _window->setMinimumHeight(0);
            _window->resize(kFleetMissionWindowWidth, kFleetMissionWindowHeight);
            QTRY_COMPARE_WITH_TIMEOUT(_window->height(), kFleetMissionWindowHeight, TestTimeout::shortMs());

            expectAppMessage(QRegularExpression(QStringLiteral("Connected to Vehicle [0-9]+")));
            const QPointer<MockLink> linkB = MockLink::startAPMArduCopterMockLink();
            QVERIFY(linkB);
            const auto disconnectLinkB = qScopeGuard([linkB] {
                if (linkB) {
                    linkB->disconnect();
                }
                QVERIFY2(QTest::qWaitFor([] { return MultiVehicleManager::instance()->vehicles()->count() == 1; },
                                         TestTimeout::mediumMs()),
                         "Timeout waiting for the second vehicle to disconnect");
            });
            QTRY_VERIFY_WITH_TIMEOUT(MultiVehicleManager::instance()->getVehicleById(linkB->vehicleId()),
                                     TestTimeout::longMs());
            verifyExpectedLogMessage();
            // The connection notice is a modal dialog that would swallow the clicks of the test
            QVERIFY2(acceptDialog(TestTimeout::mediumMs()), "Connection notice not shown");
            Vehicle* const vehicleB = MultiVehicleManager::instance()->getVehicleById(linkB->vehicleId());
            QTRY_VERIFY_WITH_TIMEOUT(vehicleB->isInitialConnectComplete(), TestTimeout::longMs());
            QTRY_VERIFY_WITH_TIMEOUT(vehicleB->parameterManager()->parametersReady(), TestTimeout::longMs());

            const bool aFirst = vehicleA->id() < vehicleB->id();
            body(linkA, aFirst ? vehicleA : vehicleB, aFirst ? vehicleB : vehicleA);
        });
}

void FleetMissionUITest::_openPanelWithMission(const QGeoCoordinate& home)
{
    QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewPlan")), "Failed to navigate to Plan view");
    QQuickItem* const planView = findVisibleItem(_rootItem, QStringLiteral("mainView_plan"), TestTimeout::mediumMs());
    QVERIFY2(planView, "Plan view did not appear");
    auto* const plan = qvariant_cast<PlanMasterController*>(planView->property("_planMasterController"));
    QVERIFY2(plan, "Plan view has no PlanMasterController");

    MissionController* const mission = plan->missionController();
    mission->insertTakeoffItem(home, mission->visualItems()->count());
    mission->insertSimpleMissionItem(home.atDistanceAndAzimuth(60.0, 0.0), mission->visualItems()->count());
    mission->insertSimpleMissionItem(home.atDistanceAndAzimuth(60.0, 90.0), mission->visualItems()->count());
    // The mission settings item comes first
    QCOMPARE_GE(mission->visualItems()->count(), 4);

    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("planView_fleetMissionButton"), TestTimeout::mediumMs()),
             "Fleet mission button not shown with two vehicles");
    QVERIFY(clickButton(QStringLiteral("planView_fleetMissionButton")));
    QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetMissionPanel"), TestTimeout::mediumMs()),
             "Fleet mission panel not shown");
}

bool FleetMissionUITest::_openFleetSection(const QString& key)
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

    const QString itemName = QStringLiteral("fleetView_nav_") + key;
    if (!_revealAndClick(itemName)) {
        QTest::qFail(qPrintable(QStringLiteral("Fleet view item not clickable: %1").arg(itemName)), __FILE__, __LINE__);
        return false;
    }
    return true;
}

bool FleetMissionUITest::_revealAndClick(const QString& objectName)
{
    QQuickItem* const item = findVisibleItem(_rootItem, objectName, TestTimeout::shortMs());
    if (!item) {
        return false;
    }
    return scrollIntoAncestorFlickable(item) && clickButton(objectName);
}

bool FleetMissionUITest::_editField(const QString& objectName, const QString& text)
{
    QQuickItem* const field = findVisibleItem(_rootItem, objectName, TestTimeout::shortMs());
    return field && field->setProperty("text", text) && QMetaObject::invokeMethod(field, "editingFinished");
}

double FleetMissionUITest::_shownNumber(const QString& objectName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    if (!item) {
        return qQNaN();
    }
    static const QRegularExpression number(QStringLiteral("[-+]?\\d+(?:[.,]\\d+)?"));
    const QRegularExpressionMatch match = number.match(item->property("text").toString());
    if (!match.hasMatch()) {
        return qQNaN();
    }
    QString value = match.captured();
    value.replace(QLatin1Char(','), QLatin1Char('.'));
    return value.toDouble();
}

QString FleetMissionUITest::_itemTexts(const QString& objectName)
{
    const QQuickItem* const item = findVisibleItem(_rootItem, objectName, 0);
    return item ? _descendantTexts(item).join(QLatin1Char(' ')) : QString();
}

QStringList FleetMissionUITest::_descendantTexts(const QQuickItem* item)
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

void FleetMissionUITest::_testPanelOpens()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    _runWithTwoVehicles([this](QPointer<MockLink>, Vehicle*, Vehicle*) {
        QVERIFY2(clickToolSelectDropdownButton(QStringLiteral("toolbar_viewPlan")), "Failed to navigate to Plan view");
        QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("planView_fleetMissionButton"), TestTimeout::mediumMs()),
                 "Fleet mission button not shown with two vehicles");

        // Opening one fleet panel closes the other
        QVERIFY(clickButton(QStringLiteral("planView_fleetGeoButton")));
        QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetGeoPanel"), TestTimeout::shortMs()),
                 "Fleet fence and rally panel not shown");
        QVERIFY(clickButton(QStringLiteral("planView_fleetMissionButton")));
        QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetMissionPanel"), TestTimeout::shortMs()),
                 "Fleet mission panel not shown");
        QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetGeoPanel"), 0),
                                 TestTimeout::shortMs());

        QVERIFY(clickButton(QStringLiteral("planView_fleetGeoButton")));
        QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetGeoPanel"), TestTimeout::shortMs()),
                 "Fleet fence and rally panel not shown again");
        QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetMissionPanel"), 0),
                                 TestTimeout::shortMs());

        // The item of the Fleet view brings the Plan view back with the fleet mission panel
        QVERIFY(_openFleetSection(QStringLiteral("fleetMission")));
        QVERIFY2(findVisibleItem(_rootItem, QStringLiteral("fleetMissionPanel"), TestTimeout::mediumMs()),
                 "Fleet mission item did not open the panel");
        QTRY_VERIFY_WITH_TIMEOUT(!findVisibleItem(_rootItem, QStringLiteral("fleetGeoPanel"), 0),
                                 TestTimeout::shortMs());
    });
}

void FleetMissionUITest::_testStepRows()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // No step at first, so that the 5 m below comes from the panel
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setMissionOffsetMode(QStringLiteral("step"));
    settings->setMissionStepX(0.0);
    settings->setMissionStepY(0.0);
    settings->setMissionStepZ(0.0);

    _runWithTwoVehicles([this, settings](QPointer<MockLink> link, Vehicle* first, Vehicle* second) {
        _openPanelWithMission(link->homeCoordinate());
        if (QTest::currentTestFailed()) {
            return;
        }

        QVERIFY(_revealAndClick(QStringLiteral("fleetMission_modeStep")));
        QVERIFY(_editField(QStringLiteral("fleetMission_stepZ"), QStringLiteral("5")));
        QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(settings->missionStepZ(), 5.0), TestTimeout::shortMs());

        for (const Vehicle* const vehicle : {first, second}) {
            const QString rowName = QStringLiteral("fleetMission_row_%1").arg(vehicle->id());
            QVERIFY2(findVisibleItem(_rootItem, rowName, TestTimeout::mediumMs()),
                     qPrintable(rowName + QStringLiteral(" not listed")));
        }

        // The vehicle with the lower id stays on the plan, the next one is one step up
        const auto shownOffset = [this](const Vehicle* vehicle) {
            QList<double> offset;
            for (const QString& axis : {QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("z")}) {
                offset.append(_shownNumber(QStringLiteral("fleetMission_offset_%1_%2").arg(vehicle->id()).arg(axis)));
            }
            return offset;
        };
        QTRY_COMPARE_WITH_TIMEOUT(shownOffset(first), (QList<double>{0.0, 0.0, 0.0}), TestTimeout::shortMs());
        QTRY_COMPARE_WITH_TIMEOUT(shownOffset(second), (QList<double>{0.0, 0.0, 5.0}), TestTimeout::shortMs());
    });
}

void FleetMissionUITest::_testPerVehicleBlock()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setMissionOffsetMode(QStringLiteral("step"));

    _runWithTwoVehicles([this, settings](QPointer<MockLink> link, Vehicle* first, Vehicle* second) {
        // 10 m apart: nothing blocks the send yet
        settings->setMissionOffset(first->id(), 0.0, 0.0, 0.0);
        settings->setMissionOffset(second->id(), 0.0, 0.0, 10.0);
        const auto clearOffsets = qScopeGuard([settings, firstId = first->id(), secondId = second->id()] {
            settings->setMissionOffset(firstId, 0.0, 0.0, 0.0);
            settings->setMissionOffset(secondId, 0.0, 0.0, 0.0);
        });

        _openPanelWithMission(link->homeCoordinate());
        if (QTest::currentTestFailed()) {
            return;
        }
        QVERIFY(_revealAndClick(QStringLiteral("fleetMission_modePerVehicle")));
        QTRY_COMPARE_WITH_TIMEOUT(settings->missionOffsetMode(), QStringLiteral("perVehicle"), TestTimeout::shortMs());

        const QString checksName = QStringLiteral("fleetMission_checks");
        const QPointer<QQuickItem> send =
            findVisibleItem(_rootItem, QStringLiteral("fleetMission_send"), TestTimeout::mediumMs());
        QVERIFY2(send, "Send button not shown");
        QTRY_VERIFY2_WITH_TIMEOUT(send && send->isEnabled(), qPrintable(_itemTexts(checksName)),
                                  TestTimeout::mediumMs());

        // 1.5 m apart is inside the 2 m radius even while both fly in step
        QVERIFY(_editField(QStringLiteral("fleetMission_offset_%1_z").arg(second->id()), QStringLiteral("1.5")));
        QTRY_VERIFY_WITH_TIMEOUT(qFuzzyCompare(settings->missionOffset(second->id()).value(2).toDouble(), 1.5),
                                 TestTimeout::shortMs());
        const QString blockText =
            QStringLiteral("Vehicle %1 and Vehicle %2 are only").arg(first->id()).arg(second->id());
        QTRY_VERIFY2_WITH_TIMEOUT(_itemTexts(checksName).contains(blockText) &&
                                      _itemTexts(checksName).contains(QStringLiteral("even flying in step")),
                                  qPrintable(_itemTexts(checksName)), TestTimeout::mediumMs());
        QTRY_VERIFY_WITH_TIMEOUT(send && !send->isEnabled(), TestTimeout::shortMs());

        // The names show whole and no text of the table runs into the next column
        QList<QQuickItem*> rows;
        for (const Vehicle* const vehicle : {first, second}) {
            const QString rowName = QStringLiteral("fleetMission_row_%1").arg(vehicle->id());
            QQuickItem* const row = findVisibleItem(_rootItem, rowName, 0);
            QVERIFY2(row, qPrintable(rowName + QStringLiteral(" not listed")));
            QVERIFY2(_descendantTexts(row).contains(QStringLiteral("Vehicle %1").arg(vehicle->id())),
                     qPrintable(_itemTexts(rowName)));
            rows.append(row);
        }
        const auto cutTexts = [&rows] {
            QStringList cut;
            for (QQuickItem* const row : std::as_const(rows)) {
                cut.append(fleetMissionCutTexts(row));
            }
            return cut;
        };
        QTRY_VERIFY2_WITH_TIMEOUT(cutTexts().isEmpty(), qPrintable(cutTexts().join(QStringLiteral(", "))),
                                  TestTimeout::shortMs());
    });
}

void FleetMissionUITest::_testSendResults()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setMissionOffsetMode(QStringLiteral("step"));
    settings->setMissionStepX(0.0);
    settings->setMissionStepY(0.0);
    settings->setMissionStepZ(5.0);

    _runWithTwoVehicles([this](QPointer<MockLink> link, Vehicle* first, Vehicle* second) {
        _openPanelWithMission(link->homeCoordinate());
        if (QTest::currentTestFailed()) {
            return;
        }

        const QPointer<QQuickItem> send =
            findVisibleItem(_rootItem, QStringLiteral("fleetMission_send"), TestTimeout::mediumMs());
        QVERIFY2(send, "Send button not shown");
        QTRY_VERIFY2_WITH_TIMEOUT(send && send->isEnabled(),
                                  qPrintable(_itemTexts(QStringLiteral("fleetMission_checks"))),
                                  TestTimeout::mediumMs());
        QCOMPARE(send->property("text").toString(), QStringLiteral("Send mission to 2 vehicles"));

        QVERIFY(_revealAndClick(QStringLiteral("fleetMission_send")));
        QVERIFY2(waitForDialog(QStringLiteral("Fleet mission: 2 of 2 vehicles"), TestTimeout::longMs()),
                 "Result dialog not shown");

        // Both vehicles have the plan; the position items of the second one are one step higher
        const QList<MissionItem*>& firstItems = first->missionManager()->missionItems();
        const QList<MissionItem*>& secondItems = second->missionManager()->missionItems();
        QCOMPARE_GE(firstItems.count(), 4);
        QCOMPARE(secondItems.count(), firstItems.count());
        for (int i = 1; i < firstItems.count(); i++) {
            const MissionItem* const firstItem = firstItems.at(i);
            const MissionItem* const secondItem = secondItems.at(i);
            QCOMPARE(secondItem->command(), firstItem->command());
            const bool moved =
                firstItem->command() == MAV_CMD_NAV_TAKEOFF || firstItem->command() == MAV_CMD_NAV_WAYPOINT;
            const double expectedAltitude = firstItem->param7() + (moved ? 5.0 : 0.0);
            QVERIFY2(qAbs(secondItem->param5() - firstItem->param5()) < 1e-7 &&
                         qAbs(secondItem->param6() - firstItem->param6()) < 1e-7 &&
                         qAbs(secondItem->param7() - expectedAltitude) < 0.01,
                     qPrintable(QStringLiteral("Item %1: %2, %3, %4 instead of %5, %6, %7")
                                    .arg(i)
                                    .arg(secondItem->param5(), 0, 'f', 7)
                                    .arg(secondItem->param6(), 0, 'f', 7)
                                    .arg(secondItem->param7())
                                    .arg(firstItem->param5(), 0, 'f', 7)
                                    .arg(firstItem->param6(), 0, 'f', 7)
                                    .arg(expectedAltitude)));
        }
    });
}
