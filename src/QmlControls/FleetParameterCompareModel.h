#pragma once

#include <QtCore/QAbstractListModel>
#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtCore/QVariantList>
#include <QtQmlIntegration/QtQmlIntegration>

#include "FleetParameterProfiles.h"

class Fact;
class Vehicle;

/// The parameters of one vehicle side by side with the same parameters on every other connected vehicle
class FleetParameterCompareModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("Fact.h")
    Q_MOC_INCLUDE("Vehicle.h")
    Q_PROPERTY(Vehicle* sourceVehicle READ sourceVehicle WRITE setSourceVehicle NOTIFY sourceVehicleChanged)
    Q_PROPERTY(QString searchText READ searchText WRITE setSearchText NOTIFY searchTextChanged)
    Q_PROPERTY(bool onlyDifferences READ onlyDifferences WRITE setOnlyDifferences NOTIFY onlyDifferencesChanged)
    Q_PROPERTY(QVariantList columns READ columns NOTIFY columnsChanged)
    /// Empty compares with the vehicle on screen; otherwise with the named profile
    Q_PROPERTY(QString profileName READ profileName WRITE setProfileName NOTIFY profileNameChanged)
    /// 1 = default component of the autopilot, 191 = SBC
    Q_PROPERTY(int componentId READ componentId WRITE setComponentId NOTIFY componentIdChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles
    {
        NameRole = Qt::UserRole + 1,
        SourceValueRole,
        CellsRole
    };

    enum class CellState
    {
        Same,
        Different,
        NotComparable
    };
    Q_ENUM(CellState)

    explicit FleetParameterCompareModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Vehicle* sourceVehicle() const { return _sourceVehicle; }

    void setSourceVehicle(Vehicle* vehicle);

    QString searchText() const { return _searchText; }

    void setSearchText(const QString& searchText);

    bool onlyDifferences() const { return _onlyDifferences; }

    void setOnlyDifferences(bool onlyDifferences);

    QString profileName() const { return _profileName; }

    void setProfileName(const QString& profileName);

    int componentId() const { return _componentId; }

    void setComponentId(int componentId);

    /// One map per other connected vehicle, in MultiVehicleManager order: { vehicleId, label, differences }
    QVariantList columns() const { return _columns; }

    int count() const { return rowCount(); }

    /// The parameter of row on vehicleId (the source vehicle or a column); nullptr when it cannot be compared
    Q_INVOKABLE Fact* fact(int row, int vehicleId) const;
    /// Rebuilds rows and columns now
    Q_INVOKABLE void refresh();

    static constexpr int kRefreshDelayMs = 200;

signals:
    void sourceVehicleChanged();
    void searchTextChanged();
    void onlyDifferencesChanged();
    void profileNameChanged();
    void componentIdChanged();
    void columnsChanged();
    void countChanged();

private:
    struct Cell
    {
        int vehicleId = 0;
        QPointer<Fact> fact;
        QString valueText;
        QString parameterName;  ///< Name on that vehicle when it differs from the row name, else empty
        CellState state = CellState::NotComparable;
        QString note;
    };

    struct Row
    {
        QString name;
        QPointer<Fact> sourceFact;
        QString sourceValueText;
        QList<Cell> cells;
    };

    void _scheduleRefresh();
    void _watchParametersReady();
    Cell _makeCell(Vehicle* source, Fact* sourceFact, Vehicle* target, const QString& rowName) const;
    Cell _makeProfileCell(Vehicle* target, const FleetParameterProfiles::Entry& entry) const;
    QList<Row> _buildRows(Vehicle* source, const QList<QPointer<Vehicle>>& targets) const;
    QList<Row> _buildProfileRows(const QList<QPointer<Vehicle>>& targets) const;

    QPointer<Vehicle> _sourceVehicle;
    QString _searchText;
    bool _onlyDifferences = false;
    QString _profileName;
    int _componentId = 1;
    QVariantList _columns;
    QList<Row> _rows;
    QTimer _refreshTimer;
    QList<QMetaObject::Connection> _factConnections;
    QList<QMetaObject::Connection> _readyConnections;
};
