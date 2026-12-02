#pragma once

#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtCore/QVariant>

#include "LinkInterface.h"
#include "MAVLinkLib.h"
#include "UnitTest.h"

class FleetCommandController;
class MockLink;
class Vehicle;

/// Drives FleetCommandController against several MockLink vehicles that the test connects and disconnects itself.
class FleetCommandControllerTest : public UnitTest
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testCommandAllSucceeds_data();
    void _testCommandAllSucceeds();
    void _testDisarmedVehicleSkipped();
    void _testUnsupportedVehicle();
    void _testRetriesThenFails();
    void _testSucceedsWhenLinkReturns();
    void _testLandOverridesRtl();
    void _testVehicleRemovedWhileRetrying();
    void _testCancelStopsResending();
    void _testSendsEveryAttemptAfterConfirmation();
    void _testReassertsTargetMode();
    void _testSettingsSnapshotPerCommand();
    void _testIntervalFromSettings();
    void _testTakeoffAll_data();
    void _testTakeoffAll();
    void _testTakeoffSkipsAirborneAndUnsupported();
    void _testTakeoffStepTimeoutFails();
    void _testLandCancelsTakeoff();
    void _testLandReachesVehicleBeingArmed();
    void _testRebootAllIncludingArmed();
    void _testRebootFailsWithoutAck();
    void _testForceArmChosenVehicles();
    void _testForceArmWithoutChosenVehicleDoesNothing();
    void _testForceArmFailsWhenNotArmed();
    void _testLandReachesVehicleBeingForceArmed();
    void _testTargetLimitsTheCommand();
    void _testRestrictedEmptyTargetSendsNothing();
    void _testStaggeredTakeoff();
    void _testRtlIsNeverStaggered();
    void _testHoldAll();
    void _testHoldSkipsGround();
    void _testHoldLostVehicle();
    void _testHoldReachesVehicleStartingMission();
    void _testHoldStopsStaggeredStartMission();
    void _testSetModeAll();
    void _testSetModeSkipsSameMode();
    void _testCommonFlightModes();
    void _testStartMissionSkipsNoMission();
    void _testStartMissionFromGround();
    void _testStartMissionStaggered();
    void _testMissionItemCount();
    void _testStartMissionSkipsLost();
    void _testStartMissionStaggeredSkipsLost();
    void _testStartMissionOnlyConfirmedVehicles();

private:
    MockLink* _startLink(MAV_AUTOPILOT autopilot);
    Vehicle* _connectVehicle(MockLink* link, bool arm);
    /// Takes the vehicles off with a Takeoff of their own and waits until all of them are underway
    bool _takeOff(const QList<Vehicle*>& vehicles);
    /// Writes home, a takeoff and a waypoint to the vehicle
    bool _writeMission(Vehicle* vehicle);
    void _setCommLost(MockLink* link, bool lost);
    void _setAttempts(int attempts);
    void _setInterval(int seconds);
    void _ignoreUnansweredCommandNoise();
    void _ignoreUnansweredForceArmNoise();
    void _ignorePressureSensorNoise();
    void _disconnectLinks();

    static int _intervalMs();
    /// The ids of the vehicles, as the confirmation passes them
    static QVariantList _ids(const QList<Vehicle*>& vehicles);
    static int _state(const FleetCommandController& controller, const Vehicle* vehicle);
    static int _attempt(const FleetCommandController& controller, const Vehicle* vehicle);
    static int _maxAttempts(const FleetCommandController& controller, const Vehicle* vehicle);
    static int _step(const FleetCommandController& controller, const Vehicle* vehicle);
    static bool _confirmed(const FleetCommandController& controller, const Vehicle* vehicle);
    static QString _detail(const FleetCommandController& controller, const Vehicle* vehicle);
    static QVariantMap _entry(const FleetCommandController& controller, const Vehicle* vehicle);

    QList<QPointer<MockLink>> _links;
    /// A reboot makes the vehicle close its link from inside MockLink's own ack, so the link must outlive that call
    QList<SharedLinkInterfacePtr> _sharedLinks;
    QVariant _savedAttempts;
    QVariant _savedInterval;
};
