#include "VehicleAudioMuteTest.h"

#include <QtTest/QSignalSpy>

#include "MultiVehicleManager.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

bool VehicleAudioMuteTest::_spokeAbout(const Vehicle* vehicle, const QString& fragment)
{
    const QStringList texts = vehicle->spokenTextsForTest();
    return std::any_of(texts.cbegin(), texts.cend(),
                       [&fragment](const QString& text) { return text.contains(fragment); });
}

void VehicleAudioMuteTest::_testMuteIsPerVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v1 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v1);
    Vehicle* const v2 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v2);

    QSignalSpy spy(v1, &Vehicle::audioMutedChanged);
    v1->setAudioMuted(true);
    QVERIFY(v1->audioMuted());
    QVERIFY(!v2->audioMuted());
    QCOMPARE(spy.count(), 1);
    QVERIFY(MultiVehicleManager::instance()->vehicleAudioMuted(v1->id()));

    v1->setAudioMuted(true);
    QCOMPARE(spy.count(), 1);
}

void VehicleAudioMuteTest::_testMutedVehicleIsSilent()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v1 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v1);
    Vehicle* const v2 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v2);

    v1->setAudioMuted(true);
    const qsizetype n1 = v1->spokenTextsForTest().size();

    v1->setFlightMode(v1->rtlFlightMode());
    v2->setFlightMode(v2->rtlFlightMode());

    QTRY_VERIFY_WITH_TIMEOUT(_spokeAbout(v2, QStringLiteral("flight mode")), TestTimeout::longMs());
    QTRY_COMPARE_WITH_TIMEOUT(v1->flightMode(), v1->rtlFlightMode(), TestTimeout::longMs());
    QCOMPARE(v1->spokenTextsForTest().size(), n1);
}

void VehicleAudioMuteTest::_testMutedVehicleLinkLossIsSilent()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v1 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v1);
    Vehicle* const v2 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v2);

    v1->setAudioMuted(true);

    _setCommLost(v1, true);
    _setCommLost(v2, true);
    QTRY_VERIFY_WITH_TIMEOUT(
        v1->vehicleLinkManager()->communicationLost() && v2->vehicleLinkManager()->communicationLost(),
        TestTimeout::longMs());

    QVERIFY(_spokeAbout(v2, QStringLiteral("communication lost")));
    QVERIFY(!_spokeAbout(v1, QStringLiteral("communication lost")));
}

void VehicleAudioMuteTest::_testMuteAllAndClear()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const v1 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v1);
    Vehicle* const v2 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v2);

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    manager->setAllVehiclesAudioMuted(true);
    QVERIFY(v1->audioMuted());
    QVERIFY(v2->audioMuted());
    manager->setAllVehiclesAudioMuted(false);
    QVERIFY(!v1->audioMuted());
    QVERIFY(!v2->audioMuted());

    v1->setAudioMuted(true);
    QSignalSpy spy(v1, &Vehicle::audioMutedChanged);
    manager->clearVehicleAudioMutes();
    QVERIFY(!v1->audioMuted());
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.first().first().toBool(), false);
}

void VehicleAudioMuteTest::_testMuteKeptForIdAndNotForNewVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    manager->setVehicleAudioMuted(250, true);
    QVERIFY(manager->vehicleAudioMuted(250));
    manager->setVehicleAudioMuted(250, false);
    QVERIFY(!manager->vehicleAudioMuted(250));

    Vehicle* const v1 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v1);
    manager->setAllVehiclesAudioMuted(true);
    Vehicle* const v2 = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(v2);
    QVERIFY(v1->audioMuted());
    QVERIFY(!v2->audioMuted());
}

UT_REGISTER_TEST(VehicleAudioMuteTest, TestLabel::Integration, TestLabel::Vehicle)
