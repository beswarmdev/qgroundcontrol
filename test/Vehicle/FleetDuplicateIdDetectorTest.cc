#include "FleetDuplicateIdDetectorTest.h"

#include <QtTest/QSignalSpy>

#include "FleetDuplicateIdDetector.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "Vehicle.h"

void FleetDuplicateIdDetectorTest::_testCounterOneVehicle()
{
    FleetDuplicateIdDetector::HeartbeatCounter counter;
    for (int i = 0; i < 30; i++) {
        QVERIFY(!counter.add(static_cast<quint8>(i), i * 1000));
    }
}

void FleetDuplicateIdDetectorTest::_testCounterTwoVehicles()
{
    FleetDuplicateIdDetector::HeartbeatCounter counter;
    bool detected = false;
    qint64 detectedAt = 0;
    for (int i = 0; i < 20 && !detected; i++) {
        const quint8 sequence = static_cast<quint8>((i % 2 == 0) ? (10 + i / 2) : (200 + i / 2));
        detected = counter.add(sequence, i * 500);
        detectedAt = i * 500;
    }

    QVERIFY(detected);
    QVERIFY(detectedAt < FleetDuplicateIdDetector::kWindowMs);
}

void FleetDuplicateIdDetectorTest::_testCounterRepeatedPackets()
{
    FleetDuplicateIdDetector::HeartbeatCounter counter;
    for (int i = 0; i < 30; i++) {
        QVERIFY(!counter.add(static_cast<quint8>(i), i * 1000));
        QVERIFY(!counter.add(static_cast<quint8>(i), i * 1000));
    }
}

void FleetDuplicateIdDetectorTest::_testCounterIgnoresFastSources()
{
    // MockLink and some companion software send the heartbeat at 10 Hz: far more than one autopilot at 1 Hz
    FleetDuplicateIdDetector::HeartbeatCounter counter;
    for (int i = 0; i < 100; i++) {
        QVERIFY(!counter.add(static_cast<quint8>(i * 7), i * 100));
    }
}

void FleetDuplicateIdDetectorTest::_testCounterIgnoresStalledStream()
{
    // A 10 Hz source whose link or event loop stalls twice: bursts and long silences, 17 of them in 5 s
    static constexpr int kGapsMs[] = {110, 108, 109, 111, 108, 1642, 319, 1, 0, 27, 347, 2, 1, 421, 0, 1, 1, 1629};
    FleetDuplicateIdDetector::HeartbeatCounter counter;
    qint64 now = 0;
    quint8 sequence = 0;
    QVERIFY(!counter.add(sequence++, now));
    for (const int gap : kGapsMs) {
        now += gap;
        QVERIFY(!counter.add(sequence++, now));
    }
}

void FleetDuplicateIdDetectorTest::_testSameIdAcrossLinks()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_QUADROTOR,
                                             MockConfiguration::OptionNone, 0, 0x1111);
    QVERIFY(vehicle);
    FleetDuplicateIdDetector* const detector = MultiVehicleManager::instance()->duplicateDetector();
    QVERIFY(detector);
    QVERIFY(!detector->isDuplicate(vehicle->id()));

    expectAppMessage(QRegularExpression(QStringLiteral("Two vehicles are using MAV_SYSID %1\\.").arg(vehicle->id())));
    QVERIFY(_connectExtraLink(vehicle->id(), 0x2222));

    QTRY_VERIFY_WITH_TIMEOUT(detector->isDuplicate(vehicle->id()), TestTimeout::longMs());
    QCOMPARE(detector->duplicateIds(), QList<int>{static_cast<int>(vehicle->id())});
    verifyExpectedLogMessage();
}

void FleetDuplicateIdDetectorTest::_testRedundantLinkIsNotDuplicate()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_QUADROTOR,
                                             MockConfiguration::OptionNone, 0, 0x1111);
    QVERIFY(vehicle);
    FleetDuplicateIdDetector* const detector = MultiVehicleManager::instance()->duplicateDetector();
    QVERIFY(detector);

    QSignalSpy spy(detector, &FleetDuplicateIdDetector::duplicateIdsChanged);
    MockLink* const extraLink = _connectExtraLink(vehicle->id(), 0x1111);
    QVERIFY(extraLink);

    QVERIFY(!spy.wait(10000));
    QVERIFY(!detector->isDuplicate(vehicle->id()));
}

UT_REGISTER_TEST(FleetDuplicateIdDetectorTest, TestLabel::Integration, TestLabel::Vehicle)
