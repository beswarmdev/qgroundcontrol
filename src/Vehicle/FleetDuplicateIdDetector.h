#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QPair>
#include <QtQmlIntegration/QtQmlIntegration>

#include "MAVLinkLib.h"

class LinkInterface;
class QTimer;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetDuplicateIdLog)

/// Finds two vehicles that use the same MAV_SYSID, on one link or across links
class FleetDuplicateIdDetector : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by MultiVehicleManager")
    Q_PROPERTY(QList<int> duplicateIds READ duplicateIds NOTIFY duplicateIdsChanged)

public:
    explicit FleetDuplicateIdDetector(QObject* parent);

    /// Ascending
    QList<int> duplicateIds() const { return _duplicateIds; }

    Q_INVOKABLE bool isDuplicate(int sysId) const;
    /// Forgets everything seen so far, with the vehicles
    void reset();

    /// Distinct-sequence heartbeat counter of one (link, system id), testable without links
    class HeartbeatCounter
    {
    public:
        /// Returns true when the last kWindowMs held at least kDistinctThreshold distinct sequence numbers
        bool add(quint8 sequence, qint64 msecs);

    private:
        QList<QPair<qint64, quint8>> _seen;
    };

    static constexpr int kWindowMs = 5000;
    static constexpr int kDistinctThreshold = 8;
    static constexpr int kClearAfterMs = 10000;
    /// Heartbeats closer than this on average (more than 4 Hz) do not come from an autopilot at 1 Hz, so their
    /// sequence numbers say nothing about a second source
    static constexpr int kMinMeanIntervalMs = 250;
    /// The oldest heartbeat of the window must be at least this old: a few early ones, with a stalled event loop in
    /// between, say nothing about the rate
    static constexpr int kMinObservedMs = 4000;
    /// Two autopilots at 1 Hz never leave a longer silence than this between heartbeats; a stream with a longer gap
    /// (a fast source whose link or event loop stalled) is not a steady 1 Hz pair
    static constexpr int kMaxGapMs = 1200;

signals:
    void duplicateIdsChanged();

private slots:
    void _messageReceived(LinkInterface* link, const mavlink_message_t& message);
    void _vehicleAdded(Vehicle* vehicle);
    void _linkAdded(Vehicle* vehicle, LinkInterface* link);
    void _tick();

private:
    struct CounterEntry
    {
        HeartbeatCounter counter;
        qint64 lastMs = 0;
    };

    struct FirstUid
    {
        quint64 uid = 0;
        QByteArray uid2;
    };

    void _handleHeartbeat(LinkInterface* link, const mavlink_message_t& message);
    void _handleAutopilotVersion(LinkInterface* link, const mavlink_message_t& message);
    void _requestAutopilotVersion(Vehicle* vehicle, LinkInterface* link);
    void _pruneLinks();
    void _markEvidence(int sysId);
    void _mark(int sysId);

    QList<int> _duplicateIds;
    QMap<QPair<LinkInterface*, int>, CounterEntry> _counters;
    QHash<int, qint64> _lastEvidenceMs;
    QHash<int, FirstUid> _firstUids;
    /// Links added to a vehicle that had another link: their next AUTOPILOT_VERSION is compared with the first one
    QHash<LinkInterface*, int> _linksToVerify;
    /// Links whose AUTOPILOT_VERSION differed: asked again while they last, which keeps the evidence fresh
    QHash<LinkInterface*, int> _mismatchLinks;
    QHash<LinkInterface*, qint64> _lastRequestMs;
    QTimer* _timer = nullptr;
};
