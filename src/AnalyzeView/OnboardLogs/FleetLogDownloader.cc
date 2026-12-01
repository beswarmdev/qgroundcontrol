#include "FleetLogDownloader.h"

#include <algorithm>
#include <memory>

#include <QtConcurrent/QtConcurrentRun>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QFutureWatcher>
#include <QtCore/QRegularExpression>
#include <QtCore/QSet>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtNetwork/QNetworkRequest>

#include "AppSettings.h"
#include "Fact.h"
#include "FleetOperatorLog.h"
#include "MAVLinkProtocol.h"
#include "MultiVehicleManager.h"
#include "OnboardLogController.h"
#include "OnboardLogEntry.h"
#include "QGCFormat.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"
#include "VehicleSbc.h"

QGC_LOGGING_CATEGORY(FleetLogDownloaderLog, "AnalyzeView.FleetLogDownloader")

namespace {

using LogState = FleetLogVehicle::State;

}  // namespace

struct FleetLogDownloader::SbcFile
{
    QString name;
    QUrl url;
    QDateTime modified;
};

struct FleetLogDownloader::Job
{
    struct HttpPart
    {
        QList<SbcFile> queue;
        QString directory;
        QStringList names;
        int total = 0;
        int done = 0;
        int failed = 0;
        double partial = 0.0;
    };

    int vehicleId = 0;
    QPointer<Vehicle> vehicle;
    FleetLogVehicle* row = nullptr;
    bool aborted = false;  ///< The vehicle went away: nothing of this job may touch its row any more

    // Autopilot, over MAVLink
    OnboardLogController* controller = nullptr;
    QTimer* listTimer = nullptr;
    bool apListDone = false;
    bool apHasEntry = false;
    QPointer<QGCOnboardLogEntry> apEntry;
    QDateTime apTime;
    bool apFinished = false;

    // SBC, over HTTP
    bool sbcListDone = false;
    bool sbcFinished = false;
    QList<SbcFile> sbcFiles;
    int headPending = 0;

    bool viaSbc = false;
    HttpPart apHttp;
    HttpPart sbcHttp;
};

namespace {

bool downloaderIsBin(const QString& name)
{
    return name.endsWith(QStringLiteral(".bin"), Qt::CaseInsensitive);
}

bool downloaderValidTime(const QDateTime& time)
{
    return time.isValid() && (time.date().year() >= 2010);
}

}  // namespace

FleetLogDownloader::FleetLogDownloader(QObject* parent)
    : QObject(parent)
    , _vehicles(new QmlObjectListModel(this))
    , _network(new QNetworkAccessManager(this))
{
    // Connected before any OnboardLogController, so the rows hear about the removal first
    (void) connect(MultiVehicleManager::instance(), &MultiVehicleManager::vehicleRemoved, this,
                   &FleetLogDownloader::_vehicleRemoved);
}

FleetLogDownloader::~FleetLogDownloader()
{
    for (const QPointer<QNetworkReply>& reply : std::as_const(_replies)) {
        if (reply) {
            reply->disconnect(this);
            reply->abort();
        }
    }
    if (_tlogCopy) {
        _tlogCopy->disconnect(this);
    }
    qDeleteAll(_jobs);
}

#ifdef QGC_UNITTEST_BUILD
void FleetLogDownloader::setRootForTest(const QString& root)
{
    _rootOverride = root;
}
#endif

QString FleetLogDownloader::_rootDirectory() const
{
    if (!_rootOverride.isEmpty()) {
        return _rootOverride;
    }

    const QString savePath = SettingsManager::instance()->appSettings()->savePath()->rawValueString();
    return QDir(savePath).filePath(QStringLiteral("BeSwarm/Flights"));
}

void FleetLogDownloader::_setBusy(bool busy)
{
    if (_busy != busy) {
        _busy = busy;
        emit busyChanged();
    }
}

void FleetLogDownloader::_reset()
{
    for (const QPointer<QNetworkReply>& reply : std::as_const(_replies)) {
        if (reply) {
            reply->disconnect(this);
            reply->abort();
            reply->deleteLater();
        }
    }
    _replies.clear();

    for (Job* const job : std::as_const(_jobs)) {
        if (job->controller) {
            // Gives the link its communication lost detection back if a transfer was left running
            job->controller->disconnect(this);
            job->controller->setVehicle(nullptr);
        }
        delete job->controller;
        delete job->listTimer;
    }
    qDeleteAll(_jobs);
    _jobs.clear();
    _vehicles->clearAndDeleteContents();

    _folder.clear();
    _tlogText.clear();
    _tlogDone = false;
    emit folderChanged();
    emit tlogChanged();
}

QNetworkReply* FleetLogDownloader::_request(const QUrl& url, bool head)
{
    QNetworkRequest request(url);
    request.setTransferTimeout(kHttpTimeoutMs);
    QNetworkReply* const reply = head ? _network->head(request) : _network->get(request);
    _replies.append(reply);
    return reply;
}

void FleetLogDownloader::downloadLatestFlight()
{
    if (_busy) {
        return;
    }

    _reset();

    const QmlObjectListModel* const fleet = MultiVehicleManager::instance()->vehicles();
    QList<Vehicle*> vehicles;
    for (int i = 0; i < fleet->count(); i++) {
        Vehicle* const vehicle = fleet->value<Vehicle*>(i);
        if (vehicle) {
            vehicles.append(vehicle);
        }
    }
    if (vehicles.isEmpty()) {
        return;
    }

    for (Vehicle* const vehicle : std::as_const(vehicles)) {
        auto* const job = new Job;
        job->vehicleId = static_cast<int>(vehicle->id());
        job->vehicle = vehicle;
        job->row = new FleetLogVehicle(_vehicles);
        job->row->_vehicleId = job->vehicleId;
        _vehicles->append(job->row);
        _jobs.append(job);
    }

    _setBusy(true);
    const QList<Job*> jobs = _jobs;
    for (Job* const job : jobs) {
        _startListing(job);
    }
}

void FleetLogDownloader::cancel()
{
    if (!_busy) {
        return;
    }

    // Not busy from here on, so the controllers' own end-of-listing signals cannot start the downloads
    _setBusy(false);
    if (_tlogCopy) {
        _tlogCopy->disconnect(this);
    }

    for (const QPointer<QNetworkReply>& reply : std::as_const(_replies)) {
        if (reply) {
            reply->disconnect(this);
            reply->abort();
            reply->deleteLater();
        }
    }
    _replies.clear();

    for (Job* const job : std::as_const(_jobs)) {
        if (job->controller) {
            job->controller->disconnect(this);
            if (job->apEntry) {
                job->apEntry->disconnect(this);
            }
            job->controller->cancel();
        }
        if (job->listTimer) {
            job->listTimer->stop();
        }
        const auto cancelled = [](LogState state) {
            return (state == LogState::Done) || (state == LogState::Failed) || (state == LogState::Skipped);
        };
        if (!cancelled(job->row->autopilotState())) {
            job->row->_setAutopilot(LogState::Skipped, tr("cancelled"), 0.0);
        }
        if (!cancelled(job->row->sbcState())) {
            job->row->_setSbc(LogState::Skipped, tr("cancelled"), 0.0);
        }
    }

    emit finished();
}

void FleetLogDownloader::_vehicleRemoved(Vehicle* vehicle)
{
    for (Job* const job : std::as_const(_jobs)) {
        if (vehicle && (job->vehicle == vehicle) && !job->aborted) {
            _abortJob(job, tr("Vehicle disconnected"));
        }
    }
}

void FleetLogDownloader::_abortJob(Job* job, const QString& reason)
{
    job->aborted = true;
    if (job->listTimer) {
        job->listTimer->stop();
    }

    const auto open = [](LogState state) {
        return (state != LogState::Done) && (state != LogState::Failed) && (state != LogState::Skipped);
    };
    if (open(job->row->autopilotState())) {
        job->row->_setAutopilot(LogState::Failed, reason, 0.0);
    }
    if (open(job->row->sbcState())) {
        job->row->_setSbc(LogState::Failed, reason, 0.0);
    }

    job->apHttp.queue.clear();
    job->sbcHttp.queue.clear();
    job->apListDone = job->sbcListDone = true;
    job->apFinished = job->sbcFinished = true;

    if (job->controller) {
        job->controller->disconnect(this);
        if (job->apEntry) {
            job->apEntry->disconnect(this);
        }
        job->controller->setVehicle(nullptr);
    }

    _jobListed(job);
    _jobFinished(job);
}

void FleetLogDownloader::_startListing(Job* job)
{
    Vehicle* const vehicle = job->vehicle;
    if (!vehicle || vehicle->armed()) {
        const QString reason = vehicle ? tr("armed: land first") : tr("Vehicle disconnected");
        job->row->_setAutopilot(LogState::Skipped, reason, 0.0);
        job->row->_setSbc(LogState::Skipped, reason, 0.0);
        job->apListDone = job->sbcListDone = true;
        job->apFinished = job->sbcFinished = true;
        _jobListed(job);
        return;
    }

    // Autopilot
    job->row->_setAutopilot(LogState::Listing, tr("listing"), 0.0);
    job->controller = new OnboardLogController(this);
    job->controller->setVehicle(vehicle);
    job->listTimer = new QTimer(this);
    job->listTimer->setSingleShot(true);
    (void) connect(job->listTimer, &QTimer::timeout, this, [this, job]() {
        qCWarning(FleetLogDownloaderLog) << "vehicle:" << job->vehicleId << "no answer to the log list request";
        _autopilotListed(job);
    });
    (void) connect(job->controller, &OnboardLogController::requestingListChanged, this, [this, job]() {
        if (!job->controller->property("requestingList").toBool()) {
            _autopilotListed(job);
        }
    });
    job->listTimer->start(kListTimeoutMs);
    job->controller->refresh();
    if (!job->controller->property("requestingList").toBool()) {
        _autopilotListed(job);
    }

    // SBC, in parallel
    _startSbcListing(job);
}

void FleetLogDownloader::_autopilotListed(Job* job)
{
    if (job->apListDone || job->aborted) {
        return;
    }
    job->apListDone = true;
    job->listTimer->stop();

    const QmlObjectListModel* const model = qvariant_cast<QmlObjectListModel*>(job->controller->property("model"));
    QGCOnboardLogEntry* latest = nullptr;
    for (int i = 0; model && (i < model->count()); i++) {
        QGCOnboardLogEntry* const entry = model->value<QGCOnboardLogEntry*>(i);
        if (entry && entry->received() && (!latest || (entry->id() > latest->id()))) {
            latest = entry;
        }
    }

    if (latest) {
        job->apHasEntry = true;
        job->apEntry = latest;
        if (downloaderValidTime(latest->time())) {
            job->apTime = latest->time();
        }
        const QString time = job->apTime.isValid() ? job->apTime.toLocalTime().toString(QStringLiteral("hh:mm"))
                                                   : QStringLiteral("--:--");
        job->row->_setAutopilot(
            LogState::Waiting, QStringLiteral("#%1 · %2 · %3").arg(latest->id()).arg(time).arg(latest->sizeStr()), 0.0);
    }

    _jobListed(job);
}

void FleetLogDownloader::_startSbcListing(Job* job)
{
    const VehicleSbc* const sbc = job->vehicle ? job->vehicle->sbc() : nullptr;
    const QString address = sbc ? sbc->logUrl() : QString();
    if (address.isEmpty()) {
        job->row->_setSbc(LogState::Skipped, tr("no SBC log address"), 0.0);
        job->sbcListDone = true;
        job->sbcFinished = true;
        _jobListed(job);
        return;
    }

    job->row->_setSbc(LogState::Listing, tr("listing"), 0.0);
    const QUrl base(address);
    QNetworkReply* const reply = _request(base, false);
    (void) connect(reply, &QNetworkReply::finished, this, [this, job, reply, base]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            job->row->_setSbc(LogState::Failed, reply->errorString(), 0.0);
            job->sbcListDone = true;
            job->sbcFinished = true;
            _jobListed(job);
            return;
        }

        static const QRegularExpression href(QStringLiteral("href\\s*=\\s*[\"']([^\"']+)[\"']"),
                                             QRegularExpression::CaseInsensitiveOption);
        QSet<QString> seen;
        QRegularExpressionMatchIterator matches = href.globalMatch(QString::fromUtf8(reply->readAll()));
        while (matches.hasNext()) {
            const QString link = matches.next().captured(1);
            if (link.endsWith(QLatin1Char('/')) || link.startsWith(QLatin1Char('?')) ||
                link.startsWith(QLatin1Char('#')) || link.startsWith(QStringLiteral(".."))) {
                continue;
            }

            SbcFile file;
            file.url = base.resolved(QUrl(link));
            const bool sameServer = (file.url.scheme() == base.scheme()) && (file.url.host() == base.host()) &&
                                    (file.url.port() == base.port());
            // The last segment of the path, decoded once: whatever the SBC lists may become a file name here
            const QString encodedPath = file.url.path(QUrl::FullyEncoded);
            file.name =
                QUrl::fromPercentEncoding(encodedPath.mid(encodedPath.lastIndexOf(QLatin1Char('/')) + 1).toUtf8());
            if (!sameServer || !_simpleFileName(file.name) || seen.contains(file.name)) {
                continue;
            }
            seen.insert(file.name);
            job->sbcFiles.append(file);
        }

        job->headPending = static_cast<int>(job->sbcFiles.size());
        if (job->headPending == 0) {
            job->sbcListDone = true;
            _jobListed(job);
            return;
        }

        for (int i = 0; i < job->sbcFiles.size(); i++) {
            QNetworkReply* const head = _request(job->sbcFiles.at(i).url, true);
            (void) connect(head, &QNetworkReply::finished, this, [this, job, head, i]() {
                head->deleteLater();
                if (head->error() == QNetworkReply::NoError) {
                    job->sbcFiles[i].modified = head->header(QNetworkRequest::LastModifiedHeader).toDateTime();
                }
                _sbcHeadFinished(job);
            });
        }
    });
}

bool FleetLogDownloader::_simpleFileName(const QString& name)
{
    if (name.isEmpty() || name.startsWith(QLatin1Char('.')) || name.contains(QStringLiteral(".."))) {
        return false;
    }

    return std::none_of(name.cbegin(), name.cend(), [](QChar c) {
        return (c == QLatin1Char('/')) || (c == QLatin1Char('\\')) || (c == QLatin1Char(':')) || (c.unicode() < 0x20);
    });
}

QString FleetLogDownloader::_uniqueFolder(const QString& base) const
{
    QString folder = base;
    for (int suffix = 2; QFileInfo::exists(folder); suffix++) {
        folder = QStringLiteral("%1_%2").arg(base).arg(suffix);
    }
    return folder;
}

void FleetLogDownloader::_sbcHeadFinished(Job* job)
{
    if (job->aborted) {
        return;
    }

    job->headPending--;
    if (job->headPending > 0) {
        return;
    }

    job->sbcListDone = true;
    _jobListed(job);
}

void FleetLogDownloader::_jobListed(Job* job)
{
    Q_UNUSED(job);
    if (!_busy) {
        return;
    }

    for (const Job* const other : std::as_const(_jobs)) {
        if (!other->apListDone || !other->sbcListDone) {
            return;
        }
    }

    _startAllDownloads();
}

void FleetLogDownloader::_startAllDownloads()
{
    if (!_busy || !_folder.isEmpty()) {
        return;
    }

    // The folder carries the start of the most recent flight of the fleet
    QDateTime latest;
    for (const Job* const job : std::as_const(_jobs)) {
        if (job->apTime.isValid() && (!latest.isValid() || (job->apTime > latest))) {
            latest = job->apTime;
        }
    }
    const QDateTime folderTime = latest.isValid() ? latest.toLocalTime() : QDateTime::currentDateTime();
    // Downloading the same flight again, or after the program was restarted, must not replace what is there
    _folder = _uniqueFolder(QDir(_rootDirectory()).filePath(folderTime.toString(QStringLiteral("yyyy-MM-dd_HHmm"))));
    if (!QDir().mkpath(_folder)) {
        qCWarning(FleetLogDownloaderLog) << "cannot create" << _folder;
    }
    emit folderChanged();

    const QList<Job*> jobs = _jobs;
    for (Job* const job : jobs) {
        _startDownloads(job);
    }
}

void FleetLogDownloader::_startDownloads(Job* job)
{
    if (job->aborted) {
        return;
    }

    const QString vehicleDirectory = QDir(_folder).filePath(QStringLiteral("Vehicle_%1").arg(job->vehicleId));
    const int marginMin = kFlightMarginMin;
    const auto fromFlight = [&](const SbcFile& file) {
        return !job->apTime.isValid() ||
               (file.modified.isValid() && (file.modified >= job->apTime.addSecs(-marginMin * 60)));
    };

    const bool sbcUsable = (job->row->sbcState() == LogState::Listing);
    QList<SbcFile> bins;
    QList<SbcFile> others;
    if (sbcUsable) {
        for (const SbcFile& file : std::as_const(job->sbcFiles)) {
            if (downloaderIsBin(file.name)) {
                if (fromFlight(file)) {
                    bins.append(file);
                }
            } else if (!job->apTime.isValid() || fromFlight(file)) {
                others.append(file);
            }
        }
        if (!job->apTime.isValid() && (bins.size() > 1)) {
            // Without a flight time only the newest .bin of the SBC counts
            std::sort(bins.begin(), bins.end(),
                      [](const SbcFile& a, const SbcFile& b) { return a.modified > b.modified; });
            bins = {bins.first()};
        }
    }

    // Autopilot log: the SBC has it when it recorded the .bin itself, otherwise it comes over MAVLink
    if (!job->apFinished) {
        if (!bins.isEmpty()) {
            job->viaSbc = true;
            _startHttpPart(job, bins, QDir(vehicleDirectory).filePath(QStringLiteral("autopilot")), true);
        } else if (job->apHasEntry) {
            _downloadFromMavlink(job);
        } else {
            job->row->_setAutopilot(LogState::Skipped, tr("no logs on the vehicle"), 0.0);
            job->apFinished = true;
        }
    }

    // The other SBC files
    if (sbcUsable) {
        if (!others.isEmpty()) {
            _startHttpPart(job, others, QDir(vehicleDirectory).filePath(QStringLiteral("sbc")), false);
        } else {
            job->row->_setSbc(LogState::Done, tr("no files from this flight"), 1.0);
            job->sbcFinished = true;
        }
    }

    _jobFinished(job);
}

void FleetLogDownloader::_downloadFromMavlink(Job* job)
{
    QGCOnboardLogEntry* const entry = job->apEntry;
    if (!entry || !job->controller) {
        job->row->_setAutopilot(LogState::Failed, tr("the log entry is gone"), 0.0);
        job->apFinished = true;
        return;
    }

    const QString directory = QDir(_folder).filePath(QStringLiteral("Vehicle_%1/autopilot").arg(job->vehicleId));
    (void) QDir().mkpath(directory);

    const QString listedText = job->row->autopilotText();
    job->row->_setAutopilot(LogState::Downloading, listedText, 0.0);

    const QPointer<QGCOnboardLogEntry> weakEntry = entry;
    const auto update = [this, job, weakEntry, listedText]() {
        if (job->aborted || !weakEntry) {
            return;
        }

        const QString status = weakEntry->status();
        if (status == tr("Downloaded")) {
            job->row->_setAutopilot(LogState::Done, listedText, 1.0);
            job->apFinished = true;
        } else if ((status == tr("Error")) || (status == tr("Canceled"))) {
            job->row->_setAutopilot(LogState::Failed, status, 0.0);
            job->apFinished = true;
        } else {
            job->row->_setAutopilot(LogState::Downloading, listedText, 0.5);
            return;
        }
        _jobFinished(job);
    };
    (void) connect(entry, &QGCOnboardLogEntry::statusChanged, this, update);
    (void) connect(job->controller, &OnboardLogController::downloadingLogsChanged, this, [this, job, update]() {
        if (!job->aborted && !job->controller->property("downloadingLogs").toBool() && !job->apFinished) {
            update();
            if (!job->apFinished) {
                job->row->_setAutopilot(LogState::Failed, tr("download stopped"), 0.0);
                job->apFinished = true;
                _jobFinished(job);
            }
        }
    });

    entry->setSelected(true);
    job->controller->download(directory);
}

void FleetLogDownloader::_startHttpPart(Job* job, const QList<SbcFile>& files, const QString& directory,
                                        bool autopilotPart)
{
    Job::HttpPart& part = autopilotPart ? job->apHttp : job->sbcHttp;
    part.queue = files;
    part.directory = directory;
    part.total = static_cast<int>(files.size());
    part.done = 0;
    part.failed = 0;
    part.partial = 0.0;
    part.names.clear();

    (void) QDir().mkpath(directory);
    if (autopilotPart) {
        job->row->_setAutopilot(LogState::Downloading, files.first().name + tr(" · via SBC"), 0.0);
    } else {
        job->row->_setSbc(LogState::Downloading, tr("%1 files").arg(files.size()), 0.0);
    }
    _httpNext(job, autopilotPart);
}

void FleetLogDownloader::_httpNext(Job* job, bool autopilotPart)
{
    if (job->aborted) {
        return;
    }

    Job::HttpPart& part = autopilotPart ? job->apHttp : job->sbcHttp;

    const auto publish = [this, job, autopilotPart](LogState state) {
        const Job::HttpPart& p = autopilotPart ? job->apHttp : job->sbcHttp;
        const double progress = (p.total > 0) ? ((p.done + p.failed + p.partial) / p.total) : 1.0;
        const QString text =
            autopilotPart ? (p.names.join(QStringLiteral(", ")) + tr(" · via SBC")) : tr("%1 files").arg(p.done);
        if (autopilotPart) {
            job->row->_setAutopilot(state, p.names.isEmpty() ? job->row->autopilotText() : text, progress);
        } else {
            job->row->_setSbc(state, text, progress);
        }
    };

    if (part.queue.isEmpty()) {
        const LogState state = (part.failed == 0) ? LogState::Done : LogState::Failed;
        publish(state);
        if (state == LogState::Failed) {
            const QString reason = tr("%1 of %2 files failed").arg(part.failed).arg(part.total);
            if (autopilotPart) {
                job->row->_setAutopilot(LogState::Failed, reason, job->row->autopilotProgress());
            } else {
                job->row->_setSbc(LogState::Failed, reason, job->row->sbcProgress());
            }
        }
        _partFinished(job, autopilotPart);
        return;
    }

    const SbcFile file = part.queue.takeFirst();
    // Written under a temporary name, so a failed transfer never leaves a truncated file or replaces an old one
    const QString target = QDir(part.directory).filePath(file.name);
    auto output = std::make_shared<QFile>(target + QStringLiteral(".part"));
    if (!output->open(QIODevice::WriteOnly)) {
        qCWarning(FleetLogDownloaderLog) << "cannot write" << output->fileName();
        part.failed++;
        _httpNext(job, autopilotPart);
        return;
    }

    QNetworkReply* const reply = _request(file.url, false);
    (void) connect(reply, &QNetworkReply::readyRead, this, [reply, output]() { output->write(reply->readAll()); });
    (void) connect(reply, &QNetworkReply::downloadProgress, this,
                   [job, autopilotPart, publish](qint64 received, qint64 total) {
                       Job::HttpPart& p = autopilotPart ? job->apHttp : job->sbcHttp;
                       p.partial = (total > 0) ? (static_cast<double>(received) / total) : 0.0;
                       publish(LogState::Downloading);
                   });
    (void) connect(reply, &QNetworkReply::finished, this, [this, job, autopilotPart, reply, output, file, target]() {
        reply->deleteLater();
        output->write(reply->readAll());
        output->close();

        Job::HttpPart& p = autopilotPart ? job->apHttp : job->sbcHttp;
        p.partial = 0.0;
        const bool stored = (reply->error() == QNetworkReply::NoError) &&
                            (!QFile::exists(target) || QFile::remove(target)) && output->rename(target);
        if (stored) {
            p.done++;
            p.names.append(file.name);
        } else {
            qCWarning(FleetLogDownloaderLog) << "vehicle:" << job->vehicleId << file.url << reply->errorString();
            p.failed++;
            (void) output->remove();
        }
        _httpNext(job, autopilotPart);
    });
}

void FleetLogDownloader::_partFinished(Job* job, bool autopilotPart)
{
    if (autopilotPart) {
        job->apFinished = true;
    } else {
        job->sbcFinished = true;
    }
    _jobFinished(job);
}

void FleetLogDownloader::_jobFinished(Job* job)
{
    Q_UNUSED(job);
    for (const Job* const other : std::as_const(_jobs)) {
        if (!other->apFinished || !other->sbcFinished) {
            return;
        }
    }

    // All parts are done: a status update can call this again, so run the end once
    if (!_busy) {
        return;
    }
    _downloadTlog();
}

void FleetLogDownloader::_downloadTlog()
{
    QString source;
    QString error;
    if (!MAVLinkProtocol::instance()->flushCurrentLog(&source, &error)) {
        _tlogText = error;
        _tlogDone = false;
        emit tlogChanged();
        _finish();
        return;
    }

    // A session's log can be hundreds of MB, so the copy runs away from the UI thread
    const QString destination = QDir(_folder).filePath(QStringLiteral("telemetry.tlog"));
    auto* const watcher = new QFutureWatcher<QString>(this);
    _tlogCopy = watcher;
    (void) connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, destination]() {
        const QString copyError = watcher->result();
        watcher->deleteLater();
        if (copyError.isEmpty()) {
            _tlogText = tr("telemetry.tlog · %1 MB").arg(QFileInfo(destination).size() / (1024.0 * 1024.0), 0, 'f', 1);
            _tlogDone = true;
        } else {
            _tlogText = copyError;
            _tlogDone = false;
        }
        emit tlogChanged();
        _finish();
    });
    watcher->setFuture(QtConcurrent::run([source, destination]() -> QString {
        if (QFile::exists(destination)) {
            return QObject::tr("%1 already exists").arg(destination);
        }
        if (!QFile::copy(source, destination)) {
            return QObject::tr("cannot copy the telemetry log to %1").arg(destination);
        }
        return QString();
    }));
}

void FleetLogDownloader::_finish()
{
    int succeeded = 0;
    QList<int> ids;
    for (const Job* const job : std::as_const(_jobs)) {
        ids.append(job->vehicleId);
        if ((job->row->autopilotState() != LogState::Failed) && (job->row->sbcState() != LogState::Failed)) {
            succeeded++;
        }
    }

    _setBusy(false);
    FleetOperatorLog::instance()->record(QStringLiteral("Fleet logs"), ids,
                                         tr("%1 of %2 vehicles").arg(succeeded).arg(_jobs.size()));
    emit finished();
}

FleetLogVehicle::FleetLogVehicle(QObject* parent)
    : QObject(parent)
{}

void FleetLogVehicle::_setAutopilot(State state, const QString& text, double progress)
{
    if ((_autopilotState != state) || (_autopilotText != text) ||
        !qFuzzyCompare(1.0 + _autopilotProgress, 1.0 + progress)) {
        _autopilotState = state;
        _autopilotText = text;
        _autopilotProgress = progress;
        emit changed();
    }
}

void FleetLogVehicle::_setSbc(State state, const QString& text, double progress)
{
    if ((_sbcState != state) || (_sbcText != text) || !qFuzzyCompare(1.0 + _sbcProgress, 1.0 + progress)) {
        _sbcState = state;
        _sbcText = text;
        _sbcProgress = progress;
        emit changed();
    }
}
