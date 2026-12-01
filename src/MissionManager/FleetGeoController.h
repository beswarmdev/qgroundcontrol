#pragma once

#include <QtCore/QList>
#include <QtCore/QLoggingCategory>
#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QVariantList>
#include <QtPositioning/QGeoCoordinate>
#include <QtQmlIntegration/QtQmlIntegration>

class PlanMasterController;
class QmlObjectListModel;

Q_DECLARE_LOGGING_CATEGORY(FleetGeoLog)

/// Sends the plan's fence and one rally point per vehicle (spaced on a line or grid) to every connected vehicle
class FleetGeoController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_MOC_INCLUDE("PlanMasterController.h")
    Q_MOC_INCLUDE("QmlObjectListModel.h")
    Q_PROPERTY(QmlObjectListModel* results READ results CONSTANT)  ///< FleetGeoResult objects
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)

public:
    explicit FleetGeoController(QObject* parent = nullptr);

    QmlObjectListModel* results() const { return _results; }

    bool busy() const { return _busy; }

    /// Slot coordinates for count vehicles around center, from the BeSwarmFleetSettings rally values
    Q_INVOKABLE QVariantList rallySlots(const QGeoCoordinate& center, int count) const;
    Q_INVOKABLE void sendToFleet(PlanMasterController* plan, bool enableFence);
    Q_INVOKABLE void retry(int vehicleId);

    static QList<QGeoCoordinate> slotCoordinates(const QGeoCoordinate& center, int count, double spacingM, bool grid,
                                                 double directionDeg, double altitudeM);
    /// Rally point sent to sysId in this session; invalid when none
    static QGeoCoordinate expectedRallySlot(int sysId);
    /// Outcome of the last fence sent to sysId in this session: -1 none, 0 failed, 1 sent
    static int fenceSentState(int sysId);

    static constexpr int kSendTimeoutMs = 15000;

signals:
    void busyChanged();
    void finished(int succeeded, int failed);

private:
    QmlObjectListModel* _results = nullptr;
    bool _busy = false;
};

/// One vehicle in the outcome of sendToFleet
class FleetGeoResult : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created by FleetGeoController")
    Q_PROPERTY(int vehicleId READ vehicleId CONSTANT)
    Q_PROPERTY(int slot READ slot CONSTANT)  ///< 1-based
    Q_PROPERTY(State fenceState READ fenceState NOTIFY changed)
    Q_PROPERTY(State rallyState READ rallyState NOTIFY changed)
    Q_PROPERTY(QString detail READ detail NOTIFY changed)

public:
    enum class State
    {
        Waiting,
        Sending,
        Done,
        Failed
    };
    Q_ENUM(State)

    explicit FleetGeoResult(QObject* parent = nullptr);

    int vehicleId() const { return _vehicleId; }

    int slot() const { return _slot; }

    State fenceState() const { return _fenceState; }

    State rallyState() const { return _rallyState; }

    QString detail() const { return _detail; }

signals:
    void changed();

private:
    int _vehicleId = 0;
    int _slot = 0;
    State _fenceState = State::Waiting;
    State _rallyState = State::Waiting;
    QString _detail;
};
