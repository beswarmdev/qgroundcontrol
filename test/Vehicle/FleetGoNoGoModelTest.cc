#include "FleetGoNoGoModelTest.h"

#include <QtCore/QRegularExpression>
#include <QtCore/QVariantMap>
#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"
#include "FleetGoNoGoModel.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

namespace {

using CheckState = FleetGoNoGoModel::CheckState;
using Result = FleetGoNoGoModel::Result;

int rowOf(const FleetGoNoGoModel& model, const Vehicle* vehicle)
{
    for (int row = 0; row < model.rowCount(); row++) {
        if (model.data(model.index(row), FleetGoNoGoModel::VehicleIdRole).toInt() == static_cast<int>(vehicle->id())) {
            return row;
        }
    }
    return -1;
}

/// The check `key` of the row of `vehicle`; an empty map when there is none
QVariantMap cell(const FleetGoNoGoModel& model, const Vehicle* vehicle, const QString& key)
{
    const int row = rowOf(model, vehicle);
    if (row < 0) {
        return {};
    }

    const QVariantList checks = model.data(model.index(row), FleetGoNoGoModel::ChecksRole).toList();
    for (const QVariant& check : checks) {
        if (check.toMap().value(QStringLiteral("key")).toString() == key) {
            return check.toMap();
        }
    }
    return {};
}

CheckState stateOf(const FleetGoNoGoModel& model, const Vehicle* vehicle, const QString& key)
{
    const QVariantMap check = cell(model, vehicle, key);
    return check.isEmpty() ? CheckState::Unknown
                           : static_cast<CheckState>(check.value(QStringLiteral("state")).toInt());
}

Result resultOf(const FleetGoNoGoModel& model, const Vehicle* vehicle)
{
    return static_cast<Result>(model.data(model.index(rowOf(model, vehicle)), FleetGoNoGoModel::ResultRole).toInt());
}

}  // namespace

void FleetGoNoGoModelTest::init()
{
    FleetTestBase::init();
    _savedMinSatellites = BeSwarmFleetSettings::instance()->minSatellites();
}

void FleetGoNoGoModelTest::cleanup()
{
    BeSwarmFleetSettings::instance()->setMinSatellites(_savedMinSatellites);
    FleetTestBase::cleanup();
}

void FleetGoNoGoModelTest::_testOneRowPerVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetGoNoGoModel model;
    model.setActive(true);
    model.refresh();

    QCOMPARE(model.rowCount(), 2);
    QmlObjectListModel* const vehicles = MultiVehicleManager::instance()->vehicles();
    for (int i = 0; i < 2; i++) {
        QCOMPARE(model.data(model.index(i), FleetGoNoGoModel::VehicleIdRole).toInt(),
                 static_cast<int>(vehicles->value<Vehicle*>(i)->id()));
    }
    QCOMPARE(model.checkKeys().size(), 12);
    QCOMPARE(model.data(model.index(0), FleetGoNoGoModel::ChecksRole).toList().size(), 12);
}

void FleetGoNoGoModelTest::_testNotReadyIsNoGo()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    FleetGoNoGoModel model;
    model.setActive(true);

    _link(a)->setPrearmCheck(true, false);
    _link(a)->sendStatusTextMessage(MAV_SEVERITY_CRITICAL, QStringLiteral("PreArm: Compass not calibrated"));

    QTRY_COMPARE_WITH_TIMEOUT(stateOf(model, a, QStringLiteral("arming")), CheckState::Fail, TestTimeout::longMs());
    QVERIFY(cell(model, a, QStringLiteral("arming"))
                .value(QStringLiteral("detail"))
                .toString()
                .contains(QStringLiteral("Compass not calibrated")));
    QCOMPARE(resultOf(model, a), Result::NoGo);
    QCOMPARE(model.fleetResult(), Result::NoGo);
    QCOMPARE(model.noGoCount(), 1);
}

void FleetGoNoGoModelTest::_testCommLostIsNoGoWithUnknowns()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    FleetGoNoGoModel model;
    model.setActive(true);

    _setCommLost(a, true);

    QTRY_COMPARE_WITH_TIMEOUT(cell(model, a, QStringLiteral("link")).value(QStringLiteral("text")).toString(),
                              QStringLiteral("lost"), TestTimeout::longMs());
    QCOMPARE(stateOf(model, a, QStringLiteral("link")), CheckState::Fail);
    QCOMPARE(stateOf(model, a, QStringLiteral("gps")), CheckState::Unknown);
    QCOMPARE(resultOf(model, a), Result::NoGo);
}

void FleetGoNoGoModelTest::_testArmedIsInFlight()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, true);
    QVERIFY(a);
    FleetGoNoGoModel model;
    model.setActive(true);
    model.refresh();

    QCOMPARE(resultOf(model, a), Result::InFlight);
    QCOMPARE(model.inFlightCount(), 1);
    QCOMPARE(model.fleetResult(), Result::InFlight);
}

void FleetGoNoGoModelTest::_testThresholdsComeFromSettings()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    FleetGoNoGoModel model;
    model.setActive(true);

    BeSwarmFleetSettings::instance()->setMinSatellites(99);
    QTRY_VERIFY_WITH_TIMEOUT((stateOf(model, a, QStringLiteral("gps")) == CheckState::Warn) ||
                                 (stateOf(model, a, QStringLiteral("gps")) == CheckState::Fail),
                             TestTimeout::longMs());
}

void FleetGoNoGoModelTest::_testSbcAndFirmware()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicleWithSbc();
    QVERIFY(a);
    FleetGoNoGoModel model;
    model.setActive(true);

    QTRY_COMPARE_WITH_TIMEOUT(stateOf(model, a, QStringLiteral("sbc")), CheckState::Ok, TestTimeout::longMs());
    _link(a)->setSbcSystemStatus(MAV_STATE_CRITICAL);
    QTRY_COMPARE_WITH_TIMEOUT(stateOf(model, a, QStringLiteral("sbc")), CheckState::Fail, TestTimeout::longMs());
    QCOMPARE(cell(model, a, QStringLiteral("sbc")).value(QStringLiteral("text")).toString(), QStringLiteral("error"));

    a->setFirmwareVersion(4, 6, 2);
    QTRY_COMPARE_WITH_TIMEOUT(stateOf(model, a, QStringLiteral("firmware")), CheckState::Fail, TestTimeout::longMs());
}

void FleetGoNoGoModelTest::_testDuplicateIdIsNoGo()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, false, MAV_TYPE_QUADROTOR,
                                       MockConfiguration::OptionNone, 0, 0x1111);
    QVERIFY(a);
    FleetGoNoGoModel model;
    model.setActive(true);

    expectAppMessage(QRegularExpression(QStringLiteral("Two vehicles are using MAV_SYSID %1\\.").arg(a->id())));
    QVERIFY(_connectExtraLink(a->id(), 0x2222));

    QTRY_COMPARE_WITH_TIMEOUT(stateOf(model, a, QStringLiteral("id")), CheckState::Fail, TestTimeout::longMs());
    QCOMPARE(cell(model, a, QStringLiteral("id")).value(QStringLiteral("text")).toString(),
             QStringLiteral("duplicate"));
    verifyExpectedLogMessage();
}

void FleetGoNoGoModelTest::_testRefreshesOnlyWhileActive()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    QVERIFY(_connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA));

    FleetGoNoGoModel model;
    QVERIFY(!model.active());
    QSignalSpy results(&model, &FleetGoNoGoModel::resultsChanged);

    // The window is hidden: nothing is evaluated, however long it stays hidden
    QVERIFY(!results.wait(2 * FleetGoNoGoModel::kRefreshIntervalMs + 500));

    model.setActive(true);
    QCOMPARE(results.count(), 1);
    QVERIFY(results.wait(2 * FleetGoNoGoModel::kRefreshIntervalMs));

    model.setActive(false);
    results.clear();
    QVERIFY(!results.wait(2 * FleetGoNoGoModel::kRefreshIntervalMs + 500));
}

UT_REGISTER_TEST(FleetGoNoGoModelTest, TestLabel::Integration, TestLabel::Vehicle)
