#include "BeSwarmFleetSettingsTest.h"

#include <cmath>

#include <QtCore/QRegularExpression>
#include <QtCore/QSettings>
#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"

namespace {

const QString kGroup = QStringLiteral("BeSwarmFleet");

}  // namespace

void BeSwarmFleetSettingsTest::init()
{
    UnitTest::init();

    QSettings settings;
    settings.beginGroup(kGroup);
    _savedGroup.clear();
    const QStringList keys = settings.allKeys();
    for (const QString& key : keys) {
        _savedGroup.insert(key, settings.value(key));
    }
    settings.endGroup();
    _clearGroup();
}

void BeSwarmFleetSettingsTest::cleanup()
{
    _clearGroup();

    QSettings settings;
    settings.beginGroup(kGroup);
    for (auto it = _savedGroup.cbegin(); it != _savedGroup.cend(); ++it) {
        settings.setValue(it.key(), it.value());
    }
    settings.endGroup();

    UnitTest::cleanup();
}

void BeSwarmFleetSettingsTest::_clearGroup()
{
    QSettings settings;
    settings.beginGroup(kGroup);
    settings.remove(QString());
    settings.endGroup();
}

void BeSwarmFleetSettingsTest::_testDefaults()
{
    BeSwarmFleetSettings settings;

    QVERIFY(settings.autoColors());
    QCOMPARE(settings.target(), QStringLiteral("all"));
    QCOMPARE(settings.returnMode(), QStringLiteral("same"));
    QCOMPARE(settings.layerBaseM(), 20.0);
    QCOMPARE(settings.layerStepM(), 5.0);
    QCOMPARE(settings.staggerIntervalSec(), 3);
    QCOMPARE(settings.rallySpacingM(), 2.0);
    QCOMPARE(settings.rallyLayout(), QStringLiteral("line"));
    QCOMPARE(settings.minSatellites(), 10);
    QCOMPARE(settings.batteryWarnPct(), 80);
    QVERIFY(settings.profileExclusions().contains(QStringLiteral("SYSID_THISMAV")));
    QVERIFY(settings.colorEntries().isEmpty());
}

void BeSwarmFleetSettingsTest::_testColorsPersist()
{
    BeSwarmFleetSettings settings;

    settings.setVehicleColor(3, QColor(QStringLiteral("#ffd24d")));
    const QVariantList entries = settings.colorEntries();
    QCOMPARE(entries.count(), 1);
    QCOMPARE(entries.at(0).toMap().value(QStringLiteral("sysId")).toInt(), 3);
    QCOMPARE(entries.at(0).toMap().value(QStringLiteral("color")).value<QColor>(), QColor(QStringLiteral("#ffd24d")));

    BeSwarmFleetSettings reloaded;
    QCOMPARE(reloaded.vehicleColor(3), QColor(QStringLiteral("#ffd24d")));

    settings.removeVehicleColor(3);
    QCOMPARE(settings.vehicleColor(3), BeSwarmFleetSettings::autoPalette().at(2));
    BeSwarmFleetSettings afterRemove;
    QCOMPARE(afterRemove.vehicleColor(3), BeSwarmFleetSettings::autoPalette().at(2));

    settings.setAutoColors(false);
    QVERIFY(!settings.vehicleColor(3).isValid());
    QCOMPARE(settings.vehicleColor(0), QColor());
    settings.setAutoColors(true);
    QCOMPARE(settings.vehicleColor(0), BeSwarmFleetSettings::autoPalette().at(0));
    QCOMPARE(settings.vehicleColor(13), BeSwarmFleetSettings::autoPalette().at(0));
}

void BeSwarmFleetSettingsTest::_testSbcLogUrl()
{
    BeSwarmFleetSettings settings;

    // The IPs of the fleet are 100 + MAV_SYSID
    QCOMPARE(settings.sbcLogUrl(3, QString()), QStringLiteral("http://192.168.1.103:25000/"));
    QCOMPARE(settings.sbcLogUrl(154, QString()), QStringLiteral("http://192.168.1.254:25000/"));
    QCOMPARE(settings.sbcLogUrl(155, QString()), QString());
    QCOMPARE(settings.sbcLogUrl(0, QString()), QString());

    settings.setSbcLogUrlTemplate(QStringLiteral("http://{hostname}.local:25000/"));
    QCOMPARE(settings.sbcLogUrl(3, QStringLiteral("bsw-pi-03")), QStringLiteral("http://bsw-pi-03.local:25000/"));
    QCOMPARE(settings.sbcLogUrl(3, QString()), QString());
    QCOMPARE(settings.sbcLogUrl(3, QStringLiteral("evil.example/x?")), QString());
    QCOMPARE(settings.sbcLogUrl(3, QStringLiteral("a b")), QString());

    settings.setSbcLogUrlOverride(3, QStringLiteral("http://10.0.0.13:25000/logs/"));
    QCOMPARE(settings.sbcLogUrl(3, QStringLiteral("x")), QStringLiteral("http://10.0.0.13:25000/logs/"));
    QCOMPARE(settings.sbcLogUrlOverride(3), QStringLiteral("http://10.0.0.13:25000/logs/"));
    settings.setSbcLogUrlOverride(3, QString());
    QCOMPARE(settings.sbcLogUrlOverride(3), QString());

    settings.setSbcLogUrlTemplate(QStringLiteral("http://10.0.0.{sysid}:25000/"));
    QCOMPARE(settings.sbcLogUrl(4, QString()), QStringLiteral("http://10.0.0.4:25000/"));
}

void BeSwarmFleetSettingsTest::_testGroupsAndRtlOriginals()
{
    BeSwarmFleetSettings settings;

    settings.setVehicleGroup(2, QStringLiteral("A"));
    QCOMPARE(settings.vehicleGroup(2), QStringLiteral("A"));
    BeSwarmFleetSettings reloaded;
    QCOMPARE(reloaded.vehicleGroup(2), QStringLiteral("A"));
    settings.setVehicleGroup(2, QString());
    QCOMPARE(settings.vehicleGroup(2), QString());
    BeSwarmFleetSettings afterClear;
    QCOMPARE(afterClear.vehicleGroup(2), QString());

    QVERIFY(std::isnan(settings.rtlOriginalAltitude(2)));
    settings.setRtlOriginalAltitude(2, 15.0);
    QCOMPARE(settings.rtlOriginalAltitude(2), 15.0);
    BeSwarmFleetSettings reloadedAltitude;
    QCOMPARE(reloadedAltitude.rtlOriginalAltitude(2), 15.0);
    settings.clearRtlOriginalAltitude(2);
    QVERIFY(std::isnan(settings.rtlOriginalAltitude(2)));
}

void BeSwarmFleetSettingsTest::_testSettingsPersist()
{
    BeSwarmFleetSettings settings;

    settings.setTarget(QStringLiteral("selected"));
    settings.setLayerStepM(7.5);
    settings.setMinSatellites(12);
    settings.setProfileExclusions({QStringLiteral("A*")});
    settings.setCurrentProfile(QStringLiteral("Survey"));

    BeSwarmFleetSettings reloaded;
    QCOMPARE(reloaded.target(), QStringLiteral("selected"));
    QCOMPARE(reloaded.layerStepM(), 7.5);
    QCOMPARE(reloaded.minSatellites(), 12);
    QCOMPARE(reloaded.profileExclusions(), QStringList{QStringLiteral("A*")});
    QCOMPARE(reloaded.currentProfile(), QStringLiteral("Survey"));
}

void BeSwarmFleetSettingsTest::_testProximityDefaults()
{
    BeSwarmFleetSettings settings;

    QVERIFY(settings.proximityAlertEnabled());
    QCOMPARE(settings.proximityRadiusM(), 2.0);

    QSignalSpy spy(&settings, &BeSwarmFleetSettings::proximityChanged);
    QVERIFY(spy.isValid());
    settings.setProximityAlertEnabled(false);
    settings.setProximityRadiusM(3.5);
    QCOMPARE(spy.count(), 2);

    BeSwarmFleetSettings reloaded;
    QVERIFY(!reloaded.proximityAlertEnabled());
    QCOMPARE(reloaded.proximityRadiusM(), 3.5);
}

void BeSwarmFleetSettingsTest::_testProximityRadiusClamped()
{
    BeSwarmFleetSettings settings;

    settings.setProximityRadiusM(0.1);
    QCOMPARE(settings.proximityRadiusM(), BeSwarmFleetSettings::kMinProximityRadiusM);
    settings.setProximityRadiusM(500);
    QCOMPARE(settings.proximityRadiusM(), BeSwarmFleetSettings::kMaxProximityRadiusM);

    // A value stored out of range by hand is limited when it is read back
    QSettings stored;
    stored.beginGroup(kGroup);
    stored.setValue(QStringLiteral("proximityRadiusM"), 0.01);
    stored.endGroup();
    BeSwarmFleetSettings reloaded;
    QCOMPARE(reloaded.proximityRadiusM(), BeSwarmFleetSettings::kMinProximityRadiusM);
}

void BeSwarmFleetSettingsTest::_testCommLostGrace()
{
    BeSwarmFleetSettings settings;
    QCOMPARE(settings.commLostGraceSec(), 60);

    QSignalSpy spy(&settings, &BeSwarmFleetSettings::commLostGraceChanged);
    QVERIFY(spy.isValid());
    settings.setCommLostGraceSec(30);
    settings.setCommLostGraceSec(30);
    QCOMPARE(spy.count(), 1);

    BeSwarmFleetSettings reloaded;
    QCOMPARE(reloaded.commLostGraceSec(), 30);

    // The Fleet settings page states this range
    settings.setCommLostGraceSec(1);
    QCOMPARE(settings.commLostGraceSec(), 10);
    settings.setCommLostGraceSec(100000);
    QCOMPARE(settings.commLostGraceSec(), 600);

    // A value stored out of range by hand is limited when it is read back
    QSettings stored;
    stored.beginGroup(kGroup);
    stored.setValue(QStringLiteral("commLostGraceSec"), 0);
    stored.endGroup();
    BeSwarmFleetSettings fromStored;
    QCOMPARE(fromStored.commLostGraceSec(), 10);
}

void BeSwarmFleetSettingsTest::_testMissionOffsets()
{
    BeSwarmFleetSettings settings;

    QCOMPARE(settings.missionOffsetMode(), QStringLiteral("step"));
    QCOMPARE(settings.missionStepX(), 0.0);
    QCOMPARE(settings.missionStepY(), 0.0);
    QCOMPARE(settings.missionStepZ(), 5.0);
    QCOMPARE(settings.missionOffset(3), (QVariantList{0.0, 0.0, 0.0}));

    QSignalSpy spy(&settings, &BeSwarmFleetSettings::missionOffsetsChanged);
    QVERIFY(spy.isValid());
    settings.setMissionOffsetMode(QStringLiteral("perVehicle"));
    settings.setMissionStepX(3);
    settings.setMissionStepY(-4);
    settings.setMissionStepZ(2.5);
    settings.setMissionOffset(3, 1, -2, 4);
    QCOMPARE(spy.count(), 5);
    QCOMPARE(settings.missionOffset(3), (QVariantList{1.0, -2.0, 4.0}));

    settings.setMissionOffset(4, 5000, -5000, 12);
    QCOMPARE(settings.missionOffset(4), (QVariantList{1000.0, -1000.0, 12.0}));
    settings.setMissionStepX(-2000);
    QCOMPARE(settings.missionStepX(), -BeSwarmFleetSettings::kMaxMissionOffsetM);

    // Only the two known modes are kept
    expectLogMessage("Vehicle.BeSwarmFleetSettings", QtWarningMsg,
                     QRegularExpression(QStringLiteral("unknown mission offset mode: \"sideways\"")));
    settings.setMissionOffsetMode(QStringLiteral("sideways"));
    verifyExpectedLogMessage();
    QCOMPARE(settings.missionOffsetMode(), QStringLiteral("perVehicle"));

    BeSwarmFleetSettings reloaded;
    QCOMPARE(reloaded.missionOffsetMode(), QStringLiteral("perVehicle"));
    QCOMPARE(reloaded.missionStepX(), -1000.0);
    QCOMPARE(reloaded.missionStepY(), -4.0);
    QCOMPARE(reloaded.missionStepZ(), 2.5);
    QCOMPARE(reloaded.missionOffset(3), (QVariantList{1.0, -2.0, 4.0}));
    QCOMPARE(reloaded.missionOffset(4), (QVariantList{1000.0, -1000.0, 12.0}));
    QCOMPARE(reloaded.missionOffset(7), (QVariantList{0.0, 0.0, 0.0}));
}

UT_REGISTER_TEST(BeSwarmFleetSettingsTest, TestLabel::Unit, TestLabel::Vehicle)
