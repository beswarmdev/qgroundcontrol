#include "FleetRtlLayers.h"

#include <algorithm>
#include <cmath>

#include <QtCore/QCoreApplication>
#include <QtQml/QJSEngine>

#include "AppMessages.h"
#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FleetOperatorLog.h"
#include "FleetParameterController.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(FleetRtlLayersLog, "Vehicle.FleetRtlLayers")

namespace {

const QString kRtlAltitudeParameter = QStringLiteral("RTL_ALT_M");

}  // namespace

FleetRtlLayers::FleetRtlLayers(QObject* parent)
    : QObject(parent)
{
    _loadSettings();

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    (void) connect(manager, &MultiVehicleManager::vehicleAdded, this, &FleetRtlLayers::_vehicleAdded);
}

void FleetRtlLayers::_loadSettings()
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    _baseM = settings->layerBaseM();
    _stepM = settings->layerStepM();
    // A previous run left the layers on: every vehicle that connects now gets its layer again
    _enabled = (settings->returnMode() == QStringLiteral("layers"));
}

FleetRtlLayers* FleetRtlLayers::instance()
{
    static FleetRtlLayers* const layers = new FleetRtlLayers(QCoreApplication::instance());
    return layers;
}

FleetRtlLayers* FleetRtlLayers::create(QQmlEngine*, QJSEngine*)
{
    FleetRtlLayers* const layers = instance();
    QJSEngine::setObjectOwnership(layers, QJSEngine::CppOwnership);
    return layers;
}

#ifdef QGC_UNITTEST_BUILD
void FleetRtlLayers::resetForTest()
{
    _indexes.clear();
    _pending = 0;
    _succeeded = 0;
    _failed = 0;
    _failures.clear();
    _setEnabled(false);
    BeSwarmFleetSettings::instance()->setReturnMode(QStringLiteral("same"));
}

void FleetRtlLayers::reloadForTest()
{
    _indexes.clear();
    _loadSettings();
}
#endif

void FleetRtlLayers::_setEnabled(bool enabled)
{
    if (_enabled != enabled) {
        _enabled = enabled;
        emit enabledChanged();
    }
}

double FleetRtlLayers::layerFor(int sysId) const
{
    const auto it = _indexes.constFind(sysId);
    if (!_enabled || (it == _indexes.cend())) {
        return std::nan("");
    }
    return _baseM + (it.value() * _stepM);
}

double FleetRtlLayers::currentAltitude(int sysId) const
{
    const Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(sysId));
    ParameterManager* const parameterManager = vehicle ? vehicle->parameterManager() : nullptr;
    if (!parameterManager || !parameterManager->parameterExists(ParameterManager::defaultComponentId,
                                                                QStringLiteral("noremap.") + kRtlAltitudeParameter)) {
        return std::nan("");
    }

    return parameterManager
        ->getParameter(ParameterManager::defaultComponentId, QStringLiteral("noremap.") + kRtlAltitudeParameter)
        ->rawValue()
        .toDouble();
}

void FleetRtlLayers::enable(double baseM, double stepM)
{
    _baseM = baseM;
    _stepM = stepM;
    _indexes.clear();
    _setEnabled(true);
    BeSwarmFleetSettings::instance()->setReturnMode(QStringLiteral("layers"));

    QList<int> ids;
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        const Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle) {
            ids.append(static_cast<int>(vehicle->id()));
        }
    }
    std::sort(ids.begin(), ids.end());

    QList<Job> jobs;
    for (qsizetype index = 0; index < ids.size(); index++) {
        _indexes.insert(ids.at(index), static_cast<int>(index));
        const Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(ids.at(index));
        if (vehicle && vehicle->parameterManager() && !vehicle->parameterManager()->parametersReady()) {
            // It gets its layer by itself as soon as its parameters are here (_vehicleAdded waits for them)
        } else {
            jobs.append({ids.at(index), layerFor(ids.at(index)), false});
        }
    }

    emit layersChanged();
    _run(jobs);
}

void FleetRtlLayers::disable()
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();

    QList<Job> jobs;
    const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < vehicles->count(); i++) {
        const Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
        if (vehicle && !std::isnan(settings->rtlOriginalAltitude(static_cast<int>(vehicle->id())))) {
            const int sysId = static_cast<int>(vehicle->id());
            jobs.append({sysId, settings->rtlOriginalAltitude(sysId), true});
        }
    }

    _indexes.clear();
    _setEnabled(false);
    settings->setReturnMode(QStringLiteral("same"));
    emit layersChanged();
    _run(jobs);
}

void FleetRtlLayers::_vehicleAdded(Vehicle* vehicle)
{
    if (!vehicle) {
        return;
    }

    ParameterManager* const parameterManager = vehicle->parameterManager();
    if (!parameterManager) {
        return;
    }

    if (parameterManager->parametersReady()) {
        _vehicleReady(vehicle);
        return;
    }

    _whenReady(vehicle);
}

void FleetRtlLayers::_whenReady(Vehicle* vehicle)
{
    (void) connect(
        vehicle->parameterManager(), &ParameterManager::parametersReadyChanged, this,
        [this, vehicle](bool ready) {
            if (ready) {
                _vehicleReady(vehicle);
            }
        },
        Qt::SingleShotConnection);
}

void FleetRtlLayers::_vehicleReady(Vehicle* vehicle)
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    const int sysId = static_cast<int>(vehicle->id());

    ParameterManager* const parameterManager = vehicle->parameterManager();
    if (parameterManager && parameterManager->parameterExists(ParameterManager::defaultComponentId,
                                                              QStringLiteral("noremap.") + kRtlAltitudeParameter)) {
        // The panel shows what the vehicle holds, so it follows any change of the parameter
        (void) connect(parameterManager->getParameter(ParameterManager::defaultComponentId,
                                                      QStringLiteral("noremap.") + kRtlAltitudeParameter),
                       &Fact::rawValueChanged, this, [this]() { emit layersChanged(); });
    }

    if (_enabled) {
        if (!_indexes.contains(sysId)) {
            _indexes.insert(sysId, _indexFor(sysId));
            emit layersChanged();
        }
        _run({{sysId, layerFor(sysId), false}});
    } else if ((settings->returnMode() == QStringLiteral("same")) &&
               !std::isnan(settings->rtlOriginalAltitude(sysId))) {
        // Only a vehicle that still holds the layer written here gets its old altitude back: if the value is
        // another one, the board is not the one that was left with a layer (or someone changed it) and the stored
        // altitude does not belong to it
        const double current = currentAltitude(sysId);
        const double layer = settings->rtlLayerAltitude(sysId);
        if (!std::isnan(current) && !std::isnan(layer) && qFuzzyCompare(1.0 + current, 1.0 + layer)) {
            _run({{sysId, settings->rtlOriginalAltitude(sysId), true}});
        } else {
            qCDebug(FleetRtlLayersLog) << "vehicle:" << sysId << "RTL_ALT_M is" << current << "not the layer" << layer
                                       << "- stored altitude dropped";
            settings->clearRtlOriginalAltitude(sysId);
            settings->clearRtlLayerAltitude(sysId);
        }
    }
}

int FleetRtlLayers::_indexFor(int sysId) const
{
    // The layer written in a previous run keeps its place, so the altitudes do not move from one run to the next
    const double stored = BeSwarmFleetSettings::instance()->rtlLayerAltitude(sysId);
    if (!std::isnan(stored) && (_stepM > 0)) {
        const int index = qRound((stored - _baseM) / _stepM);
        const bool taken =
            std::any_of(_indexes.cbegin(), _indexes.cend(), [index](int other) { return other == index; });
        if ((index >= 0) && !taken) {
            return index;
        }
    }

    int next = 0;
    for (const int index : _indexes) {
        next = std::max(next, index + 1);
    }
    return next;
}

void FleetRtlLayers::_run(const QList<Job>& jobs)
{
    if (jobs.isEmpty()) {
        return;
    }

    const bool wasBusy = busy();
    for (const Job& job : jobs) {
        _batchIds.append(job.sysId);
    }
    _pending += static_cast<int>(jobs.size());
    if (!wasBusy) {
        emit busyChanged();
    }

    for (const Job& job : jobs) {
        _write(job);
    }
}

void FleetRtlLayers::_write(const Job& job)
{
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    Vehicle* const vehicle = MultiVehicleManager::instance()->getVehicleById(static_cast<quint32>(job.sysId));
    ParameterManager* const parameterManager = vehicle ? vehicle->parameterManager() : nullptr;

    if (!parameterManager || !parameterManager->parameterExists(ParameterManager::defaultComponentId,
                                                                QStringLiteral("noremap.") + kRtlAltitudeParameter)) {
        QMetaObject::invokeMethod(
            this, [this, job]() { _jobFinished(job, false, tr("RTL_ALT_M not found")); }, Qt::QueuedConnection);
        return;
    }

    if (!job.restore && std::isnan(settings->rtlOriginalAltitude(job.sysId))) {
        const Fact* const current = parameterManager->getParameter(ParameterManager::defaultComponentId,
                                                                   QStringLiteral("noremap.") + kRtlAltitudeParameter);
        settings->setRtlOriginalAltitude(job.sysId, current->rawValue().toDouble());
    }
    if (!job.restore) {
        // What is written here is what the vehicle must still hold for the stored altitude to be put back
        settings->setRtlLayerAltitude(job.sysId, job.meters);
    }

    FleetParameterWriter::write(
        vehicle, ParameterManager::defaultComponentId, kRtlAltitudeParameter, job.meters, kWriteTimeoutMs, this,
        [this, job](bool succeeded, const QString& reason) { _jobFinished(job, succeeded, reason); });
}

void FleetRtlLayers::_jobFinished(const Job& job, bool succeeded, const QString& reason)
{
    if (succeeded) {
        _succeeded++;
        if (job.restore) {
            BeSwarmFleetSettings::instance()->clearRtlOriginalAltitude(job.sysId);
            BeSwarmFleetSettings::instance()->clearRtlLayerAltitude(job.sysId);
        }
    } else {
        _failed++;
        _failures.append(tr("Vehicle %1: %2").arg(job.sysId).arg(reason));
    }

    _pending--;
    if (_pending > 0) {
        return;
    }

    const int succeededCount = _succeeded;
    const int failedCount = _failed;
    const QStringList failures = _failures;
    _succeeded = 0;
    _failed = 0;
    _failures.clear();

    qCDebug(FleetRtlLayersLog) << "succeeded:" << succeededCount << "failed:" << failedCount;
    FleetOperatorLog::instance()->record(_enabled ? QStringLiteral("RTL layers on") : QStringLiteral("RTL layers off"),
                                         _batchIds,
                                         tr("%1 of %2 vehicles").arg(succeededCount).arg(succeededCount + failedCount));
    _batchIds.clear();
    emit busyChanged();
    emit finished(succeededCount, failedCount);

    if (failedCount > 0) {
        QGC::showAppMessage(
            tr("RTL altitude layers failed on %1 of %2 vehicles.").arg(failedCount).arg(succeededCount + failedCount) +
            QStringLiteral("\n") + failures.join(QStringLiteral("\n")));
    }
}
