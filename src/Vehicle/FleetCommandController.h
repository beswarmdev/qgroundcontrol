#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariantList>
#include <QtCore/QVariantMap>
#include <QtQmlIntegration/QtQmlIntegration>

class QTimer;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetCommandControllerLog)

/// Sends RTL, Land, Hold, a flight mode, Takeoff, Start mission, Reboot or Force Arm to the connected vehicles and
/// tracks the result per vehicle.
class FleetCommandController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(Command activeCommand READ activeCommand NOTIFY activeCommandChanged)
    Q_PROPERTY(QVariantMap vehicleStatus READ vehicleStatus NOTIFY vehicleStatusChanged)
    Q_PROPERTY(double takeoffAltitude READ takeoffAltitude CONSTANT)
    /// Vehicle ids the fleet commands go to; empty = every connected vehicle
    Q_PROPERTY(
        QVariantList targetVehicleIds READ targetVehicleIds WRITE setTargetVehicleIds NOTIFY targetVehicleIdsChanged)
    /// With this on, an empty targetVehicleIds means no vehicle instead of every vehicle: no command is sent
    Q_PROPERTY(bool restrictToTargets READ restrictToTargets WRITE setRestrictToTargets NOTIFY restrictToTargetsChanged)
    /// Delay between vehicles for Takeoff and Land; 0 = all together
    Q_PROPERTY(int staggerIntervalMs READ staggerIntervalMs WRITE setStaggerIntervalMs NOTIFY staggerIntervalMsChanged)

public:
    explicit FleetCommandController(QObject* parent = nullptr);
    ~FleetCommandController() override;

    enum class Command
    {
        None,
        RTL,
        Land,
        Takeoff,
        Reboot,
        ForceArm,
        Hold,
        SetMode,
        StartMission
    };
    Q_ENUM(Command)

    enum class VehicleState
    {
        Pending,
        Succeeded,
        Failed,
        Unsupported,
        Skipped,
        Cancelled
    };
    Q_ENUM(VehicleState)

    /// Where a takeoff is, or where it stopped when it failed
    enum class TakeoffStep
    {
        None,
        Mode,
        Arm,
        Climb,
        Start  ///< MAV_CMD_MISSION_START sent, waiting for the mission mode
    };
    Q_ENUM(TakeoffStep)

    Q_INVOKABLE void rtlAll();
    Q_INVOKABLE void landAll();
    Q_INVOKABLE void takeoffAll();
    Q_INVOKABLE void rebootAll();
    /// Force arms the listed vehicles (ids as numbers); the others are left out of the command
    Q_INVOKABLE void forceArmVehicles(const QVariantList& vehicleIds);
    Q_INVOKABLE void cancel();
    /// Stops the command in progress and forgets its status; used when every vehicle is about to be forgotten
    Q_INVOKABLE void cancelForRestart();
    Q_INVOKABLE void holdAll();
    Q_INVOKABLE void setModeAll(const QString& mode);
    /// Starts the mission of the listed vehicles (ids as numbers), the ones its confirmation showed as starting; any
    /// other target vehicle is skipped, whatever its state is now
    Q_INVOKABLE void startMissionAll(const QVariantList& vehicleIds);
    /// Flight modes every connected target vehicle has, in the order of the vehicle with the lowest id
    Q_INVOKABLE QStringList commonFlightModes() const;
    /// Mission items the vehicle with this id holds (missionManager()->missionItems().count()); 0 when unknown
    Q_INVOKABLE int missionItemCount(int vehicleId) const;
    /// True while the last command (Takeoff, Start mission, Force arm) is arming the vehicle or has started it, which
    /// it may not show as underway yet: HOLD stops it too
    Q_INVOKABLE bool isTakingOff(int vehicleId) const;

    bool busy() const { return _busy; }

    Command activeCommand() const { return _activeCommand; }

    QVariantMap vehicleStatus() const { return _vehicleStatus; }

    double takeoffAltitude() const { return kTakeoffAltitudeMeters; }

    QVariantList targetVehicleIds() const { return _targetVehicleIds; }

    void setTargetVehicleIds(const QVariantList& vehicleIds);

    bool restrictToTargets() const { return _restrictToTargets; }

    void setRestrictToTargets(bool restrict);

    int staggerIntervalMs() const { return _staggerIntervalMs; }

    void setStaggerIntervalMs(int intervalMs);

    static constexpr int kMinAttempts = 1;
    static constexpr int kMaxAttempts = 20;
    static constexpr int kMinIntervalSec = 1;
    static constexpr int kMaxIntervalSec = 60;
    static constexpr double kTakeoffAltitudeMeters = 5.0;
    static constexpr int kTakeoffStepTimeoutMs = 5000;
    static constexpr int kTakeoffClimbTimeoutMs = 15000;
    static constexpr int kRebootTimeoutMs = 6000;
    static constexpr int kForceArmTimeoutMs = 5000;
    static constexpr int kStartMissionStepTimeoutMs = 5000;

signals:
    void busyChanged();
    void activeCommandChanged();
    void vehicleStatusChanged();
    void targetVehicleIdsChanged();
    void restrictToTargetsChanged();
    void staggerIntervalMsChanged();
    void finished(FleetCommandController::Command command);

private:
    struct VehicleEntry
    {
        QPointer<Vehicle> vehicle;
        QString targetMode;
        VehicleState state = VehicleState::Pending;
        int attempt = 0;
        bool confirmed = false;
        QString detail;           ///< Why the vehicle was skipped or is unsupported
        bool fromGround = false;  ///< Start mission: arms and sends MAV_CMD_MISSION_START instead of switching mode
        TakeoffStep step = TakeoffStep::None;
        QTimer* stepTimer = nullptr;
        QTimer* startTimer = nullptr;   ///< Staggered commands: starts this vehicle later
        qint64 startsAtMs = 0;          ///< Staggered commands: when startTimer fires, in ms since the epoch
        QTimer* resendTimer = nullptr;  ///< Staggered Land: resends counted from the start of this vehicle
        QMetaObject::Connection modeConnection;
        QList<QMetaObject::Connection> connections;
    };

    void _start(Command command, const QSet<quint32>& chosenIds = {}, const QString& mode = {});
    VehicleEntry _classify(Command command, Vehicle* vehicle, bool armingSent, bool takingOff,
                           const QString& mode) const;
    /// The arming of a takeoff, mission start or force arm went out, and the command has not finished with it
    bool _armingSent(const VehicleEntry& entry) const;
    /// _armingSent, or armed and past the climb or the mission start
    bool _takingOff(const VehicleEntry& entry) const;
    void _begin(quint32 id);
    void _sendAttempt(quint32 id);
    void _attemptWindowElapsed();
    void _attemptElapsedFor(quint32 id);
    void _beginStaggered(quint32 id);
    QSet<quint32> _targetIds() const;
    void _flightModeChanged(quint32 id, const QString& mode);
    void _takeoffProgress(quint32 id);
    void _enterTakeoffStep(quint32 id, TakeoffStep step);
    TakeoffStep _stepAfterArm() const;
    void _missionStartResult(quint32 id, int command, int ackResult);
    void _startStepTimer(quint32 id, int timeoutMs);
    void _stepTimedOut(quint32 id);
    void _vehicleRemoved(Vehicle* vehicle);
    void _resolve(quint32 id, VehicleState state);
    void _disconnectEntry(VehicleEntry& entry);
    void _settle();
    void _publish();
    void _updateBusy();
    void _releaseEntries();
    void _record(const QString& result);
    void _recordFinished();
    static QString _commandName(Command command, const QString& mode = {});
    /// Mode changes that go out "Send N times, every N s"
    static bool _resends(Command command);
    QString _actionText() const;

    bool _busy = false;
    Command _activeCommand = Command::None;
    QString _activeMode;  ///< The mode of SetMode
    QVariantMap _vehicleStatus;
    QVariantList _targetVehicleIds;
    bool _restrictToTargets = false;
    int _staggerIntervalMs = 0;
    QMap<quint32, VehicleEntry> _entries;
    QTimer* _attemptTimer = nullptr;
    int _maxAttempts = 0;
    bool _staggered = false;
};
