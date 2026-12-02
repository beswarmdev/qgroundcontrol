#pragma once

#include <functional>
#include <memory>

#include <QtCore/QPointer>
#include <QtCore/QRectF>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <QtCore/QVariant>

#include "QmlUITestBase.h"

class MockLink;
class QQuickItem;
class QQuickWindow;
class Vehicle;

/// UI test for the Fleet view: its entry in the main menu, the twelve items of its side menu, the Flight status and
/// Flight summary pages with and without vehicles and whole texts in their tables, the Mode for ALL list that scrolls,
/// the proximity banner shown above every view without covering controls, and the notice of a fleet flight that ended.
class FleetViewUITest : public QmlUITestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testMenuHasFleet();
    void _testNavigation();
    void _testFlightStatusTable();
    void _testModeMenuReachesEveryMode();
    void _testProximityBanner();
    void _testFlightEndedNotice();
    void _testFlightSummary();
    void _testSummaryShowsWholeTexts();
    void _testEmptyFleet();

private:
    void runWithMockLink(const std::function<MockLink*()>& factory,
                         const std::function<void(QPointer<MockLink>, Vehicle*)>& body);

    /// Boots the UI without a vehicle, in the window size of the fleet tests. Check QTest::currentTestFailed() on
    /// return.
    void _startFleetUI();

    /// Gives the window the same size on every machine.
    void _resizeWindow();

    /// Connects another ArduCopter MockLink next to the vehicles already connected and waits until its vehicle is
    /// ready. Check QTest::currentTestFailed() on return.
    void _connectExtraVehicle(QPointer<MockLink>& linkOut, Vehicle*& vehicleOut);

    /// Disconnects the link of _connectExtraVehicle() and waits until \a remainingCount vehicles are left.
    void _disconnectExtraVehicle(const QPointer<MockLink>& link, int remainingCount);

    /// Opens the Fleet view from the main menu unless it is shown, then clicks its side menu item
    /// "fleetView_nav_<key>". Returns false after recording a test failure.
    bool _openFleetSection(const QString& key);

    /// Every text of the visible item \a objectName and its descendants, joined by spaces; empty while it is hidden.
    QString _itemTexts(const QString& objectName);

    /// Every text found in \a item and its descendants.
    static QStringList _descendantTexts(const QQuickItem* item);

    /// The top-level window with \a objectName, or null while it does not exist.
    static QQuickWindow* _topLevelWindow(const QString& objectName);

    /// Points the save path at an empty temporary folder until cleanup(), so that the saved fleet flights of other
    /// tests and runs stay out of the Flight summary page.
    void _useTemporarySavePath();

    /// Saves \a json as the fleet flight \a fileName in the folder of the saved flights. Check
    /// QTest::currentTestFailed() on return.
    void _writeFlight(const QString& fileName, const char* json);

    /// Scene rectangle of the proximity banner while vehicles 1 and 2 are \a distance apart, which shows it when they
    /// are inside the radius; empty while the banner is hidden.
    QRectF _bannerRectAt(double distance);

    std::unique_ptr<QTemporaryDir> _saveDir;
    QVariant _savedSavePath;
    bool _savedProximityEnabled = true;
    double _savedProximityRadius = 0;
};
