#include "FleetMessageModelTest.h"

#include <QtCore/QRegularExpression>
#include <QtTest/QSignalSpy>

#include "FleetMessageFilterModel.h"
#include "FleetMessageModel.h"
#include "MockLink.h"
#include "MultiVehicleManager.h"
#include "QmlObjectListModel.h"
#include "Vehicle.h"

namespace {

QVariant messageCell(const QAbstractItemModel* model, int row, int role)
{
    return model->data(model->index(row, 0), role);
}

}  // namespace

bool FleetMessageModelTest::_connectTwoVehicles(Vehicle*& first, Vehicle*& second)
{
    first = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    second = _connectVehicle(MAV_AUTOPILOT_ARDUPILOTMEGA);
    if (!first || !second) {
        return false;
    }

    // The counts in the tests are valid from here on
    MultiVehicleManager::instance()->fleetMessages()->reset();
    return true;
}

void FleetMessageModelTest::_send(Vehicle* vehicle, MAV_SEVERITY severity, const QString& text)
{
    _link(vehicle)->sendStatusTextMessage(severity, text);
}

void FleetMessageModelTest::_testCollectsNewestFirst()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("fleet one"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 1, TestTimeout::longMs());
    _send(v2, MAV_SEVERITY_ERROR, QStringLiteral("fleet two"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 2, TestTimeout::longMs());

    QCOMPARE(messageCell(model, 0, FleetMessageModel::VehicleIdRole).toUInt(), v2->id());
    QCOMPARE(messageCell(model, 0, FleetMessageModel::SeverityRole).toInt(), int(MAV_SEVERITY_ERROR));
    QCOMPARE(messageCell(model, 0, FleetMessageModel::TextRole).toString(), QStringLiteral("fleet two"));
    QCOMPARE(messageCell(model, 1, FleetMessageModel::VehicleIdRole).toUInt(), v1->id());
    QCOMPARE(messageCell(model, 1, FleetMessageModel::TextRole).toString(), QStringLiteral("fleet one"));
    QVERIFY(QRegularExpression(QStringLiteral("^\\d{2}:\\d{2}:\\d{2}$"))
                .match(messageCell(model, 0, FleetMessageModel::TimeRole).toString())
                .hasMatch());
}

void FleetMessageModelTest::_testVehicleSummaries()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("w1"));
    _send(v1, MAV_SEVERITY_ERROR, QStringLiteral("e1"));
    _send(v1, MAV_SEVERITY_INFO, QStringLiteral("i1"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 3, TestTimeout::longMs());

    const QVariantList summaries = model->vehicleSummaries();
    QCOMPARE(summaries.size(), 2);

    QList<int> expectedIds = {int(v1->id()), int(v2->id())};
    std::sort(expectedIds.begin(), expectedIds.end());
    QCOMPARE(summaries.at(0).toMap().value(QStringLiteral("vehicleId")).toInt(), expectedIds.at(0));
    QCOMPARE(summaries.at(1).toMap().value(QStringLiteral("vehicleId")).toInt(), expectedIds.at(1));
    QCOMPARE(model->knownVehicleIds(), expectedIds);

    const int v1Index = (expectedIds.at(0) == int(v1->id())) ? 0 : 1;
    const QVariantMap withMessages = summaries.at(v1Index).toMap();
    const QVariantMap withoutMessages = summaries.at(1 - v1Index).toMap();
    QCOMPARE(withMessages.value(QStringLiteral("total")).toInt(), 3);
    QCOMPARE(withMessages.value(QStringLiteral("warnings")).toInt(), 1);
    QCOMPARE(withMessages.value(QStringLiteral("errors")).toInt(), 1);
    QCOMPARE(withoutMessages.value(QStringLiteral("total")).toInt(), 0);
    QCOMPARE(withoutMessages.value(QStringLiteral("warnings")).toInt(), 0);
    QCOMPARE(withoutMessages.value(QStringLiteral("errors")).toInt(), 0);
}

void FleetMessageModelTest::_testFilterByVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("from one"));
    _send(v2, MAV_SEVERITY_WARNING, QStringLiteral("from two"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 2, TestTimeout::longMs());

    FleetMessageFilterModel f;
    QSignalSpy spy(&f, &FleetMessageFilterModel::hiddenVehicleIdsChanged);
    QCOMPARE(f.count(), 2);

    f.setVehicleShown(int(v1->id()), false);
    QCOMPARE(f.count(), 1);
    QCOMPARE(f.hiddenVehicleIds(), QList<int>{int(v1->id())});
    QCOMPARE(spy.count(), 1);
    QVERIFY(!f.vehicleShown(int(v1->id())));
    QCOMPARE(messageCell(&f, 0, FleetMessageModel::VehicleIdRole).toUInt(), v2->id());

    f.showOnlyVehicle(int(v1->id()));
    QCOMPARE(f.count(), 1);
    QCOMPARE(messageCell(&f, 0, FleetMessageModel::VehicleIdRole).toUInt(), v1->id());

    f.showAllVehicles();
    QCOMPARE(f.count(), 2);
    QVERIFY(f.hiddenVehicleIds().isEmpty());

    f.setVehicleShown(int(v2->id()), false);
    f.setVehicleId(int(v2->id()));
    QCOMPARE(f.count(), 1);
    QCOMPARE(messageCell(&f, 0, FleetMessageModel::VehicleIdRole).toUInt(), v2->id());
}

void FleetMessageModelTest::_testFilterBySeverityAndText()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_ERROR, QStringLiteral("Compass bad"));
    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("GPS glitch"));
    _send(v1, MAV_SEVERITY_INFO, QStringLiteral("EKF ok"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 3, TestTimeout::longMs());

    FleetMessageFilterModel f;
    f.setMaxSeverity(5);
    QCOMPARE(f.count(), 2);
    f.setMaxSeverity(3);
    QCOMPARE(f.count(), 1);
    QCOMPARE(messageCell(&f, 0, FleetMessageModel::TextRole).toString(), QStringLiteral("Compass bad"));
    f.setMaxSeverity(7);
    QCOMPARE(f.count(), 3);

    f.setTextFilter(QStringLiteral("gps"));
    QCOMPARE(f.count(), 1);
    QCOMPARE(messageCell(&f, 0, FleetMessageModel::TextRole).toString(), QStringLiteral("GPS glitch"));
    f.setTextFilter(QString());
    QCOMPARE(f.count(), 3);
}

void FleetMessageModelTest::_testFilterByTextUsesPlainText()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("a < b & c"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 1, TestTimeout::longMs());

    FleetMessageFilterModel f;
    f.setTextFilter(QStringLiteral("a < b & c"));
    QCOMPARE(f.count(), 1);
    f.setTextFilter(QStringLiteral("&lt;"));
    QCOMPARE(f.count(), 0);
    f.setTextFilter(QStringLiteral("&amp;"));
    QCOMPARE(f.count(), 0);
}

void FleetMessageModelTest::_testClearAllClearsVehicles()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("from one"));
    _send(v2, MAV_SEVERITY_WARNING, QStringLiteral("from two"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 2, TestTimeout::longMs());
    QVERIFY(!v1->formattedMessages().isEmpty());

    model->clearAll();
    QCOMPARE(model->count(), 0);
    QVERIFY(v1->formattedMessages().isEmpty());
    QVERIFY(v2->formattedMessages().isEmpty());
}

void FleetMessageModelTest::_testClearVehicleClearsOnlyThatVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("from one"));
    _send(v2, MAV_SEVERITY_WARNING, QStringLiteral("from two"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 2, TestTimeout::longMs());
    QVERIFY(!v2->formattedMessages().isEmpty());

    QSignalSpy summaries(model, &FleetMessageModel::vehicleSummariesChanged);
    model->clearVehicle(int(v1->id()));
    QCOMPARE(model->count(), 1);
    QCOMPARE(messageCell(model, 0, FleetMessageModel::VehicleIdRole).toUInt(), v2->id());
    QVERIFY(v1->formattedMessages().isEmpty());
    QVERIFY(!v2->formattedMessages().isEmpty());
    QVERIFY(summaries.count() >= 1);
}

void FleetMessageModelTest::_testResetKeepsVehicleListsAndShowsAll()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("from one"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 1, TestTimeout::longMs());

    FleetMessageFilterModel f;
    f.setVehicleShown(int(v2->id()), false);
    QCOMPARE(f.hiddenVehicleIds().size(), 1);

    model->reset();
    QCOMPARE(model->count(), 0);
    QVERIFY(f.hiddenVehicleIds().isEmpty());
    QVERIFY(!v1->formattedMessages().isEmpty());
}

void FleetMessageModelTest::_testHtmlIsEscaped()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("<b>x</b> & y"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 1, TestTimeout::longMs());
    QCOMPARE(messageCell(model, 0, FleetMessageModel::TextRole).toString(),
             QStringLiteral("&lt;b&gt;x&lt;/b&gt; &amp; y"));
    QCOMPARE(messageCell(model, 0, FleetMessageModel::PlainTextRole).toString(), QStringLiteral("<b>x</b> & y"));
}

void FleetMessageModelTest::_testKeepsMessagesOfRemovedVehicle()
{
    if (!apmFirmwareSupported()) {
        QSKIP("ArduPilot firmware not supported");
    }

    Vehicle* v1 = nullptr;
    Vehicle* v2 = nullptr;
    QVERIFY(_connectTwoVehicles(v1, v2));
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();

    _send(v1, MAV_SEVERITY_WARNING, QStringLiteral("from one"));
    QTRY_COMPARE_WITH_TIMEOUT(model->count(), 1, TestTimeout::longMs());

    const int removedId = int(v1->id());
    _link(v1)->disconnect();
    QTRY_COMPARE_WITH_TIMEOUT(MultiVehicleManager::instance()->vehicles()->count(), 1, TestTimeout::longMs());
    QCOMPARE(model->count(), 1);
    QVERIFY(model->knownVehicleIds().contains(removedId));
}

void FleetMessageModelTest::_testCapsAtMaxMessages()
{
    FleetMessageModel* const model = MultiVehicleManager::instance()->fleetMessages();
    QCOMPARE(model->count(), 0);

    for (int i = 1; i <= FleetMessageModel::kMaxMessages + 1; i++) {
        model->appendForTest(7, MAV_SEVERITY_INFO, QStringLiteral("m%1").arg(i));
    }

    QCOMPARE(model->count(), FleetMessageModel::kMaxMessages);
    QCOMPARE(messageCell(model, 0, FleetMessageModel::TextRole).toString(),
             QStringLiteral("m%1").arg(FleetMessageModel::kMaxMessages + 1));
    QCOMPARE(messageCell(model, FleetMessageModel::kMaxMessages - 1, FleetMessageModel::TextRole).toString(),
             QStringLiteral("m2"));
}

UT_REGISTER_TEST(FleetMessageModelTest, TestLabel::Integration, TestLabel::Vehicle)
