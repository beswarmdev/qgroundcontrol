#pragma once

#include <QtCore/QAbstractListModel>
#include <QtCore/QDate>
#include <QtCore/QDateTime>
#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QString>
#include <QtCore/QVariantList>
#include <QtQmlIntegration/QtQmlIntegration>

class QJSEngine;
class QQmlEngine;

Q_DECLARE_LOGGING_CATEGORY(FleetOperatorLogLog)

/// What the operator did to the fleet, written to a CSV file as it happens
class FleetOperatorLog : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString filePath READ filePath CONSTANT)
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    enum Roles
    {
        TimeRole = Qt::UserRole + 1,
        ActionRole,
        VehiclesRole,
        ResultRole
    };

    static FleetOperatorLog* instance();
    static FleetOperatorLog* create(QQmlEngine*, QJSEngine*);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString filePath() const { return _filePath; }

    int count() const { return rowCount(); }

    void record(const QString& action, const QList<int>& vehicleIds, const QString& result);
    Q_INVOKABLE void recordFromQml(const QString& action, const QVariantList& vehicleIds, const QString& result);
    /// Copies today's file to path; returns the error or an empty string
    Q_INVOKABLE QString exportCsv(const QString& path) const;
#ifdef QGC_UNITTEST_BUILD
    /// Writes under directory instead of the save path; an empty string goes back to the save path
    void setDirectoryForTest(const QString& directory);
#endif

signals:
    void countChanged();

private:
    explicit FleetOperatorLog(QObject* parent = nullptr);

    struct Entry
    {
        QDateTime time;
        QString action;
        QString vehicles;
        QString result;
    };

    QString _directory() const;
    QString _fileForDate(const QDate& date) const;

    QString _filePath;
    QString _directoryOverride;
    QList<Entry> _entries;
};
