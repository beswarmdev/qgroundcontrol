#include "FleetFlightLog.h"

void FleetFlightLog::vehicleArmed(int vehicleId, qint64 ms)
{
    Q_UNUSED(vehicleId);
    Q_UNUSED(ms);
}

void FleetFlightLog::vehicleDisarmed(int vehicleId, qint64 ms, bool landed)
{
    Q_UNUSED(vehicleId);
    Q_UNUSED(ms);
    Q_UNUSED(landed);
}

void FleetFlightLog::vehicleSample(int vehicleId, qint64 ms, const VehicleSample& sample)
{
    Q_UNUSED(vehicleId);
    Q_UNUSED(ms);
    Q_UNUSED(sample);
}

void FleetFlightLog::vehicleMode(int vehicleId, qint64 ms, const QString& mode)
{
    Q_UNUSED(vehicleId);
    Q_UNUSED(ms);
    Q_UNUSED(mode);
}

void FleetFlightLog::vehicleCommLost(int vehicleId, qint64 ms)
{
    Q_UNUSED(vehicleId);
    Q_UNUSED(ms);
}

void FleetFlightLog::vehicleCommRegained(int vehicleId, qint64 ms)
{
    Q_UNUSED(vehicleId);
    Q_UNUSED(ms);
}

void FleetFlightLog::vehicleWarning(int vehicleId, qint64 ms, int severity, const QString& text)
{
    Q_UNUSED(vehicleId);
    Q_UNUSED(ms);
    Q_UNUSED(severity);
    Q_UNUSED(text);
}

void FleetFlightLog::proximity(int vehicleA, int vehicleB, qint64 ms, double distance)
{
    Q_UNUSED(vehicleA);
    Q_UNUSED(vehicleB);
    Q_UNUSED(ms);
    Q_UNUSED(distance);
}

void FleetFlightLog::operatorCommand(qint64 ms, const QString& action, const QString& result)
{
    Q_UNUSED(ms);
    Q_UNUSED(action);
    Q_UNUSED(result);
}

bool FleetFlightLog::active() const
{
    return false;
}

QJsonObject FleetFlightLog::toJson(bool incomplete) const
{
    Q_UNUSED(incomplete);
    return {};
}

QString FleetFlightLog::csv(const QJsonObject& flight)
{
    Q_UNUSED(flight);
    return {};
}
