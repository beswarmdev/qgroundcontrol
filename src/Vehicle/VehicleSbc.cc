#include "VehicleSbc.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include <QtCore/QByteArray>
#include <QtCore/QTimer>

#include "AppMessages.h"
#include "BeSwarmFleetSettings.h"
#include "FleetOperatorLog.h"
#include "QGCLoggingCategory.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(VehicleSbcLog, "Vehicle.VehicleSbc")

namespace {

QString sbcFieldText(const char* field, size_t size)
{
    return QString::fromLatin1(field, qstrnlen(field, size));
}

}  // namespace

VehicleSbc::VehicleSbc(Vehicle* vehicle)
    : QObject(vehicle)
    , _vehicle(vehicle)
    , _lostTimer(new QTimer(this))
{
    _lostTimer->setSingleShot(true);
    _lostTimer->setInterval(kLostTimeoutMs);
    connect(_lostTimer, &QTimer::timeout, this, [this]() { _setState(State::Lost); });

    connect(BeSwarmFleetSettings::instance(), &BeSwarmFleetSettings::sbcChanged, this, &VehicleSbc::_updateLogUrl);
    _logUrl = BeSwarmFleetSettings::instance()->sbcLogUrl(_vehicle->id(), _hostname);
}

void VehicleSbc::handleMessage(const mavlink_message_t& message)
{
    if (message.compid != MAV_COMP_ID_ONBOARD_COMPUTER) {
        return;
    }

    switch (message.msgid) {
        case MAVLINK_MSG_ID_HEARTBEAT:
            _handleHeartbeat(message);
            break;
        case MAVLINK_MSG_ID_ONBOARD_COMPUTER_STATUS:
            _handleComputerStatus(message);
            break;
        case MAVLINK_MSG_ID_COMPONENT_INFORMATION_BASIC:
            _handleComponentInformation(message);
            break;
        default:
            break;
    }
}

void VehicleSbc::_handleHeartbeat(const mavlink_message_t& message)
{
    mavlink_heartbeat_t heartbeat{};
    mavlink_msg_heartbeat_decode(&message, &heartbeat);

    State state = State::Idle;
    switch (heartbeat.system_status) {
        case MAV_STATE_ACTIVE:
            state = State::Running;
            break;
        case MAV_STATE_CRITICAL:
        case MAV_STATE_EMERGENCY:
        case MAV_STATE_FLIGHT_TERMINATION:
            state = State::Error;
            break;
        default:
            break;
    }

    _lostTimer->start();
    _setState(state);
}

void VehicleSbc::_handleComputerStatus(const mavlink_message_t& message)
{
    mavlink_onboard_computer_status_t status{};
    mavlink_msg_onboard_computer_status_decode(&message, &status);

    double temperature = std::numeric_limits<double>::quiet_NaN();
    bool coreTemperatureFound = false;
    for (const int8_t core : status.temperature_core) {
        if (core != INT8_MAX) {
            temperature = coreTemperatureFound ? std::max(temperature, static_cast<double>(core)) : core;
            coreTemperatureFound = true;
        }
    }
    if (!coreTemperatureFound && (status.temperature_board != INT8_MAX)) {
        temperature = status.temperature_board;
    }
    _cpuTemperatureC = temperature;

    int loadSum = 0;
    int loadCount = 0;
    for (const uint8_t core : status.cpu_cores) {
        if (core != UINT8_MAX) {
            loadSum += core;
            loadCount++;
        }
    }
    _cpuLoadPct = (loadCount > 0) ? qRound(static_cast<double>(loadSum) / loadCount) : -1;

    const bool ramKnown =
        (status.ram_total != 0) && (status.ram_total != UINT32_MAX) && (status.ram_usage != UINT32_MAX);
    _ramUsedMiB = ramKnown ? static_cast<int>(status.ram_usage) : -1;
    _ramTotalMiB = ramKnown ? static_cast<int>(status.ram_total) : -1;

    const bool diskKnown = (status.storage_total[0] != 0) && (status.storage_total[0] != UINT32_MAX) &&
                           (status.storage_usage[0] != UINT32_MAX);
    _diskUsedPct = diskKnown ? qRound(status.storage_usage[0] * 100.0 / status.storage_total[0]) : -1;

    _uptimeSec = static_cast<int>(status.uptime / 1000);

    emit statusChanged();
}

void VehicleSbc::_handleComponentInformation(const mavlink_message_t& message)
{
    mavlink_component_information_basic_t info{};
    mavlink_msg_component_information_basic_decode(&message, &info);

    _softwareVersion = sbcFieldText(info.software_version, sizeof(info.software_version));
    _hostname = sbcFieldText(info.model_name, sizeof(info.model_name));
    _serialNumber = sbcFieldText(info.serial_number, sizeof(info.serial_number));
    _logUrl = BeSwarmFleetSettings::instance()->sbcLogUrl(_vehicle->id(), _hostname);

    emit infoChanged();
}

void VehicleSbc::_updateLogUrl()
{
    _logUrl = BeSwarmFleetSettings::instance()->sbcLogUrl(_vehicle->id(), _hostname);
    emit infoChanged();
}

void VehicleSbc::_setState(State state)
{
    if (_state != state) {
        _state = state;
        emit stateChanged();
    }
}

void VehicleSbc::setLastMessage(const QString& text)
{
    if (_lastMessage != text) {
        _lastMessage = text;
        emit lastMessageChanged();
    }
}

void VehicleSbc::startScript()
{
    _sendCommand(CommandStart, MAV_CMD_USER_1);
}

void VehicleSbc::stopScript()
{
    _sendCommand(CommandStop, MAV_CMD_USER_2);
}

void VehicleSbc::restartScript()
{
    _sendCommand(CommandRestart, MAV_CMD_USER_3);
}

void VehicleSbc::reboot()
{
    _sendCommand(CommandReboot, MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN, 0.0f, 0.0f, 1.0f);
}

void VehicleSbc::_sendCommand(CommandKind kind, MAV_CMD command, float param1, float param2, float param3)
{
    const VehicleTypes::MavCmdAckHandlerInfo_t handlerInfo = {&VehicleSbc::_commandResultHandler,
                                                              &_commandContexts[kind], nullptr, nullptr};
    _vehicle->sendMavCommandWithHandler(&handlerInfo, MAV_COMP_ID_ONBOARD_COMPUTER, command, param1, param2, param3);
}

void VehicleSbc::_commandResultHandler(void* resultHandlerData, int compId, const mavlink_command_ack_t& ack,
                                       VehicleTypes::MavCmdResultFailureCode_t failureCode)
{
    Q_UNUSED(compId);

    const CommandContext* const context = static_cast<const CommandContext*>(resultHandlerData);
    context->sbc->_commandFinished(
        QString::fromLatin1(context->name),
        (failureCode == VehicleTypes::MavCmdResultCommandResultOnly) && (ack.result == MAV_RESULT_ACCEPTED));
}

void VehicleSbc::_commandFinished(const QString& command, bool accepted)
{
    qCDebug(VehicleSbcLog) << "command:" << command << "accepted:" << accepted;

    const QString action = (command == QStringLiteral("reboot")) ? QStringLiteral("SBC: reboot")
                                                                 : QStringLiteral("SBC: %1 script").arg(command);
    FleetOperatorLog::instance()->record(action, {static_cast<int>(_vehicle->id())},
                                         accepted ? QStringLiteral("accepted") : QStringLiteral("failed"));

    if (!accepted) {
        QGC::showAppMessage(tr("Vehicle %1 SBC did not accept: %2").arg(_vehicle->id()).arg(command));
    }
    emit commandFinished(command, accepted);
}
