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
grep -rnF "\`$f\`" docs/beswarm/merge-guide/            # its entry, alone or grouped, and other mentions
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
     (`git log --oneline --name-status 6eb58f084..upstream/master -- <path>` names the commit that removed it, and
     `git show -M --stat <commit>` shows where a rename sent it), move the fork's hunks there, `git rm <path>`, and
     move the entry to the new path.
   - Mark each file resolved with `git add <path>`; `git diff --cached --check` must report no conflict markers. It
     also lists trailing whitespace, which upstream lines may already carry: only the conflict markers block the merge.

5. Check what merged without conflicts too. The fork's added files call upstream APIs (each entry's
   **Registered in / depends on** line, and the hooks in section 6); an upstream rename breaks the build, or, in QML,
   only the running app. Before committing, build on Windows (section 8), then run the branding checks of section 7
   (the last one runs the built app), then the tests of section 8.

6. Commit the merge with `git commit --no-edit --cleanup=strip`. The default
   `Merge remote-tracking branch 'upstream/master' ...` message passes the commit-msg hook; `--cleanup=strip` drops the
   commented `# Conflicts:` lines that git otherwise keeps in it when no editor opens. Then update this guide
   (section 9) in a separate `docs(beswarm): ...` commit on the same branch.

7. Do not merge the branch into `master` and do not push to `origin` without the maintainer's approval.

## 3. Conflict hotspots

The upstream files the fork changed most, ranked by the lines it added (first column of
`git diff --numstat --diff-filter=M 6eb58f084 master | sort -k1,1nr`). Past the 20th file the fork adds 22 lines or
fewer per file; the 21st, `src/Vehicle/MultiVehicleManager.h` (+22 −0, vehicle), ties the 20th and is left out. The full
entry of each file is in the area file named in parentheses.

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
9. `src/FlyView/FlyViewWidgetLayer.qml` (+52 −1, views). The `FlyViewFleetPanel` (`id: fleetPanel`) above the
   bottom-right controls, its occluder rectangle, the reduced `maximumHeight` of `topRightPanel`, and the duplicate
   `MAV_SYSID` banner (`id: duplicateBanner`, objectName `fleetDuplicateBanner`).
10. `src/Vehicle/Vehicle.h` (+51 −0, vehicle). The declarations for row 4: the `Q_PROPERTY`s `audioMuted`,
    `firmwareLabel`, `fleetFirmwareSupported`, `prearmReasons`, `prearmReasonsTime` and `sbc`, their signals, and the
    test hooks under `QGC_UNITTEST_BUILD`.
11. `android/res/drawable/ic_launcher_foreground.xml` (+50 −21, platform-and-build). The Android launcher icon redrawn
    with the BeSwarm logo; no code. On conflict keep the fork's file.
12. `src/Vehicle/MultiVehicleManager.cc` (+48 −2, vehicle). Owns `FleetMessageModel` (`fleetMessages`) and
    `FleetDuplicateIdDetector` (`duplicateDetector`), keeps the set of muted vehicle ids, creates `FleetRtlLayers` in
    `init()`, and shows the display name in the duplicate system id message.
13. `src/FlightMap/MapItems/VehicleMapItem.qml` (+47 −1, views). Paints the vehicle icon in its fleet color
    (`BeSwarmFleetSettings.vehicleColor`) over an outline, at full opacity; without a fleet color, a vehicle other
    than the active one keeps upstream's half opacity.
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
- QML: `mainWindow.fleetController`, `fleetConfirmOverlay`, `fleetTargetIds`, `fleetRestrictToTargets`,
  `fleetTargetEmpty`, `fleetTargetWord`, `fleetLinkLostAtMs` and the `show*` functions of row 1 in section 3; the
  `fleetPanel` rectangle of `FlyViewOccluders.qml`.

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
  in `BESWARM_DOCS_SHOTS_DIR`; it skips itself without that variable and on systems other than Windows.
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
`git log --oneline 6eb58f084..master | grep '(branding)'`; the plan behind them is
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
# The last filter drops every line that reads QGroundControl.appName: read those by eye when they also spell the name
# JSON settings text
git diff 6eb58f084 upstream/master -- 'src/*.json' | grep -nE '^\+.*"(shortDesc|longDesc|label)".*(QGroundControl|QGC)'
# Branding assets the merge changed: each must be the fork's file, or a new upstream asset that needs a BeSwarm version
git diff --name-status master -- 'resources/QGCLogo*.svg' resources/icons deploy/windows deploy/linux \
    deploy/macos deploy/ios android/res
```

Then run the app built in section 8: the window title says "BeSwarm Vehicle GS" and the toolbar shows the BeSwarm
logo.

## 8. Verification after a merge

Build on Windows, then run the branding checks of section 7 ("Checks after a merge"), whose last step runs the built
app, then the tests, before committing the merge (section 2, step 5). The Linux build is made from a commit, so it runs
on the merge commit; run everything again on the final commit. Build and packaging details:
`docs/superpowers/guides/windows-build-e-migracao.md` (Visual Studio 2022 Build Tools, Qt 6.12.0 `msvc2022_64`,
GStreamer, CMake and Ninja), `deploy/beswarm/README.md`, the `just` recipes in `tools/README.md` and the CMake presets
in `cmake/README.md`.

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

### UI tests

Under ctest the UI tests use the offscreen platform and the software Quick backend. On Windows, Qt's debug build
stopped them there on the assertion `value < maximalPlusOne` (`qnumeric.h`) until `ff42af5ff` kept the scroll
indicators of empty lists finite; `TopLevelViewsTest` now passes under ctest and runs in the full suite below. At
`2dfa2e06e`, `ctest -R 'UITest|TopLevelViewsTest' -j 3` passes 36 of its 45 runs, after `26bff8824` (NaN in the
proximity radar), `79e919347` (fleet windows placed past the main window) and `2dfa2e06e` (three warnings of offscreen
runs). The other nine:

- `PlanPanelUITest` timed out at 540 s; it passes in about 690 s with one other test beside it.
- `PX4VehicleConfigUITest`, `PX4SensorsCalibrationUITest` and `APMSensorsCalibrationUITest` failed under that load;
  each one has passed in another run. Alone, `APMSensorsCalibrationUITest` once failed on a parameter write that ran
  out of tries (unit tests wait 50 ms per try).
- `FleetViewUITest` (the proximity banner covers the Flight status summary in the 1280 px window, by 23 px),
  `FlyViewFleetPanelUITest` (a mute button never settles in `fleetVehicleList`), `FlyViewGeoUITest` (the loiter radius
  edit and the overlapping marker picker), `FlyViewOccluderUITest` (the QtLocation map recentres) and
  `Viewer3DUITest` (a zoom gesture) fail offscreen for causes not yet known. On Linux CMake gives the map and 3D tests an
  RHI OpenGL backend; here D3D11 and the null RHI backend did not change `Viewer3DUITest`, and the Windows font
  folder (`QT_QPA_FONTDIR`) did not change the two fleet tests.

So run the UI tests on screen as before, one at a time, with the display awake (a sleeping display makes them time out
waiting for the first connection). The fleet UI tests are `FleetMissionUITest`, `FleetMultiVehicleUITest`,
`FleetSbcColorsUITest`, `FleetToolsUITest`, `FleetViewUITest` and `FlyViewFleetPanelUITest`; also run the upstream UI
tests of the views the merge touched.

Run on screen, one at a time, on this team's machine, four of those nine pass: `FlyViewOccluderUITest`,
`FleetViewUITest`, `FlyViewFleetPanelUITest` and `APMSensorsCalibrationUITest`. The other five fail there too:

- `Viewer3DUITest` on the same zoom gesture, and `FlyViewGeoUITest` on the same loiter radius edit.
- `FlyViewGeoUITest` (`_testResizeKeepsSharedZoom`) and `PlanPanelUITest` (`_testPanelHeightSelectsLayout`) on the
  warning "QWindowsWindow::setGeometry: Unable to set geometry", when they make the main window smaller than Windows
  allows on that monitor.
- `PlanPanelUITest` also on a binding loop of `zoomLevel` in the `FlyViewMap` of `FlyView.qml`, and
  `PX4VehicleConfigUITest` on "Pending resource cleanup queue not empty, but no RCI or window to clean it up!".
- `PX4SensorsCalibrationUITest` on calibration sides that never go in progress, and on Qt Quick warnings about that
  cleanup queue and about updates scheduled off the GUI thread.

```powershell
$env:QSG_RHI_PREFER_SOFTWARE_RENDERER = '1'
$uiArgs = '--unittest:FleetViewUITest', '--onscreen', '--allow-multiple', '--unittest-output', "$env:TEMP\ui.xml"
$p = Start-Process -Wait -PassThru -NoNewWindow -FilePath build\Windows-debug\Debug\QGroundControl.exe `
    -ArgumentList $uiArgs
$p.ExitCode   # 0 passed, -N means N failures; the cases are in $env:TEMP\ui-FleetViewUITest.xml
```

`Start-Process` keeps PowerShell 5.1 from turning the "QML debugging is enabled" line on stderr into an error.

### Full suite and the known failures

The GStreamer tests need the environment that Windows CI gives them: the plugins staged in
`build\Windows-debug\test-gstreamer-plugins`, the plugin scanner, and the SDK's `bin` and `lib\libproxy` on the
`PATH`. Without it `giolibproxy.dll` does not load, and the RTSP tests fail on that warning. In the shell of "Build on
Windows", from the repository root, `verify_executable.py` writes that environment to two files, which the next lines
load:

```powershell
$env:GITHUB_ENV = "$env:TEMP\qgc-gst-env.txt"; $env:GITHUB_PATH = "$env:TEMP\qgc-gst-path.txt"
Remove-Item $env:GITHUB_ENV, $env:GITHUB_PATH -ErrorAction SilentlyContinue
tools\.venv\Scripts\python.exe tools\ci\packaging\verify_executable.py --build-dir build\Windows-debug `
    --export-gstreamer-env
Get-Content $env:GITHUB_ENV |
    ForEach-Object { $gstName, $gstValue = $_ -split '=', 2; Set-Item "Env:$gstName" $gstValue }
Get-Content $env:GITHUB_PATH | ForEach-Object { $env:Path = "$_;$env:Path" }
Remove-Item Env:GITHUB_ENV, Env:GITHUB_PATH
$env:QSG_RHI_PREFER_SOFTWARE_RENDERER = '1'
ctest --test-dir build\Windows-debug -C Debug -L 'Unit|Integration' -LE 'Flaky|Network' `
    -E 'UITest' -j 4
```

On this team's Windows machine, this run (the UI tests excluded, except `TopLevelViewsTest`) passes all 505 tests at
`9e7a026b2` in 14 minutes, `TopLevelViewsTest` in 121 s of its 360 s and `JsonResourceAuditTest` in 166 s of its
300 s; ctest lists `GStreamer.test_windows_installer_guard` under "did not run", since it skips itself. So any failure
is the merge's until proven otherwise. Keep the computer awake meanwhile: a run during which it slept failed
`ParameterManagerTest`, `RallyPointTest`, `UdpForwarderTest` and `VehicleAudioMuteTest` on their clocks. Before the Windows fixes of `3c8b50099` to `7584bab67` (the section "Windows fixes of upstream
code and tests" of [platform-and-build.md](merge-guide/platform-and-build.md), and
`test/Vehicle/ComponentInformation/ComponentInformationCacheTest.cc` in [vehicle.md](merge-guide/vehicle.md)), 25
tests failed here; a merge that brings one of them back failing has lost a fix. This was measured with `-j 4`; with
`-j 8`, `ParameterManagerTest.1` used to fail under the load.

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
- **Commit references.** A change names its own commit by its subject in the **Commits** line and the index row, since a
  commit cannot cite its own hash; a later docs update may swap in the hash. Fork commits that the guides cite are
  integrated by fast-forward, never squashed or rebased once published, so the hashes stay valid.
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
  UI tests, on Windows (it skips itself on other systems), with `BESWARM_DOCS_SHOTS_DIR` set to the output folder.

## 10. File index

One row per fork file, as `git diff --name-status 6eb58f084 master` lists them: the path, whether the fork added the
file or modified an upstream one, the area file that holds its entry, and the fork's commits on it, oldest first
(`git log --reverse --format=%h 6eb58f084..master -- <path>`). Hashes have 9 characters, or 16 where the spell checker
(`typos`) reads letters of the 9-character form as a misspelled word. A commit that changes the guides cannot cite
its own hash, so it names itself by its subject in the rows of the files it changed, and a later docs update swaps in
the hash (section 9). Section 9's coverage check confirms that every fork file has a row here.

| Path | Status | Area | Commits |
| --- | --- | --- | --- |
| `.typos.toml` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `08a30491b`, `2ac1a66f6` |
| `AGENTS.md` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `fd1755972` |
| `android/res/drawable-hdpi/icon.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/drawable-ldpi/icon.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/drawable-mdpi/icon.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/drawable-xhdpi/icon.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/drawable-xxhdpi/icon.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/drawable-xxxhdpi/icon.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/drawable/ic_launcher_foreground.xml` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/mipmap-hdpi/ic_launcher.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/mipmap-ldpi/ic_launcher.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/mipmap-mdpi/ic_launcher.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/mipmap-xhdpi/ic_launcher.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/mipmap-xxhdpi/ic_launcher.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/mipmap-xxxhdpi/ic_launcher.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `android/res/values/ic_launcher_colors.xml` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `cmake/CustomOptions.cmake` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `506def6a2` |
| `cmake/Helpers.cmake` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `500155cb4` |
| `cmake/QGCTest.cmake` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `8fd2df775` |
| `cmake/platform/Windows.cmake` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `506def6a2` |
| `cmake/tests/CMakeLists.txt` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `06feb8bfc` |
| `cmake/tests/fixtures/ModuleContracts/CMakeLists.txt` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `06feb8bfc` |
| `deploy/beswarm/README.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `90b532d7f` |
| `deploy/beswarm/build-appimage.sh` | added | [platform-and-build](merge-guide/platform-and-build.md) | `90b532d7f` |
| `deploy/beswarm/dist-linux.ps1` | added | [platform-and-build](merge-guide/platform-and-build.md) | `90b532d7f`, `88e5d9b65` |
| `deploy/beswarm/dist-windows.ps1` | added | [platform-and-build](merge-guide/platform-and-build.md) | `2c9c53e2c`, `88e5d9b65` |
| `deploy/beswarm/sbc/README.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `a1ea245c4`, `02ac8e616` |
| `deploy/beswarm/sbc/beswarm_sbc_logs.py` | added | [platform-and-build](merge-guide/platform-and-build.md) | `02ac8e616` |
| `deploy/beswarm/sbc/beswarm_sbc_status.py` | added | [platform-and-build](merge-guide/platform-and-build.md) | `02ac8e616` |
| `deploy/beswarm/sbc/install-logs-service.sh` | added | [platform-and-build](merge-guide/platform-and-build.md) | `02ac8e616` |
| `deploy/beswarm/sbc/install-status-service.sh` | added | [platform-and-build](merge-guide/platform-and-build.md) | `02ac8e616` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon29x29.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon29x29@2x.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon40x40@2x.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon40x40~ipad.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon60x60@2x.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon76x76@2x~ipad.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon76x76~ipad.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-1024.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-120.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-167.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-180.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-20.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-40.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-41.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-60.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-87.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/linux/QGroundControl.svg` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/linux/QGroundControl_256.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/macos/qgroundcontrol.icns` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `deploy/windows/WindowsQGC.ico` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `11ceb243f` |
| `deploy/windows/installheader.bmp` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `docs/beswarm/MERGE-GUIDE.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `fd1755972`, `66d9ffdb5`, `f187e9e36`, `122505dc4`, `60a2ec94c`, `bd9fb93bd`, `2ac1a66f6`, `01f5c8baf`, `3c8b50099`, `2723fb5e0`, `500155cb4`, `e26b67b1b`, `06feb8bfc`, `1f528e8ec`, `7584bab67`, `df537a830`, `ff42af5ff`, `7e76ccde3`, `8fd2df775`, `7103b503d`, `26bff8824`, `79e919347`, `2dfa2e06e`, `9e7a026b2`, `b03d034a2` and the QPainterPath commit `test(QmlUITests): ignore the QPainterPath NaN warning on screen too` |
| `docs/beswarm/guia-do-desenvolvedor.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `e649b1550`, `f187e9e36`, `bd9fb93bd`, `2ac1a66f6`, `01f5c8baf`, `7103b503d`, `b03d034a2` |
| `docs/beswarm/imagens/01-menu-principal.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/02-painel-solo.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/03-mapa-cores.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/04-painel-opcoes.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/05-painel-grupos.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/06-painel-sbc.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/07-painel-motivos-armar.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/08-fleet-goNoGo.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/09-fleet-messages.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/10-painel-mavsysid-repetido.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/11-fleet-parameters.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/12-parametros-comparar.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `122505dc4`, `01f5c8baf` |
| `docs/beswarm/imagens/13-parametros-definir-em-todos.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/14-fleet-parameterProfiles.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/15-config-beswarm-fleet.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/16-config-beswarm-fleet-proximidade.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/17-config-fly-view.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/18-fleet-fleetSettings.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/19-fleet-restartAll.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/20-fleet-fleetMission.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/21-plan-fleet-mission.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/22-plan-bloqueio.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/23-fleet-fenceRally.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/24-plan-fence-rally.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/25-painel-confirmacao.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/26-painel-voando-cards.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/27-painel-voando-tabela.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/28-painel-720p.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/29-painel-modo-para-todos.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/30-fleet-flightStatus.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/31-proximidade.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/32-fim-de-voo.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/33-fleet-flightSummary-tabela.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/34-fleet-flightSummary-linha-do-tempo.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/35-fleet-operatorLog.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `01f5c8baf` |
| `docs/beswarm/imagens/36-fleet-fleetLogs.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `346a41b8e`, `122505dc4`, `01f5c8baf` |
| `docs/beswarm/merge-guide/planning-and-tools.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `262a9b99c`, `f187e9e36`, `122505dc4`, `60a2ec94c`, `2ac1a66f6`, `ff42af5ff`, `7103b503d` |
| `docs/beswarm/merge-guide/platform-and-build.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `85d0585b3`, `66d9ffdb5`, `f187e9e36`, `122505dc4`, `2ac1a66f6`, `01f5c8baf`, `3c8b50099`, `2723fb5e0`, `500155cb4`, `e26b67b1b`, `06feb8bfc`, `1f528e8ec`, `7584bab67`, `df537a830`, `ff42af5ff`, `8fd2df775`, `7103b503d`, `9e7a026b2`, `b03d034a2` and the QPainterPath commit `test(QmlUITests): ignore the QPainterPath NaN warning on screen too` |
| `docs/beswarm/merge-guide/vehicle.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `c5abdf217`, `f187e9e36`, `2ac1a66f6`, `e26b67b1b`, `df537a830` |
| `docs/beswarm/merge-guide/views.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `a7c4f82ed`, `66d9ffdb5`, `f187e9e36`, `122505dc4`, `60a2ec94c`, `bd9fb93bd`, `2ac1a66f6`, `01f5c8baf`, `df537a830`, `7e76ccde3`, `7103b503d`, `26bff8824`, `79e919347`, `2dfa2e06e`, `b03d034a2` and the QPainterPath commit `test(QmlUITests): ignore the QPainterPath NaN warning on screen too` |
| `docs/superpowers/guides/windows-build-e-migracao.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `db1bed872` |
| `docs/superpowers/plans/2026-11-09-beswarm-branding.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `d134eab1d` |
| `docs/superpowers/plans/2026-11-09-windows-rebuild.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `db1bed872` |
| `docs/superpowers/plans/2026-11-20-beswarm-linux-e-painel-frota.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `f68b35c7a`, `08a30491b` |
| `docs/superpowers/plans/2026-11-23-beswarm-acoes-da-frota.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `1f1dbe32ad100df2` |
| `docs/superpowers/plans/2026-11-30-beswarm-frota-multiveiculo.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `760fc134a`, `e306d9a7d`, `2e8a8251b`, `9a68e32f1` |
| `docs/superpowers/plans/2026-12-01-beswarm-tela-fleet.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `27540e32e`, `1916cb20e`, `5f9673161` |
| `docs/superpowers/plans/2026-12-02-beswarm-cores-no-mapa.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `0cbe3d155` |
| `docs/superpowers/plans/2026-12-02-beswarm-documentacao.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `cecbe0f7a`, `66d9ffdb5` |
| `docs/superpowers/specs/2026-11-09-windows-rebuild-design.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `db1bed872` |
| `docs/superpowers/specs/2026-12-01-beswarm-tela-fleet-design.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `27540e32e`, `1916cb20e`, `5f9673161` |
| `docs/superpowers/specs/2026-12-02-beswarm-cores-no-mapa-design.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `0cbe3d155` |
| `docs/superpowers/specs/2026-12-02-beswarm-documentacao-design.md` | added | [platform-and-build](merge-guide/platform-and-build.md) | `cecbe0f7a` |
| `resources/QGCLogoArrow.svg` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `11ceb243f` |
| `resources/QGCLogoBlack.svg` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `11ceb243f` |
| `resources/QGCLogoFull.svg` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `11ceb243f` |
| `resources/QGCLogoWhite.svg` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `11ceb243f` |
| `resources/icons/BESWARM.png` | added | [platform-and-build](merge-guide/platform-and-build.md) | `11ceb243f` |
| `resources/icons/android_512x512.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `resources/icons/android_dev_512x512.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3189e38ab` |
| `resources/icons/qgroundcontrol.ico` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `11ceb243f` |
| `resources/icons/qgroundcontrol.png` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `11ceb243f` |
| `src/AnalyzeView/OnboardLogs/CMakeLists.txt` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `f8a08338d` |
| `src/AnalyzeView/OnboardLogs/FleetLogDownloader.cc` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `d48e69f67`, `b351b5088` |
| `src/AnalyzeView/OnboardLogs/FleetLogDownloader.h` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `d48e69f67`, `b351b5088` |
| `src/AnalyzeView/OnboardLogs/OnboardLogController.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `b351b5088` |
| `src/AnalyzeView/OnboardLogs/OnboardLogController.h` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `b351b5088` |
| `src/AnalyzeView/VideoRecordings/VideoRecordingsPage.qml` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `45a054b06` |
| `src/AppSettings/CMakeLists.txt` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `54ddaa4bc` |
| `src/AppSettings/FleetSettingsPage.qml` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `54ddaa4bc`, `38f07ae4e`, `eab26d5b8`, `0ce6fa090`, `4bc11b9b3`, `00f63bcd0`, `069af61f2` |
| `src/AppSettings/HelpSettings.qml` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `45a054b06` |
| `src/AppSettings/pages/FlyView.SettingsUI.json` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `f1af36671`, `83120084e` |
| `src/AppSettings/pages/SettingsPages.json` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `54ddaa4bc` |
| `src/AutoPilotPlugins/Common/ESP8266Component.qml` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `45a054b06` |
| `src/CMakeLists.txt` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `921689031` |
| `src/Comms/LinkInterface.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `fb938f343` |
| `src/Comms/MAVLinkProtocol.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `d48e69f67`, `b351b5088` |
| `src/Comms/MAVLinkProtocol.h` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `d48e69f67`, `b351b5088` |
| `src/Comms/MockLink/MockConfiguration.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `6caa218c1` |
| `src/Comms/MockLink/MockConfiguration.h` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `6caa218c1` |
| `src/Comms/MockLink/MockLink.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `82f2c2b60`, `835dcee0f`, `6caa218c1`, `3fa5c0fd0` |
| `src/Comms/MockLink/MockLink.h` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `835dcee0f`, `6caa218c1` |
| `src/FactSystem/ParameterManager.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `fb938f343` |
| `src/FirmwarePlugin/APM/APMFirmwarePlugin.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `82f2c2b60` |
| `src/FirmwarePlugin/APM/APMFirmwarePlugin.h` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `82f2c2b60` |
| `src/FirmwarePlugin/FirmwarePlugin.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `c99b3e530` |
| `src/FirmwarePlugin/FirmwarePlugin.h` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `c99b3e530` |
| `src/FirmwarePlugin/PX4/PX4FirmwarePlugin.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `fb938f343` |
| `src/FleetView/CMakeLists.txt` | added | [views](merge-guide/views.md) | `921689031`, `579b2e170` |
| `src/FleetView/FleetFlightStatusPage.qml` | added | [views](merge-guide/views.md) | `579b2e170`, `7a6c1669b`, `59c59809c` |
| `src/FleetView/FleetFlightSummaryPage.qml` | added | [views](merge-guide/views.md) | `579b2e170`, `292d33f26` |
| `src/FleetView/FleetSummaryTimeline.qml` | added | [views](merge-guide/views.md) | `579b2e170`, `c81f288d7` |
| `src/FleetView/FleetView.qml` | added | [views](merge-guide/views.md) | `921689031`, `9722aef81`, `579b2e170` |
| `src/FlightMap/MapItems/VehicleMapItem.qml` | modified | [views](merge-guide/views.md) | `54ddaa4bc`, `f45cbf396` |
| `src/FlightMap/Widgets/QGCCompassWidget.qml` | modified | [views](merge-guide/views.md) | `aa91f6e0f` |
| `src/FlyView/CMakeLists.txt` | modified | [views](merge-guide/views.md) | `7a11df075`, `6a7b8d70c`, `cddd6f0ae`, `215fe860c`, `54ddaa4bc`, `0feb070c1`, `338560c05`, `c0f88575f`, `ff2dc0014`, `0ce6fa090`, `579b2e170` |
| `src/FlyView/FleetArmReasonPopup.qml` | added | [views](merge-guide/views.md) | `cddd6f0ae` |
| `src/FlyView/FleetConfirmOverlay.qml` | added | [views](merge-guide/views.md) | `6a7b8d70c`, `cddd6f0ae`, `cdf1b5adb`, `ff2dc0014`, `579b2e170`, `7bd7b02e5`, `86a444f84`, `c37ab5bdc` |
| `src/FlyView/FleetFlightEndedNotice.qml` | added | [views](merge-guide/views.md) | `579b2e170`, `a5d18eaa2`, `610e15823` |
| `src/FlyView/FleetGoNoGoWindow.qml` | added | [views](merge-guide/views.md) | `0feb070c1`, `0175853ff`, `79e919347` |
| `src/FlyView/FleetGroupsDialog.qml` | added | [views](merge-guide/views.md) | `338560c05` |
| `src/FlyView/FleetLogsWindow.qml` | added | [views](merge-guide/views.md) | `c0f88575f`, `122505dc4`, `60a2ec94c`, `79e919347` |
| `src/FlyView/FleetMessagesWindow.qml` | added | [views](merge-guide/views.md) | `215fe860c`, `79e919347` |
| `src/FlyView/FleetOperatorLogWindow.qml` | added | [views](merge-guide/views.md) | `c0f88575f`, `79e919347` |
| `src/FlyView/FleetProximityBanner.qml` | added | [views](merge-guide/views.md) | `0ce6fa090`, `bf73f4825` |
| `src/FlyView/FleetSbcPopup.qml` | added | [views](merge-guide/views.md) | `54ddaa4bc` |
| `src/FlyView/FleetTelemetryTable.qml` | added | [views](merge-guide/views.md) | `ff2dc0014`, `7bd7b02e5`, `72914f619`, `bdc441885`, `8dc471cd9`, `d47505760`, `292d33f26`, `34231b3dc` |
| `src/FlyView/FlyViewFleetPanel.qml` | added | [views](merge-guide/views.md) | `7a11df075`, `f1af36671`, `ae05a5dea`, `83120084e`, `cddd6f0ae`, `91cb5e336`, `54ddaa4bc`, `0feb070c1`, `338560c05`, `8c9ef16a6`, `e15e056d8`, `71d94241a`, `9722aef81`, `ff2dc0014`, `579b2e170`, `7a6c1669b`, `bdc441885`, `59c59809c` |
| `src/FlyView/FlyViewGeoMap.qml` | modified | [views](merge-guide/views.md) | `0ce6fa090` |
| `src/FlyView/FlyViewMap.qml` | modified | [views](merge-guide/views.md) | `69d03e8fe` |
| `src/FlyView/FlyViewOccluders.qml` | modified | [views](merge-guide/views.md) | `7a11df075` |
| `src/FlyView/FlyViewWidgetLayer.qml` | modified | [views](merge-guide/views.md) | `7a11df075`, `ae05a5dea`, `83120084e`, `84141be4a`, `54ddaa4bc`, `9722aef81`, `bdc441885`, `bd9fb93bd` |
| `src/FlyView/PreFlightSoundCheck.qml` | modified | [views](merge-guide/views.md) | `45a054b06` |
| `src/FlyView/ProximityRadarVideoView.qml` | modified | [views](merge-guide/views.md) | `26bff8824` |
| `src/GPS/Qml/GPSReceiverSettings.qml` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `45a054b06` |
| `src/GPS/Receiver/GPSReceiverMessages.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `fb938f343` |
| `src/MainWindow/MainWindow.qml` | modified | [views](merge-guide/views.md) | `215fe860c`, `8edd374b5`, `0feb070c1`, `c0f88575f`, `9722aef81`, `0ce6fa090`, `579b2e170`, `aece924c9`, `8dc471cd9`, `3f2a50341`, `bf73f4825` |
| `src/MissionManager/CMakeLists.txt` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `921689031` |
| `src/MissionManager/CorridorScanComplexItem.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `fb938f343` |
| `src/MissionManager/FleetGeoController.cc` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `4e6b4bc13`, `d48e69f67`, `cae1b8c07`, `b4a0d1b10` |
| `src/MissionManager/FleetGeoController.h` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `4e6b4bc13`, `cae1b8c07`, `b4a0d1b10` |
| `src/MissionManager/FleetMissionController.cc` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `921689031`, `538b1fd80`, `dc19a45b0`, `4c4bc69d9`, `8de0f2cbc` |
| `src/MissionManager/FleetMissionController.h` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `921689031`, `538b1fd80`, `4c4bc69d9`, `8de0f2cbc` |
| `src/MissionManager/LandingComplexItem.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `fb938f343` |
| `src/MissionManager/MissionController.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `fb938f343` |
| `src/MissionManager/StructureScanComplexItem.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `fb938f343` |
| `src/MissionManager/SurveyComplexItem.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `fb938f343` |
| `src/PlanView/CMakeLists.txt` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `f86c0ac92`, `71f8b47b3` |
| `src/PlanView/FleetGeoPanel.qml` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `f86c0ac92`, `b4a0d1b10` |
| `src/PlanView/FleetMissionPanel.qml` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `71f8b47b3`, `4bc11b9b3`, `8de0f2cbc`, `292d33f26` |
| `src/PlanView/FleetMissionProfileChart.qml` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `71f8b47b3`, `0d8095234` |
| `src/PlanView/PlanView.qml` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `f86c0ac92`, `9722aef81`, `71f8b47b3` |
| `src/QGCApplication.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `506def6a2` |
| `src/QmlControls/CMakeLists.txt` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `c99b3e530`, `bb03a13c7`, `d825993a9`, `22940799c` |
| `src/QmlControls/FleetParameterCompare.qml` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `bb03a13c7`, `22940799c`, `0175853ff`, `122505dc4`, `60a2ec94c` |
| `src/QmlControls/FleetParameterCompareModel.cc` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `c99b3e530`, `0d0dbc4cd`, `d825993a9`, `c3e1f9460`, `0175853ff` |
| `src/QmlControls/FleetParameterCompareModel.h` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `c99b3e530`, `0d0dbc4cd`, `d825993a9`, `c3e1f9460`, `0175853ff` |
| `src/QmlControls/FleetParameterController.cc` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `c99b3e530`, `eff0a268e`, `c3e1f9460`, `d48e69f67` |
| `src/QmlControls/FleetParameterController.h` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `c99b3e530`, `eff0a268e`, `c3e1f9460`, `d48e69f67` |
| `src/QmlControls/FleetParameterProfiles.cc` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `c3e1f9460`, `d48e69f67`, `0175853ff` |
| `src/QmlControls/FleetParameterProfiles.h` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `d825993a9`, `c3e1f9460`, `0175853ff` |
| `src/QmlControls/FleetProfileApplyDialog.qml` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `22940799c`, `0175853ff` |
| `src/QmlControls/FleetProfilesDialog.qml` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `22940799c` |
| `src/QmlControls/FleetSetOnAllDialog.qml` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `bb03a13c7` |
| `src/QmlControls/ParameterEditor.qml` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `bb03a13c7`, `6f665d56b`, `54c1b80ce`, `22940799c` |
| `src/QmlControls/ParameterEditorController.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `fb938f343` |
| `src/QmlControls/ParameterEditorDialog.qml` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `bb03a13c7` |
| `src/QmlControls/QGCFlickableScrollIndicator.qml` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `ff42af5ff` |
| `src/QmlControls/QGroundControlQmlGlobal.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `506def6a2` |
| `src/Settings/FlyView.SettingsGroup.json` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `98716ff22`, `b21825a10` |
| `src/Settings/FlyViewSettings.cc` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `98716ff22`, `b21825a10` |
| `src/Settings/FlyViewSettings.h` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `98716ff22`, `b21825a10` |
| `src/Settings/Mavlink.SettingsGroup.json` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `45a054b06` |
| `src/Settings/RTK.SettingsGroup.json` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `45a054b06` |
| `src/Settings/Video.SettingsGroup.json` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `45a054b06` |
| `src/Toolbar/CMakeLists.txt` | modified | [views](merge-guide/views.md) | `8edd374b5` |
| `src/Toolbar/MainStatusIndicator.qml` | modified | [views](merge-guide/views.md) | `215fe860c` |
| `src/Toolbar/RestartAllDialog.qml` | added | [views](merge-guide/views.md) | `8edd374b5` |
| `src/Toolbar/SelectViewDropdown.qml` | modified | [views](merge-guide/views.md) | `8edd374b5`, `c0f88575f`, `9722aef81` |
| `src/Utilities/Compression/QGClibarchive.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `2723fb5e0` |
| `src/Utilities/FileSystem/QGCFileHelper.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3c8b50099` |
| `src/Utilities/Platform/Platform.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `506def6a2` |
| `src/Utilities/QGCVersionCheck.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `fb938f343` |
| `src/Vehicle/BeSwarmFleetSettings.cc` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `6caa218c1`, `d48e69f67`, `b351b5088`, `71d94241a`, `eab26d5b8`, `921689031`, `3f22ce359`, `069af61f2` |
| `src/Vehicle/BeSwarmFleetSettings.h` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `6caa218c1`, `38f07ae4e`, `71d94241a`, `eab26d5b8`, `921689031`, `3f22ce359`, `069af61f2` |
| `src/Vehicle/CMakeLists.txt` | modified | [vehicle](merge-guide/vehicle.md) | `98716ff22`, `c99b3e530`, `d825993a9`, `921689031` |
| `src/Vehicle/FleetCommandController.cc` | added | [vehicle](merge-guide/vehicle.md) | `98716ff22`, `b164b01ee`, `b21825a10`, `f70d0589d`, `1957b178d`, `41f6be4bc`, `e4470ffd4`, `d8afb7ba78db041d`, `c99b3e530`, `82f2c2b60`, `d825993a9`, `12c286e54`, `d48e69f67`, `e15e056d8`, `921689031`, `3f22ce359`, `db273cc27`, `804c44f8f`, `86a444f84`, `c37ab5bdc` |
| `src/Vehicle/FleetCommandController.h` | added | [vehicle](merge-guide/vehicle.md) | `98716ff22`, `b164b01ee`, `b21825a10`, `f70d0589d`, `1957b178d`, `d8afb7ba78db041d`, `c99b3e530`, `82f2c2b60`, `d825993a9`, `12c286e54`, `d48e69f67`, `e15e056d8`, `921689031`, `3f22ce359`, `db273cc27`, `86a444f84`, `c37ab5bdc` |
| `src/Vehicle/FleetDuplicateIdDetector.cc` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `6caa218c1`, `b0344d915`, `cae1b8c07` |
| `src/Vehicle/FleetDuplicateIdDetector.h` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `6caa218c1`, `b0344d915`, `cae1b8c07` |
| `src/Vehicle/FleetFlightLog.cc` | added | [vehicle](merge-guide/vehicle.md) | `921689031`, `db273cc27`, `30e49ebc7`, `c70bf2254`, `069af61f2` |
| `src/Vehicle/FleetFlightLog.h` | added | [vehicle](merge-guide/vehicle.md) | `921689031`, `db273cc27`, `30e49ebc7`, `c70bf2254`, `069af61f2` |
| `src/Vehicle/FleetFlightRecorder.cc` | added | [vehicle](merge-guide/vehicle.md) | `921689031`, `db273cc27`, `30e49ebc7`, `98dc7a8f0`, `c70bf2254`, `a5d18eaa2` |
| `src/Vehicle/FleetFlightRecorder.h` | added | [vehicle](merge-guide/vehicle.md) | `921689031`, `db273cc27`, `30e49ebc7`, `c70bf2254` |
| `src/Vehicle/FleetGoNoGoModel.cc` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `71e8e58a4`, `d48e69f67`, `0175853ff` |
| `src/Vehicle/FleetGoNoGoModel.h` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `71e8e58a4`, `0175853ff` |
| `src/Vehicle/FleetMessageFilterModel.cc` | added | [vehicle](merge-guide/vehicle.md) | `c99b3e530`, `34b07e108` |
| `src/Vehicle/FleetMessageFilterModel.h` | added | [vehicle](merge-guide/vehicle.md) | `c99b3e530` |
| `src/Vehicle/FleetMessageModel.cc` | added | [vehicle](merge-guide/vehicle.md) | `c99b3e530`, `34b07e108` |
| `src/Vehicle/FleetMessageModel.h` | added | [vehicle](merge-guide/vehicle.md) | `c99b3e530` |
| `src/Vehicle/FleetOperatorLog.cc` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `d48e69f67` |
| `src/Vehicle/FleetOperatorLog.h` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `d48e69f67` |
| `src/Vehicle/FleetProximityMonitor.cc` | added | [vehicle](merge-guide/vehicle.md) | `921689031`, `4beed2962c09364b`, `6a526b513` |
| `src/Vehicle/FleetProximityMonitor.h` | added | [vehicle](merge-guide/vehicle.md) | `921689031`, `4beed2962c09364b`, `6a526b513` |
| `src/Vehicle/FleetRestartController.cc` | added | [vehicle](merge-guide/vehicle.md) | `c99b3e530`, `8b871a5f7`, `d48e69f67`, `cae1b8c07` |
| `src/Vehicle/FleetRestartController.h` | added | [vehicle](merge-guide/vehicle.md) | `c99b3e530` |
| `src/Vehicle/FleetRtlLayers.cc` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `12c286e54`, `d48e69f67`, `71d94241a` |
| `src/Vehicle/FleetRtlLayers.h` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `12c286e54`, `d48e69f67`, `71d94241a` |
| `src/Vehicle/MultiVehicleManager.cc` | modified | [vehicle](merge-guide/vehicle.md) | `fb938f343`, `c99b3e530`, `eff8cbe6e`, `d825993a9`, `12c286e54` |
| `src/Vehicle/MultiVehicleManager.h` | modified | [vehicle](merge-guide/vehicle.md) | `c99b3e530`, `d825993a9`, `3fa5c0fd0` |
| `src/Vehicle/Vehicle.cc` | modified | [vehicle](merge-guide/vehicle.md) | `c99b3e530`, `eff8cbe6e`, `34b07e108`, `82f2c2b60`, `d825993a9`, `835dcee0f`, `a5daa07237079165` |
| `src/Vehicle/Vehicle.h` | modified | [vehicle](merge-guide/vehicle.md) | `c99b3e530`, `d825993a9`, `3fa5c0fd0` |
| `src/Vehicle/VehicleLinkManager.cc` | modified | [vehicle](merge-guide/vehicle.md) | `eff8cbe6e`, `6caa218c1` |
| `src/Vehicle/VehicleLinkManager.h` | modified | [vehicle](merge-guide/vehicle.md) | `6caa218c1` |
| `src/Vehicle/VehicleReadiness.h` | modified | [vehicle](merge-guide/vehicle.md) | `1957b178d` |
| `src/Vehicle/VehicleSbc.cc` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `835dcee0f`, `d48e69f67` |
| `src/Vehicle/VehicleSbc.h` | added | [vehicle](merge-guide/vehicle.md) | `d825993a9`, `835dcee0f` |
| `src/Vehicle/VehicleSetup/JoystickComponentButtons.qml` | modified | [vehicle](merge-guide/vehicle.md) | `45a054b06` |
| `src/Vehicle/VehicleSetup/VehicleConfigView.qml` | modified | [vehicle](merge-guide/vehicle.md) | `bb03a13c7` |
| `src/qgc_version.h.in` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `506def6a2` |
| `test/CMakeLists.txt` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `1f528e8ec`, `8fd2df775`, `9e7a026b2` |
| `test/Comms/Bluetooth/BluetoothWorkerTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `e26b67b1b` |
| `test/Comms/LinkManagerTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `e26b67b1b` |
| `test/FactSystem/ParameterManagerTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `e26b67b1b` |
| `test/GPS/Core/Protocols/GPSProtocolRuntimeTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `e26b67b1b` |
| `test/GPS/NTRIP/HTTP/NTRIPHttpSessionTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `e26b67b1b` |
| `test/MissionManager/CMakeLists.txt` | modified | [planning-and-tools](merge-guide/planning-and-tools.md) | `4e6b4bc13`, `538b1fd80` |
| `test/MissionManager/FleetGeoControllerTest.cc` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `4e6b4bc13`, `cae1b8c07`, `b4a0d1b10` |
| `test/MissionManager/FleetGeoControllerTest.h` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `4e6b4bc13`, `b4a0d1b10` |
| `test/MissionManager/FleetMissionControllerTest.cc` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `538b1fd80`, `dc19a45b0`, `4c4bc69d9`, `8de0f2cbc` |
| `test/MissionManager/FleetMissionControllerTest.h` | added | [planning-and-tools](merge-guide/planning-and-tools.md) | `538b1fd80`, `4c4bc69d9`, `8de0f2cbc` |
| `test/QmlControls/CMakeLists.txt` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `ff42af5ff` |
| `test/QmlControls/QGCFlickableScrollIndicatorTest.cc` | added | [platform-and-build](merge-guide/platform-and-build.md) | `ff42af5ff` |
| `test/QmlControls/QGCFlickableScrollIndicatorTest.h` | added | [platform-and-build](merge-guide/platform-and-build.md) | `ff42af5ff` |
| `test/QmlUITests/BeSwarmDocsTourUITest.cc` | added | [views](merge-guide/views.md) | `346a41b8e`, `f187e9e36`, `01f5c8baf` |
| `test/QmlUITests/BeSwarmDocsTourUITest.h` | added | [views](merge-guide/views.md) | `346a41b8e`, `f187e9e36`, `01f5c8baf` |
| `test/QmlUITests/CMakeLists.txt` | modified | [views](merge-guide/views.md) | `aac6eb3ac`, `3f0b8eaf0`, `05d285be3`, `2a0417e05`, `b2a874a44`, `955d13b87`, `346a41b8e` |
| `test/QmlUITests/FleetMissionUITest.cc` | added | [views](merge-guide/views.md) | `955d13b87`, `32e8bd2d4`, `292d33f26` |
| `test/QmlUITests/FleetMissionUITest.h` | added | [views](merge-guide/views.md) | `955d13b87`, `292d33f26` |
| `test/QmlUITests/FleetMultiVehicleUITest.cc` | added | [views](merge-guide/views.md) | `3f0b8eaf0`, `db01ebd96`, `122505dc4`, `60a2ec94c` |
| `test/QmlUITests/FleetMultiVehicleUITest.h` | added | [views](merge-guide/views.md) | `3f0b8eaf0`, `db01ebd96` |
| `test/QmlUITests/FleetSbcColorsUITest.cc` | added | [views](merge-guide/views.md) | `05d285be3`, `00f63bcd0`, `069af61f2`, `f45cbf396` |
| `test/QmlUITests/FleetSbcColorsUITest.h` | added | [views](merge-guide/views.md) | `05d285be3`, `069af61f2`, `f45cbf396` |
| `test/QmlUITests/FleetToolsUITest.cc` | added | [views](merge-guide/views.md) | `2a0417e05`, `eab26d5b8`, `b2a874a44`, `32e8bd2d4`, `122505dc4`, `60a2ec94c` |
| `test/QmlUITests/FleetToolsUITest.h` | added | [views](merge-guide/views.md) | `2a0417e05`, `b2a874a44` |
| `test/QmlUITests/FleetViewUITest.cc` | added | [views](merge-guide/views.md) | `b2a874a44`, `32e8bd2d4`, `292d33f26`, `59c59809c`, `bf73f4825`, `610e15823` |
| `test/QmlUITests/FleetViewUITest.h` | added | [views](merge-guide/views.md) | `b2a874a44`, `292d33f26`, `59c59809c`, `bf73f4825`, `610e15823` |
| `test/QmlUITests/FlyViewFleetPanelUITest.cc` | added | [views](merge-guide/views.md) | `aac6eb3ac`, `ae05a5dea`, `9f2bd7879`, `e4470ffd4`, `4b52cd37e`, `c2bbb77a2`, `62a4f418c`, `292d33f26`, `59c59809c`, `bd9fb93bd` |
| `test/QmlUITests/FlyViewFleetPanelUITest.h` | added | [views](merge-guide/views.md) | `aac6eb3ac`, `ae05a5dea`, `9f2bd7879`, `4b52cd37e`, `62a4f418c`, `292d33f26`, `59c59809c`, `bd9fb93bd` |
| `test/QmlUITests/QmlUITestBase.cc` | modified | [views](merge-guide/views.md) | `32e8bd2d4`, `2dfa2e06e` and the QPainterPath commit `test(QmlUITests): ignore the QPainterPath NaN warning on screen too` |
| `test/QmlUITests/QmlUITestBase.h` | modified | [views](merge-guide/views.md) | `32e8bd2d4` |
| `test/QmlUITests/TopLevelViewsTest.cc` | modified | [views](merge-guide/views.md) | `7e76ccde3` |
| `test/README.md` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `1f528e8ec`, `8fd2df775`, `9e7a026b2` |
| `test/Utilities/Compression/QGCCompressionTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `2723fb5e0`, `e26b67b1b` |
| `test/Utilities/Compression/QGCCompressionTest.h` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `2723fb5e0` |
| `test/Utilities/FileSystem/QGCFileHelperTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `3c8b50099` |
| `test/Utilities/Logging/LoggingQmlBindingTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `7584bab67` |
| `test/Utilities/Platform/PlatformTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `e26b67b1b` |
| `test/Vehicle/BeSwarmFleetSettingsTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `6caa218c1`, `b351b5088`, `eab26d5b8`, `3f22ce359`, `069af61f2` |
| `test/Vehicle/BeSwarmFleetSettingsTest.h` | added | [vehicle](merge-guide/vehicle.md) | `6caa218c1`, `3f22ce359`, `069af61f2` |
| `test/Vehicle/CMakeLists.txt` | modified | [vehicle](merge-guide/vehicle.md) | `b164b01ee`, `eff8cbe6e`, `34b07e108`, `82f2c2b60`, `eff0a268e`, `8b871a5f7`, `0d0dbc4cd`, `835dcee0f`, `6caa218c1`, `71e8e58a4`, `c3e1f9460`, `12c286e54`, `d48e69f67`, `3f22ce359`, `4beed2962c09364b`, `db273cc27` |
| `test/Vehicle/ComponentInformation/ComponentInformationCacheTest.cc` | modified | [vehicle](merge-guide/vehicle.md) | `e26b67b1b` |
| `test/Vehicle/FleetCommandControllerTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `b164b01ee`, `f70d0589d`, `1957b178d`, `41f6be4bc`, `e4470ffd4`, `d8afb7ba78db041d`, `82f2c2b60`, `12c286e54`, `e15e056d8`, `3f22ce359`, `db273cc27`, `804c44f8f`, `86a444f84`, `c37ab5bdc` |
| `test/Vehicle/FleetCommandControllerTest.h` | added | [vehicle](merge-guide/vehicle.md) | `b164b01ee`, `f70d0589d`, `1957b178d`, `41f6be4bc`, `d8afb7ba78db041d`, `82f2c2b60`, `12c286e54`, `e15e056d8`, `3f22ce359`, `db273cc27`, `804c44f8f`, `86a444f84`, `c37ab5bdc` |
| `test/Vehicle/FleetDuplicateIdDetectorTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `6caa218c1`, `b0344d915` |
| `test/Vehicle/FleetDuplicateIdDetectorTest.h` | added | [vehicle](merge-guide/vehicle.md) | `6caa218c1`, `b0344d915` |
| `test/Vehicle/FleetFlightLogTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `db273cc27`, `30e49ebc7`, `98dc7a8f0`, `c70bf2254`, `069af61f2` |
| `test/Vehicle/FleetFlightLogTest.h` | added | [vehicle](merge-guide/vehicle.md) | `db273cc27`, `30e49ebc7`, `98dc7a8f0`, `c70bf2254`, `069af61f2` |
| `test/Vehicle/FleetGoNoGoModelTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `71e8e58a4`, `0175853ff` |
| `test/Vehicle/FleetGoNoGoModelTest.h` | added | [vehicle](merge-guide/vehicle.md) | `71e8e58a4`, `0175853ff` |
| `test/Vehicle/FleetLogDownloaderTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `d48e69f67`, `b351b5088` |
| `test/Vehicle/FleetLogDownloaderTest.h` | added | [vehicle](merge-guide/vehicle.md) | `d48e69f67`, `b351b5088` |
| `test/Vehicle/FleetMessageModelTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `34b07e108` |
| `test/Vehicle/FleetMessageModelTest.h` | added | [vehicle](merge-guide/vehicle.md) | `34b07e108` |
| `test/Vehicle/FleetOperatorLogTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `d48e69f67`, `e15e056d8` |
| `test/Vehicle/FleetOperatorLogTest.h` | added | [vehicle](merge-guide/vehicle.md) | `d48e69f67`, `e15e056d8` |
| `test/Vehicle/FleetParameterCompareModelTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `0d0dbc4cd`, `0175853ff` |
| `test/Vehicle/FleetParameterCompareModelTest.h` | added | [vehicle](merge-guide/vehicle.md) | `0d0dbc4cd`, `0175853ff` |
| `test/Vehicle/FleetParameterControllerTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `eff0a268e` |
| `test/Vehicle/FleetParameterControllerTest.h` | added | [vehicle](merge-guide/vehicle.md) | `eff0a268e` |
| `test/Vehicle/FleetParameterProfilesTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `c3e1f9460`, `0175853ff` |
| `test/Vehicle/FleetParameterProfilesTest.h` | added | [vehicle](merge-guide/vehicle.md) | `c3e1f9460`, `0175853ff` |
| `test/Vehicle/FleetProximityMonitorTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `4beed2962c09364b` |
| `test/Vehicle/FleetProximityMonitorTest.h` | added | [vehicle](merge-guide/vehicle.md) | `4beed2962c09364b` |
| `test/Vehicle/FleetRestartControllerTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `8b871a5f7`, `cae1b8c07` |
| `test/Vehicle/FleetRestartControllerTest.h` | added | [vehicle](merge-guide/vehicle.md) | `8b871a5f7`, `cae1b8c07` |
| `test/Vehicle/FleetRtlLayersTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `12c286e54`, `71d94241a` |
| `test/Vehicle/FleetRtlLayersTest.h` | added | [vehicle](merge-guide/vehicle.md) | `12c286e54`, `71d94241a` |
| `test/Vehicle/FleetTestBase.cc` | added | [vehicle](merge-guide/vehicle.md) | `eff8cbe6e`, `835dcee0f`, `6caa218c1`, `b4a0d1b10`, `eab26d5b8` |
| `test/Vehicle/FleetTestBase.h` | added | [vehicle](merge-guide/vehicle.md) | `eff8cbe6e`, `835dcee0f`, `6caa218c1`, `eab26d5b8` |
| `test/Vehicle/VehicleAudioMuteTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `eff8cbe6e` |
| `test/Vehicle/VehicleAudioMuteTest.h` | added | [vehicle](merge-guide/vehicle.md) | `eff8cbe6e` |
| `test/Vehicle/VehiclePrearmReasonsTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `82f2c2b60` |
| `test/Vehicle/VehiclePrearmReasonsTest.h` | added | [vehicle](merge-guide/vehicle.md) | `82f2c2b60` |
| `test/Vehicle/VehicleSbcTest.cc` | added | [vehicle](merge-guide/vehicle.md) | `835dcee0f` |
| `test/Vehicle/VehicleSbcTest.h` | added | [vehicle](merge-guide/vehicle.md) | `835dcee0f` |
| `test/VideoManager/VideoManagerTest.cc` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `e26b67b1b` |
| `tools/tests/test_beswarm_sbc_logs.py` | added | [platform-and-build](merge-guide/platform-and-build.md) | `02ac8e616` |
| `tools/tests/test_beswarm_sbc_status.py` | added | [platform-and-build](merge-guide/platform-and-build.md) | `02ac8e616` |
| `translations/qgc_json_pt_PT.ts` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `23727fef2` |
| `translations/qgc_source_pt_PT.ts` | modified | [platform-and-build](merge-guide/platform-and-build.md) | `23727fef2` |
