#include "FleetOperatorLog.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDate>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QTextStream>
#include <QtQml/QJSEngine>

#include "AppSettings.h"
#include "Fact.h"
#include "QGCLoggingCategory.h"
#include "SettingsManager.h"

QGC_LOGGING_CATEGORY(FleetOperatorLogLog, "Vehicle.FleetOperatorLog")

namespace {

QString operatorLogField(const QString& text)
{
    if (!text.contains(QLatin1Char(';')) && !text.contains(QLatin1Char('"')) && !text.contains(QLatin1Char('\n'))) {
        return text;
    }

    QString quoted = text;
    quoted.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QLatin1Char('"') + quoted + QLatin1Char('"');
}

}  // namespace

FleetOperatorLog::FleetOperatorLog(QObject* parent)
    : QAbstractListModel(parent)
{
    _filePath = _fileForDate(QDate::currentDate());
}

FleetOperatorLog* FleetOperatorLog::instance()
{
    static FleetOperatorLog* const log = new FleetOperatorLog(QCoreApplication::instance());
    return log;
}

FleetOperatorLog* FleetOperatorLog::create(QQmlEngine*, QJSEngine*)
{
    FleetOperatorLog* const log = instance();
    QJSEngine::setObjectOwnership(log, QJSEngine::CppOwnership);
    return log;
}

QString FleetOperatorLog::_directory() const
{
    if (!_directoryOverride.isEmpty()) {
        return _directoryOverride;
    }

    const QString savePath = SettingsManager::instance()->appSettings()->savePath()->rawValueString();
    return QDir(savePath).filePath(QStringLiteral("BeSwarm/OperatorLog"));
}

QString FleetOperatorLog::_fileForDate(const QDate& date) const
{
    return QDir(_directory()).filePath(date.toString(QStringLiteral("yyyy-MM-dd")) + QStringLiteral(".csv"));
}

#ifdef QGC_UNITTEST_BUILD
void FleetOperatorLog::setDirectoryForTest(const QString& directory)
{
    _directoryOverride = directory;
    _filePath = _fileForDate(QDate::currentDate());
}
#endif

int FleetOperatorLog::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }

    return static_cast<int>(_entries.size());
}

QVariant FleetOperatorLog::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || (index.row() < 0) || (index.row() >= _entries.size())) {
        return {};
    }

    const Entry& entry = _entries.at(index.row());
    switch (role) {
        case TimeRole:
            return entry.time.toString(QStringLiteral("hh:mm:ss"));
        case ActionRole:
            return entry.action;
        case VehiclesRole:
            return entry.vehicles;
        case ResultRole:
            return entry.result;
        default:
            return {};
    }
}

QHash<int, QByteArray> FleetOperatorLog::roleNames() const
{
    return {
        {TimeRole, "time"},
        {ActionRole, "action"},
        {VehiclesRole, "vehicles"},
        {ResultRole, "result"},
    };
}

void FleetOperatorLog::record(const QString& action, const QList<int>& vehicleIds, const QString& result)
{
    const QDateTime now = QDateTime::currentDateTime();

    QStringList idTexts;
    for (const int vehicleId : vehicleIds) {
        idTexts.append(QString::number(vehicleId));
    }

    Entry entry;
    entry.time = now;
    entry.action = action;
    entry.vehicles = idTexts.isEmpty() ? tr("fleet") : idTexts.join(QStringLiteral(", "));
    entry.result = result;

    // One short write per line: nothing is lost when the program closes
    if (QDir().mkpath(_directory())) {
        _filePath = _fileForDate(now.date());
        QFile file(_filePath);
        if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            QTextStream stream(&file);
            stream << now.toString(Qt::ISODate) << ';' << operatorLogField(action) << ';'
                   << operatorLogField(idTexts.join(QLatin1Char(' '))) << ';' << operatorLogField(result) << '\n';
        } else {
            qCWarning(FleetOperatorLogLog) << "cannot write" << _filePath << file.errorString();
        }
    } else {
        qCWarning(FleetOperatorLogLog) << "cannot create" << _directory();
    }

    beginInsertRows(QModelIndex(), static_cast<int>(_entries.size()), static_cast<int>(_entries.size()));
    _entries.append(entry);
    endInsertRows();
    emit countChanged();
}

void FleetOperatorLog::recordFromQml(const QString& action, const QVariantList& vehicleIds, const QString& result)
{
    QList<int> ids;
    for (const QVariant& vehicleId : vehicleIds) {
        ids.append(vehicleId.toInt());
    }
    record(action, ids, result);
}

QString FleetOperatorLog::exportCsv(const QString& path) const
{
    const QString source = _fileForDate(QDate::currentDate());
    if (!QFile::exists(source)) {
        return tr("Nothing was recorded today");
    }

    if (QFile::exists(path) && !QFile::remove(path)) {
        return tr("Cannot write %1").arg(path);
    }
    if (!QFile::copy(source, path)) {
        return tr("Cannot write %1").arg(path);
    }
    return QString();
}
