#pragma once

#include <functional>

#include <QtCore/QMap>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>

#include "VehicleConfigUITestBase.h"

class MockLink;
class QQuickItem;
class QQuickWindow;
class Vehicle;

/// UI test for the fleet tools of phase 2: the Go/No-Go board, fleet parameter profiles in the compare tab, the fleet
/// fence and rally panel of the Plan view, and Restart All and the fleet logs and operator log windows, which open from
/// the Fleet view.
class FleetToolsUITest : public VehicleConfigUITestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testGoNoGoWindow();
    void _testProfileCompareAndApply();
    void _testFleetGeoFromPlan();
    void _testFleetLogsWindow();
    void _testRestartAllFromFleetView();

private:
    void runWithMockLink(const std::function<MockLink*()>& factory,
                         const std::function<void(QPointer<MockLink>, Vehicle*)>& body);

    /// Connects another ArduCopter MockLink next to the vehicles already connected and waits until its vehicle is
    /// ready. Check QTest::currentTestFailed() on return.
    void _connectExtraVehicle(QPointer<MockLink>& linkOut, Vehicle*& vehicleOut);

    /// Disconnects the link of _connectExtraVehicle() and waits until \a remainingCount vehicles are left.
    void _disconnectExtraVehicle(const QPointer<MockLink>& link, int remainingCount);

    /// Text of the visible item with \a objectName in the main window, or an empty string while it is hidden.
    QString _visibleItemText(const QString& objectName);

    /// Every text found in \a item and its descendants.
    static QStringList _descendantTexts(const QQuickItem* item);

    /// The top-level window with \a objectName, or null while it does not exist.
    static QQuickWindow* _topLevelWindow(const QString& objectName);

    /// The visible item with \a objectName in \a window; null after \a timeoutMs otherwise.
    QQuickItem* _windowItem(QQuickWindow* window, const QString& objectName, int timeoutMs = 0);

    /// Clicks the middle of \a item with the mouse, inside the window that shows it.
    static void _clickWindowItem(QQuickWindow* window, QQuickItem* item);

    /// Opens Configure > Parameters and waits for the parameter editor.
    void _openParameterEditor();

    /// Opens the Fleet view from the main menu unless it is shown, then clicks its side menu item
    /// "fleetView_nav_<key>". Returns false after recording a test failure.
    bool _openFleetSection(const QString& key);

    QMap<QString, QVariant> _savedSettingsKeys;
    QMap<QString, QVariant> _savedGlobalKeys;
    QString _savedProfile;
    QVariant _savedAttempts;
    QVariant _savedInterval;
};
