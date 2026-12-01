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
    void _testModeSegments();
    void _testEventsAndTotals();
    void _testIncompleteOnShutdown();
    void _testCsv();
    void _testRecorderSavesFile();

private:
    double _savedRadius = 0;
};
