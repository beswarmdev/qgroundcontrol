#pragma once

#include <memory>

#include <QtCore/QJsonObject>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariantMap>
#include <QtQmlIntegration/QtQmlIntegration>

class FleetFlightLog;
class QJSEngine;
class QQmlEngine;
class QTimer;
class Vehicle;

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
    /// Called when the program closes, before the links close: saves a flight in progress with "incomplete": true,
    /// and from then on records nothing more
    Q_INVOKABLE void saveIncompleteFlight();

    static constexpr int kSampleIntervalMs = 1000;

signals:
    void flightActiveChanged();
    void savedFlightsChanged();
    void flightEnded(const QString& fileName, const QVariantMap& totals);

private:
    explicit FleetFlightRecorder(QObject* parent = nullptr);
    ~FleetFlightRecorder() override;

    void _connectVehicle(Vehicle* vehicle);
    void _armedChanged(Vehicle* vehicle, bool armed);
    void _communicationLostChanged(Vehicle* vehicle, bool lost);
    void _startFlight(Vehicle* vehicle, qint64 ms);
    void _endIfOver();
    void _endFlight(bool incomplete);
    void _sample();
    /// Operator log lines with a time inside the flight
    void _addOperatorCommands(qint64 startMs, qint64 endMs);
    /// Writes the flight to the folder of its start; returns the file name, empty on failure
    QString _write(const QJsonObject& flight) const;
    QJsonObject _readFlight(const QString& fileName) const;

    std::unique_ptr<FleetFlightLog> _log;
    qint64 _flightStartMs = 0;
    QString _flightFolder;  ///< folder() when the flight started: at shutdown the settings may already be gone
    QTimer* _sampleTimer = nullptr;
    /// Ends the flight when no armed vehicle without a link came back in time
    QTimer* _graceTimer = nullptr;
    bool _stopped = false;  ///< saveIncompleteFlight() was called: the program is closing
};
