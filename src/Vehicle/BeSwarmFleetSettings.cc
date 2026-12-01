#include "BeSwarmFleetSettings.h"

#include <cmath>

#include <QtCore/QCoreApplication>
#include <QtCore/QVariantMap>
#include <QtQml/QJSEngine>

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(BeSwarmFleetSettingsLog, "Vehicle.BeSwarmFleetSettings")

namespace {

bool differs(double a, double b)
{
    return !qFuzzyCompare(1.0 + a, 1.0 + b);
}

}  // namespace

BeSwarmFleetSettings::BeSwarmFleetSettings(QObject* parent)
    : QObject(parent)
{}

BeSwarmFleetSettings* BeSwarmFleetSettings::instance()
{
    static BeSwarmFleetSettings* const settings = new BeSwarmFleetSettings(QCoreApplication::instance());
    return settings;
}

BeSwarmFleetSettings* BeSwarmFleetSettings::create(QQmlEngine*, QJSEngine*)
{
    BeSwarmFleetSettings* const settings = instance();
    QJSEngine::setObjectOwnership(settings, QJSEngine::CppOwnership);
    return settings;
}

QList<QColor> BeSwarmFleetSettings::autoPalette()
{
    static const QStringList names = {
        QStringLiteral("#ff4d4d"), QStringLiteral("#4da6ff"), QStringLiteral("#ffd24d"), QStringLiteral("#b36bff"),
        QStringLiteral("#7ddc5a"), QStringLiteral("#ff9f40"), QStringLiteral("#2ecfa8"), QStringLiteral("#ff6fcf"),
        QStringLiteral("#536dff"), QStringLiteral("#ffffff"), QStringLiteral("#9aa0a6"), QStringLiteral("#c98b5a"),
    };

    QList<QColor> palette;
    for (const QString& name : names) {
        palette.append(QColor(name));
    }
    return palette;
}

QStringList BeSwarmFleetSettings::defaultExclusions()
{
    return {
        QStringLiteral("SYSID_THISMAV"),   QStringLiteral("SYSID_*"),          QStringLiteral("COMPASS_OFS*"),
        QStringLiteral("COMPASS_DIA*"),    QStringLiteral("COMPASS_ODI*"),     QStringLiteral("COMPASS_MOT*"),
        QStringLiteral("COMPASS_DEV_ID*"), QStringLiteral("COMPASS_PRIO*"),    QStringLiteral("INS_ACC*"),
        QStringLiteral("INS_GYR*"),        QStringLiteral("INS_ACCOFFS*"),     QStringLiteral("INS_ACCSCAL*"),
        QStringLiteral("INS_GYROFFS*"),    QStringLiteral("RC*_MIN"),          QStringLiteral("RC*_MAX"),
        QStringLiteral("RC*_TRIM"),        QStringLiteral("BATT*_AMP_OFFSET"), QStringLiteral("BATT*_AMP_PERVLT"),
        QStringLiteral("BATT*_VOLT_MULT"), QStringLiteral("STAT_*"),           QStringLiteral("SERIAL*_PROTOCOL"),
        QStringLiteral("SERIAL*_BAUD"),    QStringLiteral("RTL_ALT_M"),
    };
}

void BeSwarmFleetSettings::setAutoColors(bool value)
{
    if (_autoColors != value) {
        _autoColors = value;
        emit colorsChanged();
    }
}

void BeSwarmFleetSettings::setSbcLogUrlTemplate(const QString& value)
{
    if (_sbcLogUrlTemplate != value) {
        _sbcLogUrlTemplate = value;
        emit sbcChanged();
    }
}

void BeSwarmFleetSettings::setSbcTemperatureWarnC(double value)
{
    if (differs(_sbcTemperatureWarnC, value)) {
        _sbcTemperatureWarnC = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setLinkLossWarnPct(double value)
{
    if (differs(_linkLossWarnPct, value)) {
        _linkLossWarnPct = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setLinkLossFailPct(double value)
{
    if (differs(_linkLossFailPct, value)) {
        _linkLossFailPct = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setMinSatellites(int value)
{
    if (_minSatellites != value) {
        _minSatellites = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setWarnSatellites(int value)
{
    if (_warnSatellites != value) {
        _warnSatellites = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setMaxHdop(double value)
{
    if (differs(_maxHdop, value)) {
        _maxHdop = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setFailHdop(double value)
{
    if (differs(_failHdop, value)) {
        _failHdop = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setBatteryWarnPct(int value)
{
    if (_batteryWarnPct != value) {
        _batteryWarnPct = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setBatteryFailPct(int value)
{
    if (_batteryFailPct != value) {
        _batteryFailPct = value;
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setTarget(const QString& value)
{
    if (_target != value) {
        _target = value;
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setReturnMode(const QString& value)
{
    if (_returnMode != value) {
        _returnMode = value;
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setLayerBaseM(double value)
{
    if (differs(_layerBaseM, value)) {
        _layerBaseM = value;
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setLayerStepM(double value)
{
    if (differs(_layerStepM, value)) {
        _layerStepM = value;
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setTakeoffLandMode(const QString& value)
{
    if (_takeoffLandMode != value) {
        _takeoffLandMode = value;
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setStaggerIntervalSec(int value)
{
    if (_staggerIntervalSec != value) {
        _staggerIntervalSec = value;
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setRallySpacingM(double value)
{
    if (differs(_rallySpacingM, value)) {
        _rallySpacingM = value;
        emit rallyChanged();
    }
}

void BeSwarmFleetSettings::setRallyLayout(const QString& value)
{
    if (_rallyLayout != value) {
        _rallyLayout = value;
        emit rallyChanged();
    }
}

void BeSwarmFleetSettings::setRallyDirectionDeg(double value)
{
    if (differs(_rallyDirectionDeg, value)) {
        _rallyDirectionDeg = value;
        emit rallyChanged();
    }
}

void BeSwarmFleetSettings::setRallyAltitudeM(double value)
{
    if (differs(_rallyAltitudeM, value)) {
        _rallyAltitudeM = value;
        emit rallyChanged();
    }
}

void BeSwarmFleetSettings::setCurrentProfile(const QString& value)
{
    if (_currentProfile != value) {
        _currentProfile = value;
        emit profilesChanged();
    }
}

void BeSwarmFleetSettings::setProfileExclusions(const QStringList& value)
{
    if (_profileExclusions != value) {
        _profileExclusions = value;
        emit profilesChanged();
    }
}

QVariantList BeSwarmFleetSettings::colorEntries() const
{
    QVariantList entries;
    for (auto it = _colors.cbegin(); it != _colors.cend(); ++it) {
        entries.append(QVariantMap{{QStringLiteral("sysId"), it.key()}, {QStringLiteral("color"), it.value()}});
    }
    return entries;
}

QColor BeSwarmFleetSettings::vehicleColor(int sysId) const
{
    return _colors.value(sysId);
}

void BeSwarmFleetSettings::setVehicleColor(int sysId, const QColor& color)
{
    if (_colors.value(sysId) != color) {
        _colors.insert(sysId, color);
        emit colorsChanged();
    }
}

void BeSwarmFleetSettings::removeVehicleColor(int sysId)
{
    if (_colors.remove(sysId) > 0) {
        emit colorsChanged();
    }
}

QString BeSwarmFleetSettings::vehicleGroup(int sysId) const
{
    return _groups.value(sysId);
}

void BeSwarmFleetSettings::setVehicleGroup(int sysId, const QString& group)
{
    if (_groups.value(sysId) != group) {
        _groups.insert(sysId, group);
        emit groupsChanged();
    }
}

QString BeSwarmFleetSettings::sbcLogUrl(int sysId, const QString& hostname) const
{
    const QString urlOverride = sbcLogUrlOverride(sysId);
    if (!urlOverride.isEmpty()) {
        return urlOverride;
    }

    QString url = _sbcLogUrlTemplate;
    return url.replace(QStringLiteral("{hostname}"), hostname);
}

QString BeSwarmFleetSettings::sbcLogUrlOverride(int sysId) const
{
    return _sbcLogUrls.value(sysId);
}

void BeSwarmFleetSettings::setSbcLogUrlOverride(int sysId, const QString& url)
{
    bool changed = false;
    if (url.isEmpty()) {
        changed = _sbcLogUrls.remove(sysId) > 0;
    } else if (_sbcLogUrls.value(sysId) != url) {
        _sbcLogUrls.insert(sysId, url);
        changed = true;
    }

    if (changed) {
        emit sbcChanged();
    }
}

double BeSwarmFleetSettings::rtlOriginalAltitude(int sysId) const
{
    return _rtlOriginalAltitudes.value(sysId, std::nan(""));
}

void BeSwarmFleetSettings::setRtlOriginalAltitude(int sysId, double meters)
{
    _rtlOriginalAltitudes.insert(sysId, meters);
}

void BeSwarmFleetSettings::clearRtlOriginalAltitude(int sysId)
{
    (void) _rtlOriginalAltitudes.remove(sysId);
}
