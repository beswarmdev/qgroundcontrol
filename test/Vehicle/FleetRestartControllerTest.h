#pragma once

#include "FleetTestBase.h"

/// FleetRestartController against MockLink vehicles: it forgets every vehicle and reconnects the static links
class FleetRestartControllerTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void _testRestartClearsEverything();
    void _testRestartReconnectsStaticLink();
    void _testRestartForgetsDuplicateIdsAndGeo();
    void _testSecondCallIgnoredWhileRestarting();
};
