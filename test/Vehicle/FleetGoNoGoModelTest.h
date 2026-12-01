#pragma once

#include "FleetTestBase.h"

/// FleetGoNoGoModel against MockLink ArduCopter vehicles
class FleetGoNoGoModelTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testOneRowPerVehicle();
    void _testNotReadyIsNoGo();
    void _testCommLostIsNoGoWithUnknowns();
    void _testArmedIsInFlight();
    void _testThresholdsComeFromSettings();
    void _testSbcAndFirmware();
    void _testDuplicateIdIsNoGo();
    void _testRefreshesOnlyWhileActive();

private:
    int _savedMinSatellites = 0;
};
