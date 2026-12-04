# BeSwarm merge guide: platform and build

This file is part of the [BeSwarm upstream merge guide](../MERGE-GUIDE.md). It has one entry for each fork file whose
path matches none of the patterns of the other three areas ([vehicle.md](vehicle.md), [views.md](views.md) and
[planning-and-tools.md](planning-and-tools.md)): the build files, the application's display name, the fleet hooks in
upstream classes outside those folders, the branding images, the Portuguese catalogues, the packaging and onboard
computer (SBC) scripts, the repository's root files, the documentation and the Windows fixes of upstream code and tests.
That is 159 files: 90 upstream files the fork modified and 69 files it added. Similar files share one entry that names
each path (the icons, the screenshots, the plans and designs).

Each **Commits** line lists the fork's commits on the file newest first, as `git log --format='%h %s' 6eb58f084..master
-- <path>` prints them. A commit that changes the guides cannot cite its own hash, so it names itself by its subject in
the entries of the files it changed, and a later docs update swaps in the hash (section 9 of the main guide). One hash
is written with 16 characters, `1f1dbe32ad100df2`: the lint's spell checker (`typos`) reads letters inside its
9-character form as a misspelled word and ignores hex runs of 16 characters or more.

## Area summary

### Application identity

The user sees "BeSwarm Vehicle GS"; the executable, the settings, the data folders and the QML module URIs keep
"QGroundControl". One CMake cache variable carries the display name:

1. `QGC_APP_DISPLAY_NAME` in `cmake/CustomOptions.cmake`, next to upstream's `QGC_APP_NAME`.
2. `#define QGC_APP_DISPLAY_NAME` in `src/qgc_version.h.in`, which `cmake/modules/Git.cmake` configures into
   `${CMAKE_BINARY_DIR}/qgc_version.h`.
3. `QGCApplication`'s constructor calls `setApplicationDisplayName(QStringLiteral(QGC_APP_DISPLAY_NAME))`.
4. C++ messages use `QGuiApplication::applicationDisplayName()`; QML uses `QGroundControl.appName`, which
   `QGroundControlQmlGlobal::appName()` returns ([planning-and-tools.md](planning-and-tools.md)).
5. Two places use the name directly: `cmake/platform/Windows.cmake` reads the CMake variable `QGC_APP_DISPLAY_NAME`
   (the executable's version resource), and `src/Utilities/Platform/Platform.cc` uses the macro (two startup errors
   shown before the application object exists).

Section 7 of the main guide lists every place the brand lives and the checks to run after a merge; this file has the
entries of the C++ and QML messages outside the other areas, the two Portuguese catalogues and every image file. The
images keep upstream's file names, so no QML, CMake or resource list changes for them: on conflict keep the fork's
file.

### Fleet hooks in upstream classes

- `FirmwarePlugin` gains the virtuals `fleetFirmwareSupported()` (default false) and `fleetFirmwareName()` (default
  `firmwareTypeString()`). `APMFirmwarePlugin` overrides them: ArduPilot 4.7 or newer, and ArduCopter, ArduPlane,
  ArduRover or ArduSub by vehicle class. Their callers are `Vehicle::fleetFirmwareSupported()` and
  `Vehicle::firmwareLabel()` ([vehicle.md](vehicle.md)).
- `MAVLinkProtocol::flushCurrentLog()` lets `FleetLogDownloader` ([planning-and-tools.md](planning-and-tools.md)) copy
  the open telemetry log without stopping it.
- `MockLink` simulates the onboard computer (component 191, `MAV_COMP_ID_ONBOARD_COMPUTER`) that `VehicleSbc` follows,
  answers `MAV_CMD_RUN_PREARM_CHECKS`, and reports a test-only board uid from `MockConfiguration::boardUid()` so that
  two simulated boards can share a `MAV_SYSID`. The fleet tests reach these through `FleetTestBase`
  ([vehicle.md](vehicle.md)).
- `src/CMakeLists.txt` builds the `FleetView` folder and links `FleetViewModule`.

The tests of these hooks live in `test/Vehicle` and `test/QmlUITests`. The upstream tests that expect the rebranded
messages (`ParameterManagerTest`, `InitialConnectTest`, `HashCheckTest`, `MAVLinkV1TrafficTest`,
`GPSReceiverConnectionPolicyTest`) match parts of the text without the name, so they pass with either name.

### Windows fixes

Fixes of upstream code and tests that only Windows needs, found by running the full suite there, have a section of
their own near the end of this file. They are not fork features: each could go upstream, and the merge drops a fix once
upstream has its own.

### Outside the build

`deploy/beswarm/`, `tools/tests/test_beswarm_sbc_*.py`, `docs/beswarm/` and `docs/superpowers/` are not compiled and
no CMake list names them. They cannot conflict with upstream, but they depend on upstream names: the CMake presets
`Windows` and `Linux`, the install component `Runtime`, `CreateAppImage.cmake`, the command-line options
`--simple-boot-test` and `--allow-multiple`, the Qt version pinned in `.github/build-config.json` (6.12.0) and the
`load_script()` helper of `tools/tests/_helpers.py`. Each entry lists what it uses.

The SBC services in `deploy/beswarm/sbc/` are the other end of the protocol that `VehicleSbc` speaks; a change on one
side needs the same change on the other:

| Item | SBC side (`beswarm_sbc_status.py`, `beswarm_sbc_logs.py`) | Station side |
| --- | --- | --- |
| Identity | component 191 with the drone's `MAV_SYSID`, UDP to the station's port 14550 | `VehicleSbc`, fed by `Vehicle` for component 191 |
| Heartbeat | every 1 s; `system_status` ACTIVE (script running), STANDBY (stopped) or CRITICAL (failed) | SBC lost after 5 s (`VehicleSbc::kLostTimeoutMs`) |
| Status | `ONBOARD_COMPUTER_STATUS` every 2 s | temperature, load, RAM, disk, uptime |
| Identity text | `COMPONENT_INFORMATION_BASIC` every 10 s: `model_name` host name, `software_version`, `serial_number` | version, host name, serial |
| Commands | `MAV_CMD_USER_1`, `USER_2`, `USER_3` start, stop and restart the script's unit; `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN` with `param3 = 1` reboots | `VehicleSbc::startScript()`, `stopScript()`, `restartScript()`, `reboot()` |
| Logs | read-only HTTP on port 25000 | `BeSwarmFleetSettings` template `http://192.168.1.{100+sysid}:25000/`, `FleetLogDownloader` |

`MockLink` plays the SBC side in the C++ tests; `tools/tests/test_beswarm_sbc_status.py` and
`tools/tests/test_beswarm_sbc_logs.py` test the scripts themselves.

## Build system and application identity

### `cmake/CustomOptions.cmake`

- **Status:** modified upstream file
- **Commits:** `506def6a2` feat(branding): add BeSwarm Vehicle GS application display name
- **What changed:** adds the cache variable `QGC_APP_DISPLAY_NAME` (`STRING`, default `"BeSwarm Vehicle GS"`, help text
  "User-visible application name (window title and UI text)") right after `set(QGC_APP_NAME ...)` and before
  `string(TIMESTAMP _copyright_year "%Y")`. Nothing else changes: `QGC_APP_NAME`, `QGC_ORG_NAME`, `QGC_ORG_DOMAIN`,
  `QGC_PACKAGE_NAME` and the icon paths (`QGC_MACOS_ICON_PATH`, `QGC_APPIMAGE_ICON_256_PATH`,
  `QGC_APPIMAGE_ICON_SCALABLE_PATH`, `QGC_WINDOWS_INSTALL_HEADER_PATH`, `QGC_WINDOWS_ICON_PATH`) stay upstream's; the
  fork replaces the files they point to.
- **Why:** one place for the name the user sees, separate from the internal name that keeps the users' settings, data
  folders and links (section 7 of the main guide, "What must not change").
- **Re-apply on conflict:** keep upstream's file and add the four-line `set(QGC_APP_DISPLAY_NAME ... CACHE STRING ...)`
  block after `set(QGC_APP_NAME ...)`. It must be set before `include(Git)` (which configures `qgc_version.h`) and
  before `include(Windows)` in the root `CMakeLists.txt`; at HEAD both come after `include(CustomOptions)`. If upstream
  adds its own display-name option, give it the fork's value and keep `QGC_APP_DISPLAY_NAME` defined, since
  `src/qgc_version.h.in` and `cmake/platform/Windows.cmake` read it. A build directory keeps the cached value: a new
  default needs a fresh configure or `-DQGC_APP_DISPLAY_NAME=...`.
- **Tests:** none. Without the variable `qgc_version.h` gets `#define QGC_APP_DISPLAY_NAME ""` and the build still
  passes, so check the window title after a merge (section 7 of the main guide).

### `src/qgc_version.h.in`

- **Status:** modified upstream file
- **Commits:** `506def6a2` feat(branding): add BeSwarm Vehicle GS application display name
- **What changed:** adds `#define QGC_APP_DISPLAY_NAME "@QGC_APP_DISPLAY_NAME@"` after `#define QGC_APP_NAME`.
- **Why:** makes the CMake value available to C++ (`QGCApplication.cc`, `Platform.cc`).
- **Re-apply on conflict:** keep upstream's template and add the line back after `QGC_APP_NAME`. The template is
  configured with `@ONLY` by `configure_file()` in `cmake/modules/Git.cmake` (twice: the no-git fallback and the normal
  path); if upstream moves the generation, check that the new template still has the line.
- **Tests:** the build of `QGCApplication.cc` and `Platform.cc`; nothing checks the value.

### `cmake/platform/Windows.cmake`

- **Status:** modified upstream file
- **Commits:** `506def6a2` feat(branding): add BeSwarm Vehicle GS application display name
- **What changed:** in `set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES ...)`, inside
  `if(COMMAND _qt_internal_generate_win32_rc_file)`, `QT_TARGET_DESCRIPTION` and `QT_TARGET_PRODUCT_NAME` take
  `"${QGC_APP_DISPLAY_NAME}"` instead of `"${CMAKE_PROJECT_NAME}"`. `QT_TARGET_COMPANY_NAME`, `QT_TARGET_VERSION`,
  `QT_TARGET_COPYRIGHT` and `QT_TARGET_RC_ICONS` stay upstream's.
- **Why:** Windows shows these two fields as the executable's file description and product name (Explorer, Task
  Manager); the file name stays `QGroundControl.exe`.
- **Re-apply on conflict:** keep upstream's file and change only the values of those two properties. If upstream stops
  using `_qt_internal_generate_win32_rc_file` or renames the properties, put the display name wherever the new code
  sets the version resource's description and product name.
- **Tests:** none. After a Windows build,
  `(Get-Item build\Windows-debug\Debug\QGroundControl.exe).VersionInfo.FileDescription` in PowerShell prints
  `BeSwarm Vehicle GS`.

### `src/QGCApplication.cc`

- **Status:** modified upstream file
- **Commits:** `506def6a2` feat(branding): add BeSwarm Vehicle GS application display name
- **What changed:** three hunks.
  - Constructor: `setApplicationDisplayName(QStringLiteral(QGC_APP_DISPLAY_NAME));` right after
    `setApplicationName(applicationName);` and before `setDesktopFileName(QGC_PACKAGE_NAME);`.
  - `_initForNormalAppBoot()`: the "The format for %1 saved settings has been modified..." message takes
    `applicationDisplayName()` instead of `applicationName()`.
  - `showAppMessage()`: the default dialog title (`dialogTitle` when `title` is empty) is `applicationDisplayName()`.
- **Why:** the display name feeds every `applicationDisplayName()` call and `QGroundControl.appName` in QML.
  `applicationName()` stays the internal name, which names the settings space (`QGroundControl`, `QGroundControl Daily`
  or the unit-test names built above that line).
- **Re-apply on conflict:** keep upstream's file and add the `setApplicationDisplayName()` call next to
  `setApplicationName()`, wherever upstream sets the application metadata; it must run before any window or message
  appears. Change the two `applicationName()` arguments of user-visible text to `applicationDisplayName()`; leave every
  other `applicationName()` alone. The file includes `qgc_version.h` already.
- **Tests:** none check the display name; the upstream tests that call `showAppMessage()` assert on the message, not the
  title.

### `src/Utilities/Platform/Platform.cc`

- **Status:** modified upstream file
- **Commits:** `506def6a2` feat(branding): add BeSwarm Vehicle GS application display name
- **What changed:** `showRootError()` (Linux and FreeBSD) and `showMultipleInstanceError()` pass
  `QLatin1String(QGC_APP_DISPLAY_NAME)` instead of `QLatin1String(QGC_APP_NAME)` to their messages. The run guard key in
  `checkSingleInstance()` (`"%1 RunGuardKey"` with `QGC_APP_NAME`) is unchanged.
- **Why:** these dialogs run from `Platform::initialize()`, which `main()` calls before it creates `QGCApplication`, so
  they cannot use `applicationDisplayName()`. The run guard keeps the internal name so the single-instance lock stays
  the one upstream uses.
- **Re-apply on conflict:** keep upstream's file and change only the argument of the two user-visible messages. Never
  change `QGC_APP_NAME` in `checkSingleInstance()`.
- **Tests:** `PlatformTest` covers `checkSingleInstance()` (with the internal name); nothing checks the messages.

### `src/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `921689031` feat(fleet): add the Fleet view interfaces
- **What changed:** `add_subdirectory(FleetView)` between `add_subdirectory(FirmwarePlugin)` and
  `add_subdirectory(FlyView)`, and `FleetViewModule` in the `# QGC Modules` part of
  `target_link_libraries(${CMAKE_PROJECT_NAME} ...)`, between `FirstRunPromptDialogsModule` and `FlyViewModule`.
- **Why:** `src/FleetView/CMakeLists.txt` ([views.md](views.md)) defines `qt_add_library(FleetViewModule STATIC)` with
  the QML module `QGroundControl.FleetView`; linking it puts its QML files in the application's resources.
- **Re-apply on conflict:** keep upstream's lists and add both lines back just before `add_subdirectory(FlyView)` and
  `FlyViewModule`. If upstream changes how the view modules are linked (for example a helper that collects them), add
  `FleetViewModule` the same way as `FlyViewModule`. Without the link the build passes but the Fleet view does not
  open: `MainWindow.qml` loads it at run time from `qrc:/qml/QGroundControl/FleetView/FleetView.qml`.
- **Tests:** `FleetViewUITest` (opens the Fleet view).

## Display name in upstream messages

These upstream files only swap the application name for the display name in text the user sees. Section 7 of the main
guide has the command that finds new upstream text naming the application.

### `src/Comms/LinkInterface.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** in `reportMavlinkV1Traffic()`, the "%2 only supports MAVLink v2" message takes
  `qgcApp()->applicationDisplayName()` instead of `qgcApp()->applicationName()`.
- **Why:** branding (section 7 of the main guide).
- **Re-apply on conflict:** keep upstream's function and change only that argument.
- **Tests:** `MAVLinkV1TrafficTest` expects the message by the text "only supports MAVLink v2".

### `src/FactSystem/ParameterManager.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** includes `<QtGui/QGuiApplication>` and passes `QGuiApplication::applicationDisplayName()` instead of
  `QCoreApplication::applicationName()` in three messages: "was unable to retrieve the full set of parameters from
  vehicle" (`_checkInitialLoadComplete()`), "...from component(s)" (`_checkOtherComponentsLoadComplete()`) and "Vehicle
  %1 did not respond to request for parameters" (`_paramRequestListTimeout()`).
- **Why:** branding.
- **Re-apply on conflict:** keep upstream's file, add the include and change the three `.arg()` values. If upstream
  rewords a message, keep its new text and give it the display name.
- **Tests:** `ParameterManagerTest` (`_requestListNoResponse`, `_requestListMissingParamFail`,
  `_requestListMissingParamNonDefaultComponentFail`, `_requestListNonDefaultComponentDead`,
  `_refreshAllViaStreamClearsProgressAfterGiveUp`, `_requestListSharedIndexAcrossComponents`),
  `InitialConnectTest` (its `FailParamNoResponseToRequestList` case) and `HashCheckTest::_hashCheckMatrix` expect these
  messages by text without the name.

### `src/FirmwarePlugin/PX4/PX4FirmwarePlugin.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** includes `<QtGui/QGuiApplication>`. In `_handleAutopilotVersion()`, the old-firmware warning becomes
  `tr("%1 supports PX4 Pro firmware Version %2.%3.%4 and above. ...")` with
  `.arg(QGuiApplication::applicationDisplayName())` first: the hard-coded "QGroundControl" became `%1` and the version
  placeholders moved from `%1.%2.%3` to `%2.%3.%4`.
- **Why:** branding.
- **Re-apply on conflict:** keep upstream's file, add the include and redo the text with the renumbered placeholders.
  The Portuguese message in `translations/qgc_source_pt_PT.ts` uses the same numbering; keep them in step.
- **Tests:** none check this text.

### `src/GPS/Receiver/GPSReceiverMessages.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** includes `<QtGui/QGuiApplication>`. In `consentRefused(detail, family)`, "To let QGroundControl save
  the %2 receiver's settings" becomes "To let %3 save...", with `QGuiApplication::applicationDisplayName()` as the third
  `.arg()` value; the translator comment (`//:`) adds "%3 is the application name".
- **Why:** branding.
- **Re-apply on conflict:** keep upstream's file, add the include and the `%3` with its argument and comment.
- **Tests:** `GPSReceiverConnectionPolicyTest::_discoveryUsesSavedManufacturer` checks the start of the message and
  "connect manually and allow flash save and restart", not the name.

### `src/GPS/Qml/GPSReceiverSettings.qml`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** four `qsTr()` texts replace "QGroundControl" with `%1` and add `.arg(QGroundControl.appName)`: the
  two `note` texts of the receiver role field (the one with `comboBox.objectName: "rtkReceiverRole"`; configured base
  and not configured), the `note` of the TCP port field (`fact: root.settings.tcpPort`), and the text of the
  `GPSNoteLabel` with `objectName: "rtkPersistentConsentWarning"`.
- **Why:** branding.
- **Re-apply on conflict:** keep upstream's file and redo the `%1` and `.arg(QGroundControl.appName)` on those texts
  (the file imports `QGroundControl`). Upstream adds GPS text often: run the branding check of section 7 of the main
  guide on this file.
- **Tests:** `GPSReceiverSettingsTest` loads the panel and checks `rtkPersistentConsentWarning` for the Quectel prefix,
  not the name.

### `src/AutoPilotPlugins/Common/ESP8266Component.qml`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** four texts take `%1` with `.arg(QGroundControl.appName)`: `qsTr("%1 UDP Port")` (the label anchored
  to `qgcportField`), the column titles `qsTr("Bridge/%1 Link")` and `qsTr("%1/Bridge Link")`, and the text of the
  "Reboot WiFi Bridge" `MessageDialog` ("...your computer WiFi settings and %1 link settings...").
- **Why:** branding.
- **Re-apply on conflict:** keep upstream's file and redo the four texts. The Portuguese catalogue has the same four
  source texts.
- **Tests:** none.

### `src/Utilities/QGCVersionCheck.cc`

- **Status:** modified upstream file
- **Commits:** `fb938f343` feat(branding): use the display name in user-facing C++ messages
- **What changed:** includes `<QtGui/QGuiApplication>`; in `_downloadComplete()`, the "There is a newer version of %1
  available" message takes `QGuiApplication::applicationDisplayName()` instead of
  `QCoreApplication::applicationName()`.
- **Why:** branding.
- **Re-apply on conflict:** keep upstream's file, add the include and change the `.arg()` value.
- **Tests:** `QGCVersionCheckTest` covers `isNewerVersion()` and `shouldNotify()`, not the message.

## Translations

Qt finds a translation by its exact source text. When the code moved the application's name into `%1`, the old
Portuguese messages stopped matching, so the fork changed them to the new source text. The other languages were left as
upstream ships them: for these messages they show the English text with the display name. Upstream regenerates the
catalogues in bulk (`just translations`, the weekly `lupdate.yml` workflow, and the Crowdin pull requests described in
`tools/translations/README.md`), so expect conflicts here.

### `translations/qgc_source_pt_PT.ts`

- **Status:** modified upstream file
- **Commits:** `23727fef2` feat(branding): update Portuguese strings for the new application name
- **What changed:** ten messages get the new source text and a translation with the same placeholders, and one message
  is added:
  - `ESP8266Component.qml`: "%1 UDP Port" ("Porta UDP %1"), "Bridge/%1 Link", "%1/Bridge Link" and the WiFi Bridge
    reboot question;
  - `HelpSettings.qml`: "%1 User Guide", "%1 Discord Channel" (still `type="unfinished"`), and the new message "Open
    link" ("Abrir link"), the link text that the fork's `HelpSettings.qml` shows instead of the bare addresses;
  - `PX4FirmwarePlugin.cc`: the old-firmware warning, with `%1` the name and `%2.%3.%4` the version;
  - `ParameterEditorController.cc`: "...Check that the file is in %1 or Mission Planner format." (unfinished);
  - `PreFlightSoundCheck.qml`: the two "%1 audio output..." messages.
- **Why:** without them the Portuguese interface shows these texts in English.
- **Re-apply on conflict:** take upstream's catalogue. Then, for each message of
  `git diff 6eb58f084 master -- translations/qgc_source_pt_PT.ts`, find the message with the same `<location>` file and
  the old source text, and replace its `<source>` and `<translation>` with the fork's; add the "Open link" message if
  upstream has none. The source must equal the text in the code at the merge: if upstream reworded one, follow the
  code. Keep the placeholders: the `qt-translation-placeholders` pre-commit hook
  (`tools/translations/check_placeholders.py`) fails when a translation's `%N` set differs from its source's. The
  `line=` attributes are hints that `lupdate` rewrites.
- **Tests:** the `qt-translation-placeholders` hook; no C++ test loads the Portuguese catalogue.

### `translations/qgc_json_pt_PT.ts`

- **Status:** modified upstream file
- **Commits:** `23727fef2` feat(branding): update Portuguese strings for the new application name
- **What changed:** the source and the unfinished translation of two settings descriptions follow the fork's JSON text:
  the `longDesc` of `Video.SettingsGroup.json` about auto-deleting old videos ("...the total size of video recorded by
  BeSwarm Vehicle GS exceeds...") and the `shortDesc` of `Mavlink.SettingsGroup.json` about the heartbeat ("...inform
  vehicles that BeSwarm Vehicle GS is connected."). The RTK descriptions and the video pixel-aspect-ratio description
  that the fork also rebranded have no message in this catalogue, so nothing changed for them.
- **Why:** the same exact-text lookup. JSON settings have no placeholders, so the name is written out.
- **Re-apply on conflict:** take upstream's catalogue and re-apply the two messages; the text must equal the
  `shortDesc` and `longDesc` in `src/Settings/*.SettingsGroup.json` ([planning-and-tools.md](planning-and-tools.md)).
  If upstream's catalogue gains the RTK or pixel-aspect-ratio messages, give them the fork's text too.
- **Tests:** the `qt-translation-placeholders` hook.

## Firmware plugin hooks

### `src/FirmwarePlugin/FirmwarePlugin.h`

- **Status:** modified upstream file
- **Commits:** `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **What changed:** after `minimumEquivalentAirspeed()` and before `hasGripper()`, two virtuals:
  `virtual bool fleetFirmwareSupported(const Vehicle* /*vehicle*/) const { return false; }` ("True when the BeSwarm
  fleet supports this vehicle's firmware and version") and `virtual QString fleetFirmwareName(const Vehicle* vehicle)
  const;` ("Firmware name the fleet shows for the vehicle, e.g. "ArduCopter"").
- **Why:** firmware-specific behavior goes through the firmware plugin (`AGENTS.md`, Golden Rules); the fleet supports
  only ArduPilot, so the base class says no.
- **Re-apply on conflict:** keep upstream's header and add the two declarations among the other virtuals. Overridden in
  `APMFirmwarePlugin.h`; called by `Vehicle::fleetFirmwareSupported()` and `Vehicle::firmwareLabel()`.
- **Tests:** `VehiclePrearmReasonsTest::_testFleetFirmwareSupport` (a PX4 vehicle is not supported and its label is
  `firmwareTypeString()` plus the version).

### `src/FirmwarePlugin/FirmwarePlugin.cc`

- **Status:** modified upstream file
- **Commits:** `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **What changed:** defines `FirmwarePlugin::fleetFirmwareName()` after `_versionFileDownloadFinished()` and before
  `stableFirmwareSettingsKey()`: `vehicle->firmwareTypeString()`, or an empty string for a null vehicle.
- **Why:** the default label for firmware the fleet does not name itself.
- **Re-apply on conflict:** add the function back anywhere in the file; if upstream renames
  `Vehicle::firmwareTypeString()`, call its replacement.
- **Tests:** `VehiclePrearmReasonsTest::_testFleetFirmwareSupport`.

### `src/FirmwarePlugin/APM/APMFirmwarePlugin.h`

- **Status:** modified upstream file
- **Commits:** `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons
- **What changed:** declares `bool fleetFirmwareSupported(const Vehicle* vehicle) const override;` and
  `QString fleetFirmwareName(const Vehicle* vehicle) const override;` after `isCapable()`.
- **Why:** ArduPilot is the firmware the fleet supports.
- **Re-apply on conflict:** add the two `override` declarations back among the public overrides.
- **Tests:** `VehiclePrearmReasonsTest::_testFleetFirmwareSupport`.

### `src/FirmwarePlugin/APM/APMFirmwarePlugin.cc`

- **Status:** modified upstream file
- **Commits:** `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons
- **What changed:** after `autopilotPlugin()` and before `isCapable()`, two functions.
  - `fleetFirmwareSupported()`: false for a null vehicle; true while `firmwareMajorVersion()` is
    `Vehicle::versionNotSetValue` (the version is not known yet); otherwise true for major above 4, or major 4 with
    `firmwareMinorVersion()` 7 or more.
  - `fleetFirmwareName()`: by `vehicle->vehicleClass()`: `QGCMAVLink::VehicleClassMultiRotor` gives "ArduCopter",
    `VehicleClassFixedWing` and `VehicleClassVTOL` give "ArduPlane", `VehicleClassRoverBoat` gives "ArduRover",
    `VehicleClassSub` gives "ArduSub", anything else `firmwareTypeString()`.
- **Why:** the fleet panel and Go / No-Go flag vehicles below ArduPilot 4.7, and every fleet list labels a vehicle as,
  for example, "ArduCopter 4.7.0" (`Vehicle::firmwareLabel()`).
- **Re-apply on conflict:** keep upstream's file and add both functions back. The 4.7 threshold is the fleet's, not
  upstream's minimum supported version; keep it even if upstream changes its own version warning. The functions use
  `Vehicle::firmwareMajorVersion()`, `firmwareMinorVersion()`, `versionNotSetValue` and `vehicleClass()`, and the
  `QGCMAVLink::VehicleClass_t` values; follow any upstream rename.
- **Tests:** `VehiclePrearmReasonsTest::_testFleetFirmwareSupport` (4.7.0 supported, 4.6.2 not, 4.7.1 and 5.0.0
  supported, a fixed wing labelled "ArduPlane ..."), `FleetGoNoGoModelTest::_testSbcAndFirmware`.

## Comms: telemetry log and MockLink

### `src/Comms/MAVLinkProtocol.h`

- **Status:** modified upstream file
- **Commits:** `b351b5088` fix(fleet): stop the fleet log download when its vehicle goes away; `d48e69f67` feat(fleet):
  download the logs of every vehicle and record operator actions
- **What changed:** declares the public `bool flushCurrentLog(QString* sourcePath, QString* errorString) const;` with
  its comment, after `checkForLostLogFiles()` and before `signals:`.
- **Why:** see the `.cc` entry.
- **Re-apply on conflict:** add the declaration back in the public section.
- **Tests:** `FleetLogDownloaderTest`.

### `src/Comms/MAVLinkProtocol.cc`

- **Status:** modified upstream file
- **Commits:** `b351b5088` fix(fleet): stop the fleet log download when its vehicle goes away; `d48e69f67` feat(fleet):
  download the logs of every vehicle and record operator actions
- **What changed:** defines `flushCurrentLog()` after `_updateStatus()` and before `_closeLogFile()`. When
  `_tempLogFile` is not open it sets `*errorString` to `tr("no telemetry log is being recorded")` and returns false;
  otherwise it calls `_tempLogFile->flush()`, sets `*sourcePath` to `_tempLogFile->fileName()` and returns true.
  `d48e69f67` first added `copyCurrentLog(destination, errorString)`; `b351b5088` replaced it with this function so that
  `FleetLogDownloader` copies the file (it can be hundreds of MB) on a worker thread.
- **Why:** the fleet log download saves a copy of the telemetry log of the running session with each flight, without
  stopping the recording.
- **Re-apply on conflict:** add the function back. It uses upstream's `_tempLogFile` (the `QFile*` that
  `_startLogging()` opens and `_closeLogFile()` closes); if upstream changes how the telemetry log is kept, return the
  path of the file being written after flushing it. The caller is `FleetLogDownloader`
  (`MAVLinkProtocol::instance()->flushCurrentLog(&source, &error)`).
- **Tests:** `FleetLogDownloaderTest::_testTlogWithoutRecording` checks the error text; nothing tests the copy of an
  open log.

### `src/Comms/MockLink/MockConfiguration.h`

- **Status:** modified upstream file
- **Commits:** `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids
- **What changed:** after `setCompanionParams()`, the test-only `quint64 boardUid() const` and
  `void setBoardUid(quint64 boardUid)` ("board uid the vehicle reports in AUTOPILOT_VERSION (zero = none). Not
  persisted."), and the member `quint64 _boardUid = 0;` after `_companionParams`.
- **Why:** two simulated boards with the same `MAV_SYSID` must differ by board uid, which is how
  `FleetDuplicateIdDetector` tells a duplicate id from a redundant link.
- **Re-apply on conflict:** add the two accessors and the member back next to the companion parameters option.
- **Tests:** `FleetDuplicateIdDetectorTest`, `FleetGoNoGoModelTest::_testDuplicateIdIsNoGo`, `FleetSbcColorsUITest`
  (all through `FleetTestBase::_startArduCopterLink()` or a copy of it).

### `src/Comms/MockLink/MockConfiguration.cc`

- **Status:** modified upstream file
- **Commits:** `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids
- **What changed:** the copy constructor initializes `_boardUid(copy->boardUid())` after `_companionParams`, and
  `copyFrom()` calls `setBoardUid(mockLinkSource->boardUid())` after `setCompanionParams()`. `loadSettings()` and
  `saveSettings()` do not change: the value is not persisted.
- **Why:** a copied configuration keeps the board uid.
- **Re-apply on conflict:** add the initializer (in declaration order) and the `copyFrom()` line back.
- **Tests:** as for `MockConfiguration.h`.

### `src/Comms/MockLink/MockLink.h`

- **Status:** modified upstream file
- **Commits:** `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids; `835dcee0f`
  feat(fleet): track the onboard SBC of every vehicle
- **What changed:**
  - Test API after `mockLinkGimbal()`: the inline `setSbcSystemStatus(MAV_STATE state)` and `setSbcSilent(bool silent)`,
    and the declarations of `sendSbcStatus(int cpuTemperatureC, int cpuLoadPct)`,
    `sendSbcInfo(const QString& version, const QString& hostname, const QString& serial)` and
    `sendSbcStatusText(const QString& text)`.
  - `void _handleSbcCommand(const mavlink_command_long_t& request);` after `_handleCommandLong()`.
  - Members after `_companionParams`: `const quint64 _boardUid = _mockConfig->boardUid();`,
    `std::atomic<uint8_t> _sbcSystemStatus = MAV_STATE_ACTIVE;`, `std::atomic<bool> _sbcSilent = false;` and
    `std::atomic<qint64> _sbcSilentUntilMs = 0;`.
- **Why:** see the `.cc` entry.
- **Re-apply on conflict:** keep upstream's header and add the five test functions, the declaration and the four members
  back. `_boardUid` must come after `_mockConfig` in the member list, since it is initialized from it.
- **Tests:** as for `MockLink.cc`.

### `src/Comms/MockLink/MockLink.cc`

- **Status:** modified upstream file (row 3 of the conflict hotspots in section 3 of the main guide)
- **Commits:** `3fa5c0fd0` style: undo unrelated reformatting in the upstream files; `6caa218c1` feat(fleet): color
  vehicles by MAV_SYSID and warn about duplicate ids; `835dcee0f` feat(fleet): track the onboard SBC of every vehicle;
  `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons
- **What changed:**
  - `_sendCompanionHeartBeat()` (sent by `run10HzTasks()` when `_companionParams` is set): returns early while
    `_sbcSilent` is true or the clock is before `_sbcSilentUntilMs`, and sends `_sbcSystemStatus` instead of
    `MAV_STATE_ACTIVE` as the heartbeat's `system_status`.
  - Four functions right after it, all from `_companionComponentId` (`MAV_COMP_ID_ONBOARD_COMPUTER`):
    `sendSbcStatus()` packs `ONBOARD_COMPUTER_STATUS` (core 0 load and temperature from the arguments, the other cores
    marked unused with `UINT8_MAX` and `INT8_MAX`, uptime 120000 ms, RAM 512 of 1024 MiB, storage 25 of 100);
    `sendSbcInfo()` packs `COMPONENT_INFORMATION_BASIC` (host name in `model_name`, version in `software_version`,
    serial in `serial_number`); `sendSbcStatusText()` packs a `MAV_SEVERITY_INFO` `STATUSTEXT`;
    `_handleSbcCommand()` answers with a `COMMAND_ACK`: `MAV_CMD_USER_1` and `USER_3` set the state to ACTIVE,
    `USER_2` to STANDBY, `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN` with `param3 == 1` silences the heartbeat for 2000 ms (all
    ACCEPTED); anything else is UNSUPPORTED.
  - `_handleCommandLong()`: right after decoding, a command whose `target_component` is `_companionComponentId` goes to
    `_handleSbcCommand()` when `_companionParams` is set, before upstream's "Ignore commands for other components"
    check.
  - `_handleCommandLong()` and `_handleCommandInt()`: a `case MAV_CMD_RUN_PREARM_CHECKS` at the top of
    `switch (request.command)` answers ACCEPTED and, when `setPrearmCheck()` enabled the simulated check and it did not
    pass (the `_prearmCheckEnabled` and `_prearmCheckPassed` bits of `_prearmCheck`), sends the `MAV_SEVERITY_CRITICAL`
    status text "PreArm: Mock check failed". Both, because the command may arrive as `COMMAND_LONG` or `COMMAND_INT`.
  - `_respondWithAutopilotVersion()`: after `mavlink_msg_autopilot_version_pack_chan()`, when `_boardUid != 0`, decodes
    the message, sets `uid` and re-encodes it with `mavlink_msg_autopilot_version_encode_chan()`. The 16 deleted lines
    there only reflow the arguments of the pack call.
- **Why:** the fleet tests need a vehicle with an onboard computer whose state, health, identity, messages and commands
  they control (`VehicleSbc` and the SBC column and popup of the fleet panel), a vehicle that answers
  `Vehicle::runPrearmChecks()`, and two boards that share a `MAV_SYSID`.
- **Re-apply on conflict:** take upstream's file. Keep upstream's formatting of the
  `mavlink_msg_autopilot_version_pack_chan()` call and add only the `_boardUid` block between it and
  `respondWithMavlinkMessage(msg)`. Add the early return and the `_sbcSystemStatus` argument to
  `_sendCompanionHeartBeat()`, the four functions after it, the `_handleSbcCommand()` routing at the top of
  `_handleCommandLong()` (it must come before the component filter, which drops commands for component 191), and the two
  `MAV_CMD_RUN_PREARM_CHECKS` cases. The hunks rely on upstream's `_companionParams`, `_companionComponentId`,
  `_prearmCheck`, `_prearmCheckEnabled`, `_prearmCheckPassed`, `sendStatusTextMessage()`,
  `respondWithMavlinkMessage()`, `_vehicleSystemId` and `_outgoingMavlinkChannel`; follow any rename. The file includes
  `<cstring>` (`std::memset`, `std::strncpy`) and gets `QDateTime` through other headers; if a merge breaks that,
  include `<QtCore/QDateTime>`. If upstream starts answering `MAV_CMD_RUN_PREARM_CHECKS` itself, keep one case
  that also sends the failure text.
- **Tests:** `VehicleSbcTest`, `FleetGoNoGoModelTest` (`_testSbcAndFirmware`, `_testDuplicateIdIsNoGo`),
  `FleetDuplicateIdDetectorTest`, `VehiclePrearmReasonsTest::_testRunPrearmChecksAsksTheVehicle`, and the UI tests
  `FleetSbcColorsUITest` and `FlyViewFleetPanelUITest`; the upstream tests that use MockLink cover the rest of the file.

## Branding images

Section 7 of the main guide lists these files with the rest of the brand. All of them keep upstream's file names and
pixel sizes, so on conflict the rule is the same: keep the fork's file (`git checkout --ours -- <path>`) and make a
BeSwarm version, from `resources/icons/BESWARM.png`, of any icon upstream adds or renames.

### `resources/icons/BESWARM.png`

- **Status:** added by the fork
- **Commits:** `11ceb243f` feat(branding): replace QGC logos and icons with the BeSwarm logo
- **Purpose:** the BeSwarm logo (PNG, 732×650) that every other logo and icon of the fork was made from.
- **Why:** keeps the source with the repository, for icons that upstream adds later.
- **Registered in / depends on:** nothing; no CMake list, resource or code names it (only a comment in
  `android/res/drawable/ic_launcher_foreground.xml`).
- **Tests:** none.

### Application logos in `resources/`

Files: `resources/QGCLogoFull.svg`, `resources/QGCLogoWhite.svg`, `resources/QGCLogoBlack.svg`.

- **Status:** modified upstream files (each replaced whole)
- **Commits:** `11ceb243f` feat(branding): replace QGC logos and icons with the BeSwarm logo
- **What changed:** each SVG is now an `<image>` wrapping a base64 PNG of the BeSwarm logo: `QGCLogoFull.svg` in color
  at 72×72, `QGCLogoWhite.svg` and `QGCLogoBlack.svg` as white and black masks at 215×215.
- **Why:** the brand in the toolbar and on the map. `QGCLogoFull.svg` is the toolbar logo (`FlyViewToolBar.qml`,
  `PlanViewToolBar.qml`, `MainWindow.qml`), the station's position on the map when its heading is unknown
  (`FlightMap.qml`, `GeoMap.qml`) and the CPack IFW logo; `QGCLogoWhite.svg` is the icon of the application settings
  (`SettingsPages.json`, `MainWindow.qml`, `SelectViewDropdown.qml`). `QGCLogoBlack.svg` is not in the application's
  resources; only `custom-example` uses it.
- **Re-apply on conflict:** keep the fork's files. `QGCLogoFull.svg` and `QGCLogoWhite.svg` are in `QGC_APP_RESOURCES`
  of the root `CMakeLists.txt` (as `/res/...`); if upstream renames them, rename the fork's files the same way.
- **Tests:** none.

### `resources/QGCLogoArrow.svg`

- **Status:** modified upstream file
- **Commits:** `11ceb243f` feat(branding): replace QGC logos and icons with the BeSwarm logo
- **What changed:** keeps upstream's shapes and changes five `fill` colors in their `style` attributes: `#4b2c6d`
  becomes `#1d1d1d` (`polygon4`, `polygon10`, `path6-4`) and `#4e005b` becomes `#3a3a3a` (`path6`, `path12`).
- **Why:** the station's arrow on the map (`FlightMap.qml` and `GeoMap.qml` when the heading is known, and
  `APMFollowComponent.qml`) matches the dark BeSwarm logo instead of upstream's purple.
- **Re-apply on conflict:** if upstream did not change the file, keep the fork's. If it did, take upstream's and redo
  the colors: `sed -i 's/#4b2c6d/#1d1d1d/g; s/#4e005b/#3a3a3a/g' resources/QGCLogoArrow.svg`, then check any new
  purple fill.
- **Tests:** none.

### Windows icons and installer image

Files: `resources/icons/qgroundcontrol.ico`, `resources/icons/qgroundcontrol.png`, `deploy/windows/WindowsQGC.ico`,
`deploy/windows/installheader.bmp`.

- **Status:** modified upstream files (each replaced whole)
- **Commits:** `11ceb243f` feat(branding): replace QGC logos and icons with the BeSwarm logo (the two `.ico` files and
  `qgroundcontrol.png`); `3189e38ab` feat(branding): replace Linux, macOS, Android and iOS icons with the BeSwarm logo
  (`installheader.bmp`)
- **What changed:** BeSwarm images at upstream's sizes. The two `.ico` files are the same file, with nine sizes from
  16 to 256 pixels (upstream's `qgroundcontrol.ico` had six entries and `WindowsQGC.ico` twelve);
  `qgroundcontrol.png` is 128×128; `installheader.bmp` is 150×57.
- **Why:** `WindowsQGC.ico` is `QGC_WINDOWS_ICON_PATH`: the executable's icon (`QT_TARGET_RC_ICONS` in
  `cmake/platform/Windows.cmake`) and the NSIS installer's icons. `installheader.bmp` is
  `QGC_WINDOWS_INSTALL_HEADER_PATH`, the NSIS header. `qgroundcontrol.ico` is in `QGC_APP_RESOURCES` as
  `qrc:/res/qgroundcontrol.ico`, the window icon that `QGCApplication` sets on Linux, and the IFW package icon on
  Windows (`QGC_APP_ICON` in `cmake/install/CPack/CreateCPackCommon.cmake`); `qgroundcontrol.png` is
  `CPACK_PACKAGE_ICON`, the IFW window icon and watermark, and `QGC_APP_ICON` on Linux.
- **Re-apply on conflict:** keep the fork's files.
- **Tests:** none; the packaging boot test of section 8 of the main guide builds with them.

### Linux and macOS icons

Files: `deploy/linux/QGroundControl.svg`, `deploy/linux/QGroundControl_256.png`, `deploy/macos/qgroundcontrol.icns`.

- **Status:** modified upstream files (each replaced whole)
- **Commits:** `3189e38ab` feat(branding): replace Linux, macOS, Android and iOS icons with the BeSwarm logo
- **What changed:** BeSwarm icons. `deploy/linux/QGroundControl.svg` is byte for byte `resources/QGCLogoFull.svg`;
  `QGroundControl_256.png` stays 256×256; the `.icns` is made from the new logo.
- **Why:** `QGC_APPIMAGE_ICON_SCALABLE_PATH` and `QGC_APPIMAGE_ICON_256_PATH` (`cmake/CustomOptions.cmake`) put the
  first two in the AppImage and the native Linux packages; `QGC_MACOS_ICON_PATH` makes the `.icns` the bundle icon
  (`cmake/platform/Apple.cmake`).
- **Re-apply on conflict:** keep the fork's files; if `QGCLogoFull.svg` changes, copy it over
  `deploy/linux/QGroundControl.svg` too.
- **Tests:** none; `deploy/beswarm/dist-linux.ps1` builds the AppImage with them.

### Android launcher, splash and store icons

Files: `android/res/drawable-ldpi/icon.png`, `android/res/drawable-mdpi/icon.png`, `android/res/drawable-hdpi/icon.png`,
`android/res/drawable-xhdpi/icon.png`, `android/res/drawable-xxhdpi/icon.png`, `android/res/drawable-xxxhdpi/icon.png`,
`android/res/mipmap-ldpi/ic_launcher.png`, `android/res/mipmap-mdpi/ic_launcher.png`,
`android/res/mipmap-hdpi/ic_launcher.png`, `android/res/mipmap-xhdpi/ic_launcher.png`,
`android/res/mipmap-xxhdpi/ic_launcher.png`, `android/res/mipmap-xxxhdpi/ic_launcher.png`,
`resources/icons/android_512x512.png`, `resources/icons/android_dev_512x512.png`.

- **Status:** modified upstream files (each replaced whole)
- **Commits:** `3189e38ab` feat(branding): replace Linux, macOS, Android and iOS icons with the BeSwarm logo
- **What changed:** BeSwarm icons at upstream's sizes: 48×48 (`ldpi`, `mdpi`), 72×72 (`hdpi`), 96×96 (`xhdpi`) and
  144×144 (`xxhdpi`, `xxxhdpi`); in each density `drawable-*/icon.png` and `mipmap-*/ic_launcher.png` are the same
  image. The two 512×512 store icons are redrawn; the development one keeps its BETA label.
- **Why:** `mipmap-*/ic_launcher.png` is the launcher icon before Android 8
  (`QT_ANDROID_APP_ICON "@mipmap/ic_launcher"` in `cmake/platform/Android.cmake`; from Android 8 on, the adaptive icon
  of the next two entries); `drawable-*/icon.png` is the splash image (`android/res/drawable/splashscreen.xml`). No
  build file names the 512×512 store icons.
- **Re-apply on conflict:** keep the fork's files.
- **Tests:** none.

### `android/res/drawable/ic_launcher_foreground.xml`

- **Status:** modified upstream file (row 11 of the conflict hotspots in section 3 of the main guide)
- **Commits:** `3189e38ab` feat(branding): replace Linux, macOS, Android and iOS icons with the BeSwarm logo
- **What changed:** the vector drawable of the adaptive icon's foreground is redrawn: the same 108 dp size and 72×72
  viewport, upstream's scaled QGC logo `group` replaced by white (`#FFFFFF`) `path` elements tracing the BeSwarm dots
  inside the 66/108 dp safe zone; the header comment says it was traced from `resources/icons/BESWARM.png`. No code.
- **Why:** `android/res/mipmap-anydpi-v26/ic_launcher.xml` (upstream, unchanged) uses it as the `foreground` and
  `monochrome` layer of the Android 8+ launcher icon.
- **Re-apply on conflict:** keep the fork's file. If upstream changes `ic_launcher.xml` (for example a new layer), keep
  upstream's `ic_launcher.xml` and point its layers at the fork's foreground and background.
- **Tests:** none.

### `android/res/values/ic_launcher_colors.xml`

- **Status:** modified upstream file
- **Commits:** `3189e38ab` feat(branding): replace Linux, macOS, Android and iOS icons with the BeSwarm logo
- **What changed:** `ic_launcher_background` goes from `#4B2C6D` to `#1D1D1D`.
- **Why:** the background layer of the adaptive icon, dark like the BeSwarm logos.
- **Re-apply on conflict:** keep upstream's file and set `ic_launcher_background` to `#1D1D1D`.
- **Tests:** none.

### iOS app icons

Files: `deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon29x29.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon29x29@2x.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon40x40@2x.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon40x40~ipad.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon60x60@2x.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon76x76@2x~ipad.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/AppIcon76x76~ipad.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-1024.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-120.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-167.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-180.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-20.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-40.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-41.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-60.png`,
`deploy/ios/Images.xcassets/AppIcon.appiconset/Icon-87.png`.

- **Status:** modified upstream files (each replaced whole)
- **Commits:** `3189e38ab` feat(branding): replace Linux, macOS, Android and iOS icons with the BeSwarm logo
- **What changed:** BeSwarm icons at upstream's sizes, from 20×20 to 1024×1024 (`Icon-41.png` is 40×40, as
  upstream's). `Contents.json` is unchanged.
- **Why:** the asset catalog `deploy/ios/Images.xcassets` is the iOS app icon set
  (`XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon` in `cmake/platform/Apple.cmake`).
- **Re-apply on conflict:** keep the fork's files. If upstream adds an entry to `Contents.json`, add a BeSwarm image of
  that size.
- **Tests:** none.

## Packaging scripts

`deploy/beswarm/` turns the source into the two artifacts the team ships. CMake does not call these scripts; section 8
of the main guide runs them as the packaging boot tests.

### `deploy/beswarm/README.md`

- **Status:** added by the fork
- **Commits:** `90b532d7f` build(linux): add BeSwarm AppImage distribution scripts
- **Purpose:** the distribution guide, in Portuguese: the two scripts and their artifacts in `C:\gits\qgc-dist`
  (`BeSwarmVehicleGS\`, `BeSwarmVehicleGS-win64-portable.zip` and `BeSwarmVehicleGS-linux-x86_64.AppImage`, each with a
  `.sha256` in `sha256sum` format), their parameters and defaults, the one-time setup of the WSL distro `Ubuntu-26.04`
  (system packages through `tools/setup/install_dependencies`, the Linux clone, uv, the tools venv, Qt 6.12.0 `gcc_64`
  through `tools/setup/install_qt.py`), how to run the AppImage (glibc 2.43 or newer) and the GPL note on `gst-libav`.
- **Why:** the packaging steps were manual; the scripts and this page make them repeatable.
- **Registered in / depends on:** linked from section 8 of the main guide. Depends on upstream's `tools/setup` scripts,
  the `Windows` and `Linux` presets and `cmake/install/CreateAppImage.cmake`; update it with the scripts when the Qt
  version in `.github/build-config.json` changes.
- **Tests:** none.

### `deploy/beswarm/dist-windows.ps1`

- **Status:** added by the fork
- **Commits:** `88e5d9b65` fix(build): harden the distribution scripts; `2c9c53e2c` build(windows): add BeSwarm
  portable ZIP distribution script
- **Purpose:** builds and packages the Windows portable ZIP (PowerShell 5.1).
  - Enters the Visual Studio 2022 Build Tools developer shell (x64) unless one is active; sets `QT_ROOT_DIR` from
    `-QtRoot` (default `C:\Qt\6.12.0\msvc2022_64`), `CPM_SOURCE_CACHE` (default `<RepoDir>\.cache\CPM`) and, in a
    worktree without `tools\.venv`, `QGC_PYTHON_ENV` = `C:\gits\qgroundcontrol\tools\.venv`.
  - Unless `-SkipBuild`: `cmake --preset Windows` when `<BuildDir>` (default `build\Windows`) has no `CMakeCache.txt`,
    then `cmake --build <BuildDir>`.
  - `cmake --install <BuildDir> --config Release --component Runtime --prefix <DistDir>\<Name>` (defaults
    `C:\gits\qgc-dist` and `BeSwarmVehicleGS`), then the boot test: `bin\QGroundControl.exe --simple-boot-test
    --allow-multiple` with the Qt folder and every `gstreamer` folder taken off `PATH`.
  - `Compress-Archive` into `<Name>-win64-portable.zip` and its `.sha256` (lower-case hash, two spaces, file name, LF).
  - `-Name` must match `^(?!\.+$)[A-Za-z0-9_.-]+$`: the staging folder is deleted recursively, so a name of dots only
    is refused (`88e5d9b65`).
- **Why:** one command for a tested Windows package that starts without Qt or GStreamer installed.
- **Registered in / depends on:** nothing calls it. Upstream names it uses: the `Windows` preset (`build/Windows`,
  Release), the install component `Runtime` (`CMAKE_INSTALL_DEFAULT_COMPONENT_NAME` in `cmake/install/Install.cmake`),
  the installed layout `bin\QGroundControl.exe`, the options `--simple-boot-test` and `--allow-multiple`
  (`QGCCommandLineParser`) and `QGC_PYTHON_ENV` (`cmake/modules/PythonVenv.cmake`). After a Qt upgrade in
  `.github/build-config.json`, change the `-QtRoot` default.
- **Tests:** none automated; its own boot test (section 8 of the main guide).

### `deploy/beswarm/dist-linux.ps1`

- **Status:** added by the fork
- **Commits:** `88e5d9b65` fix(build): harden the distribution scripts; `90b532d7f` build(linux): add BeSwarm AppImage
  distribution scripts
- **Purpose:** the Windows side of the Linux build. It resolves `-Ref` (default `HEAD`) to a commit with the Windows
  git, finds the main repository through `git rev-parse --git-common-dir` (so it also works from a worktree), and runs
  `wsl.exe -d <Distro> --cd ~ -- bash -l deploy/beswarm/build-appimage.sh --origin <repo> --sha <sha> --jobs <n>
  --out <DistDir>\<Name>-linux-x86_64.AppImage.partial` (paths converted to `/mnt/<drive>/...`, `--skip-build` with
  `-SkipBuild`). On success it moves the `.partial` file to its final name and writes the `.sha256`. Defaults:
  `-Distro Ubuntu-26.04`, `-Jobs` the logical processors minus 2, `-DistDir C:\gits\qgc-dist`,
  `-Name BeSwarmVehicleGS`. `88e5d9b65` added `--cd ~` (git inside WSL failed when started from a worktree), the
  `.partial` file (a failed build keeps the previous AppImage) and the `-Name` check.
- **Why:** builds the AppImage from a committed ref, with the Linux toolchain in WSL and the hashes on Windows.
- **Registered in / depends on:** nothing calls it; it calls the `build-appimage.sh` next to itself
  (`$PSScriptRoot`, the working-tree copy, which may hold changes the ref being built does not have). Only committed
  refs are built, since the Linux clone fetches from the Windows repository.
- **Tests:** none automated; the boot tests in `build-appimage.sh`.

### `deploy/beswarm/build-appimage.sh`

- **Status:** added by the fork
- **Commits:** `90b532d7f` build(linux): add BeSwarm AppImage distribution scripts
- **Purpose:** runs inside WSL, called only by `dist-linux.ps1`.
  - Adds the origin to git's `safe.directory`, clones it into `--src` (default `~/src/qgroundcontrol`) when missing,
    fetches every branch and tag (`git fetch --force --tags origin '+refs/heads/*:refs/remotes/origin/*'`) and checks
    out the commit detached.
  - Sets `QT_ROOT_DIR=~/Qt/6.12.0/gcc_64`, `CPM_SOURCE_CACHE=~/.cache/qgc-cpm`, `APPIMAGE_EXTRACT_AND_RUN=1` and
    `~/.local/bin` on `PATH`.
  - Unless `--skip-build`: `cmake --preset Linux` when `build/Linux` has no cache, then
    `cmake --build --preset Linux --parallel <jobs>`.
  - Boot tests `build/Linux/Release/QGroundControl --simple-boot-test --allow-multiple` with `QT_QPA_PLATFORM=offscreen`
    and a 600 s `timeout`; `cmake --install build/Linux --config Release` makes
    `build/Linux/QGroundControl-x86_64.AppImage`; boot-tests the AppImage the same way; copies it to `--out`.
  - It ends without `exit 0`: under `bash -l`, Ubuntu's `~/.bash_logout` would turn that into exit code 1.
- **Why:** keeps the build in a Linux clone, never in `/mnt/c`, where every change still comes from the Windows
  repository.
- **Registered in / depends on:** upstream's `Linux` preset (`build/Linux`, Release) and
  `cmake/install/CreateAppImage.cmake`, which downloads linuxdeploy and appimagetool and names the result
  `${CMAKE_PROJECT_NAME}-${CMAKE_SYSTEM_PROCESSOR}.AppImage` in the build folder. After a Qt upgrade in
  `.github/build-config.json`, change `QT_ROOT_DIR` and the WSL setup in `deploy/beswarm/README.md`.
- **Tests:** none automated; its two boot tests.

## Onboard computer (SBC) services

These scripts run on the Raspberry Pi of each drone, not in the station; the area summary lists the protocol they
share with `VehicleSbc`.

### `deploy/beswarm/sbc/README.md`

- **Status:** added by the fork
- **Commits:** `02ac8e616` feat(sbc): split the SBC helper into status and log services; `a1ea245c4` feat(sbc): add the
  pymavlink helper for the onboard SBC
- **Purpose:** the guide of the two SBC services (in English): the fleet's address rule (the last part of each SBC's IP
  is 100 + `MAV_SYSID`), installing both with `sudo` and their options, checking and removing them, what the status
  service sends and answers, the log service's HTTP interface (no password: use an isolated network), and how to record
  the autopilot's `.bin` on the SBC during the flight (`LOG_BACKEND_TYPE = 3` and a remote-log recorder, marked as not
  tested in this project).
- **Why:** the station's SBC features need these services on each drone.
- **Registered in / depends on:** nothing; the developer guide points to it.
- **Tests:** none.

### `deploy/beswarm/sbc/beswarm_sbc_status.py`

- **Status:** added by the fork
- **Commits:** `02ac8e616` feat(sbc): split the SBC helper into status and log services
- **Purpose:** the status service, MAVLink component 191 with the drone's `MAV_SYSID` (`udpout` to the station with
  pymavlink, imported only where it is used).
  - `BeSwarmSbc` sends a heartbeat every 1 s (`system_status` from `set_state()`: idle STANDBY, running ACTIVE, error
    CRITICAL), `ONBOARD_COMPUTER_STATUS` every 2 s (from `/sys/class/thermal`, `/proc/stat`, `/proc/meminfo`,
    `/proc/uptime` and the disk), and `COMPONENT_INFORMATION_BASIC` every 10 s (host name, script version, serial from
    `/proc/cpuinfo`); `send_text()` sends a `STATUSTEXT`.
  - `handle_command()`: `MAV_CMD_USER_1`, `USER_2` and `USER_3` call the start, stop and restart callbacks (ACCEPTED or
    FAILED; FAILED without callbacks) on a separate thread, answering IN_PROGRESS to a repeat while one runs;
    `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN` with `param3 = 1` runs `sudo reboot`; `MAV_CMD_REQUEST_MESSAGE` for
    `COMPONENT_INFORMATION_BASIC` is answered at once; other commands to component 191 are UNSUPPORTED; commands for
    other components get no answer.
  - As a service (`main()`, options or `BESWARM_*` environment variables: `--gcs`, `--gcs-port` default 14550,
    `--sysid`, `--unit`, `--script-version`), `SystemdUnit` runs `systemctl start`, `stop` and `restart` on the drone's
    script unit and turns `systemctl is-active` into the state every second.
- **Why:** makes each drone's SBC visible to the station and controllable from it.
- **Registered in / depends on:** installed by `install-status-service.sh`; its constants must match what `VehicleSbc`
  sends and expects ([vehicle.md](vehicle.md)) and what `MockLink` simulates.
- **Tests:** `tools/tests/test_beswarm_sbc_status.py`.

### `deploy/beswarm/sbc/beswarm_sbc_logs.py`

- **Status:** added by the fork
- **Commits:** `02ac8e616` feat(sbc): split the SBC helper into status and log services
- **Purpose:** the log service: serves one folder read-only over HTTP (`ThreadingHTTPServer` with a
  `SimpleHTTPRequestHandler` limited to the folder, `GET` and `HEAD` only), port 25000 by default, accesses written to
  the log. Options `--dir` and `--port` or `BESWARM_LOG_DIR` and `BESWARM_LOG_PORT`. Standard library only.
- **Why:** the station downloads the flight's files from the SBC (`FleetLogDownloader`) even when the status service
  is stopped.
- **Registered in / depends on:** installed by `install-logs-service.sh`; the port and address must match
  `BeSwarmFleetSettings`' SBC log template.
- **Tests:** `tools/tests/test_beswarm_sbc_logs.py`.

### `deploy/beswarm/sbc/install-status-service.sh`

- **Status:** added by the fork
- **Commits:** `02ac8e616` feat(sbc): split the SBC helper into status and log services
- **Purpose:** run with `sudo` on the SBC. Checks its options (`--gcs` required, `--sysid`, `--unit`,
  `--script-version`, `--gcs-port`); without `--sysid`, takes the last number of the SBC's IP towards the station
  minus 100. Makes `/opt/beswarm/venv` (`--system-site-packages`, installing pymavlink only when missing), installs the
  script in `/opt/beswarm`, writes `/etc/default/beswarm-sbc-status` and the root unit
  `/etc/systemd/system/beswarm-sbc-status.service` (`Restart=always`), then enables and restarts it.
- **Why:** the service runs as root because it starts and stops the script's unit and reboots the SBC.
- **Registered in / depends on:** nothing in the repository.
- **Tests:** none.

### `deploy/beswarm/sbc/install-logs-service.sh`

- **Status:** added by the fork
- **Commits:** `02ac8e616` feat(sbc): split the SBC helper into status and log services
- **Purpose:** run with `sudo` on the SBC. Runs the log service as a normal user (`--user`, default the user that
  called `sudo`; root is refused), serving `--dir` (default `logs` in that user's home, created if missing) on
  `--port` (1024 to 65535, default 25000). Installs the script in `/opt/beswarm`, writes
  `/etc/default/beswarm-sbc-logs` and the unit `/etc/systemd/system/beswarm-sbc-logs.service` (`User=`,
  `NoNewPrivileges=yes`, `ProtectSystem=full`), then enables and restarts it.
- **Why:** a read-only service that needs no privileges.
- **Registered in / depends on:** nothing in the repository.
- **Tests:** none.

### `tools/tests/test_beswarm_sbc_status.py`

- **Status:** added by the fork
- **Commits:** `02ac8e616` feat(sbc): split the SBC helper into status and log services
- **Purpose:** pytest tests of `beswarm_sbc_status.py`, without pymavlink: the `/sys` and `/proc` readers
  (`read_cpu_temperature`, `read_cpu_times`, `cpu_load_percent`, `read_memory_mib`, `read_serial_number`),
  `state_to_mav_state`, `unit_state_to_script_state`, `SystemdUnit` with a fake `systemctl`, `parse_args` from the
  environment and its errors, `handle_command` (user commands with and without callbacks, autopilot commands ignored,
  unknown commands UNSUPPORTED, `REQUEST_MESSAGE` for the identity), and a slow script command that does not hold the
  loop.
- **Why:** the service runs on drones where it is hard to debug.
- **Registered in / depends on:** found by pytest (`testpaths = ["tests"]` in `tools/pyproject.toml`); run by
  `just test-python`. Loads the script with upstream's `load_script()` from `tools/tests/_helpers.py`; if upstream
  renames it, follow.
- **Tests:** itself; section 8 of the main guide has the command.

### `tools/tests/test_beswarm_sbc_logs.py`

- **Status:** added by the fork
- **Commits:** `02ac8e616` feat(sbc): split the SBC helper into status and log services
- **Purpose:** pytest tests of `beswarm_sbc_logs.py`: the server is read-only and serves nothing outside its folder, a
  busy port raises an error, and `parse_args` reads the environment and refuses a missing folder.
- **Why:** the log service exposes files on the fleet network.
- **Registered in / depends on:** as `test_beswarm_sbc_status.py`.
- **Tests:** itself.

## Windows fixes of upstream code and tests

Upstream's Linux CI runs the whole `Unit|Integration` suite; its Windows CI runs only the `Portable` tests and the
GStreamer ones. Run on Windows (section 8 of the main guide), the full suite found upstream bugs that only Windows shows
and upstream tests that assumed Linux, an English locale or a fast build. The fork fixes them in place. Each fix could
go upstream as a pull request; once upstream has its own fix, the merge keeps upstream's version and drops the fork's.
The UI tests under ctest found two more bugs in upstream QML that Qt's debug build stops on: the entry of
`src/QmlControls/QGCFlickableScrollIndicator.qml` is in [planning-and-tools.md](planning-and-tools.md), with its test
here, and that of `src/FlyView/ProximityRadarVideoView.qml` in [views.md](views.md).

### `src/Utilities/FileSystem/QGCFileHelper.cc`

- **Status:** modified upstream file
- **Commits:** `3c8b50099` fix(Utilities): read Windows drive paths as paths, not URLs
- **What changed:** a new function in an anonymous namespace before `toLocalPath()`, `startsWithDriveLetter()`, is true
  for a string whose first character is an ASCII letter and whose second is `:`. `toLocalPath(const QString&)` returns
  such a string unchanged before it parses it as a `QUrl`, and `isLocalPath()` returns true for it, next to the Qt
  resource check.
- **Why:** `QUrl` reads the drive letter of `C:/dir/file` as the scheme `c`. On Windows `toLocalPath()` returned the
  path with a lowercase drive letter (`GeoTagController` stored `c:/...` as its log file) and `isLocalPath()` called it
  remote, so `QGCArchiveModel::setArchiveUrl()` refused every local archive, since `QUrl::toLocalFile()` returns a drive
  path.
- **Re-apply on conflict:** keep upstream's file and add the helper and the two checks. Drop them if upstream handles
  drive letters itself (its version then passes the fork's checks in `QGCFileHelperTest`).
- **Tests:** `QGCFileHelperTest` (`_testToLocalPathPlainPaths`, `_testIsLocalPath`, on every system); on Windows also
  `GeoTagControllerTest` (`_propertyAccessorsTest`) and `QGCArchiveModelTest` (`_testArchiveUrl`).

### `test/Utilities/FileSystem/QGCFileHelperTest.cc`

- **Status:** modified upstream file
- **Commits:** `3c8b50099` fix(Utilities): read Windows drive paths as paths, not URLs
- **What changed:** `_testToLocalPathPlainPaths()` checks that `C:/Users/test/file.txt` and `C:\Users\test\file.txt`
  come back unchanged, and `_testIsLocalPath()` that both are local.
- **Why:** they fail without the fix in `QGCFileHelper.cc` on every system, not only on Windows.
- **Re-apply on conflict:** add the four checks to upstream's two functions.
- **Tests:** itself.

### `src/Utilities/Compression/QGClibarchive.cc`

- **Status:** modified upstream file
- **Commits:** `2723fb5e0` fix(Compression): give libarchive wide paths on Windows
- **What changed:** on Windows (`#ifdef Q_OS_WIN`), the extraction loop sets each entry's output path with
  `archive_entry_copy_pathname_w(entry, outputPath.toStdWString().c_str())` instead of
  `archive_entry_set_pathname(entry, outputPath.toUtf8().constData())`, and `openArchiveForReading()` opens a file with
  `archive_read_open_filename_w()` instead of `archive_read_open_filename()` with `toLocal8Bit()`. Other systems keep
  the narrow calls; the result of the open is now held in `opened` for both branches.
- **Why:** on Windows libarchive reads a narrow path in the ANSI code page. The UTF-8 output path put the files of any
  folder with a non-ASCII name in a different folder, with a garbled name, and an archive whose path the ANSI code page
  cannot hold did not open.
- **Re-apply on conflict:** keep upstream's file and put the two `#ifdef Q_OS_WIN` branches back around the calls that
  set the entry path and open the file. Drop them if upstream passes wide or UTF-8 paths itself (its version then passes
  `_testUnicodePaths` and `_testUnicodeArchivePath` on Windows).
- **Tests:** `QGCCompressionTest` (`_testUnicodePaths`, which upstream already had, and the fork's
  `_testUnicodeArchivePath`), both failing on Windows without the fix.

### `test/Utilities/Compression/QGCCompressionTest.h` and `test/Utilities/Compression/QGCCompressionTest.cc`

- **Status:** modified upstream file
- **Commits:** `e26b67b1b` test: make upstream tests pass on Windows and in other locales; `2723fb5e0` fix(Compression):
  give libarchive wide paths on Windows
- **What changed:** a new slot, `_testUnicodeArchivePath()`, declared after `_testUnicodePaths()`: it copies
  `:/unittest/manifest.json.zip` into a folder named `日本語_café` and extracts it from there.
  `_testExtractArchiveToSymlinkedOutputPath()` skips itself on Windows (`#ifdef Q_OS_WIN`, `QSKIP`).
- **Why:** upstream's tests extract only from Qt resources, which the code reads into memory, so none opened an archive
  by a file name that the ANSI code page cannot hold. On Windows `QFile::link()` makes a `.lnk` shortcut, which is no
  directory symlink, so the symlink test failed its `isSymLink()` check instead of reaching its own skip.
- **Re-apply on conflict:** add the slot and its function after `_testUnicodePaths()`, and the skip at the start of the
  symlink test.
- **Tests:** itself.

### `cmake/Helpers.cmake`

- **Status:** modified upstream file
- **Commits:** `500155cb4` fix(cmake): stop rewriting the Windows launcher scripts on every configure
- **What changed:** the Windows bodies of `moccache-stats.cmd` (`_qgc_write_moccache_stats_script()`),
  `moccache-launcher.cmd` (`qgc_config_moccache()`) and `rcc-launcher.cmd` (`qgc_config_rcc_launcher()`) end their lines
  with `\n` instead of `\r\n`, and the comment above `_qgc_write_if_changed()` says why.
- **Why:** on Windows `file(WRITE)` writes each LF as CRLF and `file(READ)` reads CRLF back as LF, so content with
  `\r\n` was written as CR CR LF, never compared equal and was rewritten on every configure, which made AUTOMOC re-moc
  every target (`CMake.MoccacheLauncherStable` failed on Windows). Existing build folders keep their CR CR LF scripts,
  which now compare equal. With stable scripts AUTOMOC no longer runs at every configure, so, as upstream's build
  already does on Linux, it misses a `Q_OBJECT` header that the `CMakeLists.txt` of a subfolder adds to a target made
  elsewhere (a new test in `test/QmlControls` for `QGCUnitTests`): the link then fails on the new class's
  `metaObject`, `qt_metacast` and `qt_metacall`. Delete `build\Windows-debug\test\QGCUnitTests_autogen\timestamp` and
  build again.
- **Re-apply on conflict:** keep upstream's file and replace every `\r\n` in the `string(APPEND _body ...)` and
  `string(APPEND _wrapper ...)` lines of the Windows branches with `\n`; upstream may have added lines of its own with
  `\r\n`.
- **Tests:** `CMake.MoccacheLauncherStable` (configures a fixture twice and compares the scripts' mtimes).

### `cmake/tests/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `06feb8bfc` test(cmake): make the module contract tests pass on Windows
- **What changed:** `CMake.CoverageProjectTargets`, `CMake.CoverageCleanWithoutGcovr` and
  `CMake.SanitizerProjectTargets` are registered only when `CMAKE_CXX_COMPILER_ID` matches `GNU|Clang`.
  `CMake.CoverageReleaseRequest` and `CMake.SanitizerReleaseRequest` left the `_qgc_expected_failure_cases` list: two
  `qgc_add_expected_failure_test()` calls after its loop register them only when the build's generator is single-config
  (`GENERATOR_IS_MULTI_CONFIG`), and pass `-DCONFIGURE_ARGUMENT=-G${CMAKE_GENERATOR}` so the fixture uses that
  generator.
- **Why:** `Coverage.cmake` and `Sanitizers.cmake` instrument only GCC and Clang (on MSVC the first returns before it
  defines `qgc_apply_coverage_to_target()` and `coverage-clean`, the second stops with an error), and they check the
  build type only under single-config generators, while the fixture was configured with the platform's default
  generator, Visual Studio on Windows. All five failed on a Windows MSVC build.
- **Re-apply on conflict:** upstream added `AutogenProjectTargets*` tests next to the gated lines and
  `PythonVenvMissingUv` to the list: keep those, wrap the three registrations in the same `if()`, remove the two
  release-request rows from the list and add the two calls after the loop.
- **Tests:** itself; `ctest -L CMake` passes on a Windows Ninja build (88 tests, one skipped).

### `cmake/tests/fixtures/ModuleContracts/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `06feb8bfc` test(cmake): make the module contract tests pass on Windows
- **What changed:** the `python-venv-stale-cache` case unsets `ENV{QGC_PYTHON_ENV}` before it includes
  `PythonVenv.cmake`.
- **Why:** with that variable naming an existing venv (as the Windows guide and upstream's Vagrant setup do), the
  module pinned the interpreter again after clearing the stale entries, and `CMake.PythonVenvStaleCache` failed.
- **Re-apply on conflict:** add the `unset()` before the `include()` of that case; upstream rewrote `PythonVenv.cmake`
  but kept the case.
- **Tests:** `CMake.PythonVenvStaleCache`.

### `cmake/QGCTest.cmake`

- **Status:** modified upstream file
- **Commits:** `8fd2df775` test: scale the explicit test timeouts in MSVC Debug builds
- **What changed:** in `add_qgc_test()`, an explicit `TIMEOUT` is multiplied by `QGC_TEST_TIMEOUT_SCALE` when that
  variable is greater than 1 (`math(EXPR ...)`). Only `test/CMakeLists.txt` sets it (below).
- **Why:** see the next entry.
- **Re-apply on conflict:** add the three lines back after `set(_timeout ${ARG_TIMEOUT})`.
- **Tests:** `ctest --test-dir build\Windows-debug -C Debug --show-only=json-v1 -R '^TopLevelViewsTest$'` shows its
  `TIMEOUT` of 360 in a Windows Debug build.

### `test/CMakeLists.txt` and `test/README.md`

- **Status:** modified upstream file
- **Commits:** `9e7a026b2` test: give Unit tests 300 s in MSVC Debug builds; `8fd2df775` test: scale the explicit test
  timeouts in MSVC Debug builds; `1f528e8ec` test: give MSVC Debug builds the longer test timeouts
- **What changed:** the block that raises the CTest timeouts for sanitizer builds (to at least 180/360/540/270 s, and
  `QGC_TEST_TIMEOUT_EXTENDED` to 360 s) also applies when `MSVC AND CMAKE_BUILD_TYPE STREQUAL "Debug"`, and its comment
  names the MSVC debug runtime. After it, an MSVC Debug build sets `QGC_TEST_TIMEOUT_SCALE` to 3, which
  `add_qgc_test()` applies to every explicit `TIMEOUT`, puts `QGC_TEST_TIMEOUT_EXTENDED` back to 180 s, which that
  factor makes 540 s, and raises the `Unit` tier to 300 s. `test/README.md` says so in "CTest Labels & Timeouts".
- **Why:** with the MSVC debug runtime (checked iterators, debug heap) and Qt's debug DLLs, `JsonResourceAuditTest` took
  158 s alone against its 60 s `Unit` timeout and `MissionCommandTreeEditorTest` 185 s against 180 s. The UI tests set
  their own `TIMEOUT`, which the tiers do not reach: `TopLevelViewsTest` took 118 s of its 120 s under ctest with
  `-j 3`. The factor 3 is the one by which the tiers grow (60 to 180 s for `Unit`). `JsonResourceAuditTest` then
  timed out at 180 s in the full suite with `-j 4`, hence the 300 s for `Unit`.
- **Re-apply on conflict:** add the `OR (MSVC AND CMAKE_BUILD_TYPE STREQUAL "Debug")` condition and the comment to
  upstream's block, the `if(MSVC AND CMAKE_BUILD_TYPE STREQUAL "Debug")` block after it, and the README phrases. A build
  folder keeps its cached timeouts until it reconfigures.
- **Tests:** the full suite of section 8 of the main guide on a Windows Debug build.

### `test/Utilities/Logging/LoggingQmlBindingTest.cc`

- **Status:** modified upstream file
- **Commits:** `7584bab67` test(Logging): put the test entry straight into the log model
- **What changed:** the file is upstream's version at `19e4246b2` (2026-11-12, after the baseline):
  `_modelReceivesEntries()` enqueues an entry made with `LogTestHelpers::makeEntry()` into the model instead of logging
  a warning, and waits `TestTimeout::shortMs()` instead of 500 ms; the file includes `LogTestHelpers.h` instead of
  `QGCLoggingCategory.h` and no longer defines `LoggingQmlBindingTestLog`.
- **Why:** QTest replaces LogManager's message handler while a test runs, so the warning never reached the model. The
  old test passed only when a log entry from the application's startup reached the model after it read the count; in
  the full suite on Windows it found that entry already there and failed (5 of 20 runs under load).
- **Re-apply on conflict:** take upstream's file; it is the same.
- **Tests:** itself.

### `test/Comms/LinkManagerTest.cc`

- **Status:** modified upstream file
- **Commits:** `e26b67b1b` test: make upstream tests pass on Windows and in other locales
- **What changed:** `_expectUdpBindFailureLogs()` expects `AddressInUseError|SocketAccessError` instead of
  `AddressInUseError`.
- **Why:** the test holds the port with `QAbstractSocket::DontShareAddress`, exclusive use on Windows, so the link's
  bind fails there with `SocketAccessError` ("The address is protected").
- **Re-apply on conflict:** widen the same pattern in upstream's `_expectUdpBindFailureLogs()`; upstream added many
  tests to this file but kept that function.
- **Tests:** itself (`_testUdpBindFailureDisconnects`, `_testUdpAutoConnectBindFailureReusesConfig`).

### `test/Comms/Bluetooth/BluetoothWorkerTest.cc`

- **Status:** modified upstream file
- **Commits:** `e26b67b1b` test: make upstream tests pass on Windows and in other locales
- **What changed:** `init()` also ignores the `qt.bluetooth.windows` warning "Invalid/null remote device address",
  after the `qt.bluetooth.darwin` line.
- **Why:** the Windows Bluetooth backend logs it when a worker connects without a device, like the BlueZ and Darwin
  warnings that `init()` already ignores.
- **Re-apply on conflict:** add the `ignoreLogMessage` call after upstream's `qt.bluetooth.darwin` one; upstream
  extended the BlueZ pattern just above it.
- **Tests:** itself (`_testConnectWhileConnectedWarns`).

### `test/GPS/NTRIP/HTTP/NTRIPHttpSessionTest.cc`

- **Status:** modified upstream file
- **Commits:** `e26b67b1b` test: make upstream tests pass on Windows and in other locales
- **What changed:** `_retireFromDeliveryDetachesOwner()` waits for the request (`connection->waitForRequest()`) before
  the caster writes its response and closes, as `_responseEndsWithFinished()` does.
- **Why:** a socket closed with an unread request resets the connection, and on Windows the client then loses the
  response it had not read yet, so the test never saw the body.
- **Re-apply on conflict:** add the `QVERIFY(!connection->waitForRequest().isEmpty())` line after the connection
  check.
- **Tests:** itself.

### `test/GPS/Core/Protocols/GPSProtocolRuntimeTest.cc`

- **Status:** modified upstream file
- **Commits:** `e26b67b1b` test: make upstream tests pass on Windows and in other locales
- **What changed:** in `_steadyStateDecodeDoesNotAllocate()`, the check `QCOMPARE(allocations.calls, size_t{0})` is
  compiled only when `_ITERATOR_DEBUG_LEVEL` is undefined or 0.
- **Why:** MSVC's checked iterators (on in Debug) give each standard container a 16-byte proxy on the heap: the decode
  loop made 2000 allocations of 16 bytes, two per epoch, that a Release or GCC build does not make.
- **Re-apply on conflict:** wrap upstream's allocation check in the same `#if`.
- **Tests:** itself.

### `test/Utilities/Platform/PlatformTest.cc`

- **Status:** modified upstream file
- **Commits:** `e26b67b1b` test: make upstream tests pass on Windows and in other locales
- **What changed:** `_testInitializeSetsUnitTestEnvironment()` also saves and clears `QT_WIN_DEBUG_CONSOLE`, checks
  `QT_ASSUME_STDERR_HAS_CONSOLE` and `QT_FORCE_STDERR_LOGGING` only on Unix outside Android, and checks
  `QT_WIN_DEBUG_CONSOLE` = `attach` on Windows.
- **Why:** `Platform::initialize()` sets the two stderr variables only under `Q_OS_UNIX` and sets
  `QT_WIN_DEBUG_CONSOLE` on Windows; the test expected the Unix variables everywhere.
- **Re-apply on conflict:** put the same `#if`/`#elif` around upstream's checks if `Platform.cc` still splits them so.
- **Tests:** itself.

### `test/VideoManager/VideoManagerTest.cc`

- **Status:** modified upstream file
- **Commits:** `e26b67b1b` test: make upstream tests pass on Windows and in other locales
- **What changed:** `_testStreamStatsReachQml()` expects
  `QStringLiteral("1:05, %1").arg(QGC::bigSizeToString(2 * 1024 * 1024))` instead of `1:05, 2.0MB`, and the file
  includes `QGCFormat.h`.
- **Why:** `bigSizeToString()` uses the locale's decimal separator, so a Portuguese system shows `2,0MB`;
  `GPSCorrectionsPanelTest` already builds its expected text the same way.
- **Re-apply on conflict:** upstream moved this check to `test/VideoManager/Qml/VideoQmlTest.cc` (still `2.0MB` at
  `upstream/master` of 2026-12-02): take upstream's files and make the same change in the moved check.
- **Tests:** itself.

### `test/FactSystem/ParameterManagerTest.cc`

- **Status:** modified upstream file
- **Commits:** `e26b67b1b` test: make upstream tests pass on Windows and in other locales
- **What changed:** `_requestListNoResponse()` waits until the MockLink has received a `PARAM_REQUEST_LIST`
  (`receivedMavlinkMessageCount()`, up to `TestTimeout::mediumMs()`) before it gives the retries their bound
  (`ParameterManager::kTestMaxInitialRequestTimeMs`).
- **Why:** the bound started when the vehicle appeared, but the initial connect requests the component information
  first, which took 2.4 s in the Windows Debug build, and the retries alone need most of the 3.5 s.
- **Re-apply on conflict:** upstream rewrote this test after the baseline: it steps a manual scheduler and waits for
  each `PARAM_REQUEST_LIST` itself. Take upstream's version and drop the fork's change.
- **Tests:** itself (shard `ParameterManagerTest.2`).

### `test/QmlControls/QGCFlickableScrollIndicatorTest.h` and `test/QmlControls/QGCFlickableScrollIndicatorTest.cc`

- **Status:** added by the fork
- **Commits:** `ff42af5ff` fix(QmlControls): keep scroll indicators finite with empty content
- **Purpose:** tests `src/QmlControls/QGCFlickableScrollIndicator.qml` (see
  [planning-and-tools.md](planning-and-tools.md)) in a `QGCListView` of 200 × 100 whose rows are 50 high.
  `_emptyListKeepsFiniteGeometry_test()`: with no rows, both indicators have a finite position and size and stay
  hidden. `_verticalThumbScalesWithContent_test()`: with four rows, the vertical indicator shows, 50 high, at the top.
- **Why:** the first test fails without the fix on every system, not only with Qt's debug build; the second keeps the
  normal case as it was.
- **Registered in / depends on:** `target_sources` and `add_qgc_test(QGCFlickableScrollIndicatorTest LABELS Unit)` in
  `test/QmlControls/CMakeLists.txt`, and `UT_REGISTER_TEST(..., TestLabel::Unit)`. Like `QGCCheckBoxSliderTest`, it
  loads `QGroundControl.Controls` from `qrc:/qml`. It creates the `ScreenTools` singleton before the list, as the app
  does: created inside the size binding of an indicator, `ScreenTools` changes the font size that binding reads, and
  Qt reports a binding loop.
- **Tests:** itself.

### `test/QmlControls/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `ff42af5ff` fix(QmlControls): keep scroll indicators finite with empty content
- **What changed:** `QGCFlickableScrollIndicatorTest.cc` and `QGCFlickableScrollIndicatorTest.h` in `target_sources`
  after `QGCCheckBoxSliderTest.h`, and `add_qgc_test(QGCFlickableScrollIndicatorTest LABELS Unit)` after the line of
  `QGCCheckBoxSliderTest`.
- **Why:** builds and registers the test above.
- **Re-apply on conflict:** add the three lines back next to those of `QGCCheckBoxSliderTest`.
- **Tests:** `ctest --test-dir build\Windows-debug -C Debug -N -R QGCFlickableScrollIndicatorTest` lists the test.

## Repository files

### `AGENTS.md`

- **Status:** modified upstream file
- **Commits:** `fd1755972` docs(beswarm): add the merge guide entry point and the AGENTS.md rule
- **What changed:** adds the section `## BeSwarm Fork` at the end of the file, after upstream's closing "**Key
  Principle**" line: every change to something the fork added or changed also updates `docs/beswarm/`, its entry in the
  merge guide and, when users see it, the developer guide `docs/beswarm/guia-do-desenvolvedor.md` and its screenshots.
- **Why:** keeps the two guides current; `CLAUDE.md` is `@AGENTS.md`, so the rule reaches every agent.
- **Re-apply on conflict:** take upstream's text and append the section again:
  `git show master:AGENTS.md | sed -n '/^## BeSwarm Fork/,$p'` prints it. Keep it last, and keep its paths in step
  with `docs/beswarm`.
- **Tests:** none; markdownlint through `just lint`.

### `.typos.toml`

- **Status:** modified upstream file
- **Commits:** `2ac1a66f6` docs(beswarm): settle the open notes of the documentation review;
  `08a30491b` docs: fix the lint environment and the lint findings of the fleet plan
- **What changed:** adds `"docs/superpowers/",` and `"docs/beswarm/guia-do-desenvolvedor.md",` with the comment
  `# Portuguese plans and guides` at the end of `extend-exclude` in `[files]`, after `"docs/uk/",`.
- **Why:** the plans, designs and guides in `docs/superpowers` and the developer guide are in Portuguese, whose common
  words the English spell checker flags as misspelled English ones.
- **Re-apply on conflict:** keep upstream's file and add the three lines back to `extend-exclude`. The merge guide also
  relies on upstream's `"\\b[0-9a-fA-F]{16,}\\b"` in `extend-ignore-identifiers-re`: the hashes that `typos` flags in
  their 9-character form are written with 16 characters. If upstream drops that pattern, those hashes fail the lint.
- **Tests:** the `typos` pre-commit hook.

## Documentation

Nothing under `docs/beswarm/` or `docs/superpowers/` exists upstream, so a merge cannot conflict there; but the guides
describe code, so they go stale when the fork or upstream changes it. Section 9 of the main guide says how to keep
them current.

### `docs/beswarm/MERGE-GUIDE.md`

- **Status:** added by the fork
- **Commits:** the QPainterPath commit `test(QmlUITests): ignore the QPainterPath NaN warning on screen too`;
  `b03d034a2` docs(beswarm): record which UI tests pass under ctest; `9e7a026b2` test: give Unit tests 300 s in MSVC
  Debug builds; `2dfa2e06e` test(QmlUITests): ignore the benign warnings of offscreen UI tests; `79e919347` fix(fleet):
  open fleet windows no further left or up than the main window; `26bff8824` fix(FlyView): keep the proximity radar
  transforms finite; `7103b503d` docs(beswarm): record the UI tests under ctest in the merge guide; `8fd2df775` test:
  scale the explicit test timeouts in MSVC Debug builds; `7e76ccde3` test(QmlUITests): scroll the Video sections into
  view before clicking; `ff42af5ff` fix(QmlControls): keep scroll indicators finite with empty content; `df537a830`
  docs(beswarm): refresh the Windows test run of the merge guide; `7584bab67` test(Logging): put the test entry straight
  into the log model; `1f528e8ec` test: give MSVC Debug builds the longer test timeouts; `06feb8bfc` test(cmake): make
  the module contract tests pass on Windows; `e26b67b1b` test: make upstream tests pass on Windows and in other locales;
  `500155cb4` fix(cmake): stop rewriting the Windows launcher scripts on every configure; `2723fb5e0` fix(Compression):
  give libarchive wide paths on Windows; `3c8b50099` fix(Utilities): read Windows drive paths as paths, not URLs;
  `01f5c8baf` docs(beswarm): take the screenshots over swisstopo maps; `2ac1a66f6` docs(beswarm): settle the open notes
  of the documentation review; `bd9fb93bd` fix(flyview): give the fleet panel the right column when the multi-vehicle
  panel is off; `60a2ec94c` fix(fleet): show the whole compare title and line up the Fleet logs titles; `122505dc4`
  fix(fleet): keep compare titles and drone names in their columns; `f187e9e36` docs(beswarm): fix what the final review
  found; `66d9ffdb5` docs(beswarm): index every fork file in the merge guide; `fd1755972` docs(beswarm): add the merge
  guide entry point and the AGENTS.md rule
- **Purpose:** the entry point of the merge guide: the fork and its baseline (`6eb58f084`), the remotes, the four area
  files and their path patterns, the entry format, the merge procedure, the conflict hotspots, the registration points,
  the branding checklist, the verification after a merge, the upkeep with the coverage check, and the file index.
- **Why:** the merge of upstream into the fork is done by agents that need, file by file, what the fork changed and how
  to bring it back.
- **Registered in / depends on:** named by the `## BeSwarm Fork` section of `AGENTS.md`. After a merge the baseline
  hash in it (and everywhere in `docs/beswarm`) moves to the new merge base.
- **Tests:** none; markdownlint and typos through `just lint`, and its coverage check (section 9).

### The area files of the merge guide

Files: `docs/beswarm/merge-guide/vehicle.md`, `docs/beswarm/merge-guide/views.md`,
`docs/beswarm/merge-guide/planning-and-tools.md`, `docs/beswarm/merge-guide/platform-and-build.md`.

- **Status:** added by the fork
- **Commits:**
  - `vehicle.md`: `df537a830` docs(beswarm): refresh the Windows test run of the merge guide; `e26b67b1b` test: make
    upstream tests pass on Windows and in other locales; `2ac1a66f6` docs(beswarm): settle the open notes of the
    documentation review; `f187e9e36` docs(beswarm): fix what the final review found; `c5abdf217` docs(beswarm):
    document the vehicle files for upstream merges
  - `views.md`: the QPainterPath commit `test(QmlUITests): ignore the QPainterPath NaN warning on screen too`;
    `b03d034a2` docs(beswarm): record which UI tests pass under ctest; `2dfa2e06e` test(QmlUITests): ignore the benign
    warnings of offscreen UI tests; `79e919347` fix(fleet): open fleet windows no further left or up than the main
    window; `26bff8824` fix(FlyView): keep the proximity radar transforms finite; `7103b503d` docs(beswarm): record the
    UI tests under ctest in the merge guide; `7e76ccde3` test(QmlUITests): scroll the Video sections into view before
    clicking; `df537a830` docs(beswarm): refresh the Windows test run of the merge guide; `01f5c8baf` docs(beswarm):
    take the screenshots over swisstopo maps; `2ac1a66f6` docs(beswarm): settle the open notes of the documentation
    review; `bd9fb93bd` fix(flyview): give the fleet panel the right column when the multi-vehicle panel is off;
    `60a2ec94c` fix(fleet): show the whole compare title and line up the Fleet logs titles; `122505dc4` fix(fleet): keep
    compare titles and drone names in their columns; `f187e9e36` docs(beswarm): fix what the final review found;
    `66d9ffdb5` docs(beswarm): index every fork file in the merge guide; `a7c4f82ed` docs(beswarm): document the view
    files for upstream merges
  - `planning-and-tools.md`: `7103b503d` docs(beswarm): record the UI tests under ctest in the merge guide; `ff42af5ff`
    fix(QmlControls): keep scroll indicators finite with empty content; `2ac1a66f6` docs(beswarm): settle the open notes
    of the documentation review; `60a2ec94c` fix(fleet): show the whole compare title and line up the Fleet logs titles;
    `122505dc4` fix(fleet): keep compare titles and drone names in their columns; `f187e9e36` docs(beswarm): fix what
    the final review found; `262a9b99c` docs(beswarm): document the planning and tool files for upstream merges
  - `platform-and-build.md`: the QPainterPath commit `test(QmlUITests): ignore the QPainterPath NaN warning on screen
    too`; `b03d034a2` docs(beswarm): record which UI tests pass under ctest; `9e7a026b2` test: give Unit tests 300 s in
    MSVC Debug builds; `7103b503d` docs(beswarm): record the UI tests under ctest in the merge guide; `8fd2df775` test:
    scale the explicit test timeouts in MSVC Debug builds; `ff42af5ff` fix(QmlControls): keep scroll indicators finite
    with empty content; `df537a830` docs(beswarm): refresh the Windows test run of the merge guide; `7584bab67`
    test(Logging): put the test entry straight into the log model; `1f528e8ec` test: give MSVC Debug builds the longer
    test timeouts; `06feb8bfc` test(cmake): make the module contract tests pass on Windows; `e26b67b1b` test: make
    upstream tests pass on Windows and in other locales; `500155cb4` fix(cmake): stop rewriting the Windows launcher
    scripts on every configure; `2723fb5e0` fix(Compression): give libarchive wide paths on Windows; `3c8b50099`
    fix(Utilities): read Windows drive paths as paths, not URLs; `01f5c8baf` docs(beswarm): take the screenshots over
    swisstopo maps; `2ac1a66f6` docs(beswarm): settle the open notes of the documentation review; `122505dc4`
    fix(fleet): keep compare titles and drone names in their columns; `f187e9e36` docs(beswarm): fix what the final
    review found; `66d9ffdb5` docs(beswarm): index every fork file in the merge guide; `85d0585b3` docs(beswarm):
    document the platform and build files for upstream merges
- **Purpose:** one entry per fork file, in the format of section 1 of the main guide; a file belongs to the first area
  whose pattern matches its path (`^(src|test)/Vehicle/`, then
  `^src/(FlyView|FleetView|FlightMap|Toolbar|MainWindow)/|^test/QmlUITests/`, then
  `^src/(MissionManager|PlanView|QmlControls|AnalyzeView|AppSettings|Settings)/|^test/MissionManager/`, then every
  other path in this file). Each opens with a summary of its area.
- **Why:** four files of manageable size that an agent can read one at a time.
- **Registered in / depends on:** linked from section 1 of `MERGE-GUIDE.md`; section 9 checks that every fork file has
  an entry in its area file.
- **Tests:** none; markdownlint and typos through `just lint`, and the coverage check.

### `docs/beswarm/guia-do-desenvolvedor.md`

- **Status:** added by the fork
- **Commits:** `b03d034a2` docs(beswarm): record which UI tests pass under ctest; `7103b503d` docs(beswarm): record the
  UI tests under ctest in the merge guide; `01f5c8baf` docs(beswarm): take the screenshots over swisstopo maps;
  `2ac1a66f6` docs(beswarm): settle the open notes of the documentation review; `bd9fb93bd` fix(flyview): give the fleet
  panel the right column when the multi-vehicle panel is off; `f187e9e36` docs(beswarm): fix what the final review
  found; `e649b1550` docs(beswarm): add the developer guide with screenshots
- **Purpose:** the developer guide, in Portuguese, for the team that flies and tests the fleet and also changes the code
  and builds the packages: what the fork is, each screen and feature it adds with its screenshots and where it lives in
  the code, and how to build, test with MockLink vehicles, package and take the screenshots again.
- **Why:** the merge guide is written for merging; this guide is for using and changing the fork.
- **Registered in / depends on:** shows the images of `docs/beswarm/imagens/` by relative path and points to
  `docs/superpowers/guides/windows-build-e-migracao.md`, `deploy/beswarm/README.md` and `deploy/beswarm/sbc/README.md`
  instead of repeating them. The `## BeSwarm Fork` section of `AGENTS.md` asks every change users see to update it.
- **Tests:** none; markdownlint through `just lint` (`.typos.toml` keeps it out of the spell check). When a merge
  changes a fork screen, check the guide against the running app.

### Screenshots of the developer guide

Files: `docs/beswarm/imagens/01-menu-principal.png`, `docs/beswarm/imagens/02-painel-solo.png`,
`docs/beswarm/imagens/03-mapa-cores.png`, `docs/beswarm/imagens/04-painel-opcoes.png`,
`docs/beswarm/imagens/05-painel-grupos.png`, `docs/beswarm/imagens/06-painel-sbc.png`,
`docs/beswarm/imagens/07-painel-motivos-armar.png`, `docs/beswarm/imagens/08-fleet-goNoGo.png`,
`docs/beswarm/imagens/09-fleet-messages.png`, `docs/beswarm/imagens/10-painel-mavsysid-repetido.png`,
`docs/beswarm/imagens/11-fleet-parameters.png`, `docs/beswarm/imagens/12-parametros-comparar.png`,
`docs/beswarm/imagens/13-parametros-definir-em-todos.png`, `docs/beswarm/imagens/14-fleet-parameterProfiles.png`,
`docs/beswarm/imagens/15-config-beswarm-fleet.png`, `docs/beswarm/imagens/16-config-beswarm-fleet-proximidade.png`,
`docs/beswarm/imagens/17-config-fly-view.png`, `docs/beswarm/imagens/18-fleet-fleetSettings.png`,
`docs/beswarm/imagens/19-fleet-restartAll.png`, `docs/beswarm/imagens/20-fleet-fleetMission.png`,
`docs/beswarm/imagens/21-plan-fleet-mission.png`, `docs/beswarm/imagens/22-plan-bloqueio.png`,
`docs/beswarm/imagens/23-fleet-fenceRally.png`, `docs/beswarm/imagens/24-plan-fence-rally.png`,
`docs/beswarm/imagens/25-painel-confirmacao.png`, `docs/beswarm/imagens/26-painel-voando-cards.png`,
`docs/beswarm/imagens/27-painel-voando-tabela.png`, `docs/beswarm/imagens/28-painel-720p.png`,
`docs/beswarm/imagens/29-painel-modo-para-todos.png`, `docs/beswarm/imagens/30-fleet-flightStatus.png`,
`docs/beswarm/imagens/31-proximidade.png`, `docs/beswarm/imagens/32-fim-de-voo.png`,
`docs/beswarm/imagens/33-fleet-flightSummary-tabela.png`,
`docs/beswarm/imagens/34-fleet-flightSummary-linha-do-tempo.png`, `docs/beswarm/imagens/35-fleet-operatorLog.png`,
`docs/beswarm/imagens/36-fleet-fleetLogs.png`.

- **Status:** added by the fork
- **Commits:** `01f5c8baf` docs(beswarm): take the screenshots over swisstopo maps (all 36 images, over the
  swisstopo map); `122505dc4` fix(fleet): keep compare titles and drone names in their columns (took
  `docs/beswarm/imagens/12-parametros-comparar.png` and `docs/beswarm/imagens/36-fleet-fleetLogs.png` again);
  `346a41b8e` test(docs): add the BeSwarm docs screenshot tour
- **Purpose:** the 36 images of the developer guide, named `NN-<slug>.png`, where `NN` is the slug's position in the
  tour's list `kDocsTourScreens`, a fixed order that is neither the order of the guide nor the order the tour takes them
  in; new screens are appended at the end so existing file names keep their numbers. They are RGB PNGs of the app with
  two ArduCopter MockLink vehicles, one image pixel per window point: the window is 1600×900 (1280×720 for
  `28-painel-720p.png`), small subjects are cropped (popups and menus with the fleet panel, dialogs to their box, the
  map icons to 560×360), the Go / No-Go board is resized to `kDocsTourBoardSize` (1300×320) before the grab, and the
  Messages, Operator log and Fleet logs windows are taken at their own size. The map is the grey swissTLM3D map of
  swisstopo, open data published with the credit "© swisstopo" (the guide gives it), when the tour can download it, else
  the simulator's tiles. Together they stay within the 15 MB budget: `du -ch docs/beswarm/imagens/*.png | tail -1`
  prints `14M` (the detailed swisstopo map takes about twice the bytes of the earlier Bing road map, which kept them
  under 10 MB).
- **Why:** the developer guide shows each fork screen as the committed code draws it.
- **Registered in / depends on:** made by `BeSwarmDocsTourUITest` ([views.md](views.md)), whose list of slugs is
  `kDocsTourScreens`. Run it on screen, on Windows (it skips itself on other systems), with `BESWARM_DOCS_SHOTS_DIR`
  set to this folder (section 9 of the main guide). It checks its save folder `C:\BeSwarmDocsTour` first and fails,
  deleting nothing, when an earlier run left it; then it deletes the old `NN-*.png` in this folder and writes only the
  images: its notes, `tour-notes.txt` and `tour-log.txt`, go to `%TEMP%\BeSwarmDocsTour-notes`, so there is nothing to
  move out of this folder before a commit.
  The guide `docs/beswarm/guia-do-desenvolvedor.md` cites every image.
- **Tests:** `BeSwarmDocsTourUITest` fails when a screen cannot be reached or is not captured.

### `docs/superpowers/guides/windows-build-e-migracao.md`

- **Status:** added by the fork
- **Commits:** `db1bed872` docs: add Windows build and migration guide with design and plan
- **Purpose:** the Windows build guide, in Portuguese: the versions and tools (Visual Studio 2022 Build Tools, Qt 6.12.0
  `msvc2022_64`, GStreamer, CMake, Ninja, uv and Python), long paths, the tools venv, building inside the Visual Studio
  developer shell, running the executable with the Qt and GStreamer DLLs on `PATH`, and moving the code and the setup
  to another computer.
- **Why:** the Windows build needs steps that upstream's documentation does not cover for this machine.
- **Registered in / depends on:** cited by section 8 of the main guide and by `deploy/beswarm/README.md`. Update it
  when upstream changes the Qt version (`.github/build-config.json`) or the presets.
- **Tests:** none; `docs/superpowers/` is outside the `typos` check (`.typos.toml`) but markdownlint checks it.

### Plans and designs in `docs/superpowers`

- **Status:** added by the fork
- **Files, commits and topics:**
  - `docs/superpowers/plans/2026-11-09-beswarm-branding.md` (`d134eab1d` docs: add the BeSwarm Vehicle GS rebranding
    plan): the display name, the logos, the icons and the Portuguese strings.
  - `docs/superpowers/plans/2026-11-09-windows-rebuild.md` and
    `docs/superpowers/specs/2026-11-09-windows-rebuild-design.md` (`db1bed872` docs: add Windows build and migration
    guide with design and plan): the Windows rebuild and its guide.
  - `docs/superpowers/plans/2026-11-20-beswarm-linux-e-painel-frota.md` (`08a30491b` docs: fix the lint environment and
    the lint findings of the fleet plan; `f68b35c7a` docs: add the BeSwarm Linux build and fleet panel plan): the
    AppImage built in WSL and the first fleet panel (RTL and LAND for all).
  - `docs/superpowers/plans/2026-11-23-beswarm-acoes-da-frota.md` (`1f1dbe32ad100df2` docs: add the BeSwarm fleet
    actions plan): the central confirmation, the resend "X times every Y s", TAKEOFF ALL and REBOOT ALL.
  - `docs/superpowers/plans/2026-11-30-beswarm-frota-multiveiculo.md` (`9a68e32f1` docs: plan the fleet tlog copy and
    SBC-recorded bin logs; `2e8a8251b` docs: add phase 2 of the fleet plan: SBC, colors, go/no-go and more;
    `e306d9a7d` docs: update the fleet plan for ArduPilot 4.7 and the chosen screens; `760fc134a` docs: add the BeSwarm
    fleet multi-vehicle plan): the multi-vehicle fleet for ArduPilot 4.7 or newer, from the per-vehicle speech to the
    SBC, the colors, Go / No-Go, the parameter profiles, fence and rally, and the logs after the flight.
  - `docs/superpowers/plans/2026-12-01-beswarm-tela-fleet.md` and
    `docs/superpowers/specs/2026-12-01-beswarm-tela-fleet-design.md` (`5f9673161` docs(fleet): record the rules the
    final fixes added; `1916cb20e` docs(fleet): record the comm-lost outcomes of the fleet commands; `27540e32e` docs:
    design and plan the Fleet view and six fleet features): the Fleet view, HOLD ALL, the mode for all, the proximity
    alert, the telemetry table, the fleet mission and the flight summary.
  - `docs/superpowers/plans/2026-12-02-beswarm-cores-no-mapa.md` and
    `docs/superpowers/specs/2026-12-02-beswarm-cores-no-mapa-design.md` (`0cbe3d155` docs: design and plan the fleet
    colors on the map vehicle icons): the fleet colors on the map icons.
  - `docs/superpowers/plans/2026-12-02-beswarm-documentacao.md` and
    `docs/superpowers/specs/2026-12-02-beswarm-documentacao-design.md` (`cecbe0f7a` docs: design and plan the BeSwarm
    fork documentation; for the plan, also `66d9ffdb5` docs(beswarm): index every fork file in the merge guide): this
    documentation (the merge guide, the developer guide and the screenshot test).
- **Purpose:** the designs (`specs/`) and implementation plans (`plans/`), in Portuguese, behind the fork's features,
  named by date. They record the decisions and the rules each feature follows; the code at HEAD is the reference where
  they differ.
- **Why:** they explain why the code is the way it is, which helps to adapt a fork hunk to new upstream code.
- **Registered in / depends on:** nothing; `.typos.toml` excludes `docs/superpowers/` from the spell check.
- **Tests:** none; markdownlint through `just lint`.
