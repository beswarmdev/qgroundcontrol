#pragma once

#include <cmath>

#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtQmlIntegration/QtQmlIntegration>

#include "QGCMAVLink.h"
#include "VehicleTypes.h"

class QTimer;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(VehicleSbcLog)

/// The single-board computer (SBC) of a vehicle: MAVLink component 191 on the vehicle's system id
class VehicleSbc : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by Vehicle")
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(double cpuTemperatureC READ cpuTemperatureC NOTIFY statusChanged)  ///< NaN when unknown
    Q_PROPERTY(int cpuLoadPct READ cpuLoadPct NOTIFY statusChanged)               ///< -1 when unknown
    Q_PROPERTY(int ramUsedMiB READ ramUsedMiB NOTIFY statusChanged)               ///< -1 when unknown
    Q_PROPERTY(int ramTotalMiB READ ramTotalMiB NOTIFY statusChanged)             ///< -1 when unknown
    Q_PROPERTY(int diskUsedPct READ diskUsedPct NOTIFY statusChanged)             ///< -1 when unknown
    Q_PROPERTY(int uptimeSec READ uptimeSec NOTIFY statusChanged)                 ///< -1 when unknown
    Q_PROPERTY(QString softwareVersion READ softwareVersion NOTIFY infoChanged)
    Q_PROPERTY(QString hostname READ hostname NOTIFY infoChanged)
    Q_PROPERTY(QString serialNumber READ serialNumber NOTIFY infoChanged)
    Q_PROPERTY(QString logUrl READ logUrl NOTIFY infoChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY lastMessageChanged)

public:
    enum class State
    {
        None,
        Idle,
        Running,
        Error,
        Lost
    };
    Q_ENUM(State)

    explicit VehicleSbc(Vehicle* vehicle);

    /// Messages whose source component is MAV_COMP_ID_ONBOARD_COMPUTER
    void handleMessage(const mavlink_message_t& message);
    void setLastMessage(const QString& text);

    Q_INVOKABLE void startScript();
    Q_INVOKABLE void stopScript();
    Q_INVOKABLE void restartScript();
    Q_INVOKABLE void reboot();

    State state() const { return _state; }

    double cpuTemperatureC() const { return _cpuTemperatureC; }

    int cpuLoadPct() const { return _cpuLoadPct; }

    int ramUsedMiB() const { return _ramUsedMiB; }

    int ramTotalMiB() const { return _ramTotalMiB; }

    int diskUsedPct() const { return _diskUsedPct; }

    int uptimeSec() const { return _uptimeSec; }

    QString softwareVersion() const { return _softwareVersion; }

    QString hostname() const { return _hostname; }

    QString serialNumber() const { return _serialNumber; }

    QString logUrl() const { return _logUrl; }

    QString lastMessage() const { return _lastMessage; }

    static constexpr int kLostTimeoutMs = 5000;

signals:
    void stateChanged();
    void statusChanged();
    void infoChanged();
    void lastMessageChanged();
    void commandFinished(const QString& command, bool accepted);

private:
    enum CommandKind
    {
        CommandStart,
        CommandStop,
        CommandRestart,
        CommandReboot,
        CommandCount
    };

    struct CommandContext
    {
        VehicleSbc* sbc;
        const char* name;
    };

    void _handleHeartbeat(const mavlink_message_t& message);
    void _handleComputerStatus(const mavlink_message_t& message);
    void _handleComponentInformation(const mavlink_message_t& message);
    void _updateLogUrl();
    void _setState(State state);
    void _sendCommand(CommandKind kind, MAV_CMD command, float param1 = 0.0f, float param2 = 0.0f, float param3 = 0.0f);
    void _commandFinished(const QString& command, bool accepted);
    static void _commandResultHandler(void* resultHandlerData, int compId, const mavlink_command_ack_t& ack,
                                      VehicleTypes::MavCmdResultFailureCode_t failureCode);

    Vehicle* _vehicle = nullptr;
    QTimer* _lostTimer = nullptr;
    CommandContext _commandContexts[CommandCount] = {
        {this, "start"}, {this, "stop"}, {this, "restart"}, {this, "reboot"}};
    State _state = State::None;
    double _cpuTemperatureC = std::nan("");
    int _cpuLoadPct = -1;
    int _ramUsedMiB = -1;
    int _ramTotalMiB = -1;
    int _diskUsedPct = -1;
    int _uptimeSec = -1;
    QString _softwareVersion;
    QString _hostname;
    QString _serialNumber;
    QString _logUrl;
    QString _lastMessage;
};
