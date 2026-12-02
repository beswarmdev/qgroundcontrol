#pragma once

#include <QtCore/QMap>
#include <QtCore/QPointer>
#include <QtCore/QString>
#include <QtCore/QVariant>

#include "QmlUITestBase.h"

class MockLink;
class QQuickItem;
class Vehicle;

/// UI test for the fleet panel of phase 2: the SBC label and its balloon, the vehicle colors, the duplicate MAV_SYSID
/// warnings, the target group and RTL altitude layers, and the BeSwarm Fleet settings page.
class FleetSbcColorsUITest : public QmlUITestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _testSbcLabelAndBalloon();
    void _testVehicleColor();
    void _testMapIconColors();
    void _testDuplicateBanner();
    void _testTargetGroupAndLayers();
    void _testFleetSettingsPage();

private:
    void runWithMockLink(const std::function<MockLink*()>& factory,
                         const std::function<void(QPointer<MockLink>, Vehicle*)>& body);

    /// Text of the visible item with \a objectName, or an empty string while the item is hidden or missing.
    QString _visibleItemText(const QString& objectName);

    /// \a propertyName of the visible item with \a objectName, or an invalid QVariant while the item is hidden or
    /// missing.
    QVariant _visibleItemProperty(const QString& objectName, const char* propertyName);

    /// Connects a second ArduCopter MockLink next to the active vehicle and waits until its vehicle is ready.
    /// Check QTest::currentTestFailed() on return.
    void _connectSecondArduCopter(QPointer<MockLink>& linkOut, Vehicle*& vehicleOut);

    /// Disconnects the link of _connectSecondArduCopter() and waits for the fleet to shrink back to one vehicle.
    void _disconnectSecondArduCopter(const QPointer<MockLink>& link);

    /// Clicks the option button \a chipObjectName of the fleet panel, then its menu entry \a optionObjectName
    /// ("fleetOption_<menu>_<value>"). Check QTest::currentTestFailed() on return.
    void _chooseOption(const QString& chipObjectName, const QString& optionObjectName);

    /// objectName of a per-vehicle panel item, such as "fleetSbcButton_<id>".
    static QString _vehicleObjectName(const QString& prefix, const Vehicle* vehicle);

    /// The fleet preferences and the QSettings keys behind them, put back by cleanup().
    QMap<QString, QVariant> _savedSettingsKeys;
    QVariantList _savedColorEntries;
    bool _savedAutoColors = true;
    QString _savedTarget;
    QString _savedReturnMode;
    QString _savedTakeoffLandMode;
    double _savedLayerBaseM = 0;
    double _savedLayerStepM = 0;
    int _savedCommLostGraceSec = 0;
    QVariant _savedAttempts;
    QVariant _savedInterval;
};
