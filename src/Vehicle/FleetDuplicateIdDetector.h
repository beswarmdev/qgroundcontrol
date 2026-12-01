#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QPair>
#include <QtQmlIntegration/QtQmlIntegration>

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

signals:
    void duplicateIdsChanged();

private:
    QList<int> _duplicateIds;
};
