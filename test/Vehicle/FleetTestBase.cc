#include "FleetTestBase.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QRegularExpression>

#include "BeSwarmFleetSettings.h"
#include "FleetMessageModel.h"
#include "LinkManager.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

void FleetTestBase::init()
{
    UnitTest::init();

    // The ArduPilot MockLink rejects the gimbal probe that follows the initial connect, and its retries give up
    // at a time that depends on how fast the test runs
    ignoreLogMessage("Vehicle.MavCommandQueue", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Giving up sending command after max retries: "
                                                       "MAV_CMD_REQUEST_MESSAGE message: GIMBAL_MANAGER_INFORMATION")));

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    manager->init();
    manager->clearVehicleAudioMutes();
    manager->fleetMessages()->reset();

    // The default SBC log address is on the fleet network (100 + MAV_SYSID): tests only reach the servers they set
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    _savedSbcLogUrlTemplate = settings->sbcLogUrlTemplate();
    settings->setSbcLogUrlTemplate(QString());
}

void FleetTestBase::cleanup()
{
    dumpFailureContextIfTestFailed(QStringLiteral("before FleetTestBase teardown"));
    _disconnectLinks();

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    manager->clearVehicleAudioMutes();
    manager->fleetMessages()->reset();
    BeSwarmFleetSettings::instance()->setSbcLogUrlTemplate(_savedSbcLogUrlTemplate);
    UnitTest::cleanup();
}

MockLink* FleetTestBase::_startArduCopterLink(quint32 systemId, quint64 boardUid)
{
    MockConfiguration* const config = new MockConfiguration(QStringLiteral("APM ArduCopter MockLink"));
    config->setFirmwareType(MAV_AUTOPILOT_ARDUPILOTMEGA);
    config->setVehicleType(MAV_TYPE_QUADROTOR);
    config->setSystemId(systemId);
    config->setBoardUid(boardUid);
    return MockLink::startMockLink(config);
}

void FleetTestBase::_registerLink(MockLink* link)
{
    _links.append(link);
    _sharedLinks.append(LinkManager::instance()->sharedLinkInterfacePointerForLink(link));
}

MockLink* FleetTestBase::_connectExtraLink(quint32 systemId, quint64 boardUid)
{
    MockLink* const link = _startArduCopterLink(systemId, boardUid);
    if (link) {
        _registerLink(link);
    }
    return link;
}

Vehicle* FleetTestBase::_connectVehicle(MAV_AUTOPILOT autopilot, bool arm, MAV_TYPE vehicleType,
                                        MockConfiguration::Options options, quint32 systemId, quint64 boardUid)
{
    MockLink* link = nullptr;
    switch (autopilot) {
        case MAV_AUTOPILOT_PX4:
            link = MockLink::startPX4MockLink();
            break;
        case MAV_AUTOPILOT_ARDUPILOTMEGA:
            if (vehicleType == MAV_TYPE_QUADROTOR) {
                link = (systemId || boardUid) ? _startArduCopterLink(systemId, boardUid)
                                              : MockLink::startAPMArduCopterMockLink(options);
            } else if (vehicleType == MAV_TYPE_FIXED_WING) {
                link = MockLink::startAPMArduPlaneMockLink(options);
            }
            break;
        default:
            break;
    }

    if (!link) {
        return nullptr;
    }

    MultiVehicleManager* const manager = MultiVehicleManager::instance();

    // Every vehicle after the first announces itself with an app message.
    const bool additionalVehicle = manager->vehicles()->count() > 0;
    if (additionalVehicle) {
        expectAppMessage(QRegularExpression(QStringLiteral("Connected to Vehicle [0-9]+")));
    }

    _registerLink(link);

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

Vehicle* FleetTestBase::_connectVehicleWithSbc(bool arm)
{
    return _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, arm, MAV_TYPE_QUADROTOR,
                           MockConfiguration::OptionCompanionParams);
}

MockLink* FleetTestBase::_link(const Vehicle* vehicle) const
{
    if (!vehicle) {
        return nullptr;
    }

    for (const QPointer<MockLink>& link : _links) {
        if (link && (link->vehicleId() == vehicle->id())) {
            return link;
        }
    }

    return nullptr;
}

void FleetTestBase::_setCommLost(const Vehicle* vehicle, bool lost)
{
    MockLink* const link = _link(vehicle);
    if (!link) {
        return;
    }

    link->setCommLost(lost);
    if (lost) {
        // Deliver what the worker sent before the flag took effect, so no heartbeat arrives after this returns
        link->waitForWorkerIdle();
        QCoreApplication::sendPostedEvents();
    }
}

void FleetTestBase::_disconnectLinks()
{
    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    QList<QPointer<Vehicle>> vehicles;
    for (int i = 0; i < manager->vehicles()->count(); i++) {
        vehicles.append(manager->vehicles()->value<Vehicle*>(i));
    }

    for (const QPointer<MockLink>& link : std::as_const(_links)) {
        if (link) {
            link->disconnect();
        }
    }
    _links.clear();

    // QSignalSpy::wait returns immediately once the test has failed, so poll
    const bool vehiclesRemoved =
        QTest::qWaitFor([manager] { return manager->vehicles()->count() == 0; }, TestTimeout::longMs());
    _sharedLinks.clear();

    // A removed vehicle is deleted a little later; one that outlives the last test would be destroyed after the
    // application, which a vehicle holding a fence cannot survive
    const bool vehiclesDeleted = QTest::qWaitFor(
        [&vehicles] {
            return std::all_of(vehicles.cbegin(), vehicles.cend(),
                               [](const QPointer<Vehicle>& v) { return v.isNull(); });
        },
        TestTimeout::longMs());
    UnitTest::settleEventLoopForCleanup();
    QVERIFY2(vehiclesRemoved, "Timeout waiting for the vehicles to disconnect");
    QVERIFY2(vehiclesDeleted, "Timeout waiting for the vehicles to be deleted");
}
