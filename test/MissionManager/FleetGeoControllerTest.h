#pragma once

#include "FleetTestBase.h"

/// FleetGeoController: spaced rally slots, and the fence and rally points sent to MockLink ArduCopter vehicles
class FleetGeoControllerTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;

    void _testLineSlots();
    void _testGridSlots();
    void _testSendsFenceAndOneRallyPerVehicle();
    void _testNoCentreDoesNothing();
    void _testArmedVehicleIsSkipped();
    void _testPlanWithoutFenceLeavesTheFences();
};
