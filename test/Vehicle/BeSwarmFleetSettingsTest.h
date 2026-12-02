#pragma once

#include <QtCore/QVariantMap>

#include "UnitTest.h"

/// BeSwarmFleetSettings: defaults, persistence in the "BeSwarmFleet" QSettings group and the colour rules
class BeSwarmFleetSettingsTest : public UnitTest
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testDefaults();
    void _testColorsPersist();
    void _testSbcLogUrl();
    void _testGroupsAndRtlOriginals();
    void _testSettingsPersist();
    void _testProximityDefaults();
    void _testProximityRadiusClamped();
    void _testCommLostGrace();
    void _testMissionOffsets();

private:
    static void _clearGroup();

    QVariantMap _savedGroup;
};
