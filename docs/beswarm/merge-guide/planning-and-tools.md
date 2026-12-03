# BeSwarm merge guide: planning and tools

Part of the [BeSwarm merge guide](../MERGE-GUIDE.md). This file has one entry per fork file under `src/MissionManager/`,
`src/PlanView/`, `src/QmlControls/`, `src/AnalyzeView/`, `src/AppSettings/`, `src/Settings/` and
`test/MissionManager/`, compared with the fork base `6eb58f084`. Commits are listed newest first, as
`git log --format='%h %s' 6eb58f084..master -- <path>` prints them.

## Area summary

This area holds the fleet tools that live outside the Fly view, the settings they read, and a few branding edits.

- **Fleet mission.** `FleetMissionController` (`src/MissionManager`) takes the Plan's `PlanMasterController`, turns
  its mission into `MissionItem`s the way the normal upload does, and writes to every target vehicle a copy moved by
  that vehicle's offset: X to the east, Y to the north, Z up, in metres. The offsets come from `BeSwarmFleetSettings`
  (`missionOffsetMode` "step" or "perVehicle"), the target vehicles from `mainWindow.fleetTargetIds` and
  `mainWindow.fleetRestrictToTargets` (views area). Before the send its `checks` block a pair of vehicles whose offsets
  or landing points are closer than `BeSwarmFleetSettings.proximityRadiusM`, warn when two moved 3D paths come that
  close or a moved waypoint leaves an inclusion zone of the plan's fence, and give the highest altitude.
  `FleetMissionPanel` (`src/PlanView`) shows the offsets, the checks, the height chart `FleetMissionProfileChart` and a
  result with a retry per vehicle; `PlanView.qml` draws the moved paths on the map.
- **Fleet fence & rally.** `FleetGeoController` (`src/MissionManager`) sends the plan's fence to each vehicle through
  its `GeoFenceManager`, optionally sets `FENCE_ENABLE = 1`, and sends one rally point per vehicle through its
  `RallyPointManager`, spaced on a line or a grid around the plan's first rally point with the spacing, layout,
  direction and altitude of `BeSwarmFleetSettings`. Armed vehicles are skipped, and a plan without a fence leaves the
  vehicles' fences as they are. What the session sent is kept in statics that `FleetGoNoGoModel` reads and
  `FleetRestartController` clears (vehicle area). `FleetGeoPanel` (`src/PlanView`) is its Plan view panel.
- **How the Plan view hosts them.** `PlanView.qml` gets the "Fleet fence & rally" and "Fleet mission" buttons (only
  with two or more vehicles), the two panels left of `PlanViewRightPanel`, `openFleetPanel(which)` (called by
  `src/FleetView/FleetView.qml`) and two map layers in the QtLocation map: the moved path of each vehicle and the rally
  slot of each vehicle, both in the vehicle's fleet color.
- **Fleet parameter tools.** In `src/QmlControls`: `FleetParameterController` (with `FleetParameterTarget` and
  `FleetParameterWriter`) checks whether each other vehicle can take a parameter (same autopilot and vehicle class,
  parameters loaded, the name across firmware renames, not read-only, same raw units) and writes the raw value,
  waiting for the vehicle's confirmation. `FleetParameterCompareModel` puts the parameters of the vehicle on screen, or
  of a profile, next to the same parameters on every vehicle. `FleetParameterProfiles` (QML singleton) keeps named
  JSON profiles under `<savePath>/BeSwarm/Profiles`, and its `FleetProfileApplyController` writes one to the vehicles
  the user marks. The QML side is `FleetParameterCompare.qml` (the "Compare vehicles" tab), `FleetSetOnAllDialog.qml`
  ("Set on all…"), `FleetProfilesDialog.qml` and `FleetProfileApplyDialog.qml`. They hook into the upstream parameter
  editor: `ParameterEditor.qml` gets the vehicle selector, the tab, the controllers and the dialog factories, and
  `ParameterEditorDialog.qml` gets the "Also apply to other vehicles" section.
- **Analyze view.** `FleetLogDownloader` (`src/AnalyzeView/OnboardLogs`) downloads the latest flight of every
  vehicle: the autopilot log over MAVLink through one `OnboardLogController` per vehicle (the new
  `OnboardLogController::setVehicle()`), or the `.bin` the onboard computer (SBC) recorded; the SBC's files over HTTP
  from `VehicleSbc::logUrl()`; and a copy of the open telemetry log through `MAVLinkProtocol::flushCurrentLog()`. Its
  window is `src/FlyView/FleetLogsWindow.qml` (views area).
- **Settings.** `FleetSettingsPage.qml` is the "BeSwarm Fleet" page of the application settings (colors by
  `MAV_SYSID`, the SBC log address, the proximity alert, the wait for a lost link). It edits the `BeSwarmFleetSettings`
  singleton (vehicle area), not Facts, and is listed in `SettingsPages.json`. The Fly View settings group gets two
  Facts for the fleet panel, `fleetCommandAttempts` and `fleetCommandIntervalSec`, shown under "Fleet Panel".
- **Branding.** User-facing text that named the application now uses the display name: `applicationDisplayName()` in
  C++, `QGroundControl.appName` in QML (which `QGroundControlQmlGlobal::appName()` now returns), and the literal
  "BeSwarm Vehicle GS" in the settings JSON descriptions. See section 7 of [the merge guide](../MERGE-GUIDE.md).
- **A fix of an upstream control.** `QGCFlickableScrollIndicator.qml` no longer divides by a content size of 0, which
  gave its indicators an infinite size that Qt's debug build stops on. It is not a fork feature and could go upstream.
- **Registration.** The C++ classes declare `QML_ELEMENT`, `QML_SINGLETON` or `QML_UNCREATABLE` and are compiled
  into the application target through the `target_sources` lists of their folders; QML reaches them with
  `import QGroundControl`. The QML files are in the `QML_FILES` of `QGroundControl.PlanView`,
  `QGroundControl.Controls` and `QGroundControl.AppSettings`.
- **Tests elsewhere.** The tests of `FleetParameterController`, `FleetParameterCompareModel`,
  `FleetParameterProfiles` and `FleetLogDownloader` are in `test/Vehicle` (see [vehicle.md](vehicle.md)); the UI tests
  (`FleetMissionUITest`, `FleetToolsUITest`, `FleetMultiVehicleUITest`, `FleetViewUITest`, `FleetSbcColorsUITest`)
  are in `test/QmlUITests` (see [views.md](views.md)). Only `FleetGeoControllerTest` and `FleetMissionControllerTest`
  are in this area.
- **What this area needs from the others.** `BeSwarmFleetSettings`, `FleetOperatorLog`, `VehicleSbc`,
  `Vehicle::firmwareLabel()` and `FleetTestBase` (vehicle area); `mainWindow.fleetTargetIds`,
  `mainWindow.fleetRestrictToTargets` and the callers in `src/FleetView` and `src/FlyView` (views area);
  `MAVLinkProtocol::flushCurrentLog()` and `QGC_APP_DISPLAY_NAME` (platform-and-build area).

## `src/MissionManager`: fleet controllers

### `src/MissionManager/FleetMissionController.h`

- **Status:** added by the fork
- **Commits:** `8de0f2cbc` perf(plan): recalculate the fleet mission checks only while they are shown; `4c4bc69d9`
  fix(plan): block fleet missions whose vehicles land on the same spot; `538b1fd80` feat(fleet): send one mission to
  the fleet with an offset per vehicle; `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** declares `FleetMissionResult` (`QML_UNCREATABLE`; one vehicle of a send: `vehicleId`, `state`
  Waiting/Sending/Done/Failed/Skipped, `itemCount`, `offset` as `[x, y, z]`, `detail`) and `FleetMissionController`
  (`QML_ELEMENT`) with the properties `plan`, `targetVehicleIds`, `restrictToTargets`, `rows`, `checks`, `canSend`,
  `sendCount`, `profile`, `movedPaths`, `results`, `busy` and `active`, the invokables `sendToFleet()` and
  `retry(vehicleId)`, the signal `finished(done, total)`, and the static helpers `offsetsFor()`, `movedItems()` and
  `minPathDistance()`. The comments on the properties document the shape of each `QVariantList`.
- **Why:** the contract of the fleet mission panel; the static helpers keep the geometry testable without a plan.
- **Registered in / depends on:** `target_sources` in `src/MissionManager/CMakeLists.txt`; `Q_MOC_INCLUDE` of
  `PlanMasterController.h` and `QmlObjectListModel.h`.
- **Tests:** `FleetMissionControllerTest`

### `src/MissionManager/FleetMissionController.cc`

- **Status:** added by the fork
- **Commits:** `8de0f2cbc` perf(plan): recalculate the fleet mission checks only while they are shown; `4c4bc69d9`
  fix(plan): block fleet missions whose vehicles land on the same spot; `dc19a45b0` fix(fleet): warn about a fleet
  mission waypoint outside any inclusion zone; `538b1fd80` feat(fleet): send one mission to the fleet with an offset
  per vehicle; `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** the fleet mission.
  - Invalidation: the constructor listens to `BeSwarmFleetSettings::missionOffsetsChanged` and `proximityChanged`, to
    `MultiVehicleManager::vehicleAdded` and `vehicleRemoved`, and per vehicle (`_connectVehicle()`) to
    `coordinateChanged`, `homePositionChanged`, `underwayChanged`, `VehicleLinkManager::communicationLostChanged`,
    `MissionManager::newMissionItemsAvailable` and `sendComplete`. `setPlan()` follows
    `MissionController::visualItemsReset`, `_recalcFlightPathSegmentsSignal` and `_recalcMissionFlightStatusSignal`,
    the `countChanged` of the fence polygon and circle lists, each polygon's `pathChanged` and `inclusionChanged` and
    each circle's `centerChanged`, radius and `inclusionChanged` (`_connectFence()`), and the plan's `destroyed`.
    Every change only marks the results out of date (`_invalidate()`); a 250 ms single-shot timer
    (`kFleetMissionNotifyMs`) then emits `rowsChanged`, and only while `active` is true. The getters recalculate on
    demand (`_recalculateIfNeeded()`).
  - `_planItems()`: `appendMissionItems()` of every visual item, then `MissionSettingsItem::addMissionEndAction()`,
    as the normal upload does; cached until the plan changes.
  - `offsetsFor()`: step mode gives `missionStepX/Y/Z` times the index in `MAV_SYSID` order (the first vehicle stays
    on the plan); per-vehicle mode gives `BeSwarmFleetSettings::missionOffset(id)`.
  - `movedItems()`: copies each item and moves the position commands (`NAV_WAYPOINT`, the `NAV_LOITER_*` commands,
    `NAV_LAND`, `NAV_TAKEOFF`, `NAV_SPLINE_WAYPOINT`, `NAV_VTOL_TAKEOFF`, `NAV_VTOL_LAND`, `NAV_PAYLOAD_PLACE`,
    `DO_LAND_START`) in a global frame, never sequence 0 (home), by the east and north metres; Z is added to `param7`
    except for the landings (`NAV_LAND`, `NAV_VTOL_LAND`, `NAV_PAYLOAD_PLACE`), which descend to the ground anyway.
    ROI and other commands stay where they are.
  - `_recalculate()`: one row per target (offset, lowest and highest altitude, `now` = none/replaces/lost/flying,
    `nowItems` without home when `FirmwarePlugin::sendHomePositionToVehicle()`), a 3D path per vehicle in local metres
    from where the vehicle is, and the checks: "block" for two offsets closer than
    `BeSwarmFleetSettings::proximityRadiusM()` and for two vehicles whose landing points are that close; "warn" for
    two moved paths that come that close (`minPathDistance()`, the segment distance of Ericson's Real-Time Collision
    Detection 5.1.9) and for a moved point outside any inclusion polygon or circle of the plan's fence; "ok" with the
    closest distance; "info" with the highest altitude. Heights are AMSL from each vehicle's home when every home is
    known.
  - `sendToFleet()` (only when `canSend()`: nothing blocks, the plan has a mission, a target has a link, not busy) and
    `retry(vehicleId)` (a Failed or Skipped vehicle) call `_send()`: a vehicle with `communicationLost()` is Skipped
    ("comm lost"), one whose `MissionManager::inProgress()` fails, the others get
    `MissionManager::writeMissionItems(movedItems(...))` and a 60 s wait for `sendComplete`. `_finish()` records
    "Fleet mission" in `FleetOperatorLog` and emits `finished`.
- **Why:** one plan for the whole fleet, each copy shifted so the vehicles keep apart, with the checks before the send
  and no recalculation while nobody looks at the panel (`8de0f2cbc`).
- **Registered in / depends on:** `target_sources` in `src/MissionManager/CMakeLists.txt`. Upstream:
  `PlanMasterController::missionController()` and `geoFenceController()`, `MissionController::visualItems()` and its
  signals `visualItemsReset`, `_recalcFlightPathSegmentsSignal` and `_recalcMissionFlightStatusSignal` (check these
  underscore-named signals first if upstream refactors `MissionController`), `VisualMissionItem::appendMissionItems()`
  and `lastSequenceNumber()`, `MissionSettingsItem::addMissionEndAction()`, `PlanManager::writeMissionItems()`,
  `missionItems()`, `inProgress()`, `sendComplete` and `newMissionItemsAvailable`, the `MissionItem` copy
  constructor, `QGCFencePolygon::containsCoordinate()`, `QGCFenceCircle::center()` and `radius()`,
  `Vehicle::underway()` and the `altitudeRelative` fact. Fork: `BeSwarmFleetSettings`, `FleetOperatorLog`.
- **Tests:** `FleetMissionControllerTest` (every function); `FleetMissionUITest` through the panel

### `src/MissionManager/FleetGeoController.h`

- **Status:** added by the fork
- **Commits:** `b4a0d1b10` fix(plan): leave armed vehicles and unchanged fences out of the fleet fence; `cae1b8c07`
  fix(fleet): forget the fleet state on Restart All and drop dead links; `4e6b4bc13` feat(fleet): send the fence and
  spaced rally points to every vehicle; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** declares `FleetGeoController` (`QML_ELEMENT`: `results`, `busy`, `rallySlots()`, `sendToFleet()`,
  `retry()`, the signal `finished(succeeded, failed, skipped)`, the statics `slotCoordinates()`,
  `expectedRallySlot()`, `fenceSentState()` and `forgetSent()`, `kSendTimeoutMs` = 15000) and `FleetGeoResult`
  (`QML_UNCREATABLE`: `vehicleId`, 1-based `slot`, `fenceState`, `rallyState` Waiting/Sending/Done/Failed/Skipped,
  `detail`).
- **Why:** the contract of the fleet fence & rally panel, and the session memory the Go/No-Go board and Restart All
  use.
- **Registered in / depends on:** `target_sources` in `src/MissionManager/CMakeLists.txt`; `Q_MOC_INCLUDE` of
  `PlanMasterController.h` and `QmlObjectListModel.h`.
- **Tests:** `FleetGeoControllerTest`

### `src/MissionManager/FleetGeoController.cc`

- **Status:** added by the fork
- **Commits:** `b4a0d1b10` fix(plan): leave armed vehicles and unchanged fences out of the fleet fence; `cae1b8c07`
  fix(fleet): forget the fleet state on Restart All and drop dead links; `d48e69f67` feat(fleet): download the logs of
  every vehicle and record operator actions; `4e6b4bc13` feat(fleet): send the fence and spaced rally points to every
  vehicle; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** the fleet fence & rally.
  - `slotCoordinates(center, count, spacingM, grid, directionDeg, altitudeM)`: on a line, `count` points `spacingM`
    apart along `directionDeg`, centred on `center`; on a grid, `ceil(sqrt(count))` columns along `directionDeg` and
    rows at +90°; every slot at `altitudeM`. `rallySlots()` calls it with `BeSwarmFleetSettings::rallySpacingM()`,
    `rallyLayout()` ("grid" or line), `rallyDirectionDeg()` and `rallyAltitudeM()` for the map preview.
  - `sendToFleet(plan, enableFence)`: without a rally point in the plan it only shows "Place one rally point in the
    plan as the centre of the fleet rally points."; otherwise it sorts the connected vehicles by id (slot `i + 1`),
    copies the plan's fence polygons and circles and its breach return point (so `retry()` still works after the plan
    changes) and starts every vehicle.
  - Per vehicle, `_runFence()`, then `_runFenceEnable()`, then `_runRally()`: an armed vehicle gets nothing (both
    states Skipped, "skipped: armed, land first"); a plan with no polygon and no circle sends no fence and leaves
    `FENCE_ENABLE` alone ("no fence in this plan: fence left unchanged") but still sends the rally point; otherwise
    `GeoFenceManager::sendToVehicle()`, then, when `enableFence`, `FleetParameterWriter::write(..., "FENCE_ENABLE", 1,
    ...)`, then `RallyPointManager::sendToVehicle({slot})`. The fence and rally steps wait for their manager's
    `sendComplete(error)`, and the `FENCE_ENABLE` step for the writer's done callback, each for at most
    `kSendTimeoutMs`.
  - Session memory, in function-local statics keyed by system id: `expectedRallySlot()` (the slot sent),
    `fenceSentState()` (-1 none, 0 failed, 1 sent) and `forgetSent()`.
  - `_finish()` records "Fence and rally" in `FleetOperatorLog`, emits `finished` and shows an app message with the
    count, the skipped armed vehicles, the missing fence and each failure.
- **Why:** one fence and a separate rally point for every vehicle of the fleet. A new fence takes effect at once, so
  sending it to a vehicle in the air could start its breach action, and an empty fence erased the vehicles' fences
  (`b4a0d1b10`). Restart All must forget what was sent (`cae1b8c07`).
- **Registered in / depends on:** `target_sources` in `src/MissionManager/CMakeLists.txt`. Upstream:
  `GeoFenceController::polygons()`, `circles()` and `breachReturnPoint()`, the `QGCFencePolygon` and `QGCFenceCircle`
  copy constructors, `GeoFenceManager::sendToVehicle()`, `RallyPointController::points()`, `RallyPointData`,
  `RallyPointManager::sendToVehicle()`, the `sendComplete(bool)` signal of both managers,
  `Vehicle::geoFenceManager()`, `rallyPointManager()` and `armed()`, `MultiVehicleManager::getVehicleById()`. Fork:
  `BeSwarmFleetSettings`, `FleetOperatorLog`, `FleetParameterWriter` (`src/QmlControls/FleetParameterController.h`).
  Used by `src/PlanView/FleetGeoPanel.qml`, `src/Vehicle/FleetGoNoGoModel.cc` and
  `src/Vehicle/FleetRestartController.cc`.
- **Tests:** `FleetGeoControllerTest`; `FleetToolsUITest::_testFleetGeoFromPlan`

### `src/MissionManager/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `921689031` feat(fleet): add the Fleet view interfaces; `d825993a9` feat(fleet): add the phase 2 fleet
  interfaces
- **What changed:** adds `FleetGeoController.cc`, `FleetGeoController.h`, `FleetMissionController.cc` and
  `FleetMissionController.h` to `target_sources(${CMAKE_PROJECT_NAME} PRIVATE ...)`, between
  `FixedWingLandingComplexItem.h` and `GeoFenceController.cc`.
- **Why:** builds the two fleet controllers into the application.
- **Re-apply on conflict:** take upstream's file and add the four lines back in alphabetical order in the list of
  application sources. If upstream moves the MissionManager sources into a library or module of its own, put them
  where `GeoFenceController.cc` went, and check that QML still sees `FleetGeoController` and
  `FleetMissionController` through `import QGroundControl`.
- **Tests:** the build; `FleetGeoControllerTest`, `FleetMissionControllerTest`

## `src/MissionManager`: display name in load errors

### `src/MissionManager/CorridorScanComplexItem.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** in `CorridorScanComplexItem::_loadWorker()`, the error "%1 does not support loading this complex
  mission item type: %2:%3" takes `qgcApp()->applicationDisplayName()` instead of `applicationName()`.
- **Why:** the message shows "BeSwarm Vehicle GS" (the display name from `QGC_APP_DISPLAY_NAME`), while
  `applicationName()` stays "QGroundControl" for the executable, the settings and the data folders.
- **Re-apply on conflict:** in that `errorString = tr(...)`, replace `applicationName()` with
  `applicationDisplayName()`. If upstream rewrote the message, keep its text and give the display name to its
  application placeholder.
- **Tests:** none (no test checks this message)

### `src/MissionManager/LandingComplexItem.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** adds `#include <QtGui/QGuiApplication>` after the `QGCLoggingCategory.h` include, and in
  `LandingComplexItem::_load()` the error "%1 does not support loading this complex mission item type: %2:%3" takes
  `QGuiApplication::applicationDisplayName()` instead of `QCoreApplication::applicationName()`.
- **Why:** user-facing text names the application by its display name (see `CorridorScanComplexItem.cc` above).
- **Re-apply on conflict:** keep the `QGuiApplication` include and replace `QCoreApplication::applicationName()` with
  `QGuiApplication::applicationDisplayName()` in that message.
- **Tests:** none (no test checks this message)

### `src/MissionManager/MissionController.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** adds `#include <QtGui/QGuiApplication>` after `QtCore/QJsonDocument`, and in
  `MissionController::_loadTextMissionFile()` the error "The mission file is not compatible with this version of %1."
  takes `QGuiApplication::applicationDisplayName()` instead of `QCoreApplication::applicationName()`.
- **Why:** user-facing text names the application by its display name.
- **Re-apply on conflict:** keep the include and swap the call in that one message; nothing else in the file is the
  fork's.
- **Tests:** none (no test checks this message)

### `src/MissionManager/StructureScanComplexItem.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** in `StructureScanComplexItem::load()`, the "does not support loading this complex mission item
  type" error takes `qgcApp()->applicationDisplayName()` instead of `applicationName()`.
- **Why:** user-facing text names the application by its display name.
- **Re-apply on conflict:** replace `applicationName()` with `applicationDisplayName()` in that `errorString`.
- **Tests:** none (no test checks this message)

### `src/MissionManager/SurveyComplexItem.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** in `SurveyComplexItem::_loadV4V5()` and `SurveyComplexItem::_loadV3()`, the "does not support
  loading this complex mission item type" error takes `qgcApp()->applicationDisplayName()` instead of
  `applicationName()`.
- **Why:** user-facing text names the application by its display name.
- **Re-apply on conflict:** replace `applicationName()` with `applicationDisplayName()` in both `errorString`
  assignments.
- **Tests:** none (no test checks this message)

## `src/PlanView`: fleet panels

### `src/PlanView/PlanView.qml`

- **Status:** modified upstream file
- **Commits:** `71f8b47b3` feat(plan): send the fleet mission from Plan; `9722aef81` feat(fleet): add the Fleet view
  and move the fleet tools into it; `f86c0ac92` feat(plan): send the fleet fence and rally points from Plan
- **What changed:** four additive blocks.
  1. Root `Item` (`id: _root`), after `_addWaypointOnClick`: `property bool _fleetGeoOpen`,
     `property bool _fleetMissionOpen` and `readonly property bool _multiVehicle` (more than one vehicle in
     `QGroundControl.multiVehicleManager.vehicles`).
  2. Before `mapCenter()`: `function openFleetPanel(which)`; "mission" opens the fleet mission panel, "fenceRally"
     the fleet fence & rally panel, anything else closes both. `src/FleetView/FleetView.qml` calls it before
     `mainWindow.showPlanView()`.
  3. In the QtLocation map (`qtLocationEngineComponent`, `FlightMap { id: qtLocationMap }`), after
     `RallyPointMapVisuals`: a `MapItemView` over `fleetMissionPanel.movedPaths` (only while the panel is visible) with
     one `MapPolyline` per vehicle (objectName `planView_fleetMissionPath_<id>`, width 3, color
     `BeSwarmFleetSettings.vehicleColor(id)` or `colorBlue`, `z: QGroundControl.zOrderWaypointLines`), and a
     `MapItemView` over `fleetGeoPanel.previewSlots` with one numbered circle per vehicle (`MapQuickItem`, objectName
     `planView_fleetGeoSlot_<id>`, `z: QGroundControl.zOrderMapItems`). The GeoMap engine (`geoMapEngineComponent`)
     has no fleet layers.
  4. After `PlanViewRightPanel { id: rightPanel }`, before the `layerSwitcher` item: `QGCButton { id:
     fleetGeoButton }` ("Fleet fence & rally", objectName `planView_fleetGeoButton`) anchored to `rightPanel.left` and
     placed below `layerSwitcher` when that is visible; `QGCButton { id: fleetMissionButton }` ("Fleet mission",
     `planView_fleetMissionButton`) to its left; both visible only with `_multiVehicle`, checked while their panel is
     open, toggling through `openFleetPanel()`; then `FleetGeoPanel { id: fleetGeoPanel }` and
     `FleetMissionPanel { id: fleetMissionPanel }`, anchored right to `rightPanel.left`, top to
     `fleetGeoButton.bottom`, bottom to the parent, with `planMasterController: _planMasterController` and
     `z: QGroundControl.zOrderWidgets`.
- **Why:** the fleet mission and the fleet fence & rally are made on the Plan map (`f86c0ac92`, `71f8b47b3`); since
  `9722aef81` the Fleet view opens them through `openFleetPanel()`.
- **Re-apply on conflict:** take upstream's file and add the four blocks back at the same anchors. They rely on the
  ids `_root`, `rightPanel`, `layerSwitcher`, `qtLocationMap` and `_planMasterController`, on `_toolsMargin`, and on
  `QGroundControl.zOrderWidgets`, `zOrderMapItems`, `zOrderWaypointLines` and `globalPalette.mapWidgetBorderDark`. If
  upstream renames `rightPanel` or `layerSwitcher`, anchor the buttons and panels to the new right panel and keep the
  buttons below the layer switcher. If upstream replaces the QtLocation map, put the two `MapItemView`s in the map
  that shows the plan. Keep the name `openFleetPanel` and its arguments "mission" and "fenceRally": `FleetView.qml`
  calls them, and `FleetViewUITest::_testNavigation` reaches the panels that way.
- **Tests:** `FleetMissionUITest` (`_testPanelOpens`, `_testStepRows`, `_testPerVehicleBlock`, `_testSendResults`),
  `FleetToolsUITest::_testFleetGeoFromPlan`, `FleetViewUITest::_testNavigation`

### `src/PlanView/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `71f8b47b3` feat(plan): send the fleet mission from Plan; `f86c0ac92` feat(plan): send the fleet fence
  and rally points from Plan
- **What changed:** adds `FleetGeoPanel.qml`, `FleetMissionPanel.qml` and `FleetMissionProfileChart.qml` to the
  `QML_FILES` of `qt_add_qml_module(... URI QGroundControl.PlanView ...)`, after `FenceTabPage.qml`.
- **Why:** puts the panels in the `QGroundControl.PlanView` module that `PlanView.qml` belongs to.
- **Re-apply on conflict:** add the three files back to the `QML_FILES` list of that module.
- **Tests:** the build; `FleetMissionUITest`

### `src/PlanView/FleetGeoPanel.qml`

- **Status:** added by the fork
- **Commits:** `b4a0d1b10` fix(plan): leave armed vehicles and unchanged fences out of the fleet fence; `f86c0ac92`
  feat(plan): send the fleet fence and rally points from Plan
- **Purpose:** the "Fleet fence and rally" side panel (objectName `fleetGeoPanel`, required property
  `planMasterController`). It owns a `FleetGeoController` (`id: geo`) and shows: the number of polygons and circles
  that will be sent, a warning when the plan has none (`fleetGeoNoFenceText`), the "Enable the fence on every drone
  (FENCE_ENABLE = 1)" check (`fleetGeoEnableFence`, on by default), the centre (the plan's first rally point), the
  spacing (`fleetGeoSpacing`, 1 m or more), layout (`fleetGeoLayoutLine`, `fleetGeoLayoutGrid`), direction
  (`fleetGeoDirection`) and altitude (`fleetGeoAltitude`) fields bound to `BeSwarmFleetSettings.rallySpacingM`,
  `rallyLayout`, `rallyDirectionDeg` and `rallyAltitudeM`, the slot of each vehicle in `MAV_SYSID` order, how many
  armed vehicles will be skipped (`fleetGeoArmedText`), and the send button (`fleetGeoSendButton`) that calls
  `geo.sendToFleet(planMasterController, enableFenceCheck.checked)`. `finished` opens a dialog
  (`fleetGeoResultDialog`) with the fence and rally state of each vehicle and a retry button (`fleetGeoRetry_<id>`).
  `previewSlots` publishes `{ vehicleId, slot, coordinate, color }` per vehicle, from `geo.rallySlots()`, for the map
  layer of `PlanView.qml`.
- **Why:** the Plan view UI of `FleetGeoController`.
- **Registered in / depends on:** `QML_FILES` of `src/PlanView/CMakeLists.txt`; created in `PlanView.qml`. Uses
  `FleetGeoController`, `FleetGeoResult`, `BeSwarmFleetSettings` (`vehicleColor()`, `colorsChanged`) and upstream
  `planMasterController.rallyPointController.points`, `geoFenceController.polygons` and `circles`,
  `QGCPopupDialogFactory` and `QGCPopupDialog`.
- **Tests:** `FleetToolsUITest::_testFleetGeoFromPlan`, `FleetMissionUITest::_testPanelOpens`,
  `FleetViewUITest::_testNavigation`

### `src/PlanView/FleetMissionPanel.qml`

- **Status:** added by the fork
- **Commits:** `292d33f26` fix(fleet): show whole vehicle names and values in the fleet tables; `8de0f2cbc`
  perf(plan): recalculate the fleet mission checks only while they are shown; `4bc11b9b3` fix(fleet): read a comma as
  the decimal separator in fleet number fields; `71f8b47b3` feat(plan): send the fleet mission from Plan
- **Purpose:** the "Fleet mission" side panel (objectName `fleetMissionPanel`, required property
  `planMasterController`). It owns a `FleetMissionController` (`id: missionController`) with
  `active: root.visible`, `plan: root.planMasterController`, `targetVehicleIds: mainWindow.fleetTargetIds` and
  `restrictToTargets: mainWindow.fleetRestrictToTargets`, and shows: the target combo (`fleetMission_target`: All,
  Group A to C, Selected, stored in `BeSwarmFleetSettings.target`), the Step and Per vehicle buttons
  (`fleetMission_modeStep`, `fleetMission_modePerVehicle`, `missionOffsetMode`), the step fields
  (`fleetMission_stepX`, `fleetMission_stepY`, `fleetMission_stepZ`), the table (`fleetMission_table`, rows
  `fleetMission_row_<id>`, offset fields `fleetMission_offset_<id>_<axis>` that call `setMissionOffset()`, "Flies at"
  and "Now" columns measured with a `FontMetrics`), the checks (`fleetMission_checks`), a `FleetMissionProfileChart`
  (`fleetMission_profile`) and the send button (`fleetMission_send`). Number fields take "1.5" or "1,5"
  (`_parseMetres()`) and show the stored value again after an edit. `finished` opens a dialog
  (`fleetMissionResults`) with rows `fleetMissionResult_<id>` and retry buttons `fleetMissionRetry_<id>` for failed
  vehicles. `movedPaths` is passed through for the map layer of `PlanView.qml`.
- **Why:** the Plan view UI of `FleetMissionController`; `active` bound to the panel's visibility keeps the checks
  from being recalculated while the panel is hidden (`8de0f2cbc`).
- **Registered in / depends on:** `QML_FILES` of `src/PlanView/CMakeLists.txt`; created in `PlanView.qml`. Uses
  `FleetMissionController`, `FleetMissionResult`, `FleetMissionProfileChart`, `BeSwarmFleetSettings`, and
  `mainWindow.fleetTargetIds` and `mainWindow.fleetRestrictToTargets` from `src/MainWindow/MainWindow.qml`.
- **Tests:** `FleetMissionUITest` (`_testPanelOpens`, `_testStepRows`, `_testPerVehicleBlock`, `_testSendResults`)

### `src/PlanView/FleetMissionProfileChart.qml`

- **Status:** added by the fork
- **Commits:** `0d8095234` fix(planview): keep the fleet mission profile lines off the chart frame; `71f8b47b3`
  feat(plan): send the fleet mission from Plan
- **Purpose:** a `Canvas` chart of each vehicle's altitude along its moved path. Inputs: `profile`
  (`FleetMissionController.profile`, `[{ vehicleId, points: [[metres along the path, altitude], ...] }]`) and
  `lostIds` (drawn dashed). One line per vehicle in `BeSwarmFleetSettings.vehicleColor()` or `colorBlue`, axis labels
  in metres, lines inset by `_margin` from the axes and the edges (`0d8095234`). It repaints when `profile`,
  `lostIds`, the colors or its size change.
- **Why:** shows at a glance whether the vehicles fly at separate heights.
- **Registered in / depends on:** `QML_FILES` of `src/PlanView/CMakeLists.txt`; used only by `FleetMissionPanel.qml`.
- **Tests:** none of its own; it is built inside the panel in `FleetMissionUITest`

## `src/QmlControls`: fleet parameter tools

### `src/QmlControls/FleetParameterController.h`

- **Status:** added by the fork
- **Commits:** `d48e69f67` feat(fleet): download the logs of every vehicle and record operator actions; `c3e1f9460`
  feat(fleet): keep fleet parameter profiles and apply them; `eff0a268e` feat(fleet): set a parameter on several
  vehicles across firmware renames; `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **Purpose:** declares three classes.
  - `FleetParameterTarget` (`QML_UNCREATABLE`): one vehicle that may take the edited value: `vehicleId`,
    `vehicleLabel`, `parameterName` (its name on that vehicle), `valueText`, `applicable`, `reason`, `selected`,
    `state` (Idle/Sending/Succeeded/Failed).
  - `FleetParameterWriter` (not in QML): `write(vehicle, componentId, name, rawValue, timeoutMs, context, done)`
    writes one raw value and calls `done(succeeded, reason)` once, never from inside the call; `rawValuesEqual()`.
  - `FleetParameterController` (`QML_ELEMENT`): `targets`, `busy`, `selectedCount`; `prepare()`, `prepareAll()`,
    `selectAllApplicable()`, `selectNone()`, `applyRawValue()`, `applyCookedText()`; the enum `Mismatch` (None,
    DifferentAutopilot, DifferentVehicleType, ParametersNotLoaded, Missing, ReadOnly, DifferentUnits, in the order the
    checks run); the statics `parameterNameAliases()`, `resolveParameterName()`, `unitsMismatchReason()`,
    `checkTarget()` and `mismatchReason()`; `kApplyTimeoutMs` = 5000; the signal `finished(succeeded, failed)`.
- **Why:** one place that decides whether another vehicle can take a parameter, shared by the editor dialog, "Set on
  all…", the compare model, the profiles and `FleetGeoController` (`FENCE_ENABLE`).
- **Registered in / depends on:** `target_sources` in `src/QmlControls/CMakeLists.txt`; includes `FactMetaData.h`,
  `FirmwarePlugin.h` (`remapParamNameMajorVersionMap_t`) and `QmlObjectListModel.h`.
- **Tests:** `FleetParameterControllerTest` (`test/Vehicle`)

### `src/QmlControls/FleetParameterController.cc`

- **Status:** added by the fork
- **Commits:** `d48e69f67` feat(fleet): download the logs of every vehicle and record operator actions; `c3e1f9460`
  feat(fleet): keep fleet parameter profiles and apply them; `eff0a268e` feat(fleet): set a parameter on several
  vehicles across firmware renames; `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **Purpose:**
  - `prepare(source, fact)` lists every other connected vehicle, none selected; `prepareAll()` puts the source vehicle
    first and selects every applicable target. Each target goes through `checkTarget()`: same `firmwareType()`, same
    `vehicleClass()`, `ParameterManager::parametersReady()`, the name resolved by `resolveParameterName()` (every name
    the parameter had across the renames of the vehicle's major version in
    `FirmwarePlugin::paramNameRemapMajorVersionMap()`, looked up with the `noremap.` prefix), not read-only, same
    `rawUnits()`.
  - `applyRawValue()` converts the raw value with each target's metadata (`convertAndValidateRaw()`), counts an equal
    value as succeeded without sending, and otherwise sets the target fact and waits for
    `ParameterManager::_paramSetSuccess` or `_paramSetFailure` for that component and name, a
    `MultiVehicleManager::vehicleRemoved`, or the 5 s timeout. When the batch is done it records "Set NAME = VALUE"
    in `FleetOperatorLog`, emits `finished` and shows "NAME set on N of M vehicles." with the failures.
    `applyCookedText()` validates the typed text with the source fact's metadata first.
  - `FleetParameterWriter::_start()` does the same for one value with a timeout given by the caller and deletes
    itself after `done`.
- **Why:** set a parameter on several vehicles even where firmware versions renamed it, and report which ones
  confirmed (`eff0a268e`).
- **Registered in / depends on:** `target_sources` in `src/QmlControls/CMakeLists.txt`. Upstream:
  `ParameterManager::_paramSetSuccess`, `_paramSetFailure`, `parametersReady()`, `parameterExists()`,
  `getParameter()` and the `noremap.` prefix, `FirmwarePlugin::paramNameRemapMajorVersionMap()`,
  `Vehicle::firmwareMajorVersion()`, `FactMetaData::convertAndValidateRaw()`, `convertAndValidateCooked()` and
  `cookedTranslator()`. Fork: `Vehicle::firmwareLabel()`, `FleetOperatorLog`. If upstream renames the
  underscore-named `ParameterManager` signals, follow the rename here.
- **Tests:** `FleetParameterControllerTest` (`test/Vehicle`); `FleetGeoControllerTest` through `FENCE_ENABLE`;
  `FleetMultiVehicleUITest::_testParameterAppliedToChosenVehicles` and `_testCompareTabAndSetOnAll`

### `src/QmlControls/FleetParameterCompareModel.h`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `c3e1f9460`
  feat(fleet): keep fleet parameter profiles and apply them; `d825993a9` feat(fleet): add the phase 2 fleet
  interfaces; `0d0dbc4cd` feat(fleet): compare the parameters of every vehicle; `c99b3e530` feat(fleet): add the
  multi-vehicle fleet interfaces
- **Purpose:** declares `FleetParameterCompareModel` (`QAbstractListModel`, `QML_ELEMENT`) with the roles `name`,
  `sourceValue` and `cells`, the enum `CellState` (Same, Different, NotComparable), the properties `sourceVehicle`,
  `searchText`, `onlyDifferences`, `columns`, `profileName` (empty compares with the vehicle on screen),
  `componentId` (1 autopilot, 191 SBC), `count` and `active`, the invokables `fact(row, vehicleId)` and `refresh()`,
  and `kRefreshDelayMs` = 200.
- **Why:** the model of the "Compare vehicles" tab.
- **Registered in / depends on:** `target_sources` in `src/QmlControls/CMakeLists.txt`; includes
  `FleetParameterProfiles.h` for `FleetParameterProfiles::Entry`.
- **Tests:** `FleetParameterCompareModelTest` (`test/Vehicle`)

### `src/QmlControls/FleetParameterCompareModel.cc`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `c3e1f9460`
  feat(fleet): keep fleet parameter profiles and apply them; `d825993a9` feat(fleet): add the phase 2 fleet
  interfaces; `0d0dbc4cd` feat(fleet): compare the parameters of every vehicle; `c99b3e530` feat(fleet): add the
  multi-vehicle fleet interfaces
- **Purpose:**
  - Vehicle mode (`profileName` empty): one row per parameter of the source vehicle in the chosen component
    (`ParameterManager::parameterNames()`, sorted, filtered by `searchText`), one cell per other vehicle built with
    `FleetParameterController::checkTarget()`: Same or Different (float and double compared with `qFuzzyCompare`),
    or NotComparable with a note ("different units", "not on this vehicle", "not loaded", "different autopilot",
    "different vehicle type"); a renamed parameter shows its name on that vehicle.
  - Profile mode: one row per profile entry not excluded (`FleetParameterProfiles::entries()` and `isExcluded()`),
    every vehicle a column, cells from `FleetParameterProfiles::resolveEntry()`, a vehicle the profile does not fit
    blocked once per vehicle (`vehicleBlockedReason()`). Each of `columns` carries its vehicle's number of
    differences, which the tab shows in profile mode.
  - Updates: vehicle added or removed and `parametersReadyChanged` schedule a `refresh()` 200 ms later; a fact's
    `rawValueChanged` rebuilds only its row (`_updateChangedRows()`) unless a row must appear or disappear under
    `onlyDifferences`. With `active` false nothing is built or watched, and the first activation refreshes once.
- **Why:** see at once how the vehicles differ from each other or from a profile (`0d0dbc4cd`, `c3e1f9460`); the
  per-row update and the cached profiles keep a table of about 1 200 parameters usable (`0175853ff`).
- **Registered in / depends on:** `target_sources` in `src/QmlControls/CMakeLists.txt`. Upstream:
  `ParameterManager::parameterNames()`, `componentIds()`, `getParameter()`, `parametersReadyChanged`,
  `Fact::rawValueChanged`, `MAV_COMP_ID_ONBOARD_COMPUTER`. Fork: `FleetParameterController`,
  `FleetParameterProfiles`.
- **Tests:** `FleetParameterCompareModelTest` and `FleetParameterProfilesTest::_testCompareWithProfile`
  (`test/Vehicle`); `FleetMultiVehicleUITest::_testCompareTabAndSetOnAll`,
  `FleetToolsUITest::_testProfileCompareAndApply`

### `src/QmlControls/FleetParameterProfiles.h`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `c3e1f9460`
  feat(fleet): keep fleet parameter profiles and apply them; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** declares `FleetParameterProfiles` (`QML_SINGLETON`, `instance()` and `create()`; `profiles`;
  `createFromVehicle()`, `importParamsFile()`, `exportParamsFile()`, `rename()`, `remove()`, `info()`,
  `isExcluded()`, `differenceCount()`; the structs `Entry` and `Resolution`; `resolveEntry()`, `valueText()`,
  `profileFitsVehicle()`, `vehicleBlockedReason()`, `entries()`, `profileDirectory()`; the test hook
  `setProfileDirectoryForTest()` under `QGC_UNITTEST_BUILD`), `FleetProfileApplyVehicle` (`QML_UNCREATABLE`:
  `vehicleId`, `vehicleLabel`, `changes`, `notApplicable`, `selected`, `succeeded`, `failed`) and
  `FleetProfileApplyController` (`QML_ELEMENT`: `vehicles`, `selectedChanges`, `selectedVehicles`, `busy`,
  `prepare()`, `apply()`, `finished`, `kApplyTimeoutMs` = 5000).
- **Why:** the contract of the profile manager and the "Apply profile" dialog.
- **Registered in / depends on:** `target_sources` in `src/QmlControls/CMakeLists.txt`.
- **Tests:** `FleetParameterProfilesTest` (`test/Vehicle`)

### `src/QmlControls/FleetParameterProfiles.cc`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions; `c3e1f9460` feat(fleet): keep fleet
  parameter profiles and apply them; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:**
  - Storage: one JSON file per profile in `<savePath>/BeSwarm/Profiles` (`AppSettings::savePath`), written with
    `QSaveFile`: `version` 1, `firmware`, `vehicleClass`, `created`, `source` and `parameters`, each
    `{ componentId (1 or 191), name, rawValue, mavType, rawUnits }`. A file is parsed once and kept in `_cache` until
    a profile is created, imported, renamed or removed (`0175853ff`).
  - `createFromVehicle()` saves components 1 and 191 of a vehicle without the excluded names; `importParamsFile()`
    reads QGC tab-separated lines (`sysid compid name value type`) or Mission Planner `NAME,VALUE` lines;
    `exportParamsFile()` writes the QGC format; `rename()` and `remove()` keep
    `BeSwarmFleetSettings::currentProfile` in step.
  - `isExcluded()`: the wildcard patterns of `BeSwarmFleetSettings::profileExclusions()`, case-insensitive, compiled
    again only when the list changes.
  - `resolveEntry()`: finds the entry on a vehicle across renames (`FleetParameterController::resolveParameterName()`)
    and compares it; an excluded name, other raw units, a renamed parameter without units (a `.params` import) or an
    invalid value are NotApplicable.
  - `FleetProfileApplyController::prepare()` lists per vehicle the values that differ and can be written and the ones
    that cannot; `apply()` writes each with `FleetParameterWriter::write()` (5 s each), records "Apply profile NAME"
    in `FleetOperatorLog` and shows the count and the failures.
- **Why:** keep a tuned set of parameters and bring every vehicle of the fleet to it, never copying calibration and
  ids.
- **Registered in / depends on:** `target_sources` in `src/QmlControls/CMakeLists.txt`. Upstream:
  `ParameterManager::parameterNames()`, `componentIds()`, `getParameter()`, `factTypeToMavType()`,
  `QGCMAVLink::vehicleClassToInternalString()`, `FactMetaData::rawTranslator()` and `convertAndValidateRaw()`,
  `AppSettings::savePath`. Fork: `BeSwarmFleetSettings`, `FleetOperatorLog`, `FleetParameterController`,
  `FleetParameterWriter`, `Vehicle::firmwareLabel()`. Also used by `src/Vehicle/FleetGoNoGoModel.cc`
  (`differenceCount()`).
- **Tests:** `FleetParameterProfilesTest` (`test/Vehicle`); `FleetToolsUITest::_testProfileCompareAndApply`

### `src/QmlControls/FleetParameterCompare.qml`

- **Status:** added by the fork
- **Commits:** `60a2ec94c` fix(fleet): show the whole compare title and line up the Fleet logs titles; `122505dc4`
  fix(fleet): keep compare titles and drone names in their columns; `0175853ff` fix(params): keep profiles in memory and
  stop rebuilding the compare table; `22940799c` feat(params): compare and apply fleet parameter profiles; `bb03a13c7`
  feat(params): choose, compare and set parameters across vehicles
- **Purpose:** the content of the "Compare vehicles" tab (objectName `parameterEditor_compare`), with the inputs
  `sourceVehicle`, `searchText` and `editor` (the `ParameterEditor`). It owns a `FleetParameterCompareModel` with
  `active: root.visible`, and shows "Only differences" (`parameterEditor_compareOnlyDifferences`), "Compare with" (the
  vehicle on screen or a profile, `parameterEditor_compareWith`, stored in `BeSwarmFleetSettings.currentProfile`), the
  Autopilot and SBC buttons (`parameterEditor_componentAutopilot`, `parameterEditor_componentSbc`), "Manage profiles…"
  (`parameterEditor_manageProfiles`, `editor.openProfiles()`), "Apply profile…" (`parameterEditor_applyProfile`,
  `editor.openApplyProfile()`), a header with each vehicle's color (`parameterEditor_compareHeaderSource`,
  `parameterEditor_compareHeader_<id>`), the differences row of profile mode (`parameterEditor_compareDifferences`) and
  the list (`parameterEditor_compareList`). The columns have fixed widths (`_nameWidth`, `_valueWidth`, `_buttonWidth`;
  `_valueWidth` is at least the bold "Vehicle 255 (this)" measured by `TextMetrics { id: sourceTitleMetrics }`, so the
  title of the vehicle on screen shows whole); the header row is only as wide as its columns, and each list row ends in
  an `Item { Layout.fillWidth: true }` that takes the rest of the width, so the values stay under their titles instead
  of the columns spreading out. The value of the vehicle on screen is `parameterEditor_compareSource_<name>`; a cell
  (`parameterEditor_compareCell_<name>_<id>`) opens the editor for that vehicle's parameter through
  `editor._openEditorFor()`; "Set on all…" (`parameterEditor_setOnAll_<name>`) calls `editor.openSetOnAll()`. When the
  chosen profile is deleted or renamed it goes back to the vehicle.
- **Why:** the UI of the compare model (`bb03a13c7`, `22940799c`). The list rows filled the whole width and spread
  their columns away from the titles until `122505dc4`.
- **Registered in / depends on:** `QML_FILES` of `QGroundControl.Controls` in `src/QmlControls/CMakeLists.txt`;
  loaded by `ParameterEditor.qml`. Uses `FleetParameterCompareModel`, `FleetParameterProfiles`,
  `BeSwarmFleetSettings` and `QGroundControl.multiVehicleManager.getVehicleById()`.
- **Tests:** `FleetMultiVehicleUITest::_testCompareTabAndSetOnAll`, `FleetToolsUITest::_testProfileCompareAndApply`

### `src/QmlControls/FleetSetOnAllDialog.qml`

- **Status:** added by the fork
- **Commits:** `bb03a13c7` feat(params): choose, compare and set parameters across vehicles
- **Purpose:** the "Set NAME on all vehicles" dialog (objectName `parameterEditor_setOnAllDialog`), opened with
  `fact`, `sourceVehicle` and `fleetController` (the editor's `fleetSetOnAllController`). On completion it calls
  `fleetController.prepareAll(sourceVehicle, fact)`; it shows the value field (`parameterEditor_setOnAllValue`),
  min/max/default, each target (`parameterEditor_setOnAllTarget_<id>`, `parameterEditor_setOnAllInfo_<id>` with "now
  X → Y" or the reason), "Select none" and the count (`parameterEditor_setOnAllCount`). Save calls
  `fleetController.applyCookedText()` and keeps the dialog open with the error (`parameterEditor_setOnAllError`) when
  the value is invalid.
- **Why:** set one parameter on every vehicle from the compare table.
- **Registered in / depends on:** `QML_FILES` of `QGroundControl.Controls` in `src/QmlControls/CMakeLists.txt`;
  opened by `ParameterEditor.qml` (`setOnAllDialogFactory`). Upstream: `QGCPopupDialog`, `Fact`.
- **Tests:** `FleetMultiVehicleUITest::_testCompareTabAndSetOnAll`

### `src/QmlControls/FleetProfilesDialog.qml`

- **Status:** added by the fork
- **Commits:** `22940799c` feat(params): compare and apply fleet parameter profiles
- **Purpose:** the "Fleet parameter profiles" dialog (objectName `parameterEditor_profilesDialog`): the profile list
  (`parameterEditor_profileList`) with firmware and counts from `FleetParameterProfiles.info()`, and the buttons "New
  from vehicle" (`parameterEditor_profileNewFromVehicle`, a menu of the connected vehicles), "Load .params file…"
  (`parameterEditor_profileLoadFile`), "Save as file…" (`parameterEditor_profileSaveFile`), "Rename"
  (`parameterEditor_profileRename`) and "Delete" (`parameterEditor_profileDelete`, with a confirmation); a name dialog
  (`parameterEditor_profileNameDialog`, `parameterEditor_profileNameField`); and the "Never copied between drones"
  text area (`parameterEditor_profileExclusions`) that writes `BeSwarmFleetSettings.profileExclusions` when the dialog
  closes. Files go through `QGCFileDialog` in `appSettings.parameterSavePath`.
- **Why:** manage the profiles from the parameter editor.
- **Registered in / depends on:** `QML_FILES` of `QGroundControl.Controls` in `src/QmlControls/CMakeLists.txt`;
  opened by `ParameterEditor.openProfiles()`. Upstream: `QGCPopupDialog`, `QGCFileDialog`, `QGCMenu`,
  `QGroundControl.showMessageDialog()`.
- **Tests:** `FleetToolsUITest::_testProfileCompareAndApply`

### `src/QmlControls/FleetProfileApplyDialog.qml`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `22940799c`
  feat(params): compare and apply fleet parameter profiles
- **Purpose:** the "Apply profile NAME" dialog (objectName `parameterEditor_profileApplyDialog`), opened with
  `profileName` and `applyController` (the editor's `FleetProfileApplyController`, which outlives the dialog while the
  values are written). It calls `applyController.prepare(profileName)` on completion and again when `busy` turns off,
  lists each vehicle (`parameterEditor_profileApplyVehicle_<id>`, its changes
  `parameterEditor_profileApplyChanges_<id>`, `parameterEditor_profileApplyNotApplicable_<id>` and the expandable list
  `parameterEditor_profileApplyList_<id>`), the count (`parameterEditor_profileApplyCount`) and a busy note
  (`parameterEditor_profileApplyBusy`). Save is enabled when not busy and something is selected, and calls
  `applyController.apply()`.
- **Why:** show what a profile would change on each vehicle before writing it.
- **Registered in / depends on:** `QML_FILES` of `QGroundControl.Controls` in `src/QmlControls/CMakeLists.txt`;
  opened by `ParameterEditor.openApplyProfile()`.
- **Tests:** `FleetToolsUITest::_testProfileCompareAndApply`

### `src/QmlControls/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `22940799c` feat(params): compare and apply fleet parameter profiles; `d825993a9` feat(fleet): add the
  phase 2 fleet interfaces; `bb03a13c7` feat(params): choose, compare and set parameters across vehicles; `c99b3e530`
  feat(fleet): add the multi-vehicle fleet interfaces
- **What changed:** adds `FleetParameterCompareModel.cc/.h`, `FleetParameterController.cc/.h` and
  `FleetParameterProfiles.cc/.h` to `target_sources(${CMAKE_PROJECT_NAME} PRIVATE ...)` after `FactValueGrid.h`, and
  `FleetParameterCompare.qml`, `FleetProfileApplyDialog.qml`, `FleetProfilesDialog.qml` and `FleetSetOnAllDialog.qml`
  to the `QML_FILES` of `qt_add_qml_module(... URI QGroundControl.Controls ...)` after `FixStatusDot.qml`.
- **Why:** builds the parameter tools into the application and the `QGroundControl.Controls` module.
- **Re-apply on conflict:** take upstream's file and add the six C++ lines and the four QML lines back in
  alphabetical order in the same two lists.
- **Tests:** the build; `FleetParameterControllerTest`, `FleetParameterCompareModelTest`,
  `FleetParameterProfilesTest`

## `src/QmlControls`: parameter editor hooks and branding

### `src/QmlControls/ParameterEditor.qml`

- **Status:** modified upstream file
- **Commits:** `22940799c` feat(params): compare and apply fleet parameter profiles; `54c1b80ce` fix(params): build
  the compare tab only when it is first opened; `6f665d56b` fix(params): give the parameter editor dialog its fleet
  controller; `bb03a13c7` feat(params): choose, compare and set parameters across vehicles
- **What changed:**
  - Root `Item` (`id: _root`): `objectName: "parameterEditor"`, `readonly property int vehicleId` (the controller's
    vehicle id, read by the UI tests), and the properties `_vehicles`, `_multipleVehicles`, `_vehicleLabels`,
    `_vehicleIndex`, `_compareMode`, `_compareOpened` and `_searchDisplayText`.
  - Functions `_buildVehicleLabels()`, `_indexOfControllerVehicle()`, `_openEditorFor(vehicle, paramFact)` (prepares
    `fleetEditController` for that fact and opens `editorDialogFactory`), `_openEditor(paramFact)`,
    `editParameter(paramName)` (a hook the UI tests call), `openSetOnAll(paramFact)`, `openProfiles()` and
    `openApplyProfile(profileName)`.
  - After `ParameterEditorController { id: controller }`: two `FleetParameterController`s (`fleetEditController` for
    the editor dialog, `fleetSetOnAllController` for "Set on all…", so one never cancels the other's sends), a
    `FleetProfileApplyController` (`profileApplyController`, kept here so the values are written after the dialog
    closes) and a `Connections` on `_vehicles` that leaves the compare tab when fewer than two vehicles remain.
  - `editorDialogComponent`: the `ParameterEditorDialog` gets `fleetParameterController: fleetEditController`.
  - Three `QGCPopupDialogFactory` + `Component` pairs: `setOnAllDialogFactory` (`FleetSetOnAllDialog`),
    `profilesDialogFactory` (`FleetProfilesDialog`), `profileApplyDialogFactory` (`FleetProfileApplyDialog`).
  - Header row: a "Vehicle" label and a `QGCComboBox` (`parameterEditor_vehicleCombo`, visible with more than one
    vehicle, one entry "Vehicle <id> · <vehicle.firmwareLabel>" per vehicle, so it depends on the fork's
    `Vehicle::firmwareLabel`) that sets `QGroundControl.multiVehicleManager.activeVehicle`; the search field gets
    `objectName: "parameterEditor_searchField"`.
  - The tab `QGCGroupBox` gets `id: parameterTabs`, a fourth tab "Compare vehicles"
    (`buttonObjectName: "parameterEditor_compareTab"`, `tabVisible: _multipleVehicles`), and `onCurrentIndexChanged`
    sets `_compareMode` (index 3) and `_compareOpened`.
  - The grouped view, the header view and the table get `!_compareMode` in their `visible`; the cell click calls
    `_openEditor(fact)` instead of setting `_editorDialogFact` and opening the factory. The 7 deleted lines are that
    old handler, the grouped view's old `visible` and the two dialog bindings realigned in `editorDialogComponent`.
  - At the end of the tab content: a `Loader` (`active: _compareOpened`, `visible: _compareMode`) with
    `FleetParameterCompare { sourceVehicle: controller.vehicle; searchText: _root._searchDisplayText; editor: _root }`.
- **Why:** choose which vehicle's parameters are on screen, compare and set them across vehicles (`bb03a13c7`),
  profiles (`22940799c`); the compare tab is built only on its first visit (`54c1b80ce`); the editor's controller has
  a name that does not shadow the dialog's property (`6f665d56b`).
- **Re-apply on conflict:** take upstream's file and add the blocks back at the same anchors: the root properties
  and functions, the controllers after `ParameterEditorController`, the three dialog factories next to
  `editorDialogFactory`, the combo before `searchText`, the tab and `onCurrentIndexChanged` lines in the
  `QGCGroupBox`, `!_compareMode` on the three upstream views, and the `Loader` after the table. Route every upstream
  place that opens the editor dialog for a fact through `_openEditor()`, so the dialog gets its fleet targets. The
  fourth tab needs `QGCGroupBoxTab.tabVisible` and `buttonObjectName`, which upstream already has; if upstream changes
  the tab indexes (Full List 0, Modified 1, Favorites 2), adjust `currentIndex === 3` in `onCurrentIndexChanged` and
  in `onCountChanged`. Keep the objectNames: the UI tests find them.
- **Tests:** `FleetMultiVehicleUITest` (`_testParameterEditorSwitchesVehicle`,
  `_testParameterAppliedToChosenVehicles`, `_testCompareTabAndSetOnAll`),
  `FleetToolsUITest::_testProfileCompareAndApply`

### `src/QmlControls/ParameterEditorDialog.qml`

- **Status:** modified upstream file
- **Commits:** `bb03a13c7` feat(params): choose, compare and set parameters across vehicles
- **What changed:**
  - New property `fleetParameterController` (default `null`) and `readonly property bool _showFleet` (a controller,
    a parameter being edited, not a read-only display, and at least one target).
  - `onAccepted`: a local `valueAccepted` is set in each branch that stores the value (bitmask, combo, valid text);
    at the end, when `valueAccepted && _showFleet`, it calls `fleetParameterController.applyRawValue(fact.rawValue)`.
    A validation error sends nothing to the other vehicles.
  - `valueField` gets `objectName: "parameterEditor_valueField"`.
  - After the "Application restart required after change" label: a `ColumnLayout`
    (`parameterEditor_fleetSection`, visible with `_showFleet`) with "Also apply to other vehicles", "Select all"
    (`parameterEditor_fleetSelectAll`, `selectAllApplicable()`) and one row per target: a check box
    (`parameterEditor_fleetTarget_<id>`, enabled when `applicable`) and a label
    (`parameterEditor_fleetTargetInfo_<id>`: the current value, "as NAME" for a renamed parameter, or the reason).
- **Why:** when one vehicle's parameter is saved, the same value can go to the other vehicles the user marks.
- **Re-apply on conflict:** take upstream's file, add the two properties, the `valueAccepted` flag in every branch
  of `onAccepted` that writes `fact.value` or `fact.enumIndex` and the `applyRawValue()` call after them, the
  `valueField` objectName and the fleet `ColumnLayout` (`parameterEditor_fleetSection`) right after the "Application
  restart required after change" label and before the "Warning: Modifying values while vehicle is in flight…" label.
  If upstream adds a new way to accept a value, set `valueAccepted` there too.
- **Tests:** `FleetMultiVehicleUITest::_testParameterAppliedToChosenVehicles`

### `src/QmlControls/ParameterEditorController.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** adds `#include <QtGui/QGuiApplication>` after the standard includes, and in
  `ParameterEditorController::buildDiffFromFile()` the message "No valid parameters found in file. Check that the file
  is in QGC or Mission Planner format." becomes "... in %1 or Mission Planner format." with
  `QGuiApplication::applicationDisplayName()`.
- **Why:** user-facing text names the application by its display name.
- **Re-apply on conflict:** keep the include and the `%1` placeholder with
  `.arg(QGuiApplication::applicationDisplayName())`.
- **Tests:** `ParameterEditorControllerTest` (upstream; it matches the message by its start, "No valid parameters
  found")

### `src/QmlControls/QGroundControlQmlGlobal.cc`

- **Status:** modified upstream file
- **Commits:** `506def6a2` feat(branding): add BeSwarm Vehicle GS application display name
- **What changed:** `QGroundControlQmlGlobal::appName()` returns `QGuiApplication::applicationDisplayName()` instead
  of `QCoreApplication::applicationName()`.
- **Why:** every QML text that uses `QGroundControl.appName` shows "BeSwarm Vehicle GS"; `applicationName()` stays
  "QGroundControl" for the settings and the data folders.
- **Re-apply on conflict:** make `appName()` return `QGuiApplication::applicationDisplayName()` again (the file
  already includes `QtGui/QGuiApplication`). The display name itself is set in `src/QGCApplication.cc` from
  `QGC_APP_DISPLAY_NAME` (platform-and-build area).
- **Tests:** none

## `src/QmlControls`: fix of an upstream control

### `src/QmlControls/QGCFlickableScrollIndicator.qml`

- **Status:** modified upstream file
- **Commits:** the scroll-indicator commit `fix(QmlControls): keep scroll indicators finite with empty content`
- **What changed:** the `PropertyChanges` of the two states give 0 instead of dividing by a content size that is not
  above 0: `y` and `height` of the "vertical" state when `_flickable.contentHeight` is 0, `x` and `width` of the
  "horizontal" state when `_flickable.contentWidth` is 0.
- **Why:** with no content, `_flickable.height / _flickable.contentHeight` is infinite, and so was the height of the
  hidden indicator (the width, for the horizontal one). The software scene graph renderer, which the UI tests use
  offscreen under ctest, converts the rectangle of every node to integers, and Qt's debug build stops there on the
  assertion `value < maximalPlusOne` (`qnumeric.h`): on Windows the UI tests exited with `0xc0000409` while the main
  window drew its first frame. Release builds of Qt skip that check.
- **Re-apply on conflict:** keep upstream's file and guard the four divisions again. Drop the guards once upstream's
  version avoids the division itself (it then passes `QGCFlickableScrollIndicatorTest`).
- **Tests:** `QGCFlickableScrollIndicatorTest` (in `test/QmlControls`, see [platform-and-build.md](platform-and-build.md));
  the UI tests under ctest on Windows (section 8 of the main guide).

## `src/AnalyzeView`: fleet log download

### `src/AnalyzeView/OnboardLogs/FleetLogDownloader.h`

- **Status:** added by the fork
- **Commits:** `b351b5088` fix(fleet): stop the fleet log download when its vehicle goes away; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions; `d825993a9` feat(fleet): add the
  phase 2 fleet interfaces
- **Purpose:** declares `FleetLogDownloader` (`QML_ELEMENT`: `vehicles`, `busy`, `folder`, `tlogText`, `tlogDone`;
  `downloadLatestFlight()`, `cancel()`; the signals `busyChanged`, `folderChanged`, `tlogChanged`, `finished`;
  `kHttpTimeoutMs` = 10000, `kListTimeoutMs` = 20000, `kFlightMarginMin` = 5; the test hook `setRootForTest()` under
  `QGC_UNITTEST_BUILD`) and `FleetLogVehicle` (`QML_UNCREATABLE`: `vehicleId`, `autopilotText`, `autopilotState`,
  `autopilotProgress`, `sbcText`, `sbcState`, `sbcProgress`; `State` Waiting/Listing/Downloading/Done/Failed/Skipped).
- **Why:** the contract of the Fleet Logs window.
- **Registered in / depends on:** `target_sources` in `src/AnalyzeView/OnboardLogs/CMakeLists.txt`; `Q_MOC_INCLUDE`
  of `QmlObjectListModel.h`.
- **Tests:** `FleetLogDownloaderTest` (`test/Vehicle`)

### `src/AnalyzeView/OnboardLogs/FleetLogDownloader.cc`

- **Status:** added by the fork
- **Commits:** `b351b5088` fix(fleet): stop the fleet log download when its vehicle goes away; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions; `d825993a9` feat(fleet): add the
  phase 2 fleet interfaces
- **Purpose:**
  - `downloadLatestFlight()` makes one job and one `FleetLogVehicle` row per connected vehicle. An armed vehicle is
    Skipped ("armed: land first").
  - Listing, in parallel: the autopilot through its own `OnboardLogController` (`setVehicle(vehicle)`, `refresh()`,
    20 s timeout), taking the entry with the highest id; the SBC through an HTTP GET of `VehicleSbc::logUrl()` (no
    address: Skipped, "no SBC log address"), reading the `href` links of the directory page (same server, plain file
    names only: `_simpleFileName()` rejects separators, `..`, a leading dot and control characters) and a HEAD per file
    for `Last-Modified`.
  - When every job has listed: one folder `<savePath>/BeSwarm/Flights/yyyy-MM-dd_HHmm` named after the latest
    flight start, with `_2`, `_3`, ... when it exists, and per vehicle `Vehicle_<id>/autopilot` and
    `Vehicle_<id>/sbc`. SBC files changed up to 5 minutes before the flight start belong to the flight. When the SBC
    has a `.bin` of the flight, the autopilot log comes from it over HTTP ("via SBC"); otherwise it comes over MAVLink
    through `OnboardLogController::download()`. HTTP files are written as `.part` and renamed when complete.
  - At the end it flushes the open telemetry log (`MAVLinkProtocol::flushCurrentLog()`), copies it to
    `telemetry.tlog` in a `QtConcurrent::run` thread (never over an existing file), records "Fleet logs" in
    `FleetOperatorLog` and emits `finished`.
  - `cancel()` stops the replies and controllers and marks open rows "cancelled"; `_vehicleRemoved()` (connected
    before any `OnboardLogController`) marks that vehicle's open rows Failed ("Vehicle disconnected") and detaches its
    controller from the vehicle with `setVehicle(nullptr)` (`b351b5088`).
- **Why:** after a fleet flight, one click brings the logs of every vehicle and its SBC into one folder.
- **Registered in / depends on:** `target_sources` in `src/AnalyzeView/OnboardLogs/CMakeLists.txt`; used by
  `src/FlyView/FleetLogsWindow.qml`. Upstream: `OnboardLogController` (`refresh()`, `download()`, `cancel()`, the
  properties `model`, `requestingList` and `downloadingLogs`), `QGCOnboardLogEntry` (`id()`, `time()`, `sizeStr()`,
  `status()` texts "Downloaded", "Error" and "Canceled", `setSelected()`), `AppSettings::savePath`. Fork:
  `OnboardLogController::setVehicle()`, `MAVLinkProtocol::flushCurrentLog()`, `VehicleSbc::logUrl()`,
  `FleetOperatorLog`. If upstream renames the `QGCOnboardLogEntry` status texts, `_downloadFromMavlink()` must
  follow.
- **Tests:** `FleetLogDownloaderTest` (`test/Vehicle`); `FleetToolsUITest::_testFleetLogsWindow`

### `src/AnalyzeView/OnboardLogs/OnboardLogController.h`

- **Status:** modified upstream file
- **Commits:** `b351b5088` fix(fleet): stop the fleet log download when its vehicle goes away; `d825993a9`
  feat(fleet): add the phase 2 fleet interfaces
- **What changed:** adds `#include <QtCore/QPointer>`, the public `void setVehicle(Vehicle* vehicle)` after the
  destructor, the private slot `_vehicleRemoved(Vehicle* vehicle)` after `_setActiveVehicle`, and turns
  `Vehicle *_vehicle = nullptr` into `QPointer<Vehicle> _vehicle`.
- **Why:** `FleetLogDownloader` runs one controller per vehicle instead of following the active vehicle, and a
  removed vehicle must not leave a dangling pointer behind (`b351b5088`).
- **Re-apply on conflict:** add the include, `setVehicle()`, `_vehicleRemoved()` and the `QPointer` member back. If
  upstream already changed `_vehicle` to a smart pointer, keep upstream's and check that `_vehicle` still reads as
  null once the vehicle is gone.
- **Tests:** `FleetLogDownloaderTest` (`_testVehicleRemovedWhileListing`, `_testVehicleRemovedWhileDownloading`);
  upstream `OnboardLogDownloadTest`

### `src/AnalyzeView/OnboardLogs/OnboardLogController.cc`

- **Status:** modified upstream file
- **Commits:** `b351b5088` fix(fleet): stop the fleet log download when its vehicle goes away; `d825993a9`
  feat(fleet): add the phase 2 fleet interfaces
- **What changed:**
  - Constructor: after the `activeVehicleChanged` connection, a connection of `MultiVehicleManager::vehicleRemoved`
    to `_vehicleRemoved`.
  - Destructor: when a transfer is still running (`_downloadingLogs || _requestingLogEntries`), it calls
    `_vehicle->vehicleLinkManager()->setCommunicationLostEnabled(true)`, which the transfer had switched off.
  - New `setVehicle(vehicle)`: disconnects `activeVehicleChanged` and calls `_setActiveVehicle(vehicle)`.
  - New `_vehicleRemoved(vehicle)`: for the controller's own vehicle, `_setActiveVehicle(nullptr)` while the vehicle
    is still alive, which stops the transfer.
- **Why:** a controller per vehicle for `FleetLogDownloader`; a vehicle removed during a listing or a download was
  deleted while the controller's timer still used it (`b351b5088`).
- **Re-apply on conflict:** add the connection, the destructor block, `setVehicle()` and `_vehicleRemoved()` back.
  They rely on upstream's `_setActiveVehicle()` tearing a transfer down (and turning the lost-link detection back on)
  when it switches vehicles, and on the members `_downloadingLogs` and `_requestingLogEntries`; if upstream renames
  them, follow the rename.
- **Tests:** `FleetLogDownloaderTest` (`test/Vehicle`); upstream `OnboardLogDownloadTest` and `OnboardLogUITest`

### `src/AnalyzeView/OnboardLogs/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `f8a08338d` style: fix lint findings in fleet multi-vehicle files; `d825993a9` feat(fleet): add the
  phase 2 fleet interfaces
- **What changed:** adds `FleetLogDownloader.cc` and `FleetLogDownloader.h` before `OnboardLogController.cc` in
  `target_sources(${CMAKE_PROJECT_NAME} PRIVATE ...)`; the deleted line only splits
  `target_sources(${CMAKE_PROJECT_NAME}` over two lines (formatting).
- **Why:** builds the fleet log downloader into the application.
- **Re-apply on conflict:** keep upstream's formatting and add the two lines back in alphabetical order.
- **Tests:** the build; `FleetLogDownloaderTest`

### `src/AnalyzeView/VideoRecordings/VideoRecordingsPage.qml`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** `pageDescription` reads "Play the videos %1 recorded, with the telemetry recorded alongside them."
  with `.arg(QGroundControl.appName)` instead of naming QGroundControl.
- **Why:** user-facing text names the application by its display name.
- **Re-apply on conflict:** put `%1` and `.arg(QGroundControl.appName)` back in the `pageDescription` string, or in
  whatever string upstream uses to name the application there.
- **Tests:** none

## `src/AppSettings`: BeSwarm Fleet page and Fly View settings

### `src/AppSettings/FleetSettingsPage.qml`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `00f63bcd0` fix(settings): show the MAV_SYSID labels whole on the BeSwarm Fleet page; `4bc11b9b3` fix(fleet): read a
  comma as the decimal separator in fleet number fields; `0ce6fa090` feat(flyview): show the proximity alert and its
  settings; `eab26d5b8` feat(fleet): build the SBC log address from 100 + MAV_SYSID; `38f07ae4e` refactor(fleet): read
  the automatic color palette from BeSwarmFleetSettings in QML; `54ddaa4bc` feat(flyview): show the SBC, vehicle
  colors and duplicate ids
- **Purpose:** the "BeSwarm Fleet" settings page (objectName `settingsPage_BeSwarmFleet`), which edits the
  `BeSwarmFleetSettings` singleton directly:
  - "Drone colors by MAV_SYSID": a row per connected or stored id (`fleetColorTable`, `fleetColorRow_<id>`,
    `fleetColorSwatch_<id>`) whose swatch opens the palette (`fleetColorPalette`, `autoPalette()`,
    `setVehicleColor()`), "Remove" (`removeVehicleColor()`), "+ Add MAV_SYSID" (`fleetColorAddButton`,
    `fleetColorAddField`, 1 to 255), the automatic colors check (`fleetAutoColorsCheck`, `autoColors`) and a note
    that the duplicate id warning is always on.
  - "SBC logs": the address template (`fleetSbcLogTemplateField`, `sbcLogUrlTemplate`, with `{100+sysid}`, `{sysid}`
    and `{hostname}`) and an override per id (`fleetSbcLogOverride_<id>`, `setSbcLogUrlOverride()`, placeholder from
    `sbcLogUrl()`).
  - "Proximity alert": on/off (`fleetSettings_proximityEnabled`, `proximityAlertEnabled`) and the radius
    (`fleetSettings_proximityRadius`, `proximityRadiusM`), 0.5 to 100 m, "1,5" or "1.5".
  - "Fleet flight summary": the wait for a lost link (`fleetSettings_commLostGrace`, `commLostGraceSec`), whole
    seconds from 10 to 600.
  - The two ranges repeat `kMinProximityRadiusM`/`kMaxProximityRadiusM` and
    `kMinCommLostGraceSec`/`kMaxCommLostGraceSec` of `src/Vehicle/BeSwarmFleetSettings.h`, which QML cannot read;
    change both places together. The defaults (2 m, 60 s) live in that header.
- **Why:** one page for the fleet preferences that are not Facts.
- **Registered in / depends on:** `QML_FILES` of `QGroundControl.AppSettings` in `src/AppSettings/CMakeLists.txt` and
  the "BeSwarm Fleet" entry of `src/AppSettings/pages/SettingsPages.json`. Uses `BeSwarmFleetSettings`, `vehicle.sbc`
  (`hostname`) and upstream `QGCFlickable`, `QGCTextField`, `QGCCheckBox`.
- **Tests:** `FleetSbcColorsUITest::_testFleetSettingsPage`, `FleetViewUITest::_testNavigation`

### `src/AppSettings/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `54ddaa4bc` feat(flyview): show the SBC, vehicle colors and duplicate ids
- **What changed:** adds `FleetSettingsPage.qml` to the `QML_FILES` of `qt_add_qml_module(... URI
  QGroundControl.AppSettings ...)`, between `DebugWindow.qml` and `HelpSettings.qml`.
- **Why:** puts the BeSwarm Fleet page in the settings module.
- **Re-apply on conflict:** add the line back in alphabetical order in that list.
- **Tests:** the build; `FleetSbcColorsUITest::_testFleetSettingsPage`

### `src/AppSettings/pages/SettingsPages.json`

- **Status:** modified upstream file
- **Commits:** `54ddaa4bc` feat(flyview): show the SBC, vehicle colors and duplicate ids
- **What changed:** a page entry `{ "name": "BeSwarm Fleet", "qml": "FleetSettingsPage.qml", "icon":
  "qrc:/InstrumentValueIcons/navigation-more.svg" }` between "Fly View" and "Plan View", with no `pageDefinition`
  (the page is plain QML).
- **Why:** lists the page in the settings menu.
- **Re-apply on conflict:** add the entry back after the "Fly View" entry. If upstream changes the entry schema, keep
  the name, the QML file and the icon in the new shape; the UI tests click the menu button named after the page,
  `settingsButton_BeSwarm Fleet`.
- **Tests:** `FleetSbcColorsUITest::_testFleetSettingsPage`, `FleetViewUITest::_testNavigation`

### `src/AppSettings/pages/FlyView.SettingsUI.json`

- **Status:** modified upstream file
- **Commits:** `83120084e` feat(flyview): add takeoff, reboot and resend fields to the fleet panel and confirm Land
  and Reboot in the center; `f1af36671` feat(flyview): send fleet RTL at once, confirm fleet Land and expose the
  attempts setting
- **What changed:** a section
  `{ "heading": "Fleet Panel", "keywords": [...], "controls": [ flyViewSettings.fleetCommandAttempts,
  flyViewSettings.fleetCommandIntervalSec ] }` after the "Guided Commands" section and before the
  `MavlinkActionSettings` component.
- **Why:** the number of RTL/Land sends and the seconds between them can be changed in the Fly View settings.
- **Re-apply on conflict:** add the section back after "Guided Commands"; it needs the two Facts of
  `src/Settings/FlyView.SettingsGroup.json`.
- **Tests:** none of its own; `FlyViewFleetPanelUITest` edits the same Facts from the fleet panel

### `src/AppSettings/HelpSettings.qml`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** the labels "QGroundControl User Guide" and "QGroundControl Discord Channel" become
  `qsTr("%1 User Guide")` and `qsTr("%1 Discord Channel")` with `.arg(QGroundControl.appName)`, and the four link
  labels show `qsTr("Open link")` instead of the URL. The URLs (upstream documentation, forums and Discord) are
  unchanged.
- **Why:** the page shows the application's display name and does not print QGroundControl addresses as text.
- **Re-apply on conflict:** keep upstream's links and put back the `%1` labels and the "Open link" texts.
- **Tests:** none

## `src/Settings`: fleet command Facts and branding

### `src/Settings/FlyView.SettingsGroup.json`

- **Status:** modified upstream file
- **Commits:** `b21825a10` feat(fleet): add takeoff, reboot and resend interval to the fleet command interface;
  `98716ff22` feat(fleet): add fleet command controller interface and attempts setting
- **What changed:** two Facts at the end of the list, after `allowForceArm`: `fleetCommandAttempts` (uint32, 1 to 20,
  default 3, "Fleet RTL/Land sends") and `fleetCommandIntervalSec` (uint32, s, 1 to 60, default 2, "Fleet RTL/Land
  interval").
- **Why:** how many times, and how often, the fleet panel sends RTL or Land to each armed vehicle.
- **Re-apply on conflict:** add both objects back to the `QGC.MetaData.Facts` list with the same names, types, ranges
  and defaults. The ranges match `kMinAttempts`/`kMaxAttempts` and `kMinIntervalSec`/`kMaxIntervalSec` of
  `src/Vehicle/FleetCommandController.h`.
- **Tests:** `FleetCommandControllerTest` (`test/Vehicle`), `FlyViewFleetPanelUITest`

### `src/Settings/FlyViewSettings.h`

- **Status:** modified upstream file
- **Commits:** `b21825a10` feat(fleet): add takeoff, reboot and resend interval to the fleet command interface;
  `98716ff22` feat(fleet): add fleet command controller interface and attempts setting
- **What changed:** `DEFINE_SETTINGFACT(fleetCommandAttempts)` and `DEFINE_SETTINGFACT(fleetCommandIntervalSec)` after
  `DEFINE_SETTINGFACT(allowForceArm)`.
- **Why:** declares the two Facts of `FlyView.SettingsGroup.json`.
- **Re-apply on conflict:** add both lines back at the end of the `DEFINE_SETTINGFACT` list.
- **Tests:** `FleetCommandControllerTest`, `FlyViewFleetPanelUITest`

### `src/Settings/FlyViewSettings.cc`

- **Status:** modified upstream file
- **Commits:** `b21825a10` feat(fleet): add takeoff, reboot and resend interval to the fleet command interface;
  `98716ff22` feat(fleet): add fleet command controller interface and attempts setting
- **What changed:** `DECLARE_SETTINGSFACT(FlyViewSettings, fleetCommandAttempts)` and
  `DECLARE_SETTINGSFACT(FlyViewSettings, fleetCommandIntervalSec)` at the end of the file.
- **Why:** defines the two Facts. They are read by `FleetCommandController` and `FlyViewFleetPanel.qml`.
- **Re-apply on conflict:** add both lines back after the last `DECLARE_SETTINGSFACT`.
- **Tests:** `FleetCommandControllerTest`, `FlyViewFleetPanelUITest`

### `src/Settings/Mavlink.SettingsGroup.json`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** the `shortDesc` of `sendGCSHeartbeat` says "BeSwarm Vehicle GS is connected" instead of "QGC is
  connected".
- **Why:** the settings metadata is static JSON, so the display name is written literally.
- **Re-apply on conflict:** replace "QGC" with "BeSwarm Vehicle GS" in that description again, on upstream's current
  wording. Do not touch the `name` keys.
- **Tests:** none

### `src/Settings/RTK.SettingsGroup.json`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** "QGroundControl" becomes "BeSwarm Vehicle GS" in the `longDesc` of `baseReceiverManufacturers`,
  `connectionType` and `autoConnect`.
- **Why:** the settings metadata is static JSON, so the display name is written literally.
- **Re-apply on conflict:** replace the application name in those three descriptions again, on upstream's current
  wording, and check upstream's new descriptions for "QGroundControl" or "QGC".
- **Tests:** none

### `src/Settings/Video.SettingsGroup.json`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** the `longDesc` of `enableStorageLimit` says "video recorded by BeSwarm Vehicle GS" instead of
  "QGC-recorded video", and that of `disablePixelAspectRatio` starts with "BeSwarm Vehicle GS normally has" instead of
  "QGC normally has".
- **Why:** the settings metadata is static JSON, so the display name is written literally.
- **Re-apply on conflict:** replace the application name in those two descriptions again, on upstream's current
  wording.
- **Tests:** none

## `test/MissionManager`: fleet controller tests

### `test/MissionManager/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `538b1fd80` feat(fleet): send one mission to the fleet with an offset per vehicle; `4e6b4bc13`
  feat(fleet): send the fence and spaced rally points to every vehicle
- **What changed:** adds `FleetGeoControllerTest.cc/.h` and `FleetMissionControllerTest.cc/.h` to `target_sources`
  after `FWLandingPatternTest.h`, and `add_qgc_test(FleetGeoControllerTest LABELS Integration MissionManager TIMEOUT
  240)` and `add_qgc_test(FleetMissionControllerTest LABELS Integration MissionManager TIMEOUT 240)` after the
  `FWLandingPatternTest` line.
- **Why:** builds the two tests and lets ctest run them with the `Integration` label (they start MockLink vehicles).
- **Re-apply on conflict:** add the four source lines and the two `add_qgc_test` lines back in alphabetical order.
- **Tests:** itself; check with `ctest --test-dir build -R "FleetGeoControllerTest|FleetMissionControllerTest"`

### `test/MissionManager/FleetGeoControllerTest.h`

- **Status:** added by the fork
- **Commits:** `b4a0d1b10` fix(plan): leave armed vehicles and unchanged fences out of the fleet fence; `4e6b4bc13`
  feat(fleet): send the fence and spaced rally points to every vehicle
- **Purpose:** declares `FleetGeoControllerTest` (a `FleetTestBase`) with `init()`, `_testLineSlots`,
  `_testGridSlots`, `_testSendsFenceAndOneRallyPerVehicle`, `_testNoCentreDoesNothing`, `_testArmedVehicleIsSkipped`
  and `_testPlanWithoutFenceLeavesTheFences`.
- **Why:** the test class of `FleetGeoController`.
- **Registered in / depends on:** `target_sources` and `add_qgc_test` in `test/MissionManager/CMakeLists.txt`;
  `FleetTestBase` from `test/Vehicle/FleetTestBase.h`.
- **Tests:** is the test

### `test/MissionManager/FleetGeoControllerTest.cc`

- **Status:** added by the fork
- **Commits:** `b4a0d1b10` fix(plan): leave armed vehicles and unchanged fences out of the fleet fence; `cae1b8c07`
  fix(fleet): forget the fleet state on Restart All and drop dead links; `4e6b4bc13` feat(fleet): send the fence and
  spaced rally points to every vehicle
- **Purpose:** checks the line and grid slots (spacing, centring, altitude, direction); that a plan with a polygon and
  a rally point gives two MockLink ArduCopter vehicles the fence, `FENCE_ENABLE = 1` and one rally point each at its
  slot, that the session memory (`expectedRallySlot()`, `fenceSentState()`) is set and that `forgetSent()` clears it;
  that a plan without a rally point does nothing; that an armed vehicle gets nothing and keeps its `FENCE_ENABLE`;
  and that a plan without a fence leaves the vehicle's fence and `FENCE_ENABLE` alone and still sends the rally point.
  `init()` ignores the `Utilities.QGCStateMachine` warnings of parameter writes the vehicle never answers.
- **Why:** covers `FleetGeoController`.
- **Registered in / depends on:** `test/MissionManager/CMakeLists.txt`; `FleetTestBase::_connectVehicle()`, MockLink,
  `PlanMasterController`, `GeoFenceManager`, `RallyPointManager`.
- **Tests:** is the test

### `test/MissionManager/FleetMissionControllerTest.h`

- **Status:** added by the fork
- **Commits:** `8de0f2cbc` perf(plan): recalculate the fleet mission checks only while they are shown; `4c4bc69d9`
  fix(plan): block fleet missions whose vehicles land on the same spot; `538b1fd80` feat(fleet): send one mission to
  the fleet with an offset per vehicle
- **Purpose:** declares `FleetMissionControllerTest` (a `FleetTestBase`) with `init()`, `cleanup()`, the thirteen test
  functions listed under the `.cc` entry, and the helpers `_setOffset()`, `_makePlan()`, `_appendLanding()` and
  `_checkTexts()`, plus the saved `BeSwarmFleetSettings` values that `cleanup()` restores.
- **Why:** the test class of `FleetMissionController`.
- **Registered in / depends on:** `target_sources` and `add_qgc_test` in `test/MissionManager/CMakeLists.txt`;
  `FleetTestBase`.
- **Tests:** is the test

### `test/MissionManager/FleetMissionControllerTest.cc`

- **Status:** added by the fork
- **Commits:** `8de0f2cbc` perf(plan): recalculate the fleet mission checks only while they are shown; `4c4bc69d9`
  fix(plan): block fleet missions whose vehicles land on the same spot; `dc19a45b0` fix(fleet): warn about a fleet
  mission waypoint outside any inclusion zone; `538b1fd80` feat(fleet): send one mission to the fleet with an offset
  per vehicle
- **Purpose:** `init()` saves the offset mode, steps and radius and sets the radius to 2 m; `cleanup()` restores
  them and every offset `_setOffset()` changed. The tests: `_testStepOffsets`, `_testPerVehicleOffsets`,
  `_testMovedItems`, `_testHomeRoiAndCommandsStay`, `_testLandingKeepsAltitude`, `_testMinPathDistance`,
  `_testBlockInsideRadius`, `_testBlockLandingPointsTooClose`, `_testInactiveWaitsToRecalculate` (no `rowsChanged`
  while inactive, one recalculation when active again), `_testWarnPathsCross`, `_testWarnOutsideFence`,
  `_testSendToFleet` and `_testSkipsLostAndRetry` (a lost vehicle is Skipped with "comm lost", then `retry()` sends
  it), on MockLink ArduPilot vehicles where needed (`QSKIP` when ArduPilot is not supported).
- **Why:** covers `FleetMissionController`.
- **Registered in / depends on:** `test/MissionManager/CMakeLists.txt`; `FleetTestBase`, MockLink,
  `PlanMasterController`, `BeSwarmFleetSettings`.
- **Tests:** is the test
