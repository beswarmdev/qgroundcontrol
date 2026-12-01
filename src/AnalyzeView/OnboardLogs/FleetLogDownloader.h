#pragma once

#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtQmlIntegration/QtQmlIntegration>

class QmlObjectListModel;

Q_DECLARE_LOGGING_CATEGORY(FleetLogDownloaderLog)

/// Downloads the latest flight of every connected vehicle: autopilot log over MAVLink, SBC files over HTTP
class FleetLogDownloader : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("QmlObjectListModel.h")
    Q_PROPERTY(QmlObjectListModel* vehicles READ vehicles CONSTANT)  ///< FleetLogVehicle objects
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString folder READ folder NOTIFY folderChanged)
    Q_PROPERTY(QString tlogText READ tlogText NOTIFY tlogChanged)  ///< e.g. "telemetry.tlog · 12 MB" or the reason
    Q_PROPERTY(bool tlogDone READ tlogDone NOTIFY tlogChanged)

public:
    explicit FleetLogDownloader(QObject* parent = nullptr);

    QmlObjectListModel* vehicles() const { return _vehicles; }

    bool busy() const { return _busy; }

    QString folder() const { return _folder; }

    QString tlogText() const { return _tlogText; }

    bool tlogDone() const { return _tlogDone; }

    Q_INVOKABLE void downloadLatestFlight();
    Q_INVOKABLE void cancel();

    static constexpr int kHttpTimeoutMs = 10000;

signals:
    void busyChanged();
    void folderChanged();
    void tlogChanged();
    void finished();

private:
    QmlObjectListModel* _vehicles = nullptr;
    bool _busy = false;
    QString _folder;
    QString _tlogText;
    bool _tlogDone = false;
};

/// One vehicle in FleetLogDownloader
class FleetLogVehicle : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetLogDownloader")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(QString autopilotText READ autopilotText NOTIFY changed)         ///< e.g. "#12 · 14:31 · 34 MB"
    Q_PROPERTY(State autopilotState READ autopilotState NOTIFY changed)
    Q_PROPERTY(double autopilotProgress READ autopilotProgress NOTIFY changed)  ///< 0..1
    Q_PROPERTY(QString sbcText READ sbcText NOTIFY changed)
    Q_PROPERTY(State sbcState READ sbcState NOTIFY changed)
    Q_PROPERTY(double sbcProgress READ sbcProgress NOTIFY changed)

public:
    enum class State
    {
        Waiting,
        Listing,
        Downloading,
        Done,
        Failed,
        Skipped
    };
    Q_ENUM(State)

    explicit FleetLogVehicle(QObject* parent = nullptr);

    int vehicleId() const { return _vehicleId; }

    QString autopilotText() const { return _autopilotText; }

    State autopilotState() const { return _autopilotState; }

    double autopilotProgress() const { return _autopilotProgress; }

    QString sbcText() const { return _sbcText; }

    State sbcState() const { return _sbcState; }

    double sbcProgress() const { return _sbcProgress; }

signals:
    void changed();

private:
    int _vehicleId = 0;
    QString _autopilotText;
    State _autopilotState = State::Waiting;
    double _autopilotProgress = 0.0;
    QString _sbcText;
    State _sbcState = State::Waiting;
    double _sbcProgress = 0.0;
};
