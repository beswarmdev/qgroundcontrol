#include "FleetCommandController.h"

#include <algorithm>

#include <QtCore/QDateTime>
#include <QtCore/QSet>
#include <QtCore/QTimer>

#include "AppMessages.h"
#include "Fact.h"
#include "FleetOperatorLog.h"
#include "FlyViewSettings.h"
#include "MissionManager.h"
#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"
#include "VehicleReadiness.h"
#include "VehicleSupports.h"

QGC_LOGGING_CATEGORY(FleetCommandControllerLog, "Vehicle.FleetCommandController")

namespace {

/// Home and at least one mission item
constexpr int kStartMissionMinItems = 2;

int fleetCommandMissionItemCount(Vehicle* vehicle)
{
    if (!vehicle || !vehicle->missionManager()) {
        return 0;
    }
    return static_cast<int>(vehicle->missionManager()->missionItems().count());
}

}  // namespace

FleetCommandController::FleetCommandController(QObject* parent)
    : QObject(parent)
    , _attemptTimer(new QTimer(this))
{
    _attemptTimer->setSingleShot(true);
    (void) connect(_attemptTimer, &QTimer::timeout, this, &FleetCommandController::_attemptWindowElapsed);
    (void) connect(MultiVehicleManager::instance(), &MultiVehicleManager::vehicleRemoved, this,
                   &FleetCommandController::_vehicleRemoved);
}

FleetCommandController::~FleetCommandController()
{
    _releaseEntries();
}

void FleetCommandController::rtlAll()
{
    _start(Command::RTL);
}

void FleetCommandController::landAll()
{
    _start(Command::Land);
}

void FleetCommandController::takeoffAll()
{
    _start(Command::Takeoff);
}

void FleetCommandController::rebootAll()
{
    _start(Command::Reboot);
}

void FleetCommandController::forceArmVehicles(const QVariantList& vehicleIds)
{
    const MultiVehicleManager* const manager = MultiVehicleManager::instance();
    QSet<quint32> chosen;
    for (const QVariant& vehicleId : vehicleIds) {
        const quint32 id = vehicleId.toUInt();
        if (manager->getVehicleById(id)) {
            chosen.insert(id);
        }
    }

    if (chosen.isEmpty()) {
        qCDebug(FleetCommandControllerLog) << "force arm: no vehicle chosen";
        return;
    }

    _start(Command::ForceArm, chosen);
}

void FleetCommandController::holdAll()
{
    _start(Command::Hold);
}

void FleetCommandController::setModeAll(const QString& mode)
{
    if (mode.isEmpty()) {
        qCDebug(FleetCommandControllerLog) << "set mode: no mode chosen";
        return;
    }

    _start(Command::SetMode, {}, mode);
}

void FleetCommandController::startMissionAll(const QVariantList& vehicleIds)
{
    QSet<quint32> confirmed;
    for (const QVariant& vehicleId : vehicleIds) {
        confirmed.insert(vehicleId.toUInt());
    }

    _start(Command::StartMission, confirmed);
}

QStringList FleetCommandController::commonFlightModes() const
{
    if (_restrictToTargets && _targetVehicleIds.isEmpty()) {
        return {};
    }

    const QSet<quint32> targets = _targetIds();
    QList<Vehicle*> linked;
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; vehicles && (i < vehicles->count()); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle && (targets.isEmpty() || targets.contains(vehicle->id())) &&
            !vehicle->vehicleLinkManager()->communicationLost()) {
            linked.append(vehicle);
        }
    }
    if (linked.isEmpty()) {
        return {};
    }

    std::sort(linked.begin(), linked.end(), [](const Vehicle* a, const Vehicle* b) { return a->id() < b->id(); });
    QStringList modes = linked.first()->flightModes();
    for (qsizetype i = 1; i < linked.size(); i++) {
        const QStringList others = linked.at(i)->flightModes();
        modes.removeIf([&others](const QString& mode) { return !others.contains(mode); });
    }
    return modes;
}

int FleetCommandController::missionItemCount(int vehicleId) const
{
    if (vehicleId <= 0) {
        return 0;
    }
    return fleetCommandMissionItemCount(
        MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(vehicleId)));
}

bool FleetCommandController::isTakingOff(int vehicleId) const
{
    const auto it = _entries.constFind(static_cast<quint32>(vehicleId));
    return (it != _entries.cend()) && _takingOff(*it);
}

bool FleetCommandController::_armingSent(const VehicleEntry& entry) const
{
    const bool sent = (entry.step == TakeoffStep::Arm) || (entry.step == TakeoffStep::Climb) ||
                      (entry.step == TakeoffStep::Start) || (_activeCommand == Command::ForceArm);
    return sent && ((entry.state == VehicleState::Pending) || (entry.state == VehicleState::Cancelled));
}

bool FleetCommandController::_takingOff(const VehicleEntry& entry) const
{
    // Past its climb or mission start, an armed vehicle may still be on the ground, spinning up
    const bool started = ((entry.step == TakeoffStep::Climb) || (entry.step == TakeoffStep::Start)) &&
                         (entry.state == VehicleState::Succeeded) && entry.vehicle && entry.vehicle->armed();
    return started || _armingSent(entry);
}

void FleetCommandController::setTargetVehicleIds(const QVariantList& vehicleIds)
{
    if (_targetVehicleIds != vehicleIds) {
        _targetVehicleIds = vehicleIds;
        emit targetVehicleIdsChanged();
    }
}

void FleetCommandController::setRestrictToTargets(bool restrict)
{
    if (_restrictToTargets != restrict) {
        _restrictToTargets = restrict;
        emit restrictToTargetsChanged();
    }
}

void FleetCommandController::setStaggerIntervalMs(int intervalMs)
{
    if (_staggerIntervalMs != intervalMs) {
        _staggerIntervalMs = intervalMs;
        emit staggerIntervalMsChanged();
    }
}

void FleetCommandController::cancel()
{
    if (!_busy) {
        return;
    }

    _attemptTimer->stop();
    for (VehicleEntry& entry : _entries) {
        if (entry.state == VehicleState::Pending) {
            entry.state = VehicleState::Cancelled;
            _disconnectEntry(entry);
        }
    }

    _record(tr("stopped"));
    _publish();
    _updateBusy();
}

void FleetCommandController::cancelForRestart()
{
    if (_busy) {
        _record(tr("stopped by Restart All"));
    }

    _releaseEntries();
    _publish();
    _updateBusy();
    if (_activeCommand != Command::None) {
        _activeCommand = Command::None;
        emit activeCommandChanged();
    }
}

void FleetCommandController::_start(Command command, const QSet<quint32>& chosenIds, const QString& mode)
{
    if (_restrictToTargets && _targetVehicleIds.isEmpty()) {
        qCDebug(FleetCommandControllerLog) << "command:" << command << "ignored: no vehicle in the chosen target";
        QGC::showAppMessage(tr("No vehicle in the chosen target."));
        return;
    }

    // A takeoff which gets replaced may have sent the arming already, which a still disarmed vehicle does not show yet,
    // or started a vehicle that is not underway yet
    QSet<quint32> arming;
    QSet<quint32> takingOff;
    for (auto it = _entries.cbegin(); it != _entries.cend(); ++it) {
        if (_armingSent(*it)) {
            arming.insert(it.key());
        }
        if (_takingOff(*it)) {
            takingOff.insert(it.key());
        }
    }

    // A command in progress is replaced without reporting it as finished
    if (_busy) {
        _record(tr("replaced by %1").arg(_commandName(command, mode)));
    }
    _releaseEntries();

    const bool resends = _resends(command);
    _maxAttempts = 1;
    if (resends) {
        FlyViewSettings* const settings = SettingsManager::instance()->flyViewSettings();
        _maxAttempts = settings
                           ? qBound(kMinAttempts, settings->fleetCommandAttempts()->rawValue().toInt(), kMaxAttempts)
                           : kMinAttempts;
        const int intervalSec =
            settings ? qBound(kMinIntervalSec, settings->fleetCommandIntervalSec()->rawValue().toInt(), kMaxIntervalSec)
                     : kMinIntervalSec;
        _attemptTimer->setInterval(intervalSec * 1000);
    }

    const QSet<quint32> targets = _targetIds();
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; vehicles && (i < vehicles->count()); i++) {
        Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        const bool leftOut = (command == Command::ForceArm) && vehicle && !chosenIds.contains(vehicle->id());
        const bool notTargeted = vehicle && !targets.isEmpty() && !targets.contains(vehicle->id());
        if (vehicle && !leftOut && !notTargeted) {
            VehicleEntry entry =
                _classify(command, vehicle, arming.contains(vehicle->id()), takingOff.contains(vehicle->id()), mode);
            // A start that its confirmation did not show is not sent, even when the vehicle could start now
            if ((command == Command::StartMission) && (entry.state == VehicleState::Pending) &&
                !chosenIds.contains(vehicle->id())) {
                entry.state = VehicleState::Skipped;
                entry.attempt = 0;
                entry.fromGround = false;
                entry.detail = tr("not confirmed");
            }
            _entries.insert(vehicle->id(), entry);
        }
    }

    const bool commandChanged = (_activeCommand != command);
    _activeCommand = command;
    _activeMode = mode;

    // Only Takeoff, Start mission and Land go one vehicle after the other; the first one starts at once
    _staggered = (_staggerIntervalMs > 0) &&
                 ((command == Command::Takeoff) || (command == Command::StartMission) || (command == Command::Land));

    int position = 0;
    const QList<quint32> ids = _entries.keys();
    for (const quint32 id : ids) {
        const auto it = _entries.find(id);
        if ((it == _entries.end()) || (it->state != VehicleState::Pending)) {
            continue;
        }

        if (_staggered && (position > 0)) {
            it->attempt = 0;
            it->startTimer = new QTimer(this);
            it->startTimer->setSingleShot(true);
            (void) connect(it->startTimer, &QTimer::timeout, this, [this, id]() { _beginStaggered(id); });
            it->startTimer->start(position * _staggerIntervalMs);
            it->startsAtMs = QDateTime::currentMSecsSinceEpoch() + (static_cast<qint64>(position) * _staggerIntervalMs);
        } else {
            _begin(id);
        }
        position++;
    }

    _publish();
    if (commandChanged) {
        emit activeCommandChanged();
    }
    _updateBusy();

    if (_busy) {
        if (resends && !_staggered) {
            _attemptTimer->start();
        }
    } else {
        _recordFinished();
        emit finished(command);
    }
}

QString FleetCommandController::_commandName(Command command, const QString& mode)
{
    switch (command) {
        case Command::RTL:
            return QStringLiteral("RTL");
        case Command::Land:
            return QStringLiteral("Land");
        case Command::Takeoff:
            return QStringLiteral("Takeoff %1 m").arg(kTakeoffAltitudeMeters);
        case Command::Reboot:
            return QStringLiteral("Reboot");
        case Command::ForceArm:
            return QStringLiteral("Force arm");
        case Command::Hold:
            return QStringLiteral("Hold");
        case Command::SetMode:
            return QStringLiteral("Mode %1").arg(mode);
        case Command::StartMission:
            return QStringLiteral("Start mission");
        case Command::None:
            break;
    }
    return {};
}

bool FleetCommandController::_resends(Command command)
{
    return (command == Command::RTL) || (command == Command::Land) || (command == Command::Hold) ||
           (command == Command::SetMode);
}

QString FleetCommandController::_actionText() const
{
    QString action = _commandName(_activeCommand, _activeMode);
    if (!action.isEmpty() && _staggered) {
        action += QStringLiteral(" (one by one, %1 s)").arg(_staggerIntervalMs / 1000.0);
    }
    return action;
}

void FleetCommandController::_record(const QString& result)
{
    const QString action = _actionText();
    if (action.isEmpty()) {
        return;
    }

    QList<int> ids;
    for (auto it = _entries.cbegin(); it != _entries.cend(); ++it) {
        ids.append(static_cast<int>(it.key()));
    }

    FleetOperatorLog::instance()->record(action, ids, result);
}

void FleetCommandController::_recordFinished()
{
    int confirmed = 0;
    int total = 0;
    for (const VehicleEntry& entry : std::as_const(_entries)) {
        if (entry.state != VehicleState::Skipped) {
            total++;
        }
        if (entry.state == VehicleState::Succeeded) {
            confirmed++;
        }
    }

    _record(tr("%1 of %2 confirmed").arg(confirmed).arg(total));
}

FleetCommandController::VehicleEntry FleetCommandController::_classify(Command command, Vehicle* vehicle,
                                                                       bool armingSent, bool takingOff,
                                                                       const QString& mode) const
{
    VehicleEntry entry;
    entry.vehicle = vehicle;

    if (command == Command::Reboot) {
        // Every vehicle gets it, armed or not
        entry.attempt = 1;
        return entry;
    }

    if (command == Command::ForceArm) {
        if (vehicle->armed()) {
            entry.state = VehicleState::Skipped;
        } else {
            entry.attempt = 1;
        }
        return entry;
    }

    if (command == Command::Takeoff) {
        if (!vehicle->supports()->guidedTakeoffWithAltitude()) {
            entry.state = VehicleState::Unsupported;
        } else if (vehicle->airborne()) {
            entry.state = VehicleState::Skipped;
        } else {
            entry.attempt = 1;
        }
        return entry;
    }

    if (command == Command::StartMission) {
        // Unlike a mode change, a mission start that may arrive later is not sent at all
        if (vehicle->vehicleLinkManager()->communicationLost()) {
            entry.state = VehicleState::Skipped;
            entry.detail = tr("comm lost");
        } else if (fleetCommandMissionItemCount(vehicle) < kStartMissionMinItems) {
            entry.state = VehicleState::Skipped;
            entry.detail = tr("no mission");
        } else if (vehicle->missionFlightMode().isEmpty()) {
            entry.state = VehicleState::Unsupported;
            entry.detail = tr("no mission mode");
        } else {
            entry.attempt = 1;
            entry.fromGround = !vehicle->underway();
        }
        return entry;
    }

    if (command == Command::SetMode) {
        entry.targetMode = mode;
        if (!vehicle->flightModes().contains(mode)) {
            entry.state = VehicleState::Unsupported;
            entry.detail = tr("no %1 mode").arg(mode);
        } else if (vehicle->flightMode() == mode) {
            entry.state = VehicleState::Skipped;
            entry.detail = tr("already in %1").arg(mode);
        }
        return entry;
    }

    if (command == Command::Hold) {
        entry.targetMode = vehicle->pauseFlightMode();
        if (entry.targetMode.isEmpty()) {
            entry.state = VehicleState::Unsupported;
            entry.detail = tr("no hold mode");
        } else if (!vehicle->underway() && !takingOff) {
            entry.state = VehicleState::Skipped;
            entry.detail = tr("not flying");
        } else {
            entry.confirmed = (vehicle->flightMode() == entry.targetMode);
        }
        return entry;
    }

    entry.targetMode = (command == Command::Land) ? vehicle->landFlightMode() : vehicle->rtlFlightMode();
    if (entry.targetMode.isEmpty()) {
        entry.state = VehicleState::Unsupported;
    } else if (!vehicle->armed() && !armingSent) {
        entry.state = VehicleState::Skipped;
    } else {
        // A vehicle that is already in the target mode still gets every send
        entry.confirmed = (vehicle->flightMode() == entry.targetMode);
    }
    return entry;
}

void FleetCommandController::_begin(quint32 id)
{
    const auto it = _entries.find(id);
    if ((it == _entries.end()) || !it->vehicle) {
        return;
    }

    Vehicle* const vehicle = it->vehicle;
    if (_activeCommand == Command::Reboot) {
        // A vehicle which accepts the reboot closes its links, which removes it from the vehicle list
        vehicle->rebootVehicle();
        _startStepTimer(id, kRebootTimeoutMs);
    } else if (_activeCommand == Command::ForceArm) {
        it->connections.append(connect(vehicle, &Vehicle::armedChanged, this, [this, id](bool armed) {
            if (armed) {
                _resolve(id, VehicleState::Succeeded);
                _settle();
            }
        }));
        // Sent once, never retried
        vehicle->forceArm();
        _startStepTimer(id, kForceArmTimeoutMs);
    } else if ((_activeCommand == Command::Takeoff) || (_activeCommand == Command::StartMission)) {
        it->connections.append(
            connect(vehicle, &Vehicle::flightModeChanged, this, [this, id]() { _takeoffProgress(id); }));
        it->connections.append(connect(vehicle, &Vehicle::armedChanged, this, [this, id]() { _takeoffProgress(id); }));
        it->connections.append(
            connect(vehicle, &Vehicle::airborneChanged, this, [this, id]() { _takeoffProgress(id); }));
        if (_activeCommand == Command::StartMission) {
            it->connections.append(connect(vehicle, &Vehicle::mavCommandResult, this,
                                           [this, id](quint32, int, int command, int ackResult, int) {
                                               _missionStartResult(id, command, ackResult);
                                           }));
        }
        // A vehicle in the air only switches to the mission mode
        const bool flying = (_activeCommand == Command::StartMission) && !it->fromGround;
        _enterTakeoffStep(id, flying ? TakeoffStep::Start : TakeoffStep::Mode);
    } else {
        it->modeConnection = connect(vehicle, &Vehicle::flightModeChanged, this,
                                     [this, id](const QString& mode) { _flightModeChanged(id, mode); });
        _sendAttempt(id);
    }
}

void FleetCommandController::_sendAttempt(quint32 id)
{
    const auto it = _entries.find(id);
    if (it == _entries.end()) {
        return;
    }

    it->attempt++;
    qCDebug(FleetCommandControllerLog) << "vehicle:" << id << "command:" << _activeCommand << "attempt:" << it->attempt
                                       << "/" << _maxAttempts;

    Vehicle* const vehicle = it->vehicle;
    if (vehicle) {
        vehicle->setFlightMode(it->targetMode);
    }

    if (_staggered) {
        if (!it->resendTimer) {
            it->resendTimer = new QTimer(this);
            it->resendTimer->setSingleShot(true);
            (void) connect(it->resendTimer, &QTimer::timeout, this, [this, id]() {
                _attemptElapsedFor(id);
                _settle();
            });
        }
        it->resendTimer->start(_attemptTimer->interval());
    }
}

void FleetCommandController::_beginStaggered(quint32 id)
{
    const auto it = _entries.find(id);
    if ((it == _entries.end()) || (it->state != VehicleState::Pending)) {
        return;
    }

    it->startsAtMs = 0;
    // A vehicle whose link went while it waited for its turn gets no mission start, as when it was lost from the start
    if ((_activeCommand == Command::StartMission) && it->vehicle &&
        it->vehicle->vehicleLinkManager()->communicationLost()) {
        it->detail = tr("comm lost");
        _resolve(id, VehicleState::Skipped);
        _settle();
        return;
    }
    if ((_activeCommand == Command::Takeoff) || (_activeCommand == Command::StartMission)) {
        it->attempt = 1;
    }
    _begin(id);
    // A vehicle in the air that is already in the mission mode is done at once
    _settle();
}

QSet<quint32> FleetCommandController::_targetIds() const
{
    QSet<quint32> targets;
    for (const QVariant& vehicleId : _targetVehicleIds) {
        targets.insert(vehicleId.toUInt());
    }
    return targets;
}

void FleetCommandController::_attemptWindowElapsed()
{
    const QList<quint32> ids = _entries.keys();
    for (const quint32 id : ids) {
        _attemptElapsedFor(id);
    }

    _settle();
}

void FleetCommandController::_attemptElapsedFor(quint32 id)
{
    const auto it = _entries.find(id);
    if ((it == _entries.end()) || (it->state != VehicleState::Pending)) {
        return;
    }

    if (!it->vehicle) {
        _disconnectEntry(*it);
        _entries.erase(it);
        return;
    }

    it->confirmed = (it->vehicle->flightMode() == it->targetMode);
    if (it->attempt < _maxAttempts) {
        _sendAttempt(id);
    } else if (it->confirmed) {
        _resolve(id, VehicleState::Succeeded);
    } else {
        qCWarning(FleetCommandControllerLog)
            << "vehicle:" << id << "command:" << _activeCommand << "failed after" << it->attempt << "attempts";
        _resolve(id, VehicleState::Failed);
    }
}

void FleetCommandController::_flightModeChanged(quint32 id, const QString& mode)
{
    const auto it = _entries.find(id);
    if ((it == _entries.end()) || (it->state != VehicleState::Pending)) {
        return;
    }

    it->confirmed = (mode == it->targetMode);
    if (it->confirmed && (it->attempt >= _maxAttempts)) {
        _resolve(id, VehicleState::Succeeded);
    }
    _settle();
}

void FleetCommandController::_takeoffProgress(quint32 id)
{
    const auto it = _entries.find(id);
    if ((it == _entries.end()) || (it->state != VehicleState::Pending) || !it->vehicle) {
        return;
    }

    switch (it->step) {
        case TakeoffStep::Mode:
            if (it->vehicle->flightMode() == it->targetMode) {
                _enterTakeoffStep(id, TakeoffStep::Arm);
            }
            break;
        case TakeoffStep::Arm:
            if (it->vehicle->armed()) {
                _enterTakeoffStep(id, _stepAfterArm());
            }
            break;
        case TakeoffStep::Climb:
            if (it->vehicle->airborne()) {
                _resolve(id, VehicleState::Succeeded);
            }
            break;
        case TakeoffStep::Start:
            if (it->vehicle->flightMode() == it->targetMode) {
                _resolve(id, VehicleState::Succeeded);
            }
            break;
        case TakeoffStep::None:
            break;
    }

    _settle();
}

FleetCommandController::TakeoffStep FleetCommandController::_stepAfterArm() const
{
    return (_activeCommand == Command::StartMission) ? TakeoffStep::Start : TakeoffStep::Climb;
}

void FleetCommandController::_missionStartResult(quint32 id, int command, int ackResult)
{
    const auto it = _entries.find(id);
    if ((command != MAV_CMD_MISSION_START) || (it == _entries.end()) || (it->state != VehicleState::Pending) ||
        (it->step != TakeoffStep::Start)) {
        return;
    }

    // Anything but an accepted ack waits for the mission mode until the step times out
    if (ackResult == MAV_RESULT_ACCEPTED) {
        _resolve(id, VehicleState::Succeeded);
        _settle();
    }
}

void FleetCommandController::_enterTakeoffStep(quint32 id, TakeoffStep step)
{
    const auto it = _entries.find(id);
    if ((it == _entries.end()) || !it->vehicle) {
        return;
    }

    Vehicle* const vehicle = it->vehicle;
    it->step = step;
    switch (step) {
        case TakeoffStep::Mode: {
            // The firmware plugin names the mode its own takeoff arms in, so nothing here depends on the autopilot
            const VehicleReadiness* const readiness = vehicle->readiness();
            const QString armMode = readiness ? readiness->takeoffArmFlightMode() : QString();
            if (armMode.isEmpty() || (vehicle->flightMode() == armMode)) {
                _enterTakeoffStep(id, TakeoffStep::Arm);
                return;
            }
            it->targetMode = armMode;
            vehicle->setFlightMode(armMode);
            _startStepTimer(id, kTakeoffStepTimeoutMs);
            break;
        }
        case TakeoffStep::Arm:
            if (vehicle->armed()) {
                _enterTakeoffStep(id, _stepAfterArm());
                return;
            }
            // Arming is sent once, never retried
            vehicle->setArmed(true, false);
            _startStepTimer(id, kTakeoffStepTimeoutMs);
            break;
        case TakeoffStep::Climb:
            vehicle->guidedModeTakeoff(kTakeoffAltitudeMeters);
            _startStepTimer(id, kTakeoffClimbTimeoutMs);
            break;
        case TakeoffStep::Start:
            it->targetMode = vehicle->missionFlightMode();
            if (it->fromGround) {
                // Armed in the takeoff mode, the mission takes over from there (like the firmware's own start)
                vehicle->sendMavCommand(vehicle->defaultComponentId(), MAV_CMD_MISSION_START, false);
            } else if (vehicle->flightMode() == it->targetMode) {
                _resolve(id, VehicleState::Succeeded);
                return;
            } else {
                vehicle->setFlightMode(it->targetMode);
            }
            _startStepTimer(id, kStartMissionStepTimeoutMs);
            break;
        case TakeoffStep::None:
            break;
    }
}

void FleetCommandController::_startStepTimer(quint32 id, int timeoutMs)
{
    const auto it = _entries.find(id);
    if (it == _entries.end()) {
        return;
    }

    if (!it->stepTimer) {
        it->stepTimer = new QTimer(this);
        it->stepTimer->setSingleShot(true);
        (void) connect(it->stepTimer, &QTimer::timeout, this, [this, id]() { _stepTimedOut(id); });
    }
    it->stepTimer->start(timeoutMs);
}

void FleetCommandController::_stepTimedOut(quint32 id)
{
    const auto it = _entries.find(id);
    if ((it == _entries.end()) || (it->state != VehicleState::Pending)) {
        return;
    }

    if (_activeCommand == Command::Reboot) {
        qCWarning(FleetCommandControllerLog) << "vehicle:" << id << "command:" << _activeCommand
                                             << "failed: still connected after" << kRebootTimeoutMs << "ms";
    } else if (_activeCommand == Command::ForceArm) {
        qCWarning(FleetCommandControllerLog) << "vehicle:" << id << "command:" << _activeCommand
                                             << "failed: not armed after" << kForceArmTimeoutMs << "ms";
    } else {
        qCWarning(FleetCommandControllerLog)
            << "vehicle:" << id << "command:" << _activeCommand << "failed at step" << it->step;
    }
    _resolve(id, VehicleState::Failed);
    _settle();
}

void FleetCommandController::_vehicleRemoved(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    const auto it = _entries.find(vehicle->id());
    if ((it == _entries.end()) || (it->vehicle != vehicle)) {
        return;
    }

    if ((_activeCommand == Command::Reboot) && (it->state == VehicleState::Pending)) {
        // The vehicle comes back with the same id after the restart, so its row stays to show the result
        _resolve(it.key(), VehicleState::Succeeded);
    } else {
        _disconnectEntry(*it);
        _entries.erase(it);
    }
    _settle();
}

void FleetCommandController::_resolve(quint32 id, VehicleState state)
{
    const auto it = _entries.find(id);
    if (it == _entries.end()) {
        return;
    }

    it->state = state;
    _disconnectEntry(*it);
}

void FleetCommandController::_disconnectEntry(VehicleEntry& entry)
{
    QObject::disconnect(entry.modeConnection);
    for (const QMetaObject::Connection& connection : std::as_const(entry.connections)) {
        QObject::disconnect(connection);
    }
    entry.connections.clear();

    for (QTimer** timer : {&entry.stepTimer, &entry.startTimer, &entry.resendTimer}) {
        if (*timer) {
            (*timer)->stop();
            (*timer)->deleteLater();
            *timer = nullptr;
        }
    }
}

void FleetCommandController::_settle()
{
    const bool wasBusy = _busy;

    _publish();
    _updateBusy();

    if (!_busy) {
        _attemptTimer->stop();
        if (wasBusy) {
            _recordFinished();
            emit finished(_activeCommand);
        }
    } else if (_resends(_activeCommand) && !_staggered && !_attemptTimer->isActive()) {
        _attemptTimer->start();
    }
}

void FleetCommandController::_publish()
{
    QVariantMap status;
    for (auto it = _entries.cbegin(); it != _entries.cend(); ++it) {
        status.insert(QString::number(it.key()), QVariantMap{
                                                     {QStringLiteral("state"), static_cast<int>(it->state)},
                                                     {QStringLiteral("attempt"), it->attempt},
                                                     {QStringLiteral("maxAttempts"), _maxAttempts},
                                                     {QStringLiteral("confirmed"), it->confirmed},
                                                     {QStringLiteral("step"), static_cast<int>(it->step)},
                                                     {QStringLiteral("startsAtMs"), it->startsAtMs},
                                                     {QStringLiteral("detail"), it->detail},
                                                 });
    }

    _vehicleStatus = status;
    emit vehicleStatusChanged();
}

void FleetCommandController::_updateBusy()
{
    bool pending = false;
    for (const VehicleEntry& entry : std::as_const(_entries)) {
        if (entry.state == VehicleState::Pending) {
            pending = true;
            break;
        }
    }

    if (_busy != pending) {
        _busy = pending;
        emit busyChanged();
    }
}

void FleetCommandController::_releaseEntries()
{
    _attemptTimer->stop();
    for (VehicleEntry& entry : _entries) {
        _disconnectEntry(entry);
    }
    _entries.clear();
}
