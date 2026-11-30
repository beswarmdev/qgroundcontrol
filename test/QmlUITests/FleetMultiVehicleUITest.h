#pragma once

#include <functional>

#include <QtCore/QList>
#include <QtCore/QPointer>
#include <QtCore/QVariant>

#include "VehicleConfigUITestBase.h"

class MockLink;
class QAbstractItemModel;
class QQuickItem;
class QQuickWindow;
class Vehicle;

/// UI test for the multi-vehicle tools: the fleet messages window (both tabs, filters and persisted geometry), its
/// entry in the Vehicle Messages tab, Restart All from the main menu, and the parameter editor choosing, comparing
/// and setting parameters across vehicles.
class FleetMultiVehicleUITest : public VehicleConfigUITestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testMessagesWindowListTab();
    void _testMessagesWindowColumnsTab();
    void _testMessagesWindowIgnoresOffscreenGeometry();
    void _testVehicleMessagesTabOpensFleetWindow();
    void _testRestartAllFromMenu();
    void _testParameterEditorSwitchesVehicle();
    void _testParameterAppliedToChosenVehicles();
    void _testCompareTabAndSetOnAll();

private:
    /// Connects another MockLink next to the vehicles already connected and waits until its vehicle is ready.
    /// Check QTest::currentTestFailed() on return.
    void _connectExtraVehicle(const std::function<MockLink*()>& factory, QPointer<MockLink>& linkOut,
                              Vehicle*& vehicleOut);

    /// Disconnects the link of _connectExtraVehicle() and waits until \a remainingCount vehicles are left.
    void _disconnectExtraVehicle(const QPointer<MockLink>& link, int remainingCount);

    /// Text of the visible item with \a objectName, or an empty string while the item is hidden or missing.
    QString _visibleItemText(const QString& objectName);

    /// The fleet messages window, or null while it does not exist.
    static QQuickWindow* _messagesWindow();

    /// The item with \a objectName in the fleet messages window, visible only; null after \a timeoutMs otherwise.
    QQuickItem* _windowItem(const QString& objectName, int timeoutMs = 0);

    /// Clicks the button \a objectName of the fleet messages window; false when it is not shown.
    bool _clickInWindow(const QString& objectName);

    /// Checks or unchecks the check box or checkable button \a objectName of the fleet messages window and clicks it.
    bool _setCheckedInWindow(const QString& objectName, bool checked);

    /// Opens the fleet messages window with the Messages button of the fleet panel.
    void _openMessagesWindow();

    /// The model of the list \a objectName in the fleet messages window; null while the list is not shown.
    QAbstractItemModel* _windowListModel(const QString& objectName);

    /// Vehicle ids and severities of every row of \a model.
    static QList<int> _rowVehicleIds(const QAbstractItemModel* model);
    static QList<int> _rowSeverities(const QAbstractItemModel* model);

    /// Opens Configure > Parameters and waits for the parameter editor.
    void _openParameterEditor();

    QVariant _savedGeometry;
    QVariant _savedTab;
    QVariant _savedAttempts;
    QVariant _savedInterval;
};
