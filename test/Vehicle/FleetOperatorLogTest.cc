#include "FleetOperatorLogTest.h"

#include <QtCore/QDate>
#include <QtCore/QFile>
#include <QtCore/QRegularExpression>
#include <QtTest/QSignalSpy>

#include "Fact.h"
#include "FleetCommandController.h"
#include "FleetOperatorLog.h"
#include "FlyViewSettings.h"
#include "SettingsManager.h"
#include "Vehicle.h"

void FleetOperatorLogTest::init()
{
    FleetTestBase::init();

    QVERIFY(_directory.isValid());
    FleetOperatorLog::instance()->setDirectoryForTest(_directory.path());
    _savedAttempts = SettingsManager::instance()->flyViewSettings()->fleetCommandAttempts()->rawValue();
    SettingsManager::instance()->flyViewSettings()->fleetCommandAttempts()->setRawValue(1);
}

void FleetOperatorLogTest::cleanup()
{
    SettingsManager::instance()->flyViewSettings()->fleetCommandAttempts()->setRawValue(_savedAttempts);
    FleetOperatorLog::instance()->setDirectoryForTest(QString());
    FleetTestBase::cleanup();
}

QString FleetOperatorLogTest::_todayFile() const
{
    return _directory.filePath(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")) + QStringLiteral(".csv"));
}

void FleetOperatorLogTest::_testRecordWritesCsv()
{
    FleetOperatorLog* const log = FleetOperatorLog::instance();
    const int before = log->count();
    QSignalSpy counted(log, &FleetOperatorLog::countChanged);

    log->record(QStringLiteral("RTL"), {1, 2}, QStringLiteral("2 of 2 confirmed"));
    QCOMPARE(log->count(), before + 1);
    QCOMPARE(counted.count(), 1);
    QCOMPARE(log->data(log->index(before), FleetOperatorLog::ActionRole).toString(), QStringLiteral("RTL"));
    QCOMPARE(log->data(log->index(before), FleetOperatorLog::VehiclesRole).toString(), QStringLiteral("1, 2"));

    log->record(QStringLiteral("Set X = a;b"), {}, QStringLiteral("ok"));
    QCOMPARE(log->data(log->index(before + 1), FleetOperatorLog::VehiclesRole).toString(), QStringLiteral("fleet"));

    QFile file(_todayFile());
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QCOMPARE(lines.size(), 2);
    QVERIFY(lines.at(0).endsWith(QStringLiteral(";RTL;1 2;2 of 2 confirmed")));
    QVERIFY(lines.at(1).endsWith(QStringLiteral(";\"Set X = a;b\";;ok")));

    const QString exported = _directory.filePath(QStringLiteral("copy.csv"));
    QCOMPARE(log->exportCsv(exported), QString());
    QVERIFY(QFile::exists(exported));
}

void FleetOperatorLogTest::_testFleetCommandIsRecorded()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, true);
    QVERIFY(a);

    FleetOperatorLog* const log = FleetOperatorLog::instance();
    const int before = log->count();

    FleetCommandController controller;
    QSignalSpy finished(&controller, &FleetCommandController::finished);
    controller.rtlAll();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, TestTimeout::longMs());

    QCOMPARE(log->count(), before + 1);
    QCOMPARE(log->data(log->index(before), FleetOperatorLog::ActionRole).toString(), QStringLiteral("RTL"));
    QCOMPARE(log->data(log->index(before), FleetOperatorLog::VehiclesRole).toString(), QString::number(a->id()));
    QCOMPARE(log->data(log->index(before), FleetOperatorLog::ResultRole).toString(),
             QStringLiteral("1 of 1 confirmed"));
}

QString FleetOperatorLogTest::_resultOf(const QString& action, int fromRow)
{
    const FleetOperatorLog* const log = FleetOperatorLog::instance();
    for (int row = fromRow; row < log->count(); row++) {
        if (log->data(log->index(row), FleetOperatorLog::ActionRole).toString() == action) {
            return log->data(log->index(row), FleetOperatorLog::ResultRole).toString();
        }
    }
    return QStringLiteral("<not recorded>");
}

void FleetOperatorLogTest::_testReplacedAndStoppedCommandsAreRecorded()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    // Commands that replace each other reach vehicles whose first mode change is still waiting for its ack
    ignoreLogMessage("API.QGCApplication.AppMessage", QtDebugMsg,
                     QRegularExpression(QStringLiteral("Unable to send command: Waiting on previous response")));
    QVERIFY(_connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, true));
    QVERIFY(_connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA, true));

    const int before = FleetOperatorLog::instance()->count();
    const QString landAction = QStringLiteral("Land (one by one, 5 s)");

    // The second vehicle waits for its turn, so the command is still running
    FleetCommandController controller;
    controller.setStaggerIntervalMs(5000);
    controller.landAll();
    QVERIFY(controller.busy());
    controller.rtlAll();
    QCOMPARE(_resultOf(landAction, before), QStringLiteral("replaced by RTL"));

    const int afterReplace = FleetOperatorLog::instance()->count();
    controller.landAll();
    QVERIFY(controller.busy());
    controller.cancel();
    QCOMPARE(_resultOf(landAction, afterReplace), QStringLiteral("stopped"));

    const int afterStop = FleetOperatorLog::instance()->count();
    controller.landAll();
    QVERIFY(controller.busy());
    controller.cancelForRestart();
    QCOMPARE(_resultOf(landAction, afterStop), QStringLiteral("stopped by Restart All"));
    QCOMPARE(controller.activeCommand(), FleetCommandController::Command::None);
    QVERIFY(controller.vehicleStatus().isEmpty());
}

UT_REGISTER_TEST(FleetOperatorLogTest, TestLabel::Integration, TestLabel::Vehicle)
