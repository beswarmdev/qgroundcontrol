#pragma once

#include <functional>

#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QStringList>

#include "QmlUITestBase.h"

class MockLink;
class QGeoCoordinate;
class QQuickItem;
class Vehicle;

/// UI test for the fleet mission panel of the Plan view: how it opens next to the fleet fence and rally panel and
/// from the Fleet view, the offsets of the Step mode, the red check that blocks the send in the Per vehicle mode with
/// every text of the table whole and in its column, and the result of sending the mission to two vehicles.
class FleetMissionUITest : public QmlUITestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testPanelOpens();
    void _testStepRows();
    void _testPerVehicleBlock();
    void _testSendResults();

private:
    /// Boots the UI with two ArduCopter vehicles and runs \a body with the first link and both vehicles, the one with
    /// the lower id first.
    void _runWithTwoVehicles(const std::function<void(QPointer<MockLink>, Vehicle*, Vehicle*)>& body);

    /// Opens the Plan view, adds a takeoff at \a home and two waypoints, and opens the fleet mission panel. Check
    /// QTest::currentTestFailed() on return.
    void _openPanelWithMission(const QGeoCoordinate& home);

    /// Opens the Fleet view from the main menu unless it is shown, then clicks its side menu item
    /// "fleetView_nav_<key>". Returns false after recording a test failure.
    bool _openFleetSection(const QString& key);

    /// Scrolls the visible item \a objectName into its Flickable, when it has one, and clicks it.
    bool _revealAndClick(const QString& objectName);

    /// Types \a text into the visible text field \a objectName and ends the edit, as the user does.
    bool _editField(const QString& objectName, const QString& text);

    /// The number shown by the item \a objectName ("+5 m" is 5), or NaN when the item or the number is missing.
    double _shownNumber(const QString& objectName);

    /// Every text of the visible item \a objectName and its descendants, joined by spaces; empty while it is hidden.
    QString _itemTexts(const QString& objectName);

    /// Every text found in \a item and its descendants.
    static QStringList _descendantTexts(const QQuickItem* item);

    QString _savedTarget;
    QString _savedOffsetMode;
    double _savedStepX = 0;
    double _savedStepY = 0;
    double _savedStepZ = 0;
    double _savedProximityRadius = 0;
};
