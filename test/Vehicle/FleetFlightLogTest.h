#pragma once

#include "FleetTestBase.h"

/// FleetFlightLog (fed with made-up times) and the FleetFlightRecorder that saves one JSON file per fleet flight
class FleetFlightLogTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testFlightBoundaries();
    void _testVehicleStats();
    void _testEnded();
    void _testLostVehicleStops();
    void _testCommLostGraceEndsAtLoss();
    void _testCommRegainedWithinGrace();
    void _testCommLostGraceFollowsSetting();
    void _testModeSegments();
    void _testEventsAndTotals();
    void _testIncompleteOnShutdown();
    void _testCsv();
    void _testClosestApproachWithoutAlert();
    void _testClosestApproachDuringAlert();
    void _testRecorderSavesFile();
    void _testRecorderClosestFromAlert();
    void _testRecorderClosestOnlyWhileFlying();
    void _testRecorderKeepsFlightWhileLinkLost();
    /// Last: the recorder stops recording for good, as when the program closes
    void _testSaveIncompleteStopsRecording();

private:
    double _savedRadius = 0;
    int _savedCommLostGraceSec = 0;
};
