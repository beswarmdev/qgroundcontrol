# BeSwarm merge guide: views area

This file is part of the [BeSwarm upstream merge guide](../MERGE-GUIDE.md). It has one entry for each fork file whose
path matches `^src/(FlyView|FleetView|FlightMap|Toolbar|MainWindow)/|^test/QmlUITests/`: 49 files, of which 17 are
upstream files the fork modified and 32 are files the fork added. The entry format, the merge procedure and the
verification steps are in the main guide. Each **Commits** line lists the fork's commits on the file newest first, as
`git log --format='%h %s' 6eb58f084..master -- <path>` prints them. `test/QmlUITests/BeSwarmDocsTourUITest.h`,
`test/QmlUITests/BeSwarmDocsTourUITest.cc` and their two lines in `test/QmlUITests/CMakeLists.txt` come with the commit
`346a41b8e` test(docs): add the BeSwarm docs screenshot tour.

## Area summary

The fleet's user interface is QML. The fork adds a fleet panel to the Fly view, a Fleet view, four windows of their own,
a proximity strip and a command confirmation over every view, a flight ended notice over the Fly view, and fleet colors
and proximity circles on the maps. It changes upstream QML only where these enter the existing screens:
`MainWindow.qml`, `FlyViewWidgetLayer.qml`, `FlyViewOccluders.qml`, the two Fly maps, `VehicleMapItem.qml` and two
toolbar files. The C++ behind them (`BeSwarmFleetSettings`, `FleetCommandController`,
`FleetProximityMonitor`, `FleetFlightRecorder` and the rest) is in [vehicle.md](vehicle.md); the Plan view panels, the
parameter tools, `FleetLogDownloader` and the settings page are in [planning-and-tools.md](planning-and-tools.md).

### Where the fleet enters `MainWindow.qml`

The main window holds what the fleet panel of the Fly view and the Fleet view share, so both show one busy state, one
set of command results and one confirmation (`9722aef81`). Every other fleet QML file reaches it through `mainWindow`.

| Member of `mainWindow` | What it is | Used by |
| --- | --- | --- |
| `fleetController` | alias of `FleetCommandController { id: fleetCommandController }` | `FlyViewFleetPanel.qml`, `FleetFlightStatusPage.qml`, `FleetConfirmOverlay.qml`, `FleetTelemetryTable.qml`, `BeSwarmDocsTourUITest`, `FleetToolsUITest` |
| `fleetConfirmOverlay` | alias of `FleetConfirmOverlay { id: fleetCommandConfirmOverlay }` | `FlyViewFleetPanel.qml`, `FleetFlightStatusPage.qml` |
| `fleetTargetIds`, `fleetRestrictToTargets`, `fleetTargetEmpty`, `fleetTargetWord` | the vehicles the commands go to, from `BeSwarmFleetSettings.target` (`all`, `A`, `B`, `C` or `selected`) and the groups | the controller, the panel, the Flight status page, the overlay, the fleet mission panel (`FleetMissionPanel.qml`) |
| `fleetLinkLostAtMs` | when each vehicle without a link lost it, by vehicle id | `FleetTelemetryTable.qml` ("lost N s") |
| `showFleetMessages(vehicleId)`, `showFleetGoNoGo()`, `showFleetLogs()`, `showOperatorLog()`, `showRestartAllDialog()`, `showFleetView(section)` | open the four windows, the Restart All dialog and the Fleet view | the panel, the Fleet view, the popups, `MainStatusIndicator.qml`, `SelectViewDropdown.qml`, `FleetFlightEndedNotice.qml` |

It also declares, once, the four windows (`FleetMessagesWindow`, `FleetGoNoGoWindow`, `FleetLogsWindow`,
`FleetOperatorLogWindow`, each with `hostWindow: mainWindow`) and the `RestartAllDialog` factory. After the tool drawer
come the three overlays: `FleetProximityBanner` (the red proximity strip) and `FleetFlightEndedNotice` (the notice of a
fleet flight that ended) at `z: QGroundControl.zOrderTopMost + 1` below the toolbar, and `FleetConfirmOverlay` (the
confirmation card of the fleet commands) at `zOrderTopMost + 2` over everything but the toolbar.
`finishCloseProcess()` saves a fleet flight in progress (`FleetFlightRecorder.saveIncompleteFlight()`) before the links
close.

### The Fly view

- `FlyViewWidgetLayer.qml` puts `FlyViewFleetPanel` (`id: fleetPanel`, objectName `flyViewFleetPanel`) at the bottom
  right above `bottomRightRowLayout`, takes its height out of `topRightPanel.maximumHeight`, hands its rectangle to
  `FlyViewOccluders` (new `fleetPanel` rect, so the map's vehicle follow treats it as covered), and shows the duplicate
  `MAV_SYSID` banner (`id: duplicateBanner`, objectName `fleetDuplicateBanner`) at the top centre.
- The panel owns its popups (`FleetArmReasonPopup`, `FleetSbcPopup`, the options popup `fleetOptionsPopup`) and the
  `FleetGroupsDialog` factory, and in its Table layout a compact `FleetTelemetryTable`. HOLD, LAND, the mode, START
  MISSION, FORCE ARM and REBOOT go through `mainWindow.fleetConfirmOverlay`; RTL and TAKEOFF go out at once.
- It hides while the video is full screen and while no vehicle is connected.

### The Fleet view

`src/FleetView` is a QML module of its own, `QGroundControl.FleetView` (library `FleetViewModule`), registered in
`src/CMakeLists.txt` (see [platform-and-build.md](platform-and-build.md)). `mainWindow.showFleetView(section)` loads
`qrc:/qml/QGroundControl/FleetView/FleetView.qml` into the tool drawer with upstream's `showTool()`, like Analyze or
Vehicle Configuration, then calls `showSection(section)` on it; nothing imports the module. Its side menu has 12 items
in four groups: Flight status and Flight summary are pages of the view, the others open the windows, the Plan view
panels (`planView.openFleetPanel()`), the parameter page, the Restart All dialog or the "BeSwarm Fleet" settings page.
The main menu opens it from its "Fleet" entry (`toolbar_viewFleet`), the fleet panel from its drone icon
(`fleetPanel_openFleetView`) and the flight ended notice from "Open summary".

### The maps

- `VehicleMapItem.qml` (Fly and Plan maps) paints a vehicle that has a fleet color
  (`BeSwarmFleetSettings.vehicleColor(id)`) as a `QGCColoredImage` silhouette in that exact color over a larger
  outline, white for the active vehicle and black for the others, at full opacity.
- `FlyViewMap.qml` (QtLocation, the default Fly map) and `FlyViewGeoMap.qml` (the GeoMap engine) circle each pair in
  `FleetProximityMonitor.alertPairs` in red, with the distance: a `MapItemView` of `MapQuickItem` holding a dashed
  `Shape` in the first, a `Repeater` of `GeoMapCircle` and `GeoMapMissionLabel` in the second. The circle is centred
  between the two vehicles with a radius of half their distance plus 1 m; each item is named
  `fleetProximityMapItem_<A>_<B>`.

### Stored UI state

`QGroundControl.saveGlobalSetting()` and `saveBoolGlobalSetting()` keep these keys in the `QSettings` group `QGCQml`:
`FlyViewFleetPanelExpanded`, `FleetPanelTableLayout`, `FleetMessagesWindowGeometry`, `FleetMessagesWindowTab`,
`FleetGoNoGoWindowGeometry`, `FleetLogsWindowGeometry` and `FleetOperatorLogWindowGeometry`. A window restores its saved
geometry only when the saved top-left corner is on a screen, and otherwise centres itself on `hostWindow`, but a window
wider or taller than `hostWindow` starts at its left or top edge instead of past it. The fleet preferences live in
`BeSwarmFleetSettings` (vehicle area).

### Registration

- `src/FlyView/CMakeLists.txt`: 11 `Fleet*.qml` and `FlyViewFleetPanel.qml` in the `QML_FILES` of
  `QGroundControl.FlyView`. `src/Toolbar/CMakeLists.txt`: `RestartAllDialog.qml` in `QGroundControl.Toolbar`.
  `src/FleetView/CMakeLists.txt`: the four files of `QGroundControl.FleetView`.
- `MainWindow.qml` already imported `QGroundControl.FlyView` and `QGroundControl.Toolbar`; `FleetFlightStatusPage.qml`
  imports `QGroundControl.FlyView` for `FleetTelemetryTable`. The C++ types come from the application module `QGC`
  through `import QGroundControl`.
- Every icon the fleet QML uses is an upstream file of `resources/InstrumentValueIcons` or `resources/` (`drone.svg`,
  `dashboard.svg`, `chat-bubble-dots.svg`, `clipboard.svg`, `volume-off.svg`, `XDelete.svg` and the like); the fleet
  QML adds no resource of its own (the fork's own resources are the branding files of
  [platform-and-build.md](platform-and-build.md)).

### Tests

`test/QmlUITests` holds six fleet UI tests, registered with `UT_REGISTER_TEST(..., TestLabel::Integration)` and an
`add_qgc_test(... LABELS Integration NoSanitizer ...)` line, plus `BeSwarmDocsTourUITest`, registered standalone so that
ctest and CI never run it. `FleetMissionUITest`, `FleetToolsUITest`, `FleetViewUITest`, `FlyViewFleetPanelUITest` and
the tour use the fork's `QmlUITestBase::scrollIntoAncestorFlickable()`. Under ctest on Windows (offscreen)
`FleetMissionUITest`, `FleetMultiVehicleUITest`, `FleetSbcColorsUITest` and `FleetToolsUITest` pass, while
`FleetViewUITest` and `FlyViewFleetPanelUITest` still fail there (section 8 of the main guide), so run them on screen,
one at a time.

| Test | What it covers in this area (and elsewhere) |
| --- | --- |
| `FlyViewFleetPanelUITest` | the fleet panel, its commands, layouts and size, `FleetConfirmOverlay`, `FleetArmReasonPopup` |
| `FleetSbcColorsUITest` | `FleetSbcPopup`, the vehicle colors on the panel and the map icons, the duplicate banner, target groups and RTL layers; the BeSwarm Fleet settings page |
| `FleetViewUITest` | the Fleet view and its pages, `FleetTelemetryTable`, `FleetSummaryTimeline`, the proximity banner, the flight ended notice |
| `FleetToolsUITest` | `FleetGoNoGoWindow`, `FleetLogsWindow`, `FleetOperatorLogWindow`, Restart All from the Fleet view; the parameter profiles and the fleet fence & rally |
| `FleetMultiVehicleUITest` | `FleetMessagesWindow` and its entry in the Vehicle Messages drawer; the parameter editor across vehicles |
| `FleetMissionUITest` | the fleet mission panel of the Plan view, opened from the Fleet view |
| `BeSwarmDocsTourUITest` | the screenshots of `docs/beswarm/guia-do-desenvolvedor.md` (`docs/beswarm/imagens`) |

Nothing runs the proximity circles of the maps in ctest; only the docs tour checks that one shows.

### What this area needs from the others

- Vehicle area: `BeSwarmFleetSettings`, `FleetCommandController`, `FleetRestartController`, `FleetRtlLayers`,
  `FleetProximityMonitor`, `FleetFlightRecorder`, `FleetOperatorLog`, `FleetGoNoGoModel`, `FleetMessageModel`
  (`multiVehicleManager.fleetMessages`), `FleetMessageFilterModel`, `FleetDuplicateIdDetector`
  (`multiVehicleManager.duplicateDetector`), `VehicleSbc` (`vehicle.sbc`), and the `Vehicle` hooks `audioMuted`,
  `firmwareLabel`, `fleetFirmwareSupported`, `prearmReasons`, `prearmReasonsTime` and `runPrearmChecks()`.
- Planning-and-tools area: `planView.openFleetPanel()`, the `FlyViewSettings` facts `fleetCommandAttempts` and
  `fleetCommandIntervalSec`, `FleetLogDownloader` and `FleetLogVehicle`, the settings page named "BeSwarm Fleet", and
  `QGroundControl.appName` returning the display name.
- Platform-and-build area: `add_subdirectory(FleetView)` and `FleetViewModule` in `src/CMakeLists.txt`; for the tests,
  the simulated onboard computer of `MockLink` (`setSbcSystemStatus()`, `setSbcSilent()`) and
  `MockConfiguration::setBoardUid()`.

## `src/MainWindow`

### `src/MainWindow/MainWindow.qml`

- **Status:** modified upstream file
- **Commits:** `bf73f4825` fix(fleet): show the proximity alert as a strip that covers no control; `3f2a50341`
  fix(fleet): never let saving the fleet flight stop the close; `8dc471cd9` fix(flyview): count "lost N s" from the link
  loss, not from the table row; `aece924c9` fix(fleet): save a fleet flight in progress as incomplete on close;
  `579b2e170` feat(fleet): show the flight status and the fleet flight summary; `0ce6fa090` feat(flyview): show the
  proximity alert and its settings; `9722aef81` feat(fleet): add the Fleet view and move the fleet tools into it;
  `c0f88575f` feat(flyview): add the fleet logs and operator log windows; `0feb070c1` feat(flyview): add the fleet
  go/no-go board; `8edd374b5` feat(toolbar): forget every vehicle from the main menu; `215fe860c` feat(flyview): show
  the messages of every vehicle in a window of their own
- **What changed:** four additive hunks (+215 −0).
  1. After `MainWindowSavedState { window: mainWindow }`: `FleetMessagesWindow { id: fleetMessagesWindow }`,
     `FleetGoNoGoWindow { id: fleetGoNoGoWindow }`, `FleetLogsWindow { id: fleetLogsWindow }` and
     `FleetOperatorLogWindow { id: fleetOperatorLogWindow }`, each with `hostWindow: mainWindow`;
     `QGCPopupDialogFactory { id: restartAllDialogFactory }` and its `Component { id: restartAllDialogComponent }`
     holding `RestartAllDialog { }`.
  2. After `showSettingsTool()`: `showFleetMessages(vehicleId)` (`fleetMessagesWindow.showForVehicle()`),
     `showFleetGoNoGo()` (`showBoard()`), `showFleetLogs()` (`showLogs()`), `showOperatorLog()` (`showLog()`),
     `showRestartAllDialog()` (`restartAllDialogFactory.open()`) and `showFleetView(section = "flightStatus")`, which
     calls `showTool(qsTr("Fleet"), "qrc:/qml/QGroundControl/FleetView/FleetView.qml",
     "/InstrumentValueIcons/drone.svg")` and then `toolDrawerLoader.item.showSection(section)`. Then the block "Fleet
     commands, shared by the fleet panel of the Fly View and the Fleet view": the aliases `fleetController` and
     `fleetConfirmOverlay`; the read-only `fleetTargetIds` (from `_computeFleetTargetIds()`: empty for `all`, the ids of
     `multiVehicleManager.selectedVehicles` for `selected`, otherwise the connected vehicles whose
     `BeSwarmFleetSettings.vehicleGroup(id)` is the target), `fleetRestrictToTargets` (target not `all`),
     `fleetTargetEmpty` and `fleetTargetWord` ("ALL", "SELECTED" or "GROUP %1"); `_fleetGroupsRevision`, bumped by a
     `Connections { target: BeSwarmFleetSettings }` on `groupsChanged`; `FleetCommandController { id:
     fleetCommandController }` bound to `targetVehicleIds`, `restrictToTargets` and `staggerIntervalMs`
     (`staggerIntervalSec * 1000` when `takeoffLandMode` is `oneByOne`, else 0); a `Connections` on
     `multiVehicleManager.vehicles` that cancels the confirmation when the count drops to 0; a
     `Connections { target: FleetRestartController }` whose `onRestartStarted` calls
     `fleetCommandController.cancelForRestart()` and `fleetCommandConfirmOverlay.cancel()`; `property var
     fleetLinkLostAtMs`, `_setFleetLinkLost(vehicleId, lost)` and an `Instantiator` over the vehicles whose
     `Connections` on `object.vehicleLinkManager` records `Date.now()` on `onCommunicationLostChanged`.
  3. In `finishCloseProcess()`, after `firstRunPromptManager.clearNextPromptSignal()` and before
     `QGroundControl.linkManager.shutdown()`: `FleetFlightRecorder.saveIncompleteFlight()` inside a `try` whose `catch`
     only calls `console.warn()`.
  4. After the tool drawer (`Rectangle { id: toolDrawer }`) and before the "Critical Vehicle Message Popup" section:
     `FleetProximityBanner { id: fleetProximityBanner }` (centred; `anchors.topMargin` is `ScreenTools.toolbarHeight`
     plus, while the notice shows, the notice's height and `_topBottomMargins * 2`; `maximumWidth` the window less two
     characters); `FleetFlightEndedNotice { id: fleetFlightEndedNotice }` (centred below the toolbar,
     `visible: active && flyView.visible && !toolDrawer.visible`), both at `z: QGroundControl.zOrderTopMost + 1`;
     `Connections { target: FleetFlightRecorder }` whose `onFlightEnded(fileName, totals)` calls
     `fleetFlightEndedNotice.showFlight()`; `FleetConfirmOverlay { id: fleetCommandConfirmOverlay }` with
     `anchors.fill: parent`, `anchors.topMargin: ScreenTools.toolbarHeight` and `z: QGroundControl.zOrderTopMost + 2`.
- **Why:** one command controller, one target and one confirmation for the panel and the Fleet view (`9722aef81`). The
  windows exist once for the whole program, and the Restart All dialog lives here because the menu that opens it
  closes. The link-loss time is kept here because the tables that show "lost N s" are built again every time they open
  (`8dc471cd9`). Removing the links on
  close would end a fleet flight in progress as if every link was lost, and a failed save must never stop the close
  (`aece924c9`, `3f2a50341`). The proximity strip covers no control and sits below the flight ended notice
  (`bf73f4825`).
- **Re-apply on conflict:** take upstream's file and add the four blocks back at their anchors. Keep the overlays after
  the tool drawer with their `z`, so they draw over the views and the tool drawer, and keep `saveIncompleteFlight()`
  before `linkManager.shutdown()`. Upstream names the blocks rely on: `MainWindowSavedState`, `showTool()`,
  `toolDrawerLoader`, `toolDrawer`, `flyView`, `showSettingsTool()`, `finishCloseProcess()`, `_topBottomMargins`,
  `ScreenTools.toolbarHeight`, `QGroundControl.zOrderTopMost`, `QGCPopupDialogFactory`,
  `multiVehicleManager.selectedVehicles` and `VehicleLinkManager`'s `communicationLostChanged`. The Fleet view also
  calls `planView`, `allowViewSwitch()`, `showPlanView()` and `showVehicleConfigParametersPage()` of this file. If
  upstream replaces `showTool()` or the tool drawer loader, `showFleetView()` must still load the page and call its
  `showSection()`. Keep every `mainWindow` member of the area summary's table: a renamed one breaks only at run time.
- **Tests:** `FleetViewUITest` (`_testNavigation`, `_testProximityBanner`, `_testFlightEndedNotice`),
  `FlyViewFleetPanelUITest`, `FleetToolsUITest` (`_testGoNoGoWindow`, `_testFleetLogsWindow`,
  `_testRestartAllFromFleetView`), `FleetMultiVehicleUITest`; the save on close: `FleetFlightLogTest` calls
  `saveIncompleteFlight()` directly, nothing tests the call from `finishCloseProcess()`.

## `src/FlyView`: upstream files modified by the fork

### `src/FlyView/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `579b2e170` feat(fleet): show the flight status and the fleet flight summary; `0ce6fa090`
  feat(flyview): show the proximity alert and its settings; `ff2dc0014` feat(flyview): add hold, mode for all, start
  mission and a table layout to the fleet panel; `c0f88575f` feat(flyview): add the fleet logs and operator log
  windows; `338560c05` feat(flyview): add fleet targets, staggered takeoff and RTL layers to the panel; `0feb070c1`
  feat(flyview): add the fleet go/no-go board; `54ddaa4bc` feat(flyview): show the SBC, vehicle colors and duplicate
  ids; `215fe860c` feat(flyview): show the messages of every vehicle in a window of their own; `cddd6f0ae`
  feat(flyview): rework the fleet panel for readiness, mute and force arm; `6a7b8d70c` feat(flyview): add a centered
  confirmation overlay for fleet commands; `7a11df075` feat(flyview): add collapsible fleet panel with vehicle link
  status
- **What changed:** adds 12 names to the `QML_FILES` of `qt_add_qml_module(FlyViewModule URI QGroundControl.FlyView
  ...)`: after `FixedWingChecklist.qml`, `FleetConfirmOverlay.qml`, `FleetFlightEndedNotice.qml`,
  `FleetGoNoGoWindow.qml`, `FleetGroupsDialog.qml`, `FleetLogsWindow.qml`, `FleetOperatorLogWindow.qml`,
  `FleetProximityBanner.qml`, then, out of alphabetical order, `FleetArmReasonPopup.qml`, `FleetMessagesWindow.qml`,
  `FleetSbcPopup.qml` and `FleetTelemetryTable.qml`; after `FlyViewCustomLayer.qml`, `FlyViewFleetPanel.qml`.
- **Why:** this list is the whole registration of the fleet QML of the Fly view; `MainWindow.qml` and the Fleet view
  reach the types through `import QGroundControl.FlyView`.
- **Re-apply on conflict:** take upstream's file and add the 12 names back to `QML_FILES` (in alphabetical order is
  fine). `git diff 6eb58f084 master -- src/FlyView/CMakeLists.txt | grep '^+[^+]'` lists them.
- **Tests:** the build; a missing name shows as "... is not a type" when the QML loads, which every fleet UI test hits.

### `src/FlyView/FlyViewWidgetLayer.qml`

- **Status:** modified upstream file
- **Commits:** `bd9fb93bd` fix(flyview): give the fleet panel the right column when the multi-vehicle
  panel is off; `bdc441885` fix(flyview): let the fleet panel grow to keep one vehicle whole; `9722aef81` feat(fleet):
  add the Fleet view and move the fleet tools into it; `54ddaa4bc` feat(flyview): show the SBC, vehicle colors and
  duplicate ids; `84141be4a` fix(flyview): keep the fleet panel below the camera controls; `83120084e` feat(flyview):
  add takeoff, reboot and resend fields to the fleet panel and confirm Land and Reboot in the center; `ae05a5dea`
  fix(flyview): keep the fleet action buttons in place while commands retry; `7a11df075` feat(flyview): add collapsible
  fleet panel with vehicle link status
- **What changed:**
  - `QGCPalette { id: qgcPal }` after the private properties.
  - In `FlyViewOccluders { id: _occluders }`, after `bottomRight`: `fleetPanel:` the panel's rectangle while it is
    visible, otherwise an empty rect at the bottom-right corner.
  - `objectName: "flyViewTopRightPanel"` on `FlyViewTopRightPanel { id: topRightPanel }` and
    `objectName: "flyViewTopRightColumn"` on `FlyViewTopRightColumnLayout { id: topRightColumnLayout }`, for the tests.
  - The one changed upstream line: `topRightPanel.maximumHeight` also subtracts `fleetPanel.height + _margins * 2` while
    the panel is visible.
  - After `FlyViewBottomRightRowLayout { id: bottomRightRowLayout }`: `FlyViewFleetPanel { id: fleetPanel }`, anchored
    right and to `bottomRightRowLayout.top` with `_margins * 2`. `maximumHeight` is the smaller of 45 % of the layer
    (only while the multi-vehicle panel `topRightPanel` shows; without it, the whole layer) and the room from the bottom
    of `topRightColumnLayout` (the camera controls, while visible) down to the bottom row; `availableHeight` is the room
    down from `topRightPanel.y + topRightPanel.minimumHeight` when the multi-vehicle panel shows, else from the bottom
    of `topRightColumnLayout`.
  - After `VehicleWarnings`: `Rectangle { id: duplicateBanner; objectName: "fleetDuplicateBanner" }` at the top centre,
    `z: QGroundControl.zOrderTopMost`, `qgcPal.colorRed`, as wide as half the layer up to 70 characters, visible while
    `QGroundControl.multiVehicleManager.duplicateDetector.duplicateIds` is not empty, with the text "Two drones are
    using MAV_SYSID %1. The ground station sees them as one vehicle and mixes their data. Land one of them, change its
    SYSID_THISMAV and reboot it."
- **Why:** the panel sits at the bottom right, under the operator's hand, never over the camera controls (`84141be4a`),
  and may take room from the multi-vehicle panel down to that panel's minimum height to keep one vehicle whole
  (`bdc441885`). The 45 % share only makes room for the multi-vehicle panel: without that panel the fleet panel takes
  the right column (`bd9fb93bd`), so a 1600×900 window shows two vehicle cards. The occluder keeps the map
  from following a vehicle under the panel. Two vehicles with one `MAV_SYSID` must be noticed from anywhere in the Fly
  view.
- **Re-apply on conflict:** take upstream's file; re-add the palette, the `fleetPanel` occluder binding, the two
  `objectName`s, the panel block after the bottom-right row and the banner after `VehicleWarnings`, and put the
  `fleetPanel` term back into `topRightPanel.maximumHeight`. Uses `FlyViewTopRightPanel.minimumHeight`,
  `FlyViewTopRightColumnLayout` (its `childrenRect`), `FlyViewBottomRightRowLayout`, `_margins` and `FlyViewOccluders`.
  If upstream moves the bottom-right controls or the top-right panels, keep the panel above the bottom-right row, below
  whatever the top right shows, and recompute both heights from the new neighbours; the layout tests below measure the
  result.
- **Tests:** `FlyViewFleetPanelUITest` (`_testFleetPanelLayoutWithMultiVehiclePanel`,
  `_testFleetPanelStaysBelowCameraControls`, `_testFleetPanelShowsTwoVehiclesWithoutMultiVehiclePanel`,
  `_testActionButtonsStayPutWhileRetrying`), `FleetSbcColorsUITest::_testDuplicateBanner`.

### `src/FlyView/FlyViewOccluders.qml`

- **Status:** modified upstream file
- **Commits:** `7a11df075` feat(flyview): add collapsible fleet panel with vehicle link status
- **What changed:** adds `property rect fleetPanel` after `bottomRight`, and `"fleetPanel"` after `"bottomRight"` in the
  `types` array.
- **Why:** `all` (the non-empty rects of `types`) feeds `FlyView.qml`'s `_mapOccluders`, which the maps use to keep a
  followed vehicle out from under the widgets; the fleet panel covers the map like the other widgets.
- **Re-apply on conflict:** add the property and the `types` entry back. If upstream replaces the occluder list with
  another mechanism, register the panel's rectangle there; `FlyViewWidgetLayer.qml` sets it.
- **Tests:** none of its own; upstream's `FlyViewOccluderUITest` covers the mechanism.

### `src/FlyView/FlyViewMap.qml`

- **Status:** modified upstream file
- **Commits:** `69d03e8fe` fix(flyview): circle vehicles that are too close on the default Fly map
- **What changed:** `import QtQuick.Shapes` after `import QtQuick.Layouts`. After the `MapItemView` of
  `ProximityRadarMapView` ("Add distance sensor view") and before the ADS-B `MapItemView`: a `MapItemView` with
  `model: FleetProximityMonitor.alertPairs` whose delegate is a `MapQuickItem { id: proximityPair }`, objectName
  `"fleetProximityMapItem_" + vehicleA + "_" + vehicleB`. It finds both vehicles with
  `multiVehicleManager.getVehicleById()`, sits at their midpoint (hidden while either coordinate is invalid) at
  `z: QGroundControl.zOrderVehicles - 1`, and sizes its `sourceItem` to a radius of `distance / 2 + 1` metres using
  `_pixelsPerMeter` (from `_root.toCoordinate()` of two points 100 px apart at the map's centre, re-read on `zoomLevel`
  and `center`), capped at four times the larger side of the map. The source item holds a `Shape` with a red
  (`QGroundControl.globalPalette.colorRed`) `ShapePath`, `ShapePath.DashLine`, `dashPattern: [ 4, 3 ]`, transparent fill
  and a full-circle `PathAngleArc`, and a bold red `QGCLabel` "%1 m" (one decimal) above it.
- **Why:** the proximity circle was only on the GeoMap engine; the QtLocation map is the default Fly map.
- **Re-apply on conflict:** take upstream's file, re-add the import and the `MapItemView` next to the other per-vehicle
  map items. Uses the QtLocation `MapQuickItem`, `_root.toCoordinate()`, `zoomLevel`, `center`,
  `QGroundControl.zOrderVehicles` and `QGroundControl.globalPalette`. The `alertPairs` entries carry `vehicleA`,
  `vehicleB` and `distance`, sorted by distance (vehicle area).
- **Tests:** none in ctest; `BeSwarmDocsTourUITest` (screen `proximidade`) checks that a `fleetProximityMapItem_` item
  shows. `FleetProximityMonitorTest` covers `alertPairs`.

### `src/FlyView/FlyViewGeoMap.qml`

- **Status:** modified upstream file
- **Commits:** `0ce6fa090` feat(flyview): show the proximity alert and its settings
- **What changed:** after the `Repeater` of `FlyViewGeoProximityRadar` ("Proximity sensor arcs per vehicle") and before
  the ADS-B `Repeater`: a `Repeater` with `model: FleetProximityMonitor.alertPairs` whose delegate is an
  `Item { id: proximityPair }` named `"fleetProximityMapItem_" + vehicleA + "_" + vehicleB`, visible while both vehicles
  have a valid coordinate, with a `GeoMapCircle` (`center` the midpoint, `radiusMeters: distance / 2 + 1`,
  `strokeColor: QGroundControl.globalPalette.colorRed`, `altitudeMode: GeoMapItem.ClampToGround`) and a
  `GeoMapMissionLabel` with the label "%1 m", both on `root.scene` and `root.surfaceModel`.
- **Why:** the proximity alert, drawn on the GeoMap Fly map (`0ce6fa090`); `FlyViewMap.qml` draws the same on the
  default map.
- **Re-apply on conflict:** take upstream's file and re-add the `Repeater` among the other per-vehicle repeaters. Uses
  upstream `GeoMapCircle`, `GeoMapMissionLabel`, `GeoMapItem.ClampToGround` and the `scene` and `surfaceModel`
  properties of the GeoMap items; if upstream renames them, follow the other GeoMap items of this file.
- **Tests:** none; `FleetProximityMonitorTest` covers `alertPairs`.

### `src/FlyView/PreFlightSoundCheck.qml`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** `manualText` reads `qsTr("%1 audio output enabled. System audio output enabled,
  too?").arg(QGroundControl.appName)` and `telemetryTextFailure` reads `qsTr("%1 audio output is disabled. Please enable
  it under application settings->general to hear audio warnings!").arg(QGroundControl.appName)`, where both said "QGC".
- **Why:** branding: the user sees the display name (section 7 of the main guide).
- **Re-apply on conflict:** take upstream's file and put the `%1` with `.arg(QGroundControl.appName)` back into both
  texts.
- **Tests:** none.

### `src/FlyView/ProximityRadarVideoView.qml`

- **Status:** modified upstream file
- **Commits:** `26bff8824` fix(FlyView): keep the proximity radar transforms finite
- **What changed:** the `Scale` of the label layer gives `xScale` and `yScale` 1 while `_minlength` is 0, and the
  `Translate` of each sector label moves it by a `_distance` that is 0 for a sector without a reading (NaN in
  `proximityValues.rgRotationValues`).
- **Why:** the radar fills the video view of the Fly view, which is 0 × 0 while the video is hidden, so the scale was
  0 / 0, and a sector without a reading moved its hidden label by NaN. Qt's debug build stops on those NaN transforms
  (assertion `!std::isnan(value)` in `qnumeric.h`) once proximity data arrives; release builds draw nothing wrong,
  since the radar and those labels are hidden then.
- **Re-apply on conflict:** keep upstream's file and guard the two scales and the two translations again; drop the
  guards once upstream's version avoids the NaN itself.
- **Tests:** `FlyViewProximityRadarUITest` under ctest on Windows (`_testRadarVisibleWithProximity` exited with
  `0xc0000409` before).

## `src/FlyView`: the fleet panel

### `src/FlyView/FlyViewFleetPanel.qml`

- **Status:** added by the fork
- **Commits:** `59c59809c` fix(fleet): scroll the panel rows and the mode list that do not fit; `bdc441885`
  fix(flyview): let the fleet panel grow to keep one vehicle whole; `7a6c1669b` fix(fleet): refresh the common flight
  modes when a vehicle reports them; `579b2e170` feat(fleet): show the flight status and the fleet flight summary;
  `ff2dc0014` feat(flyview): add hold, mode for all, start mission and a table layout to the fleet panel; `9722aef81`
  feat(fleet): add the Fleet view and move the fleet tools into it; `71d94241a` fix(fleet): put the RTL altitude back
  only where the layer is still there; `e15e056d8` fix(fleet): refuse fleet commands without a target and record every
  command; `8c9ef16a6` fix(flyview): let the fleet panel grow for the command summary and Stop button; `338560c05`
  feat(flyview): add fleet targets, staggered takeoff and RTL layers to the panel; `0feb070c1` feat(flyview): add the
  fleet go/no-go board; `54ddaa4bc` feat(flyview): show the SBC, vehicle colors and duplicate ids; `91cb5e336`
  fix(flyview): use the existing text color in the fleet panel; `cddd6f0ae` feat(flyview): rework the fleet panel for
  readiness, mute and force arm; `83120084e` feat(flyview): add takeoff, reboot and resend fields to the fleet panel and
  confirm Land and Reboot in the center; `ae05a5dea` fix(flyview): keep the fleet action buttons in place while commands
  retry; `f1af36671` feat(flyview): send fleet RTL at once, confirm fleet Land and expose the attempts setting;
  `7a11df075` feat(flyview): add collapsible fleet panel with vehicle link status
- **Purpose:** the fleet panel of the Fly view (objectName `flyViewFleetPanel`), from top to bottom:
  - Size: `contentScale` 1.5 enlarges fonts, buttons, fields, dots and icons; the width is 36 characters times the
    scale, or the compact table's width in the Table layout. The height grows above `maximumHeight`, within
    `availableHeight`, only to keep one vehicle card or table row whole (`_listSpareHeight`, set by a delayed
    `Binding`, and `_shortestHeight`) and to fit the command summary and Stop button (`_commandExtrasHeight`), so the
    buttons below keep their place (`ae05a5dea`, `8c9ef16a6`, `bdc441885`). Hidden while
    `QGroundControl.videoManager.fullScreen` or with no vehicle.
  - Header (`fleetPanelHeader`; a click toggles the list and saves `FlyViewFleetPanelExpanded`): "Fleet (N)", armed
    count (`fleetArmedCountLabel`), lost count, mute all (`fleetMuteAllButton`, calls
    `multiVehicleManager.setAllVehiclesAudioMuted()`), Go/No-Go (`fleetGoNoGoButton`), messages
    (`fleetMessagesButton`, `showFleetMessages(-1)`), the chevron (`fleetPanelToggle`); on a second line the Cards and
    Table switch (`fleetPanel_layoutCards`, `fleetPanel_layoutTable`, saved as `FleetPanelTableLayout`) and the Fleet
    view icon (`fleetPanel_openFleetView`).
  - "Mixed firmware" warning (`fleetMixedFirmwareLabel`) when the `firmwareLabel`s differ.
  - Table layout: `FleetTelemetryTable` with `compact: true` (`fleetPanel_table`, rows `fleetPanel_tableRow_<id>`).
  - Cards layout: `QGCListView` `fleetVehicleList` on `multiVehicleManager.vehicles`, one card per vehicle
    (`fleetVehicleRow_<id>`; a click makes it the active vehicle): color stripe (`fleetColorStripe_<id>`), name, mode
    and armed state; link pill (`fleetLinkPill_`, `fleetLinkDot_`, `fleetLinkPillText_<id>`); readiness pill
    (`fleetArmableButton_`, `fleetArmableDot_`, `fleetArmableText_<id>`: armed, ready, not ready or unknown from
    `vehicle.readiness`) that opens `FleetArmReasonPopup`; SBC pill (`fleetSbcButton_`, `fleetSbcDot_<id>`, whose
    `sbcStatus` is none, lost, warning, idle or running, warning for an SBC in error, at `sbcTemperatureWarnC` or with
    a script version other than the most common one) that opens `FleetSbcPopup`; mute (`fleetMuteButton_<id>`,
    toggles `vehicle.audioMuted`); link text (`fleetLinkText_<id>`: primary link name with loss %, "Comm Lost" or "No
    link"); firmware (`fleetFirmwareText_<id>`, warning color unless `fleetFirmwareSupported`); RTL layer and group
    (`fleetLayerText_<id>`, from `FleetRtlLayers.layerFor()`, `currentAltitude()` and `vehicleGroup()`); "Not
    compatible: needs ArduPilot 4.7 or newer" (`fleetIncompatibleText_<id>`); the duplicate id line
    (`fleetDuplicateText_<id>`, with a red border on the card); the command status (`fleetCommandStatus_<id>`, from
    `controller.vehicleStatus`).
  - Command summary (`fleetSummary`, "%1: %2 of %3 confirmed, %4 failed") and Stop (`fleetStopButton`,
    `controller.cancel()`), above the buttons so the panel grows upwards.
  - Options (`fleetOptionsRow`): the chips `fleetTargetChip`, `fleetReturnChip` and `fleetTakeoffChip` open
    `fleetOptionsPopup` with the choices `fleetOption_<kind>_<value>`: target `all`, `A`, `B`, `C`, `selected` (plus
    "Edit groups…", `fleetEditGroupsButton`, which opens `FleetGroupsDialog`); return `same` or `layers` (layers calls
    `FleetRtlLayers.enable(layerBaseM, layerStepM)`, same calls `disable()`; fields `fleetLayerBaseField` and
    `fleetLayerStepField`); takeoff and land `together` or `oneByOne` (field `fleetStaggerField` for
    `staggerIntervalSec`). A press outside closes a popup, and a click on its own chip within 300 ms does not reopen it.
  - "No vehicle is in the target: the commands are off." (`fleetTargetEmptyText`); every command button is disabled
    then.
  - `fleetStopRow`: "HOLD <target>" (`fleetHoldAllButton`, `confirmOverlay.confirmHold()`), "RTL <target>"
    (`fleetRtlAllButton`, `controller.rtlAll()` at once) and "LAND <target>" (`fleetLandAllButton`,
    `confirmOverlay.confirmLand()`); `_fittedPointSize()` shrinks a label to fit its button.
  - `fleetLowerRows`, a `QGCFlickable` that scrolls when the panel is too short (`59c59809c`): the mode row
    (`fleetModeRow`: `fleetModeCombo` of `controller.commonFlightModes()`, refreshed on the target, the lost count, the
    vehicle count, each vehicle's `flightModesChanged` and when the list opens; `fleetModeSetButton` calls
    `confirmSetMode()`); `fleetTakeoffMissionRow` ("TAKEOFF <target> 5 m", `fleetTakeoffAllButton`,
    `controller.takeoffAll()` at once; `fleetStartMissionAllButton`, `confirmStartMission()`); `fleetForceArmRow`
    (`fleetForceArmAllButton`, enabled while a target vehicle is disarmed, a two-step confirmation with a check box per
    disarmed vehicle, then `controller.forceArmVehicles(ids)`; `fleetRebootAllButton`, a two-step confirmation that
    counts the armed vehicles, then `controller.rebootAll()`); `fleetResendRow` ("Send N times, every N", the
    `FactTextField`s `fleetAttemptsField` and `fleetIntervalField`).
  - On `FleetRestartController.restartStarted` it closes its three popups; the main window stops the command.
- **Why:** one place in the Fly view to see every vehicle and command the fleet. RTL must leave at once, and TAKEOFF ALL
  only takes vehicles on the ground to 5 m, so both skip the confirmation (`f1af36671`, `83120084e`).
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; placed by `FlyViewWidgetLayer.qml`. Fork:
  `mainWindow.fleetController`, `fleetConfirmOverlay`, `fleetTargetIds`, `fleetTargetEmpty`, `fleetTargetWord`, the
  `show*` functions; `FleetCommandController` (its `Command`, `VehicleState` and `TakeoffStep` enums, `vehicleStatus`,
  `activeCommand`, `busy`, `takeoffAltitude`), `BeSwarmFleetSettings`, `FleetRtlLayers`, `FleetRestartController`,
  `multiVehicleManager.duplicateDetector` and the mute calls, `VehicleSbc`, the `Vehicle` hooks `audioMuted`,
  `firmwareLabel`, `fleetFirmwareSupported` and `prearmReasons`; the facts `fleetCommandAttempts` and
  `fleetCommandIntervalSec` (planning-and-tools area). Upstream: `Vehicle.readiness` (`canArm`, `status`,
  `VehicleReadiness.Status`), `vehicleLinkManager.primaryLinkName` and `communicationLost`, `mavlinkLossPercent`,
  `flightMode`, `armed`, `QGroundControl.loadBoolGlobalSetting()` and `saveBoolGlobalSetting()`,
  `QGroundControl.videoManager.fullScreen`, `QGCListView`, `QGCFlickable`, `QGCComboBox` (`alternateText`), `QGCButton`
  (`backgroundColor`, `textColor`, `heightFactor`, `pointSize`), `FactTextField`, `QGCColoredImage`, `QGCMouseArea`
  (`fillItem`), `DeadMouseArea`, `QGCPopupDialogFactory`.
- **Tests:** `FlyViewFleetPanelUITest` (every test); `FleetSbcColorsUITest` (`_testSbcLabelAndBalloon`,
  `_testVehicleColor`, `_testDuplicateBanner`, `_testTargetGroupAndLayers`); `FleetToolsUITest::_testGoNoGoWindow`
  (Go/No-Go button); `FleetMultiVehicleUITest` (messages button).

### `src/FlyView/FleetTelemetryTable.qml`

- **Status:** added by the fork
- **Commits:** `34231b3dc` fix(fleet): make the warnings of a proximity alert row readable; `292d33f26` fix(fleet): show
  whole vehicle names and values in the fleet tables; `d47505760` fix(flyview): show the nearest vehicle in red only
  during a proximity alert; `8dc471cd9` fix(flyview): count "lost N s" from the link loss, not from the table row;
  `bdc441885` fix(flyview): let the fleet panel grow to keep one vehicle whole; `72914f619` fix(flyview): stop the fleet
  telemetry table warning when a vehicle leaves; `7bd7b02e5` fix(fleet): confirm fleet commands for the vehicles they
  reach; `ff2dc0014` feat(flyview): add hold, mode for all, start mission and a table layout to the fleet panel
- **Purpose:** the flight telemetry of every connected vehicle, one row each (a `Repeater` on
  `multiVehicleManager.vehicles`). Properties: `compact`, `fontPointSize`, `rowNamePrefix`, `cellNamePrefix` (cells are
  named `<prefix><id>_<key>`), and the read-only `contentWidth`, `contentHeight` and `minimumContentHeight` (titles and
  one row). Compact columns (fleet panel): Vehicle, Mode, Alt, Battery, Nearest, Link. Full columns (Flight status
  page): Vehicle, Mode, Alt (m), Speed (m/s), Battery (% · V), Time left, GPS (sats · HDOP), Waypoint, Link loss (%),
  Home (m), Nearest.
  - Values: upstream facts (`altitudeRelative`, `groundSpeed`, the first battery's `percentRemaining`, `voltage` and
    `timeRemaining`, `gps.count`, `gps.hdop`, `missionItemIndex`, `distanceToHome`, `mavlinkLossPercent`), the nearest
    vehicle from `FleetProximityMonitor.nearest[id]` (`vehicleId`, `distance`, `inAlert`), the waypoint as "i / N" only
    in the mission mode, with N = `mainWindow.fleetController.missionItemCount(id) - 1` (item 0 is home), and "lost N s"
    from `mainWindow.fleetLinkLostAtMs` (`8dc471cd9`).
  - Colors: the MAV_SYSID stripe from `BeSwarmFleetSettings.vehicleColor()`; battery and time left in orange below
    `batteryWarnPct`; a row in proximity alert tinted red, Nearest red only while `inAlert` (`d47505760`), and on that
    red a warning cell gets a filled background so its text reads (`34231b3dc`); grey text without a link.
  - Widths: the name column fits "Vehicle 255" and the nearest column its widest value, never less than one under a
    kilometre away (`292d33f26`).
  - A 1 s timer refreshes the clock while visible; a click on a row makes the vehicle active. Cells take the row height,
    not `parent.height`, because the `Repeater` unparents them while it tears a row down (`72914f619`).
- **Why:** a compact view of the whole fleet, shared by the fleet panel and the Flight status page.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; used by `FlyViewFleetPanel.qml` and
  `src/FleetView/FleetFlightStatusPage.qml`. Fork: `FleetProximityMonitor.nearest`, `BeSwarmFleetSettings`,
  `mainWindow.fleetController.missionItemCount()`, `mainWindow.fleetLinkLostAtMs`. Upstream: the facts above,
  `vehicle.batteries`, `missionFlightMode`, `QGCFlickable`, `FontMetrics` on `ScreenTools.normalFontFamily`.
- **Tests:** `FlyViewFleetPanelUITest` (`_testTableLayout`, `_testTableShowsWholeTexts`), `FleetViewUITest`
  (`_testFlightStatusTable`, `_testProximityBanner`).

### `src/FlyView/FleetArmReasonPopup.qml`

- **Status:** added by the fork
- **Commits:** `cddd6f0ae` feat(flyview): rework the fleet panel for readiness, mute and force arm
- **Purpose:** the balloon left of the fleet panel that says whether one vehicle can arm and, when it cannot, the
  pre-arm reasons it reported in the last 35 s (a `Popup`, objectName `fleetArmReasonPopup`). Properties `vehicle`,
  `anchorItem`, `fontPointSize`, `armableStatus` (`armed`, `ready`, `notReady`, `unknown`, set by the panel) and
  `statusColor`. `openFor(vehicle, anchorItem)` toggles it and ignores the click that arrives within 300 ms of the
  press that closed it; `_position()` puts it left of the panel, kept inside the window, with an arrow at the pill. It
  shows a title (`fleetArmReasonTitle`), a body (`fleetArmReasonBody`), the reasons (`fleetArmReasonList`, from
  `vehicle.prearmReasons`), their age (`fleetArmReasonAge`, from `prearmReasonsTime`, refreshed every second) and the
  buttons `fleetArmReasonClose`, `fleetArmReasonCheckAgain` (`vehicle.runPrearmChecks()`, off while armed) and
  `fleetArmReasonMessages` (`mainWindow.showFleetMessages(id)`). It closes when its vehicle goes away.
- **Why:** the operator sees why a vehicle will not arm without opening its messages.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; instantiated once in `FlyViewFleetPanel.qml`
  (`id: armReasonPopup`). Fork: `Vehicle.prearmReasons`, `prearmReasonsTime`, `runPrearmChecks()`. Upstream:
  `vehicleLinkManager.communicationLost`, Qt Quick Controls `Popup`.
- **Tests:** `FlyViewFleetPanelUITest` (`_testArmReasonBalloon`, `_testArmablePillFollowsReadiness`);
  `VehiclePrearmReasonsTest` for the reasons.

### `src/FlyView/FleetSbcPopup.qml`

- **Status:** added by the fork
- **Commits:** `54ddaa4bc` feat(flyview): show the SBC, vehicle colors and duplicate ids
- **Purpose:** the balloon left of the fleet panel with the onboard computer (SBC) of one vehicle (`Popup`, objectName
  `fleetSbcPopup`). Properties `vehicle`, `anchorItem`, `fontPointSize`, `sbcStatus` (`none`, `lost`, `warning`,
  `idle`, `running`, set by the panel), `statusColor` and `fleetVersion` (the script version most SBCs report). Same
  `openFor()` and positioning as `FleetArmReasonPopup.qml`. The grid `fleetSbcDetails` shows Script
  (`fleetSbcScript`, from `VehicleSbc.State`), Last message (`fleetSbcLastMessage`), Script version (`fleetSbcVersion`,
  in the warning color with "· fleet uses X" when it differs), Host (`fleetSbcHost`, host name and serial), CPU
  (`fleetSbcCpu`, load and temperature, in the error color from `BeSwarmFleetSettings.sbcTemperatureWarnC`), Memory
  (`fleetSbcMemory`), Disk (`fleetSbcDisk`) and Up for (`fleetSbcUptime`); unknown values show "—". Buttons
  `fleetSbcStart`, `fleetSbcStop`, `fleetSbcRestart` (`startScript()`, `stopScript()`, `restartScript()`) and
  `fleetSbcReboot` (`reboot()` after a `QGroundControl.showMessageDialog()` confirmation), off while the status is
  `none` or `lost`; `fleetSbcMessages` opens the vehicle's messages.
- **Why:** the state and the controls of each vehicle's SBC from the fleet panel.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; instantiated once in `FlyViewFleetPanel.qml`
  (`id: sbcPopup`). Fork: `vehicle.sbc` (`VehicleSbc`: `state`, `lastMessage`, `softwareVersion`, `hostname`,
  `serialNumber`, `cpuLoadPct`, `cpuTemperatureC`, `ramUsedMiB`, `ramTotalMiB`, `diskUsedPct`, `uptimeSec`, the four
  invokables), `BeSwarmFleetSettings`, `mainWindow.showFleetMessages()`. Upstream: `QGroundControl.showMessageDialog()`.
- **Tests:** `FleetSbcColorsUITest::_testSbcLabelAndBalloon`; `VehicleSbcTest` for `VehicleSbc`.

### `src/FlyView/FleetGroupsDialog.qml`

- **Status:** added by the fork
- **Commits:** `338560c05` feat(flyview): add fleet targets, staggered takeoff and RTL layers to the panel
- **Purpose:** the "Fleet groups" dialog (`QGCPopupDialog`, objectName `fleetGroupsDialog`, Close button): one row per
  MAV_SYSID (the connected vehicles and every id with a stored color, sorted) with its color dot and the buttons
  `fleetGroup_<id>_A`, `_B`, `_C` and `_none`, which call `BeSwarmFleetSettings.setVehicleGroup(id, group)`. A
  `_revision` counter, bumped on `colorsChanged` and `groupsChanged`, makes the bindings follow the colors and groups,
  which are not properties.
- **Why:** the groups are the targets "Group A/B/C" of the fleet commands, kept by MAV_SYSID between runs.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; opened by the factory `fleetGroupsDialogFactory` of
  `FlyViewFleetPanel.qml` ("Edit groups…"). Fork: `BeSwarmFleetSettings` (`colorEntries`, `vehicleColor()`,
  `vehicleGroup()`, `setVehicleGroup()`). Upstream: `QGCPopupDialog`.
- **Tests:** `FleetSbcColorsUITest::_testTargetGroupAndLayers`.

## `src/FlyView`: overlays shown by the main window

### `src/FlyView/FleetConfirmOverlay.qml`

- **Status:** added by the fork
- **Commits:** `c37ab5bdc` fix(fleet): start the mission only on the vehicles its confirmation showed; `86a444f84`
  fix(fleet): let HOLD ALL stop vehicles that are still taking off; `7bd7b02e5` fix(fleet): confirm fleet commands for
  the vehicles they reach; `579b2e170` feat(fleet): show the flight status and the fleet flight summary; `ff2dc0014`
  feat(flyview): add hold, mode for all, start mission and a table layout to the fleet panel; `cdf1b5adb`
  fix(flyview): format only the confirmation texts that have a count; `cddd6f0ae` feat(flyview): rework the fleet panel
  for readiness, mute and force arm; `6a7b8d70c` feat(flyview): add a centered confirmation overlay for fleet commands
- **Purpose:** the confirmation of the fleet commands (objectName `fleetConfirmOverlay`): a dimmed backdrop that blocks
  clicks and a card in the middle (`fleetConfirmCard`) whose frame blinks in the step's accent color.
  - `show(steps, onAccepted)`: one or two steps `{ title, message, confirmText, accentColor }`, accepted one after the
    other; `onAccepted` runs after the last. The first step may list `vehicles` (rows `{ vehicleId, name, dotColor, now,
    nowColor, outcome, outcomeColor, outcomeBold, selectable }`) with `vehicleColumns` and `selectedCountText`: each
    selectable vehicle gets a check box (`fleetConfirmVehicle_<id>`), starts checked, `%1` in the texts becomes the
    checked count (only in texts that hold it, `cdf1b5adb`), and `onAccepted` receives `selectedVehicleIds`. With
    `listOnly: true` the vehicles are only listed (three columns, unselectable rows dimmed) and `rebuild` builds the
    card again when the target no longer matches the rows: on accept, on a target change and on a vehicle count change
    (`7bd7b02e5`). `cancel()` closes it. After each accept but the last, and after a rebuild, the accept button shows
    "Wait" for `secondStepDelayMs` (1500 ms), so a double tap cannot pass both steps.
  - The confirmations the panel and the Fleet view share, on the target vehicles of `mainWindow` sorted by id:
    `confirmLand()` (the count of armed targets, then `fleetController.landAll()`); `confirmHold()` (rows: no hold mode
    "Not supported", not underway and not taking off per `isTakingOff(id)` "Skipped (not flying)", no link "May not
    arrive (comm lost)", else the hold mode with "(leaves its mission)" or "(stops its takeoff)"; then `holdAll()`);
    `confirmSetMode(mode)` (no such mode, already in it, no link; then `setModeAll(mode)`); `confirmStartMission()`
    (fewer than 2 mission items "Skipped (no mission)", no link "Skipped (comm lost)", underway "Switch to <mission
    mode>", else "Take off N s later" by its place in a one-by-one start; then `startMissionAll(startingIds)` with only
    the vehicles the card showed as starting, `c37ab5bdc`).
  - Items: `fleetConfirmTitle`, `fleetConfirmMessage`, `fleetConfirmVehicleList`, `fleetConfirmSelectedCount`,
    `fleetConfirmStep` ("Step %1 of %2"), `fleetConfirmCancelButton`, `fleetConfirmAcceptButton`.
- **Why:** a fleet command reaches many vehicles at once, so it is confirmed in the middle of the screen with what each
  vehicle will do; the card lists only the vehicles it will reach, and the command acts on those.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; one instance in `MainWindow.qml`
  (`mainWindow.fleetConfirmOverlay`). The two-step and selection callers are `FlyViewFleetPanel.qml`'s
  `_confirmReboot()` and `_confirmForceArm()`. Fork: `mainWindow.fleetController` (`landAll()`, `holdAll()`,
  `setModeAll()`, `startMissionAll()`, `isTakingOff()`, `missionItemCount()`, `staggerIntervalMs`),
  `mainWindow.fleetTargetIds`, `fleetRestrictToTargets`, `fleetTargetWord`, `BeSwarmFleetSettings.vehicleColor()`.
  Upstream: `Vehicle.pauseFlightMode`, `missionFlightMode`, `flightModes`, `flightMode`, `underway`, `armed`,
  `DeadMouseArea`.
- **Tests:** `FlyViewFleetPanelUITest` (`_testLandAllConfirmsInCenterOverlay`, `_testLandOverlayCancelSendsNothing`,
  `_testRebootNeedsTwoConfirmations`, `_testConfirmOverlayClosesWhenFleetEmpty`, `_testHoldConfirm`, `_testModeRow`,
  `_testStartMissionConfirm`, `_testForceArmChoosesVehicles`).

### `src/FlyView/FleetProximityBanner.qml`

- **Status:** added by the fork
- **Commits:** `bf73f4825` fix(fleet): show the proximity alert as a strip that covers no control; `0ce6fa090`
  feat(flyview): show the proximity alert and its settings
- **Purpose:** the red strip (objectName `fleetProximityBanner`) that names the closest pair in proximity alert, the
  first entry of `FleetProximityMonitor.alertPairs`: "Vehicle %1 and Vehicle %2 are %3 m apart (limit %4 m)", the limit
  being `BeSwarmFleetSettings.proximityRadiusM`, plus " · +%1 more" for the other pairs. As wide as its text up to
  `maximumWidth`, where it wraps; visible while any pair is in alert.
- **Why:** the alert must be seen from every view; a strip in the middle covers no control (`bf73f4825`).
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; placed by `MainWindow.qml` below the toolbar and below
  `FleetFlightEndedNotice` while that shows. Fork: `FleetProximityMonitor`, `BeSwarmFleetSettings`.
- **Tests:** `FleetViewUITest::_testProximityBanner` (text, position, and that it covers no control of the Fly view,
  the Flight status page or the settings).

### `src/FlyView/FleetFlightEndedNotice.qml`

- **Status:** added by the fork
- **Commits:** `610e15823` fix(flyview): word the fleet flight ended notice right; `a5d18eaa2` fix(fleet): save the
  flight summary atomically and say when it failed; `579b2e170` feat(fleet): show the flight status and the fleet
  flight summary
- **Purpose:** the notice that a fleet flight ended (objectName `fleetFlightEndedNotice`).
  `showFlight(fileName, totals)` (from `FleetFlightRecorder.flightEnded`) sets the totals line
  (`fleetFlightEndedNotice_totals`): duration as "N min N s", landed, lost, and "1 proximity alert" or "N proximity
  alerts". The duration comes from the saved flight
  (`loadFlight(fileName)`), or from the totals when the save failed. An empty `fileName` means the save failed: it shows
  "The summary could not be saved" (`fleetFlightEndedNotice_notSaved`) instead of "Open summary"
  (`fleetFlightEndedNotice_open`, which calls `mainWindow.showFleetView("flightSummary")`). The read-only `active` is
  true until it is closed (`fleetFlightEndedNotice_close`, `dismiss()`), the summary opens or `hideAfterMs` (60000 ms)
  passes; the owner decides where it shows.
- **Why:** the operator gets the outcome of a fleet flight when it ends, and a way to its summary.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; placed by `MainWindow.qml`, visible only over the Fly
  view. Fork: `FleetFlightRecorder.loadFlight()`, `mainWindow.showFleetView()`. Upstream:
  `mainWindow.allowViewSwitch()`.
- **Tests:** `FleetViewUITest::_testFlightEndedNotice`, `FleetViewUITest::_testProximityBanner` (the strip goes below
  the notice).

## `src/FlyView`: fleet windows

### `src/FlyView/FleetMessagesWindow.qml`

- **Status:** added by the fork
- **Commits:** `79e919347` fix(fleet): open fleet windows no further left or up than the main window; `215fe860c`
  feat(flyview): show the messages of every vehicle in a window of their own
- **Purpose:** a `Window` of its own (objectName `fleetMessagesWindow`, title "Vehicle Messages - <appName>") with the
  messages of every vehicle. `showForVehicle(vehicleId)`: an id of 0 or more selects the first tab and shows only that
  vehicle, -1 leaves the filters. Severity buttons `fleetMessagesSeverityAll` (7), `fleetMessagesSeverityWarnings` (5)
  and `fleetMessagesSeverityErrors` (3) set `maxSeverity`; `fleetMessagesTextFilter` sets `textFilter`;
  `fleetMessagesClearAllButton` calls `fleetMessages.clearAll()`.
  - Tab "All messages" (`fleetMessagesTabList`): the vehicles from `fleetMessages.vehicleSummaries` with a check box
    (`fleetMessagesFilter_<id>`), a state dot (disconnected, comm lost, armed, ready, not ready, unknown), the error and
    warning counts (`fleetMessagesErrors_<id>`, `fleetMessagesWarnings_<id>`) and "Only" (`fleetMessagesOnly_<id>`),
    plus `fleetMessagesShowAllButton`; the list `fleetMessagesList` on a `FleetMessageFilterModel`, newest first, as
    styled text whose links open outside except `param://`; `fleetMessagesEmptyLabel`.
  - Tab "By vehicle" (`fleetMessagesTabColumns`): a horizontal `fleetMessagesColumns` with one column per vehicle
    (`fleetMessagesColumn_<id>`, its own `FleetMessageFilterModel` with `vehicleId`, the firmware label, "Clear"
    `fleetMessagesColumnClear_<id>` calling `clearVehicle(id)`, the list `fleetMessagesColumnList_<id>`);
    `fleetMessagesNoVehiclesLabel`.
  - Geometry in `FleetMessagesWindowGeometry`, the tab in `FleetMessagesWindowTab`.
- **Why:** with several vehicles the toolbar's message drawer shows only the active one; this window shows all of them,
  side by side or merged.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; one instance in `MainWindow.qml`
  (`mainWindow.showFleetMessages()`). Fork: `multiVehicleManager.fleetMessages` (`FleetMessageModel`:
  `vehicleSummaries`, `clearAll()`, `clearVehicle()`), `FleetMessageFilterModel` (`maxSeverity`, `textFilter`,
  `vehicleId`, `hiddenVehicleIds`, `count`, `setVehicleShown()`, `showOnlyVehicle()`, `showAllVehicles()`),
  `Vehicle.firmwareLabel`. Upstream: `QGCGroupBox` and `QGCGroupBoxTab` (`buttonObjectName`, `contentTopInset`,
  `contentSideInset`), `vehicle.readiness`, `VehicleReadiness.Status.NotReady`, `QGroundControl.loadGlobalSetting()` and
  `saveGlobalSetting()`, `QGroundControl.appName`.
- **Tests:** `FleetMultiVehicleUITest` (`_testMessagesWindowListTab`, `_testMessagesWindowColumnsTab`,
  `_testMessagesWindowIgnoresOffscreenGeometry`, `_testVehicleMessagesTabOpensFleetWindow`);
  `FlyViewFleetPanelUITest::_testArmReasonBalloon`; `FleetMessageModelTest` for the models.

### `src/FlyView/FleetGoNoGoWindow.qml`

- **Status:** added by the fork
- **Commits:** `79e919347` fix(fleet): open fleet windows no further left or up than the main window; `0175853ff`
  fix(params): keep profiles in memory and stop rebuilding the compare table; `0feb070c1` feat(flyview): add the fleet
  go/no-go board
- **Purpose:** a `Window` (objectName `fleetGoNoGoWindow`, title "Go / No-Go - <appName>") with the pre-flight checks
  of every vehicle. `showBoard()` restores the geometry, calls `board.refresh()`, records the opening with
  `FleetOperatorLog.recordFromQml("Go/No-Go", noGoIds, result)` (untranslated GO, NO-GO, IN FLIGHT or CHECK, read from
  the model's `Qt.UserRole + 1` vehicle id and `Qt.UserRole + 3` result roles) and shows the window.
  - `FleetGoNoGoModel { id: board; active: root.visible }`: the model refreshes only while the window shows
    (`0175853ff`).
  - Summary row (`fleetGoNoGoSummary`): the fleet result chip (`fleetGoNoGoFleetResult`), the GO, CHECK, NO-GO and in
    flight counts, "updated hh:mm:ss" and "Thresholds…" (`fleetGoNoGoThresholdsButton`), which opens
    `fleetGoNoGoThresholdsDialog` with one validated field (`<name>Field`) per threshold: `linkLossWarnPct`,
    `linkLossFailPct`, `minSatellites`, `warnSatellites`, `maxHdop`, `failHdop`, `batteryWarnPct`, `batteryFailPct`,
    `sbcTemperatureWarnC`; Save writes `BeSwarmFleetSettings[name]`.
  - Table (`fleetGoNoGoTable`, scrolls sideways): Drone, Result and the 12 checks `link`, `id`, `firmware`, `sbc`,
    `gps`, `battery`, `sensors`, `arming`, `home`, `params`, `fence`, `rally`. Rows `fleetGoNoGoRow_<id>`, result chips
    `fleetGoNoGoResult_<id>`, cells `fleetGoNoGoCell_<id>_<key>` with ✓, !, ✕ or — and a short text; a click opens the
    detail popup `fleetGoNoGoDetail`.
  - Geometry in `FleetGoNoGoWindowGeometry`.
- **Why:** one board that says whether the fleet may take off and, per vehicle, what to look at first.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; one instance in `MainWindow.qml`
  (`mainWindow.showFleetGoNoGo()`). Fork: `FleetGoNoGoModel` (roles `vehicleId`, `color`, `result`, `checks`, enums
  `Result` and `CheckState`, `fleetResult`, the counts, `updated`, `refresh()`, `active`; the check keys here must match
  the model's), `BeSwarmFleetSettings`, `FleetOperatorLog.recordFromQml()`. Upstream: `QGCPopupDialogFactory`,
  `QGCPopupDialog` (`acceptButtonEnabled`), `QGCTextField` (`numericValuesOnly`, `validationError`), `QGCListView`,
  `QGroundControl.loadGlobalSetting()` and `saveGlobalSetting()`.
- **Tests:** `FleetToolsUITest::_testGoNoGoWindow`; `FleetGoNoGoModelTest` for the model.

### `src/FlyView/FleetLogsWindow.qml`

- **Status:** added by the fork
- **Commits:** `79e919347` fix(fleet): open fleet windows no further left or up than the main window; `60a2ec94c`
  fix(fleet): show the whole compare title and line up the Fleet logs titles; `122505dc4` fix(fleet): keep compare
  titles and drone names in their columns; `c0f88575f` feat(flyview): add the fleet logs and operator log windows
- **Purpose:** a `Window` (objectName `fleetLogsWindow`, title "Fleet logs - <appName>") that downloads the latest
  flight of every vehicle through `FleetLogDownloader { id: downloader }`. Buttons `fleetLogsDownloadButton`
  (`downloadLatestFlight()`, off while `busy`), `fleetLogsCancelButton` (`cancel()`) and `fleetLogsOpenFolderButton`
  (`Qt.openUrlExternally("file:///" + folder)`). The titles (`fleetLogsDroneTitle`, `fleetLogsAutopilotTitle`,
  `fleetLogsSbcTitle`) take the margins and the drone column of the rows, so each sits over its column. The list
  `fleetLogsList` on `downloader.vehicles` has one row per vehicle (`fleetLogsRow_<id>`) with the drone name
  (`fleetLogsDrone_<id>`) in a column as wide as the bold "Vehicle 255" (`TextMetrics` `droneNameMetrics`, at least 10
  characters), the autopilot log and the SBC logs, each with its text, its state (Listing, Downloading, ✓, ✕, — from
  `FleetLogVehicle.State`) and a progress bar; the row `fleetLogsTlogRow` shows the copy of the telemetry log
  (`tlogText`, `tlogDone`); "Saved to <folder>". `showLogs()` restores the geometry (`FleetLogsWindowGeometry`) and
  shows the window.
- **Why:** after a flight, the logs of the whole fleet in one folder with one click. The drone column was 10
  characters wide until `122505dc4`, and "Vehicle 128" ran into the autopilot log column.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; one instance in `MainWindow.qml`
  (`mainWindow.showFleetLogs()`). Fork: `FleetLogDownloader` and `FleetLogVehicle` (planning-and-tools area),
  `BeSwarmFleetSettings.vehicleColor()`. Upstream: `QGCListView`, Qt Quick Controls `ProgressBar`,
  `QGroundControl.loadGlobalSetting()` and `saveGlobalSetting()`.
- **Tests:** `FleetToolsUITest::_testFleetLogsWindow`; `FleetLogDownloaderTest` for the downloader.

### `src/FlyView/FleetOperatorLogWindow.qml`

- **Status:** added by the fork
- **Commits:** `79e919347` fix(fleet): open fleet windows no further left or up than the main window; `c0f88575f`
  feat(flyview): add the fleet logs and operator log windows
- **Purpose:** a `Window` (objectName `fleetOperatorLogWindow`, title "Operator log - <appName>") with what the
  operator did to the fleet, newest at the bottom: the list `fleetOperatorLogList` with `model: FleetOperatorLog` (roles
  `time`, `action`, `vehicles`, `result`), scrolled to the end by `showLog()` and on `FleetOperatorLog.countChanged`;
  "Export CSV…" (`fleetOperatorLogExportButton`) through a `QGCFileDialog` that starts in the save path and calls
  `FleetOperatorLog.exportCsv(path)`, whose non-empty result is shown as an error; the footer "Written as it happens to
  <filePath>". Geometry in `FleetOperatorLogWindowGeometry`.
- **Why:** a record of every fleet command and tool use, for the debrief.
- **Registered in / depends on:** `src/FlyView/CMakeLists.txt`; one instance in `MainWindow.qml`
  (`mainWindow.showOperatorLog()`). Fork: `FleetOperatorLog` (a list model and singleton: `count`, `filePath`,
  `exportCsv()`). Upstream: `QGCFileDialog` (`openForSave()`, `onAcceptedForSave`),
  `QGroundControl.settingsManager.appSettings.savePath`, `QGroundControl.showMessageDialog()`.
- **Tests:** `FleetToolsUITest::_testFleetLogsWindow` (opens it from the Fleet view); `FleetOperatorLogTest` for the
  log.

## `src/FleetView`: the Fleet view

### `src/FleetView/CMakeLists.txt`

- **Status:** added by the fork
- **Commits:** `579b2e170` feat(fleet): show the flight status and the fleet flight summary; `921689031` feat(fleet):
  add the Fleet view interfaces
- **Purpose:** `qt_add_library(FleetViewModule STATIC)` and `qt_add_qml_module(FleetViewModule URI
  QGroundControl.FleetView VERSION 1.0 RESOURCE_PREFIX /qml QML_FILES FleetFlightStatusPage.qml
  FleetFlightSummaryPage.qml FleetSummaryTimeline.qml FleetView.qml NO_PLUGIN)`, the same shape as
  `src/FlyView/CMakeLists.txt`. `RESOURCE_PREFIX /qml` and the URI give the path
  `qrc:/qml/QGroundControl/FleetView/FleetView.qml` that `mainWindow.showFleetView()` loads.
- **Why:** the Fleet view is a view of its own, like Fly and Plan.
- **Registered in / depends on:** `add_subdirectory(FleetView)` and `FleetViewModule` in
  `target_link_libraries(${CMAKE_PROJECT_NAME} ...)` in `src/CMakeLists.txt` (platform-and-build area). If upstream
  changes how the view modules are declared, follow `src/FlyView/CMakeLists.txt`.
- **Tests:** the build; `FleetViewUITest`.

### `src/FleetView/FleetView.qml`

- **Status:** added by the fork
- **Commits:** `579b2e170` feat(fleet): show the flight status and the fleet flight summary; `9722aef81` feat(fleet):
  add the Fleet view and move the fleet tools into it; `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** the Fleet view (objectName `fleetView`): a side menu and the page on show. `_navGroups` holds four groups
  and 12 items, each a `SubMenuButton` named `fleetView_nav_<key>`: In flight (`flightStatus`, `messages`), Before
  flight (`goNoGo`, `fleetMission`, `fenceRally`, `parameters`, `parameterProfiles`), After flight (`flightSummary`,
  `fleetLogs`, `operatorLog`), Settings (`restartAll`, `fleetSettings`). `showSection(key)`: `flightStatus` and
  `flightSummary` switch the `Loader` between `FleetFlightStatusPage` and `FleetFlightSummaryPage`
  (`currentSection`); `messages`, `goNoGo`, `fleetLogs`, `operatorLog` and `restartAll` call the `mainWindow.show*`
  functions; `fleetMission` and `fenceRally` call `planView.openFleetPanel("mission")` or `("fenceRally")` and then
  `mainWindow.showPlanView()`; `parameters` and `parameterProfiles` both call `showVehicleConfigParametersPage()` (the
  profile manager cannot be opened from outside); `fleetSettings` calls `mainWindow.showSettingsTool("BeSwarm Fleet")`.
  A click goes through `mainWindow.allowViewSwitch()`; `restartAll` is off while `FleetRestartController.restarting`.
  A `DeadMouseArea` keeps clicks off the map below.
- **Why:** one place for every fleet tool; Restart All, Fleet Logs and Operator Log left the main menu for it
  (`9722aef81`).
- **Registered in / depends on:** `src/FleetView/CMakeLists.txt`; loaded by `mainWindow.showFleetView()`. Fork:
  `planView.openFleetPanel()` (planning-and-tools area), the `mainWindow.show*` functions, `FleetRestartController`, the
  settings page named "BeSwarm Fleet". Upstream: `mainWindow` `planView`, `allowViewSwitch()`, `showPlanView()`,
  `showVehicleConfigParametersPage()`, `showSettingsTool()`; `SubMenuButton`, `QGCFlickable`, `DeadMouseArea`.
- **Tests:** `FleetViewUITest` (`_testMenuHasFleet`, `_testNavigation`, `_testEmptyFleet`); `FleetToolsUITest` and
  `FleetMissionUITest` open their tools through its side menu.

### `src/FleetView/FleetFlightStatusPage.qml`

- **Status:** added by the fork
- **Commits:** `59c59809c` fix(fleet): scroll the panel rows and the mode list that do not fit; `7a6c1669b` fix(fleet):
  refresh the common flight modes when a vehicle reports them; `579b2e170` feat(fleet): show the flight status and the
  fleet flight summary
- **Purpose:** the Flight status page (objectName `fleetView_flightStatusPage`): the line "%1 vehicles · %2 flying · %3
  lost" (`fleetStatus_summary`; flying is `underway`, lost is `communicationLost`); the target combo
  (`fleetStatus_target`: All, Group A/B/C, Selected, writing `BeSwarmFleetSettings.target`); the buttons
  `fleetStatus_holdAll` (`confirmHold()`), `fleetStatus_rtlAll` (`rtlAll()` at once), `fleetStatus_landAll`
  (`confirmLand()`), `fleetStatus_modeAll` (opens the `Popup` `fleetStatus_modeMenu` with one button
  `fleetStatus_mode_<mode>` per common mode, calling `confirmSetMode(mode)`; the list scrolls within the room down to
  the bottom of the window, `59c59809c`), `fleetStatus_startMissionAll` (`confirmStartMission()`) and `fleetStatus_stop`
  (while busy, `cancel()`); the empty-target and no-common-mode notes; the full `FleetTelemetryTable`
  (`fleetStatus_table`, rows `fleetStatus_row_<id>`, cells `fleetStatus_cell_<id>_<key>`) or "No vehicles connected"
  (`fleetStatus_empty`). The common modes refresh on the target, the lost count, the vehicle count, each vehicle's
  `flightModesChanged` (`7a6c1669b`) and when the menu opens.
- **Why:** the fleet commands and the telemetry of every vehicle on a full screen.
- **Registered in / depends on:** `src/FleetView/CMakeLists.txt`; imports `QGroundControl.FlyView` for
  `FleetTelemetryTable`. Fork: `mainWindow.fleetController` (`commonFlightModes()`, `rtlAll()`, `cancel()`, `busy`),
  `mainWindow.fleetConfirmOverlay`, `fleetTargetIds`, `fleetTargetWord`, `fleetTargetEmpty`, `BeSwarmFleetSettings`.
  Upstream: `QGCComboBox` (`sizeToContents`), `QGCFlickable`, `Popup`, `Window.height`.
- **Tests:** `FleetViewUITest` (`_testFlightStatusTable`, `_testModeMenuReachesEveryMode`, `_testEmptyFleet`).

### `src/FleetView/FleetFlightSummaryPage.qml`

- **Status:** added by the fork
- **Commits:** `292d33f26` fix(fleet): show whole vehicle names and values in the fleet tables; `579b2e170` feat(fleet):
  show the flight status and the fleet flight summary
- **Purpose:** the Flight summary page (objectName `fleetView_flightSummaryPage`) for one saved fleet flight.
  - The combo `fleetSummary_flightCombo` lists `FleetFlightRecorder.savedFlights`, titled "YYYY-MM-DD hh:mm:ss" from the
    `fleet-flight-YYYYMMDD-hhmmss.json` name; the chosen one is read with `FleetFlightRecorder.loadFlight()`.
  - "Open fleet logs" (`fleetSummary_openLogs`) and "Export CSV" (`fleetSummary_exportCsv`, a `QGCFileDialog` that
    starts in the save path and calls `FleetFlightRecorder.exportCsv(fileName, file)`, with an error dialog on failure).
  - "Incomplete: the application closed during this flight." for a flight with `incomplete`; "No fleet flight
    recorded yet" (`fleetSummary_empty`) without one.
  - Totals (`fleetSummary_total_<key>`): duration, vehicles that flew, landed and were lost, closest approach,
    proximity alerts, operator commands.
  - Tabs `fleetSummary_tabTable` and `fleetSummary_tabTimeline`. The inline component `SummaryTable` makes every
    column as wide as its title and its widest cell, measured with `FontMetrics` (`292d33f26`): the table tab has 12
    columns (`fleetSummary_table`, rows `fleetSummary_row_<id>`) and the events list (`fleetSummary_events`, "Operator"
    for vehicle 0, colored by level); the timeline tab has `FleetSummaryTimeline` and a 5-column table
    (`fleetSummary_timelineTable`). A value of a lost vehicle ends in "+", and its battery at the end shows "?".
- **Why:** the debrief of a fleet flight on screen and as CSV.
- **Registered in / depends on:** `src/FleetView/CMakeLists.txt`. Fork: `FleetFlightRecorder` (`savedFlights`,
  `loadFlight()`, `exportCsv()`), `BeSwarmFleetSettings.vehicleColor()`, `mainWindow.showFleetLogs()`. It reads these
  keys of the flight JSON that `FleetFlightRecorder` writes (vehicle area): `durationSec`, `incomplete`, `totals`
  (`flew`, `landed`, `lost`, `closest`, `proximityAlerts`, `operatorCommands`), `vehicles[]` (`vehicleId`, `lost`,
  `flightTimeSec`, `maxAltM`, `maxHomeDistM`, `distanceM`, `batteryStartPct`, `batteryEndPct`, `minVoltage`,
  `waypointsReached`, `waypointsTotal`, `ended`, `closestM`, `closestId`, `warnings`, `linkLossPct`) and `events[]`
  (`time`, `vehicleId`, `level`, `text`). Upstream: `QGCFileDialog`, `QGCComboBox`, `QGCFlickable`.
- **Tests:** `FleetViewUITest` (`_testFlightSummary`, `_testSummaryShowsWholeTexts`, `_testEmptyFleet`);
  `FleetFlightLogTest` for the file.

### `src/FleetView/FleetSummaryTimeline.qml`

- **Status:** added by the fork
- **Commits:** `c81f288d7` fix(fleet): keep the timeline mode bands off the alert colors; `579b2e170` feat(fleet): show
  the flight status and the fleet flight summary
- **Purpose:** the timeline of one fleet flight (objectName `fleetSummary_timeline`, property `flight` as
  `loadFlight()` returns it): a band per vehicle (`fleetSummary_timelineBand_<id>`) with its color stripe, a segment per
  flight mode from `vehicles[].modes` (`mode`, `start`, `end` in seconds), marks at events of kind `proximity` (red, on
  both vehicles of the pair through `otherId`), `warning` (orange) and `commLost`; dashed vertical lines, drawn on a
  `Canvas`, at `operator` events; a time axis at the start, the quarters and the end ("m:ss"); a legend
  (`fleetSummary_timelineLegend`). Events without a numeric `sec` are left out. Mode colors come from
  `BeSwarmFleetSettings.autoPalette()` without its reds and oranges (saturation above 0.3 and hue below 40° or above
  345°), which belong to the marks (`c81f288d7`).
- **Why:** shows at a glance who flew in which mode, and when vehicles came too close, warned or lost their link.
- **Registered in / depends on:** `src/FleetView/CMakeLists.txt`; used by `FleetFlightSummaryPage.qml`. Fork: the
  flight JSON keys `durationSec`, `vehicles[].modes`, `events[]` (`sec`, `kind`, `vehicleId`, `otherId`),
  `BeSwarmFleetSettings.autoPalette()` and `vehicleColor()`.
- **Tests:** `FleetViewUITest::_testFlightSummary`.

## `src/FlightMap`

### `src/FlightMap/MapItems/VehicleMapItem.qml`

- **Status:** modified upstream file
- **Commits:** `f45cbf396` feat(map): paint each vehicle icon in its exact fleet color; `54ddaa4bc` feat(flyview): show
  the SBC, vehicle colors and duplicate ids
- **What changed:**
  - After `_multiVehicle`: `_colorsRevision` (bumped by a `Connections { target: BeSwarmFleetSettings }` on
    `colorsChanged`), `_fleetColor` (`BeSwarmFleetSettings.vehicleColor(vehicle.id)`, re-read with the revision) and
    `_hasFleetColor`.
  - `vehicleItem` gets `objectName: "vehicleMapIcon_<id>"`, and its `opacity` is 1.0 for the active vehicle or a vehicle
    with a fleet color, 0.5 otherwise (the one changed upstream line).
  - The upstream `Image { id: vehicleIcon }` gets `objectName: "vehicleMapIconPlain_<id>"` and
    `visible: !_root._hasFleetColor`.
  - After it: `Item { id: fleetIcon }` filling `vehicleIcon`, visible with a fleet color, rotated by `heading` like the
    icon, holding two `QGCColoredImage`s of `vehicle.vehicleImageOpaque`: the outline (`vehicleMapIconOutline_<id>`, 1.2
    times the size, `qgcPal.mapWidgetBorderLight` for the active vehicle, `mapWidgetBorderDark` for the others) and the
    fill (`vehicleMapIconFill_<id>`, the fleet color).
- **Why:** the map icon must show the exact color of the vehicle's card (`f45cbf396`). The first version (`54ddaa4bc`)
  tinted the dark image 90 % with `MultiEffect` and kept the half opacity, so a bright color showed dark on the map; the
  silhouette replaced it. It applies to every map that uses `VehicleMapItem` (`FlyViewMap.qml` and `PlanView.qml`).
- **Re-apply on conflict:** take upstream's file and re-add the three properties and the `Connections`, the
  `objectName`s, the opacity rule, the `visible` of `vehicleIcon` and the `fleetIcon` item after it. Uses
  `vehicle.vehicleImageOpaque`, the `heading` property, the `qgcPal` of `MainWindow.qml` (this file declares no
  `QGCPalette`) and `QGCColoredImage`. If upstream
  changes how the vehicle icon is drawn, keep a vehicle with a fleet color in that exact color with the outline, and
  any other vehicle as upstream draws it.
- **Tests:** `FleetSbcColorsUITest::_testMapIconColors`.

### `src/FlightMap/Widgets/QGCCompassWidget.qml`

- **Status:** modified upstream file
- **Commits:** `aa91f6e0f` fix(flightmap): keep the hidden compass pointers off a NaN rotation
- **What changed:** the `rotation` of `Image { id: cogPointer }` is `isNaN(_courseOverGround) ? 0 : _courseOverGround`
  and that of `Image { id: nextWPPointer }` is `isNaN(_headingToNextWP) ? 0 : _headingToNextWP`.
- **Why:** without a fix or a mission both values are NaN; the pointers are hidden then, but their rotation still took
  NaN and Qt warned "QTransform::rotate with NaN called" (153 times in `FleetToolsUITest::_testFleetLogsWindow`, where
  the Fly view stays rendered under the Fleet view). This is a fix to upstream code that the fork needed for its tests.
- **Re-apply on conflict:** take upstream's file; if upstream still binds these rotations to values that can be NaN,
  re-add the guard. If upstream fixed it another way, drop the fork's hunk.
- **Tests:** `FleetToolsUITest::_testFleetLogsWindow`, where the warning showed.

## `src/Toolbar`

### `src/Toolbar/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `8edd374b5` feat(toolbar): forget every vehicle from the main menu
- **What changed:** adds `RestartAllDialog.qml` to the `QML_FILES` of `QGroundControl.Toolbar`, between
  `RemoteIDIndicatorPage.qml` and `SelectViewDropdown.qml`.
- **Why:** registers the Restart All dialog, which `MainWindow.qml` instantiates.
- **Re-apply on conflict:** add the name back to `QML_FILES`.
- **Tests:** `FleetToolsUITest::_testRestartAllFromFleetView`.

### `src/Toolbar/SelectViewDropdown.qml`

- **Status:** modified upstream file
- **Commits:** `9722aef81` feat(fleet): add the Fleet view and move the fleet tools into it; `c0f88575f` feat(flyview):
  add the fleet logs and operator log windows; `8edd374b5` feat(toolbar): forget every vehicle from the main menu
- **What changed:** one `SubMenuButton` after the Plan button (`toolbar_viewPlan`) and before the Analyze button
  (`toolbar_viewAnalyze`): objectName `toolbar_viewFleet`, text "Fleet", `imageResource:
  "/InstrumentValueIcons/drone.svg"`, `implicitHeight: root._toolButtonHeight`; a click, when
  `mainWindow.allowViewSwitch()`, calls `mainWindow.closeIndicatorDrawer()` and `mainWindow.showFleetView()`. The two
  older commits added the menu entries Restart All (`toolbar_restartAll`), Fleet Logs (`toolbar_fleetLogs`) and
  Operator Log (`toolbar_operatorLog`); `9722aef81` moved them into the Fleet view, so they are not in the net diff and
  must not come back.
- **Why:** the main menu's way into the Fleet view, next to the other views.
- **Re-apply on conflict:** take upstream's file and add the button back among the view buttons, after Plan. Uses
  upstream `SubMenuButton`, `root._toolButtonHeight`, `mainWindow.allowViewSwitch()` and `closeIndicatorDrawer()`.
- **Tests:** `FleetViewUITest::_testMenuHasFleet`; `FleetMissionUITest`, `FleetToolsUITest` and `FleetViewUITest` open
  the Fleet view through it.

### `src/Toolbar/MainStatusIndicator.qml`

- **Status:** modified upstream file
- **Commits:** `215fe860c` feat(flyview): show the messages of every vehicle in a window of their own
- **What changed:** in the "Vehicle Messages" `QGCGroupBoxTab` (`buttonObjectName: "mainStatusMessagesTab"`), the button
  `RowLayout` above `VehicleMessageList { id: vehicleMessageList }` loses its `visible: !vehicleMessageList.noMessages`
  and gets, before its spacer `Item { Layout.fillWidth: true }`, two `QGCButton`s: "All vehicles…"
  (`vehicleMessagesAllVehiclesButton`: `mainWindow.closeIndicatorDrawer()`, then `mainWindow.showFleetMessages(-1)`)
  and "Clear all vehicles" (`vehicleMessagesClearAllVehiclesButton`, visible with more than one vehicle:
  `QGroundControl.multiVehicleManager.fleetMessages.clearAll()`, then `closeIndicatorDrawer()`). The row's old
  condition moves to the upstream buttons: "Mark as Read" (`vehicleMessagesMarkReadButton`) gets
  `!vehicleMessageList.noMessages &&` in front of its `visible`, and "Clear" (`vehicleMessagesClearButton`) gets
  `visible: !vehicleMessageList.noMessages`.
- **Why:** the fleet messages window must be reachable from the drawer even when the active vehicle has no message.
- **Re-apply on conflict:** take upstream's file; in that button row, drop the row's `visible`, add the two buttons
  before the spacer, and put the `noMessages` condition on Mark as Read and Clear. If upstream restructures the messages
  tab, keep "All vehicles…" next to its buttons.
- **Tests:** `FleetMultiVehicleUITest::_testVehicleMessagesTabOpensFleetWindow`.

### `src/Toolbar/RestartAllDialog.qml`

- **Status:** added by the fork
- **Commits:** `8edd374b5` feat(toolbar): forget every vehicle from the main menu
- **Purpose:** the "Restart All" dialog (`QGCPopupDialog`, objectName `restartAllDialog`, Ok and Cancel). It lists
  what is forgotten (the vehicles, their messages and speech mutes, the fleet command status and the tracks on the
  map) and kept (settings and saved links, plans, maps and video), says that nothing is sent to the vehicles and that
  the telemetry log so far is saved, and warns in red (`restartAllArmedWarning`) when vehicles are armed, naming the
  one or counting them. Ok calls `FleetRestartController.restartAll()`.
- **Why:** after a fleet swap or a `MAV_SYSID` change the operator can start fresh without closing the program.
- **Registered in / depends on:** `src/Toolbar/CMakeLists.txt`; created by `restartAllDialogFactory` in
  `MainWindow.qml` (`mainWindow.showRestartAllDialog()`), opened from the Fleet view's `restartAll` item. Fork:
  `FleetRestartController`. Upstream: `QGCPopupDialog`.
- **Tests:** `FleetToolsUITest::_testRestartAllFromFleetView`; `FleetRestartControllerTest` for what it does.

## `test/QmlUITests`: shared files

### `test/QmlUITests/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `346a41b8e` test(docs): add the BeSwarm docs screenshot tour (the two `BeSwarmDocsTourUITest` lines);
  `955d13b87` test(plan): cover the fleet mission panel; `b2a874a44` test(fleet): cover the Fleet view, its pages and
  the proximity banner; `2a0417e05` test(fleet): cover go/no-go, profiles, fence and rally, and fleet logs; `05d285be3`
  test(fleet): cover the SBC label, colors, duplicate ids and fleet options; `3f0b8eaf0` test(fleet): cover fleet
  messages, restart all and parameters; `aac6eb3ac` test(flyview): cover the fleet panel list, collapse, direct RTL and
  confirmed Land
- **What changed:**
  - In `target_sources(...)`, after `FlyViewOccluderUITest.h`: the 12 sources `FlyViewFleetPanelUITest.cc/.h`,
    `FleetMissionUITest.cc/.h`, `FleetMultiVehicleUITest.cc/.h`, `FleetSbcColorsUITest.cc/.h`,
    `FleetToolsUITest.cc/.h` and `FleetViewUITest.cc/.h`, then `BeSwarmDocsTourUITest.cc` and
    `BeSwarmDocsTourUITest.h`, just before the comment `# Manual perf benchmark: standalone-registered, deliberately NOT
    added` and `GeoMapPerfUITest.cc`.
  - After `add_qgc_test(FlyViewROIAPMUITest ...)`: `add_qgc_test(FlyViewFleetPanelUITest LABELS Integration NoSanitizer
    TIMEOUT 180)` and `add_qgc_test(<Name> LABELS Integration NoSanitizer TIMEOUT 300)` for `FleetMissionUITest`,
    `FleetMultiVehicleUITest`, `FleetSbcColorsUITest`, `FleetToolsUITest` and `FleetViewUITest`.
  - `BeSwarmDocsTourUITest` has no `add_qgc_test`, like upstream's `GeoMapPerfUITest`.
- **Why:** compiles the fleet UI tests into the test build and lets ctest run them; the docs tour is compiled but runs
  only by hand.
- **Re-apply on conflict:** keep both sides: add the 14 sources back to `target_sources` and the six `add_qgc_test`
  lines back next to the other `FlyView*UITest` lines. `git diff 6eb58f084 master -- test/QmlUITests/CMakeLists.txt |
  grep '^+[^+]'` lists them. Never add an `add_qgc_test` for `BeSwarmDocsTourUITest`.
- **Tests:** the build; `ctest --test-dir build\Windows-debug -C Debug -N -R 'Fleet.*UITest'` lists the six tests.

### `test/QmlUITests/QmlUITestBase.h`

- **Status:** modified upstream file
- **Commits:** `32e8bd2d4` test(fleet): scroll fleet items into unnamed Flickables until they settle
- **What changed:** declares, after `scrollIntoView()` in the protected section, `bool
  scrollIntoAncestorFlickable(QQuickItem* item)`, and, in the private section after `_restoreUseGeoMapPlanEngine()`,
  `bool _scrollIntoFlickable(QQuickItem* item, QQuickItem* flickable, const QString& flickableName)`.
- **Why:** see `QmlUITestBase.cc`.
- **Re-apply on conflict:** re-add both declarations next to `scrollIntoView()` and the private helpers.
- **Tests:** the UI tests that call it (see `QmlUITestBase.cc`).

### `test/QmlUITests/QmlUITestBase.cc`

- **Status:** modified upstream file
- **Commits:** the QPainterPath commit `test(QmlUITests): ignore the QPainterPath NaN warning on screen too`;
  `2dfa2e06e` test(QmlUITests): ignore the benign warnings of offscreen UI tests; `32e8bd2d4` test(fleet): scroll fleet
  items into unnamed Flickables until they settle
- **What changed:** `scrollIntoView(item, flickableObjectName)` now finds the Flickable by name and returns
  `_scrollIntoFlickable(item, flickable, flickableObjectName)`; the rest of its old body (scroll until the item's
  centre stays inside the clickable region, else `QTest::qFail("scrollIntoView: item never settled inside flickable
  %1")`) became `_scrollIntoFlickable()`, whose failure message names `flickableName`. The new
  `scrollIntoAncestorFlickable(item)` walks `parentItem()` up to the first `QQuickFlickable`, returns true when none
  holds the item, and names an unnamed Flickable "holding <item objectName>". The two deleted lines join the `qFail`
  message into one line.
  `startUI()` also ignores three warnings, next to upstream's `propagateSizeHints` one: "This plugin does not support
  raise()"; the `Utilities.QGCStateMachine` warning `Timeout ".*WaitForParamResponseState"`; and "QPainterPath::moveTo:
  Adding point with invalid coordinates".
- **Why:** most fleet items sit in Flickables without an `objectName` (the Fleet view pages, the panel's lower rows,
  the Plan view fleet panels), which `scrollIntoView()` cannot find. The three warnings failed the strict mode of UI
  tests on Windows: the offscreen platform of ctest cannot raise the fleet windows; unit tests wait 50 ms for a
  parameter response, which a debug build drawing the UI in software misses, so the parameter manager asks again
  (`ParameterManagerTest` ignores the same warning); and QtGraphs draws a line series through `QPainterPath`, which
  warns about each NaN point, such as those `TerrainProfile` puts between two segments to break the line. That last
  warning comes with the software renderer and with RHI alike: `2dfa2e06e` ignored it only for the software renderer,
  on the wrong belief that RHI skipped those points silently, so `PlanPanelUITest`, `PX4VehicleConfigUITest` and four
  cases of `FlyViewGeoUITest` still failed on it on screen until the QPainterPath commit `test(QmlUITests): ignore the
  QPainterPath NaN warning on screen too` ignored it everywhere.
- **Re-apply on conflict:** if upstream rewrites `scrollIntoView()`, keep a helper that scrolls an item into a given
  Flickable until it settles, and rebuild `scrollIntoAncestorFlickable()` on it; `FlyViewFleetPanelUITest`,
  `FleetMissionUITest`, `FleetToolsUITest`, `FleetViewUITest` and `BeSwarmDocsTourUITest` call it. If upstream adds an
  equivalent, switch those callers to it and drop the fork's function. Keep the three ignored warnings next to
  upstream's own ignores in `startUI()`.
- **Tests:** those five tests, and every upstream UI test that calls `scrollIntoView()`. Under ctest on Windows these
  failed on the three warnings before: `PX4VehicleConfigUITest`, `APMVehicleConfigUITest`,
  `PX4SensorsCalibrationUITest`, `AppCloseWarningUITest`, `PlanViewUITest`, `PlanPanelUITest`, `PlanViewLayerUITest`,
  `FlyViewGeoUITest`, `FleetToolsUITest`, `FleetMultiVehicleUITest`, `FleetViewUITest` and `FlyViewFleetPanelUITest`.

## `test/QmlUITests`: an upstream UI test

### `test/QmlUITests/TopLevelViewsTest.cc`

- **Status:** modified upstream file
- **Commits:** `7e76ccde3` test(QmlUITests): scroll the Video sections into view before clicking
- **What changed:** `_testSettingsSectionVisibility()` and `_testSettingsSectionCollapseToSingle()` call
  `scrollIntoView(<section button>, "settings_buttonList")` before `_clickItemAt()` on the "Settings" and "Video
  Source" section buttons of the Video page, as `_clickSettingsButton()` already does for the page buttons.
- **Why:** the fork's "BeSwarm Fleet" page (`src/AppSettings/pages/SettingsPages.json`) puts one more button above
  "Video" in the settings sidebar. In the 800 × 590 offscreen window of ctest, the "Settings" section below "Video"
  then hung past the bottom edge (click point at y 628), and the click failed.
- **Re-apply on conflict:** keep upstream's file and add the two `scrollIntoView()` calls back; drop them if upstream
  scrolls those buttons itself.
- **Tests:** itself, under ctest (offscreen).

## `test/QmlUITests`: fleet UI tests

### `test/QmlUITests/FlyViewFleetPanelUITest.h`

- **Status:** added by the fork
- **Commits:** `bd9fb93bd` fix(flyview): give the fleet panel the right column when the multi-vehicle panel
  is off; `59c59809c` fix(fleet): scroll the panel rows and the mode list that do not fit; `292d33f26` fix(fleet): show
  whole vehicle names and values in the fleet tables; `62a4f418c` test(flyview): cover the new fleet panel commands and
  layout; `4b52cd37e` test(flyview): cover the reworked fleet panel; `9f2bd7879` test(flyview): cover the fleet
  confirmation overlay, takeoff, reboot and resend fields; `ae05a5dea` fix(flyview): keep the fleet action buttons in
  place while commands retry; `aac6eb3ac` test(flyview): cover the fleet panel list, collapse, direct RTL and confirmed
  Land
- **Purpose:** declares `FlyViewFleetPanelUITest : QmlUITestBase` with 26 test slots, from
  `_testPanelListsVehiclesAndCollapses` to `_testForceArmChoosesVehicles`, and the helpers `runWithMockLink()` (a
  1280×720 window), `_visibleItemText()`, `_visibleItemProperty()`, `_descendantTexts()`, `_vehicleObjectName()`,
  `_connectSecondArduCopter()`, `_disconnectSecondArduCopter()`, `_ignorePressureSensorNoise()`, `_writeMission()`
  and `_confirmRowSays()`; it keeps the fleet command attempts and interval to put them back.
- **Why:** the test of the fleet panel.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt`; upstream `QmlUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FlyViewFleetPanelUITest.cc`

- **Status:** added by the fork
- **Commits:** `bd9fb93bd` fix(flyview): give the fleet panel the right column when the multi-vehicle panel
  is off; `59c59809c` fix(fleet): scroll the panel rows and the mode list that do not fit; `292d33f26` fix(fleet): show
  whole vehicle names and values in the fleet tables; `62a4f418c` test(flyview): cover the new fleet panel commands and
  layout; `c2bbb77a2` test(fleet): scroll to the vehicle row buttons in the fleet panel tests; `4b52cd37e`
  test(flyview): cover the reworked fleet panel; `e4470ffd4` style: fix lint findings in fleet action files; `9f2bd7879`
  test(flyview): cover the fleet confirmation overlay, takeoff, reboot and resend fields; `ae05a5dea` fix(flyview): keep
  the fleet action buttons in place while commands retry; `aac6eb3ac` test(flyview): cover the fleet panel list,
  collapse, direct RTL and confirmed Land
- **Purpose:** with ArduCopter and PX4 MockLinks, one or two vehicles, one send per command one second apart (`init()`
  sets `fleetCommandAttempts` and `fleetCommandIntervalSec` to 1): the list, the collapse and its stored state
  (`FlyViewFleetPanelExpanded`, `FleetPanelTableLayout` in group `QGCQml`, left as found); RTL ALL and TAKEOFF ALL
  without confirmation; LAND ALL, REBOOT (two steps), HOLD, the mode, START MISSION and FORCE ARM (choosing vehicles)
  through the overlay, and the overlay closing when the fleet empties; the resend fields; the panel's size and place
  next to the multi-vehicle panel and below the camera controls (in a 560-pixel-high window too), and both vehicle
  cards whole in a 1600×900 window without the multi-vehicle panel; the buttons staying
  put while a command retries; the 1.5 scale; the order of the command rows; the Cards and Table layouts with whole
  texts; the mode list reaching every mode; the Fleet view shortcut; the readiness pill and the reason balloon; the mute
  buttons; the firmware labels and warnings. Registered with `UT_REGISTER_TEST(FlyViewFleetPanelUITest,
  TestLabel::Integration)`.
- **Why:** every rule of the panel that a merge of the Fly view could break.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt` (`TIMEOUT 180`). Fork: the panel's objectNames,
  `FleetCommandController`, the `FlyViewSettings` facts, `scrollIntoAncestorFlickable()`, the `objectName`s
  `flyViewTopRightPanel` and `flyViewTopRightColumn` of `FlyViewWidgetLayer.qml`. Upstream: `MockLink`
  (`startAPMArduCopterMockLink()`, `startPX4MockLink()`, `MockConfiguration::OptionEnableCamera`), `MissionManager`,
  `QmlUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetSbcColorsUITest.h`

- **Status:** added by the fork
- **Commits:** `f45cbf396` feat(map): paint each vehicle icon in its exact fleet color; `069af61f2` feat(fleet): let the
  operator set how long a lost link keeps the fleet flight open; `05d285be3` test(fleet): cover the SBC label, colors,
  duplicate ids and fleet options
- **Purpose:** declares `FleetSbcColorsUITest : QmlUITestBase` with `_testSbcLabelAndBalloon`, `_testVehicleColor`,
  `_testMapIconColors`, `_testDuplicateBanner`, `_testTargetGroupAndLayers` and `_testFleetSettingsPage`, the helpers
  `runWithMockLink()`, `_visibleItemText()`, `_visibleItemProperty()`, `_connectSecondArduCopter()`,
  `_disconnectSecondArduCopter()`, `_chooseOption()` and `_vehicleObjectName()`, and the saved fleet preferences
  (`_savedSettingsKeys` of the `QSettings` group `BeSwarmFleet`, colors, target, return and takeoff modes, layer base
  and step, `commLostGraceSec`, command attempts and interval) that `cleanup()` puts back.
- **Why:** the test of the SBC status, the fleet colors on the panel and the map, the duplicate `MAV_SYSID` banner, the
  groups and RTL layers, and the BeSwarm Fleet settings page.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt`; upstream `QmlUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetSbcColorsUITest.cc`

- **Status:** added by the fork
- **Commits:** `f45cbf396` feat(map): paint each vehicle icon in its exact fleet color; `069af61f2` feat(fleet): let the
  operator set how long a lost link keeps the fleet flight open; `00f63bcd0` fix(settings): show the MAV_SYSID labels
  whole on the BeSwarm Fleet page; `05d285be3` test(fleet): cover the SBC label, colors, duplicate ids and fleet options
- **Purpose:** with ArduCopter MockLinks in a 1280×720 window: the SBC pill and balloon through the simulated onboard
  computer (`setSbcSystemStatus()`, `setSbcSilent()` for "lost"); the color stripe; the map icons in the exact fleet
  color, the outline following the active vehicle and the plain half-transparent icon without a color
  (`vehicleMapIconFill_`, `_Outline_`, `_Plain_`); the duplicate banner and row warnings with two boards on
  `MAV_SYSID` 77 (board uids `0x1111` and `0x2222` through `MockConfiguration::setBoardUid()`); the group target and the
  RTL layers through the option chips; the BeSwarm Fleet settings page, with whole MAV_SYSID labels up to 255 and the
  lost-link wait field (`commLostGraceSec`, set to 30). Registered with `UT_REGISTER_TEST(FleetSbcColorsUITest,
  TestLabel::Integration)`.
- **Why:** covers the fleet colors, the SBC and the duplicate id warning end to end.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt` (`TIMEOUT 300`). Fork: `BeSwarmFleetSettings`,
  `FleetDuplicateIdDetector`, `FleetRtlLayers`, `FleetCommandController`, `VehicleSbc`, the MockLink SBC test API and
  `MockConfiguration::setBoardUid()` (platform-and-build area), the settings page (planning-and-tools area). Upstream:
  `MockLink`, `MockConfiguration::OptionCompanionParams`, `QmlUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetViewUITest.h`

- **Status:** added by the fork
- **Commits:** `610e15823` fix(flyview): word the fleet flight ended notice right; `bf73f4825` fix(fleet): show the
  proximity alert as a strip that covers no control; `59c59809c` fix(fleet): scroll the panel rows and the mode list
  that do not fit; `292d33f26` fix(fleet): show whole vehicle names and values in the fleet tables; `b2a874a44`
  test(fleet): cover the Fleet view, its pages and the proximity banner
- **Purpose:** declares `FleetViewUITest : QmlUITestBase` with `_testMenuHasFleet`, `_testNavigation`,
  `_testFlightStatusTable`, `_testModeMenuReachesEveryMode`, `_testProximityBanner`, `_testFlightEndedNotice`,
  `_testFlightSummary`, `_testSummaryShowsWholeTexts` and `_testEmptyFleet`, and the helpers `runWithMockLink()`,
  `_startFleetUI()` (no vehicle), `_resizeWindow()`, `_connectExtraVehicle()`, `_disconnectExtraVehicle()`,
  `_openFleetSection()`, `_itemTexts()`, `_descendantTexts()`, `_topLevelWindow()`, `_useTemporarySavePath()`,
  `_writeFlight()` and `_bannerRectAt()`; it keeps the save path and the proximity settings to put them back.
- **Why:** the test of the Fleet view and the main window's notices.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt`; upstream `QmlUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetViewUITest.cc`

- **Status:** added by the fork
- **Commits:** `610e15823` fix(flyview): word the fleet flight ended notice right; `bf73f4825` fix(fleet): show the
  proximity alert as a strip that covers no control; `59c59809c` fix(fleet): scroll the panel rows and the mode list
  that do not fit; `292d33f26` fix(fleet): show whole vehicle names and values in the fleet tables; `32e8bd2d4`
  test(fleet): scroll fleet items into unnamed Flickables until they settle; `b2a874a44` test(fleet): cover the Fleet
  view, its pages and the proximity banner
- **Purpose:** the "Fleet" entry of the main menu (also before any vehicle connects); every side menu item of the
  Fleet view and where it leads; the Flight status table and its "Mode for ALL…" list; the proximity banner: its text,
  that it is centred, narrower than the window and covers no control of the Fly view, the Flight status page or the
  settings, and that it goes below the flight ended notice (fed through `FleetProximityMonitor::evaluateSamples()`, with
  `setSpeakerForTest()` keeping it silent); the flight ended notice's totals for one, two and no proximity alerts
  (calling `showFlight()` with an empty file name); the Flight summary of flights written as JSON into a temporary save
  path, with whole texts; the empty fleet with no QML warning. Registered with `UT_REGISTER_TEST(FleetViewUITest,
  TestLabel::Integration)`.
- **Why:** covers the Fleet view and the overlays of the main window.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt` (`TIMEOUT 300`). Fork: `BeSwarmFleetSettings`,
  `FleetFlightRecorder` (`folder()`), `FleetProximityMonitor` (`Sample`, `evaluateSamples()`, `setSpeakerForTest()`),
  `scrollIntoAncestorFlickable()`. Upstream: `MockLink`, `AppSettings::savePath`, `QmlUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetToolsUITest.h`

- **Status:** added by the fork
- **Commits:** `b2a874a44` test(fleet): cover the Fleet view, its pages and the proximity banner; `2a0417e05`
  test(fleet): cover go/no-go, profiles, fence and rally, and fleet logs
- **Purpose:** declares `FleetToolsUITest : VehicleConfigUITestBase` with `_testGoNoGoWindow`,
  `_testProfileCompareAndApply`, `_testFleetGeoFromPlan`, `_testFleetLogsWindow` and `_testRestartAllFromFleetView`, the
  helpers for extra vehicles, top-level windows (`_topLevelWindow()`, `_windowItem()`, `_clickWindowItem()`), the
  parameter editor and `_openFleetSection()`, and the saved settings keys of the groups `BeSwarmFleet` and `QGCQml`, the
  current profile and the command attempts and interval.
- **Why:** the test of the fleet tools.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt`; upstream `VehicleConfigUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetToolsUITest.cc`

- **Status:** added by the fork
- **Commits:** `60a2ec94c` fix(fleet): show the whole compare title and line up the Fleet logs titles; `122505dc4`
  fix(fleet): keep compare titles and drone names in their columns; `32e8bd2d4` test(fleet): scroll fleet items into
  unnamed Flickables until they settle; `b2a874a44` test(fleet): cover the Fleet view, its pages and the proximity
  banner; `eab26d5b8` feat(fleet): build the SBC log address from 100 + MAV_SYSID; `2a0417e05` test(fleet): cover
  go/no-go, profiles, fence and rally, and fleet logs
- **Purpose:** with ArduCopter MockLinks in a 1280×720 window: the Go/No-Go window opened from the panel (cells, detail
  popup); creating, comparing and applying a parameter profile in the compare tab; the fleet fence & rally panel of the
  Plan view; the Fleet logs and Operator log windows opened from the Fleet view, with the SBC log address template
  cleared so the download never reaches the fleet network, and the drone name (`fleetLogsDrone_<id>`) whole in its
  column, under titles at the x of their columns (`fleetLogsAutopilot_<id>`, `fleetLogsSbc_<id>`); Restart All from the
  Fleet view. Registered with `UT_REGISTER_TEST(FleetToolsUITest, TestLabel::Integration)`.
- **Why:** covers the fleet tools from their buttons to their windows.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt` (`TIMEOUT 300`). Fork: `BeSwarmFleetSettings`
  (`setSbcLogUrlTemplate()`, `setCurrentProfile()`), `FleetParameterProfiles`, the windows' and panels' objectNames,
  `scrollIntoAncestorFlickable()`. Upstream: `MockLink`, `VehicleConfigUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetMultiVehicleUITest.h`

- **Status:** added by the fork
- **Commits:** `db01ebd96` test(fleet): drop the Restart All test of the main menu; `3f0b8eaf0` test(fleet): cover fleet
  messages, restart all and parameters
- **Purpose:** declares `FleetMultiVehicleUITest : VehicleConfigUITestBase` with `_testMessagesWindowListTab`,
  `_testMessagesWindowColumnsTab`, `_testMessagesWindowIgnoresOffscreenGeometry`,
  `_testVehicleMessagesTabOpensFleetWindow`, `_testParameterEditorSwitchesVehicle`,
  `_testParameterAppliedToChosenVehicles` and `_testCompareTabAndSetOnAll`, the helpers for extra vehicles, the
  messages window (`_messagesWindow()`, `_windowItem()`, `_clickInWindow()`, `_setCheckedInWindow()`,
  `_openMessagesWindow()`, `_windowListModel()`, `_rowVehicleIds()`, `_rowSeverities()`) and the parameter editor, and
  the saved geometry and tab of the messages window.
- **Why:** the test of the multi-vehicle tools. Its Restart All test went away when Restart All left the main menu
  (`db01ebd96`); `FleetToolsUITest` covers it now.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt`; upstream `VehicleConfigUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetMultiVehicleUITest.cc`

- **Status:** added by the fork
- **Commits:** `60a2ec94c` fix(fleet): show the whole compare title and line up the Fleet logs titles; `122505dc4`
  fix(fleet): keep compare titles and drone names in their columns; `db01ebd96` test(fleet): drop the Restart All test
  of the main menu; `3f0b8eaf0` test(fleet): cover fleet messages, restart all and parameters
- **Purpose:** with ArduCopter MockLinks (and one PX4): the fleet messages window's two tabs, filters, severity and
  text filters, "Only" and "Show all", "Clear"; that a saved geometry off every screen is ignored
  (`FleetMessagesWindowGeometry`, `FleetMessagesWindowTab` in group `QGCQml`, put back afterwards); "All vehicles…" in
  the toolbar's Vehicle Messages tab; the parameter editor's vehicle selector, the "Also apply to other vehicles"
  section, the compare tab (each column title at the same x as its values, the title of the vehicle on screen whole)
  and "Set on all…". Registered with `UT_REGISTER_TEST(FleetMultiVehicleUITest, TestLabel::Integration)`.
- **Why:** covers the windows and parameter tools that work across vehicles.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt` (`TIMEOUT 300`). Fork: `FleetMessageModel`,
  `FleetParameterCompareModel`, the objectNames of `FleetMessagesWindow.qml`, `MainStatusIndicator.qml` and the
  parameter editor (planning-and-tools area). Upstream: `MockLink`, `ParameterManager`, `VehicleConfigUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetMissionUITest.h`

- **Status:** added by the fork
- **Commits:** `292d33f26` fix(fleet): show whole vehicle names and values in the fleet tables; `955d13b87` test(plan):
  cover the fleet mission panel
- **Purpose:** declares `FleetMissionUITest : QmlUITestBase` with `_testPanelOpens`, `_testStepRows`,
  `_testPerVehicleBlock` and `_testSendResults`, the helpers `_runWithTwoVehicles()`, `_openPanelWithMission()`,
  `_openFleetSection()`, `_revealAndClick()`, `_editField()`, `_shownNumber()`, `_itemTexts()` and
  `_descendantTexts()`, and the saved target, offset mode, steps and proximity radius.
- **Why:** the test of the fleet mission panel.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt`; upstream `QmlUITestBase`.
- **Tests:** itself.

### `test/QmlUITests/FleetMissionUITest.cc`

- **Status:** added by the fork
- **Commits:** `292d33f26` fix(fleet): show whole vehicle names and values in the fleet tables; `32e8bd2d4`
  test(fleet): scroll fleet items into unnamed Flickables until they settle; `955d13b87` test(plan): cover the fleet
  mission panel
- **Purpose:** with two ArduCopter MockLinks in a 1280×720 window and a plan of a takeoff and two waypoints: the panel
  opening next to the fleet fence & rally panel and from the Fleet view; the offsets of the Step mode; the red check
  that blocks the send in the Per vehicle mode, with every table text whole and in its column; the per-vehicle result
  of a send to two vehicles. Registered with `UT_REGISTER_TEST(FleetMissionUITest, TestLabel::Integration)`.
- **Why:** covers the fleet mission from the Plan view (see [planning-and-tools.md](planning-and-tools.md)).
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt` (`TIMEOUT 300`). Fork: `BeSwarmFleetSettings`, the
  fleet mission panel's objectNames, `scrollIntoAncestorFlickable()`. Upstream: `MockLink`, `PlanMasterController`,
  `MissionController`, `MissionManager`.
- **Tests:** itself.

## `test/QmlUITests`: screenshots of the developer guide

### `test/QmlUITests/BeSwarmDocsTourUITest.h`

- **Status:** added by the fork
- **Commits:** `01f5c8baf` docs(beswarm): take the screenshots over swisstopo maps; `f187e9e36`
  docs(beswarm): fix what the final review found; `346a41b8e` test(docs): add the BeSwarm docs screenshot tour
- **Purpose:** declares `BeSwarmDocsTourUITest : QmlUITestBase` with the one test slot `_tour()`, the 18 section
  functions (`_sectionMainMenu()` to `_sectionAfterFlightWindows()`), the folder helpers (`_clearShotsFolder()`,
  `_useSaveFolder()`), the notes (`_note()`, `_check()`, `_dumpCapturedLog()`, written to `_notesDir`), the capture
  helpers (`_grab()`, `_grabTopLevel()`, `_save()`, `_stillImage()`, `_settle()`, `_cropAround()`, `_dialogRect()`),
  the navigation helpers (`_click()`, `_openView()`, `_goFly()`, `_openFleetSection()`, `_openSettingsPage()`,
  `_openOptions()`, `_chooseOption()`, `_editField()`, `_openTopLevel()`), the map helpers (`_useRealMapTiles()`,
  `_zoomMapOnVehicles()`, `_restoreMapView()`), and the saved state it puts back (save path, map type, the upstream
  multi-vehicle panel switch, target, mission offsets, proximity settings, current profile, SBC log address template,
  Go / No-Go limits).
- **Why:** see the `.cc` entry.
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt` (sources only); upstream `QmlUITestBase`.
- **Tests:** none: it is a tool, not a test of the product.

### `test/QmlUITests/BeSwarmDocsTourUITest.cc`

- **Status:** added by the fork
- **Commits:** `01f5c8baf` docs(beswarm): take the screenshots over swisstopo maps; `f187e9e36`
  docs(beswarm): fix what the final review found; `346a41b8e` test(docs): add the BeSwarm docs screenshot tour
- **Purpose:** takes the screenshots of `docs/beswarm/guia-do-desenvolvedor.md`. Registered with
  `UT_REGISTER_TEST_STANDALONE(BeSwarmDocsTourUITest, TestLabel::Integration)`, so ctest and CI never run it.
  - It runs on Windows only: on other systems it skips itself (`QSKIP` under `#ifndef Q_OS_WIN`), since its save
    folder at the root of the drive (below) cannot be created there. It writes into the folder named by the
    environment variable `BESWARM_DOCS_SHOTS_DIR` and skips itself without it. Once the save folder is set up, it
    removes the old `NN-*.png` from the shots folder, then saves one `NN-<slug>.png` per screen of `kDocsTourScreens`
    (36 slugs, from `menu-principal` to `fleet-fleetLogs`), where `NN` is the slug's position in that list. The list
    has a fixed order: append new screens at the end so existing file names keep their numbers. A screen it cannot
    reach, or one not captured, fails the test with its name.
  - Its notes never go to the shots folder: `tour-notes.txt` (each step, OK or FAIL) and `tour-log.txt` (the captured
    log) are written to `_notesDir`, the folder `kDocsTourNotesFolderName` = "BeSwarmDocsTour-notes" in the system's
    temporary folder (`%TEMP%\BeSwarmDocsTour-notes` on Windows).
  - Two ArduCopter MockLinks with the companion parameters; a 1600×900 window (1280×720 for `painel-720p`); one image
    pixel per window point, cropped where the subject is small, RGB PNG at the strongest compression; an image is taken
    once its thumbnail stops changing for 1 s. The Go / No-Go board is resized to `kDocsTourBoardSize` (1300×320)
    before its grab, and the upstream multi-vehicle panel is turned off so that the fleet panel can grow to keep one
    vehicle whole in a short window.
  - The map is the grey swissTLM3D map of swisstopo in PNG tiles (`kDocsTourTileUrl` through the `CustomURL` provider;
    open data published with the credit "© swisstopo"), when a probe download works
    (`UnitTestTileGenerator::setForcedMissCount()` sends the cache misses to the network), else the simulator's
    placeholder tiles. The tour saves and restores the map provider, the map type and the custom URL, and takes the map
    icons at zoom 19 (`kDocsTourIconZoom`), the last zoom of those tiles.
  - `_useSaveFolder()` points the application's save path at the fixed folder `kDocsTourSaveFolderName` =
    "BeSwarmDocsTour" at the root of the drive (`C:\BeSwarmDocsTour` on Windows), because the windows show that path:
    the fleet flights, the operator log and the parameter profile go there. The tour fails at once, before it deletes
    any image, when that folder already exists (an earlier run left it) or would be inside the user's home folder;
    `cleanup()` removes it. The proximity alert's speech is silenced with `FleetProximityMonitor::setSpeakerForTest()`.
  - The tour drives the real UI: the main menu, the panel on the ground and in flight (after TAKEOFF ALL), the option
    and group dialogs with RTL layers, the SBC and arm-reason balloons (a pre-arm failure sent by the MockLink), a
    duplicate `MAV_SYSID` 77 on two boards, the parameter tools, the settings pages, Restart All (cancelled), the fleet
    mission and fence & rally panels, the START MISSION confirmation (cancelled), the Flight status page, the proximity
    strip and circle (radius set just above the vehicles' distance), the end of the flight (both vehicles disarmed), the
    Flight summary and the operator log and fleet logs windows.
- **Why:** the screenshots of the developer guide can be made again after a change to the UI (section 9 of the main
  guide); the images are in `docs/beswarm/imagens` (see [platform-and-build.md](platform-and-build.md)).
- **Registered in / depends on:** `test/QmlUITests/CMakeLists.txt` (sources only, no `add_qgc_test`). Run it on
  screen like the other UI tests, with `BESWARM_DOCS_SHOTS_DIR` set:
  `QGroundControl.exe --unittest:BeSwarmDocsTourUITest --onscreen --allow-multiple`. Fork: nearly every objectName of
  this area, `mainWindow`'s `fleetController` property, `BeSwarmFleetSettings`, `FleetCommandController`
  (`kTakeoffStepTimeoutMs`, `kTakeoffClimbTimeoutMs`), `FleetDuplicateIdDetector`, `FleetFlightRecorder`,
  `FleetParameterProfiles`, `FleetProximityMonitor` (`distance3D()`), `FleetRtlLayers`, `Vehicle::runPrearmChecks()`,
  `MockConfiguration::setBoardUid()`, `scrollIntoAncestorFlickable()`. Upstream: `MockLink` (`setPrearmCheck()`,
  `sendStatusTextMessage()`), `UnitTestTileGenerator`, `UrlFactory`, `QGeoTileFetcherQGC`, `FlightMapSettings`,
  `LogManager::capturedMessages()`, `QmlUITestBase`. When a merge renames an objectName the tour uses, the tour fails
  on the screen that needs it.
- **Tests:** none: it is a tool, not a test of the product.
