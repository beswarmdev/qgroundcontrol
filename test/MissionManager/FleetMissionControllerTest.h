#pragma once

#include <memory>

#include <QtCore/QList>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtCore/QVariantList>
#include <QtPositioning/QGeoCoordinate>

#include "FleetTestBase.h"

class FleetMissionController;
class PlanMasterController;

/// FleetMissionController: offsets, moved items, path distance, the checks before sending and the send itself
class FleetMissionControllerTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testStepOffsets();
    void _testPerVehicleOffsets();
    void _testMovedItems();
    void _testHomeRoiAndCommandsStay();
    void _testLandingKeepsAltitude();
    void _testMinPathDistance();
    void _testBlockInsideRadius();
    void _testBlockLandingPointsTooClose();
    void _testInactiveWaitsToRecalculate();
    void _testWarnPathsCross();
    void _testWarnOutsideFence();
    void _testSendToFleet();
    void _testSkipsLostAndRetry();

private:
    /// Remembers the stored offset of sysId the first time, so cleanup() can put it back
    void _setOffset(int sysId, double x, double y, double z);
    /// A started plan whose home is `home` with one waypoint per coordinate
    std::unique_ptr<PlanMasterController> _makePlan(const QGeoCoordinate& home, const QList<QGeoCoordinate>& waypoints);
    /// Appends a NAV_LAND item with altitude 0 at `coordinate` to the plan
    static bool _appendLanding(PlanMasterController* plan, const QGeoCoordinate& coordinate);
    static QStringList _checkTexts(const FleetMissionController& controller, const QString& level);

    QString _savedMode;
    double _savedStepX = 0;
    double _savedStepY = 0;
    double _savedStepZ = 0;
    double _savedRadius = 0;
    QMap<int, QVariantList> _savedOffsets;
};
