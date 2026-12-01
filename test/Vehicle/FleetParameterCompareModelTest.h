#pragma once

#include "FleetTestBase.h"

class Fact;
class FleetParameterCompareModel;

/// FleetParameterCompareModel against MockLink ArduCopter vehicles (firmware 4.7.0) and a PX4 and ArduPlane vehicle
class FleetParameterCompareModelTest : public FleetTestBase
{
    Q_OBJECT

private slots:
    void _testRowsFollowSearch();
    void _testMarksDifferences();
    void _testNotComparableCells();
    void _testFactForCell();
    void _testColumnsFollowVehicles();
    void _testChangedValueUpdatesOnlyItsRow();
    void _testInactiveModelBuildsNothing();

private:
    /// Points the model at source, filters the rows by search and waits for them
    static void _compareWith(FleetParameterCompareModel& model, Vehicle* source, const QString& search);
    static int _rowOf(const FleetParameterCompareModel& model, const QString& name);
    static QVariantList _cells(const FleetParameterCompareModel& model, int row);
    static int _cellState(const QVariantList& cells, int index);
    static Fact* _wpSpd(Vehicle* vehicle);
};
