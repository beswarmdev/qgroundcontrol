#pragma once

#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtCore/QtNumeric>
#include <QtPositioning/QGeoCoordinate>

/// What happened in one fleet flight; fed by FleetFlightRecorder, read back from JSON for the summary
class FleetFlightLog
{
public:
    struct VehicleSample
    {
        QGeoCoordinate coordinate;
        double altitudeRelative = qQNaN();
        double distanceToHome = qQNaN();
        double batteryPct = qQNaN();
        double voltage = qQNaN();
        int missionIndex = -1;
        int missionCount = 0;
        double linkLossPct = 0;
    };

    enum class Level
    {
        Info,
        Warning,
        Error
    };

    void vehicleArmed(int vehicleId, qint64 ms);
    void vehicleDisarmed(int vehicleId, qint64 ms, bool landed);
    void vehicleSample(int vehicleId, qint64 ms, const VehicleSample& sample);
    void vehicleMode(int vehicleId, qint64 ms, const QString& mode);
    void vehicleCommLost(int vehicleId, qint64 ms);
    void vehicleCommRegained(int vehicleId, qint64 ms);
    void vehicleWarning(int vehicleId, qint64 ms, int severity, const QString& text);  ///< severity <= 4
    void proximity(int vehicleA, int vehicleB, qint64 ms, double distance);
    /// Two vehicles seen this far apart; keeps the closest approach of each vehicle and of the flight, alert or not
    void closestApproach(int vehicleA, int vehicleB, qint64 ms, double distance);
    void operatorCommand(qint64 ms, const QString& action, const QString& result);

    bool active() const;  ///< some vehicle with a link is armed
    /// No vehicle with a link is armed, and none of the armed vehicles without one lost it less than kCommLostGraceMs
    /// before nowMs: the flight is over
    bool over(qint64 nowMs) const;
    /// When the wait for the armed vehicles without a link ends: their latest loss plus kCommLostGraceMs; -1 when no
    /// armed vehicle is without a link
    qint64 graceEndMs() const;
    QJsonObject toJson(bool incomplete) const;
    static QString csv(const QJsonObject& flight);

    /// An armed vehicle that lost its link keeps the flight open this long, in case its link comes back
    static constexpr qint64 kCommLostGraceMs = 60000;

private:
    struct ModeSegment
    {
        QString mode;
        qint64 startMs = 0;
        qint64 endMs = -1;  ///< -1 while the mode lasts
    };

    struct VehicleRecord
    {
        bool flew = false;  ///< armed at some point of this flight
        bool armed = false;
        bool lost = false;
        bool landed = false;
        bool tookOff = false;        ///< in the stretch since the last arming
        qint64 stretchStartMs = -1;  ///< armed with a link since; -1 when not counting flight time
        qint64 flightTimeMs = 0;
        qint64 lostAtMs = -1;
        QString lastMode;
        QString ended;
        double maxAlt = qQNaN();
        double maxHomeDist = qQNaN();
        double distance = 0;
        QGeoCoordinate lastCoordinate;  ///< of the last sample, for the flown distance
        qint64 lastSampleMs = -1;
        double batteryStart = qQNaN();
        double batteryEnd = qQNaN();
        double minVoltage = qQNaN();
        int waypointsReached = 0;
        int waypointsTotal = 0;
        double closest = qQNaN();
        int closestId = 0;
        int warnings = 0;
        double linkLossPct = 0;
        QList<ModeSegment> modes;
    };

    struct Event
    {
        qint64 ms = 0;
        int vehicleId = 0;  ///< 0 = operator
        int otherId = 0;    ///< 0 = none
        QString kind;
        QString text;
        Level level = Level::Info;
    };

    void _seen(qint64 ms);
    /// Stops counting flight time and closes the mode in progress
    void _stopStretch(VehicleRecord& record, qint64 ms);
    void _startStretch(VehicleRecord& record, qint64 ms);
    void _endIfDone(qint64 ms);
    void _addEvent(qint64 ms, int vehicleId, int otherId, const QString& kind, const QString& text, Level level);

    QMap<int, VehicleRecord> _vehicles;
    QList<Event> _events;
    qint64 _startMs = -1;
    qint64 _endMs = -1;
    qint64 _lastMs = -1;  ///< Latest time seen; the end of a flight that is still going on
    int _proximityAlerts = 0;
    int _operatorCommands = 0;
    int _closestA = 0;
    int _closestB = 0;
    double _closestDistance = qQNaN();
    qint64 _closestMs = -1;
};
