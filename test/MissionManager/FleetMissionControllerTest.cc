#include "FleetMissionControllerTest.h"

#include <cmath>

#include <QtCore/QObject>
#include <QtGui/QVector3D>
#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"
#include "FleetMissionController.h"
#include "GeoFenceController.h"
#include "MissionController.h"
#include "MissionItem.h"
#include "MissionManager.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "PlanMasterController.h"
#include "QmlObjectListModel.h"
#include "SimpleMissionItem.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

namespace {

const QGeoCoordinate kFleetMissionOrigin(47.0, 8.0);

MissionItem* fleetMissionItem(int seq, MAV_CMD command, MAV_FRAME frame, double p5, double p6, double p7,
                              QObject* parent, double p1 = 0, double p2 = 0, double p3 = 0, double p4 = 0)
{
    return new MissionItem(seq, command, frame, p1, p2, p3, p4, p5, p6, p7, true, false, parent);
}

bool sameMissionItem(const MissionItem* a, const MissionItem* b)
{
    return (a->command() == b->command()) && (a->frame() == b->frame()) && (a->param1() == b->param1()) &&
           (a->param2() == b->param2()) && (a->param3() == b->param3()) && (a->param4() == b->param4()) &&
           (a->param5() == b->param5()) && (a->param6() == b->param6()) && (a->param7() == b->param7());
}

QGeoCoordinate movedBy(const QGeoCoordinate& from, double eastM, double northM)
{
    return from.atDistanceAndAzimuth(eastM, 90).atDistanceAndAzimuth(northM, 0);
}

FleetMissionResult* fleetMissionResultFor(const FleetMissionController& controller, int vehicleId)
{
    for (int i = 0; i < controller.results()->count(); i++) {
        auto* const result = qobject_cast<FleetMissionResult*>(controller.results()->get(i));
        if (result && (result->vehicleId() == vehicleId)) {
            return result;
        }
    }
    return nullptr;
}

}  // namespace

void FleetMissionControllerTest::init()
{
    FleetTestBase::init();

    const BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    _savedMode = settings->missionOffsetMode();
    _savedStepX = settings->missionStepX();
    _savedStepY = settings->missionStepY();
    _savedStepZ = settings->missionStepZ();
    _savedRadius = settings->proximityRadiusM();
    _savedOffsets.clear();

    BeSwarmFleetSettings::instance()->setProximityRadiusM(2.0);
}

void FleetMissionControllerTest::cleanup()
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setMissionOffsetMode(_savedMode);
    settings->setMissionStepX(_savedStepX);
    settings->setMissionStepY(_savedStepY);
    settings->setMissionStepZ(_savedStepZ);
    settings->setProximityRadiusM(_savedRadius);
    for (auto it = _savedOffsets.cbegin(); it != _savedOffsets.cend(); ++it) {
        settings->setMissionOffset(it.key(), it->at(0).toDouble(), it->at(1).toDouble(), it->at(2).toDouble());
    }

    FleetTestBase::cleanup();
}

void FleetMissionControllerTest::_setOffset(int sysId, double x, double y, double z)
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    if (!_savedOffsets.contains(sysId)) {
        _savedOffsets.insert(sysId, settings->missionOffset(sysId));
    }
    settings->setMissionOffset(sysId, x, y, z);
}

std::unique_ptr<PlanMasterController> FleetMissionControllerTest::_makePlan(const QGeoCoordinate& home,
                                                                            const QList<QGeoCoordinate>& waypoints)
{
    auto plan = std::make_unique<PlanMasterController>(MAV_AUTOPILOT_ARDUPILOTMEGA, MAV_TYPE_QUADROTOR);
    plan->setFlyView(false);
    MissionController* const missionController = plan->missionController();
    QSignalSpy resetSpy(missionController, &MissionController::visualItemsReset);
    plan->start();
    if ((resetSpy.count() == 0) && !resetSpy.wait(TestTimeout::mediumMs())) {
        return nullptr;
    }

    missionController->setHomePosition(home);
    for (const QGeoCoordinate& waypoint : waypoints) {
        missionController->insertSimpleMissionItem(waypoint, missionController->visualItems()->count());
    }
    return plan;
}

bool FleetMissionControllerTest::_appendLanding(PlanMasterController* plan, const QGeoCoordinate& coordinate)
{
    MissionController* const missionController = plan->missionController();
    auto* const landing = qobject_cast<SimpleMissionItem*>(
        missionController->insertSimpleMissionItem(coordinate, missionController->visualItems()->count()));
    if (!landing) {
        return false;
    }
    landing->setCommand(MAV_CMD_NAV_LAND);
    landing->altitude()->setRawValue(0);
    return landing->command() == MAV_CMD_NAV_LAND;
}

QStringList FleetMissionControllerTest::_checkTexts(const FleetMissionController& controller, const QString& level)
{
    QStringList texts;
    for (const QVariant& check : controller.checks()) {
        const QVariantMap map = check.toMap();
        if (map.value(QStringLiteral("level")).toString() == level) {
            texts.append(map.value(QStringLiteral("text")).toString());
        }
    }
    return texts;
}

void FleetMissionControllerTest::_testStepOffsets()
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setMissionOffsetMode(QStringLiteral("step"));
    settings->setMissionStepX(3);
    settings->setMissionStepY(0);
    settings->setMissionStepZ(5);

    const QMap<int, QVector3D> offsets = FleetMissionController::offsetsFor({4, 1, 2});
    QCOMPARE(offsets.size(), 3);
    QCOMPARE(offsets.value(1), QVector3D(0, 0, 0));
    QCOMPARE(offsets.value(2), QVector3D(3, 0, 5));
    QCOMPARE(offsets.value(4), QVector3D(6, 0, 10));
}

void FleetMissionControllerTest::_testPerVehicleOffsets()
{
    BeSwarmFleetSettings::instance()->setMissionOffsetMode(QStringLiteral("perVehicle"));
    _setOffset(1, 1, 2, 3);
    _setOffset(2, -4, 0, 7);

    const QMap<int, QVector3D> offsets = FleetMissionController::offsetsFor({1, 2, 9});
    QCOMPARE(offsets.value(1), QVector3D(1, 2, 3));
    QCOMPARE(offsets.value(2), QVector3D(-4, 0, 7));
    QCOMPARE(offsets.value(9), QVector3D(0, 0, 0));
}

void FleetMissionControllerTest::_testMovedItems()
{
    QObject parent;
    const QList<MissionItem*> items{
        fleetMissionItem(0, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL, 47.0, 8.0, 400, &parent),
        fleetMissionItem(1, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL_RELATIVE_ALT, 47.0, 8.0, 20, &parent),
    };

    QObject movedParent;
    const QList<MissionItem*> moved = FleetMissionController::movedItems(items, QVector3D(10, 20, 5), &movedParent);
    QCOMPARE(moved.size(), 2);
    QVERIFY(moved.at(1) != items.at(1));
    QCOMPARE(moved.at(1)->parent(), &movedParent);

    const QGeoCoordinate original(47.0, 8.0);
    const QGeoCoordinate result(moved.at(1)->param5(), moved.at(1)->param6());
    QVERIFY2(result.distanceTo(movedBy(original, 10, 20)) < 0.05,
             qPrintable(QString::number(result.distanceTo(movedBy(original, 10, 20)))));
    QVERIFY(qAbs(original.distanceTo(result) - std::sqrt(500.0)) < 0.05);
    const double expectedAzimuth = qRadiansToDegrees(std::atan2(10.0, 20.0));
    QVERIFY2(qAbs(original.azimuthTo(result) - expectedAzimuth) < 0.5,
             qPrintable(QString::number(original.azimuthTo(result))));
    QCOMPARE(moved.at(1)->param7(), 25.0);
    QCOMPARE(moved.at(1)->command(), MAV_CMD_NAV_WAYPOINT);
    QCOMPARE(moved.at(1)->sequenceNumber(), 1);
}

void FleetMissionControllerTest::_testHomeRoiAndCommandsStay()
{
    QObject parent;
    const QList<MissionItem*> items{
        fleetMissionItem(0, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL, 47.0, 8.0, 400, &parent),
        fleetMissionItem(1, MAV_CMD_NAV_TAKEOFF, MAV_FRAME_GLOBAL_RELATIVE_ALT, 47.0, 8.0, 10, &parent),
        fleetMissionItem(2, MAV_CMD_DO_SET_ROI_LOCATION, MAV_FRAME_GLOBAL_RELATIVE_ALT, 47.001, 8.001, 0, &parent),
        fleetMissionItem(3, MAV_CMD_DO_CHANGE_SPEED, MAV_FRAME_MISSION, 0, 0, 0, &parent, 1, 5, -1),
        fleetMissionItem(4, MAV_CMD_DO_SET_ROI, MAV_FRAME_GLOBAL_RELATIVE_ALT, 47.002, 8.002, 0, &parent),
        fleetMissionItem(5, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL_RELATIVE_ALT, 47.003, 8.003, 30, &parent),
        fleetMissionItem(6, MAV_CMD_NAV_RETURN_TO_LAUNCH, MAV_FRAME_MISSION, 0, 0, 0, &parent),
    };

    const QList<MissionItem*> moved = FleetMissionController::movedItems(items, QVector3D(10, 20, 5), &parent);
    QCOMPARE(moved.size(), items.size());

    // Home, the camera targets and the items without a position stay as they are
    for (const int i : {0, 2, 3, 4, 6}) {
        QVERIFY2(sameMissionItem(moved.at(i), items.at(i)), qPrintable(QString::number(i)));
    }

    // The takeoff point and the waypoint move
    for (const int i : {1, 5}) {
        const QGeoCoordinate original(items.at(i)->param5(), items.at(i)->param6());
        const QGeoCoordinate result(moved.at(i)->param5(), moved.at(i)->param6());
        QVERIFY(result.distanceTo(movedBy(original, 10, 20)) < 0.05);
        QCOMPARE(moved.at(i)->param7(), items.at(i)->param7() + 5);
    }
}

void FleetMissionControllerTest::_testLandingKeepsAltitude()
{
    QObject parent;
    const QList<MissionItem*> items{
        fleetMissionItem(0, MAV_CMD_NAV_WAYPOINT, MAV_FRAME_GLOBAL, 47.0, 8.0, 400, &parent),
        fleetMissionItem(1, MAV_CMD_NAV_LAND, MAV_FRAME_GLOBAL_RELATIVE_ALT, 47.001, 8.001, 0, &parent),
        fleetMissionItem(2, MAV_CMD_NAV_VTOL_LAND, MAV_FRAME_GLOBAL_RELATIVE_ALT, 47.002, 8.002, 0, &parent),
        fleetMissionItem(3, MAV_CMD_NAV_PAYLOAD_PLACE, MAV_FRAME_GLOBAL_RELATIVE_ALT, 47.003, 8.003, 0, &parent),
    };

    // The vehicle descends to the ground at a landing point whatever its altitude says: only X and Y move it
    const QList<MissionItem*> moved = FleetMissionController::movedItems(items, QVector3D(10, 20, 5), &parent);
    QCOMPARE(moved.size(), items.size());
    for (const int i : {1, 2, 3}) {
        const QGeoCoordinate original(items.at(i)->param5(), items.at(i)->param6());
        const QGeoCoordinate result(moved.at(i)->param5(), moved.at(i)->param6());
        QVERIFY2(result.distanceTo(movedBy(original, 10, 20)) < 0.05, qPrintable(QString::number(i)));
        QCOMPARE(moved.at(i)->param7(), 0.0);
    }
}

void FleetMissionControllerTest::_testMinPathDistance()
{
    const QList<QVector3D> a{QVector3D(0, 0, 0), QVector3D(100, 0, 0)};
    const QList<QVector3D> parallel{QVector3D(0, 3, 0), QVector3D(100, 3, 0)};
    QVERIFY(qAbs(FleetMissionController::minPathDistance(a, parallel) - 3.0) < 0.001);

    const QList<QVector3D> crossing{QVector3D(50, -5, 0), QVector3D(50, 5, 0)};
    QVERIFY(qAbs(FleetMissionController::minPathDistance(a, crossing)) < 0.001);

    // Above the line, across it: only the height apart
    const QList<QVector3D> above{QVector3D(50, -5, 4), QVector3D(50, 5, 4)};
    QVERIFY(qAbs(FleetMissionController::minPathDistance(a, above) - 4.0) < 0.001);

    // The closest point of a polyline is a corner, not the end of a segment
    const QList<QVector3D> corner{QVector3D(-10, 12, 0), QVector3D(50, 2, 0), QVector3D(110, 12, 0)};
    QVERIFY(qAbs(FleetMissionController::minPathDistance(a, corner) - 2.0) < 0.001);
}

void FleetMissionControllerTest::_testBlockInsideRadius()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    const QGeoCoordinate home = _link(a)->homeCoordinate();
    auto plan = _makePlan(home, {home.atDistanceAndAzimuth(50, 0), home.atDistanceAndAzimuth(100, 0)});
    QVERIFY(plan);

    BeSwarmFleetSettings::instance()->setMissionOffsetMode(QStringLiteral("perVehicle"));
    _setOffset(static_cast<int>(a->id()), 0, 0, 0);
    _setOffset(static_cast<int>(b->id()), 0, 0, 1.5);

    FleetMissionController controller;
    controller.setPlan(plan.get());

    const QStringList blocks = _checkTexts(controller, QStringLiteral("block"));
    QCOMPARE(blocks.size(), 1);
    const int low = static_cast<int>(qMin(a->id(), b->id()));
    const int high = static_cast<int>(qMax(a->id(), b->id()));
    QCOMPARE(blocks.first(), QStringLiteral("Vehicle %1 and Vehicle %2 are only 1.5 m apart even flying in step: "
                                            "inside the 2 m radius")
                                 .arg(low)
                                 .arg(high));
    QCOMPARE(controller.sendCount(), 2);
    QVERIFY(!controller.canSend());

    // Far enough apart: the block goes away
    QSignalSpy rowsSpy(&controller, &FleetMissionController::rowsChanged);
    QVERIFY(rowsSpy.isValid());
    _setOffset(static_cast<int>(b->id()), 0, 0, 10);
    QVERIFY(_checkTexts(controller, QStringLiteral("block")).isEmpty());
    QVERIFY(controller.canSend());
    QVERIFY(rowsSpy.wait(TestTimeout::mediumMs()));
}

void FleetMissionControllerTest::_testBlockLandingPointsTooClose()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);
    const int low = static_cast<int>(qMin(a->id(), b->id()));
    const int high = static_cast<int>(qMax(a->id(), b->id()));

    const QGeoCoordinate home = _link(a)->homeCoordinate();
    auto plan = _makePlan(home, {home.atDistanceAndAzimuth(50, 0), home.atDistanceAndAzimuth(100, 0)});
    QVERIFY(plan);
    QVERIFY(_appendLanding(plan.get(), home.atDistanceAndAzimuth(100, 90)));

    // The default step: Z only. Both vehicles fly to the same landing point and descend there into each other.
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setMissionOffsetMode(QStringLiteral("step"));
    settings->setMissionStepX(0);
    settings->setMissionStepY(0);
    settings->setMissionStepZ(5);

    FleetMissionController controller;
    controller.setPlan(plan.get());

    const QStringList blocks = _checkTexts(controller, QStringLiteral("block"));
    QCOMPARE(blocks.size(), 1);
    QCOMPARE(blocks.first(), QStringLiteral("Vehicle %1 and Vehicle %2 land only 0 m apart: inside the 2 m radius. "
                                            "Z does not separate landing points: add an X or Y offset")
                                 .arg(low)
                                 .arg(high));
    QVERIFY(_checkTexts(controller, QStringLiteral("ok")).isEmpty());
    QVERIFY(!controller.canSend());

    // "Flies at" of the raised vehicle starts at the ground of its landing, not at Z
    for (const QVariant& row : controller.rows()) {
        const QVariantMap map = row.toMap();
        QCOMPARE(map.value(QStringLiteral("minAlt")).toDouble(), 0.0);
    }

    // An X step moves the landing points apart
    settings->setMissionStepX(3);
    QVERIFY2(_checkTexts(controller, QStringLiteral("block")).isEmpty(),
             qPrintable(_checkTexts(controller, QStringLiteral("block")).join(QLatin1Char('|'))));
    QVERIFY(controller.canSend());
}

void FleetMissionControllerTest::_testInactiveWaitsToRecalculate()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    const QGeoCoordinate home = _link(a)->homeCoordinate();
    auto plan = _makePlan(home, {home.atDistanceAndAzimuth(50, 0), home.atDistanceAndAzimuth(100, 0)});
    QVERIFY(plan);
    BeSwarmFleetSettings::instance()->setMissionOffsetMode(QStringLiteral("perVehicle"));
    _setOffset(static_cast<int>(a->id()), 0, 0, 0);
    _setOffset(static_cast<int>(b->id()), 0, 0, 10);

    FleetMissionController controller;
    QVERIFY(controller.active());
    controller.setPlan(plan.get());
    QVERIFY(_checkTexts(controller, QStringLiteral("block")).isEmpty());

    // Hidden panel: the vehicles move and the offsets change, and nothing is recalculated for it
    QSignalSpy rowsSpy(&controller, &FleetMissionController::rowsChanged);
    QVERIFY(rowsSpy.isValid());
    QSignalSpy activeSpy(&controller, &FleetMissionController::activeChanged);
    QVERIFY(activeSpy.isValid());
    controller.setActive(false);
    QCOMPARE(activeSpy.count(), 1);
    emit a->coordinateChanged(a->coordinate());
    emit b->coordinateChanged(b->coordinate());
    _setOffset(static_cast<int>(b->id()), 0, 0, 1.5);
    QVERIFY(!rowsSpy.wait(TestTimeout::shortMs()));

    // Shown again: one recalculation with everything that changed meanwhile
    controller.setActive(true);
    QCOMPARE(activeSpy.count(), 2);
    QCOMPARE(rowsSpy.count(), 1);
    QCOMPARE(_checkTexts(controller, QStringLiteral("block")).size(), 1);
}

void FleetMissionControllerTest::_testWarnPathsCross()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    // A leg to the east and back to the west
    const QGeoCoordinate home = _link(a)->homeCoordinate();
    const QGeoCoordinate start = home.atDistanceAndAzimuth(50, 0);
    auto plan = _makePlan(home, {start, start.atDistanceAndAzimuth(100, 90), start.atDistanceAndAzimuth(20, 90)});
    QVERIFY(plan);

    BeSwarmFleetSettings::instance()->setMissionOffsetMode(QStringLiteral("perVehicle"));
    _setOffset(static_cast<int>(a->id()), 0, 0, 0);
    _setOffset(static_cast<int>(b->id()), 5, 0, 0);

    FleetMissionController controller;
    controller.setPlan(plan.get());

    QVERIFY(_checkTexts(controller, QStringLiteral("block")).isEmpty());
    const QStringList warnings = _checkTexts(controller, QStringLiteral("warn"));
    QVERIFY2((warnings.size() == 1) && warnings.first().contains(QStringLiteral("paths come")) &&
                 warnings.first().endsWith(QStringLiteral("apart only while they fly in step")),
             qPrintable(warnings.join(QLatin1Char('|'))));
    QVERIFY(_checkTexts(controller, QStringLiteral("ok")).isEmpty());
    QCOMPARE(_checkTexts(controller, QStringLiteral("info")).size(), 1);
    QVERIFY(_checkTexts(controller, QStringLiteral("info")).first().startsWith(QStringLiteral("Highest: ")));
    QVERIFY(controller.canSend());

    // The moved path of each vehicle, for the map, and its profile
    QCOMPARE(controller.movedPaths().size(), 2);
    QCOMPARE(controller.profile().size(), 2);
    const QVariantMap pathB = controller.movedPaths().at((a->id() < b->id()) ? 1 : 0).toMap();
    QCOMPARE(pathB.value(QStringLiteral("vehicleId")).toUInt(), b->id());
    const QVariantList points = pathB.value(QStringLiteral("path")).toList();
    QCOMPARE(points.size(), 3);
    QVERIFY(points.first().value<QGeoCoordinate>().distanceTo(movedBy(start, 5, 0)) < 0.05);
}

void FleetMissionControllerTest::_testWarnOutsideFence()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    const QGeoCoordinate home = _link(a)->homeCoordinate();
    auto plan = _makePlan(home, {home.atDistanceAndAzimuth(50, 0), home.atDistanceAndAzimuth(50, 90)});
    QVERIFY(plan);
    plan->geoFenceController()->addInclusionPolygon(home.atDistanceAndAzimuth(200, 315),
                                                    home.atDistanceAndAzimuth(200, 135));
    QCOMPARE(plan->geoFenceController()->polygons()->count(), 1);

    BeSwarmFleetSettings::instance()->setMissionOffsetMode(QStringLiteral("perVehicle"));
    _setOffset(static_cast<int>(a->id()), 0, 0, 0);
    _setOffset(static_cast<int>(b->id()), 0, 500, 0);

    FleetMissionController controller;
    controller.setPlan(plan.get());

    const QStringList warnings = _checkTexts(controller, QStringLiteral("warn"));
    QStringList outside;
    for (const QString& warning : warnings) {
        if (warning.contains(QStringLiteral("outside the fence"))) {
            outside.append(warning);
        }
    }
    QCOMPARE(outside.size(), 2);
    for (const QString& warning : std::as_const(outside)) {
        QVERIFY2(warning.startsWith(QStringLiteral("Vehicle %1: waypoint ").arg(b->id())), qPrintable(warning));
    }
    QVERIFY(controller.canSend());

    // A second inclusion zone overlapping the first one around the north waypoint only: ArduPilot breaches outside
    // any of them, so the east waypoint of the first vehicle is now outside the fence too. The polygon is inset to
    // 3/4 of the box: it covers 40 to 120 m north and 60 m to each side.
    const QGeoCoordinate centre = home.atDistanceAndAzimuth(80, 0);
    plan->geoFenceController()->addInclusionPolygon(
        centre.atDistanceAndAzimuth(80, 270).atDistanceAndAzimuth(160.0 / 3.0, 0),
        centre.atDistanceAndAzimuth(80, 90).atDistanceAndAzimuth(160.0 / 3.0, 180));
    QCOMPARE(plan->geoFenceController()->polygons()->count(), 2);

    outside.clear();
    for (const QString& warning : _checkTexts(controller, QStringLiteral("warn"))) {
        if (warning.contains(QStringLiteral("outside the fence"))) {
            outside.append(warning);
        }
    }
    QCOMPARE(outside.size(), 3);
    QVERIFY2(outside.contains(QStringLiteral("Vehicle %1: waypoint 2 is outside the fence").arg(a->id())),
             qPrintable(outside.join(QLatin1Char('|'))));
    QVERIFY(!outside.contains(QStringLiteral("Vehicle %1: waypoint 1 is outside the fence").arg(a->id())));
}

void FleetMissionControllerTest::_testSendToFleet()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);
    Vehicle* const first = (a->id() < b->id()) ? a : b;
    Vehicle* const second = (first == a) ? b : a;

    const QGeoCoordinate home = _link(a)->homeCoordinate();
    auto plan = _makePlan(home, {home.atDistanceAndAzimuth(50, 0), home.atDistanceAndAzimuth(50, 90),
                                 home.atDistanceAndAzimuth(50, 180), home.atDistanceAndAzimuth(50, 270)});
    QVERIFY(plan);

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setMissionOffsetMode(QStringLiteral("step"));
    settings->setMissionStepX(3);
    settings->setMissionStepY(4);
    settings->setMissionStepZ(5);

    FleetMissionController controller;
    controller.setPlan(plan.get());
    QVERIFY(controller.canSend());
    QCOMPARE(controller.sendCount(), 2);

    QSignalSpy finishedSpy(&controller, &FleetMissionController::finished);
    QVERIFY(finishedSpy.isValid());
    controller.sendToFleet();
    QVERIFY(controller.busy());
    QVERIFY(!controller.canSend());

    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, TestTimeout::longMs());
    QCOMPARE(finishedSpy[0][0].toInt(), 2);
    QCOMPARE(finishedSpy[0][1].toInt(), 2);
    QVERIFY(!controller.busy());
    QCOMPARE(controller.results()->count(), 2);
    for (const Vehicle* const vehicle : {first, second}) {
        const FleetMissionResult* const result = fleetMissionResultFor(controller, static_cast<int>(vehicle->id()));
        QVERIFY(result);
        QCOMPARE(result->state(), FleetMissionResult::State::Done);
        QCOMPARE(result->itemCount(), 4);
    }
    QCOMPARE(fleetMissionResultFor(controller, static_cast<int>(second->id()))->offset(),
             (QVariantList{3.0, 4.0, 5.0}));

    // The first vehicle got the plan as it is, the second one every waypoint moved by its offset
    const QList<MissionItem*>& firstItems = first->missionManager()->missionItems();
    const QList<MissionItem*>& secondItems = second->missionManager()->missionItems();
    QCOMPARE(firstItems.size(), 5);
    QCOMPARE(secondItems.size(), firstItems.size());
    QVERIFY(sameMissionItem(secondItems.at(0), firstItems.at(0)));
    for (int i = 1; i < firstItems.size(); i++) {
        QCOMPARE(secondItems.at(i)->command(), MAV_CMD_NAV_WAYPOINT);
        const QGeoCoordinate original(firstItems.at(i)->param5(), firstItems.at(i)->param6());
        const QGeoCoordinate result(secondItems.at(i)->param5(), secondItems.at(i)->param6());
        QVERIFY(result.distanceTo(movedBy(original, 3, 4)) < 0.05);
        QVERIFY(qAbs(secondItems.at(i)->param7() - (firstItems.at(i)->param7() + 5)) < 0.01);
    }
}

void FleetMissionControllerTest::_testSkipsLostAndRetry()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const linked = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(linked);
    Vehicle* const lost = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(lost);

    const QGeoCoordinate home = _link(linked)->homeCoordinate();
    auto plan = _makePlan(home, {home.atDistanceAndAzimuth(50, 0), home.atDistanceAndAzimuth(50, 90)});
    QVERIFY(plan);
    BeSwarmFleetSettings::instance()->setMissionOffsetMode(QStringLiteral("step"));
    BeSwarmFleetSettings::instance()->setMissionStepZ(5);

    FleetMissionController controller;
    controller.setPlan(plan.get());

    _setCommLost(lost, true);
    QTRY_VERIFY_WITH_TIMEOUT(lost->vehicleLinkManager()->communicationLost(), TestTimeout::longMs());
    QCOMPARE(controller.sendCount(), 1);
    for (const QVariant& row : controller.rows()) {
        const QVariantMap map = row.toMap();
        if (map.value(QStringLiteral("vehicleId")).toUInt() == lost->id()) {
            QCOMPARE(map.value(QStringLiteral("now")).toString(), QStringLiteral("lost"));
            QVERIFY(map.value(QStringLiteral("lost")).toBool());
        }
    }

    QSignalSpy finishedSpy(&controller, &FleetMissionController::finished);
    QVERIFY(finishedSpy.isValid());
    controller.sendToFleet();
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, TestTimeout::longMs());
    QCOMPARE(finishedSpy[0][0].toInt(), 1);
    QCOMPARE(finishedSpy[0][1].toInt(), 1);

    const FleetMissionResult* const lostResult = fleetMissionResultFor(controller, static_cast<int>(lost->id()));
    QVERIFY(lostResult);
    QCOMPARE(lostResult->state(), FleetMissionResult::State::Skipped);
    QCOMPARE(lostResult->detail(), QStringLiteral("comm lost"));
    QCOMPARE(fleetMissionResultFor(controller, static_cast<int>(linked->id()))->state(),
             FleetMissionResult::State::Done);
    QVERIFY(lost->missionManager()->missionItems().size() < 2);

    _setCommLost(lost, false);
    QTRY_VERIFY_WITH_TIMEOUT(!lost->vehicleLinkManager()->communicationLost(), TestTimeout::longMs());
    controller.retry(static_cast<int>(lost->id()));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 2, TestTimeout::longMs());
    QCOMPARE(lostResult->state(), FleetMissionResult::State::Done);
    QCOMPARE(lost->missionManager()->missionItems().size(), 3);
    QCOMPARE(fleetMissionResultFor(controller, static_cast<int>(linked->id()))->state(),
             FleetMissionResult::State::Done);
}

UT_REGISTER_TEST(FleetMissionControllerTest, TestLabel::Integration, TestLabel::MissionManager)
