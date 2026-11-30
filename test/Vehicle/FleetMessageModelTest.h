#pragma once

#include "FleetTestBase.h"

/// FleetMessageModel and FleetMessageFilterModel against MockLink vehicles that send status texts
class FleetMessageModelTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void _testCollectsNewestFirst();
    void _testVehicleSummaries();
    void _testFilterByVehicle();
    void _testFilterBySeverityAndText();
    void _testFilterByTextUsesPlainText();
    void _testClearAllClearsVehicles();
    void _testClearVehicleClearsOnlyThatVehicle();
    void _testResetKeepsVehicleListsAndShowsAll();
    void _testHtmlIsEscaped();
    void _testKeepsMessagesOfRemovedVehicle();
    void _testCapsAtMaxMessages();

private:
    bool _connectTwoVehicles(Vehicle*& first, Vehicle*& second);
    void _send(Vehicle* vehicle, MAV_SEVERITY severity, const QString& text);
};
