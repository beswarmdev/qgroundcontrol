#pragma once

#include <functional>

#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtQmlIntegration/QtQmlIntegration>

#include "FactMetaData.h"
#include "FirmwarePlugin.h"
#include "QmlObjectListModel.h"

class Fact;
class QTimer;
class Vehicle;

Q_DECLARE_LOGGING_CATEGORY(FleetParameterControllerLog)

/// One vehicle that may receive the parameter value being edited
class FleetParameterTarget : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetParameterController")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(QString vehicleLabel READ vehicleLabel CONSTANT)
    Q_PROPERTY(QString parameterName READ parameterName CONSTANT)
    Q_PROPERTY(QString valueText READ valueText NOTIFY stateChanged)
    Q_PROPERTY(bool applicable READ applicable CONSTANT)
    Q_PROPERTY(QString reason READ reason NOTIFY stateChanged)
    Q_PROPERTY(bool selected READ selected WRITE setSelected NOTIFY selectedChanged)
    Q_PROPERTY(ApplyState state READ state NOTIFY stateChanged)

public:
    enum class ApplyState
    {
        Idle,
        Sending,
        Succeeded,
        Failed
    };
    Q_ENUM(ApplyState)

    FleetParameterTarget(Vehicle* vehicle, Fact* fact, const QString& reason, QObject* parent);

    int vehicleId() const;
    QString vehicleLabel() const;
    /// Name on this vehicle, which differs from the edited one when the firmware renamed it; empty when missing
    QString parameterName() const;
    QString valueText() const;

    bool applicable() const { return _applicable; }

    QString reason() const { return _reason; }

    bool selected() const { return _selected; }

    void setSelected(bool selected);

    ApplyState state() const { return _state; }

signals:
    void selectedChanged();
    void stateChanged();

private:
    friend class FleetParameterController;

    QPointer<Vehicle> _vehicle;
    QPointer<Fact> _fact;
    int _vehicleId = 0;
    QString _vehicleLabel;
    bool _applicable = false;  ///< Set once in the constructor from reason.isEmpty()
    QString _reason;
    bool _selected = false;
    ApplyState _state = ApplyState::Idle;
    QTimer* _timer = nullptr;
    QList<QMetaObject::Connection> _connections;
};

/// Writes one raw parameter value to one vehicle and reports whether the vehicle confirmed it
class FleetParameterWriter : public QObject
{
    Q_OBJECT

public:
    using Done = std::function<void(bool succeeded, const QString& reason)>;

    /// Writes rawValue to the parameter name (no renaming) of componentId. done is called once, never from inside
    /// this call, and not at all when context is destroyed first.
    static void write(Vehicle* vehicle, int componentId, const QString& name, const QVariant& rawValue, int timeoutMs,
                      QObject* context, Done done);

    /// Float and double values compare with qFuzzyCompare, the other types exactly
    static bool rawValuesEqual(FactMetaData::ValueType_t type, const QVariant& a, const QVariant& b);

private:
    explicit FleetParameterWriter(QObject* parent);

    void _start(Vehicle* vehicle, int componentId, const QString& name, const QVariant& rawValue, int timeoutMs);
    void _finish(bool succeeded, const QString& reason);

    Done _done;
    bool _finished = false;
    QList<QMetaObject::Connection> _connections;
    QTimer* _timer = nullptr;
};

/// Lists the vehicles for a parameter being edited and copies its raw value to the ones the user selected
class FleetParameterController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("Fact.h")
    Q_MOC_INCLUDE("Vehicle.h")
    Q_PROPERTY(QmlObjectListModel* targets READ targets CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectedCountChanged)

public:
    explicit FleetParameterController(QObject* parent = nullptr);
    ~FleetParameterController() override;

    /// How a vehicle stands for a parameter of another vehicle, in the order the checks run
    enum class Mismatch
    {
        None,
        DifferentAutopilot,
        DifferentVehicleType,
        ParametersNotLoaded,
        Missing,
        ReadOnly,
        DifferentUnits
    };
    Q_ENUM(Mismatch)

    /// One target per connected vehicle other than sourceVehicle; none is selected
    Q_INVOKABLE void prepare(Vehicle* sourceVehicle, Fact* sourceFact);
    /// Like prepare(), with sourceVehicle as the first target and every applicable target selected
    Q_INVOKABLE void prepareAll(Vehicle* sourceVehicle, Fact* sourceFact);
    Q_INVOKABLE void selectAllApplicable();
    Q_INVOKABLE void selectNone();
    /// Sends rawValue to every selected, applicable target and reports the outcome with an app message
    Q_INVOKABLE void applyRawValue(const QVariant& rawValue);
    /// Converts cookedText with the edited parameter's metadata and applies it. Returns the validation error, or an
    /// empty string when the value went out.
    Q_INVOKABLE QString applyCookedText(const QString& cookedText);

    QmlObjectListModel* targets() { return _targets; }

    bool busy() const;
    /// Targets that are selected and applicable
    int selectedCount() const;

    /// Every name the firmware gave this parameter across the renames of majorVersion, name first
    static QStringList parameterNameAliases(const FirmwarePlugin::remapParamNameMajorVersionMap_t& remapMap,
                                            int majorVersion, const QString& name);
    /// Name of the parameter on vehicle, following firmware renames; empty when the vehicle has none of them
    static QString resolveParameterName(Vehicle* vehicle, int componentId, const QString& name);
    /// Empty when both raw units match, otherwise the user visible reason
    static QString unitsMismatchReason(const QString& sourceRawUnits, const QString& targetRawUnits);
    /// How targetVehicle stands for sourceFact of sourceVehicle. On None, ReadOnly and DifferentUnits, *targetFact is
    /// the parameter on targetVehicle; otherwise it is set to nullptr.
    static Mismatch checkTarget(Vehicle* sourceVehicle, Fact* sourceFact, Vehicle* targetVehicle, Fact** targetFact);
    /// User visible reason for a mismatch (rule P3); empty for None
    static QString mismatchReason(Mismatch mismatch, Fact* sourceFact, Fact* targetFact);

    static constexpr int kApplyTimeoutMs = 5000;

signals:
    void busyChanged();
    void selectedCountChanged();
    void finished(int succeeded, int failed);

private:
    void _populate(Vehicle* sourceVehicle, Fact* sourceFact, bool includeSource);
    void _addTarget(Vehicle* vehicle, Fact* fact, const QString& reason, bool selected);
    void _cancelSending();
    void _startSending(FleetParameterTarget* target, const QVariant& typedValue);
    void _finishTarget(FleetParameterTarget* target, FleetParameterTarget::ApplyState state, const QString& reason);
    void _finishBatchIfDone();
    void _updateBusy();

    QmlObjectListModel* _targets = nullptr;
    QPointer<Vehicle> _sourceVehicle;
    QPointer<Fact> _sourceFact;
    QString _sourceName;
    QString _appliedValueText;
    QList<QPointer<FleetParameterTarget>> _batch;  ///< Targets of the last apply, until all of them have an outcome
    bool _busy = false;
};
