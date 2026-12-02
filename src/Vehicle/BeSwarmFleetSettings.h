#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QMap>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtCore/QVariantList>
#include <QtGui/QColor>
#include <QtQmlIntegration/QtQmlIntegration>

class QJSEngine;
class QQmlEngine;

Q_DECLARE_LOGGING_CATEGORY(BeSwarmFleetSettingsLog)

/// Fleet preferences kept between runs in the "BeSwarmFleet" QSettings group (no Facts)
class BeSwarmFleetSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool autoColors READ autoColors WRITE setAutoColors NOTIFY colorsChanged)
    Q_PROPERTY(QString sbcLogUrlTemplate READ sbcLogUrlTemplate WRITE setSbcLogUrlTemplate NOTIFY sbcChanged)
    Q_PROPERTY(
        double sbcTemperatureWarnC READ sbcTemperatureWarnC WRITE setSbcTemperatureWarnC NOTIFY thresholdsChanged)
    Q_PROPERTY(double linkLossWarnPct READ linkLossWarnPct WRITE setLinkLossWarnPct NOTIFY thresholdsChanged)
    Q_PROPERTY(double linkLossFailPct READ linkLossFailPct WRITE setLinkLossFailPct NOTIFY thresholdsChanged)
    Q_PROPERTY(int minSatellites READ minSatellites WRITE setMinSatellites NOTIFY thresholdsChanged)
    Q_PROPERTY(int warnSatellites READ warnSatellites WRITE setWarnSatellites NOTIFY thresholdsChanged)
    Q_PROPERTY(double maxHdop READ maxHdop WRITE setMaxHdop NOTIFY thresholdsChanged)
    Q_PROPERTY(double failHdop READ failHdop WRITE setFailHdop NOTIFY thresholdsChanged)
    Q_PROPERTY(int batteryWarnPct READ batteryWarnPct WRITE setBatteryWarnPct NOTIFY thresholdsChanged)
    Q_PROPERTY(int batteryFailPct READ batteryFailPct WRITE setBatteryFailPct NOTIFY thresholdsChanged)
    Q_PROPERTY(QString target READ target WRITE setTarget NOTIFY optionsChanged)
    Q_PROPERTY(QString returnMode READ returnMode WRITE setReturnMode NOTIFY optionsChanged)
    Q_PROPERTY(double layerBaseM READ layerBaseM WRITE setLayerBaseM NOTIFY optionsChanged)
    Q_PROPERTY(double layerStepM READ layerStepM WRITE setLayerStepM NOTIFY optionsChanged)
    Q_PROPERTY(QString takeoffLandMode READ takeoffLandMode WRITE setTakeoffLandMode NOTIFY optionsChanged)
    Q_PROPERTY(int staggerIntervalSec READ staggerIntervalSec WRITE setStaggerIntervalSec NOTIFY optionsChanged)
    Q_PROPERTY(double rallySpacingM READ rallySpacingM WRITE setRallySpacingM NOTIFY rallyChanged)
    Q_PROPERTY(QString rallyLayout READ rallyLayout WRITE setRallyLayout NOTIFY rallyChanged)
    Q_PROPERTY(double rallyDirectionDeg READ rallyDirectionDeg WRITE setRallyDirectionDeg NOTIFY rallyChanged)
    Q_PROPERTY(double rallyAltitudeM READ rallyAltitudeM WRITE setRallyAltitudeM NOTIFY rallyChanged)
    Q_PROPERTY(QString currentProfile READ currentProfile WRITE setCurrentProfile NOTIFY profilesChanged)
    Q_PROPERTY(QStringList profileExclusions READ profileExclusions WRITE setProfileExclusions NOTIFY profilesChanged)
    Q_PROPERTY(QVariantList colorEntries READ colorEntries NOTIFY colorsChanged)
    Q_PROPERTY(
        bool proximityAlertEnabled READ proximityAlertEnabled WRITE setProximityAlertEnabled NOTIFY proximityChanged)
    Q_PROPERTY(double proximityRadiusM READ proximityRadiusM WRITE setProximityRadiusM NOTIFY proximityChanged)
    /// How long an armed vehicle that lost its link keeps the fleet flight open, in case its link comes back
    Q_PROPERTY(int commLostGraceSec READ commLostGraceSec WRITE setCommLostGraceSec NOTIFY commLostGraceChanged)
    /// "step" or "perVehicle"
    Q_PROPERTY(QString missionOffsetMode READ missionOffsetMode WRITE setMissionOffsetMode NOTIFY missionOffsetsChanged)
    Q_PROPERTY(double missionStepX READ missionStepX WRITE setMissionStepX NOTIFY missionOffsetsChanged)
    Q_PROPERTY(double missionStepY READ missionStepY WRITE setMissionStepY NOTIFY missionOffsetsChanged)
    Q_PROPERTY(double missionStepZ READ missionStepZ WRITE setMissionStepZ NOTIFY missionOffsetsChanged)

public:
    static BeSwarmFleetSettings* instance();
    static BeSwarmFleetSettings* create(QQmlEngine*, QJSEngine*);

    bool autoColors() const { return _autoColors; }

    void setAutoColors(bool value);

    QString sbcLogUrlTemplate() const { return _sbcLogUrlTemplate; }

    void setSbcLogUrlTemplate(const QString& value);

    double sbcTemperatureWarnC() const { return _sbcTemperatureWarnC; }

    void setSbcTemperatureWarnC(double value);

    double linkLossWarnPct() const { return _linkLossWarnPct; }

    void setLinkLossWarnPct(double value);

    double linkLossFailPct() const { return _linkLossFailPct; }

    void setLinkLossFailPct(double value);

    int minSatellites() const { return _minSatellites; }

    void setMinSatellites(int value);

    int warnSatellites() const { return _warnSatellites; }

    void setWarnSatellites(int value);

    double maxHdop() const { return _maxHdop; }

    void setMaxHdop(double value);

    double failHdop() const { return _failHdop; }

    void setFailHdop(double value);

    int batteryWarnPct() const { return _batteryWarnPct; }

    void setBatteryWarnPct(int value);

    int batteryFailPct() const { return _batteryFailPct; }

    void setBatteryFailPct(int value);

    QString target() const { return _target; }

    void setTarget(const QString& value);

    QString returnMode() const { return _returnMode; }

    void setReturnMode(const QString& value);

    double layerBaseM() const { return _layerBaseM; }

    void setLayerBaseM(double value);

    double layerStepM() const { return _layerStepM; }

    void setLayerStepM(double value);

    QString takeoffLandMode() const { return _takeoffLandMode; }

    void setTakeoffLandMode(const QString& value);

    int staggerIntervalSec() const { return _staggerIntervalSec; }

    void setStaggerIntervalSec(int value);

    double rallySpacingM() const { return _rallySpacingM; }

    void setRallySpacingM(double value);

    QString rallyLayout() const { return _rallyLayout; }

    void setRallyLayout(const QString& value);

    double rallyDirectionDeg() const { return _rallyDirectionDeg; }

    void setRallyDirectionDeg(double value);

    double rallyAltitudeM() const { return _rallyAltitudeM; }

    void setRallyAltitudeM(double value);

    QString currentProfile() const { return _currentProfile; }

    void setCurrentProfile(const QString& value);

    QStringList profileExclusions() const { return _profileExclusions; }

    void setProfileExclusions(const QStringList& value);

    bool proximityAlertEnabled() const { return _proximityAlertEnabled; }

    void setProximityAlertEnabled(bool value);

    double proximityRadiusM() const { return _proximityRadiusM; }

    void setProximityRadiusM(double value);

    int commLostGraceSec() const { return _commLostGraceSec; }

    void setCommLostGraceSec(int value);

    QString missionOffsetMode() const { return _missionOffsetMode; }

    void setMissionOffsetMode(const QString& value);

    double missionStepX() const { return _missionStepX; }

    void setMissionStepX(double value);

    double missionStepY() const { return _missionStepY; }

    void setMissionStepY(double value);

    double missionStepZ() const { return _missionStepZ; }

    void setMissionStepZ(double value);

    /// [x, y, z] in metres for this MAV_SYSID in "perVehicle" mode; [0, 0, 0] when never set
    Q_INVOKABLE QVariantList missionOffset(int sysId) const;
    Q_INVOKABLE void setMissionOffset(int sysId, double x, double y, double z);

    /// One map per stored color, ascending by system id: { sysId, color }
    QVariantList colorEntries() const;

    Q_INVOKABLE QColor vehicleColor(int sysId) const;
    Q_INVOKABLE void setVehicleColor(int sysId, const QColor& color);
    Q_INVOKABLE void removeVehicleColor(int sysId);
    /// "A", "B", "C" or empty
    Q_INVOKABLE QString vehicleGroup(int sysId) const;
    Q_INVOKABLE void setVehicleGroup(int sysId, const QString& group);
    Q_INVOKABLE QString sbcLogUrl(int sysId, const QString& hostname) const;
    Q_INVOKABLE QString sbcLogUrlOverride(int sysId) const;
    /// An empty url removes the override
    Q_INVOKABLE void setSbcLogUrlOverride(int sysId, const QString& url);

    /// NaN when none is stored
    double rtlOriginalAltitude(int sysId) const;
    void setRtlOriginalAltitude(int sysId, double meters);
    void clearRtlOriginalAltitude(int sysId);
    /// The RTL altitude layer last written to the vehicle; NaN when none is stored
    double rtlLayerAltitude(int sysId) const;
    void setRtlLayerAltitude(int sysId, double meters);
    void clearRtlLayerAltitude(int sysId);

    Q_INVOKABLE static QList<QColor> autoPalette();
    static QStringList defaultExclusions();

    static constexpr double kDefaultProximityRadiusM = 2.0;
    static constexpr double kMinProximityRadiusM = 0.5;
    static constexpr double kMaxProximityRadiusM = 100.0;
    static constexpr int kDefaultCommLostGraceSec = 60;
    static constexpr int kMinCommLostGraceSec = 10;
    static constexpr int kMaxCommLostGraceSec = 600;
    static constexpr double kDefaultMissionStepZ = 5.0;
    static constexpr double kMaxMissionOffsetM = 1000.0;  ///< each axis is clamped to ±this

signals:
    void colorsChanged();
    void sbcChanged();
    void thresholdsChanged();
    void optionsChanged();
    void rallyChanged();
    void profilesChanged();
    void groupsChanged();
    void proximityChanged();
    void commLostGraceChanged();
    void missionOffsetsChanged();

private:
    friend class BeSwarmFleetSettingsTest;

    explicit BeSwarmFleetSettings(QObject* parent = nullptr);

    /// An invalid value removes the key
    void _save(const QString& key, const QVariant& value) const;
    void _setMissionStep(double& step, const QString& key, double value);

    bool _autoColors = true;
    QString _sbcLogUrlTemplate = QStringLiteral("http://192.168.1.{100+sysid}:25000/");
    double _sbcTemperatureWarnC = 80;
    double _linkLossWarnPct = 5;
    double _linkLossFailPct = 20;
    int _minSatellites = 10;
    int _warnSatellites = 6;
    double _maxHdop = 1.5;
    double _failHdop = 2.5;
    int _batteryWarnPct = 80;
    int _batteryFailPct = 50;
    QString _target = QStringLiteral("all");
    QString _returnMode = QStringLiteral("same");
    double _layerBaseM = 20;
    double _layerStepM = 5;
    QString _takeoffLandMode = QStringLiteral("together");
    int _staggerIntervalSec = 3;
    double _rallySpacingM = 2;
    QString _rallyLayout = QStringLiteral("line");
    double _rallyDirectionDeg = 90;
    double _rallyAltitudeM = 15;
    QString _currentProfile;
    QStringList _profileExclusions = defaultExclusions();
    bool _proximityAlertEnabled = true;
    double _proximityRadiusM = kDefaultProximityRadiusM;
    int _commLostGraceSec = kDefaultCommLostGraceSec;
    QString _missionOffsetMode = QStringLiteral("step");
    double _missionStepX = 0;
    double _missionStepY = 0;
    double _missionStepZ = kDefaultMissionStepZ;

    QMap<int, QColor> _colors;
    QMap<int, QString> _groups;
    QMap<int, QString> _sbcLogUrls;
    QMap<int, double> _rtlOriginalAltitudes;
    QMap<int, double> _rtlLayerAltitudes;
    QMap<int, QVariantList> _missionOffsets;  ///< [x, y, z] in metres
};
