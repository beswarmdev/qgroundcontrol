#include "FleetGeoControllerTest.h"

#include <memory>

#include <QtCore/QRegularExpression>
#include <QtPositioning/QGeoCoordinate>
#include <QtTest/QSignalSpy>

#include "Fact.h"
#include "FleetGeoController.h"
#include "GeoFenceController.h"
#include "GeoFenceManager.h"
#include "MockLink.h"
#include "ParameterManager.h"
#include "PlanMasterController.h"
#include "QmlObjectListModel.h"
#include "RallyPointController.h"
#include "RallyPointManager.h"
#include "Vehicle.h"

namespace {

const QGeoCoordinate kCentre(47.3977, 8.5456, 10);

}  // namespace

void FleetGeoControllerTest::init()
{
    FleetTestBase::init();

    // A write the vehicle never answers makes the ParameterManager time out, refresh the parameter and report both
    ignoreLogMessage("Utilities.QGCStateMachine", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Timeout \"(ParameterManager )?PARAM_(SET|REQUEST_READ):")));
}

void FleetGeoControllerTest::_testLineSlots()
{
    const QList<QGeoCoordinate> slotPoints = FleetGeoController::slotCoordinates(kCentre, 4, 2.0, false, 90.0, 15.0);
    QCOMPARE(slotPoints.size(), 4);
    for (int i = 0; i < 3; i++) {
        QVERIFY(qAbs(slotPoints.at(i).distanceTo(slotPoints.at(i + 1)) - 2.0) < 0.01);
    }
    QVERIFY(qAbs(kCentre.distanceTo(slotPoints.at(1)) - 1.0) < 0.01);
    QVERIFY(qAbs(kCentre.distanceTo(slotPoints.at(2)) - 1.0) < 0.01);
    for (const QGeoCoordinate& slot : slotPoints) {
        QCOMPARE(slot.altitude(), 15.0);
    }

    // East on a bearing of 90 degrees: the slotPoints grow towards the east
    QVERIFY(slotPoints.at(0).longitude() < slotPoints.at(3).longitude());
}

void FleetGeoControllerTest::_testGridSlots()
{
    const QList<QGeoCoordinate> slotPoints = FleetGeoController::slotCoordinates(kCentre, 4, 2.0, true, 0.0, 15.0);
    QCOMPARE(slotPoints.size(), 4);
    QVERIFY(qAbs(slotPoints.at(0).distanceTo(slotPoints.at(1)) - 2.0) < 0.01);
    QVERIFY(qAbs(slotPoints.at(2).distanceTo(slotPoints.at(3)) - 2.0) < 0.01);
    QVERIFY(qAbs(slotPoints.at(0).distanceTo(slotPoints.at(2)) - 2.0) < 0.01);
    QVERIFY(qAbs(slotPoints.at(1).distanceTo(slotPoints.at(3)) - 2.0) < 0.01);
    for (const QGeoCoordinate& slot : slotPoints) {
        QVERIFY(qAbs(kCentre.distanceTo(slot) - std::sqrt(2.0)) < 0.01);
    }
}

void FleetGeoControllerTest::_testSendsFenceAndOneRallyPerVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);
    Vehicle* const first = (a->id() < b->id()) ? a : b;
    Vehicle* const second = (first == a) ? b : a;

    PlanMasterController plan(MAV_AUTOPILOT_ARDUPILOTMEGA, MAV_TYPE_QUADROTOR);
    plan.geoFenceController()->addInclusionPolygon(kCentre.atDistanceAndAzimuth(100, 315),
                                                   kCentre.atDistanceAndAzimuth(100, 135));
    plan.rallyPointController()->addPoint(kCentre);
    QCOMPARE(plan.geoFenceController()->polygons()->count(), 1);
    QCOMPARE(plan.rallyPointController()->points()->count(), 1);

    FleetGeoController controller;
    QSignalSpy finished(&controller, &FleetGeoController::finished);
    expectAppMessage(QRegularExpression(QStringLiteral("Fence and rally: 2 of 2 vehicles\\.")));
    controller.sendToFleet(&plan, true);
    QVERIFY(controller.busy());

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2 * FleetGeoController::kSendTimeoutMs);
    QCOMPARE(finished[0][0].toInt(), 2);
    QCOMPARE(finished[0][1].toInt(), 0);
    QVERIFY(!controller.busy());

    QCOMPARE(first->rallyPointManager()->points().size(), 1);
    QCOMPARE(second->rallyPointManager()->points().size(), 1);
    const QVariantList slotList = controller.rallySlots(kCentre, 2);
    QCOMPARE(slotList.size(), 2);
    const QList<QGeoCoordinate> slotPoints = {slotList.at(0).value<QGeoCoordinate>(),
                                              slotList.at(1).value<QGeoCoordinate>()};
    QCOMPARE(slotPoints.size(), 2);
    QVERIFY(first->rallyPointManager()->points().first().coordinate.distanceTo(slotPoints.at(0)) < 0.5);
    QVERIFY(second->rallyPointManager()->points().first().coordinate.distanceTo(slotPoints.at(1)) < 0.5);

    QCOMPARE(a->geoFenceManager()->polygons().count(), 1);
    QCOMPARE(b->geoFenceManager()->polygons().count(), 1);
    for (Vehicle* const vehicle : {a, b}) {
        QCOMPARE(vehicle->parameterManager()
                     ->getParameter(ParameterManager::defaultComponentId, QStringLiteral("FENCE_ENABLE"))
                     ->rawValue()
                     .toInt(),
                 1);
        QVERIFY(FleetGeoController::expectedRallySlot(static_cast<int>(vehicle->id())).isValid());
        QCOMPARE(FleetGeoController::fenceSentState(static_cast<int>(vehicle->id())), 1);
    }

    FleetGeoController::forgetSent();
    QCOMPARE(FleetGeoController::fenceSentState(static_cast<int>(a->id())), -1);
    QVERIFY(!FleetGeoController::expectedRallySlot(static_cast<int>(a->id())).isValid());
    verifyExpectedLogMessage();
}

void FleetGeoControllerTest::_testNoCentreDoesNothing()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);

    PlanMasterController plan(MAV_AUTOPILOT_ARDUPILOTMEGA, MAV_TYPE_QUADROTOR);
    FleetGeoController controller;
    QSignalSpy finished(&controller, &FleetGeoController::finished);

    expectAppMessage(QRegularExpression(QStringLiteral("Place one rally point")));
    controller.sendToFleet(&plan, false);
    QVERIFY(!controller.busy());
    QCOMPARE(controller.results()->count(), 0);
    QCOMPARE(finished.count(), 0);
    verifyExpectedLogMessage();
}

void FleetGeoControllerTest::_testArmedVehicleIsSkipped()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const flying = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, true);
    QVERIFY(flying);
    Vehicle* const landed = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(landed);
    Fact* const flyingFenceEnable =
        flying->parameterManager()->getParameter(ParameterManager::defaultComponentId, QStringLiteral("FENCE_ENABLE"));
    const int fenceEnableBefore = flyingFenceEnable->rawValue().toInt();

    PlanMasterController plan(MAV_AUTOPILOT_ARDUPILOTMEGA, MAV_TYPE_QUADROTOR);
    plan.geoFenceController()->addInclusionPolygon(kCentre.atDistanceAndAzimuth(100, 315),
                                                   kCentre.atDistanceAndAzimuth(100, 135));
    plan.rallyPointController()->addPoint(kCentre);

    FleetGeoController controller;
    QSignalSpy finished(&controller, &FleetGeoController::finished);
    expectAppMessage(
        QRegularExpression(QStringLiteral("Fence and rally: 1 of 1 vehicles\\.\\\\n1 armed vehicles were skipped")));
    controller.sendToFleet(&plan, true);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2 * FleetGeoController::kSendTimeoutMs);
    QCOMPARE(finished[0][0].toInt(), 1);
    QCOMPARE(finished[0][1].toInt(), 0);
    QCOMPARE(finished[0][2].toInt(), 1);

    // Nothing was sent to the armed vehicle, and the other one got everything
    QCOMPARE(flying->geoFenceManager()->polygons().count(), 0);
    QCOMPARE(flying->rallyPointManager()->points().size(), 0);
    QCOMPARE(flyingFenceEnable->rawValue().toInt(), fenceEnableBefore);
    QCOMPARE(FleetGeoController::fenceSentState(static_cast<int>(flying->id())), -1);
    QVERIFY(!FleetGeoController::expectedRallySlot(static_cast<int>(flying->id())).isValid());
    QCOMPARE(landed->geoFenceManager()->polygons().count(), 1);
    QCOMPARE(landed->rallyPointManager()->points().size(), 1);

    QCOMPARE(controller.results()->count(), 2);
    for (int i = 0; i < controller.results()->count(); i++) {
        const auto* const result = qobject_cast<FleetGeoResult*>(controller.results()->get(i));
        QVERIFY(result);
        if (static_cast<quint32>(result->vehicleId()) == flying->id()) {
            QCOMPARE(result->fenceState(), FleetGeoResult::State::Skipped);
            QCOMPARE(result->rallyState(), FleetGeoResult::State::Skipped);
            QCOMPARE(result->detail(), QStringLiteral("skipped: armed, land first"));
        }
    }
    verifyExpectedLogMessage();
}

void FleetGeoControllerTest::_testPlanWithoutFenceLeavesTheFences()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);

    FleetGeoController controller;
    QSignalSpy finished(&controller, &FleetGeoController::finished);

    PlanMasterController withFence(MAV_AUTOPILOT_ARDUPILOTMEGA, MAV_TYPE_QUADROTOR);
    withFence.geoFenceController()->addInclusionPolygon(kCentre.atDistanceAndAzimuth(100, 315),
                                                        kCentre.atDistanceAndAzimuth(100, 135));
    withFence.rallyPointController()->addPoint(kCentre);
    expectAppMessage(QRegularExpression(QStringLiteral("Fence and rally: 1 of 1 vehicles\\.")));
    controller.sendToFleet(&withFence, true);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, 2 * FleetGeoController::kSendTimeoutMs);
    verifyExpectedLogMessage();
    QCOMPARE(a->geoFenceManager()->polygons().count(), 1);

    // A plan with a rally point only: the fence the vehicle has stays, and so does FENCE_ENABLE
    Fact* const fenceEnable =
        a->parameterManager()->getParameter(ParameterManager::defaultComponentId, QStringLiteral("FENCE_ENABLE"));
    fenceEnable->setRawValue(0);
    QTRY_COMPARE_WITH_TIMEOUT(fenceEnable->rawValue().toInt(), 0, TestTimeout::longMs());

    PlanMasterController withoutFence(MAV_AUTOPILOT_ARDUPILOTMEGA, MAV_TYPE_QUADROTOR);
    withoutFence.rallyPointController()->addPoint(kCentre.atDistanceAndAzimuth(50, 0));
    expectAppMessage(QRegularExpression(
        QStringLiteral("Fence and rally: 1 of 1 vehicles\\.\\\\nThere is no fence in this plan: the fences of the "
                       "vehicles were left unchanged")));
    controller.sendToFleet(&withoutFence, true);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, 2 * FleetGeoController::kSendTimeoutMs);
    verifyExpectedLogMessage();
    QCOMPARE(finished[1][0].toInt(), 1);
    QCOMPARE(finished[1][1].toInt(), 0);
    QCOMPARE(a->geoFenceManager()->polygons().count(), 1);
    QCOMPARE(fenceEnable->rawValue().toInt(), 0);
    QCOMPARE(FleetGeoController::fenceSentState(static_cast<int>(a->id())), 1);
    QCOMPARE(a->rallyPointManager()->points().size(), 1);
    QVERIFY(a->rallyPointManager()->points().first().coordinate.distanceTo(kCentre.atDistanceAndAzimuth(50, 0)) < 0.5);

    const auto* const result = qobject_cast<FleetGeoResult*>(controller.results()->get(0));
    QVERIFY(result);
    QCOMPARE(result->fenceState(), FleetGeoResult::State::Skipped);
    QCOMPARE(result->detail(), QStringLiteral("no fence in this plan: fence left unchanged"));
}

UT_REGISTER_TEST(FleetGeoControllerTest, TestLabel::Integration, TestLabel::MissionManager)
