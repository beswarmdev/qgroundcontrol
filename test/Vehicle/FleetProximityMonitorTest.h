#pragma once

#include "FleetTestBase.h"

/// FleetProximityMonitor: 3D distance, alert with hysteresis, the "one of them flies" rule and the spoken warning
class FleetProximityMonitorTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testDistance3D();
    void _testAlertBelowRadius();
    void _testHysteresis();
    void _testNeedsOneFlying();
    void _testIgnoresLostAndNoFix();
    void _testDisabledSetting();
    void _testSpeaksEveryFiveSeconds();
    void _testClosestPairFirst();
    void _testFromVehicles();

private:
    bool _savedEnabled = true;
    double _savedRadius = 0;
};
