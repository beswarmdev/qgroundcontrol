#include "FleetParameterController.h"

#include <QtCore/QTimer>

#include "Fact.h"
#include "QGCLoggingCategory.h"
#include "Vehicle.h"

QGC_LOGGING_CATEGORY(FleetParameterControllerLog, "QmlControls.FleetParameterController")

FleetParameterTarget::FleetParameterTarget(Vehicle* vehicle, Fact* fact, const QString& reason, QObject* parent)
    : QObject(parent)
    , _vehicle(vehicle)
    , _fact(fact)
    , _vehicleId(vehicle ? static_cast<int>(vehicle->id()) : 0)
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
    return _fact ? _fact->cookedValueString() : QString();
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

void FleetParameterController::prepare(Vehicle* /*sourceVehicle*/, Fact* /*sourceFact*/)
{
    _targets->clearAndDeleteContents();
}

void FleetParameterController::prepareAll(Vehicle* /*sourceVehicle*/, Fact* /*sourceFact*/)
{
    _targets->clearAndDeleteContents();
}

void FleetParameterController::selectAllApplicable()
{
    qCDebug(FleetParameterControllerLog) << "not implemented";
}

void FleetParameterController::selectNone()
{
    qCDebug(FleetParameterControllerLog) << "not implemented";
}

void FleetParameterController::applyRawValue(const QVariant& /*rawValue*/)
{
    qCDebug(FleetParameterControllerLog) << "not implemented";
}

QString FleetParameterController::applyCookedText(const QString& /*cookedText*/)
{
    return QString();
}

bool FleetParameterController::busy() const
{
    return false;
}

int FleetParameterController::selectedCount() const
{
    return 0;
}

QStringList FleetParameterController::parameterNameAliases(
    const FirmwarePlugin::remapParamNameMajorVersionMap_t& /*remapMap*/, int /*majorVersion*/, const QString& name)
{
    return {name};
}

QString FleetParameterController::resolveParameterName(Vehicle* /*vehicle*/, int /*componentId*/,
                                                       const QString& /*name*/)
{
    return QString();
}

QString FleetParameterController::unitsMismatchReason(const QString& /*sourceRawUnits*/,
                                                      const QString& /*targetRawUnits*/)
{
    return QString();
}

FleetParameterController::Mismatch FleetParameterController::checkTarget(Vehicle* /*sourceVehicle*/,
                                                                         Fact* /*sourceFact*/,
                                                                         Vehicle* /*targetVehicle*/, Fact** targetFact)
{
    if (targetFact) {
        *targetFact = nullptr;
    }

    return Mismatch::Missing;
}

QString FleetParameterController::mismatchReason(Mismatch /*mismatch*/, Fact* /*sourceFact*/, Fact* /*targetFact*/)
{
    return QString();
}
