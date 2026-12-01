#include "FleetDuplicateIdDetector.h"

#include <algorithm>

#include <QtCore/QDateTime>
#include <QtCore/QSet>
#include <QtCore/QTimer>

#include "AppMessages.h"
#include "AudioOutput.h"
#include "LinkInterface.h"
#include "LinkManager.h"
#include "MAVLinkProtocol.h"
#include "MultiVehicleManager.h"
#include "QGCLoggingCategory.h"
#include "Vehicle.h"
#include "VehicleLinkManager.h"

QGC_LOGGING_CATEGORY(FleetDuplicateIdLog, "Vehicle.FleetDuplicateIdDetector")

FleetDuplicateIdDetector::FleetDuplicateIdDetector(QObject* parent)
    : QObject(parent)
    , _timer(new QTimer(this))
{
    _timer->setInterval(1000);
    connect(_timer, &QTimer::timeout, this, &FleetDuplicateIdDetector::_tick);
    _timer->start();

    connect(MAVLinkProtocol::instance(), &MAVLinkProtocol::messageReceived, this,
            &FleetDuplicateIdDetector::_messageReceived);

    MultiVehicleManager* const manager = qobject_cast<MultiVehicleManager*>(parent);
    if (manager) {
        connect(manager, &MultiVehicleManager::vehicleAdded, this, &FleetDuplicateIdDetector::_vehicleAdded);
        connect(manager, &MultiVehicleManager::vehicleRemoved, this, [this](Vehicle* vehicle) {
            const int sysId = static_cast<int>(vehicle->id());
            _firstUids.remove(sysId);
            _lastEvidenceMs.remove(sysId);
            if (_duplicateIds.removeAll(sysId) > 0) {
                emit duplicateIdsChanged();
            }
        });
    }
}

bool FleetDuplicateIdDetector::isDuplicate(int sysId) const
{
    return _duplicateIds.contains(sysId);
}

void FleetDuplicateIdDetector::reset()
{
    _counters.clear();
    _lastEvidenceMs.clear();
    _firstUids.clear();
    _linksToVerify.clear();
    _mismatchLinks.clear();
    _lastRequestMs.clear();
    if (!_duplicateIds.isEmpty()) {
        _duplicateIds.clear();
        emit duplicateIdsChanged();
    }
}

bool FleetDuplicateIdDetector::HeartbeatCounter::add(quint8 sequence, qint64 msecs)
{
    _seen.append({msecs, sequence});
    _seen.removeIf([msecs](const QPair<qint64, quint8>& sample) { return (msecs - sample.first) > kWindowMs; });

    QSet<quint8> distinct;
    for (const QPair<qint64, quint8>& sample : std::as_const(_seen)) {
        distinct.insert(sample.second);
    }
    if (distinct.size() < kDistinctThreshold) {
        return false;
    }

    for (qsizetype i = 1; i < _seen.size(); i++) {
        if ((_seen[i].first - _seen[i - 1].first) > kMaxGapMs) {
            return false;
        }
    }

    const qint64 span = _seen.last().first - _seen.first().first;
    return (span >= kMinObservedMs) && (span >= ((_seen.size() - 1) * kMinMeanIntervalMs));
}

void FleetDuplicateIdDetector::_messageReceived(LinkInterface* link, const mavlink_message_t& message)
{
    if (message.compid != MAV_COMP_ID_AUTOPILOT1) {
        return;
    }

    switch (message.msgid) {
        case MAVLINK_MSG_ID_HEARTBEAT:
            _handleHeartbeat(link, message);
            break;
        case MAVLINK_MSG_ID_AUTOPILOT_VERSION:
            _handleAutopilotVersion(link, message);
            break;
        default:
            break;
    }
}

void FleetDuplicateIdDetector::_handleHeartbeat(LinkInterface* link, const mavlink_message_t& message)
{
    mavlink_heartbeat_t heartbeat{};
    mavlink_msg_heartbeat_decode(&message, &heartbeat);
    if (heartbeat.autopilot == MAV_AUTOPILOT_INVALID) {
        return;
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    CounterEntry& entry = _counters[{link, message.sysid}];
    entry.lastMs = now;
    if (entry.counter.add(message.seq, now)) {
        _markEvidence(message.sysid);
    }
}

void FleetDuplicateIdDetector::_handleAutopilotVersion(LinkInterface* link, const mavlink_message_t& message)
{
    mavlink_autopilot_version_t version{};
    mavlink_msg_autopilot_version_decode(&message, &version);

    const int sysId = message.sysid;
    const QByteArray uid2(reinterpret_cast<const char*>(version.uid2), sizeof(version.uid2));
    const auto first = _firstUids.constFind(sysId);
    if (first == _firstUids.cend()) {
        _firstUids.insert(sysId, {version.uid, uid2});
        return;
    }
    if (!_linksToVerify.contains(link) && !_mismatchLinks.contains(link)) {
        return;
    }
    _linksToVerify.remove(link);

    // The uid is the board identity; fall back on uid2 when the board reports no uid
    const bool useUid = (first->uid != 0) && (version.uid != 0);
    const QByteArray noUid2(sizeof(version.uid2), '\0');
    const bool useUid2 =
        !useUid && (first->uid == 0) && (version.uid == 0) && (first->uid2 != noUid2) && (uid2 != noUid2);
    const bool differs = (useUid && (first->uid != version.uid)) || (useUid2 && (first->uid2 != uid2));
    if (differs) {
        qCDebug(FleetDuplicateIdLog) << "sysId:" << sysId << "uid differs on the new link";
        _mismatchLinks.insert(link, sysId);
        _markEvidence(sysId);
    } else {
        _mismatchLinks.remove(link);
    }
}

void FleetDuplicateIdDetector::_vehicleAdded(Vehicle* vehicle)
{
    VehicleLinkManager* const linkManager = vehicle->vehicleLinkManager();
    if (!linkManager) {
        return;
    }

    connect(linkManager, &VehicleLinkManager::linkAdded, this,
            [this, vehicle](LinkInterface* link) { _linkAdded(vehicle, link); });
}

void FleetDuplicateIdDetector::_linkAdded(Vehicle* vehicle, LinkInterface* link)
{
    if (vehicle->vehicleLinkManager()->linkNames().count() < 2) {
        return;
    }

    _linksToVerify.insert(link, static_cast<int>(vehicle->id()));
    _requestAutopilotVersion(vehicle, link);
}

void FleetDuplicateIdDetector::_requestAutopilotVersion(Vehicle* vehicle, LinkInterface* link)
{
    const SharedLinkInterfacePtr sharedLink = LinkManager::instance()->sharedLinkInterfacePointerForLink(link);
    if (!sharedLink || !sharedLink->isConnected() || !sharedLink->mavlinkChannelIsSet()) {
        return;
    }

    mavlink_message_t message{};
    mavlink_msg_command_long_pack_chan(MAVLinkProtocol::instance()->getSystemId(), MAVLinkProtocol::getComponentId(),
                                       sharedLink->mavlinkChannel(), &message, vehicle->id(),
                                       vehicle->defaultComponentId(), MAV_CMD_REQUEST_MESSAGE, 0,
                                       MAVLINK_MSG_ID_AUTOPILOT_VERSION, 0, 0, 0, 0, 0, 0);
    sharedLink->sendMessageThreadSafe(message);
    _lastRequestMs.insert(link, QDateTime::currentMSecsSinceEpoch());
}

void FleetDuplicateIdDetector::_markEvidence(int sysId)
{
    _lastEvidenceMs.insert(sysId, QDateTime::currentMSecsSinceEpoch());
    if (!_duplicateIds.contains(sysId)) {
        _mark(sysId);
    }
}

void FleetDuplicateIdDetector::_mark(int sysId)
{
    _duplicateIds.append(sysId);
    std::sort(_duplicateIds.begin(), _duplicateIds.end());
    emit duplicateIdsChanged();

    QGC::showAppMessage(tr("Two vehicles are using MAV_SYSID %1. Change SYSID_THISMAV on one of them.").arg(sysId));
    AudioOutput::instance()->say(tr("Warning: two vehicles use ID %1").arg(sysId));
}

void FleetDuplicateIdDetector::_pruneLinks()
{
    // The maps are keyed by link addresses, and the address of a closed link can come back for another one
    const auto closed = [](const LinkInterface* link) {
        return !LinkManager::instance()->sharedLinkInterfacePointerForLink(link);
    };

    for (auto it = _counters.begin(); it != _counters.end();) {
        it = closed(it.key().first) ? _counters.erase(it) : std::next(it);
    }
    for (auto it = _linksToVerify.begin(); it != _linksToVerify.end();) {
        it = closed(it.key()) ? _linksToVerify.erase(it) : std::next(it);
    }
    for (auto it = _mismatchLinks.begin(); it != _mismatchLinks.end();) {
        it = closed(it.key()) ? _mismatchLinks.erase(it) : std::next(it);
    }
    for (auto it = _lastRequestMs.begin(); it != _lastRequestMs.end();) {
        it = closed(it.key()) ? _lastRequestMs.erase(it) : std::next(it);
    }
}

void FleetDuplicateIdDetector::_tick()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    _pruneLinks();

    for (auto it = _counters.begin(); it != _counters.end();) {
        if ((now - it->lastMs) > kClearAfterMs) {
            it = _counters.erase(it);
        } else {
            ++it;
        }
    }

    // A uid mismatch is a one-time reply, so ask again while the link lasts to keep the evidence fresh
    for (auto it = _mismatchLinks.begin(); it != _mismatchLinks.end();) {
        Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(it.value()));
        const bool stale = !vehicle || !LinkManager::instance()->sharedLinkInterfacePointerForLink(it.key());
        if (stale) {
            _lastRequestMs.remove(it.key());
            it = _mismatchLinks.erase(it);
            continue;
        }
        if ((now - _lastRequestMs.value(it.key(), 0)) >= (kClearAfterMs / 2)) {
            _linksToVerify.insert(it.key(), it.value());
            _requestAutopilotVersion(vehicle, it.key());
        }
        ++it;
    }

    QList<int> expired;
    for (const int sysId : std::as_const(_duplicateIds)) {
        if ((now - _lastEvidenceMs.value(sysId, 0)) >= kClearAfterMs) {
            expired.append(sysId);
        }
    }
    if (!expired.isEmpty()) {
        for (const int sysId : std::as_const(expired)) {
            _duplicateIds.removeAll(sysId);
            _lastEvidenceMs.remove(sysId);
        }
        emit duplicateIdsChanged();
    }
}
