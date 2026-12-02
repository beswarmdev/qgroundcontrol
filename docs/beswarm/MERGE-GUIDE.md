# BeSwarm Vehicle GS: upstream merge guide

This guide is for the AI agents (and people) who merge upstream QGroundControl
(<https://github.com/mavlink/qgroundcontrol>) into the BeSwarm Vehicle GS fork. It says, file by file, what the fork
added or changed and why, how to bring each change back over a new upstream version of the file, and how to verify the
result. Every claim here was checked against the code; every command runs from the repository root.

## 1. How to use this guide

### The fork

- **What it is.** BeSwarm Vehicle GS is QGroundControl with its own display name and logos and with tools to fly a
  fleet of ArduPilot vehicles (4.7 or newer) together: the fleet panel of the Fly view, the Fleet view, the fleet
  mission and fleet fence & rally of the Plan view, parameters across vehicles, the proximity alert, the status of the
  onboard computer (SBC), the duplicate `MAV_SYSID` warning and the records of each fleet flight. Its internal identity
  stays QGroundControl: executable name, settings, data folders, QML module URIs and class names (section 7).
- **Baseline.** `6eb58f084` (`6eb58f084992665d9d6d96d8d58824c2df7cad56`) = `git merge-base master upstream/master`,
  the upstream `master` of 2026-11-06. "What the fork changed" always means `git diff 6eb58f084 master`.
- **Remotes.** `origin` is the fork, <https://github.com/beswarmdev/qgroundcontrol>; `upstream` is
  <https://github.com/mavlink/qgroundcontrol>. Check with `git remote -v`; if `upstream` is missing, add it with
  `git remote add upstream https://github.com/mavlink/qgroundcontrol.git`.
- **Shape of the change.** The fork adds files and modifies upstream files; it deletes and renames nothing
  (`git diff --name-status 6eb58f084 master | cut -f1 | sort -u` prints only `A` and `M`). Its edits to upstream text
  files are mostly additive: whole QML blocks, new properties, signals and methods, with few upstream lines changed.

### Files of the guide

- `docs/beswarm/MERGE-GUIDE.md` (this file): the procedure, the hotspots, the registration points, the branding, the
  verification, the upkeep and the index of every fork file (section 10).
- Four area files hold one entry per fork file. A file belongs to the first area whose pattern (`grep -E` on its path)
  matches:
  - [`merge-guide/vehicle.md`](merge-guide/vehicle.md): `^(src|test)/Vehicle/`, the vehicle model, the fleet
    controllers and models in `src/Vehicle` and their tests.
  - [`merge-guide/views.md`](merge-guide/views.md):
    `^src/(FlyView|FleetView|FlightMap|Toolbar|MainWindow)/|^test/QmlUITests/`, the Fly view, the Fleet view, the
    map, the toolbar, the main window and the UI tests.
  - [`merge-guide/planning-and-tools.md`](merge-guide/planning-and-tools.md):
    `^src/(MissionManager|PlanView|QmlControls|AnalyzeView|AppSettings|Settings)/|^test/MissionManager/`, the fleet
    mission and fence & rally, the parameter tools, the log download and the settings.
  - [`merge-guide/platform-and-build.md`](merge-guide/platform-and-build.md): every other path, such as `cmake/`,
    `src/Comms/`, `src/FirmwarePlugin/`, the branding assets, `translations/`, `deploy/`, `tools/`, `docs/` and the
    repository's root files.
- The developer guide in Portuguese, `docs/beswarm/guia-do-desenvolvedor.md`, shows each fork feature on screen; use it
  to check that a merged feature still behaves as before.

### Entry format

Each entry in the area files has this shape:

```markdown
### `src/Path/To/File.cc`

- **Status:** modified upstream file | added by the fork
- **Commits:** `abc1234` subject; `def5678` subject
- **What changed:** (modified) each hunk's intent, naming the functions, properties or QML ids it touches
- **Purpose:** (added) what the file does for the fork
- **Why:** the reason, in one or two sentences
- **Re-apply on conflict:** (modified) how to bring the change back over a new upstream version of the file
- **Registered in / depends on:** (added) CMake list, QML module, resource or test list; upstream APIs it uses
- **Tests:** the tests that cover it, or "none"
```

Similar files (Android and iOS icons, the plans and designs in `docs/superpowers`, the guide images) may share one
entry that names each path in backticks.

### Finding what you need

```bash
f=src/Vehicle/Vehicle.cc
grep -rnF "### \`$f\`" docs/beswarm/merge-guide/        # the file's entry
git log --format='%h %s' 6eb58f084..master -- "$f"      # the fork's commits on it
git diff 6eb58f084 master -- "$f"                       # what the fork changed
git diff 6eb58f084 upstream/master -- "$f"              # what upstream changed since the baseline
```

## 2. Merge procedure

The git commands run in Git Bash; the build and test commands of section 8 run in PowerShell.

1. Start from a clean, current `master`:

   ```bash
   git switch master
   git status --short                 # must print nothing
   git pull --ff-only origin master
   ```

2. Fetch upstream. The local `upstream/master` is only as fresh as its last fetch (when this guide was written it
   still pointed at the baseline). The tags matter too: the version shown by the app comes from
   `git describe --tags` (`cmake/modules/Git.cmake`).

   ```bash
   git fetch upstream --tags
   git merge-base master upstream/master              # must print the baseline of section 1
   git log --oneline master..upstream/master | wc -l  # upstream commits to bring in
   ```

   If the merge base is not the baseline of section 1, an earlier merge did not update this guide: bring the guide up
   to date first (section 9).

3. Merge on a branch, never on `master`, and merge rather than rebase: `master` is published on `origin`.

   ```bash
   git switch -c "merge/upstream-$(date +%F)" master
   git merge --no-ff --no-commit upstream/master
   git diff --name-only --diff-filter=U               # the files in conflict
   ```

4. Resolve each conflicted file with its entry (section 1, "Finding what you need"). During this merge `ours` is the
   fork and `theirs` is upstream.
   - **Upstream file modified by the fork:** keep upstream's new code and re-apply the fork's hunks as the entry's
     **Re-apply on conflict** line says. Never drop a fork hunk because it no longer fits: adapt it to the new upstream
     code, and update the entry when the way to re-apply it changed.
   - **Branding asset** (icons, logos, the Android launcher XML; section 7): keep the fork's file with
     `git checkout --ours -- <path>`.
   - **CMake list or QML module file list:** keep both sides; the fork's lines are listed in section 6.
   - **`AGENTS.md`:** take upstream's text and keep the `## BeSwarm Fork` section at the end of the file.
   - **Upstream deleted or renamed a file the fork modified** (a modify/delete conflict): find where the code went
     (`git log --oneline --name-status 6eb58f084..upstream/master -- <path>`), move the fork's hunks there,
     `git rm <path>`, and move the entry to the new path.
   - Mark each file resolved with `git add <path>`; `git diff --cached --check` must report no conflict markers.

5. Check what merged without conflicts too. The fork's added files call upstream APIs (each entry's
   **Registered in / depends on** line, and the hooks in section 6); an upstream rename breaks the build, or, in QML,
   only the running app. Run the branding checks of section 7, build on Windows and run the tests of section 8
   before committing.

6. Commit the merge with `git commit` (the default `Merge remote-tracking branch 'upstream/master' ...` message passes
   the commit-msg hook). Then update this guide (section 9) in a separate `docs(beswarm): ...` commit on the same
   branch.

7. Do not merge the branch into `master` and do not push to `origin` without the maintainer's approval.

## 3. Conflict hotspots

The upstream files the fork changed most, ranked by the lines it added (first column of
`git diff --numstat --diff-filter=M 6eb58f084 master | sort -k1,1nr`). Past the 20th file the fork adds 22 lines or
fewer per file. The full entry of each file is in the area file named in parentheses.

1. `src/MainWindow/MainWindow.qml` (+215 −0, views). The fleet's shared state and overlays: one
   `FleetCommandController` (`id: fleetCommandController`, `mainWindow.fleetController`) fed by `fleetTargetIds` and
   `fleetRestrictToTargets`, computed from `BeSwarmFleetSettings.target`; the windows `FleetMessagesWindow`,
   `FleetGoNoGoWindow`, `FleetLogsWindow` and `FleetOperatorLogWindow`, the `RestartAllDialog` factory and the
   functions that open them (`showFleetMessages`, `showFleetGoNoGo`, `showFleetLogs`, `showOperatorLog`,
   `showRestartAllDialog`, `showFleetView`); `fleetLinkLostAtMs`; `FleetProximityBanner`, `FleetFlightEndedNotice`
   and `FleetConfirmOverlay` over the views; `FleetFlightRecorder.saveIncompleteFlight()` in `finishCloseProcess()`
   before `QGroundControl.linkManager.shutdown()`. All additive blocks: keep upstream's file and add them back at the
   same places.
2. `src/QmlControls/ParameterEditor.qml` (+174 −7, planning-and-tools). The vehicle selector
   (`parameterEditor_vehicleCombo`), the "Compare vehicles" tab (`FleetParameterCompare` in a `Loader`), two
   `FleetParameterController` (`fleetEditController`, `fleetSetOnAllController`), a `FleetProfileApplyController`, the
   dialogs `FleetSetOnAllDialog`, `FleetProfilesDialog` and `FleetProfileApplyDialog`, and the functions
   `editParameter`, `openSetOnAll`, `openProfiles` and `openApplyProfile`. A click on a row now goes through
   `_openEditor()`.
3. `src/Comms/MockLink/MockLink.cc` (+140 −17, platform-and-build). The simulated onboard computer (component
   `MAV_COMP_ID_ONBOARD_COMPUTER`): its heartbeat state and silence, `sendSbcStatus`, `sendSbcInfo`,
   `sendSbcStatusText` and `_handleSbcCommand`; an answer to `MAV_CMD_RUN_PREARM_CHECKS` in `_handleCommandLong` and
   `_handleCommandInt`; the test-only board `uid` in `AUTOPILOT_VERSION`. 16 of the 17 deleted lines reformat the
   `mavlink_msg_autopilot_version_pack_chan` call in `_respondWithAutopilotVersion()`: on conflict keep upstream's
   formatting and add back only the `_boardUid` block after the call. The 17th, in `_sendCompanionHeartBeat()`,
   replaces `MAV_STATE_ACTIVE` with `_sbcSystemStatus`, next to the added early return while `_sbcSilent` or
   `_sbcSilentUntilMs` holds: keep both, since `VehicleSbcTest` and the fleet UI tests depend on the simulated SBC
   state.
4. `src/Vehicle/Vehicle.cc` (+135 −0, vehicle). `VehicleSbc` (`_sbc`, fed by messages from
   `MAV_COMP_ID_ONBOARD_COMPUTER` in `_mavlinkMessageReceived`), the per-vehicle speech mute (`audioMuted`, with an
   early return in `_say()`), `firmwareLabel` and `fleetFirmwareSupported` through the firmware plugin, the pre-arm
   reasons (`_addPrearmReason`, `_expirePrearmReasons`, `_clearPrearmReasons`, `runPrearmChecks`) and the
   `statusTextLogged` signal.
5. `src/PlanView/PlanView.qml` (+110 −0, planning-and-tools). The "Fleet mission" and "Fleet fence & rally" buttons
   (`planView_fleetMissionButton`, `planView_fleetGeoButton`, shown with two or more vehicles), `FleetMissionPanel`,
   `FleetGeoPanel`, `openFleetPanel()`, and the map layers of the moved paths and the rally slots.
6. `src/FlyView/FlyViewMap.qml` (+73 −0, views). The proximity alert on the 2D map: a `MapItemView` over
   `FleetProximityMonitor.alertPairs` that draws a dashed red circle and the distance (`import QtQuick.Shapes`).
7. `src/QmlControls/ParameterEditorDialog.qml` (+70 −0, planning-and-tools). The `fleetParameterController` property
   and the "Also apply to other vehicles" section; a saved value goes to the marked vehicles through
   `applyRawValue()` only when it passed validation.
8. `test/Vehicle/CMakeLists.txt` (+53 −0, vehicle). The fleet test sources (with the `FleetTestBase` helper) and their
   `add_qgc_test` lines, in alphabetical order among upstream's.
9. `src/Vehicle/Vehicle.h` (+51 −0, vehicle). The declarations for row 4: the `Q_PROPERTY`s `audioMuted`,
   `firmwareLabel`, `fleetFirmwareSupported`, `prearmReasons`, `prearmReasonsTime` and `sbc`, their signals, and the
   test hooks under `QGC_UNITTEST_BUILD`.
10. `src/FlyView/FlyViewWidgetLayer.qml` (+51 −1, views). The `FlyViewFleetPanel` (`id: fleetPanel`) above the
    bottom-right controls, its occluder rectangle, the reduced `maximumHeight` of `topRightPanel`, and the duplicate
    `MAV_SYSID` banner (`fleetDuplicateBanner`).
11. `android/res/drawable/ic_launcher_foreground.xml` (+50 −21, platform-and-build). The Android launcher icon redrawn
    with the BeSwarm logo; no code. On conflict keep the fork's file.
12. `src/Vehicle/MultiVehicleManager.cc` (+48 −2, vehicle). Owns `FleetMessageModel` (`fleetMessages`) and
    `FleetDuplicateIdDetector` (`duplicateDetector`), keeps the set of muted vehicle ids, creates `FleetRtlLayers` in
    `init()`, and shows the display name in the duplicate system id message.
13. `src/FlightMap/MapItems/VehicleMapItem.qml` (+47 −1, views). Paints the vehicle icon in its fleet color
    (`BeSwarmFleetSettings.vehicleColor`) over an outline, at full opacity.
14. `src/FlyView/FlyViewGeoMap.qml` (+41 −0, views). The same proximity circle and distance label on the geo map
    (`GeoMapCircle`, `GeoMapMissionLabel`).
15. `src/FirmwarePlugin/APM/APMFirmwarePlugin.cc` (+37 −0, platform-and-build). Overrides `fleetFirmwareSupported()`
    (ArduPilot 4.7 or newer; true while the version is unknown) and `fleetFirmwareName()` (ArduCopter, ArduPlane,
    ArduRover, ArduSub).
16. `src/Vehicle/CMakeLists.txt` (+28 −1, vehicle). The fleet sources in `target_sources`; the deleted line splits
    `target_sources(${CMAKE_PROJECT_NAME}` over two lines.
17. `translations/qgc_source_pt_PT.ts` (+25 −20, platform-and-build). The Portuguese strings of the rebranding, with
    `%1` where the text named QGroundControl. Upstream rewrites translation files in bulk: take upstream's file and
    re-apply the fork's hunks.
18. `test/QmlUITests/QmlUITestBase.cc` (+24 −2, views). `scrollIntoAncestorFlickable()` and the shared
    `_scrollIntoFlickable()` behind `scrollIntoView()`, used by the fleet UI tests.
19. `src/Toolbar/MainStatusIndicator.qml` (+23 −2, views). The "All vehicles…" (`vehicleMessagesAllVehiclesButton`)
    and "Clear all vehicles" (`vehicleMessagesClearAllVehiclesButton`) buttons of the vehicle messages drawer.
20. `src/AnalyzeView/OnboardLogs/OnboardLogController.cc` (+22 −0, planning-and-tools). `setVehicle()`, so that
    `FleetLogDownloader` can run one controller per vehicle, `_vehicleRemoved()`, and the destructor turning the
    lost-link detection back on when a transfer was running.

## 4. Upstream files modified by the fork

Each upstream file the fork modified has an entry with **Status:** `modified upstream file` in its area file (section
1), and each such entry has a **Re-apply on conflict** line. List the files with:

```bash
git diff --name-only --diff-filter=M 6eb58f084 master
```

## 5. Files added by the fork

Each file the fork added has an entry with **Status:** `added by the fork` in its area file, with its purpose, where it
is registered and what it uses from upstream. List the files with:

```bash
git diff --name-only --diff-filter=A 6eb58f084 master
```

## 6. Registration points and build system

A new fork file only takes part in the build where it is registered. When a merge reorders or rewrites one of these
lists, check that every fork line is still there.

### CMake targets and QML modules

| File | What the fork registers there |
| --- | --- |
| `src/CMakeLists.txt` | `add_subdirectory(FleetView)` and `FleetViewModule` in `target_link_libraries(${CMAKE_PROJECT_NAME} ...)` |
| `src/FleetView/CMakeLists.txt` | added: `qt_add_library(FleetViewModule STATIC)` and the QML module `QGroundControl.FleetView` (4 QML files) |
| `src/Vehicle/CMakeLists.txt` | `target_sources` of the application: `BeSwarmFleetSettings`, the 11 `Fleet*` classes, `VehicleSbc` |
| `src/MissionManager/CMakeLists.txt` | `target_sources`: `FleetGeoController`, `FleetMissionController` |
| `src/QmlControls/CMakeLists.txt` | `target_sources`: `FleetParameterCompareModel`, `FleetParameterController`, `FleetParameterProfiles`; QML module `QGroundControl.Controls`: 4 `Fleet*.qml` |
| `src/AnalyzeView/OnboardLogs/CMakeLists.txt` | `target_sources`: `FleetLogDownloader` |
| `src/FlyView/CMakeLists.txt` | QML module `QGroundControl.FlyView`: 11 `Fleet*.qml` and `FlyViewFleetPanel.qml` |
| `src/PlanView/CMakeLists.txt` | QML module `QGroundControl.PlanView`: `FleetGeoPanel.qml`, `FleetMissionPanel.qml`, `FleetMissionProfileChart.qml` |
| `src/Toolbar/CMakeLists.txt` | QML module `QGroundControl.Toolbar`: `RestartAllDialog.qml` |
| `src/AppSettings/CMakeLists.txt` | QML module `QGroundControl.AppSettings`: `FleetSettingsPage.qml` |

The fork's C++ classes declare `QML_ELEMENT`, `QML_SINGLETON` or `QML_UNCREATABLE` and are compiled into the
application target, whose QML module is `QGC` (`qt_add_qml_module(${CMAKE_PROJECT_NAME} URI QGC ...)` in the root
`CMakeLists.txt`). Adding the `.cc` and `.h` to `target_sources` is their whole registration; there is no
`qmlRegister*` call. The QML singletons are `BeSwarmFleetSettings`, `FleetFlightRecorder`, `FleetOperatorLog`,
`FleetProximityMonitor`, `FleetRestartController`, `FleetRtlLayers` and `FleetParameterProfiles`. The fork adds no
`.qrc` file and changes no resource list: its logos replace upstream files in place (section 7), and
`resources/icons/BESWARM.png` is only the source they were made from.

### Hooks in upstream classes

Fork code and QML call these members that the fork added to upstream classes. If upstream renames or moves the code
around them, re-add them: C++ fails to build without them, QML fails only at run time.

- `Vehicle`: `sbc`, `audioMuted`, `firmwareLabel`, `fleetFirmwareSupported`, `prearmReasons`, `prearmReasonsTime`,
  `runPrearmChecks()`, the signal `statusTextLogged`, and the test hooks `spokenTextsForTest()` and
  `setPrearmReasonTimeoutForTest()`.
- `MultiVehicleManager`: `fleetMessages`, `duplicateDetector`, `vehicleAudioMuted()`, `setVehicleAudioMuted()`,
  `setAllVehiclesAudioMuted()`, `clearVehicleAudioMutes()`, the signal `vehicleAudioMutedChanged`, and the creation of
  `FleetRtlLayers` in `init()`.
- `VehicleLinkManager`: the signal `linkAdded`; its spoken messages go through `Vehicle::_say()` so that the mute
  covers them.
- `VehicleReadiness`: `takeoffArmFlightMode()`.
- `FirmwarePlugin`: the virtuals `fleetFirmwareSupported()` and `fleetFirmwareName()`, overridden in
  `APMFirmwarePlugin`.
- `OnboardLogController`: `setVehicle()`. `MAVLinkProtocol`: `flushCurrentLog()`.
- `MockLink` and `MockConfiguration`: the simulated onboard computer and `boardUid` (test API).
- QML: `mainWindow.fleetController`, `fleetConfirmOverlay`, `fleetTargetIds`, `fleetTargetWord`,
  `fleetLinkLostAtMs` and the `show*` functions of row 1 in section 3; the `fleetPanel` rectangle of
  `FlyViewOccluders.qml`.

### Settings and stored data

- Facts: `fleetCommandAttempts` (default 3, 1 to 20) and `fleetCommandIntervalSec` (default 2 s, 1 to 60) in
  `src/Settings/FlyView.SettingsGroup.json`, declared in `src/Settings/FlyViewSettings.h` (`DEFINE_SETTINGFACT`) and
  `src/Settings/FlyViewSettings.cc` (`DECLARE_SETTINGSFACT`), shown under "Fleet Panel" in
  `src/AppSettings/pages/FlyView.SettingsUI.json`.
- The settings page "BeSwarm Fleet" (`FleetSettingsPage.qml`) is listed in `src/AppSettings/pages/SettingsPages.json`.
- `BeSwarmFleetSettings` keeps the other fleet preferences in the `QSettings` group `BeSwarmFleet`, not in Facts.
- Fleet files go under the application save path (`AppSettings::savePath`): `BeSwarm/FleetFlights`, `BeSwarm/Flights`,
  `BeSwarm/OperatorLog` and `BeSwarm/Profiles`.

### Tests

- `test/Vehicle/CMakeLists.txt`, `test/MissionManager/CMakeLists.txt` and `test/QmlUITests/CMakeLists.txt`: each fleet
  test is in `target_sources` and has an `add_qgc_test` line; its `.cc` registers it with `UT_REGISTER_TEST(...)`.
- `BeSwarmDocsTourUITest` (the screenshots of the developer guide) is registered with `UT_REGISTER_TEST_STANDALONE`
  and has no `add_qgc_test`, like upstream's `GeoMapPerfUITest`, so ctest and CI never run it. It writes to the folder
  in `BESWARM_DOCS_SHOTS_DIR` and skips itself without it.
- `tools/tests/test_beswarm_sbc_logs.py` and `tools/tests/test_beswarm_sbc_status.py` are found by pytest; nothing
  registers them.

### Build options, lint and packaging

- `cmake/CustomOptions.cmake` adds the cache variable `QGC_APP_DISPLAY_NAME`, written into `src/qgc_version.h.in` and
  used by `cmake/platform/Windows.cmake` (section 7).
- `.typos.toml` excludes `docs/superpowers/`, where the fork's plans and designs are written in Portuguese.
- `deploy/beswarm/` holds the packaging scripts; CMake does not call them. They build with the `Windows` and `Linux`
  presets and package with upstream's install rules (`cmake --install --component Runtime` on Windows, upstream's
  `CreateAppImage.cmake` on Linux), so an upstream change to those rules shows up in the packaging boot tests
  (section 8).

## 7. Branding checklist

The user sees "BeSwarm Vehicle GS"; the internal name stays "QGroundControl". The branding commits are `506def6a2`,
`fb938f343`, `45a054b06`, `11ceb243f`, `3189e38ab` and `23727fef2`, listed by
`git log --oneline 6eb58f084..master | grep branding`; the plan behind them is
`docs/superpowers/plans/2026-11-09-beswarm-branding.md`.

### Where the brand lives

- **Display name.** `QGC_APP_DISPLAY_NAME` = `"BeSwarm Vehicle GS"` in `cmake/CustomOptions.cmake`, next to
  `QGC_APP_NAME` = `"QGroundControl"`; `#define QGC_APP_DISPLAY_NAME` in `src/qgc_version.h.in`;
  `setApplicationDisplayName(QStringLiteral(QGC_APP_DISPLAY_NAME))` in `src/QGCApplication.cc`;
  `QGroundControlQmlGlobal::appName()` returns `QGuiApplication::applicationDisplayName()`
  (`src/QmlControls/QGroundControlQmlGlobal.cc`), so `QGroundControl.appName` in QML shows the brand;
  `src/Utilities/Platform/Platform.cc` uses `QGC_APP_DISPLAY_NAME` in its startup errors; `cmake/platform/Windows.cmake`
  puts it in the executable's version resource (`QT_TARGET_DESCRIPTION`, `QT_TARGET_PRODUCT_NAME`).
- **C++ messages** use `applicationDisplayName()` instead of `applicationName()`: `src/Comms/LinkInterface.cc`,
  `src/FactSystem/ParameterManager.cc`, `src/FirmwarePlugin/PX4/PX4FirmwarePlugin.cc`,
  `src/GPS/Receiver/GPSReceiverMessages.cc`, `src/MissionManager/CorridorScanComplexItem.cc`,
  `src/MissionManager/LandingComplexItem.cc`, `src/MissionManager/MissionController.cc`,
  `src/MissionManager/StructureScanComplexItem.cc`, `src/MissionManager/SurveyComplexItem.cc`,
  `src/QmlControls/ParameterEditorController.cc`, `src/Utilities/QGCVersionCheck.cc`,
  `src/Vehicle/MultiVehicleManager.cc` and `src/QGCApplication.cc`.
- **QML text** uses `qsTr("...%1...").arg(QGroundControl.appName)`:
  `src/AnalyzeView/VideoRecordings/VideoRecordingsPage.qml`, `src/AppSettings/HelpSettings.qml`,
  `src/AutoPilotPlugins/Common/ESP8266Component.qml`, `src/FlyView/PreFlightSoundCheck.qml`,
  `src/GPS/Qml/GPSReceiverSettings.qml` and `src/Vehicle/VehicleSetup/JoystickComponentButtons.qml`.
- **Settings text** (JSON has no placeholders, so the literal `BeSwarm Vehicle GS`):
  `src/Settings/Mavlink.SettingsGroup.json`, `src/Settings/RTK.SettingsGroup.json`,
  `src/Settings/Video.SettingsGroup.json`.
- **Translations:** `translations/qgc_source_pt_PT.ts` and `translations/qgc_json_pt_PT.ts`.
- **Logos and icons** (same file names as upstream, BeSwarm content): `resources/QGCLogoFull.svg`,
  `resources/QGCLogoWhite.svg`, `resources/QGCLogoBlack.svg`, `resources/QGCLogoArrow.svg`,
  `resources/icons/qgroundcontrol.ico`, `resources/icons/qgroundcontrol.png`, `resources/icons/android_512x512.png`,
  `resources/icons/android_dev_512x512.png`, and the source logo `resources/icons/BESWARM.png` (added).
- **Windows:** `deploy/windows/WindowsQGC.ico`, `deploy/windows/installheader.bmp`.
- **Linux:** `deploy/linux/QGroundControl.svg`, `deploy/linux/QGroundControl_256.png`.
- **macOS:** `deploy/macos/qgroundcontrol.icns`.
- **Android:** `android/res/drawable-*/icon.png` and `android/res/mipmap-*/ic_launcher.png` (six densities each,
  `ldpi` to `xxxhdpi`), `android/res/drawable/ic_launcher_foreground.xml`, and `ic_launcher_background` = `#1D1D1D`
  in `android/res/values/ic_launcher_colors.xml`.
- **iOS:** every PNG in `deploy/ios/Images.xcassets/AppIcon.appiconset/`.
- **Packages:** the scripts in `deploy/beswarm/` name the artifacts `BeSwarmVehicleGS`,
  `BeSwarmVehicleGS-win64-portable.zip` and `BeSwarmVehicleGS-linux-x86_64.AppImage`.

### What must not change

`QGC_APP_NAME`, `QGC_ORG_NAME`, `QGC_ORG_DOMAIN` and `QGC_PACKAGE_NAME` in `cmake/CustomOptions.cmake`, the
executable name (`QGroundControl.exe`), the settings namespace, the `QGroundControl` data folder, the QML module URIs
(`import QGroundControl...`), class and file names, log categories, and protocol or file-format strings. Changing them
would lose the users' settings and links and break upstream merges.

### Checks after a merge

```bash
# Upstream code added since the baseline that may show the application's name: rebrand what the user sees.
# C++ and QML: translated strings naming it, applicationName() (the fork uses applicationDisplayName()), and string
# lines that continue a message over several lines.
git diff 6eb58f084 upstream/master -- src |
    grep -nE '^\+.*((qsTr|\btr)\(.*(QGroundControl|QGC)|applicationName\(\))|^\+\s*"[^"]*(QGroundControl|QGC)' |
    grep -v 'QGroundControl\.appName'
# JSON settings text
git diff 6eb58f084 upstream/master -- 'src/*.json' | grep -nE '^\+.*"(shortDesc|longDesc|label)".*(QGroundControl|QGC)'
# Branding assets the merge changed: each must be the fork's file, or a new upstream asset that needs a BeSwarm version
git diff --name-status master -- 'resources/QGCLogo*.svg' resources/icons deploy/windows deploy/linux \
    deploy/macos deploy/ios android/res
```

Then run the app: the window title says "BeSwarm Vehicle GS" and the toolbar shows the BeSwarm logo.

## 8. Verification after a merge

Run the branding checks of section 7 ("Checks after a merge"), build on Windows and run the tests before committing the
merge (section 2, step 5). The Linux build is made from a commit, so it runs on the merge commit; run everything again
on the final commit. Build and packaging details: `docs/superpowers/guides/windows-build-e-migracao.md` (Visual Studio 2022 Build Tools, Qt 6.12.0
`msvc2022_64`, GStreamer, CMake and Ninja), `deploy/beswarm/README.md`, the `just` recipes in `tools/README.md` and the
CMake presets in `cmake/README.md`.

### Build on Windows

In PowerShell, inside the Visual Studio developer shell (a configure run outside it stores empty compiler flags):

```powershell
$vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools'
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -DevCmdArguments '-arch=x64 -host_arch=x64' -SkipAutomaticLocation
$env:QT_ROOT_DIR = 'C:\Qt\6.12.0\msvc2022_64'
cmake --preset Windows-debug                        # Debug, tests on, build\Windows-debug
cmake --build --preset Windows-debug --clean-first  # after a merge, rebuild every object
```

The test executable is `build\Windows-debug\Debug\QGroundControl.exe`. To run it and the tests, put the Qt and
GStreamer DLLs on the `PATH` of the same shell:

```powershell
$cache = 'build\Windows-debug\CMakeCache.txt'
$gst = (Select-String -Path $cache -Pattern '^QGC_GST_RESOLVED_ROOT:INTERNAL=(.*)$').Matches[0].Groups[1].Value
$env:Path = "$env:QT_ROOT_DIR\bin;$($gst -replace '/', '\')\bin;$env:Path"
```

### Build on Linux

The Linux build runs in the WSL distro `Ubuntu-26.04` from a clone whose `origin` is the Windows repository, so commit
first: only committed refs are built. The one-time WSL setup is in `deploy/beswarm/README.md`.

```powershell
powershell -ExecutionPolicy Bypass -File deploy\beswarm\dist-linux.ps1 -Ref <merge-branch> -DistDir <scratch-folder>
```

It builds with the `Linux` preset, makes the AppImage and boot-tests both the binary and the AppImage with
`--simple-boot-test`; it exits non-zero on any failure. The AppImage needs glibc 2.43 or newer on the machine that runs
it.

### Fleet tests

```powershell
ctest --test-dir build\Windows-debug -C Debug --output-on-failure `
    -R '^(BeSwarmFleetSettingsTest|Fleet[A-Za-z]*Test|Vehicle(Sbc|AudioMute|PrearmReasons)Test)$' -E 'UITest'
```

This selects the 19 fleet C++ tests: `BeSwarmFleetSettingsTest`, `FleetCommandControllerTest`,
`FleetDuplicateIdDetectorTest`, `FleetFlightLogTest`, `FleetGeoControllerTest`, `FleetGoNoGoModelTest`,
`FleetLogDownloaderTest`, `FleetMessageModelTest`, `FleetMissionControllerTest`, `FleetOperatorLogTest`,
`FleetParameterCompareModelTest`, `FleetParameterControllerTest`, `FleetParameterProfilesTest`,
`FleetProximityMonitorTest`, `FleetRestartControllerTest`, `FleetRtlLayersTest`, `VehicleSbcTest`,
`VehicleAudioMuteTest` and `VehiclePrearmReasonsTest`. One test alone:
`build\Windows-debug\Debug\QGroundControl.exe --unittest:<Name>`, or
`ctest --test-dir build\Windows-debug -C Debug -R <Name>`. Neither console says which case failed: add
`--unittest-output <file>.xml` and read the JUnit XML written next to it as `<file>-<Name>.xml`.

The Python tests of the SBC services (`just test-python` runs them with the rest of `tools/tests`):

```powershell
uv run --frozen --project tools --group test pytest -q `
    tools/tests/test_beswarm_sbc_logs.py tools/tests/test_beswarm_sbc_status.py
```

### UI tests, on screen

The UI tests do not run under ctest on Windows: they exit with `0xc0000409` there. Run each one on screen, with the
display awake (a sleeping display makes them time out waiting for the first connection). The fleet UI tests are
`FleetMissionUITest`, `FleetMultiVehicleUITest`, `FleetSbcColorsUITest`, `FleetToolsUITest`, `FleetViewUITest` and
`FlyViewFleetPanelUITest`; also run the upstream UI tests of the views the merge touched.

```powershell
$env:QSG_RHI_PREFER_SOFTWARE_RENDERER = '1'
$uiArgs = '--unittest:FleetViewUITest', '--onscreen', '--allow-multiple', '--unittest-output', "$env:TEMP\ui.xml"
$p = Start-Process -Wait -PassThru -NoNewWindow -FilePath build\Windows-debug\Debug\QGroundControl.exe `
    -ArgumentList $uiArgs
$p.ExitCode   # 0 passed, -N means N failures; the cases are in $env:TEMP\ui-FleetViewUITest.xml
```

`Start-Process` keeps PowerShell 5.1 from turning the "QML debugging is enabled" line on stderr into an error.

### Full suite and the known failures

```powershell
ctest --test-dir build\Windows-debug -C Debug -L 'Unit|Integration' -LE 'Flaky|Network' `
    -E 'UITest|TopLevelViewsTest' -j 8
```

On this team's Windows machine, this run (UI tests excluded) fails these tests at `00f63bcd0`, so a failure in this
list is not caused by the merge:

- `BluetoothWorkerTest`
- `CMake.CoverageCleanWithoutGcovr`, `CMake.CoverageProjectTargets`, `CMake.CoverageReleaseRequest`
- `CMake.MoccacheLauncherStable`, `CMake.PythonVenvStaleCache`
- `CMake.SanitizerProjectTargets`, `CMake.SanitizerReleaseRequest`
- `ComponentInformationCacheTest`
- `GPSProtocolRuntimeTest`
- `GStreamer.test_windows_installer_guard` (ctest may list it under "did not run")
- `GeoTagControllerTest`
- `GstSourceFactoryStreamTest`, `GstVideoReceiverPipelineTest`, `GstVideoReceiverReconnectTest`
- `JsonResourceAuditTest`
- `LinkManagerTest`
- `MissionCommandTreeEditorTest`
- `NTRIPHttpSessionTest`
- `ParameterManagerTest.2`
- `PlatformTest`
- `QGCArchiveModelTest`, `QGCCompressionTest`
- `VideoManagerTest`

`ParameterManagerTest.1` fails only under parallel load (`-j 8`); it passes when run alone. Any other failure is the
merge's until proven otherwise.

### Packaging boot tests

```powershell
powershell -ExecutionPolicy Bypass -File deploy\beswarm\dist-windows.ps1 -DistDir <scratch-folder>
```

It builds `build\Windows` (preset `Windows`, Release), installs the `Runtime` component, starts the installed
executable with `--simple-boot-test` with no Qt or GStreamer on the `PATH`, and zips it with its `.sha256`; it exits
non-zero on any failure. The Linux AppImage gets the same boot test from `dist-linux.ps1` (above). Use a scratch
`-DistDir` for a merge branch: the default, `C:\gits\qgc-dist`, holds the released artifacts.

### Lint

`just lint` (or `prek run --files <files>` on the files the merge changed) passes; see `AGENTS.md` and
`tools/README.md`.

## 9. Keeping this guide current

- **Rule.** Every commit that adds or changes a fork file updates its entry in the area file and its row in the index
  (section 10), in the same commit. A newly modified upstream file gets a new entry with a **Re-apply on conflict**
  line. When users see the change, the developer guide `docs/beswarm/guia-do-desenvolvedor.md` and its screenshots are
  updated too. The `## BeSwarm Fork` section at the end of `AGENTS.md` states this rule for every agent.
- **The fork's files.** `git diff --name-status 6eb58f084 master` lists them (`A` added, `M` modified).
- **Coverage check.** It prints nothing when every fork file has an entry in its area file and a row in the index
  (section 10 only, since the other sections of this file also name some paths):

  ```bash
  BASE=6eb58f084
  G=docs/beswarm/merge-guide
  V='^(src|test)/Vehicle/'
  W='^src/(FlyView|FleetView|FlightMap|Toolbar|MainWindow)/|^test/QmlUITests/'
  P='^src/(MissionManager|PlanView|QmlControls|AnalyzeView|AppSettings|Settings)/|^test/MissionManager/'
  cover() {
      local label="$1" text="$2"
      shift 2
      git diff --name-only "$BASE" HEAD | grep "$@" | while read -r f; do
          grep -qF "\`$f\`" <<<"$text" || echo "MISSING $f in $label"
      done
  }
  cover vehicle "$(cat "$G/vehicle.md")" -E "$V"
  cover views "$(cat "$G/views.md")" -E "$W"
  cover planning-and-tools "$(cat "$G/planning-and-tools.md")" -E "$P"
  cover platform-and-build "$(cat "$G/platform-and-build.md")" -vE "$V|$W|$P"
  cover index "$(sed -n '/^## 10\. File index/,$p' docs/beswarm/MERGE-GUIDE.md)" -E '.'
  ```

- **After an upstream merge.** The baseline moves to the new `git merge-base master upstream/master`. Replace the old
  baseline everywhere in `docs/beswarm` (`grep -rln 6eb58f084 docs/beswarm`), rank the hotspots again (section 3),
  update the entries whose re-apply instructions changed, and refresh the known failures (section 8) from a full run.
- **Screenshots of the developer guide.** `BeSwarmDocsTourUITest` makes them again: run it on screen like the other
  UI tests, with `BESWARM_DOCS_SHOTS_DIR` set to the output folder.

## 10. File index

The table of every fork file (path, added or modified, area and commits) follows.
