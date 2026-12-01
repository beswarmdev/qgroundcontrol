#pragma once

#include <QtCore/QAbstractListModel>
#include <QtCore/QDateTime>
#include <QtCore/QLoggingCategory>
#include <QtCore/QStringList>
#include <QtCore/QVariantList>
#include <QtQmlIntegration/QtQmlIntegration>

class QTimer;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetGoNoGoLog)

/// Pre-flight checks of every connected vehicle, one row per vehicle in MultiVehicleManager order
class FleetGoNoGoModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Result fleetResult READ fleetResult NOTIFY resultsChanged)
    Q_PROPERTY(int goCount READ goCount NOTIFY resultsChanged)
    Q_PROPERTY(int checkCount READ checkCount NOTIFY resultsChanged)
    Q_PROPERTY(int noGoCount READ noGoCount NOTIFY resultsChanged)
    Q_PROPERTY(int inFlightCount READ inFlightCount NOTIFY resultsChanged)
    Q_PROPERTY(QStringList checkKeys READ checkKeys CONSTANT)
    Q_PROPERTY(QDateTime updated READ updated NOTIFY resultsChanged)

public:
    enum class Result
    {
        Go,
        Check,
        NoGo,
        InFlight
    };
    Q_ENUM(Result)

    enum class CheckState
    {
        Ok,
        Warn,
        Fail,
        Unknown
    };
    Q_ENUM(CheckState)

    enum Roles
    {
        VehicleIdRole = Qt::UserRole + 1,
        ColorRole,
        ResultRole,
        ChecksRole
    };

    explicit FleetGoNoGoModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Result fleetResult() const { return _fleetResult; }

    int goCount() const { return _goCount; }

    int checkCount() const { return _checkCount; }

    int noGoCount() const { return _noGoCount; }

    int inFlightCount() const { return _inFlightCount; }

    QStringList checkKeys() const;

    QDateTime updated() const { return _updated; }

    Q_INVOKABLE void refresh();

    static constexpr int kRefreshIntervalMs = 1000;

signals:
    void resultsChanged();

private:
    struct Row
    {
        int vehicleId = 0;
        Result result = Result::Check;
        QVariantList checks;
    };

    void _rebuild();
    QVariantList _evaluate(Vehicle* vehicle, const QString& commonFirmware, bool fleetMixed,
                           const QString& commonSbcVersion, int slot, Result* result) const;

    QList<Row> _rows;
    QTimer* _timer = nullptr;
    Result _fleetResult = Result::Go;
    int _goCount = 0;
    int _checkCount = 0;
    int _noGoCount = 0;
    int _inFlightCount = 0;
    QDateTime _updated;
};
