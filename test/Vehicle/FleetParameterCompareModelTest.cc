#include "FleetParameterCompareModelTest.h"

#include <QtTest/QSignalSpy>

#include "Fact.h"
#include "FleetParameterCompareModel.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

using CellState = FleetParameterCompareModel::CellState;

Fact* FleetParameterCompareModelTest::_wpSpd(Vehicle* vehicle)
{
    return vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, QStringLiteral("WP_SPD"));
}

void FleetParameterCompareModelTest::_compareWith(FleetParameterCompareModel& model, Vehicle* source,
                                                  const QString& search)
{
    model.setSourceVehicle(source);
    model.setSearchText(search);
    QTRY_VERIFY_WITH_TIMEOUT(model.count() > 0, TestTimeout::longMs());
}

int FleetParameterCompareModelTest::_rowOf(const FleetParameterCompareModel& model, const QString& name)
{
    for (int row = 0; row < model.count(); row++) {
        if (model.data(model.index(row, 0), FleetParameterCompareModel::NameRole).toString() == name) {
            return row;
        }
    }

    return -1;
}

QVariantList FleetParameterCompareModelTest::_cells(const FleetParameterCompareModel& model, int row)
{
    return model.data(model.index(row, 0), FleetParameterCompareModel::CellsRole).toList();
}

int FleetParameterCompareModelTest::_cellState(const QVariantList& cells, int index)
{
    return cells.value(index).toMap().value(QStringLiteral("state"), -1).toInt();
}

void FleetParameterCompareModelTest::_testRowsFollowSearch()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterCompareModel m;
    _compareWith(m, a, QStringLiteral("WP_SP"));

    QString previous;
    for (int row = 0; row < m.count(); row++) {
        const QString name = m.data(m.index(row, 0), FleetParameterCompareModel::NameRole).toString();
        QVERIFY(name.contains(QStringLiteral("wp_sp"), Qt::CaseInsensitive));
        QVERIFY(name > previous);
        previous = name;
    }

    QCOMPARE(m.columns().size(), 1);
    const QVariantMap column = m.columns().first().toMap();
    QCOMPARE(column.value(QStringLiteral("vehicleId")).toUInt(), b->id());
    QCOMPARE(column.value(QStringLiteral("label")).toString(), QStringLiteral("Vehicle %1").arg(b->id()));

    m.setSearchText(QStringLiteral("NO_SUCH_PARAM"));
    QTRY_COMPARE_WITH_TIMEOUT(m.count(), 0, TestTimeout::longMs());
}

void FleetParameterCompareModelTest::_testMarksDifferences()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    Fact* const factB = _wpSpd(b);
    factB->setRawValue(12.0);
    QTRY_COMPARE_WITH_TIMEOUT(factB->rawValue().toDouble(), 12.0, TestTimeout::longMs());

    FleetParameterCompareModel m;
    _compareWith(m, a, QStringLiteral("WP_SPD"));
    const int row = _rowOf(m, QStringLiteral("WP_SPD"));
    QVERIFY(row >= 0);
    QVariantList cells = _cells(m, row);
    QCOMPARE(_cellState(cells, 0), int(CellState::Different));
    QVERIFY(cells.first().toMap().value(QStringLiteral("valueText")).toString().startsWith(QStringLiteral("12")));

    m.setOnlyDifferences(true);
    QTRY_COMPARE_WITH_TIMEOUT(m.count(), 1, TestTimeout::longMs());

    // Rows without a difference are hidden while onlyDifferences is on, so show them again to see the cell turn Same
    m.setOnlyDifferences(false);
    factB->setRawValue(10.0);
    QTRY_COMPARE_WITH_TIMEOUT(_cellState(_cells(m, _rowOf(m, QStringLiteral("WP_SPD"))), 0), int(CellState::Same),
                              TestTimeout::longMs());
}

void FleetParameterCompareModelTest::_testNotComparableCells()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const c = _connectVehicle(MAV_AUTOPILOT_PX4);
    QVERIFY(c);
    Vehicle* const d = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_FIXED_WING);
    QVERIFY(d);

    FleetParameterCompareModel m;
    _compareWith(m, a, QStringLiteral("WP_SPD"));
    const int row = _rowOf(m, QStringLiteral("WP_SPD"));
    QVERIFY(row >= 0);

    const QVariantList cells = _cells(m, row);
    QCOMPARE(cells.size(), 2);
    QCOMPARE(m.columns().at(0).toMap().value(QStringLiteral("vehicleId")).toUInt(), c->id());
    QCOMPARE(m.columns().at(1).toMap().value(QStringLiteral("vehicleId")).toUInt(), d->id());

    const QVariantMap px4Cell = cells.at(0).toMap();
    QCOMPARE(px4Cell.value(QStringLiteral("state")).toInt(), int(CellState::NotComparable));
    QCOMPARE(px4Cell.value(QStringLiteral("note")).toString(), QStringLiteral("different autopilot"));
    QVERIFY(px4Cell.value(QStringLiteral("valueText")).toString().isEmpty());

    const QVariantMap planeCell = cells.at(1).toMap();
    QCOMPARE(planeCell.value(QStringLiteral("state")).toInt(), int(CellState::NotComparable));
    QCOMPARE(planeCell.value(QStringLiteral("note")).toString(), QStringLiteral("different vehicle type"));
}

void FleetParameterCompareModelTest::_testFactForCell()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterCompareModel m;
    _compareWith(m, a, QStringLiteral("WP_SPD"));
    const int row = _rowOf(m, QStringLiteral("WP_SPD"));
    QVERIFY(row >= 0);

    QCOMPARE(m.fact(row, int(a->id())), _wpSpd(a));
    QCOMPARE(m.fact(row, int(b->id())), _wpSpd(b));
    QVERIFY(!m.fact(row, 999));
    QVERIFY(!m.fact(m.count(), int(a->id())));
}

void FleetParameterCompareModelTest::_testColumnsFollowVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterCompareModel m;
    _compareWith(m, a, QStringLiteral("WP_SPD"));
    QCOMPARE(m.columns().size(), 1);

    Vehicle* const e = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(e);
    QTRY_COMPARE_WITH_TIMEOUT(m.columns().size(), 2, TestTimeout::longMs());

    _link(b)->disconnect();
    QTRY_COMPARE_WITH_TIMEOUT(m.columns().size(), 1, TestTimeout::longMs());
    QCOMPARE(m.columns().first().toMap().value(QStringLiteral("vehicleId")).toUInt(), e->id());
}

void FleetParameterCompareModelTest::_testChangedValueUpdatesOnlyItsRow()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterCompareModel m;
    _compareWith(m, a, QStringLiteral("WP_"));
    const int row = _rowOf(m, QStringLiteral("WP_SPD"));
    QVERIFY(row >= 0);
    QVERIFY(m.count() > 1);
    QCOMPARE(m.columns().first().toMap().value(QStringLiteral("differences")).toInt(), 0);

    QSignalSpy reset(&m, &QAbstractItemModel::modelReset);
    QSignalSpy changed(&m, &QAbstractItemModel::dataChanged);
    Fact* const factB = _wpSpd(b);
    factB->setRawValue(12.0);

    // Only the row of the parameter that changed is rebuilt, not the whole table
    QTRY_VERIFY_WITH_TIMEOUT(changed.count() >= 1, TestTimeout::longMs());
    QCOMPARE(reset.count(), 0);
    for (const QList<QVariant>& arguments : changed) {
        QCOMPARE(arguments.at(0).value<QModelIndex>().row(), row);
    }
    QCOMPARE(_cellState(_cells(m, row), 0), int(CellState::Different));
    QCOMPARE(m.columns().first().toMap().value(QStringLiteral("differences")).toInt(), 1);
}

void FleetParameterCompareModelTest::_testInactiveModelBuildsNothing()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterCompareModel m;
    m.setActive(false);
    m.setSourceVehicle(a);
    m.setSearchText(QStringLiteral("WP_SPD"));
    QSignalSpy reset(&m, &QAbstractItemModel::modelReset);
    QVERIFY(!reset.wait(2 * FleetParameterCompareModel::kRefreshDelayMs + 500));
    QCOMPARE(m.count(), 0);

    // What happened while the tab was hidden is shown when it comes back
    m.setActive(true);
    QTRY_VERIFY_WITH_TIMEOUT(m.count() > 0, TestTimeout::longMs());
    QVERIFY(_rowOf(m, QStringLiteral("WP_SPD")) >= 0);
}

UT_REGISTER_TEST(FleetParameterCompareModelTest, TestLabel::Integration, TestLabel::Vehicle)
