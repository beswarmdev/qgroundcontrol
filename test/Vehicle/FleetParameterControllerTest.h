#pragma once

#include "FleetTestBase.h"

class Fact;

/// FleetParameterController against MockLink ArduCopter vehicles (firmware 4.7.0) and a PX4 and ArduPlane vehicle
class FleetParameterControllerTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;

    void _testParameterNameAliases();
    void _testUnitsMismatchReason();
    void _testResolvesRenamedParameter();
    void _testPrepareListsOtherVehicles();
    void _testApplyToSelectedOnly();
    void _testInvalidValueFails();
    void _testSameValueSucceedsWithoutSending();
    void _testPrepareAllIncludesSourceAndSelectsCompatible();
    void _testApplyCookedTextSetsAll();
    void _testApplyCookedTextRejectsInvalid();
    void _testNoAnswerFails();
    void _testTargetRemovedWhileSending();

private:
    void _ignoreParameterWriteNoise();
    static Fact* _wpSpd(Vehicle* vehicle);
    static double _wpSpdValue(Vehicle* vehicle);
};
