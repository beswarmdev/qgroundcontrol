#pragma once

#include "FleetTestBase.h"

class Fact;

/// FleetRtlLayers against MockLink ArduCopter vehicles (RTL_ALT_M in metres)
class FleetRtlLayersTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testEnableWritesLayersAndKeepsOriginals();
    void _testDisableRestores();
    void _testNewVehicleGetsNextLayer();
    void _testRestoreAfterRestartOfTheApp();

private:
    static Fact* _rtlAltitude(Vehicle* vehicle);
    static void _setAndConfirm(Vehicle* vehicle, double value);
};
