#include "FleetProximityMonitorTest.h"

#include <QtPositioning/QGeoCoordinate>
#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"
#include "FleetProximityMonitor.h"
#include "Vehicle.h"

namespace {

const QGeoCoordinate kProximityBase(47.3977, 8.5456);
constexpr double kProximityBaseAmsl = 500.0;

/// A vehicle `northM` metres north of the base point, `upM` metres above it
FleetProximityMonitor::Sample proximitySample(int vehicleId, double northM, double upM = 0, bool underway = true,
                                              bool commLost = false)
{
    FleetProximityMonitor::Sample sample;
    sample.vehicleId = vehicleId;
    sample.coordinate = kProximityBase.atDistanceAndAzimuth(northM, 0);
    sample.altitudeAmsl = kProximityBaseAmsl + upM;
    sample.underway = underway;
    sample.commLost = commLost;
    return sample;
}

QVariantMap proximityPair(const FleetProximityMonitor& monitor, int index)
{
    return monitor.alertPairs().value(index).toMap();
}

}  // namespace

void FleetProximityMonitorTest::init()
{
    FleetTestBase::init();

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    _savedEnabled = settings->proximityAlertEnabled();
    _savedRadius = settings->proximityRadiusM();
    settings->setProximityAlertEnabled(true);
    settings->setProximityRadiusM(2.0);
}

void FleetProximityMonitorTest::cleanup()
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setProximityAlertEnabled(_savedEnabled);
    settings->setProximityRadiusM(_savedRadius);

    FleetTestBase::cleanup();
}

void FleetProximityMonitorTest::_testDistance3D()
{
    QVERIFY(qAbs(FleetProximityMonitor::distance3D(kProximityBase, 10, kProximityBase, 13) - 3.0) < 0.01);

    const QGeoCoordinate north = kProximityBase.atDistanceAndAzimuth(3, 0);
    QVERIFY(qAbs(FleetProximityMonitor::distance3D(kProximityBase, 10, north, 14) - 5.0) < 0.01);
    QVERIFY(qAbs(FleetProximityMonitor::distance3D(north, 14, kProximityBase, 10) - 5.0) < 0.01);
}

void FleetProximityMonitorTest::_testAlertBelowRadius()
{
    FleetProximityMonitor monitor;
    monitor.setSpeakerForTest([](const QString&) {});
    QSignalSpy enteredSpy(&monitor, &FleetProximityMonitor::pairEntered);
    QVERIFY(enteredSpy.isValid());
    QSignalSpy pairsSpy(&monitor, &FleetProximityMonitor::alertPairsChanged);
    QVERIFY(pairsSpy.isValid());

    // Only vehicle 2 flies
    monitor.evaluateSamples({proximitySample(1, 0, 0, false), proximitySample(2, 1.6)}, 0);
    QCOMPARE(monitor.alertPairs().size(), 1);
    QCOMPARE(proximityPair(monitor, 0).value(QStringLiteral("vehicleA")).toInt(), 1);
    QCOMPARE(proximityPair(monitor, 0).value(QStringLiteral("vehicleB")).toInt(), 2);
    QVERIFY(qAbs(proximityPair(monitor, 0).value(QStringLiteral("distance")).toDouble() - 1.6) < 0.01);
    QCOMPARE(enteredSpy.count(), 1);
    QCOMPARE(enteredSpy[0][0].toInt(), 1);
    QCOMPARE(enteredSpy[0][1].toInt(), 2);
    QCOMPARE(pairsSpy.count(), 1);

    // Staying in the alert does not enter it again
    monitor.evaluateSamples({proximitySample(1, 0, 0, false), proximitySample(2, 1.5)}, 500);
    QCOMPARE(enteredSpy.count(), 1);
    QCOMPARE(monitor.alertPairs().size(), 1);

    const QVariantMap nearest = monitor.nearest().value(QStringLiteral("1")).toMap();
    QCOMPARE(nearest.value(QStringLiteral("vehicleId")).toInt(), 2);
    QVERIFY(nearest.value(QStringLiteral("inAlert")).toBool());
}

void FleetProximityMonitorTest::_testHysteresis()
{
    FleetProximityMonitor monitor;
    monitor.setSpeakerForTest([](const QString&) {});
    QSignalSpy leftSpy(&monitor, &FleetProximityMonitor::pairLeft);
    QVERIFY(leftSpy.isValid());

    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 1.6)}, 0);
    QCOMPARE(monitor.alertPairs().size(), 1);

    // Above the radius but within radius + kHysteresisM
    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 2.3)}, 500);
    QCOMPARE(monitor.alertPairs().size(), 1);
    QCOMPARE(leftSpy.count(), 0);

    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 2.6)}, 1000);
    QVERIFY(monitor.alertPairs().isEmpty());
    QCOMPARE(leftSpy.count(), 1);
    QCOMPARE(leftSpy[0][0].toInt(), 1);
    QCOMPARE(leftSpy[0][1].toInt(), 2);
    QVERIFY(qAbs(leftSpy[0][2].toDouble() - 1.6) < 0.01);
    QVERIFY(!monitor.nearest().value(QStringLiteral("2")).toMap().value(QStringLiteral("inAlert")).toBool());
}

void FleetProximityMonitorTest::_testNeedsOneFlying()
{
    FleetProximityMonitor monitor;
    QStringList spoken;
    monitor.setSpeakerForTest([&spoken](const QString& text) { spoken.append(text); });
    QSignalSpy enteredSpy(&monitor, &FleetProximityMonitor::pairEntered);
    QVERIFY(enteredSpy.isValid());

    // Side by side on the ground, 1 m apart
    monitor.evaluateSamples({proximitySample(1, 0, 0, false), proximitySample(2, 1.0, 0, false)}, 0);
    QVERIFY(monitor.alertPairs().isEmpty());
    QCOMPARE(enteredSpy.count(), 0);
    QVERIFY(spoken.isEmpty());

    for (const QString& id : {QStringLiteral("1"), QStringLiteral("2")}) {
        const QVariantMap nearest = monitor.nearest().value(id).toMap();
        QVERIFY(qAbs(nearest.value(QStringLiteral("distance")).toDouble() - 1.0) < 0.01);
        QVERIFY(!nearest.value(QStringLiteral("inAlert")).toBool());
    }
    QCOMPARE(monitor.nearest().value(QStringLiteral("1")).toMap().value(QStringLiteral("vehicleId")).toInt(), 2);
    QCOMPARE(monitor.nearest().value(QStringLiteral("2")).toMap().value(QStringLiteral("vehicleId")).toInt(), 1);

    // One takes off: the same pair now counts, and landing again ends the alert
    monitor.evaluateSamples({proximitySample(1, 0, 0, true), proximitySample(2, 1.0, 0, false)}, 500);
    QCOMPARE(monitor.alertPairs().size(), 1);
    monitor.evaluateSamples({proximitySample(1, 0, 0, false), proximitySample(2, 1.0, 0, false)}, 1000);
    QVERIFY(monitor.alertPairs().isEmpty());
}

void FleetProximityMonitorTest::_testIgnoresLostAndNoFix()
{
    FleetProximityMonitor monitor;
    monitor.setSpeakerForTest([](const QString&) {});
    QSignalSpy enteredSpy(&monitor, &FleetProximityMonitor::pairEntered);
    QVERIFY(enteredSpy.isValid());

    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 1.0, 0, true, true)}, 0);
    QVERIFY(monitor.alertPairs().isEmpty());

    FleetProximityMonitor::Sample noFix = proximitySample(2, 1.0);
    noFix.coordinate = QGeoCoordinate();
    monitor.evaluateSamples({proximitySample(1, 0), noFix}, 500);
    QVERIFY(monitor.alertPairs().isEmpty());

    FleetProximityMonitor::Sample noAltitude = proximitySample(2, 1.0);
    noAltitude.altitudeAmsl = qQNaN();
    monitor.evaluateSamples({proximitySample(1, 0), noAltitude}, 1000);
    QVERIFY(monitor.alertPairs().isEmpty());
    QCOMPARE(enteredSpy.count(), 0);
    QVERIFY(!monitor.nearest().contains(QStringLiteral("2")));

    // A pair in alert whose vehicle loses its link leaves the alert
    QSignalSpy leftSpy(&monitor, &FleetProximityMonitor::pairLeft);
    QVERIFY(leftSpy.isValid());
    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 1.0)}, 1500);
    QCOMPARE(monitor.alertPairs().size(), 1);
    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 1.0, 0, true, true)}, 2000);
    QVERIFY(monitor.alertPairs().isEmpty());
    QCOMPARE(leftSpy.count(), 1);
}

void FleetProximityMonitorTest::_testDisabledSetting()
{
    FleetProximityMonitor monitor;
    QStringList spoken;
    monitor.setSpeakerForTest([&spoken](const QString& text) { spoken.append(text); });

    BeSwarmFleetSettings::instance()->setProximityAlertEnabled(false);
    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 1.0)}, 0);
    QVERIFY(monitor.alertPairs().isEmpty());
    QVERIFY(spoken.isEmpty());
    // The nearest vehicle is still shown
    QCOMPARE(monitor.nearest().value(QStringLiteral("1")).toMap().value(QStringLiteral("vehicleId")).toInt(), 2);

    BeSwarmFleetSettings::instance()->setProximityAlertEnabled(true);
    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 1.0)}, 500);
    QCOMPARE(monitor.alertPairs().size(), 1);
}

void FleetProximityMonitorTest::_testSpeaksEveryFiveSeconds()
{
    FleetProximityMonitor monitor;
    QList<qint64> spokenAt;
    QStringList spoken;
    qint64 now = 0;
    monitor.setSpeakerForTest([&](const QString& text) {
        spoken.append(text);
        spokenAt.append(now);
    });

    for (const qint64 t : {0, 1000, 4999, 5000, 9999, 10000}) {
        now = t;
        monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 1.0)}, t);
    }

    QCOMPARE(spokenAt, (QList<qint64>{0, 5000, 10000}));
    QCOMPARE(spoken.first(), QStringLiteral("Vehicle 1 and vehicle 2 too close"));
}

void FleetProximityMonitorTest::_testClosestPairFirst()
{
    FleetProximityMonitor monitor;
    QStringList spoken;
    monitor.setSpeakerForTest([&spoken](const QString& text) { spoken.append(text); });

    // 1–2 are 1.5 m apart, 2–3 only 0.8 m; 1–3 are 2.3 m apart, outside the radius
    monitor.evaluateSamples({proximitySample(1, 0), proximitySample(2, 1.5), proximitySample(3, 2.3)}, 0);

    QCOMPARE(monitor.alertPairs().size(), 2);
    QCOMPARE(proximityPair(monitor, 0).value(QStringLiteral("vehicleA")).toInt(), 2);
    QCOMPARE(proximityPair(monitor, 0).value(QStringLiteral("vehicleB")).toInt(), 3);
    QCOMPARE(proximityPair(monitor, 1).value(QStringLiteral("vehicleA")).toInt(), 1);
    QCOMPARE(proximityPair(monitor, 1).value(QStringLiteral("vehicleB")).toInt(), 2);
    QCOMPARE(spoken, QStringList{QStringLiteral("Vehicle 2 and vehicle 3 too close")});

    QCOMPARE(monitor.nearest().value(QStringLiteral("2")).toMap().value(QStringLiteral("vehicleId")).toInt(), 3);
    QCOMPARE(monitor.nearest().value(QStringLiteral("1")).toMap().value(QStringLiteral("vehicleId")).toInt(), 2);
}

void FleetProximityMonitorTest::_testFromVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetProximityMonitor* const monitor = FleetProximityMonitor::instance();
    const QString idA = QString::number(a->id());
    const QString idB = QString::number(b->id());
    QTRY_VERIFY_WITH_TIMEOUT(monitor->nearest().contains(idA) && monitor->nearest().contains(idB),
                             FleetProximityMonitor::kIntervalMs + TestTimeout::longMs());
    QCOMPARE(monitor->nearest().value(idA).toMap().value(QStringLiteral("vehicleId")).toUInt(), b->id());
    QCOMPARE(monitor->nearest().value(idB).toMap().value(QStringLiteral("vehicleId")).toUInt(), a->id());
}

UT_REGISTER_TEST(FleetProximityMonitorTest, TestLabel::Integration, TestLabel::Vehicle)
