#include "VehiclePrearmReasonsTest.h"

#include <QtTest/QSignalSpy>

#include "MockLink.h"
#include "Vehicle.h"

void VehiclePrearmReasonsTest::_testCollectsReasonsWithoutPrefix()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v);
    MockLink* const link = _link(v);

    link->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Compass not calibrated"));
    link->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: GPS 1: Bad fix"));
    const QStringList expected = {QStringLiteral("Compass not calibrated"), QStringLiteral("GPS 1: Bad fix")};
    QTRY_COMPARE_WITH_TIMEOUT(v->prearmReasons(), expected, TestTimeout::longMs());
    QVERIFY(v->prearmReasonsTime().isValid());

    // A reason that arrives again is not listed twice
    QSignalSpy spy(v, &Vehicle::prearmReasonsChanged);
    link->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Compass not calibrated"));
    QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, TestTimeout::longMs());
    QCOMPARE(v->prearmReasons().size(), 2);
}

void VehiclePrearmReasonsTest::_testReasonsExpire()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v);

    v->setPrearmReasonTimeoutForTest(1500);
    _link(v)->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Compass not calibrated"));
    QTRY_VERIFY_WITH_TIMEOUT(!v->prearmReasons().isEmpty(), TestTimeout::longMs());
    QTRY_VERIFY_WITH_TIMEOUT(v->prearmReasons().isEmpty(), TestTimeout::longMs());
    QVERIFY(!v->prearmReasonsTime().isValid());
}

void VehiclePrearmReasonsTest::_testReasonsClearedWhenArmed()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v);

    _link(v)->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Compass not calibrated"));
    QTRY_VERIFY_WITH_TIMEOUT(!v->prearmReasons().isEmpty(), TestTimeout::longMs());

    v->setArmed(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(v->armed(), TestTimeout::longMs());
    QTRY_VERIFY_WITH_TIMEOUT(v->prearmReasons().isEmpty(), TestTimeout::longMs());
}

void VehiclePrearmReasonsTest::_testRunPrearmChecksAsksTheVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v);
    MockLink* const link = _link(v);

    link->setPrearmCheck(true, false);
    link->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Old"));
    QTRY_COMPARE_WITH_TIMEOUT(v->prearmReasons().size(), 1, TestTimeout::longMs());
    link->clearReceivedMavCommandCounts();

    v->runPrearmChecks();
    QVERIFY(v->prearmReasons().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(link->receivedMavCommandCount(MAV_CMD_RUN_PREARM_CHECKS), 1, TestTimeout::longMs());
    const QStringList expected = {QStringLiteral("Mock check failed")};
    QTRY_COMPARE_WITH_TIMEOUT(v->prearmReasons(), expected, TestTimeout::longMs());
}

void VehiclePrearmReasonsTest::_testFleetFirmwareSupport()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v);
    QVERIFY(v->fleetFirmwareSupported());
    QCOMPARE(v->firmwareLabel(), QStringLiteral("ArduCopter 4.7.0"));

    QSignalSpy spy(v, &Vehicle::firmwareLabelChanged);
    v->setFirmwareVersion(4, 6, 2);
    QVERIFY(!v->fleetFirmwareSupported());
    QCOMPARE(v->firmwareLabel(), QStringLiteral("ArduCopter 4.6.2"));
    QVERIFY(spy.count() >= 1);
    v->setFirmwareVersion(4, 7, 1);
    QVERIFY(v->fleetFirmwareSupported());
    v->setFirmwareVersion(5, 0, 0);
    QVERIFY(v->fleetFirmwareSupported());

    Vehicle* const p = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_FIXED_WING);
    QVERIFY(p);
    QVERIFY(p->firmwareLabel().startsWith(QStringLiteral("ArduPlane ")));

    Vehicle* const x = _connectVehicle(MAV_AUTOPILOT_PX4);
    QVERIFY(x);
    QVERIFY(!x->fleetFirmwareSupported());
    QCOMPARE(x->firmwareLabel(), x->firmwareTypeString() + QStringLiteral(" 1.17.0"));
}

UT_REGISTER_TEST(VehiclePrearmReasonsTest, TestLabel::Integration, TestLabel::Vehicle)
