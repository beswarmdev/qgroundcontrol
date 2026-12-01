#pragma once

#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtCore/QString>

#include "LinkInterface.h"
#include "MAVLinkLib.h"
#include "MockConfiguration.h"
#include "UnitTest.h"

class MockLink;
class Vehicle;

/// UnitTest base for the fleet tests: connects MockLink vehicles and disconnects all of them in cleanup()
class FleetTestBase : public UnitTest
{
    Q_OBJECT

protected slots:
    void init() override;
    void cleanup() override;

protected:
    /// PX4 → startPX4MockLink; ArduPilot + MAV_TYPE_QUADROTOR → startAPMArduCopterMockLink;
    /// ArduPilot + MAV_TYPE_FIXED_WING → startAPMArduPlaneMockLink; anything else → nullptr
    Vehicle* _connectVehicle(MAV_AUTOPILOT autopilot, bool arm = false, MAV_TYPE vehicleType = MAV_TYPE_QUADROTOR,
                             MockConfiguration::Options options = MockConfiguration::OptionNone, quint32 systemId = 0,
                             quint64 boardUid = 0);
    /// ArduCopter whose MockLink also simulates the onboard SBC (component 191)
    Vehicle* _connectVehicleWithSbc(bool arm = false);
    /// A second ArduCopter MockLink that does not wait for a vehicle: with a system id of an existing vehicle it
    /// becomes another link of that vehicle. Disconnected in cleanup().
    MockLink* _connectExtraLink(quint32 systemId, quint64 boardUid);
    MockLink* _link(const Vehicle* vehicle) const;
    void _setCommLost(const Vehicle* vehicle, bool lost);
    void _disconnectLinks();

private:
    static MockLink* _startArduCopterLink(quint32 systemId, quint64 boardUid);
    void _registerLink(MockLink* link);

    QList<QPointer<MockLink>> _links;
    /// A reboot makes the vehicle close its link from inside MockLink's own ack, so the link must outlive that call
    QList<SharedLinkInterfacePtr> _sharedLinks;
    QString _savedSbcLogUrlTemplate;
};
