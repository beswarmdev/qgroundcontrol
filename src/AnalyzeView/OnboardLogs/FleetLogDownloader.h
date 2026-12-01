#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtQmlIntegration/QtQmlIntegration>

class FleetLogVehicle;
class QFutureWatcherBase;
class QNetworkAccessManager;
class QNetworkReply;
class QmlObjectListModel;
class Vehicle;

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
    ~FleetLogDownloader() override;

    QmlObjectListModel* vehicles() const { return _vehicles; }

    bool busy() const { return _busy; }

    QString folder() const { return _folder; }

    QString tlogText() const { return _tlogText; }

    bool tlogDone() const { return _tlogDone; }

    Q_INVOKABLE void downloadLatestFlight();
    Q_INVOKABLE void cancel();

#ifdef QGC_UNITTEST_BUILD
    /// Puts the flight folders under root instead of the save path
    void setRootForTest(const QString& root);
#endif

    static constexpr int kHttpTimeoutMs = 10000;
    static constexpr int kListTimeoutMs = 20000;
    /// Files of the SBC changed this long before the flight started still belong to it
    static constexpr int kFlightMarginMin = 5;

signals:
    void busyChanged();
    void folderChanged();
    void tlogChanged();
    void finished();

private:
    struct Job;
    struct SbcFile;

    void _reset();
    void _setBusy(bool busy);
    void _startListing(Job* job);
    void _vehicleRemoved(Vehicle* vehicle);
    void _abortJob(Job* job, const QString& reason);
    static bool _simpleFileName(const QString& name);
    QString _uniqueFolder(const QString& base) const;
    void _autopilotListed(Job* job);
    void _startSbcListing(Job* job);
    void _sbcHeadFinished(Job* job);
    void _jobListed(Job* job);
    void _startAllDownloads();
    void _startDownloads(Job* job);
    void _downloadFromMavlink(Job* job);
    void _startHttpPart(Job* job, const QList<SbcFile>& files, const QString& directory, bool autopilotPart);
    void _httpNext(Job* job, bool autopilotPart);
    void _partFinished(Job* job, bool autopilotPart);
    void _jobFinished(Job* job);
    void _downloadTlog();
    void _finish();
    QString _rootDirectory() const;
    QNetworkReply* _request(const QUrl& url, bool head);

    QmlObjectListModel* _vehicles = nullptr;
    QNetworkAccessManager* _network = nullptr;
    QList<Job*> _jobs;
    QList<QPointer<QNetworkReply>> _replies;
    QPointer<QObject> _tlogCopy;
    QString _rootOverride;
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
    friend class FleetLogDownloader;

    void _setAutopilot(State state, const QString& text, double progress);
    void _setSbc(State state, const QString& text, double progress);

    int _vehicleId = 0;
    QString _autopilotText;
    State _autopilotState = State::Waiting;
    double _autopilotProgress = 0.0;
    QString _sbcText;
    State _sbcState = State::Waiting;
    double _sbcProgress = 0.0;
};
