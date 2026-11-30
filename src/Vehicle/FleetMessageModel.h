#pragma once

#include <QtCore/QAbstractListModel>
#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QTime>
#include <QtCore/QVariantList>
#include <QtQmlIntegration/QtQmlIntegration>

class MultiVehicleManager;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetMessageModelLog)

/// Messages of every vehicle, newest first. Each view narrows them with a FleetMessageFilterModel.
class FleetMessageModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by MultiVehicleManager")
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QVariantList vehicleSummaries READ vehicleSummaries NOTIFY vehicleSummariesChanged)

public:
    explicit FleetMessageModel(MultiVehicleManager* manager);

    enum Roles
    {
        VehicleIdRole = Qt::UserRole + 1,
        ComponentIdRole,
        SeverityRole,
        TextRole,
        PlainTextRole,
        TimeRole
    };

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rowCount(); }

    /// One map per vehicle id that is connected or has messages, ascending:
    /// { vehicleId, total, warnings (severity 4 and 5), errors (severity 0 to 3) }
    QVariantList vehicleSummaries() const;
    /// The vehicle ids of vehicleSummaries(), ascending
    QList<int> knownVehicleIds() const;

    /// Empties this list and the message list of every connected vehicle
    Q_INVOKABLE void clearAll();
    /// Empties the messages of one vehicle, here and in its own message list when it is connected
    Q_INVOKABLE void clearVehicle(int vehicleId);
    /// Empties this list without touching the vehicles; every FleetMessageFilterModel shows all vehicles again
    void reset();

#ifdef QGC_UNITTEST_BUILD
    void appendForTest(quint32 vehicleId, int severity, const QString& htmlText)
    {
        _append(vehicleId, 0, severity, htmlText);
    }
#endif

    static constexpr int kMaxMessages = 2000;

signals:
    void countChanged();
    void vehicleSummariesChanged();
    void wasReset();

private:
    struct Entry
    {
        quint32 vehicleId = 0;
        int componentId = 0;
        int severity = 0;
        QString text;       ///< HTML escaped, as the vehicle message list
        QString plainText;  ///< text without tags and entities, for the text filter
        QTime time;
    };

    void _vehicleAdded(Vehicle* vehicle);
    void _append(quint32 vehicleId, int componentId, int severity, const QString& htmlText);

    MultiVehicleManager* _manager = nullptr;
    QList<Entry> _entries;  ///< Newest first
};
