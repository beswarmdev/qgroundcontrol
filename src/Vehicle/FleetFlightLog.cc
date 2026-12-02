#include "FleetFlightLog.h"

#include <algorithm>
#include <cmath>

#include <QtCore/QDateTime>
#include <QtCore/QJsonArray>
#include <QtCore/QStringList>

#include "BeSwarmFleetSettings.h"
#include "FleetFlightRecorder.h"
#include "QGCLoggingCategory.h"

namespace {

/// Faster than this between two samples is a position jump, not flown distance
constexpr double kFlightLogMaxSpeedMps = 50.0;
/// Relative altitude above which an armed vehicle counts as taken off
constexpr double kFlightLogTookOffAltitudeM = 1.0;

/// Metres, percent and volts rounded to 0.1; unknown = null
QJsonValue flightLogNumber(double value)
{
    if (std::isnan(value)) {
        return QJsonValue(QJsonValue::Null);
    }
    return std::round(value * 10.0) / 10.0;
}

QString flightLogClock(qint64 ms)
{
    return QDateTime::fromMSecsSinceEpoch(ms).toString(QStringLiteral("HH:mm:ss"));
}

QString flightLogLevel(FleetFlightLog::Level level)
{
    switch (level) {
        case FleetFlightLog::Level::Warning:
            return QStringLiteral("warning");
        case FleetFlightLog::Level::Error:
            return QStringLiteral("error");
        case FleetFlightLog::Level::Info:
            break;
    }
    return QStringLiteral("info");
}

QString flightLogCsvField(const QString& text)
{
    if (!text.contains(QLatin1Char(',')) && !text.contains(QLatin1Char('"')) && !text.contains(QLatin1Char('\n'))) {
        return text;
    }

    QString quoted = text;
    quoted.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + quoted + QLatin1Char('"');
}

QString flightLogCsvValue(const QJsonValue& value)
{
    if (value.isDouble()) {
        return QString::number(value.toDouble());
    }
    if (value.isString()) {
        return flightLogCsvField(value.toString());
    }
    return QString();
}

}  // namespace

void FleetFlightLog::_seen(qint64 ms)
{
    _lastMs = qMax(_lastMs, ms);
}

void FleetFlightLog::_addEvent(qint64 ms, int vehicleId, int otherId, const QString& kind, const QString& text,
                               Level level)
{
    Event event;
    event.ms = ms;
    event.vehicleId = vehicleId;
    event.otherId = otherId;
    event.kind = kind;
    event.text = text;
    event.level = level;
    _events.append(event);
}

void FleetFlightLog::_startStretch(VehicleRecord& record, qint64 ms)
{
    record.stretchStartMs = ms;
    record.lastCoordinate = QGeoCoordinate();
    record.lastSampleMs = -1;
    if (!record.lastMode.isEmpty()) {
        record.modes.append(ModeSegment{record.lastMode, ms, -1});
    }
}

void FleetFlightLog::_stopStretch(VehicleRecord& record, qint64 ms)
{
    if (record.stretchStartMs >= 0) {
        record.flightTimeMs += ms - record.stretchStartMs;
        record.stretchStartMs = -1;
    }
    if (!record.modes.isEmpty() && (record.modes.last().endMs < 0)) {
        record.modes.last().endMs = ms;
    }
}

void FleetFlightLog::_endIfDone(qint64 ms)
{
    if (!active() && (_endMs < 0)) {
        _endMs = ms;
        qCDebug(FleetFlightRecorderLog) << "fleet flight over:" << flightLogClock(ms);
    }
}

void FleetFlightLog::vehicleArmed(int vehicleId, qint64 ms)
{
    _seen(ms);
    VehicleRecord& record = _vehicles[vehicleId];
    if (record.armed && !record.lost) {
        return;
    }

    if (_startMs < 0) {
        _startMs = ms;
    }
    _endMs = -1;

    record.flew = true;
    record.armed = true;
    record.lost = false;
    record.landed = false;
    record.tookOff = false;
    record.ended.clear();
    _startStretch(record, ms);
    _addEvent(ms, vehicleId, 0, QStringLiteral("armed"), QStringLiteral("Armed"), Level::Info);
}

void FleetFlightLog::vehicleDisarmed(int vehicleId, qint64 ms, bool landed)
{
    _seen(ms);
    const auto it = _vehicles.find(vehicleId);
    if ((it == _vehicles.end()) || !it->armed) {
        return;
    }

    VehicleRecord& record = *it;
    _stopStretch(record, ms);
    record.armed = false;
    record.lost = false;
    record.landed = landed;
    if (landed) {
        record.ended =
            record.lastMode.isEmpty() ? QStringLiteral("Landed") : QStringLiteral("%1, landed").arg(record.lastMode);
        _addEvent(ms, vehicleId, 0, QStringLiteral("landed"), QStringLiteral("Landed"), Level::Info);
    } else {
        record.ended = QStringLiteral("Disarmed in the air");
        _addEvent(ms, vehicleId, 0, QStringLiteral("disarmed"), QStringLiteral("Disarmed in the air"), Level::Error);
    }
    _endIfDone(ms);
}

void FleetFlightLog::vehicleSample(int vehicleId, qint64 ms, const VehicleSample& sample)
{
    _seen(ms);
    const auto it = _vehicles.find(vehicleId);
    if ((it == _vehicles.end()) || !it->armed || it->lost) {
        return;
    }

    VehicleRecord& record = *it;
    if (!std::isnan(sample.altitudeRelative)) {
        record.maxAlt =
            std::isnan(record.maxAlt) ? sample.altitudeRelative : qMax(record.maxAlt, sample.altitudeRelative);
        if (!record.tookOff && (sample.altitudeRelative >= kFlightLogTookOffAltitudeM)) {
            record.tookOff = true;
            _addEvent(ms, vehicleId, 0, QStringLiteral("tookOff"), QStringLiteral("Took off"), Level::Info);
        }
    }
    if (!std::isnan(sample.distanceToHome)) {
        record.maxHomeDist =
            std::isnan(record.maxHomeDist) ? sample.distanceToHome : qMax(record.maxHomeDist, sample.distanceToHome);
    }

    if (sample.coordinate.isValid()) {
        if (record.lastCoordinate.isValid() && (record.lastSampleMs >= 0)) {
            const double meters = record.lastCoordinate.distanceTo(sample.coordinate);
            const double seconds = qMax<qint64>(1, ms - record.lastSampleMs) / 1000.0;
            if ((meters / seconds) <= kFlightLogMaxSpeedMps) {
                record.distance += meters;
            }
        }
        record.lastCoordinate = sample.coordinate;
        record.lastSampleMs = ms;
    }

    if (!std::isnan(sample.batteryPct) && (sample.batteryPct >= 0)) {
        if (std::isnan(record.batteryStart)) {
            record.batteryStart = sample.batteryPct;
        }
        record.batteryEnd = sample.batteryPct;
    }
    if (!std::isnan(sample.voltage) && (sample.voltage > 0)) {
        record.minVoltage = std::isnan(record.minVoltage) ? sample.voltage : qMin(record.minVoltage, sample.voltage);
    }

    if (sample.missionCount > 0) {
        record.waypointsTotal = sample.missionCount;
    }
    record.waypointsReached = qMax(record.waypointsReached, sample.missionIndex);
    record.linkLossPct = sample.linkLossPct;
}

void FleetFlightLog::vehicleMode(int vehicleId, qint64 ms, const QString& mode)
{
    _seen(ms);
    VehicleRecord& record = _vehicles[vehicleId];
    if (record.lastMode == mode) {
        return;
    }

    record.lastMode = mode;
    if (record.armed && !record.lost) {
        if (!record.modes.isEmpty() && (record.modes.last().endMs < 0)) {
            record.modes.last().endMs = ms;
        }
        record.modes.append(ModeSegment{mode, ms, -1});
    }
}

void FleetFlightLog::vehicleCommLost(int vehicleId, qint64 ms)
{
    _seen(ms);
    const auto it = _vehicles.find(vehicleId);
    if ((it == _vehicles.end()) || !it->armed || it->lost) {
        return;
    }

    // What the vehicle does from here on is not known: its numbers stop at the loss
    _stopStretch(*it, ms);
    it->lost = true;
    it->lostAtMs = ms;
    _addEvent(ms, vehicleId, 0, QStringLiteral("commLost"), QStringLiteral("Comm lost"), Level::Error);
    _endIfDone(ms);
}

void FleetFlightLog::vehicleCommRegained(int vehicleId, qint64 ms)
{
    _seen(ms);
    const auto it = _vehicles.find(vehicleId);
    if ((it == _vehicles.end()) || !it->lost) {
        return;
    }

    it->lost = false;
    it->lostAtMs = -1;
    if (it->armed) {
        _startStretch(*it, ms);
        _endMs = -1;
    }
    _addEvent(ms, vehicleId, 0, QStringLiteral("commRegained"), QStringLiteral("Comm regained"), Level::Info);
}

void FleetFlightLog::vehicleWarning(int vehicleId, qint64 ms, int severity, const QString& text)
{
    _seen(ms);
    // MAV_SEVERITY_WARNING and worse
    if (severity > 4) {
        return;
    }

    const auto it = _vehicles.find(vehicleId);
    if ((it == _vehicles.end()) || !it->flew) {
        return;
    }

    it->warnings++;
    _addEvent(ms, vehicleId, 0, QStringLiteral("warning"), text, (severity <= 3) ? Level::Error : Level::Warning);
}

void FleetFlightLog::proximity(int vehicleA, int vehicleB, qint64 ms, double distance)
{
    _seen(ms);
    _proximityAlerts++;

    const double radius = BeSwarmFleetSettings::instance()->proximityRadiusM();
    _addEvent(ms, vehicleA, vehicleB, QStringLiteral("proximity"),
              QStringLiteral("Proximity alert: %1 m (limit %2 m)")
                  .arg(std::round(distance * 10.0) / 10.0)
                  .arg(std::round(radius * 10.0) / 10.0),
              Level::Error);
    closestApproach(vehicleA, vehicleB, ms, distance);
}

void FleetFlightLog::closestApproach(int vehicleA, int vehicleB, qint64 ms, double distance)
{
    if (std::isnan(distance) || (vehicleA == vehicleB)) {
        return;
    }
    _seen(ms);

    if (std::isnan(_closestDistance) || (distance < _closestDistance)) {
        _closestA = qMin(vehicleA, vehicleB);
        _closestB = qMax(vehicleA, vehicleB);
        _closestDistance = distance;
        _closestMs = ms;
    }
    for (const auto& [id, otherId] : {std::pair(vehicleA, vehicleB), std::pair(vehicleB, vehicleA)}) {
        const auto it = _vehicles.find(id);
        if ((it != _vehicles.end()) && (std::isnan(it->closest) || (distance < it->closest))) {
            it->closest = distance;
            it->closestId = otherId;
        }
    }
}

void FleetFlightLog::operatorCommand(qint64 ms, const QString& action, const QString& result)
{
    _seen(ms);
    _operatorCommands++;
    const QString text = result.isEmpty() ? action : QStringLiteral("%1: %2").arg(action, result);
    _addEvent(ms, 0, 0, QStringLiteral("operator"), text, Level::Info);
}

bool FleetFlightLog::active() const
{
    return std::any_of(_vehicles.cbegin(), _vehicles.cend(),
                       [](const VehicleRecord& record) { return record.armed && !record.lost; });
}

bool FleetFlightLog::over(qint64 nowMs) const
{
    if (active()) {
        return false;
    }
    const qint64 graceEnd = graceEndMs();
    return (graceEnd < 0) || (nowMs >= graceEnd);
}

qint64 FleetFlightLog::graceEndMs() const
{
    qint64 lastLossMs = -1;
    for (const VehicleRecord& record : _vehicles) {
        if (record.armed && record.lost) {
            lastLossMs = qMax(lastLossMs, record.lostAtMs);
        }
    }
    if (lastLossMs < 0) {
        return -1;
    }
    return lastLossMs + (BeSwarmFleetSettings::instance()->commLostGraceSec() * qint64(1000));
}

QJsonObject FleetFlightLog::toJson(bool incomplete) const
{
    const qint64 endMs = (_endMs >= 0) ? _endMs : _lastMs;
    const qint64 startMs = (_startMs >= 0) ? _startMs : endMs;
    const auto seconds = [startMs](qint64 ms) { return qRound64((ms - startMs) / 1000.0); };
    const QString dateFormat = QStringLiteral("yyyy-MM-dd'T'HH:mm:ss");

    int flew = 0;
    int landed = 0;
    int lost = 0;
    QJsonArray vehicles;
    for (auto it = _vehicles.cbegin(); it != _vehicles.cend(); ++it) {
        const VehicleRecord& record = *it;
        if (!record.flew) {
            continue;
        }

        const bool lostAtEnd = record.armed && record.lost;
        flew++;
        if (!record.armed && record.landed) {
            landed++;
        }
        if (lostAtEnd) {
            lost++;
        }

        qint64 flightTimeMs = record.flightTimeMs;
        if (record.stretchStartMs >= 0) {
            flightTimeMs += endMs - record.stretchStartMs;
        }

        QJsonValue ended(QJsonValue::Null);
        if (!record.armed && !record.ended.isEmpty()) {
            ended = record.ended;
        } else if (lostAtEnd) {
            ended = QStringLiteral("Comm lost at %1").arg(flightLogClock(record.lostAtMs));
        }

        QJsonArray modes;
        for (const ModeSegment& segment : record.modes) {
            modes.append(QJsonObject{
                {QStringLiteral("mode"), segment.mode},
                {QStringLiteral("start"), seconds(segment.startMs)},
                {QStringLiteral("end"), seconds((segment.endMs >= 0) ? segment.endMs : endMs)},
            });
        }

        const int reached = (record.waypointsTotal > 0) ? qMin(record.waypointsReached, record.waypointsTotal)
                                                        : record.waypointsReached;
        vehicles.append(QJsonObject{
            {QStringLiteral("vehicleId"), it.key()},
            {QStringLiteral("flightTimeSec"), qRound64(flightTimeMs / 1000.0)},
            {QStringLiteral("maxAltM"), flightLogNumber(record.maxAlt)},
            {QStringLiteral("maxHomeDistM"), flightLogNumber(record.maxHomeDist)},
            {QStringLiteral("distanceM"), flightLogNumber(record.distance)},
            {QStringLiteral("batteryStartPct"), flightLogNumber(record.batteryStart)},
            {QStringLiteral("batteryEndPct"), flightLogNumber(record.batteryEnd)},
            {QStringLiteral("minVoltage"), flightLogNumber(record.minVoltage)},
            {QStringLiteral("waypointsReached"), reached},
            {QStringLiteral("waypointsTotal"), record.waypointsTotal},
            {QStringLiteral("ended"), ended},
            {QStringLiteral("closestM"), flightLogNumber(record.closest)},
            {QStringLiteral("closestId"),
             (record.closestId > 0) ? QJsonValue(record.closestId) : QJsonValue(QJsonValue::Null)},
            {QStringLiteral("warnings"), record.warnings},
            {QStringLiteral("linkLossPct"), flightLogNumber(record.linkLossPct)},
            {QStringLiteral("lost"), lostAtEnd},
            {QStringLiteral("lostAt"), lostAtEnd ? flightLogClock(record.lostAtMs) : QString()},
            {QStringLiteral("modes"), modes},
        });
    }

    QList<Event> ordered = _events;
    std::stable_sort(ordered.begin(), ordered.end(), [](const Event& a, const Event& b) { return a.ms < b.ms; });
    QJsonArray events;
    for (const Event& event : std::as_const(ordered)) {
        events.append(QJsonObject{
            {QStringLiteral("time"), flightLogClock(event.ms)},
            {QStringLiteral("sec"), seconds(event.ms)},
            {QStringLiteral("vehicleId"), event.vehicleId},
            {QStringLiteral("otherId"), (event.otherId > 0) ? QJsonValue(event.otherId) : QJsonValue(QJsonValue::Null)},
            {QStringLiteral("kind"), event.kind},
            {QStringLiteral("text"), event.text},
            {QStringLiteral("level"), flightLogLevel(event.level)},
        });
    }

    QJsonValue closest(QJsonValue::Null);
    if (!std::isnan(_closestDistance)) {
        closest = QJsonObject{
            {QStringLiteral("vehicleA"), _closestA},
            {QStringLiteral("vehicleB"), _closestB},
            {QStringLiteral("distance"), flightLogNumber(_closestDistance)},
            {QStringLiteral("time"), flightLogClock(_closestMs)},
        };
    }

    return QJsonObject{
        {QStringLiteral("start"), QDateTime::fromMSecsSinceEpoch(startMs).toString(dateFormat)},
        {QStringLiteral("end"), QDateTime::fromMSecsSinceEpoch(endMs).toString(dateFormat)},
        {QStringLiteral("durationSec"), seconds(endMs)},
        {QStringLiteral("incomplete"), incomplete},
        {QStringLiteral("totals"),
         QJsonObject{
             {QStringLiteral("flew"), flew},
             {QStringLiteral("landed"), landed},
             {QStringLiteral("lost"), lost},
             {QStringLiteral("proximityAlerts"), _proximityAlerts},
             {QStringLiteral("operatorCommands"), _operatorCommands},
             {QStringLiteral("closest"), closest},
         }},
        {QStringLiteral("vehicles"), vehicles},
        {QStringLiteral("events"), events},
    };
}

QString FleetFlightLog::csv(const QJsonObject& flight)
{
    QStringList lines;
    lines.append(
        QStringLiteral("Vehicle,Flight time,Max alt (m),Max from home (m),Flown (m),Battery start (%),"
                       "Battery end (%),Min voltage (V),Waypoints,Ended,Closest (m),Closest vehicle,Warnings,"
                       "Link loss (%)"));

    const QJsonArray vehicles = flight.value(QStringLiteral("vehicles")).toArray();
    for (const QJsonValue& value : vehicles) {
        const QJsonObject vehicle = value.toObject();
        const qint64 flightTimeSec = vehicle.value(QStringLiteral("flightTimeSec")).toInteger();
        const int waypointsTotal = vehicle.value(QStringLiteral("waypointsTotal")).toInt();
        const QString waypoints = (waypointsTotal > 0)
                                      ? QStringLiteral("%1/%2")
                                            .arg(vehicle.value(QStringLiteral("waypointsReached")).toInt())
                                            .arg(waypointsTotal)
                                      : QString();
        lines.append(QStringList{
            QString::number(vehicle.value(QStringLiteral("vehicleId")).toInt()),
            QStringLiteral("%1:%2").arg(flightTimeSec / 60).arg(flightTimeSec % 60, 2, 10, QLatin1Char('0')),
            flightLogCsvValue(vehicle.value(QStringLiteral("maxAltM"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("maxHomeDistM"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("distanceM"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("batteryStartPct"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("batteryEndPct"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("minVoltage"))),
            waypoints,
            flightLogCsvValue(vehicle.value(QStringLiteral("ended"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("closestM"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("closestId"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("warnings"))),
            flightLogCsvValue(vehicle.value(QStringLiteral("linkLossPct"))),
        }
                         .join(QLatin1Char(',')));
    }

    lines.append(QString());
    lines.append(QStringLiteral("Time,Who,Event"));
    const QJsonArray events = flight.value(QStringLiteral("events")).toArray();
    for (const QJsonValue& value : events) {
        const QJsonObject event = value.toObject();
        const int vehicleId = event.value(QStringLiteral("vehicleId")).toInt();
        const QString who = (vehicleId > 0) ? QStringLiteral("Vehicle %1").arg(vehicleId) : QStringLiteral("Operator");
        lines.append(QStringList{flightLogCsvField(event.value(QStringLiteral("time")).toString()),
                                 flightLogCsvField(who),
                                 flightLogCsvField(event.value(QStringLiteral("text")).toString())}
                         .join(QLatin1Char(',')));
    }

    return lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
}
