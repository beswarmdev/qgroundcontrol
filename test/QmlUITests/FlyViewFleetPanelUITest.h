#pragma once

#include <QtCore/QPointer>
#include <QtCore/QStringList>
#include <QtCore/QVariant>

#include "QmlUITestBase.h"

class MockLink;
class QGeoCoordinate;
class QQuickItem;
class Vehicle;

/// UI test for the Fly View fleet panel: vehicle list with link status, readiness pill and reason balloon, mute
/// buttons, firmware labels, persisted collapse state, the order and texts of the command rows, RTL ALL and TAKEOFF ALL
/// sending at once, LAND ALL, REBOOT ALL, HOLD ALL, Mode for ALL and START MISSION ALL waiting for the confirmation
/// overlay in the middle of the screen, FORCE ARM ALL choosing its vehicles, the editable resend fields, the Cards and
/// Table layouts with whole texts in the table, the mode list reaching every mode, the shortcut to the Fleet view, and
/// the layout next to the multi-vehicle panel, where every row stays inside the panel.
class FlyViewFleetPanelUITest : public QmlUITestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testPanelListsVehiclesAndCollapses();
    void _testRtlAllSendsWithoutConfirmation();
    void _testLandAllConfirmsInCenterOverlay();
    void _testLandOverlayCancelSendsNothing();
    void _testTakeoffAllSendsWithoutConfirmation();
    void _testRebootNeedsTwoConfirmations();
    void _testResendFieldsEditSettings();
    void _testConfirmOverlayClosesWhenFleetEmpty();
    void _testFleetPanelLayoutWithMultiVehiclePanel();
    void _testFleetPanelStaysBelowCameraControls();
    void _testFleetPanelShowsTwoVehiclesWithoutMultiVehiclePanel();
    void _testActionButtonsStayPutWhileRetrying();
    void _testPanelIsScaledUp();
    void _testCommandRows();
    void _testHoldConfirm();
    void _testModeRow();
    void _testModeComboReachesEveryMode();
    void _testStartMissionConfirm();
    void _testTableLayout();
    void _testTableShowsWholeTexts();
    void _testOpenFleetView();
    void _testArmablePillFollowsReadiness();
    void _testArmReasonBalloon();
    void _testMuteButtonsMuteChosenVehicles();
    void _testFirmwareLabelsAndWarnings();
    void _testForceArmChoosesVehicles();

private:
    void runWithMockLink(const std::function<MockLink*()>& factory,
                         const std::function<void(QPointer<MockLink>, Vehicle*)>& body);

    /// Text of the visible item with \a objectName, or an empty string while the item is hidden or missing.
    QString _visibleItemText(const QString& objectName);

    /// \a propertyName of the visible item with \a objectName, or an invalid QVariant while the item is hidden or
    /// missing.
    QVariant _visibleItemProperty(const QString& objectName, const char* propertyName);

    /// Every text found in \a item and its descendants.
    static QStringList _descendantTexts(const QQuickItem* item);

    /// objectName of a per-vehicle panel item, such as "fleetCommandStatus_<id>".
    static QString _vehicleObjectName(const QString& prefix, const Vehicle* vehicle);

    /// Connects a second ArduCopter MockLink next to the active vehicle and waits until its vehicle is ready.
    /// Check QTest::currentTestFailed() on return.
    void _connectSecondArduCopter(QPointer<MockLink>& linkOut, Vehicle*& vehicleOut);

    /// Disconnects the link of _connectSecondArduCopter() and waits for the fleet to shrink back to one vehicle.
    void _disconnectSecondArduCopter(const QPointer<MockLink>& link);

    /// Takeoff makes the vehicle airborne, which creates QGCPressure and warns on hosts without a pressure backend.
    void _ignorePressureSensorNoise();

    /// Uploads a takeoff and one waypoint near \a home to \a vehicle and waits until the vehicle has them.
    void _writeMission(Vehicle* vehicle, const QGeoCoordinate& home);

    /// The confirmation overlay shows \a outcome in the row of \a vehicle.
    bool _confirmRowSays(const Vehicle* vehicle, const QString& outcome);

    QVariant _savedAttempts;
    QVariant _savedInterval;
};
