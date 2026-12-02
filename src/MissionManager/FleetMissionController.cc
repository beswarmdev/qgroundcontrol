#include "FleetMissionController.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <memory>

#include <QtCore/QPointer>
#include <QtCore/QSet>
#include <QtCore/QTimer>
#include <QtCore/QtMath>
#include <QtPositioning/QGeoCoordinate>

#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FactGroup.h"
#include "FirmwarePlugin.h"
#include "FleetOperatorLog.h"
#include "GeoFenceController.h"
#include "MissionController.h"
#include "MissionItem.h"
#include "MissionManager.h"
#include "MissionSettingsItem.h"
#include "MultiVehicleManager.h"
#include "PlanMasterController.h"
#include "QGCFenceCircle.h"
#include "QGCFencePolygon.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"
#include "VisualMissionItem.h"

QGC_LOGGING_CATEGORY(FleetMissionControllerLog, "MissionManager.FleetMissionController")

namespace {

constexpr int kFleetMissionSendTimeoutMs = 60000;
/// How often QML hears that rows/checks changed while positions keep coming in
constexpr int kFleetMissionNotifyMs = 250;

/// Items that the offset moves: a position item in a global frame, never home (sequence 0)
bool fleetMissionMovable(const MissionItem* item)
{
    if (item->sequenceNumber() == 0) {
        return false;
    }

    switch (item->command()) {
        case MAV_CMD_NAV_WAYPOINT:
        case MAV_CMD_NAV_LOITER_UNLIM:
        case MAV_CMD_NAV_LOITER_TURNS:
        case MAV_CMD_NAV_LOITER_TIME:
        case MAV_CMD_NAV_LAND:
        case MAV_CMD_NAV_TAKEOFF:
        case MAV_CMD_NAV_LOITER_TO_ALT:
        case MAV_CMD_NAV_SPLINE_WAYPOINT:
        case MAV_CMD_NAV_VTOL_TAKEOFF:
        case MAV_CMD_NAV_VTOL_LAND:
        case MAV_CMD_NAV_PAYLOAD_PLACE:
        case MAV_CMD_DO_LAND_START:
            break;
        default:
            return false;
    }

    switch (item->frame()) {
        case MAV_FRAME_GLOBAL:
        case MAV_FRAME_GLOBAL_RELATIVE_ALT:
        case MAV_FRAME_GLOBAL_INT:
        case MAV_FRAME_GLOBAL_RELATIVE_ALT_INT:
        case MAV_FRAME_GLOBAL_TERRAIN_ALT:
        case MAV_FRAME_GLOBAL_TERRAIN_ALT_INT:
            return true;
        default:
            return false;
    }
}

bool fleetMissionHasLatLon(const MissionItem* item)
{
    return (item->param5() != 0) || (item->param6() != 0);
}

/// A point the vehicle flies through: drawn on the map and the profile and checked against the fence
bool fleetMissionFlownPoint(const MissionItem* item)
{
    return fleetMissionMovable(item) && (item->command() != MAV_CMD_DO_LAND_START) && fleetMissionHasLatLon(item);
}

/// ArduPilot flies to a landing point at the altitude it has and descends there to the ground, whatever the altitude
/// of the item says: Z does not move a landing
bool fleetMissionLanding(const MissionItem* item)
{
    switch (item->command()) {
        case MAV_CMD_NAV_LAND:
        case MAV_CMD_NAV_VTOL_LAND:
        case MAV_CMD_NAV_PAYLOAD_PLACE:
            return true;
        default:
            return false;
    }
}

bool fleetMissionAbsoluteFrame(const MissionItem* item)
{
    return (item->frame() == MAV_FRAME_GLOBAL) || (item->frame() == MAV_FRAME_GLOBAL_INT);
}

QGeoCoordinate fleetMissionMovedPoint(const QGeoCoordinate& from, const QVector3D& offset)
{
    const double east = offset.x();
    const double north = offset.y();
    const double horizontal = std::hypot(east, north);
    if (horizontal <= 0) {
        return from;
    }
    return from.atDistanceAndAzimuth(horizontal, qRadiansToDegrees(std::atan2(east, north)));
}

/// East, north and up metres of point from origin
QVector3D fleetMissionLocal(const QGeoCoordinate& origin, const QGeoCoordinate& point, double up)
{
    const double distance = origin.distanceTo(point);
    const double azimuth = qDegreesToRadians(origin.azimuthTo(point));
    return QVector3D(static_cast<float>(distance * std::sin(azimuth)), static_cast<float>(distance * std::cos(azimuth)),
                     static_cast<float>(up));
}

struct FleetMissionVec
{
    double x = 0;
    double y = 0;
    double z = 0;

    explicit FleetMissionVec(const QVector3D& v)
        : x(v.x())
        , y(v.y())
        , z(v.z())
    {}

    FleetMissionVec(double vx, double vy, double vz)
        : x(vx)
        , y(vy)
        , z(vz)
    {}

    FleetMissionVec operator-(const FleetMissionVec& o) const { return {x - o.x, y - o.y, z - o.z}; }

    FleetMissionVec operator+(const FleetMissionVec& o) const { return {x + o.x, y + o.y, z + o.z}; }

    FleetMissionVec operator*(double s) const { return {x * s, y * s, z * s}; }

    double dot(const FleetMissionVec& o) const { return (x * o.x) + (y * o.y) + (z * o.z); }

    double length() const { return std::sqrt(dot(*this)); }
};

/// Closest distance between segments p1–q1 and p2–q2 (Ericson, Real-Time Collision Detection, 5.1.9)
double fleetMissionSegmentDistance(const QVector3D& p1, const QVector3D& q1, const QVector3D& p2, const QVector3D& q2)
{
    constexpr double epsilon = 1e-12;
    const FleetMissionVec a1(p1);
    const FleetMissionVec a2(p2);
    const FleetMissionVec d1 = FleetMissionVec(q1) - a1;
    const FleetMissionVec d2 = FleetMissionVec(q2) - a2;
    const FleetMissionVec r = a1 - a2;
    const double a = d1.dot(d1);
    const double e = d2.dot(d2);
    const double f = d2.dot(r);

    double s = 0;
    double t = 0;
    if ((a <= epsilon) && (e <= epsilon)) {
        return r.length();
    }
    if (a <= epsilon) {
        t = std::clamp(f / e, 0.0, 1.0);
    } else {
        const double c = d1.dot(r);
        if (e <= epsilon) {
            s = std::clamp(-c / a, 0.0, 1.0);
        } else {
            const double b = d1.dot(d2);
            const double denominator = (a * e) - (b * b);
            s = (denominator > epsilon) ? std::clamp(((b * f) - (c * e)) / denominator, 0.0, 1.0) : 0.0;
            t = ((b * s) + f) / e;
            if (t < 0) {
                t = 0;
                s = std::clamp(-c / a, 0.0, 1.0);
            } else if (t > 1) {
                t = 1;
                s = std::clamp((b - c) / a, 0.0, 1.0);
            }
        }
    }

    return ((a1 + (d1 * s)) - (a2 + (d2 * t))).length();
}

/// Metres rounded to 0.1, without trailing zeros
QString fleetMissionMeters(double meters)
{
    return QString::number(std::round(meters * 10.0) / 10.0);
}

/// Calls done(true) when the manager reports a write without error, done(false) on an error or after the timeout
template <typename Done>
void fleetMissionWaitForSend(MissionManager* manager, QObject* context, Done done)
{
    auto* const timer = new QTimer(context);
    timer->setSingleShot(true);
    const auto finished = std::make_shared<bool>(false);
    auto finish = [timer, finished, done](bool succeeded) {
        if (*finished) {
            return;
        }
        *finished = true;
        timer->stop();
        timer->deleteLater();
        done(succeeded);
    };

    QObject::connect(
        manager, &MissionManager::sendComplete, timer, [finish](bool error) { finish(!error); },
        Qt::SingleShotConnection);
    QObject::connect(timer, &QTimer::timeout, timer, [finish]() { finish(false); });
    timer->start(kFleetMissionSendTimeoutMs);
}

}  // namespace

FleetMissionResult::FleetMissionResult(QObject* parent)
    : QObject(parent)
{}

FleetMissionController::FleetMissionController(QObject* parent)
    : QObject(parent)
    , _results(new QmlObjectListModel(this))
    , _notifyTimer(new QTimer(this))
{
    _notifyTimer->setSingleShot(true);
    _notifyTimer->setInterval(kFleetMissionNotifyMs);
    (void) connect(_notifyTimer, &QTimer::timeout, this, &FleetMissionController::rowsChanged);

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    (void) connect(settings, &BeSwarmFleetSettings::missionOffsetsChanged, this, &FleetMissionController::_invalidate);
    (void) connect(settings, &BeSwarmFleetSettings::proximityChanged, this, &FleetMissionController::_invalidate);

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    (void) connect(manager, &MultiVehicleManager::vehicleAdded, this, [this](Vehicle* vehicle) {
        _connectVehicle(vehicle);
        _invalidate();
    });
    (void) connect(manager, &MultiVehicleManager::vehicleRemoved, this, &FleetMissionController::_invalidate);
    const QmlObjectListModel* const vehicles = manager->vehicles();
    for (int i = 0; vehicles && (i < vehicles->count()); i++) {
        _connectVehicle(vehicles->value<Vehicle*>(i));
    }
}

void FleetMissionController::_connectVehicle(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    // The path of a vehicle starts where it is, and the "Now" column follows its link, flight and mission
    (void) connect(vehicle, &Vehicle::coordinateChanged, this, &FleetMissionController::_invalidate);
    (void) connect(vehicle, &Vehicle::homePositionChanged, this, &FleetMissionController::_invalidate);
    (void) connect(vehicle, &Vehicle::underwayChanged, this, &FleetMissionController::_invalidate);
    (void) connect(vehicle->vehicleLinkManager(), &VehicleLinkManager::communicationLostChanged, this,
                   &FleetMissionController::_invalidate);
    (void) connect(vehicle->missionManager(), &MissionManager::newMissionItemsAvailable, this,
                   &FleetMissionController::_invalidate);
    (void) connect(vehicle->missionManager(), &MissionManager::sendComplete, this,
                   &FleetMissionController::_invalidate);
}

void FleetMissionController::setPlan(PlanMasterController* plan)
{
    if (_plan == plan) {
        return;
    }

    for (const QMetaObject::Connection& connection : std::as_const(_planConnections)) {
        QObject::disconnect(connection);
    }
    _planConnections.clear();
    _plan = plan;

    if (_plan) {
        MissionController* const missionController = _plan->missionController();
        _planConnections.append(connect(missionController, &MissionController::visualItemsReset, this,
                                        &FleetMissionController::_invalidatePlan));
        // Every change to an item (position, altitude, added, removed) ends in these recalculation requests
        _planConnections.append(connect(missionController, &MissionController::_recalcFlightPathSegmentsSignal, this,
                                        &FleetMissionController::_invalidatePlan));
        _planConnections.append(connect(missionController, &MissionController::_recalcMissionFlightStatusSignal, this,
                                        &FleetMissionController::_invalidatePlan));

        GeoFenceController* const fenceController = _plan->geoFenceController();
        for (QmlObjectListModel* const list : {fenceController->polygons(), fenceController->circles()}) {
            _planConnections.append(connect(list, &QmlObjectListModel::countChanged, this, [this]() {
                _connectFence();
                _invalidate();
            }));
        }
        _planConnections.append(connect(_plan, &QObject::destroyed, this, [this]() {
            _plan = nullptr;
            _planConnections.clear();
            _fenceConnections.clear();
            _invalidatePlan();
            emit planChanged();
        }));
    }
    _connectFence();

    emit planChanged();
    _invalidatePlan();
}

void FleetMissionController::_connectFence()
{
    for (const QMetaObject::Connection& connection : std::as_const(_fenceConnections)) {
        QObject::disconnect(connection);
    }
    _fenceConnections.clear();
    if (!_plan) {
        return;
    }

    GeoFenceController* const fenceController = _plan->geoFenceController();
    for (int i = 0; i < fenceController->polygons()->count(); i++) {
        QGCFencePolygon* const polygon = fenceController->polygons()->value<QGCFencePolygon*>(i);
        if (polygon) {
            _fenceConnections.append(
                connect(polygon, &QGCMapPolygon::pathChanged, this, &FleetMissionController::_invalidate));
            _fenceConnections.append(
                connect(polygon, &QGCFencePolygon::inclusionChanged, this, &FleetMissionController::_invalidate));
        }
    }
    for (int i = 0; i < fenceController->circles()->count(); i++) {
        QGCFenceCircle* const circle = fenceController->circles()->value<QGCFenceCircle*>(i);
        if (circle) {
            _fenceConnections.append(
                connect(circle, &QGCMapCircle::centerChanged, this, &FleetMissionController::_invalidate));
            _fenceConnections.append(
                connect(circle->radius(), &Fact::rawValueChanged, this, &FleetMissionController::_invalidate));
            _fenceConnections.append(
                connect(circle, &QGCFenceCircle::inclusionChanged, this, &FleetMissionController::_invalidate));
        }
    }
}

void FleetMissionController::setTargetVehicleIds(const QVariantList& vehicleIds)
{
    if (_targetVehicleIds != vehicleIds) {
        _targetVehicleIds = vehicleIds;
        _dirty = true;
        if (_active) {
            emit rowsChanged();
        }
    }
}

void FleetMissionController::setRestrictToTargets(bool restrict)
{
    if (_restrictToTargets != restrict) {
        _restrictToTargets = restrict;
        _dirty = true;
        if (_active) {
            emit rowsChanged();
        }
    }
}

void FleetMissionController::setActive(bool active)
{
    if (_active == active) {
        return;
    }

    _active = active;
    if (_active) {
        // What changed while nobody looked is recalculated once, now
        _dirty = true;
        emit rowsChanged();
    } else {
        _notifyTimer->stop();
    }
    emit activeChanged();
}

void FleetMissionController::_invalidate()
{
    _dirty = true;
    if (_active && !_notifyTimer->isActive()) {
        _notifyTimer->start();
    }
}

void FleetMissionController::_invalidatePlan()
{
    _planDirty = true;
    _invalidate();
}

QVariantList FleetMissionController::rows() const
{
    _recalculateIfNeeded();
    return _rows;
}

QVariantList FleetMissionController::checks() const
{
    _recalculateIfNeeded();
    return _checks;
}

bool FleetMissionController::canSend() const
{
    _recalculateIfNeeded();
    return !_blocked && (_sendCount > 0) && _hasMission && !_busy;
}

int FleetMissionController::sendCount() const
{
    _recalculateIfNeeded();
    return _sendCount;
}

QVariantList FleetMissionController::profile() const
{
    _recalculateIfNeeded();
    return _profile;
}

QVariantList FleetMissionController::movedPaths() const
{
    _recalculateIfNeeded();
    return _movedPaths;
}

QMap<int, QVector3D> FleetMissionController::offsetsFor(const QList<int>& sortedIds)
{
    QList<int> ids = sortedIds;
    std::sort(ids.begin(), ids.end());
    ids.erase(std::unique(ids.begin(), ids.end()), ids.end());

    const BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const bool perVehicle = (settings->missionOffsetMode() == QStringLiteral("perVehicle"));
    const QVector3D step(static_cast<float>(settings->missionStepX()), static_cast<float>(settings->missionStepY()),
                         static_cast<float>(settings->missionStepZ()));

    QMap<int, QVector3D> offsets;
    for (qsizetype i = 0; i < ids.size(); i++) {
        if (perVehicle) {
            const QVariantList offset = settings->missionOffset(ids.at(i));
            offsets.insert(ids.at(i),
                           QVector3D(offset.value(0).toFloat(), offset.value(1).toFloat(), offset.value(2).toFloat()));
        } else {
            offsets.insert(ids.at(i), step * static_cast<float>(i));
        }
    }
    return offsets;
}

QList<MissionItem*> FleetMissionController::movedItems(const QList<MissionItem*>& items, const QVector3D& offset,
                                                       QObject* parent)
{
    QList<MissionItem*> moved;
    for (const MissionItem* const item : items) {
        if (!item) {
            continue;
        }

        auto* const copy = new MissionItem(*item, parent);
        if (fleetMissionMovable(copy)) {
            if (fleetMissionHasLatLon(copy)) {
                const QGeoCoordinate point =
                    fleetMissionMovedPoint(QGeoCoordinate(copy->param5(), copy->param6()), offset);
                copy->setParam5(point.latitude());
                copy->setParam6(point.longitude());
            }
            if (!fleetMissionLanding(copy)) {
                copy->setParam7(copy->param7() + offset.z());
            }
        }
        moved.append(copy);
    }
    return moved;
}

double FleetMissionController::minPathDistance(const QList<QVector3D>& a, const QList<QVector3D>& b)
{
    if (a.isEmpty() || b.isEmpty()) {
        return std::numeric_limits<double>::infinity();
    }

    // A path of one point is a segment of length zero
    const qsizetype segmentsA = qMax<qsizetype>(1, a.size() - 1);
    const qsizetype segmentsB = qMax<qsizetype>(1, b.size() - 1);
    double closest = std::numeric_limits<double>::infinity();
    for (qsizetype i = 0; i < segmentsA; i++) {
        const QVector3D& p1 = a.at(i);
        const QVector3D& q1 = a.at(qMin(i + 1, a.size() - 1));
        for (qsizetype j = 0; j < segmentsB; j++) {
            closest = qMin(closest, fleetMissionSegmentDistance(p1, q1, b.at(j), b.at(qMin(j + 1, b.size() - 1))));
        }
    }
    return closest;
}

QList<int> FleetMissionController::_targetIds() const
{
    if (_restrictToTargets && _targetVehicleIds.isEmpty()) {
        return {};
    }

    QSet<int> targets;
    for (const QVariant& vehicleId : _targetVehicleIds) {
        targets.insert(vehicleId.toInt());
    }

    QList<int> ids;
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; vehicles && (i < vehicles->count()); i++) {
        const Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle && (targets.isEmpty() || targets.contains(static_cast<int>(vehicle->id())))) {
            ids.append(static_cast<int>(vehicle->id()));
        }
    }
    std::sort(ids.begin(), ids.end());
    return ids;
}

bool FleetMissionController::_planHasMission() const
{
    if (!_plan) {
        return false;
    }

    // The first visual item is the mission settings (home)
    const QmlObjectListModel* const visualItems = _plan->missionController()->visualItems();
    return visualItems && (visualItems->count() > 1);
}

QList<MissionItem*> FleetMissionController::_planItems(QObject* parent) const
{
    QList<MissionItem*> items;
    if (!_plan) {
        return items;
    }

    // The same conversion as the normal upload: every visual item, then the end-of-mission action
    QmlObjectListModel* const visualItems = _plan->missionController()->visualItems();
    if (!visualItems || (visualItems->count() == 0)) {
        return items;
    }

    int lastSequenceNumber = 0;
    for (int i = 0; i < visualItems->count(); i++) {
        VisualMissionItem* const visualItem = visualItems->value<VisualMissionItem*>(i);
        if (visualItem) {
            lastSequenceNumber = visualItem->lastSequenceNumber();
            visualItem->appendMissionItems(items, parent);
        }
    }
    MissionSettingsItem* const settingsItem = visualItems->value<MissionSettingsItem*>(0);
    if (settingsItem) {
        (void) settingsItem->addMissionEndAction(items, lastSequenceNumber + 1, parent);
    }
    return items;
}

void FleetMissionController::_recalculateIfNeeded() const
{
    if (_dirty) {
        _recalculate();
    }
}

void FleetMissionController::_recalculate() const
{
    _dirty = false;
    if (_planDirty || !_planItemsParent) {
        delete _planItemsParent;
        _planItemsParent = new QObject(const_cast<FleetMissionController*>(this));
        _planItemsCache = _planItems(_planItemsParent);
        _planDirty = false;
    }
    const QList<MissionItem*>& base = _planItemsCache;

    _rows.clear();
    _checks.clear();
    _profile.clear();
    _movedPaths.clear();
    _blocked = false;
    _sendCount = 0;
    _hasMission = _planHasMission();

    const QList<int> ids = _targetIds();
    const QMap<int, QVector3D> offsets = offsetsFor(ids);
    const double radius = BeSwarmFleetSettings::instance()->proximityRadiusM();
    const MultiVehicleManager* const manager = MultiVehicleManager::instance();

    QList<Vehicle*> vehicles;
    for (const int id : ids) {
        vehicles.append(manager->getVehicleById(static_cast<quint32>(id)));
    }

    // Heights are compared in AMSL from the home of each vehicle, or with every home at the same height when one of
    // them is not known
    bool homesKnown = !vehicles.isEmpty();
    for (Vehicle* const vehicle : std::as_const(vehicles)) {
        const QGeoCoordinate home = vehicle ? vehicle->homePosition() : QGeoCoordinate();
        if (!home.isValid() || std::isnan(home.altitude())) {
            homesKnown = false;
        }
    }
    const double planHomeAmsl = (!base.isEmpty() && !std::isnan(base.first()->param7())) ? base.first()->param7() : 0;

    QGeoCoordinate origin;
    for (const MissionItem* const item : base) {
        if (fleetMissionFlownPoint(item)) {
            origin = QGeoCoordinate(item->param5(), item->param6());
            break;
        }
    }

    QList<QList<QVector3D>> paths;
    QList<QList<QGeoCoordinate>> landingPoints;
    double highest = qQNaN();
    int highestId = 0;
    QStringList fenceWarnings;
    QList<const QGCFencePolygon*> inclusionPolygons;
    QList<QGCFenceCircle*> inclusionCircles;
    if (_plan) {
        GeoFenceController* const fenceController = _plan->geoFenceController();
        for (int i = 0; i < fenceController->polygons()->count(); i++) {
            const QGCFencePolygon* const polygon = fenceController->polygons()->value<QGCFencePolygon*>(i);
            if (polygon && polygon->inclusion()) {
                inclusionPolygons.append(polygon);
            }
        }
        for (int i = 0; i < fenceController->circles()->count(); i++) {
            QGCFenceCircle* const circle = fenceController->circles()->value<QGCFenceCircle*>(i);
            if (circle && circle->inclusion()) {
                inclusionCircles.append(circle);
            }
        }
    }
    // ArduPilot breaches as soon as the vehicle leaves any of the inclusion zones
    const auto insideFence = [&inclusionPolygons, &inclusionCircles](const QGeoCoordinate& point) {
        for (const QGCFencePolygon* const polygon : inclusionPolygons) {
            if (!polygon->containsCoordinate(point)) {
                return false;
            }
        }
        for (QGCFenceCircle* const circle : inclusionCircles) {
            if (circle->center().distanceTo(point) > circle->radius()->rawValue().toDouble()) {
                return false;
            }
        }
        return true;
    };

    for (qsizetype index = 0; index < ids.size(); index++) {
        const int id = ids.at(index);
        Vehicle* const vehicle = vehicles.at(index);
        const QVector3D offset = offsets.value(id);
        const bool lost = !vehicle || vehicle->vehicleLinkManager()->communicationLost();
        const bool flying = vehicle && vehicle->underway();
        if (!lost) {
            _sendCount++;
        }

        int nowItems = 0;
        if (vehicle) {
            nowItems = static_cast<int>(vehicle->missionManager()->missionItems().count());
            if ((nowItems > 0) && vehicle->firmwarePlugin()->sendHomePositionToVehicle()) {
                nowItems--;  // home
            }
        }
        QString now = QStringLiteral("none");
        if (lost) {
            now = QStringLiteral("lost");
        } else if (flying) {
            now = QStringLiteral("flying");
        } else if (nowItems > 0) {
            now = QStringLiteral("replaces");
        }

        const double homeAmsl = homesKnown ? vehicle->homePosition().altitude() : 0;
        const auto up = [homesKnown, homeAmsl, planHomeAmsl](const MissionItem* item, double altitude) {
            if (fleetMissionAbsoluteFrame(item)) {
                return homesKnown ? altitude : (altitude - planHomeAmsl);
            }
            return homeAmsl + altitude;
        };

        QList<QVector3D> path;
        QList<QGeoCoordinate> landings;
        QVariantList profilePoints;
        QVariantList mapPath;
        double minAlt = qQNaN();
        double maxAlt = qQNaN();
        double along = 0;
        double previousAltitude = qQNaN();
        QGeoCoordinate previous;
        for (const MissionItem* const item : base) {
            if (!fleetMissionFlownPoint(item)) {
                continue;
            }

            const QGeoCoordinate point = fleetMissionMovedPoint(QGeoCoordinate(item->param5(), item->param6()), offset);
            const bool landing = fleetMissionLanding(item);
            // A landing ends on the ground (home height), which no Z raises
            const double groundAltitude = fleetMissionAbsoluteFrame(item) ? (homesKnown ? homeAmsl : planHomeAmsl) : 0;
            const double altitude = landing ? groundAltitude : (item->param7() + offset.z());
            if (path.isEmpty() && vehicle && origin.isValid()) {
                // From where the vehicle is (or its home) straight up to the height of the first item
                QGeoCoordinate start = vehicle->coordinate();
                if (!start.isValid()) {
                    start = vehicle->homePosition();
                }
                if (start.isValid()) {
                    double startUp = homesKnown ? homeAmsl : 0;
                    if (flying) {
                        const Fact* const relative =
                            vehicle->vehicleFactGroup()->getFact(QStringLiteral("altitudeRelative"));
                        startUp += relative ? relative->rawValue().toDouble() : 0;
                    }
                    path.append(fleetMissionLocal(origin, start, startUp));
                    path.append(fleetMissionLocal(origin, start, up(item, altitude)));
                }
            }
            if (origin.isValid()) {
                if (landing && !path.isEmpty()) {
                    // It flies to the landing point at the height it has, then descends there
                    path.append(fleetMissionLocal(origin, point, path.last().z()));
                }
                path.append(fleetMissionLocal(origin, point, up(item, altitude)));
            }

            if (previous.isValid()) {
                along += previous.distanceTo(point);
            }
            previous = point;
            if (landing && !std::isnan(previousAltitude)) {
                profilePoints.append(QVariant(QVariantList{along, previousAltitude}));
            }
            profilePoints.append(QVariant(QVariantList{along, altitude}));
            previousAltitude = altitude;
            mapPath.append(QVariant::fromValue(QGeoCoordinate(point.latitude(), point.longitude(), altitude)));
            minAlt = std::isnan(minAlt) ? altitude : qMin(minAlt, altitude);
            maxAlt = std::isnan(maxAlt) ? altitude : qMax(maxAlt, altitude);
            if (landing) {
                landings.append(point);
            }

            if ((!inclusionPolygons.isEmpty() || !inclusionCircles.isEmpty()) && !insideFence(point)) {
                fenceWarnings.append(
                    tr("Vehicle %1: waypoint %2 is outside the fence").arg(id).arg(item->sequenceNumber()));
            }
        }
        paths.append(path);
        landingPoints.append(landings);

        if (!std::isnan(maxAlt) && (std::isnan(highest) || (maxAlt > highest))) {
            highest = maxAlt;
            highestId = id;
        }

        _rows.append(QVariantMap{
            {QStringLiteral("vehicleId"), id},
            {QStringLiteral("x"), static_cast<double>(offset.x())},
            {QStringLiteral("y"), static_cast<double>(offset.y())},
            {QStringLiteral("z"), static_cast<double>(offset.z())},
            {QStringLiteral("minAlt"), std::isnan(minAlt) ? QVariant() : QVariant(minAlt)},
            {QStringLiteral("maxAlt"), std::isnan(maxAlt) ? QVariant() : QVariant(maxAlt)},
            {QStringLiteral("now"), now},
            {QStringLiteral("nowItems"), nowItems},
            {QStringLiteral("lost"), lost},
            {QStringLiteral("flying"), flying},
        });
        if (_hasMission) {
            _profile.append(QVariantMap{{QStringLiteral("vehicleId"), id}, {QStringLiteral("points"), profilePoints}});
            _movedPaths.append(QVariantMap{{QStringLiteral("vehicleId"), id}, {QStringLiteral("path"), mapPath}});
        }
    }

    // Offsets closer than the radius put two vehicles in each other's sphere even when they fly in step
    QSet<QPair<int, int>> blockedPairs;
    for (qsizetype i = 0; i < ids.size(); i++) {
        for (qsizetype j = i + 1; j < ids.size(); j++) {
            const double apart = (offsets.value(ids.at(i)) - offsets.value(ids.at(j))).length();
            if (apart < radius) {
                blockedPairs.insert(qMakePair(ids.at(i), ids.at(j)));
                _checks.append(QVariantMap{
                    {QStringLiteral("level"), QStringLiteral("block")},
                    {QStringLiteral("text"),
                     tr("Vehicle %1 and Vehicle %2 are only %3 m apart even flying in step: inside the %4 m radius")
                         .arg(ids.at(i))
                         .arg(ids.at(j))
                         .arg(fleetMissionMeters(apart), fleetMissionMeters(radius))},
                });
            }
        }
    }

    // Every vehicle descends to the ground at its landing point, so landing points closer than the radius put two
    // vehicles in each other's sphere whatever Z keeps them apart in the air
    for (qsizetype i = 0; i < ids.size(); i++) {
        for (qsizetype j = i + 1; j < ids.size(); j++) {
            const QList<QGeoCoordinate>& landingsA = landingPoints.at(i);
            const QList<QGeoCoordinate>& landingsB = landingPoints.at(j);
            double apart = std::numeric_limits<double>::infinity();
            for (qsizetype k = 0; k < qMin(landingsA.size(), landingsB.size()); k++) {
                apart = qMin(apart, landingsA.at(k).distanceTo(landingsB.at(k)));
            }
            if (apart < radius) {
                blockedPairs.insert(qMakePair(ids.at(i), ids.at(j)));
                _checks.append(QVariantMap{
                    {QStringLiteral("level"), QStringLiteral("block")},
                    {QStringLiteral("text"), tr("Vehicle %1 and Vehicle %2 land only %3 m apart: inside the %4 m "
                                                "radius. Z does not separate landing points: add an X or Y offset")
                                                 .arg(ids.at(i))
                                                 .arg(ids.at(j))
                                                 .arg(fleetMissionMeters(apart), fleetMissionMeters(radius))},
                });
            }
        }
    }
    _blocked = !blockedPairs.isEmpty();

    if (!_hasMission) {
        return;
    }

    bool pathWarned = false;
    double closestPaths = std::numeric_limits<double>::infinity();
    for (qsizetype i = 0; i < ids.size(); i++) {
        for (qsizetype j = i + 1; j < ids.size(); j++) {
            const double apart = minPathDistance(paths.at(i), paths.at(j));
            if (std::isinf(apart)) {
                continue;
            }
            closestPaths = qMin(closestPaths, apart);
            if ((apart < radius) && !blockedPairs.contains(qMakePair(ids.at(i), ids.at(j)))) {
                pathWarned = true;
                _checks.append(QVariantMap{
                    {QStringLiteral("level"), QStringLiteral("warn")},
                    {QStringLiteral("text"),
                     tr("Vehicle %1 and Vehicle %2 paths come %3 m close: apart only while they fly in step")
                         .arg(ids.at(i))
                         .arg(ids.at(j))
                         .arg(fleetMissionMeters(apart))},
                });
            }
        }
    }

    for (const QString& warning : std::as_const(fenceWarnings)) {
        _checks.append(
            QVariantMap{{QStringLiteral("level"), QStringLiteral("warn")}, {QStringLiteral("text"), warning}});
    }

    if (!_blocked && !pathWarned && !std::isinf(closestPaths)) {
        _checks.append(QVariantMap{
            {QStringLiteral("level"), QStringLiteral("ok")},
            {QStringLiteral("text"), tr("Paths stay at least %1 m apart, even if a vehicle falls behind")
                                         .arg(fleetMissionMeters(closestPaths))},
        });
    }

    if (!std::isnan(highest)) {
        _checks.append(QVariantMap{
            {QStringLiteral("level"), QStringLiteral("info")},
            {QStringLiteral("text"), tr("Highest: %1 m (Vehicle %2)").arg(fleetMissionMeters(highest)).arg(highestId)},
        });
    }
}

FleetMissionResult* FleetMissionController::_resultFor(int vehicleId) const
{
    for (int i = 0; i < _results->count(); i++) {
        auto* const result = qobject_cast<FleetMissionResult*>(_results->get(i));
        if (result && (result->vehicleId() == vehicleId)) {
            return result;
        }
    }
    return nullptr;
}

void FleetMissionController::_setBusy(bool busy)
{
    if (_busy != busy) {
        _busy = busy;
        emit busyChanged();
        // canSend depends on it
        _invalidate();
    }
}

void FleetMissionController::sendToFleet()
{
    if (!canSend()) {
        qCDebug(FleetMissionControllerLog) << "nothing sent: blocked, busy, no mission or no vehicle with a link";
        return;
    }

    const QList<int> ids = _targetIds();
    const QMap<int, QVector3D> offsets = offsetsFor(ids);

    // The plan as it is now; retry() sends the same items
    delete _sentItemsParent;
    _sentItemsParent = new QObject(this);
    _sentItems = _planItems(_sentItemsParent);

    _results->clearAndDeleteContents();
    QList<FleetMissionResult*> results;
    for (const int id : ids) {
        auto* const result = new FleetMissionResult(_results);
        const QVector3D offset = offsets.value(id);
        result->_vehicleId = id;
        result->_offset = {static_cast<double>(offset.x()), static_cast<double>(offset.y()),
                           static_cast<double>(offset.z())};
        _results->append(result);
        results.append(result);
    }

    _start(results);
}

void FleetMissionController::retry(int vehicleId)
{
    if (_busy || _sentItems.isEmpty()) {
        return;
    }

    FleetMissionResult* const result = _resultFor(vehicleId);
    if (result && ((result->state() == FleetMissionResult::State::Failed) ||
                   (result->state() == FleetMissionResult::State::Skipped))) {
        _start({result});
    }
}

void FleetMissionController::_start(const QList<FleetMissionResult*>& results)
{
    _running.clear();
    for (const FleetMissionResult* const result : results) {
        _running.append(result->vehicleId());
    }
    _pending = static_cast<int>(results.size());
    _setBusy(true);

    for (FleetMissionResult* const result : results) {
        result->_state = FleetMissionResult::State::Waiting;
        result->_detail.clear();
        emit result->changed();
    }
    for (FleetMissionResult* const result : results) {
        _send(result);
    }
}

void FleetMissionController::_send(FleetMissionResult* result)
{
    Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(result->vehicleId()));
    if (!vehicle) {
        result->_state = FleetMissionResult::State::Failed;
        result->_detail = tr("Vehicle disconnected");
        emit result->changed();
        _vehicleDone();
        return;
    }
    if (vehicle->vehicleLinkManager()->communicationLost()) {
        result->_state = FleetMissionResult::State::Skipped;
        result->_detail = tr("comm lost");
        emit result->changed();
        _vehicleDone();
        return;
    }

    MissionManager* const manager = vehicle->missionManager();
    if (manager->inProgress()) {
        result->_state = FleetMissionResult::State::Failed;
        result->_detail = tr("Another mission transfer is in progress");
        emit result->changed();
        _vehicleDone();
        return;
    }

    const QVariantList offset = result->offset();
    const QVector3D movement(offset.value(0).toFloat(), offset.value(1).toFloat(), offset.value(2).toFloat());
    // The mission manager takes the items over
    const QList<MissionItem*> items = movedItems(_sentItems, movement, vehicle);
    result->_itemCount = static_cast<int>(qMax<qsizetype>(0, items.size() - 1));
    result->_state = FleetMissionResult::State::Sending;
    emit result->changed();

    const QPointer<FleetMissionResult> guard(result);
    fleetMissionWaitForSend(manager, this, [this, guard](bool succeeded) {
        if (guard) {
            guard->_state = succeeded ? FleetMissionResult::State::Done : FleetMissionResult::State::Failed;
            if (!succeeded) {
                guard->_detail = tr("The vehicle did not accept the mission");
            }
            emit guard->changed();
        }
        _vehicleDone();
    });
    manager->writeMissionItems(items);
}

void FleetMissionController::_vehicleDone()
{
    _pending--;
    if (_pending <= 0) {
        _finish();
    }
}

void FleetMissionController::_finish()
{
    int done = 0;
    int total = 0;
    for (int i = 0; i < _results->count(); i++) {
        const auto* const result = qobject_cast<FleetMissionResult*>(_results->get(i));
        if (!result || (result->state() == FleetMissionResult::State::Skipped)) {
            continue;
        }
        total++;
        if (result->state() == FleetMissionResult::State::Done) {
            done++;
        }
    }

    _setBusy(false);
    qCDebug(FleetMissionControllerLog) << "done:" << done << "total:" << total;
    FleetOperatorLog::instance()->record(QStringLiteral("Fleet mission"), _running,
                                         tr("%1 of %2 vehicles").arg(done).arg(total));
    emit finished(done, total);
}
