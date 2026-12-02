#include "BeSwarmFleetSettings.h"

#include <cmath>

#include <QtCore/QCoreApplication>
#include <QtCore/QRegularExpression>
#include <QtCore/QSettings>
#include <QtCore/QVariantMap>
#include <QtQml/QJSEngine>

#include "QGCLoggingCategory.h"

QGC_LOGGING_CATEGORY(BeSwarmFleetSettingsLog, "Vehicle.BeSwarmFleetSettings")

namespace {

const QString kBeSwarmSettingsGroup = QStringLiteral("BeSwarmFleet");

bool beSwarmDiffers(double a, double b)
{
    return !qFuzzyCompare(1.0 + a, 1.0 + b);
}

QString idKey(const QString& prefix, int sysId)
{
    return prefix + QLatin1Char('/') + QString::number(sysId);
}

double beSwarmClampedOffset(double meters)
{
    return qBound(-BeSwarmFleetSettings::kMaxMissionOffsetM, meters, BeSwarmFleetSettings::kMaxMissionOffsetM);
}

bool beSwarmOffsetModeKnown(const QString& mode)
{
    return (mode == QStringLiteral("step")) || (mode == QStringLiteral("perVehicle"));
}

}  // namespace

BeSwarmFleetSettings::BeSwarmFleetSettings(QObject* parent)
    : QObject(parent)
{
    QSettings settings;
    settings.beginGroup(kBeSwarmSettingsGroup);

    _autoColors = settings.value(QStringLiteral("autoColors"), _autoColors).toBool();
    _sbcLogUrlTemplate = settings.value(QStringLiteral("sbcLogUrlTemplate"), _sbcLogUrlTemplate).toString();
    _sbcTemperatureWarnC = settings.value(QStringLiteral("sbcTemperatureWarnC"), _sbcTemperatureWarnC).toDouble();
    _linkLossWarnPct = settings.value(QStringLiteral("linkLossWarnPct"), _linkLossWarnPct).toDouble();
    _linkLossFailPct = settings.value(QStringLiteral("linkLossFailPct"), _linkLossFailPct).toDouble();
    _minSatellites = settings.value(QStringLiteral("minSatellites"), _minSatellites).toInt();
    _warnSatellites = settings.value(QStringLiteral("warnSatellites"), _warnSatellites).toInt();
    _maxHdop = settings.value(QStringLiteral("maxHdop"), _maxHdop).toDouble();
    _failHdop = settings.value(QStringLiteral("failHdop"), _failHdop).toDouble();
    _batteryWarnPct = settings.value(QStringLiteral("batteryWarnPct"), _batteryWarnPct).toInt();
    _batteryFailPct = settings.value(QStringLiteral("batteryFailPct"), _batteryFailPct).toInt();
    _target = settings.value(QStringLiteral("target"), _target).toString();
    _returnMode = settings.value(QStringLiteral("returnMode"), _returnMode).toString();
    _layerBaseM = settings.value(QStringLiteral("layerBaseM"), _layerBaseM).toDouble();
    _layerStepM = settings.value(QStringLiteral("layerStepM"), _layerStepM).toDouble();
    _takeoffLandMode = settings.value(QStringLiteral("takeoffLandMode"), _takeoffLandMode).toString();
    _staggerIntervalSec = settings.value(QStringLiteral("staggerIntervalSec"), _staggerIntervalSec).toInt();
    _rallySpacingM = settings.value(QStringLiteral("rallySpacingM"), _rallySpacingM).toDouble();
    _rallyLayout = settings.value(QStringLiteral("rallyLayout"), _rallyLayout).toString();
    _rallyDirectionDeg = settings.value(QStringLiteral("rallyDirectionDeg"), _rallyDirectionDeg).toDouble();
    _rallyAltitudeM = settings.value(QStringLiteral("rallyAltitudeM"), _rallyAltitudeM).toDouble();
    _currentProfile = settings.value(QStringLiteral("currentProfile"), _currentProfile).toString();
    _profileExclusions = settings.value(QStringLiteral("profileExclusions"), _profileExclusions).toStringList();
    _proximityAlertEnabled = settings.value(QStringLiteral("proximityAlertEnabled"), _proximityAlertEnabled).toBool();
    _proximityRadiusM =
        qBound(kMinProximityRadiusM, settings.value(QStringLiteral("proximityRadiusM"), _proximityRadiusM).toDouble(),
               kMaxProximityRadiusM);
    _commLostGraceSec =
        qBound(kMinCommLostGraceSec, settings.value(QStringLiteral("commLostGraceSec"), _commLostGraceSec).toInt(),
               kMaxCommLostGraceSec);
    const QString offsetMode = settings.value(QStringLiteral("missionOffsetMode"), _missionOffsetMode).toString();
    if (beSwarmOffsetModeKnown(offsetMode)) {
        _missionOffsetMode = offsetMode;
    }
    _missionStepX = beSwarmClampedOffset(settings.value(QStringLiteral("missionStepX"), _missionStepX).toDouble());
    _missionStepY = beSwarmClampedOffset(settings.value(QStringLiteral("missionStepY"), _missionStepY).toDouble());
    _missionStepZ = beSwarmClampedOffset(settings.value(QStringLiteral("missionStepZ"), _missionStepZ).toDouble());

    const auto readIds = [&settings](const QString& prefix, const auto& insert) {
        settings.beginGroup(prefix);
        const QStringList keys = settings.childKeys();
        for (const QString& key : keys) {
            bool ok = false;
            const int sysId = key.toInt(&ok);
            if (ok) {
                insert(sysId, settings.value(key));
            }
        }
        settings.endGroup();
    };
    readIds(QStringLiteral("colors"), [this](int sysId, const QVariant& value) {
        const QColor color(value.toString());
        if (color.isValid()) {
            _colors.insert(sysId, color);
        }
    });
    readIds(QStringLiteral("groups"),
            [this](int sysId, const QVariant& value) { _groups.insert(sysId, value.toString()); });
    readIds(QStringLiteral("sbcLogUrl"),
            [this](int sysId, const QVariant& value) { _sbcLogUrls.insert(sysId, value.toString()); });
    readIds(QStringLiteral("rtlOriginal"), [this](int sysId, const QVariant& value) {
        bool ok = false;
        const double meters = value.toDouble(&ok);
        if (ok) {
            _rtlOriginalAltitudes.insert(sysId, meters);
        }
    });
    readIds(QStringLiteral("rtlLayer"), [this](int sysId, const QVariant& value) {
        bool ok = false;
        const double meters = value.toDouble(&ok);
        if (ok) {
            _rtlLayerAltitudes.insert(sysId, meters);
        }
    });
    readIds(QStringLiteral("missionOffsets"), [this](int sysId, const QVariant& value) {
        // Stored as "x,y,z"
        const QStringList parts = value.toString().split(QLatin1Char(','));
        if (parts.size() != 3) {
            return;
        }
        QVariantList offset;
        for (const QString& part : parts) {
            bool ok = false;
            const double meters = part.toDouble(&ok);
            if (!ok || std::isnan(meters)) {
                return;
            }
            offset.append(beSwarmClampedOffset(meters));
        }
        _missionOffsets.insert(sysId, offset);
    });
}

void BeSwarmFleetSettings::_save(const QString& key, const QVariant& value) const
{
    QSettings settings;
    settings.beginGroup(kBeSwarmSettingsGroup);
    if (value.isValid()) {
        settings.setValue(key, value);
    } else {
        settings.remove(key);
    }
}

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
        _save(QStringLiteral("autoColors"), _autoColors);
        emit colorsChanged();
    }
}

void BeSwarmFleetSettings::setSbcLogUrlTemplate(const QString& value)
{
    if (_sbcLogUrlTemplate != value) {
        _sbcLogUrlTemplate = value;
        _save(QStringLiteral("sbcLogUrlTemplate"), _sbcLogUrlTemplate);
        emit sbcChanged();
    }
}

void BeSwarmFleetSettings::setSbcTemperatureWarnC(double value)
{
    if (beSwarmDiffers(_sbcTemperatureWarnC, value)) {
        _sbcTemperatureWarnC = value;
        _save(QStringLiteral("sbcTemperatureWarnC"), _sbcTemperatureWarnC);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setLinkLossWarnPct(double value)
{
    if (beSwarmDiffers(_linkLossWarnPct, value)) {
        _linkLossWarnPct = value;
        _save(QStringLiteral("linkLossWarnPct"), _linkLossWarnPct);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setLinkLossFailPct(double value)
{
    if (beSwarmDiffers(_linkLossFailPct, value)) {
        _linkLossFailPct = value;
        _save(QStringLiteral("linkLossFailPct"), _linkLossFailPct);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setMinSatellites(int value)
{
    if (_minSatellites != value) {
        _minSatellites = value;
        _save(QStringLiteral("minSatellites"), _minSatellites);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setWarnSatellites(int value)
{
    if (_warnSatellites != value) {
        _warnSatellites = value;
        _save(QStringLiteral("warnSatellites"), _warnSatellites);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setMaxHdop(double value)
{
    if (beSwarmDiffers(_maxHdop, value)) {
        _maxHdop = value;
        _save(QStringLiteral("maxHdop"), _maxHdop);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setFailHdop(double value)
{
    if (beSwarmDiffers(_failHdop, value)) {
        _failHdop = value;
        _save(QStringLiteral("failHdop"), _failHdop);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setBatteryWarnPct(int value)
{
    if (_batteryWarnPct != value) {
        _batteryWarnPct = value;
        _save(QStringLiteral("batteryWarnPct"), _batteryWarnPct);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setBatteryFailPct(int value)
{
    if (_batteryFailPct != value) {
        _batteryFailPct = value;
        _save(QStringLiteral("batteryFailPct"), _batteryFailPct);
        emit thresholdsChanged();
    }
}

void BeSwarmFleetSettings::setTarget(const QString& value)
{
    if (_target != value) {
        _target = value;
        _save(QStringLiteral("target"), _target);
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setReturnMode(const QString& value)
{
    if (_returnMode != value) {
        _returnMode = value;
        _save(QStringLiteral("returnMode"), _returnMode);
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setLayerBaseM(double value)
{
    if (beSwarmDiffers(_layerBaseM, value)) {
        _layerBaseM = value;
        _save(QStringLiteral("layerBaseM"), _layerBaseM);
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setLayerStepM(double value)
{
    if (beSwarmDiffers(_layerStepM, value)) {
        _layerStepM = value;
        _save(QStringLiteral("layerStepM"), _layerStepM);
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setTakeoffLandMode(const QString& value)
{
    if (_takeoffLandMode != value) {
        _takeoffLandMode = value;
        _save(QStringLiteral("takeoffLandMode"), _takeoffLandMode);
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setStaggerIntervalSec(int value)
{
    if (_staggerIntervalSec != value) {
        _staggerIntervalSec = value;
        _save(QStringLiteral("staggerIntervalSec"), _staggerIntervalSec);
        emit optionsChanged();
    }
}

void BeSwarmFleetSettings::setRallySpacingM(double value)
{
    if (beSwarmDiffers(_rallySpacingM, value)) {
        _rallySpacingM = value;
        _save(QStringLiteral("rallySpacingM"), _rallySpacingM);
        emit rallyChanged();
    }
}

void BeSwarmFleetSettings::setRallyLayout(const QString& value)
{
    if (_rallyLayout != value) {
        _rallyLayout = value;
        _save(QStringLiteral("rallyLayout"), _rallyLayout);
        emit rallyChanged();
    }
}

void BeSwarmFleetSettings::setRallyDirectionDeg(double value)
{
    if (beSwarmDiffers(_rallyDirectionDeg, value)) {
        _rallyDirectionDeg = value;
        _save(QStringLiteral("rallyDirectionDeg"), _rallyDirectionDeg);
        emit rallyChanged();
    }
}

void BeSwarmFleetSettings::setRallyAltitudeM(double value)
{
    if (beSwarmDiffers(_rallyAltitudeM, value)) {
        _rallyAltitudeM = value;
        _save(QStringLiteral("rallyAltitudeM"), _rallyAltitudeM);
        emit rallyChanged();
    }
}

void BeSwarmFleetSettings::setCurrentProfile(const QString& value)
{
    if (_currentProfile != value) {
        _currentProfile = value;
        _save(QStringLiteral("currentProfile"), _currentProfile);
        emit profilesChanged();
    }
}

void BeSwarmFleetSettings::setProfileExclusions(const QStringList& value)
{
    if (_profileExclusions != value) {
        _profileExclusions = value;
        _save(QStringLiteral("profileExclusions"), _profileExclusions);
        emit profilesChanged();
    }
}

void BeSwarmFleetSettings::setProximityAlertEnabled(bool value)
{
    if (_proximityAlertEnabled != value) {
        _proximityAlertEnabled = value;
        _save(QStringLiteral("proximityAlertEnabled"), _proximityAlertEnabled);
        emit proximityChanged();
    }
}

void BeSwarmFleetSettings::setProximityRadiusM(double value)
{
    if (std::isnan(value)) {
        return;
    }

    const double radius = qBound(kMinProximityRadiusM, value, kMaxProximityRadiusM);
    if (beSwarmDiffers(_proximityRadiusM, radius)) {
        _proximityRadiusM = radius;
        _save(QStringLiteral("proximityRadiusM"), _proximityRadiusM);
        emit proximityChanged();
    }
}

void BeSwarmFleetSettings::setCommLostGraceSec(int value)
{
    const int seconds = qBound(kMinCommLostGraceSec, value, kMaxCommLostGraceSec);
    if (_commLostGraceSec != seconds) {
        _commLostGraceSec = seconds;
        _save(QStringLiteral("commLostGraceSec"), _commLostGraceSec);
        emit commLostGraceChanged();
    }
}

void BeSwarmFleetSettings::setMissionOffsetMode(const QString& value)
{
    if (!beSwarmOffsetModeKnown(value)) {
        qCWarning(BeSwarmFleetSettingsLog) << "unknown mission offset mode:" << value;
        return;
    }

    if (_missionOffsetMode != value) {
        _missionOffsetMode = value;
        _save(QStringLiteral("missionOffsetMode"), _missionOffsetMode);
        emit missionOffsetsChanged();
    }
}

void BeSwarmFleetSettings::_setMissionStep(double& step, const QString& key, double value)
{
    if (std::isnan(value)) {
        return;
    }

    const double meters = beSwarmClampedOffset(value);
    if (beSwarmDiffers(step, meters)) {
        step = meters;
        _save(key, step);
        emit missionOffsetsChanged();
    }
}

void BeSwarmFleetSettings::setMissionStepX(double value)
{
    _setMissionStep(_missionStepX, QStringLiteral("missionStepX"), value);
}

void BeSwarmFleetSettings::setMissionStepY(double value)
{
    _setMissionStep(_missionStepY, QStringLiteral("missionStepY"), value);
}

void BeSwarmFleetSettings::setMissionStepZ(double value)
{
    _setMissionStep(_missionStepZ, QStringLiteral("missionStepZ"), value);
}

QVariantList BeSwarmFleetSettings::missionOffset(int sysId) const
{
    return _missionOffsets.value(sysId, QVariantList{0.0, 0.0, 0.0});
}

void BeSwarmFleetSettings::setMissionOffset(int sysId, double x, double y, double z)
{
    if (std::isnan(x) || std::isnan(y) || std::isnan(z)) {
        return;
    }

    const QVariantList offset{beSwarmClampedOffset(x), beSwarmClampedOffset(y), beSwarmClampedOffset(z)};
    if (_missionOffsets.value(sysId) != offset) {
        _missionOffsets.insert(sysId, offset);
        const QString stored = QStringLiteral("%1,%2,%3")
                                   .arg(offset.at(0).toDouble())
                                   .arg(offset.at(1).toDouble())
                                   .arg(offset.at(2).toDouble());
        _save(idKey(QStringLiteral("missionOffsets"), sysId), stored);
        emit missionOffsetsChanged();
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
    const auto it = _colors.constFind(sysId);
    if (it != _colors.cend()) {
        return it.value();
    }
    if (!_autoColors) {
        return QColor();
    }

    const QList<QColor> palette = autoPalette();
    const int index = (sysId > 0) ? ((sysId - 1) % palette.size()) : 0;
    return palette.at(index);
}

void BeSwarmFleetSettings::setVehicleColor(int sysId, const QColor& color)
{
    if (_colors.value(sysId) != color) {
        _colors.insert(sysId, color);
        _save(idKey(QStringLiteral("colors"), sysId), color.name());
        emit colorsChanged();
    }
}

void BeSwarmFleetSettings::removeVehicleColor(int sysId)
{
    if (_colors.remove(sysId) > 0) {
        _save(idKey(QStringLiteral("colors"), sysId), QVariant());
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
        if (group.isEmpty()) {
            _groups.remove(sysId);
        } else {
            _groups.insert(sysId, group);
        }
        _save(idKey(QStringLiteral("groups"), sysId), group.isEmpty() ? QVariant() : QVariant(group));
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
    if (url.contains(QStringLiteral("{hostname}"))) {
        // The hostname comes from the vehicle's link, so it only counts when it is a plain DNS name
        static const QRegularExpression plainHostname(QStringLiteral("^[A-Za-z0-9.-]+$"));
        if (!plainHostname.match(hostname).hasMatch()) {
            return QString();
        }
    }
    if (url.contains(QStringLiteral("{100+sysid}"))) {
        // The IPs of the fleet are 100 + MAV_SYSID, and the last part of an address cannot pass 254
        const int lastPart = 100 + sysId;
        if ((sysId < 1) || (lastPart > 254)) {
            return QString();
        }
        url.replace(QStringLiteral("{100+sysid}"), QString::number(lastPart));
    }
    return url.replace(QStringLiteral("{hostname}"), hostname)
        .replace(QStringLiteral("{sysid}"), QString::number(sysId));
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
        _save(idKey(QStringLiteral("sbcLogUrl"), sysId), url.isEmpty() ? QVariant() : QVariant(url));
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
    _save(idKey(QStringLiteral("rtlOriginal"), sysId), meters);
}

void BeSwarmFleetSettings::clearRtlOriginalAltitude(int sysId)
{
    if (_rtlOriginalAltitudes.remove(sysId) > 0) {
        _save(idKey(QStringLiteral("rtlOriginal"), sysId), QVariant());
    }
}

double BeSwarmFleetSettings::rtlLayerAltitude(int sysId) const
{
    return _rtlLayerAltitudes.value(sysId, std::nan(""));
}

void BeSwarmFleetSettings::setRtlLayerAltitude(int sysId, double meters)
{
    _rtlLayerAltitudes.insert(sysId, meters);
    _save(idKey(QStringLiteral("rtlLayer"), sysId), meters);
}

void BeSwarmFleetSettings::clearRtlLayerAltitude(int sysId)
{
    if (_rtlLayerAltitudes.remove(sysId) > 0) {
        _save(idKey(QStringLiteral("rtlLayer"), sysId), QVariant());
    }
}
