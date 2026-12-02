#include "FleetFlightLogTest.h"

#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QTemporaryDir>
#include <QtPositioning/QGeoCoordinate>
#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FactGroup.h"
#include "FleetCommandController.h"
#include "FleetFlightLog.h"
#include "FleetFlightRecorder.h"
#include "FleetProximityMonitor.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

namespace {

/// 2026-12-01 14:30:00 local time plus `seconds`
qint64 flightAt(double seconds)
{
    static const qint64 base = QDateTime(QDate(2026, 12, 1), QTime(14, 30, 0)).toMSecsSinceEpoch();
    return base + static_cast<qint64>(seconds * 1000.0);
}

FleetFlightLog::VehicleSample flightSample(double northM, double altitude, double homeDistance, double battery,
                                           double voltage, int missionIndex)
{
    FleetFlightLog::VehicleSample sample;
    sample.coordinate = QGeoCoordinate(47.3977, 8.5456).atDistanceAndAzimuth(northM, 0);
    sample.altitudeRelative = altitude;
    sample.distanceToHome = homeDistance;
    sample.batteryPct = battery;
    sample.voltage = voltage;
    sample.missionIndex = missionIndex;
    sample.missionCount = 9;
    sample.linkLossPct = 2.5;
    return sample;
}

QJsonObject flightVehicle(const QJsonObject& flight, int vehicleId)
{
    const QJsonArray vehicles = flight.value(QStringLiteral("vehicles")).toArray();
    for (const QJsonValue& vehicle : vehicles) {
        if (vehicle.toObject().value(QStringLiteral("vehicleId")).toInt() == vehicleId) {
            return vehicle.toObject();
        }
    }
    return {};
}

QJsonObject flightTotals(const QJsonObject& flight)
{
    return flight.value(QStringLiteral("totals")).toObject();
}

}  // namespace

void FleetFlightLogTest::init()
{
    FleetTestBase::init();

    _savedRadius = BeSwarmFleetSettings::instance()->proximityRadiusM();
    BeSwarmFleetSettings::instance()->setProximityRadiusM(2.0);
    _savedCommLostGraceSec = BeSwarmFleetSettings::instance()->commLostGraceSec();
    BeSwarmFleetSettings::instance()->setCommLostGraceSec(BeSwarmFleetSettings::kDefaultCommLostGraceSec);
}

void FleetFlightLogTest::cleanup()
{
    BeSwarmFleetSettings::instance()->setProximityRadiusM(_savedRadius);
    BeSwarmFleetSettings::instance()->setCommLostGraceSec(_savedCommLostGraceSec);
    FleetTestBase::cleanup();
}

void FleetFlightLogTest::_testFlightBoundaries()
{
    FleetFlightLog log;
    QVERIFY(!log.active());

    log.vehicleArmed(1, flightAt(0));
    QVERIFY(log.active());
    log.vehicleArmed(2, flightAt(10));
    log.vehicleDisarmed(1, flightAt(100), true);
    QVERIFY(log.active());
    log.vehicleDisarmed(2, flightAt(130), true);
    QVERIFY(!log.active());

    const QJsonObject flight = log.toJson(false);
    QCOMPARE(flight.value(QStringLiteral("start")).toString(), QStringLiteral("2026-12-01T14:30:00"));
    QCOMPARE(flight.value(QStringLiteral("end")).toString(), QStringLiteral("2026-12-01T14:32:10"));
    QCOMPARE(flight.value(QStringLiteral("durationSec")).toInt(), 130);
    QCOMPARE(flight.value(QStringLiteral("incomplete")).toBool(true), false);
    QCOMPARE(flightTotals(flight).value(QStringLiteral("flew")).toInt(), 2);
    QCOMPARE(flightTotals(flight).value(QStringLiteral("landed")).toInt(), 2);
    QCOMPARE(flightTotals(flight).value(QStringLiteral("lost")).toInt(), 0);
    QCOMPARE(flight.value(QStringLiteral("vehicles")).toArray().size(), 2);
    QCOMPARE(flightVehicle(flight, 1).value(QStringLiteral("flightTimeSec")).toInt(), 100);
    QCOMPARE(flightVehicle(flight, 2).value(QStringLiteral("flightTimeSec")).toInt(), 120);
}

void FleetFlightLogTest::_testVehicleStats()
{
    FleetFlightLog log;
    log.vehicleArmed(1, flightAt(0));
    log.vehicleSample(1, flightAt(1), flightSample(0, 0, 0, 96, 16.4, 0));
    log.vehicleSample(1, flightAt(2), flightSample(10, 10, 10, 90, 16.0, 2));
    log.vehicleSample(1, flightAt(3), flightSample(20, 30.4, 20, 80, 15.2, 5));
    // 80 m in one second: a position jump, not flown
    log.vehicleSample(1, flightAt(4), flightSample(100, 25, 412, 60, 14.9, 7));
    log.vehicleSample(1, flightAt(5), flightSample(110, 5, 110, 31, 15.5, 7));
    log.vehicleSample(1, flightAt(6), flightSample(110, 0, 110, qQNaN(), qQNaN(), 7));
    log.vehicleDisarmed(1, flightAt(10), true);

    const QJsonObject vehicle = flightVehicle(log.toJson(false), 1);
    QCOMPARE(vehicle.value(QStringLiteral("maxAltM")).toDouble(), 30.4);
    QCOMPARE(vehicle.value(QStringLiteral("maxHomeDistM")).toDouble(), 412.0);
    QVERIFY2(qAbs(vehicle.value(QStringLiteral("distanceM")).toDouble() - 30.0) < 0.5,
             qPrintable(QString::number(vehicle.value(QStringLiteral("distanceM")).toDouble())));
    QCOMPARE(vehicle.value(QStringLiteral("batteryStartPct")).toDouble(), 96.0);
    QCOMPARE(vehicle.value(QStringLiteral("batteryEndPct")).toDouble(), 31.0);
    QCOMPARE(vehicle.value(QStringLiteral("minVoltage")).toDouble(), 14.9);
    QCOMPARE(vehicle.value(QStringLiteral("waypointsReached")).toInt(), 7);
    QCOMPARE(vehicle.value(QStringLiteral("waypointsTotal")).toInt(), 9);
    QCOMPARE(vehicle.value(QStringLiteral("linkLossPct")).toDouble(), 2.5);
    QCOMPARE(vehicle.value(QStringLiteral("flightTimeSec")).toInt(), 10);
    QVERIFY(vehicle.value(QStringLiteral("closestM")).isNull());
}

void FleetFlightLogTest::_testEnded()
{
    FleetFlightLog log;
    for (const int id : {1, 2, 3}) {
        log.vehicleArmed(id, flightAt(0));
    }
    log.vehicleMode(1, flightAt(5), QStringLiteral("Guided"));
    log.vehicleMode(1, flightAt(60), QStringLiteral("RTL"));
    log.vehicleDisarmed(2, flightAt(100), false);
    log.vehicleCommLost(3, flightAt(460));
    log.vehicleDisarmed(1, flightAt(500), true);
    QVERIFY(!log.active());

    const QJsonObject flight = log.toJson(false);
    QCOMPARE(flightVehicle(flight, 1).value(QStringLiteral("ended")).toString(), QStringLiteral("RTL, landed"));
    QCOMPARE(flightVehicle(flight, 2).value(QStringLiteral("ended")).toString(), QStringLiteral("Disarmed in the air"));
    QCOMPARE(flightVehicle(flight, 3).value(QStringLiteral("ended")).toString(),
             QStringLiteral("Comm lost at 14:37:40"));
    QVERIFY(flightVehicle(flight, 3).value(QStringLiteral("lost")).toBool());
    QCOMPARE(flightVehicle(flight, 3).value(QStringLiteral("lostAt")).toString(), QStringLiteral("14:37:40"));
    QVERIFY(!flightVehicle(flight, 1).value(QStringLiteral("lost")).toBool());
    QCOMPARE(flightTotals(flight).value(QStringLiteral("landed")).toInt(), 1);
    QCOMPARE(flightTotals(flight).value(QStringLiteral("lost")).toInt(), 1);
    QCOMPARE(flight.value(QStringLiteral("durationSec")).toInt(), 500);
}

void FleetFlightLogTest::_testLostVehicleStops()
{
    FleetFlightLog log;
    log.vehicleArmed(1, flightAt(0));
    log.vehicleArmed(2, flightAt(0));
    log.vehicleSample(1, flightAt(1), flightSample(0, 10, 0, 90, 16, 1));
    log.vehicleSample(1, flightAt(2), flightSample(10, 10, 10, 89, 16, 1));
    log.vehicleCommLost(1, flightAt(3));
    QVERIFY(log.active());

    // What arrives after the loss does not count
    log.vehicleSample(1, flightAt(4), flightSample(20, 50, 20, 40, 14, 3));
    log.vehicleDisarmed(2, flightAt(10), true);
    QVERIFY(!log.active());

    const QJsonObject flight = log.toJson(false);
    const QJsonObject vehicle = flightVehicle(flight, 1);
    QVERIFY(vehicle.value(QStringLiteral("lost")).toBool());
    QCOMPARE(vehicle.value(QStringLiteral("maxAltM")).toDouble(), 10.0);
    QVERIFY(qAbs(vehicle.value(QStringLiteral("distanceM")).toDouble() - 10.0) < 0.5);
    QCOMPARE(vehicle.value(QStringLiteral("batteryEndPct")).toDouble(), 89.0);
    QCOMPARE(vehicle.value(QStringLiteral("flightTimeSec")).toInt(), 3);
    QCOMPARE(vehicle.value(QStringLiteral("ended")).toString(), QStringLiteral("Comm lost at 14:30:03"));
    QCOMPARE(flightTotals(flight).value(QStringLiteral("lost")).toInt(), 1);
    QCOMPARE(flight.value(QStringLiteral("durationSec")).toInt(), 10);
}

void FleetFlightLogTest::_testCommLostGraceEndsAtLoss()
{
    FleetFlightLog log;
    log.vehicleArmed(1, flightAt(0));
    log.vehicleArmed(2, flightAt(0));
    log.vehicleCommLost(1, flightAt(100));
    log.vehicleCommLost(2, flightAt(105));

    // Every link went, as when the shared radio drops: the vehicles may still be flying
    QVERIFY(!log.active());
    QVERIFY(!log.over(flightAt(105)));
    QVERIFY(!log.over(flightAt(164)));
    QCOMPARE(log.graceEndMs(), flightAt(165));
    QVERIFY(log.over(flightAt(165)));

    // None came back within the grace: the flight ends at the last loss
    const QJsonObject flight = log.toJson(false);
    QCOMPARE(flight.value(QStringLiteral("end")).toString(), QStringLiteral("2026-12-01T14:31:45"));
    QCOMPARE(flight.value(QStringLiteral("durationSec")).toInt(), 105);
    QCOMPARE(flightTotals(flight).value(QStringLiteral("lost")).toInt(), 2);
    QCOMPARE(flightVehicle(flight, 2).value(QStringLiteral("ended")).toString(),
             QStringLiteral("Comm lost at 14:31:45"));
}

void FleetFlightLogTest::_testCommLostGraceFollowsSetting()
{
    BeSwarmFleetSettings::instance()->setCommLostGraceSec(30);

    FleetFlightLog log;
    log.vehicleArmed(1, flightAt(0));
    log.vehicleCommLost(1, flightAt(100));

    QCOMPARE(log.graceEndMs(), flightAt(130));
    QVERIFY(!log.over(flightAt(129)));
    QVERIFY(log.over(flightAt(130)));
}

void FleetFlightLogTest::_testCommRegainedWithinGrace()
{
    FleetFlightLog log;
    log.vehicleArmed(1, flightAt(0));
    log.vehicleCommLost(1, flightAt(100));
    QVERIFY(!log.over(flightAt(130)));

    // Back armed within the grace: the same flight goes on
    log.vehicleCommRegained(1, flightAt(130));
    QVERIFY(log.active());
    QCOMPARE(log.graceEndMs(), qint64(-1));
    QVERIFY(!log.over(flightAt(200)));
    log.vehicleDisarmed(1, flightAt(300), true);
    QVERIFY(log.over(flightAt(300)));

    const QJsonObject flight = log.toJson(false);
    QCOMPARE(flight.value(QStringLiteral("durationSec")).toInt(), 300);
    QCOMPARE(flightTotals(flight).value(QStringLiteral("lost")).toInt(), 0);
    const QJsonObject vehicle = flightVehicle(flight, 1);
    QVERIFY(!vehicle.value(QStringLiteral("lost")).toBool());
    QCOMPARE(vehicle.value(QStringLiteral("flightTimeSec")).toInt(), 270);
    QCOMPARE(vehicle.value(QStringLiteral("ended")).toString(), QStringLiteral("Landed"));
}

void FleetFlightLogTest::_testModeSegments()
{
    FleetFlightLog log;
    log.vehicleMode(1, flightAt(-20), QStringLiteral("Stabilize"));
    log.vehicleMode(1, flightAt(0), QStringLiteral("Guided"));
    log.vehicleArmed(1, flightAt(0));
    log.vehicleMode(1, flightAt(30), QStringLiteral("Auto"));
    log.vehicleMode(1, flightAt(30), QStringLiteral("Auto"));
    log.vehicleMode(1, flightAt(492), QStringLiteral("RTL"));
    log.vehicleDisarmed(1, flightAt(600), true);

    const QJsonArray modes = flightVehicle(log.toJson(false), 1).value(QStringLiteral("modes")).toArray();
    QCOMPARE(modes.size(), 3);
    const QList<std::tuple<QString, int, int>> expected{
        {QStringLiteral("Guided"), 0, 30}, {QStringLiteral("Auto"), 30, 492}, {QStringLiteral("RTL"), 492, 600}};
    for (qsizetype i = 0; i < expected.size(); i++) {
        const QJsonObject mode = modes.at(i).toObject();
        QCOMPARE(mode.value(QStringLiteral("mode")).toString(), std::get<0>(expected.at(i)));
        QCOMPARE(mode.value(QStringLiteral("start")).toInt(), std::get<1>(expected.at(i)));
        QCOMPARE(mode.value(QStringLiteral("end")).toInt(), std::get<2>(expected.at(i)));
    }
}

void FleetFlightLogTest::_testEventsAndTotals()
{
    FleetFlightLog log;
    log.vehicleArmed(1, flightAt(0));
    log.vehicleArmed(2, flightAt(1));
    log.proximity(1, 2, flightAt(490), 1.6);
    log.proximity(1, 2, flightAt(500), 1.9);
    log.vehicleWarning(1, flightAt(200), 4, QStringLiteral("Battery low"));
    log.vehicleWarning(1, flightAt(201), 6, QStringLiteral("Just information"));
    log.operatorCommand(flightAt(100), QStringLiteral("RTL"), QStringLiteral("2 of 2 confirmed"));
    log.vehicleDisarmed(1, flightAt(600), true);
    log.vehicleDisarmed(2, flightAt(600), true);

    const QJsonObject flight = log.toJson(false);
    const QJsonObject totals = flightTotals(flight);
    QCOMPARE(totals.value(QStringLiteral("proximityAlerts")).toInt(), 2);
    QCOMPARE(totals.value(QStringLiteral("operatorCommands")).toInt(), 1);
    const QJsonObject closest = totals.value(QStringLiteral("closest")).toObject();
    QCOMPARE(closest.value(QStringLiteral("vehicleA")).toInt(), 1);
    QCOMPARE(closest.value(QStringLiteral("vehicleB")).toInt(), 2);
    QCOMPARE(closest.value(QStringLiteral("distance")).toDouble(), 1.6);
    QCOMPARE(closest.value(QStringLiteral("time")).toString(), QStringLiteral("14:38:10"));

    QCOMPARE(flightVehicle(flight, 1).value(QStringLiteral("warnings")).toInt(), 1);
    QCOMPARE(flightVehicle(flight, 1).value(QStringLiteral("closestM")).toDouble(), 1.6);
    QCOMPARE(flightVehicle(flight, 1).value(QStringLiteral("closestId")).toInt(), 2);
    QCOMPARE(flightVehicle(flight, 2).value(QStringLiteral("closestId")).toInt(), 1);

    QStringList kinds;
    const QJsonArray events = flight.value(QStringLiteral("events")).toArray();
    for (const QJsonValue& event : events) {
        kinds.append(event.toObject().value(QStringLiteral("kind")).toString());
    }
    QCOMPARE(kinds, (QStringList{QStringLiteral("armed"), QStringLiteral("armed"), QStringLiteral("operator"),
                                 QStringLiteral("warning"), QStringLiteral("proximity"), QStringLiteral("proximity"),
                                 QStringLiteral("landed"), QStringLiteral("landed")}));

    const QJsonObject proximity = events.at(4).toObject();
    QCOMPARE(proximity.value(QStringLiteral("time")).toString(), QStringLiteral("14:38:10"));
    QCOMPARE(proximity.value(QStringLiteral("sec")).toInt(), 490);
    QCOMPARE(proximity.value(QStringLiteral("vehicleId")).toInt(), 1);
    QCOMPARE(proximity.value(QStringLiteral("otherId")).toInt(), 2);
    QCOMPARE(proximity.value(QStringLiteral("text")).toString(), QStringLiteral("Proximity alert: 1.6 m (limit 2 m)"));
    QCOMPARE(proximity.value(QStringLiteral("level")).toString(), QStringLiteral("error"));

    const QJsonObject command = events.at(2).toObject();
    QCOMPARE(command.value(QStringLiteral("vehicleId")).toInt(), 0);
    QVERIFY(command.value(QStringLiteral("otherId")).isNull());
    QCOMPARE(command.value(QStringLiteral("text")).toString(), QStringLiteral("RTL: 2 of 2 confirmed"));
    QCOMPARE(command.value(QStringLiteral("level")).toString(), QStringLiteral("info"));
    QCOMPARE(events.at(3).toObject().value(QStringLiteral("level")).toString(), QStringLiteral("warning"));
}

void FleetFlightLogTest::_testIncompleteOnShutdown()
{
    FleetFlightLog log;
    log.vehicleMode(1, flightAt(0), QStringLiteral("Auto"));
    log.vehicleArmed(1, flightAt(0));
    log.vehicleSample(1, flightAt(42), flightSample(0, 12, 3, 70, 15.8, 2));
    QVERIFY(log.active());

    const QJsonObject flight = log.toJson(true);
    QVERIFY(flight.value(QStringLiteral("incomplete")).toBool());
    QCOMPARE(flight.value(QStringLiteral("durationSec")).toInt(), 42);
    const QJsonObject vehicle = flightVehicle(flight, 1);
    QCOMPARE(vehicle.value(QStringLiteral("flightTimeSec")).toInt(), 42);
    QVERIFY(vehicle.value(QStringLiteral("ended")).isNull());
    QCOMPARE(vehicle.value(QStringLiteral("modes")).toArray().at(0).toObject().value(QStringLiteral("end")).toInt(),
             42);
}

void FleetFlightLogTest::_testCsv()
{
    FleetFlightLog log;
    log.vehicleMode(1, flightAt(0), QStringLiteral("RTL"));
    log.vehicleArmed(1, flightAt(0));
    log.vehicleArmed(2, flightAt(0));
    log.vehicleSample(1, flightAt(1), flightSample(0, 20, 5, 90, 16, 3));
    log.operatorCommand(flightAt(30), QStringLiteral("Hold"), QStringLiteral("1 of 1 confirmed"));
    log.vehicleDisarmed(1, flightAt(75), true);
    log.vehicleDisarmed(2, flightAt(80), false);

    const QStringList lines = FleetFlightLog::csv(log.toJson(false)).split(QLatin1Char('\n'));
    QCOMPARE(lines.at(0), QStringLiteral("Vehicle,Flight time,Max alt (m),Max from home (m),Flown (m),"
                                         "Battery start (%),Battery end (%),Min voltage (V),Waypoints,Ended,"
                                         "Closest (m),Closest vehicle,Warnings,Link loss (%)"));
    QVERIFY2(lines.at(1).startsWith(QStringLiteral("1,1:15,20,5,0,90,90,16,3/9,\"RTL, landed\",,,0,2.5")),
             qPrintable(lines.at(1)));
    QVERIFY2(lines.at(2).startsWith(QStringLiteral("2,1:20,")), qPrintable(lines.at(2)));
    QCOMPARE(lines.at(3), QString());
    QCOMPARE(lines.at(4), QStringLiteral("Time,Who,Event"));
    QVERIFY(lines.contains(QStringLiteral("14:30:30,Operator,Hold: 1 of 1 confirmed")));
}

void FleetFlightLogTest::_testClosestApproachWithoutAlert()
{
    FleetFlightLog log;
    log.vehicleArmed(1, flightAt(0));
    log.vehicleArmed(2, flightAt(0));
    log.closestApproach(1, 2, flightAt(5), 12.0);
    log.closestApproach(2, 1, flightAt(6), 8.5);
    log.closestApproach(1, 2, flightAt(7), 9.0);
    // Vehicle 3 never armed, but it is another vehicle all the same
    log.closestApproach(1, 3, flightAt(8), 4.0);
    log.vehicleDisarmed(1, flightAt(20), true);
    log.vehicleDisarmed(2, flightAt(20), true);

    const QJsonObject flight = log.toJson(false);
    QCOMPARE(flightVehicle(flight, 1).value(QStringLiteral("closestM")).toDouble(), 4.0);
    QCOMPARE(flightVehicle(flight, 1).value(QStringLiteral("closestId")).toInt(), 3);
    QCOMPARE(flightVehicle(flight, 2).value(QStringLiteral("closestM")).toDouble(), 8.5);
    QCOMPARE(flightVehicle(flight, 2).value(QStringLiteral("closestId")).toInt(), 1);
    QCOMPARE(flight.value(QStringLiteral("vehicles")).toArray().size(), 2);

    const QJsonObject totals = flightTotals(flight);
    QCOMPARE(totals.value(QStringLiteral("proximityAlerts")).toInt(), 0);
    const QJsonObject closest = totals.value(QStringLiteral("closest")).toObject();
    QCOMPARE(closest.value(QStringLiteral("vehicleA")).toInt(), 1);
    QCOMPARE(closest.value(QStringLiteral("vehicleB")).toInt(), 3);
    QCOMPARE(closest.value(QStringLiteral("distance")).toDouble(), 4.0);
    QCOMPARE(closest.value(QStringLiteral("time")).toString(), QStringLiteral("14:30:08"));
    QVERIFY(flight.value(QStringLiteral("events")).toArray().size() == 4);
}

void FleetFlightLogTest::_testClosestApproachDuringAlert()
{
    FleetFlightLog log;
    log.vehicleArmed(1, flightAt(0));
    log.vehicleArmed(2, flightAt(0));
    // The alert starts at 1.9 m and the pair comes down to 0.6 m before it ends
    log.proximity(1, 2, flightAt(10), 1.9);
    log.closestApproach(2, 1, flightAt(14), 0.6);
    log.vehicleDisarmed(1, flightAt(30), true);
    log.vehicleDisarmed(2, flightAt(30), true);

    const QJsonObject flight = log.toJson(false);
    const QJsonObject totals = flightTotals(flight);
    QCOMPARE(totals.value(QStringLiteral("proximityAlerts")).toInt(), 1);
    QCOMPARE(totals.value(QStringLiteral("closest")).toObject().value(QStringLiteral("distance")).toDouble(), 0.6);
    QCOMPARE(totals.value(QStringLiteral("closest")).toObject().value(QStringLiteral("time")).toString(),
             QStringLiteral("14:30:14"));
    QCOMPARE(flightVehicle(flight, 1).value(QStringLiteral("closestM")).toDouble(), 0.6);
    QCOMPARE(flightVehicle(flight, 2).value(QStringLiteral("closestM")).toDouble(), 0.6);
}

void FleetFlightLogTest::_testRecorderSavesFile()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);

    FleetFlightRecorder* const recorder = FleetFlightRecorder::instance();
    QVERIFY(!recorder->flightActive());
    QSignalSpy endedSpy(recorder, &FleetFlightRecorder::flightEnded);
    QVERIFY(endedSpy.isValid());
    QSignalSpy savedSpy(recorder, &FleetFlightRecorder::savedFlightsChanged);
    QVERIFY(savedSpy.isValid());

    vehicle->setArmed(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(recorder->flightActive(), TestTimeout::longMs());
    vehicle->setArmed(false, false);
    QTRY_COMPARE_WITH_TIMEOUT(endedSpy.count(), 1, TestTimeout::longMs());
    QVERIFY(!recorder->flightActive());
    QVERIFY(savedSpy.count() >= 1);

    const QString fileName = endedSpy[0][0].toString();
    const QString path = QDir(recorder->folder()).filePath(fileName);
    QVERIFY2(QFile::exists(path), qPrintable(path));
    QVERIFY(fileName.startsWith(QStringLiteral("fleet-flight-")) && fileName.endsWith(QStringLiteral(".json")));
    QCOMPARE(recorder->savedFlights().value(0), fileName);
    QCOMPARE(endedSpy[0][1].toMap().value(QStringLiteral("flew")).toInt(), 1);

    const QVariantMap flight = recorder->loadFlight(fileName);
    const QVariantList vehicles = flight.value(QStringLiteral("vehicles")).toList();
    QCOMPARE(vehicles.size(), 1);
    QCOMPARE(vehicles.at(0).toMap().value(QStringLiteral("vehicleId")).toUInt(), vehicle->id());
    QVERIFY(recorder->loadFlight(QStringLiteral("no-such-flight.json")).isEmpty());

    const QTemporaryDir exportDir;
    QVERIFY(exportDir.isValid());
    const QString csvPath = exportDir.filePath(QStringLiteral("flight.csv"));
    QVERIFY(recorder->exportCsv(fileName, csvPath));
    QFile csv(csvPath);
    QVERIFY(csv.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(csv.readLine().startsWith("Vehicle,Flight time,"));
    csv.close();

    QVERIFY(QFile::remove(path));
}

void FleetFlightLogTest::_testRecorderClosestFromAlert()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);
    const int id = static_cast<int>(vehicle->id());
    constexpr int otherId = 201;

    FleetFlightRecorder* const recorder = FleetFlightRecorder::instance();
    QSignalSpy endedSpy(recorder, &FleetFlightRecorder::flightEnded);
    QVERIFY(endedSpy.isValid());
    vehicle->setArmed(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(recorder->flightActive(), TestTimeout::longMs());

    // The monitor sees the pair come to 1.9 m (alert), then 0.6 m, then part at 3 m
    FleetProximityMonitor* const monitor = FleetProximityMonitor::instance();
    monitor->setSpeakerForTest([](const QString&) {});
    const QGeoCoordinate base(47.3977, 8.5456);
    const auto pairAt = [&](double northM) {
        FleetProximityMonitor::Sample mine;
        mine.vehicleId = id;
        mine.coordinate = base;
        mine.altitudeAmsl = 500;
        mine.underway = true;
        FleetProximityMonitor::Sample other = mine;
        other.vehicleId = otherId;
        other.coordinate = base.atDistanceAndAzimuth(northM, 0);
        return QList<FleetProximityMonitor::Sample>{mine, other};
    };
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    monitor->evaluateSamples(pairAt(1.9), now);
    monitor->evaluateSamples(pairAt(0.6), now + 500);
    monitor->evaluateSamples(pairAt(3.0), now + 1000);
    monitor->setSpeakerForTest({});

    vehicle->setArmed(false, false);
    QTRY_COMPARE_WITH_TIMEOUT(endedSpy.count(), 1, TestTimeout::longMs());

    const QString fileName = endedSpy[0][0].toString();
    const QJsonObject flight = QJsonObject::fromVariantMap(recorder->loadFlight(fileName));
    const QJsonObject totals = flightTotals(flight);
    QCOMPARE(totals.value(QStringLiteral("proximityAlerts")).toInt(), 1);
    QCOMPARE(totals.value(QStringLiteral("closest")).toObject().value(QStringLiteral("distance")).toDouble(), 0.6);
    QCOMPARE(flightVehicle(flight, id).value(QStringLiteral("closestM")).toDouble(), 0.6);
    QCOMPARE(flightVehicle(flight, id).value(QStringLiteral("closestId")).toInt(), otherId);

    QVERIFY(QFile::remove(QDir(recorder->folder()).filePath(fileName)));
}

void FleetFlightLogTest::_testRecorderClosestOnlyWhileFlying()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // The airborne transition creates QGCPressure, which warns on hosts without a pressure backend
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Failed to connect to pressure backend")));
    ignoreLogMessage("Utilities.QGCSensors", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Error Initializing Pressure Sensor")));

    // The MockLink vehicles stand side by side
    Vehicle* const flyer = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(flyer);
    Vehicle* const parked = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(parked);
    FleetProximityMonitor* const monitor = FleetProximityMonitor::instance();
    QTRY_VERIFY_WITH_TIMEOUT(monitor->nearest().contains(QString::number(flyer->id())) &&
                                 monitor->nearest().contains(QString::number(parked->id())),
                             FleetProximityMonitor::kIntervalMs + TestTimeout::longMs());

    FleetFlightRecorder* const recorder = FleetFlightRecorder::instance();
    QSignalSpy endedSpy(recorder, &FleetFlightRecorder::flightEnded);
    QVERIFY(endedSpy.isValid());
    const auto flightOf = [&](int index) {
        return QJsonObject::fromVariantMap(recorder->loadFlight(endedSpy[index][0].toString()));
    };

    // Armed but on the ground: the spacing of parked vehicles is no approach
    parked->setArmed(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(recorder->flightActive(), TestTimeout::longMs());
    parked->setArmed(false, false);
    QTRY_COMPARE_WITH_TIMEOUT(endedSpy.count(), 1, TestTimeout::longMs());
    const QJsonObject groundFlight = flightOf(0);
    QVERIFY2(
        flightVehicle(groundFlight, static_cast<int>(parked->id())).value(QStringLiteral("closestM")).isNull(),
        qPrintable(QString::number(
            flightVehicle(groundFlight, static_cast<int>(parked->id())).value(QStringLiteral("closestM")).toDouble())));
    QVERIFY(flightTotals(groundFlight).value(QStringLiteral("closest")).isNull());

    // One of the pair takes off: from then on the distance counts
    FleetCommandController takeoff;
    takeoff.setTargetVehicleIds({QVariant::fromValue(flyer->id())});
    takeoff.takeoffAll();
    QTRY_VERIFY_WITH_TIMEOUT(flyer->underway(), 2 * FleetCommandController::kTakeoffStepTimeoutMs +
                                                    FleetCommandController::kTakeoffClimbTimeoutMs);
    const Fact* const altitude = flyer->vehicleFactGroup()->getFact(QStringLiteral("altitudeRelative"));
    QTRY_VERIFY_WITH_TIMEOUT(altitude->rawValue().toDouble() >= (FleetCommandController::kTakeoffAltitudeMeters - 0.5),
                             TestTimeout::longMs());
    // Arming the parked vehicle takes a sample at once, with the other one of the pair in the air
    parked->setArmed(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(parked->armed(), TestTimeout::longMs());
    parked->setArmed(false, false);
    QTRY_VERIFY_WITH_TIMEOUT(!parked->armed(), TestTimeout::longMs());
    flyer->setArmed(false, false);
    QTRY_COMPARE_WITH_TIMEOUT(endedSpy.count(), 2, TestTimeout::longMs());

    const QJsonObject airFlight = flightOf(1);
    const QJsonObject flyerRecord = flightVehicle(airFlight, static_cast<int>(flyer->id()));
    QVERIFY(!flyerRecord.value(QStringLiteral("closestM")).isNull());
    QCOMPARE(flyerRecord.value(QStringLiteral("closestId")).toInt(), static_cast<int>(parked->id()));
    QCOMPARE(flightVehicle(airFlight, static_cast<int>(parked->id())).value(QStringLiteral("closestId")).toInt(),
             static_cast<int>(flyer->id()));
    QVERIFY(flightTotals(airFlight).value(QStringLiteral("closest")).isObject());

    for (int i = 0; i < endedSpy.count(); i++) {
        QVERIFY(QFile::remove(QDir(recorder->folder()).filePath(endedSpy[i][0].toString())));
    }
}

void FleetFlightLogTest::_testRecorderKeepsFlightWhileLinkLost()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);
    const int id = static_cast<int>(vehicle->id());

    FleetFlightRecorder* const recorder = FleetFlightRecorder::instance();
    QSignalSpy endedSpy(recorder, &FleetFlightRecorder::flightEnded);
    QVERIFY(endedSpy.isValid());
    vehicle->setArmed(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(recorder->flightActive(), TestTimeout::longMs());

    // The only link goes: the vehicle may still be flying, so the flight stays open
    _setCommLost(vehicle, true);
    QTRY_VERIFY_WITH_TIMEOUT(vehicle->vehicleLinkManager()->communicationLost(), TestTimeout::longMs());
    QVERIFY(recorder->flightActive());
    QCOMPARE(endedSpy.count(), 0);

    // Back armed within the grace: the same flight goes on
    _setCommLost(vehicle, false);
    QTRY_VERIFY_WITH_TIMEOUT(!vehicle->vehicleLinkManager()->communicationLost(), TestTimeout::longMs());
    QVERIFY(vehicle->armed());
    QVERIFY(recorder->flightActive());
    QCOMPARE(endedSpy.count(), 0);

    vehicle->setArmed(false, false);
    QTRY_COMPARE_WITH_TIMEOUT(endedSpy.count(), 1, TestTimeout::longMs());
    const QString fileName = endedSpy[0][0].toString();
    const QJsonObject flight = QJsonObject::fromVariantMap(recorder->loadFlight(fileName));
    QStringList kinds;
    const QJsonArray events = flight.value(QStringLiteral("events")).toArray();
    for (const QJsonValue& event : events) {
        kinds.append(event.toObject().value(QStringLiteral("kind")).toString());
    }
    QCOMPARE(kinds.count(QStringLiteral("armed")), 1);
    QVERIFY2(kinds.contains(QStringLiteral("commLost")) && kinds.contains(QStringLiteral("commRegained")),
             qPrintable(kinds.join(QLatin1Char(','))));
    QVERIFY(!flightVehicle(flight, id).value(QStringLiteral("lost")).toBool());
    QCOMPARE(flightTotals(flight).value(QStringLiteral("lost")).toInt(), 0);

    QVERIFY(QFile::remove(QDir(recorder->folder()).filePath(fileName)));
}

void FleetFlightLogTest::_testSaveIncompleteStopsRecording()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const vehicle = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(vehicle);

    FleetFlightRecorder* const recorder = FleetFlightRecorder::instance();
    const QStringList before = recorder->savedFlights();
    QSignalSpy endedSpy(recorder, &FleetFlightRecorder::flightEnded);
    QVERIFY(endedSpy.isValid());

    vehicle->setArmed(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(recorder->flightActive(), TestTimeout::longMs());

    // The main window saves the flight first, then closing the links removes every vehicle. Whatever the vehicles do
    // in between starts no new flight.
    recorder->saveIncompleteFlight();
    QVERIFY(!recorder->flightActive());
    vehicle->setArmed(false, false);
    QTRY_VERIFY_WITH_TIMEOUT(!vehicle->armed(), TestTimeout::longMs());
    vehicle->setArmed(true, false);
    QTRY_VERIFY_WITH_TIMEOUT(vehicle->armed(), TestTimeout::longMs());
    QVERIFY(!recorder->flightActive());
    _disconnectLinks();
    recorder->saveIncompleteFlight();

    const QStringList after = recorder->savedFlights();
    QCOMPARE(after.size(), before.size() + 1);
    const QString fileName = after.first();
    QVERIFY(!before.contains(fileName));
    const QVariantMap flight = recorder->loadFlight(fileName);
    QVERIFY(flight.value(QStringLiteral("incomplete")).toBool());
    QCOMPARE(flight.value(QStringLiteral("vehicles")).toList().size(), 1);
    QVERIFY(flight.value(QStringLiteral("vehicles")).toList().at(0).toMap().value(QStringLiteral("ended")).isNull());
    QCOMPARE(endedSpy.count(), 0);
    QVERIFY(!recorder->flightActive());

    QVERIFY(QFile::remove(QDir(recorder->folder()).filePath(fileName)));
}

UT_REGISTER_TEST(FleetFlightLogTest, TestLabel::Integration, TestLabel::Vehicle)
