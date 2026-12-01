#pragma once

#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariantMap>
#include <QtQmlIntegration/QtQmlIntegration>

class QJSEngine;
class QQmlEngine;

Q_DECLARE_LOGGING_CATEGORY(FleetFlightRecorderLog)

/// Feeds a FleetFlightLog from the connected vehicles and saves one JSON file per fleet flight
class FleetFlightRecorder : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool flightActive READ flightActive NOTIFY flightActiveChanged)
    Q_PROPERTY(QStringList savedFlights READ savedFlights NOTIFY savedFlightsChanged)  ///< file names, newest first

public:
    static FleetFlightRecorder* instance();
    static FleetFlightRecorder* create(QQmlEngine*, QJSEngine*);

    bool flightActive() const;
    QStringList savedFlights() const;

    /// The saved flight JSON; {} when unreadable
    Q_INVOKABLE QVariantMap loadFlight(const QString& fileName) const;
    Q_INVOKABLE bool exportCsv(const QString& fileName, const QString& path) const;
    /// <savePath>/BeSwarm/FleetFlights
    QString folder() const;
    /// Called on application shutdown
    void saveIncompleteFlight();

    static constexpr int kSampleIntervalMs = 1000;

signals:
    void flightActiveChanged();
    void savedFlightsChanged();
    void flightEnded(const QString& fileName, const QVariantMap& totals);

private:
    explicit FleetFlightRecorder(QObject* parent = nullptr);
};
