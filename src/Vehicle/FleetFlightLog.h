#pragma once

#include <QtCore/QJsonObject>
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
    void operatorCommand(qint64 ms, const QString& action, const QString& result);

    bool active() const;  ///< some vehicle with a link is armed
    QJsonObject toJson(bool incomplete) const;
    static QString csv(const QJsonObject& flight);
};
