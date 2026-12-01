#include "FleetRtlLayersTest.h"

#include <cmath>

#include <QtTest/QSignalSpy>

#include "BeSwarmFleetSettings.h"
#include "Fact.h"
#include "FleetRtlLayers.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "ParameterManager.h"
#include "Vehicle.h"

namespace {

QString savedReturnMode;

}  // namespace

void FleetRtlLayersTest::init()
{
    FleetTestBase::init();

    // A write the vehicle never answers makes the ParameterManager time out, refresh the parameter and report both
    ignoreLogMessage("Utilities.QGCStateMachine", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Timeout \"(ParameterManager )?PARAM_(SET|REQUEST_READ):")));
    ignoreLogMessage("Utilities.QGCStateMachine", QtWarningMsg,
                     QRegularExpression(QStringLiteral("No active link available to send MAVLink message "
                                                       "\"(ParameterManager )?PARAM_(SET|REQUEST_READ):")));

    savedReturnMode = BeSwarmFleetSettings::instance()->returnMode();
    FleetRtlLayers::instance()->resetForTest();
}

void FleetRtlLayersTest::cleanup()
{
    _disconnectLinks();
    FleetRtlLayers::instance()->resetForTest();
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setReturnMode(savedReturnMode);
    for (int sysId = 1; sysId < 400; sysId++) {
        settings->clearRtlOriginalAltitude(sysId);
    }
    FleetTestBase::cleanup();
}

Fact* FleetRtlLayersTest::_rtlAltitude(Vehicle* vehicle)
{
    return vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, QStringLiteral("RTL_ALT_M"));
}

void FleetRtlLayersTest::_setAndConfirm(Vehicle* vehicle, double value)
{
    QSignalSpy confirmed(vehicle->parameterManager(), &ParameterManager::_paramSetSuccess);
    _rtlAltitude(vehicle)->setRawValue(value);
    QVERIFY(confirmed.wait(TestTimeout::longMs()));
}

void FleetRtlLayersTest::_testEnableWritesLayersAndKeepsOriginals()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);
    _setAndConfirm(a, 12);
    _setAndConfirm(b, 18);
    Vehicle* const low = (a->id() < b->id()) ? a : b;
    Vehicle* const high = (low == a) ? b : a;
    const double lowOriginal = _rtlAltitude(low)->rawValue().toDouble();
    const double highOriginal = _rtlAltitude(high)->rawValue().toDouble();

    FleetRtlLayers* const layers = FleetRtlLayers::instance();
    QSignalSpy finished(layers, &FleetRtlLayers::finished);
    layers->enable(20, 5);

    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, TestTimeout::longMs());
    QCOMPARE(finished[0][0].toInt(), 2);
    QCOMPARE(finished[0][1].toInt(), 0);
    QCOMPARE(_rtlAltitude(low)->rawValue().toDouble(), 20.0);
    QCOMPARE(_rtlAltitude(high)->rawValue().toDouble(), 25.0);
    QCOMPARE(layers->layerFor(static_cast<int>(low->id())), 20.0);
    QCOMPARE(layers->layerFor(static_cast<int>(high->id())), 25.0);
    QVERIFY(layers->enabled());
    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    QCOMPARE(settings->rtlOriginalAltitude(static_cast<int>(low->id())), lowOriginal);
    QCOMPARE(settings->rtlOriginalAltitude(static_cast<int>(high->id())), highOriginal);
    QCOMPARE(settings->returnMode(), QStringLiteral("layers"));
}

void FleetRtlLayersTest::_testDisableRestores()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);
    _setAndConfirm(a, 12);
    _setAndConfirm(b, 18);

    FleetRtlLayers* const layers = FleetRtlLayers::instance();
    QSignalSpy finished(layers, &FleetRtlLayers::finished);
    layers->enable(20, 5);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, TestTimeout::longMs());

    layers->disable();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 2, TestTimeout::longMs());
    QCOMPARE(finished[1][1].toInt(), 0);
    QCOMPARE(_rtlAltitude(a)->rawValue().toDouble(), 12.0);
    QCOMPARE(_rtlAltitude(b)->rawValue().toDouble(), 18.0);
    QVERIFY(std::isnan(BeSwarmFleetSettings::instance()->rtlOriginalAltitude(static_cast<int>(a->id()))));
    QVERIFY(!layers->enabled());
    QVERIFY(std::isnan(layers->layerFor(static_cast<int>(a->id()))));
}

void FleetRtlLayersTest::_testNewVehicleGetsNextLayer()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetRtlLayers* const layers = FleetRtlLayers::instance();
    QSignalSpy finished(layers, &FleetRtlLayers::finished);
    layers->enable(20, 5);
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, TestTimeout::longMs());

    Vehicle* const c = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(c);
    QTRY_COMPARE_WITH_TIMEOUT(_rtlAltitude(c)->rawValue().toDouble(), 30.0, TestTimeout::longMs());
}

void FleetRtlLayersTest::_testRestoreAfterRestartOfTheApp()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    BeSwarmFleetSettings* const settings = BeSwarmFleetSettings::instance();
    settings->setReturnMode(QStringLiteral("same"));

    // The program stored the altitude of this vehicle in a previous run; the vehicle still holds a layer
    MockLink* const link = _connectExtraLink(0, 0);
    QVERIFY(link);
    const int sysId = static_cast<int>(link->vehicleId());
    settings->setRtlOriginalAltitude(sysId, 17.0);

    MultiVehicleManager* const manager = MultiVehicleManager::instance();
    QTRY_VERIFY_WITH_TIMEOUT(manager->getVehicleById(link->vehicleId()) != nullptr, TestTimeout::longMs());
    Vehicle* const vehicle = manager->getVehicleById(link->vehicleId());
    QTRY_COMPARE_WITH_TIMEOUT(_rtlAltitude(vehicle)->rawValue().toDouble(), 17.0, TestTimeout::longMs());
    QTRY_VERIFY_WITH_TIMEOUT(std::isnan(settings->rtlOriginalAltitude(sysId)), TestTimeout::longMs());
}

UT_REGISTER_TEST(FleetRtlLayersTest, TestLabel::Integration, TestLabel::Vehicle)
