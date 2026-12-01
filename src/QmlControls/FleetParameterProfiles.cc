#include "FleetParameterProfiles.h"

#include <algorithm>

#include <QtCore/QCoreApplication>
#include <QtCore/QDateTime>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSaveFile>
#include <QtCore/QTextStream>
#include <QtQml/QJSEngine>

#include "AppMessages.h"
#include "AppSettings.h"
#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FactMetaData.h"
#include "FleetOperatorLog.h"
#include "FleetParameterController.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QGCLoggingCategory.h"
#include "QGCMAVLink.h"
#include "QmlObjectListModel.h"
#include "SettingsManager.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(FleetProfilesLog, "QmlControls.FleetParameterProfiles")

namespace {

constexpr int kProfileSbcComponentId = MAV_COMP_ID_ONBOARD_COMPUTER;

QString profileVehicleLabel(const Vehicle* vehicle)
{
    return QObject::tr("Vehicle %1 · %2").arg(vehicle->id()).arg(vehicle->firmwareLabel());
}

QString profileVehicleClassName(const Vehicle* vehicle)
{
    return QGCMAVLink::vehicleClassToInternalString(vehicle->vehicleClass());
}

/// 1 for the autopilot, 191 for the SBC: the parameter component a profile entry belongs to
int profileComponentOf(int componentId)
{
    return (componentId == kProfileSbcComponentId) ? kProfileSbcComponentId : 1;
}

int profileVehicleComponent(int entryComponentId)
{
    return (entryComponentId == kProfileSbcComponentId) ? kProfileSbcComponentId : ParameterManager::defaultComponentId;
}

bool profileIsIntegerType(int mavType)
{
    return (mavType >= MAV_PARAM_TYPE_UINT8) && (mavType <= MAV_PARAM_TYPE_INT64);
}

QVariant profileParseNumber(const QString& text, int mavType, bool* ok)
{
    if (profileIsIntegerType(mavType)) {
        const qlonglong integer = text.toLongLong(ok);
        if (*ok) {
            return integer;
        }
    }
    return text.toDouble(ok);
}

}  // namespace

FleetParameterProfiles::FleetParameterProfiles(QObject* parent)
    : QObject(parent)
{
    _reload();
}

FleetParameterProfiles* FleetParameterProfiles::instance()
{
    static FleetParameterProfiles* const profiles = new FleetParameterProfiles(QCoreApplication::instance());
    return profiles;
}

FleetParameterProfiles* FleetParameterProfiles::create(QQmlEngine*, QJSEngine*)
{
    FleetParameterProfiles* const profiles = instance();
    QJSEngine::setObjectOwnership(profiles, QJSEngine::CppOwnership);
    return profiles;
}

QString FleetParameterProfiles::profileDirectory() const
{
    if (!_directoryOverride.isEmpty()) {
        return _directoryOverride;
    }

    const QString savePath = SettingsManager::instance()->appSettings()->savePath()->rawValueString();
    return QDir(savePath).filePath(QStringLiteral("BeSwarm/Profiles"));
}

#ifdef QGC_UNITTEST_BUILD
void FleetParameterProfiles::setProfileDirectoryForTest(const QString& directory)
{
    _directoryOverride = directory;
    _reload();
}
#endif

QString FleetParameterProfiles::_filePath(const QString& name) const
{
    return QDir(profileDirectory()).filePath(name + QStringLiteral(".json"));
}

void FleetParameterProfiles::_reload()
{
    QStringList names;
    const QFileInfoList files = QDir(profileDirectory()).entryInfoList({QStringLiteral("*.json")}, QDir::Files);
    for (const QFileInfo& file : files) {
        names.append(file.completeBaseName());
    }
    names.sort(Qt::CaseInsensitive);

    _cache.clear();
    if (names != _profiles) {
        _profiles = names;
        emit profilesChanged();
    }
}

QString FleetParameterProfiles::_validateNewName(const QString& name) const
{
    static const QRegularExpression invalid(QStringLiteral("[/\\\\:]"));
    if (name.trimmed().isEmpty() || name.contains(invalid) || QFile::exists(_filePath(name))) {
        return tr("Invalid or existing profile name");
    }
    return QString();
}

bool FleetParameterProfiles::_read(const QString& name, QJsonObject* profile) const
{
    QFile file(_filePath(name));
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if ((parseError.error != QJsonParseError::NoError) || !document.isObject()) {
        qCWarning(FleetProfilesLog) << "profile" << name << "is not valid:" << parseError.errorString();
        return false;
    }

    *profile = document.object();
    return true;
}

QString FleetParameterProfiles::_write(const QString& name, const QJsonObject& profile) const
{
    if (!QDir().mkpath(profileDirectory())) {
        return tr("Cannot create the folder %1").arg(profileDirectory());
    }

    QSaveFile file(_filePath(name));
    if (!file.open(QIODevice::WriteOnly) || (file.write(QJsonDocument(profile).toJson()) < 0) || !file.commit()) {
        return tr("Cannot write the profile: %1").arg(file.errorString());
    }
    return QString();
}

QString FleetParameterProfiles::createFromVehicle(const QString& name, Vehicle* vehicle)
{
    const QString nameError = _validateNewName(name);
    if (!nameError.isEmpty()) {
        return nameError;
    }

    ParameterManager* const parameterManager = vehicle ? vehicle->parameterManager() : nullptr;
    if (!parameterManager || !parameterManager->parametersReady()) {
        return tr("Parameters not loaded");
    }

    QJsonArray parameters;
    const QList<int> componentIds = {ParameterManager::defaultComponentId, kProfileSbcComponentId};
    for (const int componentId : componentIds) {
        if ((componentId == kProfileSbcComponentId) &&
            !parameterManager->componentIds().contains(kProfileSbcComponentId)) {
            continue;
        }

        QStringList names = parameterManager->parameterNames(componentId);
        names.sort();
        for (const QString& parameterName : std::as_const(names)) {
            if (isExcluded(parameterName)) {
                continue;
            }

            Fact* const fact = parameterManager->getParameter(componentId, QStringLiteral("noremap.") + parameterName);
            parameters.append(QJsonObject{
                {QStringLiteral("componentId"), profileComponentOf(componentId)},
                {QStringLiteral("name"), parameterName},
                {QStringLiteral("rawValue"), QJsonValue::fromVariant(fact->rawValue())},
                {QStringLiteral("mavType"), static_cast<int>(ParameterManager::factTypeToMavType(fact->type()))},
                {QStringLiteral("rawUnits"), fact->rawUnits()},
            });
        }
    }

    const QJsonObject profile{
        {QStringLiteral("version"), 1},
        {QStringLiteral("firmware"), vehicle->firmwareLabel()},
        {QStringLiteral("vehicleClass"), profileVehicleClassName(vehicle)},
        {QStringLiteral("created"), QDateTime::currentDateTime().toString(Qt::ISODate)},
        {QStringLiteral("source"), tr("Vehicle %1").arg(vehicle->id())},
        {QStringLiteral("parameters"), parameters},
    };

    const QString error = _write(name, profile);
    if (error.isEmpty()) {
        _reload();
    }
    return error;
}

QString FleetParameterProfiles::importParamsFile(const QString& name, const QString& path)
{
    const QString nameError = _validateNewName(name);
    if (!nameError.isEmpty()) {
        return nameError;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return tr("Cannot open %1").arg(path);
    }

    QJsonArray parameters;
    QTextStream stream(&file);
    while (!stream.atEnd()) {
        const QString line = stream.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }

        QString parameterName;
        QString valueText;
        int componentId = 1;
        int mavType = MAV_PARAM_TYPE_REAL32;

        const QStringList columns = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        bool sysIdOk = false;
        bool compIdOk = false;
        if (columns.size() >= 5) {
            (void) columns.at(0).toInt(&sysIdOk);
            componentId = profileComponentOf(columns.at(1).toInt(&compIdOk));
        }
        if (sysIdOk && compIdOk) {
            parameterName = columns.at(2);
            valueText = columns.at(3);
            mavType = columns.at(4).toInt();
        } else {
            const QStringList pair = line.split(QLatin1Char(','));
            if (pair.size() != 2) {
                continue;
            }
            parameterName = pair.at(0).trimmed();
            valueText = pair.at(1).trimmed();
        }

        bool valueOk = false;
        const QVariant value = profileParseNumber(valueText, mavType, &valueOk);
        if (parameterName.isEmpty() || !valueOk) {
            continue;
        }

        parameters.append(QJsonObject{
            {QStringLiteral("componentId"), componentId},
            {QStringLiteral("name"), parameterName},
            {QStringLiteral("rawValue"), QJsonValue::fromVariant(value)},
            {QStringLiteral("mavType"), mavType},
            {QStringLiteral("rawUnits"), QString()},
        });
    }

    if (parameters.isEmpty()) {
        return tr("No parameters found in %1").arg(path);
    }

    const QJsonObject profile{
        {QStringLiteral("version"), 1},
        {QStringLiteral("firmware"), QString()},
        {QStringLiteral("vehicleClass"), QString()},
        {QStringLiteral("created"), QDateTime::currentDateTime().toString(Qt::ISODate)},
        {QStringLiteral("source"), QFileInfo(path).fileName()},
        {QStringLiteral("parameters"), parameters},
    };

    const QString error = _write(name, profile);
    if (error.isEmpty()) {
        _reload();
    }
    return error;
}

QString FleetParameterProfiles::exportParamsFile(const QString& name, const QString& path) const
{
    QJsonObject profile;
    if (!_read(name, &profile)) {
        return tr("Cannot read profile %1").arg(name);
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return tr("Cannot write %1").arg(path);
    }

    QTextStream stream(&file);
    stream << "# BeSwarm profile " << name << "\n";
    stream << "# Vehicle-Id Component-Id Name Value Type\n";
    const QJsonArray parameters = profile.value(QStringLiteral("parameters")).toArray();
    for (const QJsonValue& value : parameters) {
        const QJsonObject parameter = value.toObject();
        stream << "1\t" << parameter.value(QStringLiteral("componentId")).toInt(1) << "\t"
               << parameter.value(QStringLiteral("name")).toString() << "\t"
               << QString::number(parameter.value(QStringLiteral("rawValue")).toDouble(), 'g', 17) << "\t"
               << parameter.value(QStringLiteral("mavType")).toInt(MAV_PARAM_TYPE_REAL32) << "\n";
    }
    stream.flush();

    return file.commit() ? QString() : tr("Cannot write %1").arg(path);
}

QString FleetParameterProfiles::rename(const QString& from, const QString& to)
{
    if (!QFile::exists(_filePath(from))) {
        return tr("Cannot read profile %1").arg(from);
    }
    const QString nameError = _validateNewName(to);
    if (!nameError.isEmpty()) {
        return nameError;
    }

    if (!QFile::rename(_filePath(from), _filePath(to))) {
        return tr("Cannot rename profile %1").arg(from);
    }

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    if (settings->currentProfile() == from) {
        settings->setCurrentProfile(to);
    }
    _reload();
    return QString();
}

void FleetParameterProfiles::remove(const QString& name)
{
    if (QFile::remove(_filePath(name))) {
        BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
        if (settings->currentProfile() == name) {
            settings->setCurrentProfile(QString());
        }
        _reload();
    }
}

QVariantMap FleetParameterProfiles::info(const QString& name) const
{
    return _parsed(name).info;
}

const FleetParameterProfiles::Parsed& FleetParameterProfiles::_parsed(const QString& name) const
{
    const auto cached = _cache.constFind(name);
    if (cached != _cache.constEnd()) {
        return *cached;
    }

    Parsed parsed;
    QJsonObject profile;
    if (_read(name, &profile)) {
        parsed.valid = true;
        int autopilotCount = 0;
        int sbcCount = 0;
        const QJsonArray parameters = profile.value(QStringLiteral("parameters")).toArray();
        for (const QJsonValue& value : parameters) {
            const QJsonObject parameter = value.toObject();
            Entry entry;
            entry.componentId = parameter.value(QStringLiteral("componentId")).toInt(1);
            entry.name = parameter.value(QStringLiteral("name")).toString();
            entry.rawValue = parameter.value(QStringLiteral("rawValue")).toVariant();
            entry.mavType = parameter.value(QStringLiteral("mavType")).toInt();
            entry.rawUnits = parameter.value(QStringLiteral("rawUnits")).toString();
            parsed.entriesByComponent[entry.componentId].append(entry);
            if (entry.componentId == kProfileSbcComponentId) {
                sbcCount++;
            } else {
                autopilotCount++;
            }
        }

        parsed.info = {
            {QStringLiteral("firmware"), profile.value(QStringLiteral("firmware")).toString()},
            {QStringLiteral("vehicleClass"), profile.value(QStringLiteral("vehicleClass")).toString()},
            {QStringLiteral("created"), profile.value(QStringLiteral("created")).toString()},
            {QStringLiteral("source"), profile.value(QStringLiteral("source")).toString()},
            {QStringLiteral("autopilotCount"), autopilotCount},
            {QStringLiteral("sbcCount"), sbcCount},
        };
    }

    return *_cache.insert(name, parsed);
}

bool FleetParameterProfiles::isExcluded(const QString& parameterName) const
{
    // The patterns are compiled again only when the list in the settings has changed
    const QStringList patterns = BeSwarmFleetSettings::instance()->profileExclusions();
    if (patterns != _exclusionPatterns) {
        _exclusionPatterns = patterns;
        _exclusionExpressions.clear();
        for (const QString& pattern : std::as_const(_exclusionPatterns)) {
            _exclusionExpressions.append(QRegularExpression(
                QRegularExpression::anchoredPattern(QRegularExpression::wildcardToRegularExpression(pattern)),
                QRegularExpression::CaseInsensitiveOption));
        }
    }

    return std::any_of(
        _exclusionExpressions.cbegin(), _exclusionExpressions.cend(),
        [&parameterName](const QRegularExpression& expression) { return expression.match(parameterName).hasMatch(); });
}

QList<FleetParameterProfiles::Entry> FleetParameterProfiles::entries(const QString& name, int componentId) const
{
    return _parsed(name).entriesByComponent.value(componentId);
}

bool FleetParameterProfiles::profileFitsVehicle(const QString& name, Vehicle* vehicle) const
{
    return vehicleBlockedReason(name, vehicle).isEmpty();
}

QString FleetParameterProfiles::vehicleBlockedReason(const QString& name, Vehicle* vehicle) const
{
    if (!vehicle || !vehicle->parameterManager()) {
        return tr("Vehicle disconnected");
    }

    const QString profileClass = _parsed(name).info.value(QStringLiteral("vehicleClass")).toString();
    if (!profileClass.isEmpty() && (profileClass != profileVehicleClassName(vehicle))) {
        return tr("Different vehicle type");
    }
    if (!vehicle->parameterManager()->parametersReady()) {
        return tr("Parameters not loaded");
    }
    return QString();
}

QString FleetParameterProfiles::valueText(Fact* fact, const QVariant& rawValue)
{
    if (!fact || !fact->metaData()) {
        return rawValue.toString();
    }

    const QVariant cooked = fact->metaData()->rawTranslator()(rawValue);
    const FactMetaData::ValueType_t type = fact->type();
    const QString text = ((type == FactMetaData::valueTypeFloat) || (type == FactMetaData::valueTypeDouble))
                             ? QString::number(cooked.toDouble(), 'f', fact->decimalPlaces())
                             : cooked.toString();
    const QString units = fact->cookedUnits();
    return units.isEmpty() ? text : (text + QStringLiteral(" ") + units);
}

FleetParameterProfiles::Resolution FleetParameterProfiles::resolveEntry(Vehicle* vehicle, const Entry& entry)
{
    Resolution resolution;
    ParameterManager* const parameterManager = vehicle ? vehicle->parameterManager() : nullptr;
    if (!parameterManager || !parameterManager->parametersReady()) {
        resolution.reason = tr("Parameters not loaded");
        return resolution;
    }

    const int componentId = profileVehicleComponent(entry.componentId);
    const QString resolvedName = FleetParameterController::resolveParameterName(vehicle, componentId, entry.name);
    if (resolvedName.isEmpty()) {
        resolution.reason = tr("Not on this vehicle");
        return resolution;
    }

    Fact* const fact = parameterManager->getParameter(componentId, QStringLiteral("noremap.") + resolvedName);
    resolution.fact = fact;
    resolution.parameterName = resolvedName;
    resolution.readOnly = fact->readOnly();

    // The exclusions name what the vehicle has, so a profile written for an older firmware cannot reach them
    // through the name the parameter had back then
    if (instance()->isExcluded(resolvedName)) {
        resolution.reason = tr("Excluded from profiles");
        return resolution;
    }

    if (!entry.rawUnits.isEmpty()) {
        const QString unitsReason = FleetParameterController::unitsMismatchReason(entry.rawUnits, fact->rawUnits());
        if (!unitsReason.isEmpty()) {
            resolution.reason = unitsReason;
            return resolution;
        }
    } else if (resolvedName != entry.name) {
        // A renamed parameter may also have changed its unit (RTL_ALT in cm became RTL_ALT_M in m), and a
        // .params file does not say which one the value is in
        resolution.reason = tr("Renamed parameter with unknown units");
        return resolution;
    }

    QString error;
    if (!fact->metaData() ||
        !fact->metaData()->convertAndValidateRaw(entry.rawValue, false, resolution.typedValue, error)) {
        resolution.reason = error.isEmpty() ? tr("Invalid value") : error;
        return resolution;
    }

    resolution.status = FleetParameterWriter::rawValuesEqual(fact->type(), fact->rawValue(), resolution.typedValue)
                            ? Resolution::Status::Same
                            : Resolution::Status::Different;
    return resolution;
}

int FleetParameterProfiles::differenceCount(const QString& name, Vehicle* vehicle) const
{
    if (!vehicleBlockedReason(name, vehicle).isEmpty()) {
        return 0;
    }

    int differences = 0;
    for (const int componentId : {1, static_cast<int>(kProfileSbcComponentId)}) {
        const QList<Entry> profileEntries = entries(name, componentId);
        for (const Entry& entry : profileEntries) {
            if (isExcluded(entry.name)) {
                continue;
            }

            const Resolution resolution = resolveEntry(vehicle, entry);
            if ((resolution.status == Resolution::Status::Different) && !resolution.readOnly) {
                differences++;
            }
        }
    }
    return differences;
}

FleetProfileApplyVehicle::FleetProfileApplyVehicle(QObject* parent)
    : QObject(parent)
{}

void FleetProfileApplyVehicle::setSelected(bool selected)
{
    if (_selected != selected) {
        _selected = selected;
        emit selectedChanged();
    }
}

FleetProfileApplyController::FleetProfileApplyController(QObject* parent)
    : QObject(parent)
    , _vehicles(new QmlObjectListModel(this))
{}

void FleetProfileApplyController::_updateSelection()
{
    int changes = 0;
    int vehicles = 0;
    for (int i = 0; i < _vehicles->count(); i++) {
        const auto* const vehicle = qobject_cast<const FleetProfileApplyVehicle*>(_vehicles->get(i));
        if (vehicle && vehicle->selected()) {
            changes += static_cast<int>(vehicle->changes().size());
            vehicles++;
        }
    }

    if ((changes != _selectedChanges) || (vehicles != _selectedVehicles)) {
        _selectedChanges = changes;
        _selectedVehicles = vehicles;
    }
    emit selectionChanged();
}

void FleetProfileApplyController::prepare(const QString& profileName)
{
    if (_busy) {
        qCDebug(FleetProfilesLog) << "prepare ignored: the previous values are still being written";
        return;
    }

    _profileName = profileName;
    _vehicles->clearAndDeleteContents();

    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();
    const QmlObjectListModel* const fleet = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < fleet->count(); i++) {
        Vehicle* const vehicle = fleet->value<Vehicle*>(i);
        if (!vehicle) {
            continue;
        }

        auto* const applyVehicle = new FleetProfileApplyVehicle(this);
        applyVehicle->_vehicleId = static_cast<int>(vehicle->id());
        applyVehicle->_vehicleLabel = profileVehicleLabel(vehicle);

        const QString blocked = profiles->vehicleBlockedReason(profileName, vehicle);
        if (!blocked.isEmpty()) {
            applyVehicle->_notApplicable.append(
                QVariantMap{{QStringLiteral("name"), tr("All parameters")}, {QStringLiteral("reason"), blocked}});
        } else {
            for (const int componentId : {1, static_cast<int>(kProfileSbcComponentId)}) {
                const QList<FleetParameterProfiles::Entry> entries = profiles->entries(profileName, componentId);
                for (const FleetParameterProfiles::Entry& entry : entries) {
                    if (profiles->isExcluded(entry.name)) {
                        continue;
                    }

                    const FleetParameterProfiles::Resolution resolution =
                        FleetParameterProfiles::resolveEntry(vehicle, entry);
                    if (resolution.status == FleetParameterProfiles::Resolution::Status::NotApplicable) {
                        applyVehicle->_notApplicable.append(QVariantMap{{QStringLiteral("name"), entry.name},
                                                                        {QStringLiteral("reason"), resolution.reason}});
                    } else if (resolution.status == FleetParameterProfiles::Resolution::Status::Different) {
                        if (resolution.readOnly) {
                            applyVehicle->_notApplicable.append(
                                QVariantMap{{QStringLiteral("name"), entry.name},
                                            {QStringLiteral("reason"), tr("Read-only on this vehicle")}});
                        } else {
                            applyVehicle->_changes.append(QVariantMap{
                                {QStringLiteral("componentId"), entry.componentId},
                                {QStringLiteral("name"), resolution.parameterName},
                                {QStringLiteral("currentText"),
                                 FleetParameterProfiles::valueText(resolution.fact, resolution.fact->rawValue())},
                                {QStringLiteral("newText"),
                                 FleetParameterProfiles::valueText(resolution.fact, resolution.typedValue)},
                                {QStringLiteral("rawValue"), entry.rawValue},
                            });
                        }
                    }
                }
            }
        }

        applyVehicle->_selected = !applyVehicle->_changes.isEmpty();
        connect(applyVehicle, &FleetProfileApplyVehicle::selectedChanged, this,
                &FleetProfileApplyController::_updateSelection);
        _vehicles->append(applyVehicle);
    }

    _updateSelection();
}

void FleetProfileApplyController::apply()
{
    if (_busy) {
        qCDebug(FleetProfilesLog) << "apply ignored: the previous values are still being written";
        return;
    }

    _pending = 0;
    _failures.clear();
    int total = 0;

    struct Job
    {
        FleetProfileApplyVehicle* applyVehicle;
        Vehicle* vehicle;
        int componentId;
        QString name;
        QVariant rawValue;
    };

    QList<Job> jobs;

    for (int i = 0; i < _vehicles->count(); i++) {
        auto* const applyVehicle = qobject_cast<FleetProfileApplyVehicle*>(_vehicles->get(i));
        if (!applyVehicle || !applyVehicle->selected() || applyVehicle->_changes.isEmpty()) {
            continue;
        }

        Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(applyVehicle->vehicleId());
        applyVehicle->_succeeded = 0;
        applyVehicle->_failed = 0;
        for (const QVariant& change : std::as_const(applyVehicle->_changes)) {
            const QVariantMap map = change.toMap();
            jobs.append({applyVehicle, vehicle,
                         profileVehicleComponent(map.value(QStringLiteral("componentId")).toInt()),
                         map.value(QStringLiteral("name")).toString(), map.value(QStringLiteral("rawValue"))});
            total++;
        }
    }

    if (jobs.isEmpty()) {
        return;
    }

    _pending = total;
    _busy = true;
    emit busyChanged();

    for (const Job& job : std::as_const(jobs)) {
        const QPointer<FleetProfileApplyVehicle> guard(job.applyVehicle);
        const int vehicleId = job.applyVehicle->vehicleId();
        const QString name = job.name;
        FleetParameterWriter::write(
            job.vehicle, job.componentId, job.name, job.rawValue, kApplyTimeoutMs, this,
            [this, guard, vehicleId, name](bool succeeded, const QString& reason) {
                if (guard) {
                    if (succeeded) {
                        guard->_succeeded++;
                    } else {
                        guard->_failed++;
                    }
                    emit guard->progressChanged();
                }
                if (!succeeded) {
                    _failures.append(tr("Vehicle %1: %2 (%3)").arg(vehicleId).arg(name).arg(reason));
                }
                _pending--;
                _finishIfDone();
            });
    }
}

void FleetProfileApplyController::_finishIfDone()
{
    if (_pending > 0) {
        return;
    }

    int succeeded = 0;
    int failed = 0;
    int vehicles = 0;
    QList<int> ids;
    for (int i = 0; i < _vehicles->count(); i++) {
        const auto* const applyVehicle = qobject_cast<const FleetProfileApplyVehicle*>(_vehicles->get(i));
        if (applyVehicle && applyVehicle->selected() && !applyVehicle->_changes.isEmpty()) {
            succeeded += applyVehicle->succeeded();
            failed += applyVehicle->failed();
            vehicles++;
            ids.append(applyVehicle->vehicleId());
        }
    }
    FleetOperatorLog::instance()->record(QStringLiteral("Apply profile %1").arg(_profileName), ids,
                                         tr("%1 of %2 values").arg(succeeded).arg(succeeded + failed));

    _busy = false;
    emit busyChanged();
    qCDebug(FleetProfilesLog) << "profile:" << _profileName << "succeeded:" << succeeded << "failed:" << failed;
    emit finished(succeeded, failed);

    QString text = tr("Profile \"%1\": %2 of %3 values set on %4 vehicles.")
                       .arg(_profileName)
                       .arg(succeeded)
                       .arg(succeeded + failed)
                       .arg(vehicles);
    for (const QString& failure : std::as_const(_failures)) {
        text += QStringLiteral("\n") + failure;
    }
    QGC::showAppMessage(text);
}
