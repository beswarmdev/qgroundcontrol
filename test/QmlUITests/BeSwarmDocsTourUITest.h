#pragma once

#include <functional>

#include <QtCore/QPointer>
#include <QtCore/QRectF>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtGui/QImage>

#include "QmlUITestBase.h"

class FleetCommandController;
class MockLink;
class QQuickItem;
class QQuickWindow;
class Vehicle;

/// Screenshots of docs/beswarm/guia-do-desenvolvedor.md: walks every fleet screen with two ArduCopter MockLinks and
/// saves NN-<slug>.png into the folder named by BESWARM_DOCS_SHOTS_DIR (skipped without it, and on systems other than
/// Windows). Fails, naming the screen, when a screen of the guide cannot be reached. Registered standalone: it never
/// runs in ctest or CI.
class BeSwarmDocsTourUITest : public QmlUITestBase
{
    Q_OBJECT

private slots:
    void init() override;
    void cleanup() override;

    void _tour();

private:
    void _sectionMainMenu();
    void _sectionGroundPanel();
    void _sectionOptionsAndGroups();
    void _sectionSbc();
    void _sectionArmReasons();
    void _sectionFenceRally();
    void _sectionGoNoGo();
    void _sectionDuplicateId();
    void _sectionParameters();
    void _sectionSettings();
    void _sectionRestartAll();
    void _sectionMission();
    void _sectionStartMissionConfirm();
    void _sectionTakeoffAndPanel();
    void _sectionFlightStatus();
    void _sectionProximity();
    void _sectionFlightEnd();
    void _sectionAfterFlightWindows();

    bool _connectFleet();
    void _disconnectFleet();
    void _clearPlan();
    void _restoreReadiness();
    void _clearShotsFolder();
    bool _useSaveFolder();
    void _useRealMapTiles();
    void _startScreen(const QString& slug);
    void _note(const QString& line);
    bool _check(bool condition, const QString& what);
    bool _resize(int width, int height);
    bool _settle(QQuickItem* item);
    QImage _stillImage(QQuickWindow* window, int timeoutMs);
    void _grab(const QString& slug, const QString& settleObjectName = QString(),
               const std::function<QRectF()>& crop = {}, int stillTimeoutMs = 0);
    void _grabTopLevel(const QString& slug, QQuickWindow* window);
    void _save(const QString& slug, QImage image, const QSize& logicalSize, const QRectF& crop);
    bool _click(const QString& objectName, int timeoutMs = 5000);
    bool _openView(const QString& viewObjectName);
    bool _goFly();
    bool _openFleetSection(const QString& key);
    bool _openSettingsPage(const QString& buttonName, const QString& pageName);
    bool _openOptions(const QString& chipObjectName, const QString& optionObjectName);
    bool _chooseOption(const QString& chipObjectName, const QString& optionObjectName);
    bool _editField(const QString& objectName, const QString& text);
    bool _scrollNearTop(QQuickItem* item);
    void _scrollPanelListsToTop();
    QQuickWindow* _openTopLevel(const QString& key, const QString& windowName);
    void _clickWindowItem(QQuickWindow* window, QQuickItem* item);
    bool _closeTopDialog(const QString& noteLabel);
    void _closeStrayDialogs();
    void _zoomMapOnVehicles(double zoomLevel);
    void _restoreMapView();
    QRectF _sceneRect(QQuickItem* item) const;
    QRectF _sceneRectOf(const QString& objectName);
    QRectF _dialogRect();
    QRectF _cropAround(const QList<QRectF>& rects, qreal margin) const;
    QString _itemTexts(const QString& objectName);
    QString _windowItemTexts(QQuickWindow* window, const QString& objectName);
    QQuickItem* _firstVisibleWithPrefix(QQuickItem* root, const QString& prefix);
    void _connectExtraVehicle(const std::function<MockLink*()>& factory, QPointer<MockLink>& linkOut,
                              Vehicle*& vehicleOut);
    void _disconnectExtraVehicle(const QPointer<MockLink>& link, int remainingCount);
    void _dumpCapturedLog();

    static QStringList _descendantTexts(const QQuickItem* item);
    static QQuickItem* _visibleTextItem(QQuickItem* root, const std::function<bool(const QString&)>& matches);
    static QQuickWindow* _topLevelWindow(const QString& objectName);

    QString _outDir;
    QString _notesDir;
    QString _saveFolder;
    QString _screen;
    QStringList _captured;
    QStringList _failures;
    bool _realTiles = false;
    quint32 _cachedTiles = 0;

    Vehicle* _first = nullptr;
    Vehicle* _second = nullptr;
    QPointer<MockLink> _firstLink;
    QPointer<MockLink> _secondLink;
    QPointer<FleetCommandController> _controller;

    QVariant _savedMapZoom;
    QVariant _savedMapCenter;

    QVariant _savedSavePath;
    QVariant _savedMapProvider;
    QVariant _savedMapType;
    QVariant _savedCustomUrl;
    QVariant _savedMultiVehiclePanel;
    QString _savedTarget;
    QString _savedOffsetMode;
    double _savedStepX = 0;
    double _savedStepY = 0;
    double _savedStepZ = 0;
    bool _savedProximityEnabled = true;
    double _savedProximityRadius = 0;
    QString _savedCurrentProfile;
    QString _savedSbcLogUrlTemplate;
    double _savedLinkLossWarnPct = 0;
    double _savedLinkLossFailPct = 0;
    int _savedMinSatellites = 0;
    int _savedWarnSatellites = 0;
    double _savedMaxHdop = 0;
    double _savedFailHdop = 0;
    int _savedBatteryWarnPct = 0;
    int _savedBatteryFailPct = 0;
};
