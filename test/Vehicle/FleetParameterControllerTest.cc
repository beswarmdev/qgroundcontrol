#include "FleetParameterControllerTest.h"

#include <QtCore/QRegularExpression>
#include <QtTest/QSignalSpy>

#include "Fact.h"
#include "FirmwarePlugin.h"
#include "FleetParameterController.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

namespace {

using ApplyState = FleetParameterTarget::ApplyState;

FleetParameterTarget* targetAt(FleetParameterController& controller, int index)
{
    return qobject_cast<FleetParameterTarget*>(controller.targets()->get(index));
}

}  // namespace

void FleetParameterControllerTest::init()
{
    FleetTestBase::init();
    _ignoreParameterWriteNoise();
}

void FleetParameterControllerTest::_ignoreParameterWriteNoise()
{
    // A write the vehicle never answers makes the ParameterManager time out, refresh the parameter and report both
    ignoreLogMessage("Utilities.QGCStateMachine", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Timeout \"(ParameterManager )?PARAM_(SET|REQUEST_READ):")));
    ignoreLogMessage("Utilities.QGCStateMachine", QtWarningMsg,
                     QRegularExpression(QStringLiteral("No active link available to send MAVLink message "
                                                       "\"(ParameterManager )?PARAM_(SET|REQUEST_READ):")));
    ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg,
                     QRegularExpression(QStringLiteral("\"Parameter (write|read) failed: param: WP_SPD")));
}

Fact* FleetParameterControllerTest::_wpSpd(Vehicle* vehicle)
{
    return vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, QStringLiteral("WP_SPD"));
}

double FleetParameterControllerTest::_wpSpdValue(Vehicle* vehicle)
{
    return _wpSpd(vehicle)->rawValue().toDouble();
}

void FleetParameterControllerTest::_testParameterNameAliases()
{
    FirmwarePlugin::remapParamNameMajorVersionMap_t map;
    map[4][5][QStringLiteral("NEW_A")] = QStringLiteral("OLD_A");
    map[4][7][QStringLiteral("NEWER_A")] = QStringLiteral("NEW_A");
    map[4][7][QStringLiteral("X_NEW")] = QStringLiteral("X_OLD");

    using Controller = FleetParameterController;
    const QStringList fromOld = {QStringLiteral("OLD_A"), QStringLiteral("NEW_A"), QStringLiteral("NEWER_A")};
    QCOMPARE(Controller::parameterNameAliases(map, 4, QStringLiteral("OLD_A")), fromOld);
    const QStringList fromNewer = {QStringLiteral("NEWER_A"), QStringLiteral("NEW_A"), QStringLiteral("OLD_A")};
    QCOMPARE(Controller::parameterNameAliases(map, 4, QStringLiteral("NEWER_A")), fromNewer);
    const QStringList fromX = {QStringLiteral("X_OLD"), QStringLiteral("X_NEW")};
    QCOMPARE(Controller::parameterNameAliases(map, 4, QStringLiteral("X_OLD")), fromX);
    const QStringList justOld = {QStringLiteral("OLD_A")};
    QCOMPARE(Controller::parameterNameAliases(map, 3, QStringLiteral("OLD_A")), justOld);
    const QStringList none = {QStringLiteral("NONE")};
    QCOMPARE(Controller::parameterNameAliases(map, 4, QStringLiteral("NONE")), none);
}

void FleetParameterControllerTest::_testUnitsMismatchReason()
{
    using Controller = FleetParameterController;
    QCOMPARE(Controller::unitsMismatchReason(QStringLiteral("m"), QStringLiteral("m")), QString());
    QCOMPARE(Controller::unitsMismatchReason(QStringLiteral("cm/s/s"), QStringLiteral("m/s/s")),
             QStringLiteral("Different units: m/s/s here, cm/s/s on the edited vehicle"));
    QCOMPARE(Controller::unitsMismatchReason(QString(), QStringLiteral("s")),
             QStringLiteral("Different units: s here, none on the edited vehicle"));
}

void FleetParameterControllerTest::_testResolvesRenamedParameter()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v);

    using Controller = FleetParameterController;
    const int comp = ParameterManager::defaultComponentId;
    QCOMPARE(Controller::resolveParameterName(v, comp, QStringLiteral("WP_SPD")), QStringLiteral("WP_SPD"));
    QCOMPARE(Controller::resolveParameterName(v, comp, QStringLiteral("PSC_VELXY_P")), QStringLiteral("PSC_NE_VEL_P"));
    QCOMPARE(Controller::resolveParameterName(v, comp, QStringLiteral("WPNAV_ACCEL")), QStringLiteral("WP_ACC"));
    QCOMPARE(Controller::resolveParameterName(v, comp, QStringLiteral("NO_SUCH_PARAM")), QString());
}

void FleetParameterControllerTest::_testPrepareListsOtherVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);
    Vehicle* const c = _connectVehicle(MAV_AUTOPILOT_PX4);
    QVERIFY(c);
    Vehicle* const d = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_FIXED_WING);
    QVERIFY(d);

    FleetParameterController controller;
    controller.prepare(a, _wpSpd(a));
    QCOMPARE(controller.targets()->count(), 3);
    QCOMPARE(controller.selectedCount(), 0);

    const FleetParameterTarget* const tb = targetAt(controller, 0);
    const FleetParameterTarget* const tc = targetAt(controller, 1);
    const FleetParameterTarget* const td = targetAt(controller, 2);
    QVERIFY(tb && tc && td);
    QCOMPARE(tb->vehicleId(), int(b->id()));
    QCOMPARE(tc->vehicleId(), int(c->id()));
    QCOMPARE(td->vehicleId(), int(d->id()));
    QVERIFY(!tb->selected() && !tc->selected() && !td->selected());

    QVERIFY(tb->applicable());
    QCOMPARE(tb->parameterName(), QStringLiteral("WP_SPD"));
    QCOMPARE(tb->reason(), QString());
    QVERIFY(tb->valueText().startsWith(QStringLiteral("10")));
    QCOMPARE(tc->reason(), QStringLiteral("Different autopilot"));
    QCOMPARE(td->reason(), QStringLiteral("Different vehicle type"));

    Fact* fact = reinterpret_cast<Fact*>(1);
    QCOMPARE(FleetParameterController::checkTarget(a, _wpSpd(a), c, &fact),
             FleetParameterController::Mismatch::DifferentAutopilot);
    QVERIFY(!fact);
}

void FleetParameterControllerTest::_testApplyToSelectedOnly()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);
    Vehicle* const c = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(c);

    FleetParameterController controller;
    QSignalSpy finished(&controller, &FleetParameterController::finished);
    controller.prepare(a, _wpSpd(a));
    FleetParameterTarget* const tb = targetAt(controller, 0);
    QVERIFY(tb);
    QCOMPARE(tb->vehicleId(), int(b->id()));
    tb->setSelected(true);
    QCOMPARE(controller.selectedCount(), 1);

    expectAppMessage(QRegularExpression(QStringLiteral("\"WP_SPD set on 1 of 1 vehicles\\.\"")));
    controller.applyRawValue(12.5);
    QTRY_COMPARE_WITH_TIMEOUT(tb->state(), ApplyState::Succeeded, TestTimeout::longMs());
    QCOMPARE(_wpSpdValue(b), 12.5);
    QCOMPARE(_wpSpdValue(c), 10.0);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished[0][0].toInt(), 1);
    QCOMPARE(finished[0][1].toInt(), 0);
    verifyExpectedLogMessage();
}

void FleetParameterControllerTest::_testInvalidValueFails()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterController controller;
    controller.prepare(a, _wpSpd(a));
    FleetParameterTarget* const tb = targetAt(controller, 0);
    QVERIFY(tb);
    tb->setSelected(true);

    // The newline reaches the log as a backslash and an n
    expectAppMessage(
        QRegularExpression(QStringLiteral("\"WP_SPD set on 0 of 1 vehicles\\.\\\\nVehicle \\d+: [^\"]+\"")));
    controller.applyRawValue(QStringLiteral("not a number"));
    QCOMPARE(tb->state(), ApplyState::Failed);
    QVERIFY(!tb->reason().isEmpty());
    QCOMPARE(_wpSpdValue(b), 10.0);
    verifyExpectedLogMessage();
}

void FleetParameterControllerTest::_testSameValueSucceedsWithoutSending()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterController controller;
    QSignalSpy finished(&controller, &FleetParameterController::finished);
    controller.prepare(a, _wpSpd(a));
    FleetParameterTarget* const tb = targetAt(controller, 0);
    QVERIFY(tb);
    tb->setSelected(true);

    expectAppMessage(QRegularExpression(QStringLiteral("\"WP_SPD set on 1 of 1 vehicles\\.\"")));
    controller.applyRawValue(10.0);
    QCOMPARE(tb->state(), ApplyState::Succeeded);
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished[0][0].toInt(), 1);
    QCOMPARE(finished[0][1].toInt(), 0);
    verifyExpectedLogMessage();
}

void FleetParameterControllerTest::_testPrepareAllIncludesSourceAndSelectsCompatible()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);
    Vehicle* const c = _connectVehicle(MAV_AUTOPILOT_PX4);
    QVERIFY(c);

    FleetParameterController controller;
    controller.prepareAll(a, _wpSpd(a));
    QCOMPARE(controller.targets()->count(), 3);
    const FleetParameterTarget* const ta = targetAt(controller, 0);
    const FleetParameterTarget* const tb = targetAt(controller, 1);
    const FleetParameterTarget* const tc = targetAt(controller, 2);
    QVERIFY(ta && tb && tc);
    QCOMPARE(ta->vehicleId(), int(a->id()));
    QCOMPARE(tb->vehicleId(), int(b->id()));
    QCOMPARE(tc->vehicleId(), int(c->id()));
    QVERIFY(ta->applicable() && ta->selected());
    QVERIFY(tb->applicable() && tb->selected());
    QVERIFY(!tc->applicable() && !tc->selected());
    QCOMPARE(controller.selectedCount(), 2);

    controller.selectNone();
    QCOMPARE(controller.selectedCount(), 0);
    controller.selectAllApplicable();
    QCOMPARE(controller.selectedCount(), 2);
}

void FleetParameterControllerTest::_testApplyCookedTextSetsAll()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterController controller;
    QSignalSpy finished(&controller, &FleetParameterController::finished);
    controller.prepareAll(a, _wpSpd(a));
    expectAppMessage(QRegularExpression(QStringLiteral("\"WP_SPD set on 2 of 2 vehicles\\.\"")));
    QCOMPARE(controller.applyCookedText(QStringLiteral("7.5")), QString());
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, TestTimeout::longMs());
    QCOMPARE(_wpSpdValue(a), 7.5);
    QCOMPARE(_wpSpdValue(b), 7.5);
    verifyExpectedLogMessage();
}

void FleetParameterControllerTest::_testApplyCookedTextRejectsInvalid()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterController controller;
    controller.prepareAll(a, _wpSpd(a));
    QVERIFY(!controller.applyCookedText(QStringLiteral("abc")).isEmpty());
    QCOMPARE(_wpSpdValue(a), 10.0);
    QCOMPARE(_wpSpdValue(b), 10.0);
    for (int i = 0; i < controller.targets()->count(); i++) {
        QCOMPARE(targetAt(controller, i)->state(), ApplyState::Idle);
    }
}

void FleetParameterControllerTest::_testNoAnswerFails()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    _setCommLost(b, true);
    FleetParameterController controller;
    controller.prepare(a, _wpSpd(a));
    FleetParameterTarget* const tb = targetAt(controller, 0);
    QVERIFY(tb);
    tb->setSelected(true);

    ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg,
                     QRegularExpression(QStringLiteral("\"WP_SPD set on [0-9]+ of [0-9]+ vehicles")));
    controller.applyRawValue(13.5);
    QCOMPARE(tb->state(), ApplyState::Sending);
    QVERIFY(controller.busy());
    QTRY_COMPARE_WITH_TIMEOUT(tb->state(), ApplyState::Failed,
                              FleetParameterController::kApplyTimeoutMs + TestTimeout::longMs());
    QVERIFY((tb->reason() == QStringLiteral("The vehicle did not confirm the value")) ||
            (tb->reason() == QStringLiteral("No answer from the vehicle")));
    QVERIFY(!controller.busy());
}

void FleetParameterControllerTest::_testTargetRemovedWhileSending()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    _setCommLost(b, true);
    FleetParameterController controller;
    QSignalSpy finished(&controller, &FleetParameterController::finished);
    controller.prepare(a, _wpSpd(a));
    FleetParameterTarget* const tb = targetAt(controller, 0);
    QVERIFY(tb);
    tb->setSelected(true);

    ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg,
                     QRegularExpression(QStringLiteral("\"WP_SPD set on [0-9]+ of [0-9]+ vehicles")));
    controller.applyRawValue(14.5);
    QCOMPARE(tb->state(), ApplyState::Sending);

    _link(b)->disconnect();
    QTRY_COMPARE_WITH_TIMEOUT(tb->state(), ApplyState::Failed, TestTimeout::longMs());
    QCOMPARE(tb->reason(), QStringLiteral("Vehicle disconnected"));
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished[0][0].toInt(), 0);
    QCOMPARE(finished[0][1].toInt(), 1);
}

UT_REGISTER_TEST(FleetParameterControllerTest, TestLabel::Integration, TestLabel::Vehicle)
