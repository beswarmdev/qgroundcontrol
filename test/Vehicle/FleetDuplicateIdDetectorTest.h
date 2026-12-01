#pragma once

#include "FleetTestBase.h"

/// FleetDuplicateIdDetector: the heartbeat counter and the two ways a repeated MAV_SYSID is found
class FleetDuplicateIdDetectorTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void _testCounterOneVehicle();
    void _testCounterTwoVehicles();
    void _testCounterRepeatedPackets();
    void _testCounterIgnoresFastSources();
    void _testCounterIgnoresStalledStream();
    void _testSameIdAcrossLinks();
    void _testRedundantLinkIsNotDuplicate();
};
