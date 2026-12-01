#pragma once

#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtCore/QVariantList>
#include <QtCore/QVariantMap>
#include <QtQmlIntegration/QtQmlIntegration>

class Fact;
class QJSEngine;
class QJsonObject;
class QmlObjectListModel;
class QQmlEngine;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetProfilesLog)

/// Named sets of parameter values for the fleet, kept as JSON files
class FleetParameterProfiles : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_MOC_INCLUDE("Vehicle.h")
    Q_PROPERTY(QStringList profiles READ profiles NOTIFY profilesChanged)  ///< Ascending

public:
    struct Entry
    {
        int componentId = 1;
        QString name;
        QVariant rawValue;
        int mavType = 0;
        QString rawUnits;
    };

    /// How a profile entry stands on a vehicle (rule PF4)
    struct Resolution
    {
        enum class Status
        {
            Same,
            Different,
            NotApplicable
        };

        Status status = Status::NotApplicable;
        QString reason;         ///< Why it is not applicable
        QString parameterName;  ///< Name on the vehicle, which differs from the entry's when the firmware renamed it
        Fact* fact = nullptr;   ///< The vehicle's parameter, when it has one
        QVariant typedValue;    ///< The entry's value converted for fact
        bool readOnly = false;  ///< fact cannot be written: it still compares, but is not applicable for writing
    };

    static FleetParameterProfiles* instance();
    static FleetParameterProfiles* create(QQmlEngine*, QJSEngine*);

    static Resolution resolveEntry(Vehicle* vehicle, const Entry& entry);
    /// The text of a raw value on fact the way the fleet shows values: cooked, with the cooked units
    static QString valueText(Fact* fact, const QVariant& rawValue);
    /// False when the profile was made for another vehicle class than vehicle's
    bool profileFitsVehicle(const QString& name, Vehicle* vehicle) const;
    /// The user visible reason a vehicle cannot take any of the profile, or an empty string
    QString vehicleBlockedReason(const QString& name, Vehicle* vehicle) const;
#ifdef QGC_UNITTEST_BUILD
    void setProfileDirectoryForTest(const QString& directory);
#endif

    QStringList profiles() const { return _profiles; }

    /// Each returns an empty string on success, else the user visible error
    Q_INVOKABLE QString createFromVehicle(const QString& name, Vehicle* vehicle);
    Q_INVOKABLE QString importParamsFile(const QString& name, const QString& path);
    Q_INVOKABLE QString exportParamsFile(const QString& name, const QString& path) const;
    Q_INVOKABLE QString rename(const QString& from, const QString& to);
    Q_INVOKABLE void remove(const QString& name);
    /// { firmware, vehicleClass, created, source, autopilotCount, sbcCount }
    Q_INVOKABLE QVariantMap info(const QString& name) const;
    Q_INVOKABLE bool isExcluded(const QString& parameterName) const;
    /// Parameters of vehicle (component 1 and 191) that differ from the profile and can be changed
    Q_INVOKABLE int differenceCount(const QString& name, Vehicle* vehicle) const;

    /// componentId 1 = autopilot, 191 = SBC
    QList<Entry> entries(const QString& name, int componentId) const;
    QString profileDirectory() const;

signals:
    void profilesChanged();

private:
    explicit FleetParameterProfiles(QObject* parent = nullptr);

    /// A profile file read and analysed once; kept until a profile is created, imported, renamed or removed
    struct Parsed
    {
        bool valid = false;
        QVariantMap info;
        QHash<int, QList<Entry>> entriesByComponent;
    };

    void _reload();
    const Parsed& _parsed(const QString& name) const;
    QString _filePath(const QString& name) const;
    QString _validateNewName(const QString& name) const;
    bool _read(const QString& name, QJsonObject* profile) const;
    QString _write(const QString& name, const QJsonObject& profile) const;

    QStringList _profiles;
    QString _directoryOverride;
    mutable QHash<QString, Parsed> _cache;
    mutable QStringList _exclusionPatterns;  ///< The patterns _exclusionExpressions were compiled from
    mutable QList<QRegularExpression> _exclusionExpressions;
};

/// One vehicle in "Apply profile"
class FleetProfileApplyVehicle : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetProfileApplyController")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(QString vehicleLabel READ vehicleLabel CONSTANT)
    Q_PROPERTY(QVariantList changes READ changes CONSTANT)              ///< [{componentId, name, currentText, newText}]
    Q_PROPERTY(QVariantList notApplicable READ notApplicable CONSTANT)  ///< [{name, reason}]
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged)
    Q_PROPERTY(int succeeded READ succeeded NOTIFY progressChanged)
    Q_PROPERTY(int failed READ failed NOTIFY progressChanged)

public:
    explicit FleetProfileApplyVehicle(QObject* parent = nullptr);

    int vehicleId() const { return _vehicleId; }

    QString vehicleLabel() const { return _vehicleLabel; }

    QVariantList changes() const { return _changes; }

    QVariantList notApplicable() const { return _notApplicable; }

    bool selected() const { return _selected; }

    void setSelected(bool selected);

    int succeeded() const { return _succeeded; }

    int failed() const { return _failed; }

signals:
    void selectedChanged();
    void progressChanged();

private:
    friend class FleetProfileApplyController;

    int _vehicleId = 0;
    QString _vehicleLabel;
    QVariantList _changes;
    QVariantList _notApplicable;
    bool _selected = false;
    int _succeeded = 0;
    int _failed = 0;
};

/// Writes a profile to the vehicles the user selected
class FleetProfileApplyController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("QmlObjectListModel.h")
    Q_PROPERTY(QmlObjectListModel* vehicles READ vehicles CONSTANT)
    Q_PROPERTY(int selectedChanges READ selectedChanges NOTIFY selectionChanged)
    Q_PROPERTY(int selectedVehicles READ selectedVehicles NOTIFY selectionChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit FleetProfileApplyController(QObject* parent = nullptr);

    QmlObjectListModel* vehicles() const { return _vehicles; }

    int selectedChanges() const { return _selectedChanges; }

    int selectedVehicles() const { return _selectedVehicles; }

    bool busy() const { return _busy; }

    Q_INVOKABLE void prepare(const QString& profileName);
    Q_INVOKABLE void apply();

    static constexpr int kApplyTimeoutMs = 5000;

signals:
    void selectionChanged();
    void busyChanged();
    void finished(int succeeded, int failed);

private:
    void _updateSelection();
    void _finishIfDone();

    QString _profileName;
    int _pending = 0;
    QStringList _failures;
    QmlObjectListModel* _vehicles = nullptr;
    int _selectedChanges = 0;
    int _selectedVehicles = 0;
    bool _busy = false;
};
