#include "FleetParameterProfilesTest.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QRegularExpression>
#include <QtCore/QTextStream>
#include <QtTest/QSignalSpy>

#include "Fact.h"
#include "FleetParameterCompareModel.h"
#include "FleetParameterController.h"
#include "FleetParameterProfiles.h"
#include "ParameterManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

namespace {

using CellState = FleetParameterCompareModel::CellState;

FleetProfileApplyVehicle* applyVehicleAt(FleetProfileApplyController& controller, int index)
{
    return qobject_cast<FleetProfileApplyVehicle*>(controller.vehicles()->get(index));
}

QVariant entryValue(const QList<FleetParameterProfiles::Entry>& entries, const QString& name)
{
    for (const FleetParameterProfiles::Entry& entry : entries) {
        if (entry.name == name) {
            return entry.rawValue;
        }
    }
    return {};
}

}  // namespace

void FleetParameterProfilesTest::init()
{
    FleetTestBase::init();

    // A write the vehicle never answers makes the ParameterManager time out, refresh the parameter and report both
    ignoreLogMessage("Utilities.QGCStateMachine", QtWarningMsg,
                     QRegularExpression(QStringLiteral("Timeout \"(ParameterManager )?PARAM_(SET|REQUEST_READ):")));
    ignoreLogMessage("Utilities.QGCStateMachine", QtWarningMsg,
                     QRegularExpression(QStringLiteral("No active link available to send MAVLink message "
                                                       "\"(ParameterManager )?PARAM_(SET|REQUEST_READ):")));

    QVERIFY(_directory.isValid());
    FleetParameterProfiles::instance()->setProfileDirectoryForTest(_directory.path());
}

void FleetParameterProfilesTest::cleanup()
{
    const QStringList files = QDir(_directory.path()).entryList({QStringLiteral("*.json")}, QDir::Files);
    for (const QString& file : files) {
        QFile::remove(_directory.filePath(file));
    }
    FleetParameterProfiles::instance()->setProfileDirectoryForTest(QString());
    FleetTestBase::cleanup();
}

Fact* FleetParameterProfilesTest::_parameter(Vehicle* vehicle, const QString& name)
{
    return vehicle->parameterManager()->getParameter(ParameterManager::defaultComponentId, name);
}

void FleetParameterProfilesTest::_setAndConfirm(Vehicle* vehicle, const QString& name, double value)
{
    Fact* const fact = _parameter(vehicle, name);
    QSignalSpy confirmed(vehicle->parameterManager(), &ParameterManager::_paramSetSuccess);
    fact->setRawValue(value);
    QVERIFY(confirmed.wait(TestTimeout::longMs()));
    QCOMPARE(fact->rawValue().toDouble(), value);
}

void FleetParameterProfilesTest::_testCreateFromVehicleSkipsExclusions()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);

    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();
    QCOMPARE(profiles->createFromVehicle(QStringLiteral("Survey"), a), QString());
    QCOMPARE(profiles->profiles(), QStringList{QStringLiteral("Survey")});
    QVERIFY(QFile::exists(_directory.filePath(QStringLiteral("Survey.json"))));

    const QList<FleetParameterProfiles::Entry> entries = profiles->entries(QStringLiteral("Survey"), 1);
    QVERIFY(!entries.isEmpty());
    bool foundWpSpd = false;
    for (const FleetParameterProfiles::Entry& entry : entries) {
        QVERIFY2(!profiles->isExcluded(entry.name), qPrintable(entry.name));
        if (entry.name == QStringLiteral("WP_SPD")) {
            foundWpSpd = true;
            QCOMPARE(entry.rawValue.toDouble(), _parameter(a, QStringLiteral("WP_SPD"))->rawValue().toDouble());
            QCOMPARE(entry.rawUnits, _parameter(a, QStringLiteral("WP_SPD"))->rawUnits());
        }
    }
    QVERIFY(foundWpSpd);
    QVERIFY(!entryValue(entries, QStringLiteral("SYSID_THISMAV")).isValid());
    QVERIFY(!entryValue(entries, QStringLiteral("COMPASS_OFS_X")).isValid());

    const QVariantMap info = profiles->info(QStringLiteral("Survey"));
    QCOMPARE(info.value(QStringLiteral("firmware")).toString(), QStringLiteral("ArduCopter 4.7.0"));
    QVERIFY(info.value(QStringLiteral("autopilotCount")).toInt() > 0);
    QCOMPARE(info.value(QStringLiteral("sbcCount")).toInt(), 0);

    QVERIFY(!profiles->createFromVehicle(QStringLiteral("Survey"), a).isEmpty());
    QVERIFY(!profiles->createFromVehicle(QStringLiteral("a/b"), a).isEmpty());
    QVERIFY(!profiles->createFromVehicle(QString(), a).isEmpty());
}

void FleetParameterProfilesTest::_testImportAndExportParams()
{
    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();

    const QString qgcFile = _directory.filePath(QStringLiteral("qgc.params"));
    {
        QFile file(qgcFile);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream stream(&file);
        stream << "# comment\n"
               << "1\t1\tWP_SPD\t8\t9\n"
               << "1\t191\tBSW_MODE\t2\t6\n";
    }
    QCOMPARE(profiles->importParamsFile(QStringLiteral("Imp"), qgcFile), QString());
    const QList<FleetParameterProfiles::Entry> autopilot = profiles->entries(QStringLiteral("Imp"), 1);
    QCOMPARE(autopilot.size(), 1);
    QCOMPARE(autopilot.first().name, QStringLiteral("WP_SPD"));
    QCOMPARE(autopilot.first().rawValue.toDouble(), 8.0);
    const QList<FleetParameterProfiles::Entry> sbc = profiles->entries(QStringLiteral("Imp"), 191);
    QCOMPARE(sbc.size(), 1);
    QCOMPARE(sbc.first().name, QStringLiteral("BSW_MODE"));
    QCOMPARE(sbc.first().rawValue.toInt(), 2);

    const QString missionPlannerFile = _directory.filePath(QStringLiteral("mp.param"));
    {
        QFile file(missionPlannerFile);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream stream(&file);
        stream << "WP_SPD,7.5\n";
    }
    QCOMPARE(profiles->importParamsFile(QStringLiteral("MP"), missionPlannerFile), QString());
    QCOMPARE(entryValue(profiles->entries(QStringLiteral("MP"), 1), QStringLiteral("WP_SPD")).toDouble(), 7.5);

    const QString exported = _directory.filePath(QStringLiteral("out.params"));
    QCOMPARE(profiles->exportParamsFile(QStringLiteral("Imp"), exported), QString());
    QFile file(exported);
    QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(file.readAll());
    QVERIFY(text.contains(QStringLiteral("# BeSwarm profile Imp")));
    QVERIFY(text.contains(QStringLiteral("WP_SPD")));

    QVERIFY(!profiles->importParamsFile(QStringLiteral("Imp"), qgcFile).isEmpty());
    QVERIFY(
        !profiles->importParamsFile(QStringLiteral("None"), _directory.filePath(QStringLiteral("missing"))).isEmpty());

    QCOMPARE(profiles->rename(QStringLiteral("Imp"), QStringLiteral("Renamed")), QString());
    QVERIFY(profiles->profiles().contains(QStringLiteral("Renamed")));
    QVERIFY(!profiles->profiles().contains(QStringLiteral("Imp")));
    profiles->remove(QStringLiteral("Renamed"));
    QVERIFY(!profiles->profiles().contains(QStringLiteral("Renamed")));
}

void FleetParameterProfilesTest::_testDifferenceCount()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();
    QCOMPARE(profiles->createFromVehicle(QStringLiteral("P"), a), QString());
    QCOMPARE(profiles->differenceCount(QStringLiteral("P"), b), 0);

    _setAndConfirm(b, QStringLiteral("WP_SPD"), 12.0);
    QCOMPARE(profiles->differenceCount(QStringLiteral("P"), b), 1);
}

void FleetParameterProfilesTest::_testApplyProfile()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    const double wpSpd = _parameter(a, QStringLiteral("WP_SPD"))->rawValue().toDouble();
    const double wpAcc = _parameter(a, QStringLiteral("WP_ACC"))->rawValue().toDouble();

    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();
    QCOMPARE(profiles->createFromVehicle(QStringLiteral("P"), a), QString());
    _setAndConfirm(b, QStringLiteral("WP_SPD"), wpSpd + 2);
    _setAndConfirm(b, QStringLiteral("WP_ACC"), wpAcc + 1);

    FleetProfileApplyController controller;
    QSignalSpy finished(&controller, &FleetProfileApplyController::finished);
    controller.prepare(QStringLiteral("P"));
    QCOMPARE(controller.vehicles()->count(), 2);

    FleetProfileApplyVehicle* const applyA = applyVehicleAt(controller, 0);
    FleetProfileApplyVehicle* const applyB = applyVehicleAt(controller, 1);
    QVERIFY(applyA && applyB);
    QCOMPARE(applyA->vehicleId(), static_cast<int>(a->id()));
    QCOMPARE(applyA->changes().size(), 0);
    QVERIFY(!applyA->selected());
    QCOMPARE(applyB->changes().size(), 2);
    QVERIFY(applyB->selected());
    QCOMPARE(controller.selectedChanges(), 2);
    QCOMPARE(controller.selectedVehicles(), 1);

    expectAppMessage(QRegularExpression(QStringLiteral("Profile .{1,2}P.{1,2}: 2 of 2 values set on 1 vehicles\\.")));
    controller.apply();
    QTRY_COMPARE_WITH_TIMEOUT(finished.count(), 1, TestTimeout::longMs());
    QCOMPARE(finished[0][0].toInt(), 2);
    QCOMPARE(finished[0][1].toInt(), 0);
    QCOMPARE(_parameter(b, QStringLiteral("WP_SPD"))->rawValue().toDouble(), wpSpd);
    QCOMPARE(_parameter(b, QStringLiteral("WP_ACC"))->rawValue().toDouble(), wpAcc);
    verifyExpectedLogMessage();
}

void FleetParameterProfilesTest::_testCompareWithProfile()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);
    Vehicle* const b = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(b);

    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();
    QCOMPARE(profiles->createFromVehicle(QStringLiteral("P"), a), QString());
    _setAndConfirm(b, QStringLiteral("WP_SPD"), 12.0);

    FleetParameterCompareModel model;
    model.setSourceVehicle(a);
    model.setProfileName(QStringLiteral("P"));
    model.setSearchText(QStringLiteral("WP_SPD"));
    QTRY_VERIFY_WITH_TIMEOUT(model.count() >= 1, TestTimeout::longMs());
    int wpSpdRow = -1;
    for (int row = 0; row < model.count(); row++) {
        if (model.data(model.index(row, 0), FleetParameterCompareModel::NameRole).toString() ==
            QStringLiteral("WP_SPD")) {
            wpSpdRow = row;
        }
    }
    QVERIFY(wpSpdRow >= 0);

    const QVariantList columns = model.columns();
    QCOMPARE(columns.size(), 2);
    int aColumn = -1;
    int bColumn = -1;
    for (int i = 0; i < columns.size(); i++) {
        const int vehicleId = columns.at(i).toMap().value(QStringLiteral("vehicleId")).toInt();
        if (vehicleId == static_cast<int>(a->id())) {
            aColumn = i;
        } else if (vehicleId == static_cast<int>(b->id())) {
            bColumn = i;
        }
    }
    QVERIFY((aColumn >= 0) && (bColumn >= 0));
    QCOMPARE(columns.at(bColumn).toMap().value(QStringLiteral("differences")).toInt(), 1);
    QCOMPARE(columns.at(aColumn).toMap().value(QStringLiteral("differences")).toInt(), 0);

    // Against a profile every vehicle is a column, the one on screen too
    QCOMPARE(model.fact(wpSpdRow, static_cast<int>(a->id())), _parameter(a, QStringLiteral("WP_SPD")));
    QCOMPARE(model.fact(wpSpdRow, static_cast<int>(b->id())), _parameter(b, QStringLiteral("WP_SPD")));

    const QVariantList cells = model.data(model.index(wpSpdRow, 0), FleetParameterCompareModel::CellsRole).toList();
    QCOMPARE(cells.at(bColumn).toMap().value(QStringLiteral("state")).toInt(), static_cast<int>(CellState::Different));
    QCOMPARE(cells.at(aColumn).toMap().value(QStringLiteral("state")).toInt(), static_cast<int>(CellState::Same));
}

void FleetParameterProfilesTest::_testImportedOldNamesAreNotApplied()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* const a = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    QVERIFY(a);

    // A file from an ArduCopter 4.6: the speeds and RTL_ALT are in centimeters there, and a .params file says nothing
    // about units
    const QString oldFile = _directory.filePath(QStringLiteral("old.param"));
    {
        QFile file(oldFile);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream stream(&file);
        stream << "RTL_ALT,1500\nWPNAV_SPEED,1500\nWP_ACC,3\n";
    }
    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();
    QCOMPARE(profiles->importParamsFile(QStringLiteral("Old"), oldFile), QString());

    const QList<FleetParameterProfiles::Entry> entries = profiles->entries(QStringLiteral("Old"), 1);
    QCOMPARE(entries.size(), 3);
    for (const FleetParameterProfiles::Entry& entry : entries) {
        const QString vehicleName = FleetParameterController::resolveParameterName(a, 1, entry.name);
        const FleetParameterProfiles::Resolution resolution = FleetParameterProfiles::resolveEntry(a, entry);
        if (entry.name == QStringLiteral("RTL_ALT")) {
            // RTL_ALT_M is excluded, and the old name must not get around that
            QCOMPARE(vehicleName, QStringLiteral("RTL_ALT_M"));
            QCOMPARE(resolution.status, FleetParameterProfiles::Resolution::Status::NotApplicable);
            QCOMPARE(resolution.reason, QStringLiteral("Excluded from profiles"));
        } else if (entry.name == QStringLiteral("WPNAV_SPEED")) {
            QCOMPARE(vehicleName, QStringLiteral("WP_SPD"));
            QCOMPARE(resolution.status, FleetParameterProfiles::Resolution::Status::NotApplicable);
            QCOMPARE(resolution.reason, QStringLiteral("Renamed parameter with unknown units"));
        } else {
            QCOMPARE(vehicleName, entry.name);
            QVERIFY(resolution.status != FleetParameterProfiles::Resolution::Status::NotApplicable);
        }
    }

    FleetProfileApplyController controller;
    controller.prepare(QStringLiteral("Old"));
    FleetProfileApplyVehicle* const apply = applyVehicleAt(controller, 0);
    QVERIFY(apply);
    for (const QVariant& change : apply->changes()) {
        const QString name = change.toMap().value(QStringLiteral("name")).toString();
        QVERIFY2((name != QStringLiteral("RTL_ALT_M")) && (name != QStringLiteral("WP_SPD")), qPrintable(name));
    }
    QCOMPARE(apply->notApplicable().size(), 2);
}

void FleetParameterProfilesTest::_testProfileIsReadOnce()
{
    FleetParameterProfiles* const profiles = FleetParameterProfiles::instance();
    const QString file = _directory.filePath(QStringLiteral("p.params"));
    {
        QFile out(file);
        QVERIFY(out.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream stream(&out);
        stream << "WP_SPD,7\n";
    }
    QCOMPARE(profiles->importParamsFile(QStringLiteral("P"), file), QString());
    QCOMPARE(entryValue(profiles->entries(QStringLiteral("P"), 1), QStringLiteral("WP_SPD")).toDouble(), 7.0);

    // The analysed profile stays in memory: what changes on disk behind the program's back is not read again
    const QString path = _directory.filePath(QStringLiteral("P.json"));
    QFile json(path);
    QVERIFY(json.open(QIODevice::ReadOnly));
    const QByteArray content = json.readAll();
    json.close();
    QVERIFY(json.open(QIODevice::WriteOnly | QIODevice::Truncate));
    json.write(QByteArray(content).replace("7", "9"));
    json.close();
    QCOMPARE(entryValue(profiles->entries(QStringLiteral("P"), 1), QStringLiteral("WP_SPD")).toDouble(), 7.0);

    // Renaming (and creating, importing and removing) makes the profiles load again
    QCOMPARE(profiles->rename(QStringLiteral("P"), QStringLiteral("Q")), QString());
    QCOMPARE(entryValue(profiles->entries(QStringLiteral("Q"), 1), QStringLiteral("WP_SPD")).toDouble(), 9.0);
    profiles->remove(QStringLiteral("Q"));
    QVERIFY(profiles->entries(QStringLiteral("Q"), 1).isEmpty());
}

UT_REGISTER_TEST(FleetParameterProfilesTest, TestLabel::Integration, TestLabel::Vehicle)
