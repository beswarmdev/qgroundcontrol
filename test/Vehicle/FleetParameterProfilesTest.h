#pragma once

#include <QtCore/QTemporaryDir>

#include "FleetTestBase.h"

class Fact;

/// FleetParameterProfiles, FleetProfileApplyController and the profile mode of FleetParameterCompareModel
class FleetParameterProfilesTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testCreateFromVehicleSkipsExclusions();
    void _testImportAndExportParams();
    void _testDifferenceCount();
    void _testApplyProfile();
    void _testCompareWithProfile();
    void _testImportedOldNamesAreNotApplied();
    void _testProfileIsReadOnce();

private:
    static Fact* _parameter(Vehicle* vehicle, const QString& name);
    static void _setAndConfirm(Vehicle* vehicle, const QString& name, double value);

    QTemporaryDir _directory;
};
