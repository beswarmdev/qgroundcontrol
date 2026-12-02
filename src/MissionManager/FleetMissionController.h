#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QVariantList>
#include <QtGui/QVector3D>
#include <QtQmlIntegration/QtQmlIntegration>

class MissionItem;
class PlanMasterController;
class QmlObjectListModel;
class QTimer;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetMissionControllerLog)

/// One vehicle in the outcome of FleetMissionController::sendToFleet
class FleetMissionResult : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetMissionController")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(State state READ state NOTIFY changed)
    Q_PROPERTY(int itemCount READ itemCount NOTIFY changed)
    Q_PROPERTY(QVariantList offset READ offset CONSTANT)  ///< [x, y, z]
    Q_PROPERTY(QString detail READ detail NOTIFY changed)

public:
    enum class State
    {
        Waiting,
        Sending,
        Done,
        Failed,
        Skipped
    };
    Q_ENUM(State)

    explicit FleetMissionResult(QObject* parent = nullptr);

    int vehicleId() const { return _vehicleId; }

    State state() const { return _state; }

    int itemCount() const { return _itemCount; }

    QVariantList offset() const { return _offset; }

    QString detail() const { return _detail; }

signals:
    void changed();

private:
    friend class FleetMissionController;

    int _vehicleId = 0;
    State _state = State::Waiting;
    int _itemCount = 0;
    QVariantList _offset;
    QString _detail;
};

/// Sends the mission of a plan to every target vehicle, each copy moved by the vehicle's X/Y/Z offset
class FleetMissionController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("PlanMasterController.h")
    Q_MOC_INCLUDE("QmlObjectListModel.h")
    Q_PROPERTY(PlanMasterController* plan READ plan WRITE setPlan NOTIFY planChanged)
    /// Same meaning as FleetCommandController.targetVehicleIds: empty = every connected vehicle
    Q_PROPERTY(QVariantList targetVehicleIds READ targetVehicleIds WRITE setTargetVehicleIds NOTIFY rowsChanged)
    Q_PROPERTY(bool restrictToTargets READ restrictToTargets WRITE setRestrictToTargets NOTIFY rowsChanged)
    /// [{ vehicleId, x, y, z, minAlt, maxAlt, now, nowItems, lost, flying }]
    /// now = "none" | "replaces" | "lost" | "flying"
    Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)
    /// [{ level: "block" | "warn" | "info" | "ok", text }]
    Q_PROPERTY(QVariantList checks READ checks NOTIFY rowsChanged)
    Q_PROPERTY(bool canSend READ canSend NOTIFY rowsChanged)
    Q_PROPERTY(int sendCount READ sendCount NOTIFY rowsChanged)  ///< target vehicles with a link
    /// [{ vehicleId, points: [[metres along the path, altitude], …] }] for the profile chart
    Q_PROPERTY(QVariantList profile READ profile NOTIFY rowsChanged)
    /// [{ vehicleId, path: [QGeoCoordinate, …] }] the moved path of each vehicle, for the Plan map
    Q_PROPERTY(QVariantList movedPaths READ movedPaths NOTIFY rowsChanged)
    Q_PROPERTY(QmlObjectListModel* results READ results CONSTANT)  ///< FleetMissionResult
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    /// Off while nobody looks at the checks: vehicle and plan changes then wait, and are recalculated once it is on
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
    explicit FleetMissionController(QObject* parent = nullptr);

    Q_INVOKABLE void sendToFleet();
    Q_INVOKABLE void retry(int vehicleId);

    PlanMasterController* plan() const { return _plan; }

    void setPlan(PlanMasterController* plan);

    QVariantList targetVehicleIds() const { return _targetVehicleIds; }

    void setTargetVehicleIds(const QVariantList& vehicleIds);

    bool restrictToTargets() const { return _restrictToTargets; }

    void setRestrictToTargets(bool restrict);

    QVariantList rows() const;
    QVariantList checks() const;
    bool canSend() const;
    int sendCount() const;
    QVariantList profile() const;
    QVariantList movedPaths() const;

    QmlObjectListModel* results() const { return _results; }

    bool busy() const { return _busy; }

    bool active() const { return _active; }

    void setActive(bool active);

    /// Offsets of the target vehicles, sorted by id, from BeSwarmFleetSettings (step or per vehicle)
    static QMap<int, QVector3D> offsetsFor(const QList<int>& sortedIds);
    /// Copies the items, moving the position items by east/north metres and adding up to their altitude; a landing
    /// keeps its altitude, since the vehicle descends to the ground there anyway
    static QList<MissionItem*> movedItems(const QList<MissionItem*>& items, const QVector3D& offset, QObject* parent);
    /// Closest distance between two 3D polylines (local metres)
    static double minPathDistance(const QList<QVector3D>& a, const QList<QVector3D>& b);

signals:
    void planChanged();
    void rowsChanged();
    void busyChanged();
    void activeChanged();
    void finished(int done, int total);

private:
    /// Marks rows, checks, profile and paths out of date; QML hears about it a moment later, C++ getters at once
    void _invalidate();
    void _invalidatePlan();
    void _recalculate() const;
    void _recalculateIfNeeded() const;
    QList<int> _targetIds() const;
    bool _planHasMission() const;
    QList<MissionItem*> _planItems(QObject* parent) const;
    void _connectVehicle(Vehicle* vehicle);
    void _connectFence();
    void _start(const QList<FleetMissionResult*>& results);
    void _send(FleetMissionResult* result);
    void _vehicleDone();
    void _finish();
    void _setBusy(bool busy);
    FleetMissionResult* _resultFor(int vehicleId) const;

    PlanMasterController* _plan = nullptr;  ///< Set back to nullptr when the plan is destroyed
    QVariantList _targetVehicleIds;
    bool _restrictToTargets = false;
    QmlObjectListModel* _results = nullptr;
    bool _busy = false;
    bool _active = true;
    QTimer* _notifyTimer = nullptr;
    QList<QMetaObject::Connection> _planConnections;
    QList<QMetaObject::Connection> _fenceConnections;
    QObject* _sentItemsParent = nullptr;  ///< The plan as converted by the last sendToFleet, kept for retry()
    QList<MissionItem*> _sentItems;
    QList<int> _running;                  ///< Vehicles of the send or retry in progress
    int _pending = 0;

    mutable bool _dirty = true;
    mutable bool _planDirty = true;
    mutable QObject* _planItemsParent = nullptr;
    mutable QList<MissionItem*> _planItemsCache;
    mutable QVariantList _rows;
    mutable QVariantList _checks;
    mutable QVariantList _profile;
    mutable QVariantList _movedPaths;
    mutable bool _blocked = false;
    mutable bool _hasMission = false;
    mutable int _sendCount = 0;
};
