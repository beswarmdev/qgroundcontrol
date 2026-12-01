#include "FleetParameterController.h"

#include <QtCore/QTimer>

#include "AppMessages.h"
#include "Fact.h"
#include "FactMetaData.h"
#include "FleetOperatorLog.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QGCLoggingCategory.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(FleetParameterControllerLog, "QmlControls.FleetParameterController")

FleetParameterTarget::FleetParameterTarget(Vehicle* vehicle, Fact* fact, const QString& reason, QObject* parent)
    : QObject(parent)
    , _vehicle(vehicle)
    , _fact(fact)
    , _vehicleId(vehicle ? static_cast<int>(vehicle->id()) : 0)
    , _vehicleLabel(vehicle ? tr("Vehicle %1 · %2").arg(vehicle->id()).arg(vehicle->firmwareLabel()) : QString())
    , _applicable(reason.isEmpty())
    , _reason(reason)
{}

int FleetParameterTarget::vehicleId() const
{
    return _vehicleId;
}

QString FleetParameterTarget::vehicleLabel() const
{
    return _vehicleLabel;
}

QString FleetParameterTarget::parameterName() const
{
    return _fact ? _fact->name() : QString();
}

QString FleetParameterTarget::valueText() const
{
    if (!_fact) {
        return QString();
    }

    const QString units = _fact->cookedUnits();
    return units.isEmpty() ? _fact->cookedValueString() : (_fact->cookedValueString() + QStringLiteral(" ") + units);
}

void FleetParameterTarget::setSelected(bool selected)
{
    if (_selected != selected) {
        _selected = selected;
        emit selectedChanged();
    }
}

FleetParameterController::FleetParameterController(QObject* parent)
    : QObject(parent)
    , _targets(new QmlObjectListModel(this))
{}

FleetParameterController::~FleetParameterController() = default;

void FleetParameterController::prepare(Vehicle* sourceVehicle, Fact* sourceFact)
{
    _populate(sourceVehicle, sourceFact, false);
}

void FleetParameterController::prepareAll(Vehicle* sourceVehicle, Fact* sourceFact)
{
    _populate(sourceVehicle, sourceFact, true);
}

void FleetParameterController::_populate(Vehicle* sourceVehicle, Fact* sourceFact, bool includeSource)
{
    _cancelSending();
    _targets->clearAndDeleteContents();
    _sourceVehicle = sourceVehicle;
    _sourceFact = sourceFact;
    _sourceName = sourceFact ? sourceFact->name() : QString();

    if (sourceVehicle && sourceFact) {
        if (includeSource) {
            _addTarget(sourceVehicle, sourceFact, sourceFact->readOnly() ? tr("Read-only on this vehicle") : QString(),
                       true);
        }

        const QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
        for (int i = 0; i < vehicles->count(); i++) {
            Vehicle* const vehicle = vehicles->value<Vehicle*>(i);
            if (!vehicle || (vehicle == sourceVehicle)) {
                continue;
            }

            Fact* targetFact = nullptr;
            const Mismatch mismatch = checkTarget(sourceVehicle, sourceFact, vehicle, &targetFact);
            const QString reason = mismatchReason(mismatch, sourceFact, targetFact);
            _addTarget(vehicle, targetFact, reason, includeSource && reason.isEmpty());
        }
    }

    _updateBusy();
    emit selectedCountChanged();
}

void FleetParameterController::_addTarget(Vehicle* vehicle, Fact* fact, const QString& reason, bool selected)
{
    auto* const target = new FleetParameterTarget(vehicle, fact, reason, this);
    target->_selected = selected;
    (void) connect(target, &FleetParameterTarget::selectedChanged, this,
                   &FleetParameterController::selectedCountChanged);
    _targets->append(target);
}

void FleetParameterController::_cancelSending()
{
    for (int i = 0; i < _targets->count(); i++) {
        auto* const target = qobject_cast<FleetParameterTarget*>(_targets->get(i));
        if (!target) {
            continue;
        }

        for (const QMetaObject::Connection& connection : std::as_const(target->_connections)) {
            QObject::disconnect(connection);
        }
        target->_connections.clear();
        if (target->_timer) {
            target->_timer->stop();
        }
    }
    _batch.clear();
}

void FleetParameterController::selectAllApplicable()
{
    for (int i = 0; i < _targets->count(); i++) {
        auto* const target = qobject_cast<FleetParameterTarget*>(_targets->get(i));
        if (target) {
            target->setSelected(target->applicable());
        }
    }
    emit selectedCountChanged();
}

void FleetParameterController::selectNone()
{
    for (int i = 0; i < _targets->count(); i++) {
        auto* const target = qobject_cast<FleetParameterTarget*>(_targets->get(i));
        if (target) {
            target->setSelected(false);
        }
    }
    emit selectedCountChanged();
}

void FleetParameterController::applyRawValue(const QVariant& rawValue)
{
    _batch.clear();
    _appliedValueText = rawValue.toString();
    QList<FleetParameterTarget*> toSend;
    QList<QVariant> typedValues;

    for (int i = 0; i < _targets->count(); i++) {
        auto* const target = qobject_cast<FleetParameterTarget*>(_targets->get(i));
        if (!target || !target->selected() || !target->applicable() ||
            (target->state() == FleetParameterTarget::ApplyState::Sending)) {
            continue;
        }

        _batch.append(target);

        QVariant typed;
        QString error;
        if (!target->_fact || !target->_fact->metaData() ||
            !target->_fact->metaData()->convertAndValidateRaw(rawValue, false, typed, error)) {
            _finishTarget(target, FleetParameterTarget::ApplyState::Failed,
                          error.isEmpty() ? tr("Invalid value") : error);
        } else if (target->_fact->rawValue() == typed) {
            _finishTarget(target, FleetParameterTarget::ApplyState::Succeeded, QString());
        } else {
            toSend.append(target);
            typedValues.append(typed);
        }
    }

    for (qsizetype i = 0; i < toSend.size(); i++) {
        _startSending(toSend.at(i), typedValues.at(i));
    }

    _updateBusy();
    _finishBatchIfDone();
}

void FleetParameterController::_startSending(FleetParameterTarget* target, const QVariant& typedValue)
{
    Fact* const fact = target->_fact;
    Vehicle* const vehicle = target->_vehicle;
    if (!fact || !vehicle) {
        _finishTarget(target, FleetParameterTarget::ApplyState::Failed, tr("Vehicle disconnected"));
        return;
    }

    const QPointer<FleetParameterTarget> guard(target);
    const int componentId = fact->componentId();
    const QString name = fact->name();
    const ParameterManager* const parameterManager = vehicle->parameterManager();

    target->_connections.append(
        connect(parameterManager, &ParameterManager::_paramSetSuccess, this,
                [this, guard, componentId, name](int successComponentId, const QString& successName) {
                    if (guard && (successComponentId == componentId) && (successName == name)) {
                        _finishTarget(guard, FleetParameterTarget::ApplyState::Succeeded, QString());
                        _updateBusy();
                        _finishBatchIfDone();
                    }
                }));
    target->_connections.append(
        connect(parameterManager, &ParameterManager::_paramSetFailure, this,
                [this, guard, componentId, name](int failedComponentId, const QString& failedName) {
                    if (guard && (failedComponentId == componentId) && (failedName == name)) {
                        _finishTarget(guard, FleetParameterTarget::ApplyState::Failed,
                                      tr("The vehicle did not confirm the value"));
                        _updateBusy();
                        _finishBatchIfDone();
                    }
                }));
    target->_connections.append(connect(
        MultiVehicleManager::instance(), &MultiVehicleManager::vehicleRemoved, this, [this, guard](Vehicle* removed) {
            if (guard && (guard->_vehicle == removed)) {
                _finishTarget(guard, FleetParameterTarget::ApplyState::Failed, tr("Vehicle disconnected"));
                _updateBusy();
                _finishBatchIfDone();
            }
        }));

    if (!target->_timer) {
        target->_timer = new QTimer(target);
        target->_timer->setSingleShot(true);
        (void) connect(target->_timer, &QTimer::timeout, this, [this, guard]() {
            if (guard && (guard->state() == FleetParameterTarget::ApplyState::Sending)) {
                _finishTarget(guard, FleetParameterTarget::ApplyState::Failed, tr("No answer from the vehicle"));
                _updateBusy();
                _finishBatchIfDone();
            }
        });
    }
    target->_timer->start(kApplyTimeoutMs);

    target->_state = FleetParameterTarget::ApplyState::Sending;
    emit target->stateChanged();
    fact->setRawValue(typedValue);
}

void FleetParameterController::_finishTarget(FleetParameterTarget* target, FleetParameterTarget::ApplyState state,
                                             const QString& reason)
{
    for (const QMetaObject::Connection& connection : std::as_const(target->_connections)) {
        QObject::disconnect(connection);
    }
    target->_connections.clear();
    if (target->_timer) {
        target->_timer->stop();
    }

    target->_state = state;
    target->_reason = reason;
    emit target->stateChanged();
}

void FleetParameterController::_finishBatchIfDone()
{
    if (_batch.isEmpty()) {
        return;
    }

    int succeeded = 0;
    int failed = 0;
    QString failures;
    for (const QPointer<FleetParameterTarget>& target : std::as_const(_batch)) {
        if (!target) {
            continue;
        }

        if (target->state() == FleetParameterTarget::ApplyState::Sending) {
            return;
        }

        if (target->state() == FleetParameterTarget::ApplyState::Succeeded) {
            succeeded++;
        } else {
            failed++;
            failures += QStringLiteral("\n") + tr("Vehicle %1: %2").arg(target->vehicleId()).arg(target->reason());
        }
    }

    QList<int> ids;
    for (const QPointer<FleetParameterTarget>& target : std::as_const(_batch)) {
        if (target) {
            ids.append(target->vehicleId());
        }
    }
    FleetOperatorLog::instance()->record(QStringLiteral("Set %1 = %2").arg(_sourceName, _appliedValueText), ids,
                                         tr("%1 of %2 confirmed").arg(succeeded).arg(succeeded + failed));

    _batch.clear();
    qCDebug(FleetParameterControllerLog) << "parameter:" << _sourceName << "succeeded:" << succeeded
                                         << "failed:" << failed;
    emit finished(succeeded, failed);
    QGC::showAppMessage(tr("%1 set on %2 of %3 vehicles.").arg(_sourceName).arg(succeeded).arg(succeeded + failed) +
                        failures);
}

void FleetParameterController::_updateBusy()
{
    const bool nowBusy = busy();
    if (_busy != nowBusy) {
        _busy = nowBusy;
        emit busyChanged();
    }
}

QString FleetParameterController::applyCookedText(const QString& cookedText)
{
    if (!_sourceFact || !_sourceFact->metaData()) {
        return tr("No parameter");
    }

    QVariant typed;
    QString error;
    if (!_sourceFact->metaData()->convertAndValidateCooked(cookedText, true, typed, error)) {
        return error;
    }

    applyRawValue(_sourceFact->metaData()->cookedTranslator()(typed));
    return QString();
}

bool FleetParameterController::busy() const
{
    for (int i = 0; i < _targets->count(); i++) {
        const auto* const target = qobject_cast<const FleetParameterTarget*>(_targets->get(i));
        if (target && (target->state() == FleetParameterTarget::ApplyState::Sending)) {
            return true;
        }
    }

    return false;
}

int FleetParameterController::selectedCount() const
{
    int count = 0;
    for (int i = 0; i < _targets->count(); i++) {
        const auto* const target = qobject_cast<const FleetParameterTarget*>(_targets->get(i));
        if (target && target->selected() && target->applicable()) {
            count++;
        }
    }

    return count;
}

QStringList FleetParameterController::parameterNameAliases(
    const FirmwarePlugin::remapParamNameMajorVersionMap_t& remapMap, int majorVersion, const QString& name)
{
    QStringList aliases{name};
    const auto majorIt = remapMap.constFind(majorVersion);
    if (majorIt == remapMap.constEnd()) {
        return aliases;
    }

    bool added = true;
    while (added) {
        added = false;
        for (const FirmwarePlugin::remapParamNameMap_t& table : majorIt.value()) {
            for (auto it = table.cbegin(); it != table.cend(); ++it) {
                const bool hasNew = aliases.contains(it.key());
                const bool hasOld = aliases.contains(it.value());
                if (hasNew && !hasOld) {
                    aliases.append(it.value());
                    added = true;
                } else if (hasOld && !hasNew) {
                    aliases.append(it.key());
                    added = true;
                }
            }
        }
    }

    return aliases;
}

QString FleetParameterController::resolveParameterName(Vehicle* vehicle, int componentId, const QString& name)
{
    if (!vehicle || !vehicle->parameterManager()) {
        return QString();
    }

    QStringList candidates{name};
    if (vehicle->firmwareMajorVersion() != Vehicle::versionNotSetValue) {
        candidates = parameterNameAliases(vehicle->firmwarePlugin()->paramNameRemapMajorVersionMap(),
                                          vehicle->firmwareMajorVersion(), name);
    }

    for (const QString& candidate : std::as_const(candidates)) {
        if (vehicle->parameterManager()->parameterExists(componentId, QStringLiteral("noremap.") + candidate)) {
            return candidate;
        }
    }

    return QString();
}

QString FleetParameterController::unitsMismatchReason(const QString& sourceRawUnits, const QString& targetRawUnits)
{
    if (sourceRawUnits == targetRawUnits) {
        return QString();
    }

    const auto text = [](const QString& units) { return units.isEmpty() ? tr("none") : units; };
    return tr("Different units: %1 here, %2 on the edited vehicle").arg(text(targetRawUnits), text(sourceRawUnits));
}

FleetParameterController::Mismatch FleetParameterController::checkTarget(Vehicle* sourceVehicle, Fact* sourceFact,
                                                                         Vehicle* targetVehicle, Fact** targetFact)
{
    if (targetFact) {
        *targetFact = nullptr;
    }

    if (!sourceVehicle || !sourceFact || !targetVehicle) {
        return Mismatch::Missing;
    }

    if (sourceVehicle->firmwareType() != targetVehicle->firmwareType()) {
        return Mismatch::DifferentAutopilot;
    }

    if (sourceVehicle->vehicleClass() != targetVehicle->vehicleClass()) {
        return Mismatch::DifferentVehicleType;
    }

    ParameterManager* const parameterManager = targetVehicle->parameterManager();
    if (!parameterManager || !parameterManager->parametersReady()) {
        return Mismatch::ParametersNotLoaded;
    }

    const int componentId = (sourceFact->componentId() == sourceVehicle->defaultComponentId())
                                ? ParameterManager::defaultComponentId
                                : sourceFact->componentId();
    const QString resolvedName = resolveParameterName(targetVehicle, componentId, sourceFact->name());
    if (resolvedName.isEmpty()) {
        return Mismatch::Missing;
    }

    Fact* const found = parameterManager->getParameter(componentId, QStringLiteral("noremap.") + resolvedName);
    if (targetFact) {
        *targetFact = found;
    }

    if (found->readOnly()) {
        return Mismatch::ReadOnly;
    }

    if (!unitsMismatchReason(sourceFact->rawUnits(), found->rawUnits()).isEmpty()) {
        return Mismatch::DifferentUnits;
    }

    return Mismatch::None;
}

QString FleetParameterController::mismatchReason(Mismatch mismatch, Fact* sourceFact, Fact* targetFact)
{
    switch (mismatch) {
        case Mismatch::None:
            return QString();
        case Mismatch::DifferentAutopilot:
            return tr("Different autopilot");
        case Mismatch::DifferentVehicleType:
            return tr("Different vehicle type");
        case Mismatch::ParametersNotLoaded:
            return tr("Parameters not loaded");
        case Mismatch::Missing:
            return tr("Not on this vehicle");
        case Mismatch::ReadOnly:
            return tr("Read-only on this vehicle");
        case Mismatch::DifferentUnits:
            return (sourceFact && targetFact) ? unitsMismatchReason(sourceFact->rawUnits(), targetFact->rawUnits())
                                              : tr("Different units");
    }

    return QString();
}

FleetParameterWriter::FleetParameterWriter(QObject* parent)
    : QObject(parent)
{}

void FleetParameterWriter::write(Vehicle* vehicle, int componentId, const QString& name, const QVariant& rawValue,
                                 int timeoutMs, QObject* context, Done done)
{
    auto* const writer = new FleetParameterWriter(context);
    writer->_done = std::move(done);
    writer->_start(vehicle, componentId, name, rawValue, timeoutMs);
}

bool FleetParameterWriter::rawValuesEqual(FactMetaData::ValueType_t type, const QVariant& a, const QVariant& b)
{
    if ((type == FactMetaData::valueTypeFloat) || (type == FactMetaData::valueTypeDouble)) {
        return qFuzzyCompare(1.0 + a.toDouble(), 1.0 + b.toDouble());
    }

    return a == b;
}

void FleetParameterWriter::_start(Vehicle* vehicle, int componentId, const QString& name, const QVariant& rawValue,
                                  int timeoutMs)
{
    const auto failLater = [this](const QString& reason) {
        QMetaObject::invokeMethod(this, [this, reason]() { _finish(false, reason); }, Qt::QueuedConnection);
    };

    ParameterManager* const parameterManager = vehicle ? vehicle->parameterManager() : nullptr;
    if (!parameterManager) {
        failLater(tr("Vehicle disconnected"));
        return;
    }
    if (!parameterManager->parameterExists(componentId, QStringLiteral("noremap.") + name)) {
        failLater(tr("Not on this vehicle"));
        return;
    }

    Fact* const fact = parameterManager->getParameter(componentId, QStringLiteral("noremap.") + name);
    QVariant typed;
    QString error;
    if (fact->readOnly()) {
        failLater(tr("Read-only on this vehicle"));
        return;
    }
    if (!fact->metaData() || !fact->metaData()->convertAndValidateRaw(rawValue, false, typed, error)) {
        failLater(error.isEmpty() ? tr("Invalid value") : error);
        return;
    }
    if (rawValuesEqual(fact->type(), fact->rawValue(), typed)) {
        QMetaObject::invokeMethod(this, [this]() { _finish(true, QString()); }, Qt::QueuedConnection);
        return;
    }

    const int factComponentId = fact->componentId();
    const QString factName = fact->name();
    _connections.append(connect(parameterManager, &ParameterManager::_paramSetSuccess, this,
                                [this, factComponentId, factName](int successComponentId, const QString& successName) {
                                    if ((successComponentId == factComponentId) && (successName == factName)) {
                                        _finish(true, QString());
                                    }
                                }));
    _connections.append(connect(parameterManager, &ParameterManager::_paramSetFailure, this,
                                [this, factComponentId, factName](int failedComponentId, const QString& failedName) {
                                    if ((failedComponentId == factComponentId) && (failedName == factName)) {
                                        _finish(false, tr("The vehicle did not confirm the value"));
                                    }
                                }));
    _connections.append(connect(MultiVehicleManager::instance(), &MultiVehicleManager::vehicleRemoved, this,
                                [this, vehicle](Vehicle* removed) {
                                    if (removed == vehicle) {
                                        _finish(false, tr("Vehicle disconnected"));
                                    }
                                }));

    _timer = new QTimer(this);
    _timer->setSingleShot(true);
    (void) connect(_timer, &QTimer::timeout, this, [this]() { _finish(false, tr("No answer from the vehicle")); });
    _timer->start(timeoutMs);

    fact->setRawValue(typed);
}

void FleetParameterWriter::_finish(bool succeeded, const QString& reason)
{
    if (_finished) {
        return;
    }
    _finished = true;

    for (const QMetaObject::Connection& connection : std::as_const(_connections)) {
        QObject::disconnect(connection);
    }
    _connections.clear();
    if (_timer) {
        _timer->stop();
    }

    if (_done) {
        _done(succeeded, reason);
    }
    deleteLater();
}
