#pragma once

#include <QtCore/QList>
#include <QtCore/QSet>
#include <QtCore/QSortFilterProxyModel>
#include <QtQmlIntegration/QtQmlIntegration>

/// One view of the fleet messages: hides vehicles or keeps a single one, and filters by severity and text
class FleetMessageFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int vehicleId READ vehicleId WRITE setVehicleId NOTIFY vehicleIdChanged)
    Q_PROPERTY(int maxSeverity READ maxSeverity WRITE setMaxSeverity NOTIFY maxSeverityChanged)
    Q_PROPERTY(QString textFilter READ textFilter WRITE setTextFilter NOTIFY textFilterChanged)
    Q_PROPERTY(QList<int> hiddenVehicleIds READ hiddenVehicleIds NOTIFY hiddenVehicleIdsChanged)

public:
    /// The source is MultiVehicleManager::instance()->fleetMessages()
    explicit FleetMessageFilterModel(QObject* parent = nullptr);

    int count() const { return rowCount(); }

    /// -1 shows every vehicle that is not hidden; a vehicle id shows only that vehicle, hidden or not
    int vehicleId() const { return _vehicleId; }

    void setVehicleId(int vehicleId);

    /// Shows messages whose MAV_SEVERITY is <= maxSeverity (0 = emergency ... 7 = debug)
    int maxSeverity() const { return _maxSeverity; }

    void setMaxSeverity(int maxSeverity);

    /// Case-insensitive part of the plain text; empty shows everything
    QString textFilter() const { return _textFilter; }

    void setTextFilter(const QString& textFilter);
    /// Hidden vehicle ids, ascending
    QList<int> hiddenVehicleIds() const;

    Q_INVOKABLE bool vehicleShown(int vehicleId) const;
    Q_INVOKABLE void setVehicleShown(int vehicleId, bool shown);
    Q_INVOKABLE void showOnlyVehicle(int vehicleId);
    Q_INVOKABLE void showAllVehicles();

signals:
    void countChanged();
    void vehicleIdChanged();
    void maxSeverityChanged();
    void textFilterChanged();
    void hiddenVehicleIdsChanged();

protected:
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

private:
    int _vehicleId = -1;
    int _maxSeverity = 7;
    QString _textFilter;
    QSet<int> _hiddenVehicleIds;
};
