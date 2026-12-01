#include "FleetRestartControllerTest.h"

#include <QtCore/QRegularExpression>
#include <QtCore/QScopeGuard>
#include <QtTest/QSignalSpy>

#include "FleetDuplicateIdDetector.h"
#include "FleetGeoController.h"
#include "FleetMessageFilterModel.h"
#include "FleetMessageModel.h"
#include "FleetRestartController.h"
#include "LinkManager.h"
#include "MockConfiguration.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

namespace {

const QRegularExpression& forgottenMessage()
{
    static const QRegularExpression pattern(
        QStringLiteral("All vehicles forgotten\\. Vehicles that are still transmitting will show up again by "
                       "themselves\\."));
    return pattern;
}

}  // namespace

void FleetRestartControllerTest::_testRestartClearsEverything()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v1 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v1);
    Vehicle* const v2 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v2);
    const quint32 v1Id = v1->id();

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    v1->setAudioMuted(true);
    manager->fleetMessages()->appendForTest(v1Id, 6, QStringLiteral("x"));
    FleetMessageFilterModel filter;
    filter.setVehicleShown(int(v2->id()), false);

    FleetRestartController controller;
    QSignalSpy started(&controller, &FleetRestartController::restartStarted);
    QSignalSpy finished(&controller, &FleetRestartController::restartFinished);
    expectAppMessage(forgottenMessage());
    controller.restartAll();
    QVERIFY(controller.restarting());
    QCOMPARE(started.count(), 1);

    QTRY_VERIFY_WITH_TIMEOUT(!controller.restarting(),
                             FleetRestartController::kVehicleRemovalTimeoutMs + TestTimeout::longMs());
    QCOMPARE(finished.count(), 1);
    QCOMPARE(finished[0][0].toInt(), 0);
    QCOMPARE(manager->vehicles()->count(), 0);
    QVERIFY(!manager->vehicleAudioMuted(v1Id));
    QCOMPARE(manager->fleetMessages()->count(), 0);
    QVERIFY(filter.hiddenVehicleIds().isEmpty());
    QVERIFY(!LinkManager::instance()->connectionsSuspended());
    verifyExpectedLogMessage();
}

void FleetRestartControllerTest::_testRestartReconnectsStaticLink()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    auto* const mock = new MockConfiguration(QStringLiteral("Fleet restart test"));
    mock->setFirmwareType(MAV_AUTOPILOT_ARDUPILOTMEGA);
    mock->setVehicleType(MAV_TYPE_QUADROTOR);
    SharedLinkConfigurationPtr config = LinkManager::instance()->addConfiguration(mock);

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    const auto cleanup = qScopeGuard([&config, manager]() {
        if (config->link()) {
            config->link()->disconnect();
        }
        (void) QTest::qWaitFor([manager] { return manager->vehicles()->count() == 0; }, TestTimeout::longMs());
        LinkManager::instance()->removeConfiguration(config.get());
    });

    QVERIFY(LinkManager::instance()->createConnectedLink(config));
    QTRY_VERIFY_WITH_TIMEOUT(
        (manager->vehicles()->count() == 1) && manager->vehicles()->value<Vehicle*>(0)->isInitialConnectComplete(),
        TestTimeout::longMs());

    QSignalSpy added(manager, &MultiVehicleManager::vehicleAdded);
    FleetRestartController controller;
    QSignalSpy finished(&controller, &FleetRestartController::restartFinished);
    expectAppMessage(forgottenMessage());
    controller.restartAll();

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1,
                              FleetRestartController::kVehicleRemovalTimeoutMs + TestTimeout::longMs());
    QCOMPARE(finished[0][0].toInt(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(added.count(), 1, TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(manager->vehicles()->count(), 1, TestTimeout::longMs());
    verifyExpectedLogMessage();
}

void FleetRestartControllerTest::_testRestartForgetsDuplicateIdsAndGeo()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_QUADROTOR,
                                             MockConfiguration::OptionNone, 0, 0x1111);
    QVERIFY(vehicle);
    FleetDuplicateIdDetector* const detector = MultiVehicleManager::instance()->duplicateDetector();
    QVERIFY(detector);
    expectAppMessage(QRegularExpression(QStringLiteral("Two vehicles are using MAV_SYSID %1\\.").arg(vehicle->id())));
    QVERIFY(_connectExtraLink(vehicle->id(), 0x2222));
    QTRY_VERIFY_WITH_TIMEOUT(detector->isDuplicate(vehicle->id()), TestTimeout::longMs());
    verifyExpectedLogMessage();

    FleetRestartController controller;
    QSignalSpy finished(&controller, &FleetRestartController::restartFinished);
    expectAppMessage(forgottenMessage());
    controller.restartAll();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1,
                              FleetRestartController::kVehicleRemovalTimeoutMs + TestTimeout::longMs());
    QVERIFY(detector->duplicateIds().isEmpty());
    QCOMPARE(FleetGeoController::fenceSentState(static_cast<int>(vehicle->id())), -1);
    verifyExpectedLogMessage();
}

void FleetRestartControllerTest::_testSecondCallIgnoredWhileRestarting()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v1 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v1);

    FleetRestartController controller;
    QSignalSpy started(&controller, &FleetRestartController::restartStarted);
    QSignalSpy finished(&controller, &FleetRestartController::restartFinished);
    expectAppMessage(forgottenMessage());
    controller.restartAll();
    controller.restartAll();
    QCOMPARE(started.count(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1,
                              FleetRestartController::kVehicleRemovalTimeoutMs + TestTimeout::longMs());
    verifyExpectedLogMessage();
}

UT_REGISTER_TEST(FleetRestartControllerTest, TestLabel::Integration, TestLabel::Vehicle)
