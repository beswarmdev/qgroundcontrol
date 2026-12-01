#include "FleetParameterProfiles.h"

#include <QtCore/QCoreApplication>
#include <QtQml/QJSEngine>

#include "QGCLoggingCategory.h"
#include "QmlObjectListModel.h"

QGC_LOGGING_CATEGORY(FleetProfilesLog, "QmlControls.FleetParameterProfiles")

FleetParameterProfiles::FleetParameterProfiles(QObject* parent)
    : QObject(parent)
{}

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

QString FleetParameterProfiles::createFromVehicle(const QString& name, Vehicle* vehicle)
{
    Q_UNUSED(name);
    Q_UNUSED(vehicle);
    qCDebug(FleetProfilesLog) << "not implemented";
    return {};
}

QString FleetParameterProfiles::importParamsFile(const QString& name, const QString& path)
{
    Q_UNUSED(name);
    Q_UNUSED(path);
    qCDebug(FleetProfilesLog) << "not implemented";
    return {};
}

QString FleetParameterProfiles::exportParamsFile(const QString& name, const QString& path) const
{
    Q_UNUSED(name);
    Q_UNUSED(path);
    qCDebug(FleetProfilesLog) << "not implemented";
    return {};
}

QString FleetParameterProfiles::rename(const QString& from, const QString& to)
{
    Q_UNUSED(from);
    Q_UNUSED(to);
    qCDebug(FleetProfilesLog) << "not implemented";
    return {};
}

void FleetParameterProfiles::remove(const QString& name)
{
    Q_UNUSED(name);
    qCDebug(FleetProfilesLog) << "not implemented";
}

QVariantMap FleetParameterProfiles::info(const QString& name) const
{
    Q_UNUSED(name);
    return {};
}

bool FleetParameterProfiles::isExcluded(const QString& parameterName) const
{
    Q_UNUSED(parameterName);
    return false;
}

int FleetParameterProfiles::differenceCount(const QString& name, Vehicle* vehicle) const
{
    Q_UNUSED(name);
    Q_UNUSED(vehicle);
    return 0;
}

QList<FleetParameterProfiles::Entry> FleetParameterProfiles::entries(const QString& name, int componentId) const
{
    Q_UNUSED(name);
    Q_UNUSED(componentId);
    return {};
}

QString FleetParameterProfiles::profileDirectory() const
{
    return {};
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

void FleetProfileApplyController::prepare(const QString& profileName)
{
    Q_UNUSED(profileName);
    qCDebug(FleetProfilesLog) << "not implemented";
}

void FleetProfileApplyController::apply()
{
    qCDebug(FleetProfilesLog) << "not implemented";
}
