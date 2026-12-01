#pragma once

#include "FleetTestBase.h"

/// VehicleSbc against MockLink ArduCopter vehicles that simulate the onboard SBC (component 191)
class VehicleSbcTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testStateFollowsHeartbeat();
    void _testLostAndBack();
    void _testNoSbc();
    void _testStatusAndInfo();
    void _testLastMessage();
    void _testCommandsGoToTheSbc();

private:
    QString _savedLogUrlTemplate;
};
