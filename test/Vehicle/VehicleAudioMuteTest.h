#pragma once

#include "FleetTestBase.h"

/// Per-vehicle speech mute: the mute is kept per vehicle id and silences everything Vehicle says
class VehicleAudioMuteTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void _testMuteIsPerVehicle();
    void _testMutedVehicleIsSilent();
    void _testMutedVehicleLinkLossIsSilent();
    void _testMuteAllAndClear();
    void _testMuteKeptForIdAndNotForNewVehicles();

private:
    static bool _spokeAbout(const Vehicle* vehicle, const QString& fragment);
};
