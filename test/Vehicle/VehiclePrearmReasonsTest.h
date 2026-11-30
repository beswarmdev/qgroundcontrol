#pragma once

#include "FleetTestBase.h"

/// Pre-arm failure reasons collected from status texts, and the fleet firmware label and support
class VehiclePrearmReasonsTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void _testCollectsReasonsWithoutPrefix();
    void _testReasonsExpire();
    void _testReasonsClearedWhenArmed();
    void _testRunPrearmChecksAsksTheVehicle();
    void _testFleetFirmwareSupport();
};
