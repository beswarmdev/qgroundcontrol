#include "VehicleSbcTest.h"

#include <cmath>

#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"
#include "MockLink.h"
#include "Vehicle.h"
#include "VehicleSbc.h"

void VehicleSbcTest::init()
{
    FleetTestBase::init();

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    _savedLogUrlTemplate = settings->sbcLogUrlTemplate();
    settings->setSbcLogUrlTemplate(QStringLiteral("http://{hostname}.local:25000/"));
}

void VehicleSbcTest::cleanup()
{
    BeSwarmFleetSettings::instance()->setSbcLogUrlTemplate(_savedLogUrlTemplate);
    FleetTestBase::cleanup();
}

void VehicleSbcTest::_testStateFollowsHeartbeat()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    VehicleSbc* const sbc = vehicle->sbc();
    QVERIFY(sbc);
    MockLink* const link = _link(vehicle);
    QVERIFY(link);

    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Running, TestTimeout::longMs());

    link->setSbcSystemStatus(MAV_STATE_STANDBY);
    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Idle, TestTimeout::longMs());

    link->setSbcSystemStatus(MAV_STATE_CRITICAL);
    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Error, TestTimeout::longMs());
}

void VehicleSbcTest::_testLostAndBack()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    VehicleSbc* const sbc = vehicle->sbc();
    MockLink* const link = _link(vehicle);
    QVERIFY(sbc && link);

    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Running, TestTimeout::longMs());

    link->setSbcSilent(true);
    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Lost,
                              VehicleSbc::kLostTimeoutMs + TestTimeout::longMs());

    link->setSbcSilent(false);
    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Running, TestTimeout::longMs());
}

void VehicleSbcTest::_testNoSbc()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);
    VehicleSbc* const sbc = vehicle->sbc();
    QVERIFY(sbc);

    QSignalSpy spy(sbc, &VehicleSbc::stateChanged);
    QVERIFY(!spy.wait(3000));
    QCOMPARE(sbc->state(), VehicleSbc::State::None);
}

void VehicleSbcTest::_testStatusAndInfo()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    VehicleSbc* const sbc = vehicle->sbc();
    MockLink* const link = _link(vehicle);
    QVERIFY(sbc && link);

    QVERIFY(std::isnan(sbc->cpuTemperatureC()));
    QCOMPARE(sbc->cpuLoadPct(), -1);

    link->sendSbcStatus(81, 97);
    QTRY_COMPARE_WITH_TIMEOUT(sbc->cpuTemperatureC(), 81.0, TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(sbc->cpuLoadPct(), 97, TestTimeout::longMs());
    QCOMPARE(sbc->ramUsedMiB(), 512);
    QCOMPARE(sbc->ramTotalMiB(), 1024);
    QCOMPARE(sbc->diskUsedPct(), 25);
    QCOMPARE(sbc->uptimeSec(), 120);

    link->sendSbcInfo(QStringLiteral("1.4.2"), QStringLiteral("bsw-pi-03"), QStringLiteral("10000000a3f2"));
    QTRY_COMPARE_WITH_TIMEOUT(sbc->softwareVersion(), QStringLiteral("1.4.2"), TestTimeout::longMs());
    QCOMPARE(sbc->hostname(), QStringLiteral("bsw-pi-03"));
    QCOMPARE(sbc->serialNumber(), QStringLiteral("10000000a3f2"));
    QCOMPARE(sbc->logUrl(), QStringLiteral("http://bsw-pi-03.local:25000/"));
}

void VehicleSbcTest::_testLastMessage()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    VehicleSbc* const sbc = vehicle->sbc();
    MockLink* const link = _link(vehicle);
    QVERIFY(sbc && link);

    link->sendSbcStatusText(QStringLiteral("mission.py stopped"));
    QTRY_COMPARE_WITH_TIMEOUT(sbc->lastMessage(), QStringLiteral("mission.py stopped"), TestTimeout::longMs());
}

void VehicleSbcTest::_testCommandsGoToTheSbc()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicleWithSbc();
    QVERIFY(vehicle);
    VehicleSbc* const sbc = vehicle->sbc();
    MockLink* const link = _link(vehicle);
    QVERIFY(sbc && link);
    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Running, TestTimeout::longMs());

    link->clearReceivedMavCommandCounts();
    QSignalSpy done(sbc, &VehicleSbc::commandFinished);

    sbc->stopScript();
    QTRY_COMPARE_WITH_TIMEOUT(link->receivedMavCommandCount(MAV_CMD_USER_2, MAV_COMP_ID_ONBOARD_COMPUTER), 1,
                              TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(done.count(), 1, TestTimeout::longMs());
    QCOMPARE(done.at(0).at(0).toString(), QStringLiteral("stop"));
    QVERIFY(done.at(0).at(1).toBool());
    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Idle, TestTimeout::longMs());

    sbc->startScript();
    QTRY_COMPARE_WITH_TIMEOUT(link->receivedMavCommandCount(MAV_CMD_USER_1, MAV_COMP_ID_ONBOARD_COMPUTER), 1,
                              TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(done.count(), 2, TestTimeout::longMs());
    QCOMPARE(done.at(1).at(0).toString(), QStringLiteral("start"));
    QVERIFY(done.at(1).at(1).toBool());
    QTRY_COMPARE_WITH_TIMEOUT(sbc->state(), VehicleSbc::State::Running, TestTimeout::longMs());

    sbc->restartScript();
    QTRY_COMPARE_WITH_TIMEOUT(link->receivedMavCommandCount(MAV_CMD_USER_3, MAV_COMP_ID_ONBOARD_COMPUTER), 1,
                              TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(done.count(), 3, TestTimeout::longMs());
    QCOMPARE(done.at(2).at(0).toString(), QStringLiteral("restart"));
    QVERIFY(done.at(2).at(1).toBool());

    sbc->reboot();
    QTRY_COMPARE_WITH_TIMEOUT(
        link->receivedMavCommandCount(MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN, MAV_COMP_ID_ONBOARD_COMPUTER), 1,
        TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(done.count(), 4, TestTimeout::longMs());
    QCOMPARE(done.at(3).at(0).toString(), QStringLiteral("reboot"));
    QVERIFY(done.at(3).at(1).toBool());
}

UT_REGISTER_TEST(VehicleSbcTest, TestLabel::Integration, TestLabel::Vehicle)
