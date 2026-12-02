#include "FleetCommandControllerTest.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QElapsedTimer>
#include <QtCore/QRegularExpression>
#include <QtTest/QSignalSpy>

#include "Fact.h"
#include "FleetCommandController.h"
#include "FlyViewSettings.h"
#include "LinkManager.h"
#include "MissionItem.h"
#include "MissionManager.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"
#include "VehicleReadiness.h"

void FleetCommandControllerTest::init()
{
    UnitTest::init();

    // The ArduPilot MockLink rejects the gimbal probe that follows the initial connect, and its retries give up
    // at a time that depends on how fast the test runs
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_REQUEST_MESSAGE message: GIMBAL_MANAGER_INFORMATION")));

    MultiVehicleManager::instance()->init();
    _savedAttempts = SettingsManager::instance()->flyViewSettings()->fleetCommandAttempts()->rawValue();
    _savedInterval = SettingsManager::instance()->flyViewSettings()->fleetCommandIntervalSec()->rawValue();

    // One send per vehicle, one second apart, unless the test asks for more
    _setAttempts(1);
    _setInterval(1);
}

void FleetCommandControllerTest::cleanup()
{
    dumpFailureContextIfTestFailed(QStringLiteral("before FleetCommandControllerTest teardown"));
    _disconnectLinks();
    SettingsManager::instance()->flyViewSettings()->fleetCommandAttempts()->setRawValue(_savedAttempts);
    SettingsManager::instance()->flyViewSettings()->fleetCommandIntervalSec()->setRawValue(_savedInterval);
    UnitTest::cleanup();
}

MockLink* FleetCommandControllerTest::_startLink(MAV_AUTOPILOT autopilot)
{
    switch (autopilot) {
        case MAV_AUTOPILOT_PX4:
            return MockLink::startPX4MockLink();
        case MAV_AUTOPILOT_ARDUPILOTMEGA:
            return MockLink::startAPMArduCopterMockLink();
        default:
            return nullptr;
    }
}

Vehicle* FleetCommandControllerTest::_connectVehicle(MockLink* link, bool arm)
{
    if (!link) {
        return nullptr;
    }

    MultiVehicleManager* const manager = MultiVehicleManager::instance();

    // Every vehicle after the first announces itself with an app message.
    const bool additionalVehicle = manager->vehicles()->count() > 0;
    if (additionalVehicle) {
        expectAppMessage(QRegularExpression(QStringLiteral("Connected to Vehicle [0-9]+")));
    }

    _links.append(link);
    _sharedLinks.append(LinkManager::instance()->sharedLinkInterfacePointerForLink(link));

    const quint32 vehicleId = link->vehicleId();
    if (!waitForCondition([manager, vehicleId] { return manager->getVehicleById(vehicleId) != nullptr; },
                          TestTimeout::longMs(), QStringLiteral("vehicle added"))) {
        return nullptr;
    }
    if (additionalVehicle) {
        verifyExpectedLogMessage();
    }

    Vehicle* const vehicle = manager->getVehicleById(vehicleId);
    if (!waitForCondition([vehicle] { return vehicle->isInitialConnectComplete(); }, TestTimeout::longMs(),
                          QStringLiteral("initial connect complete"))) {
        return nullptr;
    }

    if (arm) {
        vehicle->setArmed(true, false);
        if (!waitForCondition([vehicle] { return vehicle->armed(); }, TestTimeout::longMs(),
                              QStringLiteral("vehicle armed"))) {
            return nullptr;
        }
    }

    return vehicle;
}

void FleetCommandControllerTest::_setCommLost(MockLink* link, bool lost)
{
    link->setCommLost(lost);
    if (lost) {
        // Deliver what the worker sent before the flag took effect, so no heartbeat arrives after this returns
        link->waitForWorkerIdle();
        QCoreApplication::sendPostedEvents();
    }
}

void FleetCommandControllerTest::_setAttempts(int attempts)
{
    SettingsManager::instance()->flyViewSettings()->fleetCommandAttempts()->setRawValue(attempts);
}

void FleetCommandControllerTest::_setInterval(int seconds)
{
    SettingsManager::instance()->flyViewSettings()->fleetCommandIntervalSec()->setRawValue(seconds);
}

int FleetCommandControllerTest::_intervalMs()
{
    return SettingsManager::instance()->flyViewSettings()->fleetCommandIntervalSec()->rawValue().toInt() * 1000;
}

QVariantList FleetCommandControllerTest::_ids(const QList<Vehicle*>& vehicles)
{
    QVariantList ids;
    for (const Vehicle* const vehicle : vehicles) {
        ids.append(QVariant::fromValue(vehicle->id()));
    }
    return ids;
}

void FleetCommandControllerTest::_ignoreUnansweredCommandNoise()
{
    // ArduPilot changes mode with MAV_CMD_DO_SET_MODE. When its link is mute the command queue gives up, and it
    // rejects a second mode change while the first one waits for its ack. Whether the first one is still waiting
    // when the test ends depends on the timing, so none of these messages is asserted.
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_DO_SET_MODE")));
    ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg,
                     QRegularExpression(QStringLiteral("Vehicle did not respond to command: Set flight mode")));
    ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg,
                     QRegularExpression(QStringLiteral("Unable to send command: Waiting on previous response")));
}

void FleetCommandControllerTest::_ignorePressureSensorNoise()
{
    // The airborne transition creates QGCPressure, which warns on hosts without a pressure backend
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Failed to connect to pressure backend")));
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Error Initializing Pressure Sensor")));
}

void FleetCommandControllerTest::_disconnectLinks()
{
    for (const QPointer<MockLink>& link : std::as_const(_links)) {
        if (link) {
            link->disconnect();
        }
    }
    _links.clear();

    // QSignalSpy::wait returns immediately once the test has failed, so poll
    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    const bool vehiclesRemoved =
        QTest::qWaitFor([manager] { return manager->vehicles()->count() == 0; }, TestTimeout::longMs());
    _sharedLinks.clear();
    UnitTest::settleEventLoopForCleanup();
    QVERIFY2(vehiclesRemoved, "Timeout waiting for the vehicles to disconnect");
}

QVariantMap FleetCommandControllerTest::_entry(const FleetCommandController& controller, const Vehicle* vehicle)
{
    return controller.vehicleStatus().value(QString::number(vehicle->id())).toMap();
}

int FleetCommandControllerTest::_state(const FleetCommandController& controller, const Vehicle* vehicle)
{
    return _entry(controller, vehicle).value(QStringLiteral("state"), -1).toInt();
}

int FleetCommandControllerTest::_attempt(const FleetCommandController& controller, const Vehicle* vehicle)
{
    return _entry(controller, vehicle).value(QStringLiteral("attempt"), -1).toInt();
}

int FleetCommandControllerTest::_maxAttempts(const FleetCommandController& controller, const Vehicle* vehicle)
{
    return _entry(controller, vehicle).value(QStringLiteral("maxAttempts"), -1).toInt();
}

int FleetCommandControllerTest::_step(const FleetCommandController& controller, const Vehicle* vehicle)
{
    return _entry(controller, vehicle).value(QStringLiteral("step"), -1).toInt();
}

bool FleetCommandControllerTest::_confirmed(const FleetCommandController& controller, const Vehicle* vehicle)
{
    return _entry(controller, vehicle).value(QStringLiteral("confirmed"), false).toBool();
}

QString FleetCommandControllerTest::_detail(const FleetCommandController& controller, const Vehicle* vehicle)
{
    return _entry(controller, vehicle).value(QStringLiteral("detail")).toString();
}

bool FleetCommandControllerTest::_takeOff(const QList<Vehicle*>& vehicles)
{
    QVariantList ids;
    for (const Vehicle* const vehicle : vehicles) {
        ids.append(QVariant::fromValue(vehicle->id()));
    }

    FleetCommandController takeoff;
    takeoff.setTargetVehicleIds(ids);
    takeoff.takeoffAll();

    const int timeoutMs =
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kTakeoffClimbTimeoutMs;
    return waitForCondition(
        [&vehicles] {
            return std::all_of(vehicles.cbegin(), vehicles.cend(), [](const Vehicle* v) { return v->underway(); });
        },
        timeoutMs, QStringLiteral("vehicles underway"));
}

bool FleetCommandControllerTest::_writeMission(Vehicle* vehicle)
{
    constexpr double lat = 47.3977;
    constexpr double lon = 8.5456;
    QList<MissionItem*> items{
        new MissionItem(0, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL, 0, 0, 0, 0, lat, lon, 0, true, false, this),
        new MissionItem(1, MAV_CMD_NAV_TAKEOFF, MAV_FRAME_GLOBAL_RELATIVE_ALT, 0, 0, 0, 0, lat, lon, 10, true, false,
                        this),
        new MissionItem(2, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL_RELATIVE_ALT, 0, 0, 0, 0, lat + 0.0005, lon, 10, true,
                        false, this),
    };

    MissionManager* const missionManager = vehicle->missionManager();
    QSignalSpy sendCompleteSpy(missionManager, &MissionManager::sendComplete);
    missionManager->writeMissionItems(items);
    if (!sendCompleteSpy.wait(TestTimeout::mediumMs()) || sendCompleteSpy.at(0).at(0).toBool()) {
        return false;
    }
    return missionManager->missionItems().count() >= 2;
}

void FleetCommandControllerTest::_testCommandAllSucceeds_data()
{
    QTest::addColumn<MAV_AUTOPILOT>("autopilot");
    QTest::addColumn<bool>("land");

    QTest::newRow("PX4 RTL") << MAV_AUTOPILOT_PX4 << false;
    QTest::newRow("PX4 Land") << MAV_AUTOPILOT_PX4 << true;
    QTest::newRow("ArduCopter RTL") << MAV_AUTOPILOT_ARDUPILOTMEGA << false;
    QTest::newRow("ArduCopter Land") << MAV_AUTOPILOT_ARDUPILOTMEGA << true;
}

void FleetCommandControllerTest::_testCommandAllSucceeds()
{
    QFETCH(MAV_AUTOPILOT, autopilot);
    QFETCH(bool, land);

    if ((autopilot == MAV_AUTOPILOT_ARDUPILOTMEGA) && !apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    Vehicle* const first = _connectVehicle(_startLink(autopilot), true);
    QVERIFY(first);
    Vehicle* const second = _connectVehicle(_startLink(autopilot), true);
    QVERIFY(second);

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    if (land) {
        controller.landAll();
    } else {
        controller.rtlAll();
    }

    for (const Vehicle* const vehicle : {first, second}) {
        QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                                  TestTimeout::longMs());
        QCOMPARE(vehicle->flightMode(), land ? vehicle->landFlightMode() : vehicle->rtlFlightMode());
    }

    QCOMPARE(controller.vehicleStatus().size(), 2);
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy[0][0].value<FleetCommandController::Command>(),
             land ? FleetCommandController::Command::Land : FleetCommandController::Command::RTL);
}

void FleetCommandControllerTest::_testDisarmedVehicleSkipped()
{
    Vehicle* const armed = _connectVehicle(_startLink(MAV_AUTOPILOT_PX4), true);
    QVERIFY(armed);
    Vehicle* const disarmed = _connectVehicle(_startLink(MAV_AUTOPILOT_PX4), false);
    QVERIFY(disarmed);
    const QString disarmedFlightMode = disarmed->flightMode();

    FleetCommandController controller;
    controller.rtlAll();

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, armed), int(FleetCommandController::VehicleState::Succeeded),
                              TestTimeout::longMs());
    QCOMPARE(_state(controller, disarmed), int(FleetCommandController::VehicleState::Skipped));
    QCOMPARE(_attempt(controller, disarmed), 0);
    QCOMPARE(disarmed->flightMode(), disarmedFlightMode);
}

void FleetCommandControllerTest::_testUnsupportedVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    // ArduSub has no RTL flight mode
    MockLink* const link = MockLink::startAPMArduSubMockLink();
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);
    link->clearReceivedMavCommandCounts();

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    controller.rtlAll();

    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Unsupported));
    QCOMPARE(_attempt(controller, vehicle), 0);
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);

    // Flush anything still queued towards the mock before checking that nothing was sent
    link->waitForWorkerIdle();
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_DO_SET_MODE), 0);
}

void FleetCommandControllerTest::_testRetriesThenFails()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _setAttempts(2);
    // An unanswered mode change keeps the ArduPilot command queue busy for 1.2 s, and the queue refuses a second one
    _setInterval(2);
    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    _ignoreUnansweredCommandNoise();
    expectLogMessage(
        "Vehicle.FleetCommandController", QtWarningMsg,
        QRegularExpression(QStringLiteral("vehicle: %1 command: .*Land failed after 2 attempts").arg(vehicle->id())));

    link->clearReceivedMavCommandCounts();
    _setCommLost(link, true);
    controller.landAll();

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Failed),
                              3 * _intervalMs() + TestTimeout::shortMs());
    verifyExpectedLogMessage();
    QCOMPARE(_attempt(controller, vehicle), 2);
    QCOMPARE(_maxAttempts(controller, vehicle), 2);
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_DO_SET_MODE), 2);
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);
}

void FleetCommandControllerTest::_testSucceedsWhenLinkReturns()
{
    _setAttempts(5);
    MockLink* const link = _startLink(MAV_AUTOPILOT_PX4);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);

    FleetCommandController controller;

    _setCommLost(link, true);
    controller.rtlAll();

    QTRY_VERIFY_WITH_TIMEOUT(_attempt(controller, vehicle) >= 2, 3 * _intervalMs() + TestTimeout::shortMs());
    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Pending));

    _setCommLost(link, false);

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                              6 * _intervalMs() + TestTimeout::longMs());
    QCOMPARE(_attempt(controller, vehicle), 5);
    QCOMPARE(vehicle->flightMode(), vehicle->rtlFlightMode());
}

void FleetCommandControllerTest::_testLandOverridesRtl()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _setAttempts(5);
    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    _ignoreUnansweredCommandNoise();
    _setCommLost(link, true);
    controller.rtlAll();
    QTRY_COMPARE_WITH_TIMEOUT(_attempt(controller, vehicle), 1, TestTimeout::shortMs());

    controller.landAll();
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::Land);

    _setCommLost(link, false);
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                              TestTimeout::longMs());
    QCOMPARE(vehicle->flightMode(), vehicle->landFlightMode());

    // A leftover RTL attempt would flip the vehicle back to RTL
    QSignalSpy flightModeSpy(vehicle, &Vehicle::flightModeChanged);
    QVERIFY(flightModeSpy.isValid());
    QVERIFY_NO_SIGNAL_WAIT(flightModeSpy, 2 * _intervalMs());

    QCOMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy[0][0].value<FleetCommandController::Command>(), FleetCommandController::Command::Land);
}

void FleetCommandControllerTest::_testVehicleRemovedWhileRetrying()
{
    _setAttempts(5);
    Vehicle* const first = _connectVehicle(_startLink(MAV_AUTOPILOT_PX4), true);
    QVERIFY(first);
    MockLink* const secondLink = _startLink(MAV_AUTOPILOT_PX4);
    Vehicle* const second = _connectVehicle(secondLink, true);
    QVERIFY(second);
    const QString secondKey = QString::number(second->id());

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    _setCommLost(secondLink, true);
    controller.rtlAll();
    QTRY_VERIFY_WITH_TIMEOUT(_attempt(controller, second) >= 1, TestTimeout::shortMs());

    // The second vehicle is deleted after this, so only its key is used from here on
    secondLink->disconnect();
    QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->vehicles()->count(), 1, TestTimeout::longMs());
    QTRY_VERIFY_WITH_TIMEOUT(!controller.vehicleStatus().contains(secondKey), TestTimeout::longMs());

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, first), int(FleetCommandController::VehicleState::Succeeded),
                              TestTimeout::longMs());
    QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), TestTimeout::longMs());
    QCOMPARE(finishedSpy.count(), 1);
}

void FleetCommandControllerTest::_testCancelStopsResending()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _setAttempts(5);
    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    _ignoreUnansweredCommandNoise();
    link->clearReceivedMavCommandCounts();
    _setCommLost(link, true);
    controller.landAll();
    QTRY_COMPARE_WITH_TIMEOUT(_attempt(controller, vehicle), 1, TestTimeout::shortMs());
    // The first attempt must have reached the mock before its counters are reset
    QTRY_COMPARE_WITH_TIMEOUT(link->receivedMavCommandCount(MAV_CMD_DO_SET_MODE), 1, TestTimeout::shortMs());

    link->clearReceivedMavCommandCounts();
    controller.cancel();

    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Cancelled));
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 0);

    // Created after cancel(), which itself emits vehicleStatusChanged
    QSignalSpy statusSpy(&controller, &FleetCommandController::vehicleStatusChanged);
    QVERIFY(statusSpy.isValid());
    QVERIFY_NO_SIGNAL_WAIT(statusSpy, 2 * _intervalMs());
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_DO_SET_MODE), 0);
}

void FleetCommandControllerTest::_testSendsEveryAttemptAfterConfirmation()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _setAttempts(3);
    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);

    FleetCommandController controller;
    link->clearReceivedMavCommandCounts();
    controller.landAll();

    // The vehicle reports Land after the first send, and the remaining sends still go out
    QTRY_VERIFY_WITH_TIMEOUT(_confirmed(controller, vehicle), TestTimeout::shortMs());
    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Pending));

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                              4 * _intervalMs() + TestTimeout::shortMs());
    QCOMPARE(_attempt(controller, vehicle), 3);
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_DO_SET_MODE), 3);
}

void FleetCommandControllerTest::_testReassertsTargetMode()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _setAttempts(3);
    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);

    FleetCommandController controller;
    _ignoreUnansweredCommandNoise();
    controller.rtlAll();
    QTRY_COMPARE_WITH_TIMEOUT(vehicle->flightMode(), vehicle->rtlFlightMode(), TestTimeout::shortMs());

    // Somebody else takes the vehicle out of RTL while the sends are still going out
    vehicle->setFlightMode(vehicle->pauseFlightMode());
    QTRY_COMPARE_WITH_TIMEOUT(vehicle->flightMode(), vehicle->pauseFlightMode(), TestTimeout::shortMs());
    QVERIFY(!_confirmed(controller, vehicle));

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                              4 * _intervalMs() + TestTimeout::longMs());
    QCOMPARE(vehicle->flightMode(), vehicle->rtlFlightMode());
}

void FleetCommandControllerTest::_testSettingsSnapshotPerCommand()
{
    _setAttempts(3);
    MockLink* const link = _startLink(MAV_AUTOPILOT_PX4);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);

    FleetCommandController controller;
    _setCommLost(link, true);
    controller.rtlAll();
    QCOMPARE(_attempt(controller, vehicle), 1);

    // The command that is running keeps the number of sends and the interval it started with
    _setAttempts(7);
    _setInterval(5);
    QCOMPARE(_maxAttempts(controller, vehicle), 3);
    QTRY_COMPARE_WITH_TIMEOUT(_attempt(controller, vehicle), 2, 1000 + TestTimeout::shortMs() / 2);
}

void FleetCommandControllerTest::_testIntervalFromSettings()
{
    _setAttempts(2);
    _setInterval(3);
    MockLink* const link = _startLink(MAV_AUTOPILOT_PX4);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);

    FleetCommandController controller;
    _setCommLost(link, true);
    controller.rtlAll();
    QCOMPARE(_attempt(controller, vehicle), 1);

    // The second send waits for the whole configured interval
    QVERIFY2(!QTest::qWaitFor([&] { return _attempt(controller, vehicle) >= 2; }, 2500),
             "Second send went out before the configured interval");
    QTRY_COMPARE_WITH_TIMEOUT(_attempt(controller, vehicle), 2, 1000 + TestTimeout::shortMs());
}

void FleetCommandControllerTest::_testTakeoffAll_data()
{
    QTest::addColumn<MAV_AUTOPILOT>("autopilot");

    QTest::newRow("PX4") << MAV_AUTOPILOT_PX4;
    QTest::newRow("ArduCopter") << MAV_AUTOPILOT_ARDUPILOTMEGA;
}

void FleetCommandControllerTest::_testTakeoffAll()
{
    QFETCH(MAV_AUTOPILOT, autopilot);

    if ((autopilot == MAV_AUTOPILOT_ARDUPILOTMEGA) && !apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _ignorePressureSensorNoise();
    MockLink* const firstLink = _startLink(autopilot);
    Vehicle* const first = _connectVehicle(firstLink, false);
    QVERIFY(first);
    MockLink* const secondLink = _startLink(autopilot);
    Vehicle* const second = _connectVehicle(secondLink, false);
    QVERIFY(second);

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());
    firstLink->clearReceivedMavCommandCounts();
    secondLink->clearReceivedMavCommandCounts();

    controller.takeoffAll();
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::Takeoff);

    const int timeoutMs =
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kTakeoffClimbTimeoutMs;
    const QList<Vehicle*> vehicles{first, second};
    const QList<MockLink*> links{firstLink, secondLink};
    for (int i = 0; i < vehicles.count(); i++) {
        Vehicle* const vehicle = vehicles[i];
        QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                                  timeoutMs);
        QVERIFY(vehicle->armed());
        QVERIFY(vehicle->airborne());
        QCOMPARE(_step(controller, vehicle), int(FleetCommandController::TakeoffStep::Climb));
        QCOMPARE(vehicle->flightMode(), vehicle->readiness()->takeoffArmFlightMode());
        QCOMPARE(links[i]->receivedMavCommandCount(MAV_CMD_NAV_TAKEOFF), 1);
        if (autopilot == MAV_AUTOPILOT_ARDUPILOTMEGA) {
            QTRY_VERIFY_WITH_TIMEOUT(
                qAbs(vehicle->altitudeRelative()->rawValue().toDouble() - controller.takeoffAltitude()) < 0.5,
                TestTimeout::mediumMs());
        }
    }

    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy[0][0].value<FleetCommandController::Command>(), FleetCommandController::Command::Takeoff);
}

void FleetCommandControllerTest::_testTakeoffSkipsAirborneAndUnsupported()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    // ArduSub has no guided takeoff
    _ignorePressureSensorNoise();
    MockLink* const copterLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const copter = _connectVehicle(copterLink, false);
    QVERIFY(copter);
    Vehicle* const sub = _connectVehicle(MockLink::startAPMArduSubMockLink(), false);
    QVERIFY(sub);

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    controller.takeoffAll();
    QTRY_COMPARE_WITH_TIMEOUT(
        _state(controller, copter), int(FleetCommandController::VehicleState::Succeeded),
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kTakeoffClimbTimeoutMs);
    QCOMPARE(_state(controller, sub), int(FleetCommandController::VehicleState::Unsupported));
    QCOMPARE(_attempt(controller, sub), 0);
    QCOMPARE(finishedSpy.count(), 1);

    // The copter is in the air now: a second takeoff leaves it alone and finishes at once
    copterLink->clearReceivedMavCommandCounts();
    controller.takeoffAll();
    QCOMPARE(_state(controller, copter), int(FleetCommandController::VehicleState::Skipped));
    QCOMPARE(_attempt(controller, copter), 0);
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 2);

    copterLink->waitForWorkerIdle();
    QCOMPARE(copterLink->receivedMavCommandCount(MAV_CMD_NAV_TAKEOFF), 0);
}

void FleetCommandControllerTest::_testTakeoffStepTimeoutFails()
{
    MockLink* const link = _startLink(MAV_AUTOPILOT_PX4);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);

    FleetCommandController controller;
    expectLogMessage(
        "Vehicle.FleetCommandController", QtWarningMsg,
        QRegularExpression(QStringLiteral("vehicle: %1 command: .*Takeoff failed at step .*Mode").arg(vehicle->id())));

    link->clearReceivedMavCommandCounts();
    _setCommLost(link, true);
    controller.takeoffAll();

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Failed),
                              FleetCommandController::kTakeoffStepTimeoutMs + TestTimeout::shortMs());
    verifyExpectedLogMessage();
    QCOMPARE(_step(controller, vehicle), int(FleetCommandController::TakeoffStep::Mode));
    QVERIFY(!controller.busy());
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 0);
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_NAV_TAKEOFF), 0);
}

void FleetCommandControllerTest::_testLandCancelsTakeoff()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);

    FleetCommandController controller;
    _ignoreUnansweredCommandNoise();
    link->clearReceivedMavCommandCounts();
    _setCommLost(link, true);
    controller.takeoffAll();
    QTRY_COMPARE_WITH_TIMEOUT(_step(controller, vehicle), int(FleetCommandController::TakeoffStep::Mode),
                              TestTimeout::shortMs());

    // Land replaces the takeoff, and a disarmed vehicle has nothing to land
    controller.landAll();
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::Land);
    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Skipped));

    // With the link back, a leftover takeoff would arm the vehicle within one step timeout
    _setCommLost(link, false);
    QVERIFY2(!QTest::qWaitFor(
                 [&] {
                     return (link->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM) > 0) ||
                            (link->receivedMavCommandCount(MAV_CMD_NAV_TAKEOFF) > 0);
                 },
                 FleetCommandController::kTakeoffStepTimeoutMs + TestTimeout::shortMs()),
             "The takeoff went on after Land replaced it");
    QVERIFY(!vehicle->armed());
}

void FleetCommandControllerTest::_testLandReachesVehicleBeingArmed()
{
    _setAttempts(3);
    MockLink* const link = _startLink(MAV_AUTOPILOT_PX4);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);

    // Already in the mode the takeoff arms in, so the first thing it does is arm
    const QString armMode = vehicle->readiness()->takeoffArmFlightMode();
    vehicle->setFlightMode(armMode);
    QTRY_COMPARE_WITH_TIMEOUT(vehicle->flightMode(), armMode, TestTimeout::shortMs());

    FleetCommandController controller;
    _setCommLost(link, true);
    controller.takeoffAll();
    QCOMPARE(_step(controller, vehicle), int(FleetCommandController::TakeoffStep::Arm));
    QVERIFY(!vehicle->armed());

    // The arming is on its way, so the vehicle must not be skipped as if it were disarmed
    controller.landAll();
    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Pending));

    _setCommLost(link, false);
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                              4 * _intervalMs() + TestTimeout::longMs());
    QCOMPARE(vehicle->flightMode(), vehicle->landFlightMode());
}

void FleetCommandControllerTest::_testRebootAllIncludingArmed()
{
    Vehicle* const armed = _connectVehicle(_startLink(MAV_AUTOPILOT_PX4), true);
    QVERIFY(armed);
    Vehicle* const idle = _connectVehicle(_startLink(MAV_AUTOPILOT_PX4), false);
    QVERIFY(idle);
    const QString armedKey = QString::number(armed->id());
    const QString idleKey = QString::number(idle->id());

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    controller.rebootAll();
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::Reboot);

    // The firmware accepts the reboot and the vehicle drops its links, so both vehicles go away
    QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->vehicles()->count(), 0, TestTimeout::longMs());
    const QVariantMap status = controller.vehicleStatus();
    QCOMPARE(status.size(), 2);
    for (const QString& key : {armedKey, idleKey}) {
        QCOMPARE(status.value(key).toMap().value(QStringLiteral("state")).toInt(),
                 int(FleetCommandController::VehicleState::Succeeded));
    }
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy[0][0].value<FleetCommandController::Command>(), FleetCommandController::Command::Reboot);
}

void FleetCommandControllerTest::_testRebootFailsWithoutAck()
{
    MockLink* const link = _startLink(MAV_AUTOPILOT_PX4);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);

    FleetCommandController controller;
    _setCommLost(link, true);
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN")));
    // The vehicle reports its own failure first, when the command queue gives up
    expectAppMessage(QRegularExpression(QStringLiteral("Vehicle reboot failed")));
    expectLogMessage(
        "Vehicle.FleetCommandController", QtWarningMsg,
        QRegularExpression(
            QStringLiteral("vehicle: %1 command: .*Reboot failed: still connected after").arg(vehicle->id())));

    controller.rebootAll();

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Failed),
                              FleetCommandController::kRebootTimeoutMs + TestTimeout::shortMs());
    verifyExpectedLogMessage();
    verifyExpectedLogMessage();
    QVERIFY(!controller.busy());
    QCOMPARE(MultiVehicleManager::instance()->vehicles()->count(), 1);
}

void FleetCommandControllerTest::_ignoreUnansweredForceArmNoise()
{
    _ignoreUnansweredCommandNoise();
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_COMPONENT_ARM_DISARM")));
    ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg,
                     QRegularExpression(QStringLiteral("Vehicle did not respond to command")));
}

void FleetCommandControllerTest::_testForceArmChosenVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const linkA = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const a = _connectVehicle(linkA, true);
    QVERIFY(a);
    MockLink* const linkB = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const b = _connectVehicle(linkB, false);
    QVERIFY(b);
    MockLink* const linkC = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const c = _connectVehicle(linkC, false);
    QVERIFY(c);

    linkA->clearReceivedMavCommandCounts();
    linkB->clearReceivedMavCommandCounts();
    linkC->clearReceivedMavCommandCounts();

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    controller.forceArmVehicles({a->id(), b->id()});
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::ForceArm);
    QCOMPARE(_state(controller, a), int(FleetCommandController::VehicleState::Skipped));
    QCOMPARE(_attempt(controller, a), 0);

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, b), int(FleetCommandController::VehicleState::Succeeded),
                              FleetCommandController::kForceArmTimeoutMs + TestTimeout::shortMs());
    QVERIFY(b->armed());
    QVERIFY(!controller.vehicleStatus().contains(QString::number(c->id())));
    QVERIFY(!c->armed());

    QCOMPARE(linkB->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 1);
    QCOMPARE(linkA->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 0);
    QCOMPARE(linkC->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 0);
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy[0][0].value<FleetCommandController::Command>(), FleetCommandController::Command::ForceArm);
}

void FleetCommandControllerTest::_testForceArmWithoutChosenVehicleDoesNothing()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);
    link->clearReceivedMavCommandCounts();

    FleetCommandController controller;
    controller.forceArmVehicles({});
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::None);
    QVERIFY(!controller.busy());

    controller.forceArmVehicles({250});
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::None);
    QVERIFY(!controller.busy());
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 0);
}

void FleetCommandControllerTest::_testForceArmFailsWhenNotArmed()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);

    FleetCommandController controller;
    _ignoreUnansweredForceArmNoise();
    expectLogMessage(
        "Vehicle.FleetCommandController", QtWarningMsg,
        QRegularExpression(
            QStringLiteral("vehicle: %1 command: .*ForceArm failed: not armed after 5000 ms").arg(vehicle->id())));

    _setCommLost(link, true);
    controller.forceArmVehicles({vehicle->id()});
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Failed),
                              FleetCommandController::kForceArmTimeoutMs + TestTimeout::shortMs());
    verifyExpectedLogMessage();
    QVERIFY(!vehicle->armed());
}

void FleetCommandControllerTest::_testLandReachesVehicleBeingForceArmed()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    _setAttempts(3);
    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);

    FleetCommandController controller;
    _ignoreUnansweredForceArmNoise();
    _setCommLost(link, true);
    controller.forceArmVehicles({vehicle->id()});
    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Pending));

    // The force arm is on its way, so the vehicle must not be skipped as if it were disarmed
    controller.landAll();
    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Pending));

    _setCommLost(link, false);
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                              4 * _intervalMs() + TestTimeout::longMs());
    QCOMPARE(vehicle->flightMode(), vehicle->landFlightMode());
}

void FleetCommandControllerTest::_testTargetLimitsTheCommand()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _ignorePressureSensorNoise();
    Vehicle* const a = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), true);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), true);
    QVERIFY(b);
    Vehicle* const c = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), true);
    QVERIFY(c);
    const QString modeOfB = b->flightMode();

    FleetCommandController controller;
    controller.setTargetVehicleIds({QVariant::fromValue(a->id()), QVariant::fromValue(c->id())});
    controller.rtlAll();

    const QVariantMap status = controller.vehicleStatus();
    QVERIFY(status.contains(QString::number(a->id())));
    QVERIFY(status.contains(QString::number(c->id())));
    QVERIFY(!status.contains(QString::number(b->id())));

    QTRY_COMPARE_WITH_TIMEOUT(a->flightMode(), a->rtlFlightMode(), TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(c->flightMode(), c->rtlFlightMode(), TestTimeout::longMs());
    QCOMPARE(b->flightMode(), modeOfB);
}

void FleetCommandControllerTest::_testRestrictedEmptyTargetSendsNothing()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _ignorePressureSensorNoise();
    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, true);
    QVERIFY(vehicle);
    const QString mode = vehicle->flightMode();
    link->clearReceivedMavCommandCounts();

    // The target emptied after the confirmation opened: "no vehicle" must not turn into "every vehicle"
    FleetCommandController controller;
    controller.setRestrictToTargets(true);
    controller.setTargetVehicleIds({});

    const QString message = QStringLiteral("\"No vehicle in the chosen target\\.\"");
    expectAppMessage(QRegularExpression(message));
    controller.landAll();
    verifyExpectedLogMessage();
    expectAppMessage(QRegularExpression(message));
    controller.rebootAll();
    verifyExpectedLogMessage();
    expectAppMessage(QRegularExpression(message));
    controller.forceArmVehicles({vehicle->id()});
    verifyExpectedLogMessage();

    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::None);
    QVERIFY(!controller.busy());
    QVERIFY(controller.vehicleStatus().isEmpty());
    QCOMPARE(vehicle->flightMode(), mode);
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN), 0);

    // Without the restriction an empty list still means every vehicle
    controller.setRestrictToTargets(false);
    controller.rtlAll();
    QVERIFY(controller.vehicleStatus().contains(QString::number(vehicle->id())));
}

void FleetCommandControllerTest::_testStaggeredTakeoff()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _ignorePressureSensorNoise();
    Vehicle* const a = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(b);
    Vehicle* const first = (a->id() < b->id()) ? a : b;
    Vehicle* const second = (first == a) ? b : a;

    QElapsedTimer clock;
    qint64 firstArmedAt = -1;
    qint64 secondArmedAt = -1;
    (void) connect(first, &Vehicle::armedChanged, this, [&](bool armed) {
        if (armed && (firstArmedAt < 0)) {
            firstArmedAt = clock.elapsed();
        }
    });
    (void) connect(second, &Vehicle::armedChanged, this, [&](bool armed) {
        if (armed && (secondArmedAt < 0)) {
            secondArmedAt = clock.elapsed();
        }
    });

    FleetCommandController controller;
    controller.setStaggerIntervalMs(3000);
    clock.start();
    controller.takeoffAll();

    QCOMPARE(_state(controller, first), int(FleetCommandController::VehicleState::Pending));
    QVERIFY(_attempt(controller, first) >= 1);
    QCOMPARE(_state(controller, second), int(FleetCommandController::VehicleState::Pending));
    QCOMPARE(_attempt(controller, second), 0);
    // The one that waits shows when it starts; the one that starts at once does not
    QVERIFY(_entry(controller, second).value(QStringLiteral("startsAtMs")).toLongLong() >
            QDateTime::currentMSecsSinceEpoch());
    QCOMPARE(_entry(controller, first).value(QStringLiteral("startsAtMs")).toLongLong(), 0);

    const int timeoutMs =
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kTakeoffClimbTimeoutMs + 3000;
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, first), int(FleetCommandController::VehicleState::Succeeded),
                              2 * timeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, second), int(FleetCommandController::VehicleState::Succeeded),
                              2 * timeoutMs);
    QVERIFY(_attempt(controller, second) >= 1);
    QCOMPARE(_entry(controller, second).value(QStringLiteral("startsAtMs")).toLongLong(), 0);
    QVERIFY((firstArmedAt >= 0) && (secondArmedAt >= 0));
    QVERIFY2((secondArmedAt - firstArmedAt) >= 2500, qPrintable(QString::number(secondArmedAt - firstArmedAt)));
}

void FleetCommandControllerTest::_testRtlIsNeverStaggered()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot support not registered in this build");
    }

    _ignorePressureSensorNoise();
    Vehicle* const a = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), true);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), true);
    QVERIFY(b);

    FleetCommandController controller;
    controller.setStaggerIntervalMs(3000);
    controller.rtlAll();

    QVERIFY(_attempt(controller, a) >= 1);
    QVERIFY(_attempt(controller, b) >= 1);
}

void FleetCommandControllerTest::_testHoldAll()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    _ignorePressureSensorNoise();
    Vehicle* const a = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(b);
    QVERIFY(_takeOff({a, b}));

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    controller.holdAll();
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::Hold);

    for (const Vehicle* const vehicle : {a, b}) {
        QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                                  TestTimeout::longMs());
        QCOMPARE(vehicle->flightMode(), vehicle->pauseFlightMode());
    }
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy[0][0].value<FleetCommandController::Command>(), FleetCommandController::Command::Hold);
}

void FleetCommandControllerTest::_testHoldSkipsGround()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    _ignorePressureSensorNoise();
    Vehicle* const flying = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(flying);
    MockLink* const groundLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const ground = _connectVehicle(groundLink, false);
    QVERIFY(ground);
    QVERIFY(_takeOff({flying}));
    const QString groundMode = ground->flightMode();
    groundLink->clearReceivedMavCommandCounts();

    FleetCommandController controller;
    controller.holdAll();

    QCOMPARE(_state(controller, ground), int(FleetCommandController::VehicleState::Skipped));
    QCOMPARE(_detail(controller, ground), QStringLiteral("not flying"));
    QCOMPARE(_attempt(controller, ground), 0);
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, flying), int(FleetCommandController::VehicleState::Succeeded),
                              TestTimeout::longMs());
    QCOMPARE(flying->flightMode(), flying->pauseFlightMode());
    QCOMPARE(ground->flightMode(), groundMode);
    groundLink->waitForWorkerIdle();
    QCOMPARE(groundLink->receivedMavCommandCount(MAV_CMD_DO_SET_MODE), 0);
}

void FleetCommandControllerTest::_testHoldLostVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    _ignorePressureSensorNoise();
    Vehicle* const linked = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(linked);
    MockLink* const lostLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const lost = _connectVehicle(lostLink, false);
    QVERIFY(lost);
    QVERIFY(_takeOff({linked, lost}));

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    _ignoreUnansweredCommandNoise();
    expectLogMessage(
        "Vehicle.FleetCommandController", QtWarningMsg,
        QRegularExpression(QStringLiteral("vehicle: %1 command: .*Hold failed after 1 attempts").arg(lost->id())));

    // The vehicle still counts as flying: its last heartbeat said so
    _setCommLost(lostLink, true);
    controller.holdAll();
    QCOMPARE(_state(controller, lost), int(FleetCommandController::VehicleState::Pending));

    QTRY_VERIFY_WITH_TIMEOUT(!controller.busy(), 3 * _intervalMs() + TestTimeout::longMs());
    verifyExpectedLogMessage();
    QCOMPARE(_state(controller, lost), int(FleetCommandController::VehicleState::Failed));
    QCOMPARE(_state(controller, linked), int(FleetCommandController::VehicleState::Succeeded));
    QCOMPARE(finishedSpy.count(), 1);
}

void FleetCommandControllerTest::_testHoldReachesVehicleStartingMission()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);
    QVERIFY(_writeMission(vehicle));
    const int id = static_cast<int>(vehicle->id());

    FleetCommandController controller;
    QVERIFY(!controller.isTakingOff(id));
    controller.startMissionAll(_ids({vehicle}));

    // MockLink accepts MAV_CMD_MISSION_START and stays on the ground: the vehicle is armed and started, but not
    // underway yet, as ArduCopter is while it spins up
    QTRY_COMPARE_WITH_TIMEOUT(
        _state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kStartMissionStepTimeoutMs);
    QCOMPARE(_step(controller, vehicle), int(FleetCommandController::TakeoffStep::Start));
    QVERIFY(vehicle->armed());
    QVERIFY(!vehicle->underway());
    QVERIFY(controller.isTakingOff(id));

    controller.holdAll();
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::Hold);
    QVERIFY(_state(controller, vehicle) != int(FleetCommandController::VehicleState::Skipped));
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                              TestTimeout::longMs());
    QCOMPARE(vehicle->flightMode(), vehicle->pauseFlightMode());
}

void FleetCommandControllerTest::_testHoldStopsStaggeredStartMission()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const linkA = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const a = _connectVehicle(linkA, false);
    QVERIFY(a);
    MockLink* const linkB = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const b = _connectVehicle(linkB, false);
    QVERIFY(b);
    QVERIFY(_writeMission(a));
    QVERIFY(_writeMission(b));
    Vehicle* const first = (a->id() < b->id()) ? a : b;
    Vehicle* const second = (first == a) ? b : a;
    MockLink* const secondLink = (second == a) ? linkA : linkB;
    secondLink->clearReceivedMavCommandCounts();

    // Long enough for the first vehicle to be started before the second one's turn
    constexpr int staggerMs = 8000;
    FleetCommandController controller;
    controller.setStaggerIntervalMs(staggerMs);
    controller.startMissionAll(_ids({first, second}));
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, first), int(FleetCommandController::VehicleState::Succeeded),
                              staggerMs - 1000);
    QCOMPARE(_step(controller, second), int(FleetCommandController::TakeoffStep::None));

    controller.holdAll();
    QVERIFY(_state(controller, first) != int(FleetCommandController::VehicleState::Skipped));
    QCOMPARE(_state(controller, second), int(FleetCommandController::VehicleState::Skipped));
    QTRY_COMPARE_WITH_TIMEOUT(first->flightMode(), first->pauseFlightMode(), TestTimeout::longMs());

    // The second vehicle's turn of the replaced start would have come by now, and its arming soon after
    QVERIFY2(!QTest::qWaitFor(
                 [&] {
                     return (secondLink->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM) > 0) ||
                            (secondLink->receivedMavCommandCount(MAV_CMD_MISSION_START) > 0) || second->armed();
                 },
                 staggerMs + FleetCommandController::kTakeoffStepTimeoutMs),
             "The replaced start mission went on with the second vehicle");
    QVERIFY(!controller.busy());
}

void FleetCommandControllerTest::_testSetModeAll()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), true);
    QVERIFY(b);
    const QString loiter = QStringLiteral("Loiter");
    QVERIFY(a->flightMode() != loiter);
    QVERIFY(b->flightMode() != loiter);

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    controller.setModeAll(loiter);
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::SetMode);

    // Armed or not, every target vehicle switches
    for (const Vehicle* const vehicle : {a, b}) {
        QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                                  TestTimeout::longMs());
        QCOMPARE(vehicle->flightMode(), loiter);
    }
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);
}

void FleetCommandControllerTest::_testSetModeSkipsSameMode()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    const QString loiter = QStringLiteral("Loiter");
    MockLink* const sameLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const same = _connectVehicle(sameLink, false);
    QVERIFY(same);
    Vehicle* const other = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(other);
    same->setFlightMode(loiter);
    QTRY_COMPARE_WITH_TIMEOUT(same->flightMode(), loiter, TestTimeout::shortMs());
    sameLink->waitForWorkerIdle();
    sameLink->clearReceivedMavCommandCounts();

    FleetCommandController controller;
    controller.setModeAll(loiter);

    QCOMPARE(_state(controller, same), int(FleetCommandController::VehicleState::Skipped));
    QCOMPARE(_detail(controller, same), QStringLiteral("already in Loiter"));
    QCOMPARE(_attempt(controller, same), 0);
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, other), int(FleetCommandController::VehicleState::Succeeded),
                              TestTimeout::longMs());
    sameLink->waitForWorkerIdle();
    QCOMPARE(sameLink->receivedMavCommandCount(MAV_CMD_DO_SET_MODE), 0);

    // A mode a vehicle does not have is not sent to it
    controller.setModeAll(QStringLiteral("Hover sideways"));
    QCOMPARE(_state(controller, same), int(FleetCommandController::VehicleState::Unsupported));
    QCOMPARE(_detail(controller, same), QStringLiteral("no Hover sideways mode"));
    QCOMPARE(_state(controller, other), int(FleetCommandController::VehicleState::Unsupported));
    QVERIFY(!controller.busy());
}

void FleetCommandControllerTest::_testCommonFlightModes()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    FleetCommandController controller;
    QVERIFY(controller.commonFlightModes().isEmpty());

    Vehicle* const a = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(a);
    MockLink* const secondLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const b = _connectVehicle(secondLink, false);
    QVERIFY(b);

    const QStringList modes = controller.commonFlightModes();
    QVERIFY2(modes.contains(QStringLiteral("Loiter")), qPrintable(modes.join(QLatin1Char(','))));
    QVERIFY2(modes.contains(QStringLiteral("Brake")), qPrintable(modes.join(QLatin1Char(','))));
    for (const QString& mode : modes) {
        QVERIFY(a->flightModes().contains(mode));
        QVERIFY(b->flightModes().contains(mode));
    }

    // No target vehicle with a link: nothing to offer
    controller.setRestrictToTargets(true);
    controller.setTargetVehicleIds({});
    QVERIFY(controller.commonFlightModes().isEmpty());
    controller.setTargetVehicleIds({QVariant::fromValue(b->id())});
    _setCommLost(secondLink, true);
    QTRY_VERIFY_WITH_TIMEOUT(b->vehicleLinkManager()->communicationLost(), TestTimeout::longMs());
    QVERIFY(controller.commonFlightModes().isEmpty());
}

void FleetCommandControllerTest::_testStartMissionSkipsNoMission()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const link = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const vehicle = _connectVehicle(link, false);
    QVERIFY(vehicle);
    QVERIFY(vehicle->missionManager()->missionItems().count() < 2);
    link->clearReceivedMavCommandCounts();

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    // Its confirmation lists it as skipped, so no id goes with the start
    controller.startMissionAll({});
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::StartMission);
    QCOMPARE(_state(controller, vehicle), int(FleetCommandController::VehicleState::Skipped));
    QCOMPARE(_detail(controller, vehicle), QStringLiteral("no mission"));
    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);

    link->waitForWorkerIdle();
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 0);
    QCOMPARE(link->receivedMavCommandCount(MAV_CMD_MISSION_START), 0);
}

void FleetCommandControllerTest::_testStartMissionFromGround()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const firstLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const first = _connectVehicle(firstLink, false);
    QVERIFY(first);
    MockLink* const secondLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const second = _connectVehicle(secondLink, false);
    QVERIFY(second);
    QVERIFY(_writeMission(first));
    QVERIFY(_writeMission(second));
    firstLink->clearReceivedMavCommandCounts();
    secondLink->clearReceivedMavCommandCounts();

    FleetCommandController controller;
    QSignalSpy finishedSpy(&controller, &FleetCommandController::finished);
    QVERIFY(finishedSpy.isValid());

    controller.startMissionAll(_ids({first, second}));
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::StartMission);

    // MockLink accepts MAV_CMD_MISSION_START without changing the mode, so the accepted ack is the success
    const int timeoutMs =
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kStartMissionStepTimeoutMs;
    const QList<Vehicle*> vehicles{first, second};
    const QList<MockLink*> links{firstLink, secondLink};
    for (int i = 0; i < vehicles.count(); i++) {
        Vehicle* const vehicle = vehicles[i];
        QTRY_COMPARE_WITH_TIMEOUT(_state(controller, vehicle), int(FleetCommandController::VehicleState::Succeeded),
                                  timeoutMs);
        QVERIFY(vehicle->armed());
        QCOMPARE(_step(controller, vehicle), int(FleetCommandController::TakeoffStep::Start));
        QCOMPARE(links[i]->receivedMavCommandCount(MAV_CMD_MISSION_START), 1);
    }

    QVERIFY(!controller.busy());
    QCOMPARE(finishedSpy.count(), 1);
    QCOMPARE(finishedSpy[0][0].value<FleetCommandController::Command>(), FleetCommandController::Command::StartMission);
}

void FleetCommandControllerTest::_testStartMissionStaggered()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(b);
    QVERIFY(_writeMission(a));
    QVERIFY(_writeMission(b));
    Vehicle* const first = (a->id() < b->id()) ? a : b;
    Vehicle* const second = (first == a) ? b : a;

    FleetCommandController controller;
    controller.setStaggerIntervalMs(1000);

    QElapsedTimer clock;
    qint64 secondStartedAt = -1;
    (void) connect(&controller, &FleetCommandController::vehicleStatusChanged, this, [&] {
        if ((secondStartedAt < 0) && (_step(controller, second) > int(FleetCommandController::TakeoffStep::None))) {
            secondStartedAt = clock.elapsed();
        }
    });

    const qint64 calledAtMs = QDateTime::currentMSecsSinceEpoch();
    clock.start();
    controller.startMissionAll(_ids({a, b}));

    QVERIFY(_step(controller, first) > int(FleetCommandController::TakeoffStep::None));
    QCOMPARE(_step(controller, second), int(FleetCommandController::TakeoffStep::None));
    QVERIFY(_entry(controller, second).value(QStringLiteral("startsAtMs")).toLongLong() >= calledAtMs + 1000);

    const int timeoutMs =
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kStartMissionStepTimeoutMs + 1000;
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, first), int(FleetCommandController::VehicleState::Succeeded),
                              timeoutMs);
    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, second), int(FleetCommandController::VehicleState::Succeeded),
                              timeoutMs);
    QVERIFY(first->armed());
    QVERIFY(second->armed());
    // A coarse timer may fire up to 5% early
    QVERIFY2(secondStartedAt >= 950, qPrintable(QString::number(secondStartedAt)));
}

void FleetCommandControllerTest::_testMissionItemCount()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    FleetCommandController controller;
    QCOMPARE(controller.missionItemCount(1), 0);

    Vehicle* const vehicle = _connectVehicle(_startLink(MAV_AUTOPILOT_ARDUPILOTMEGA), false);
    QVERIFY(vehicle);
    const int id = static_cast<int>(vehicle->id());

    // Without a mission the vehicle does not count as having one (ArduPilot may still report its home)
    const int before = controller.missionItemCount(id);
    QVERIFY2(before < 2, qPrintable(QString::number(before)));
    QCOMPARE(before, static_cast<int>(vehicle->missionManager()->missionItems().count()));
    QCOMPARE(controller.missionItemCount(250), 0);
    QCOMPARE(controller.missionItemCount(-1), 0);

    // Home, a takeoff and a waypoint
    QVERIFY(_writeMission(vehicle));
    QCOMPARE(controller.missionItemCount(id), 3);
}

void FleetCommandControllerTest::_testStartMissionSkipsLost()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const linkedLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const linked = _connectVehicle(linkedLink, false);
    QVERIFY(linked);
    MockLink* const lostLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const lost = _connectVehicle(lostLink, false);
    QVERIFY(lost);
    QVERIFY(_writeMission(linked));
    QVERIFY(_writeMission(lost));

    _setCommLost(lostLink, true);
    QTRY_VERIFY_WITH_TIMEOUT(lost->vehicleLinkManager()->communicationLost(), TestTimeout::longMs());
    lostLink->clearReceivedMavCommandCounts();

    // Its confirmation lists the lost vehicle as skipped
    FleetCommandController controller;
    controller.startMissionAll(_ids({linked}));

    QCOMPARE(_state(controller, lost), int(FleetCommandController::VehicleState::Skipped));
    QCOMPARE(_detail(controller, lost), QStringLiteral("comm lost"));
    QCOMPARE(_attempt(controller, lost), 0);
    QTRY_COMPARE_WITH_TIMEOUT(
        _state(controller, linked), int(FleetCommandController::VehicleState::Succeeded),
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kStartMissionStepTimeoutMs);
    QVERIFY(!controller.busy());

    // Nothing reached the lost vehicle once its link is back either
    _setCommLost(lostLink, false);
    lostLink->waitForWorkerIdle();
    QCOMPARE(lostLink->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 0);
    QCOMPARE(lostLink->receivedMavCommandCount(MAV_CMD_MISSION_START), 0);
    QVERIFY(!lost->armed());
}

void FleetCommandControllerTest::_testStartMissionStaggeredSkipsLost()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const linkA = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const a = _connectVehicle(linkA, false);
    QVERIFY(a);
    MockLink* const linkB = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const b = _connectVehicle(linkB, false);
    QVERIFY(b);
    QVERIFY(_writeMission(a));
    QVERIFY(_writeMission(b));
    Vehicle* const first = (a->id() < b->id()) ? a : b;
    Vehicle* const second = (first == a) ? b : a;
    MockLink* const secondLink = (second == a) ? linkA : linkB;

    // Long enough for the link loss to be noticed before the second vehicle's turn
    constexpr int staggerMs = 8000;
    FleetCommandController controller;
    controller.setStaggerIntervalMs(staggerMs);
    controller.startMissionAll(_ids({a, b}));
    QCOMPARE(_state(controller, second), int(FleetCommandController::VehicleState::Pending));
    QCOMPARE(_step(controller, second), int(FleetCommandController::TakeoffStep::None));

    _setCommLost(secondLink, true);
    QTRY_VERIFY_WITH_TIMEOUT(second->vehicleLinkManager()->communicationLost(), staggerMs - 1000);
    QCOMPARE(_step(controller, second), int(FleetCommandController::TakeoffStep::None));
    secondLink->clearReceivedMavCommandCounts();

    QTRY_COMPARE_WITH_TIMEOUT(_state(controller, second), int(FleetCommandController::VehicleState::Skipped),
                              staggerMs + TestTimeout::shortMs());
    QCOMPARE(_detail(controller, second), QStringLiteral("comm lost"));
    QCOMPARE(_step(controller, second), int(FleetCommandController::TakeoffStep::None));
    QCOMPARE(_state(controller, first), int(FleetCommandController::VehicleState::Succeeded));
    QVERIFY(!controller.busy());

    _setCommLost(secondLink, false);
    secondLink->waitForWorkerIdle();
    QCOMPARE(secondLink->receivedMavCommandCount(MAV_CMD_DO_SET_MODE), 0);
    QCOMPARE(secondLink->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 0);
    QVERIFY(!second->armed());
}

void FleetCommandControllerTest::_testStartMissionOnlyConfirmedVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MockLink* const startingLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const starting = _connectVehicle(startingLink, false);
    QVERIFY(starting);
    MockLink* const noMissionLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const noMission = _connectVehicle(noMissionLink, false);
    QVERIFY(noMission);
    MockLink* const lostLink = _startLink(MAV_AUTOPILOT_ARDUPILOTMEGA);
    Vehicle* const lost = _connectVehicle(lostLink, false);
    QVERIFY(lost);
    QVERIFY(_writeMission(starting));
    QVERIFY(_writeMission(lost));

    // The confirmation shows one vehicle starting, one skipped for having no mission and one for its lost link
    _setCommLost(lostLink, true);
    QTRY_VERIFY_WITH_TIMEOUT(lost->vehicleLinkManager()->communicationLost(), TestTimeout::longMs());
    const QVariantList shownStarting = _ids({starting});

    // Before the operator accepts, the skipped ones change: one gets its mission, the other its link back
    QVERIFY(_writeMission(noMission));
    _setCommLost(lostLink, false);
    QTRY_VERIFY_WITH_TIMEOUT(!lost->vehicleLinkManager()->communicationLost(), TestTimeout::longMs());
    noMissionLink->clearReceivedMavCommandCounts();
    lostLink->clearReceivedMavCommandCounts();

    FleetCommandController controller;
    controller.startMissionAll(shownStarting);
    for (const Vehicle* const skipped : {noMission, lost}) {
        QCOMPARE(_state(controller, skipped), int(FleetCommandController::VehicleState::Skipped));
        QCOMPARE(_detail(controller, skipped), QStringLiteral("not confirmed"));
        QCOMPARE(_attempt(controller, skipped), 0);
    }
    QTRY_COMPARE_WITH_TIMEOUT(
        _state(controller, starting), int(FleetCommandController::VehicleState::Succeeded),
        2 * FleetCommandController::kTakeoffStepTimeoutMs + FleetCommandController::kStartMissionStepTimeoutMs);
    QVERIFY(starting->armed());
    QVERIFY(!controller.busy());

    for (MockLink* const link : {noMissionLink, lostLink}) {
        link->waitForWorkerIdle();
        QCOMPARE(link->receivedMavCommandCount(MAV_CMD_COMPONENT_ARM_DISARM), 0);
        QCOMPARE(link->receivedMavCommandCount(MAV_CMD_MISSION_START), 0);
    }
    QVERIFY(!noMission->armed());
    QVERIFY(!lost->armed());
}

UT_REGISTER_TEST(FleetCommandControllerTest, TestLabel::Integration, TestLabel::Vehicle)
