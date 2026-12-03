# BeSwarm merge guide: vehicle area

This file is part of the [BeSwarm upstream merge guide](../MERGE-GUIDE.md). It has one entry for each fork file whose
path matches `^(src|test)/Vehicle/`: 74 files, of which 12 are upstream files the fork modified and 62 are files the
fork added. The entry format, the merge procedure and the verification steps are in the main guide. Each **Commits**
line lists the fork's commits on the file newest first, as `git log --format='%h %s' 6eb58f084..master -- <path>` prints
them. Three hashes are written with 16 characters, `a5daa07237079165`, `d8afb7ba78db041d` and `4beed2962c09364b`: the
lint's spell checker (`typos`) reads letters inside their 9-character form as misspelled words and ignores hex runs of
16 characters or more. Git accepts either length, and a search for the 9-character form still finds them.

## Area summary

The C++ core of the fleet lives in `src/Vehicle`: `BeSwarmFleetSettings`, `VehicleSbc` and the 11 `Fleet*` classes. They
are compiled into the application target through `src/Vehicle/CMakeLists.txt` and reach QML through `QML_ELEMENT`,
`QML_SINGLETON` or `QML_UNCREATABLE` in the application's QML module `QGC`; nothing calls `qmlRegister*`.

The fork changes upstream vehicle code in only these places (section 6 of the main guide lists the same hooks):

- `Vehicle` creates one `VehicleSbc` per connected vehicle (`sbc`) and hands it every MAVLink message and status text
  from component 191 (`MAV_COMP_ID_ONBOARD_COMPUTER`). It keeps the pre-arm failure reasons (`prearmReasons`,
  `prearmReasonsTime`, `runPrearmChecks()`), exposes `firmwareLabel` and `fleetFirmwareSupported` (both ask the firmware
  plugin: `FirmwarePlugin::fleetFirmwareName()` and `fleetFirmwareSupported()`), returns early from `_say()` while the
  vehicle is muted (`audioMuted`), and emits `statusTextLogged` for every message its own message list stores.
- `MultiVehicleManager` owns `FleetMessageModel` (`fleetMessages`) and `FleetDuplicateIdDetector` (`duplicateDetector`),
  keeps the set of muted vehicle ids (`vehicleAudioMuted()`, `setVehicleAudioMuted()`, `setAllVehiclesAudioMuted()`,
  `clearVehicleAudioMutes()`, signal `vehicleAudioMutedChanged`), and creates the `FleetRtlLayers` singleton in
  `init()`.
- `VehicleLinkManager` emits `linkAdded` for the duplicate id detector and speaks through `Vehicle::_say()`, so the
  per-vehicle mute also silences its link messages.
- `VehicleReadiness::takeoffArmFlightMode()` tells `FleetCommandController` which mode the firmware plugin arms the
  vehicle in for a guided takeoff.

Everything else follows the vehicles from outside: through `MultiVehicleManager::instance()->vehicles()`,
`getVehicleById()` and the upstream signals `vehicleAdded` and `vehicleRemoved`, and through upstream `Vehicle` signals
and getters (`armedChanged`, `flightModeChanged`, `underway()`, `vehicleLinkManager()->communicationLost()`, the fact
groups). An upstream rename of one of those breaks the build of the fork classes, which is why each added file's entry
lists what it uses.

| Class | Kind and lifetime | Fed by | Used by |
| --- | --- | --- | --- |
| `VehicleSbc` | one per `Vehicle` (child, `QML_UNCREATABLE`); none on the offline editing vehicle | `Vehicle::_mavlinkMessageReceived()` and `_textMessageReceived()` for component 191 | `FleetGoNoGoModel`, `FleetLogDownloader`, `FlyViewFleetPanel.qml`, `FleetSbcPopup.qml`, `FleetSettingsPage.qml` |
| `FleetMessageModel` | child of `MultiVehicleManager` (`fleetMessages`, `QML_UNCREATABLE`) | `Vehicle::statusTextLogged` of every vehicle | `FleetMessageFilterModel`, `FleetMessagesWindow.qml`, `MainStatusIndicator.qml`, `FlyViewFleetPanel.qml` |
| `FleetMessageFilterModel` | `QML_ELEMENT`, one per message view | `MultiVehicleManager::fleetMessages()` | `FleetMessagesWindow.qml` |
| `FleetDuplicateIdDetector` | child of `MultiVehicleManager` (`duplicateDetector`, `QML_UNCREATABLE`) | `MAVLinkProtocol::messageReceived`, `VehicleLinkManager::linkAdded` | `FleetGoNoGoModel`, `FleetRestartController`, `FlyViewWidgetLayer.qml`, `FlyViewFleetPanel.qml` |
| `FleetCommandController` | `QML_ELEMENT`; one instance in `MainWindow.qml` (`id: fleetCommandController`) | the vehicle list, `FlyViewSettings` (`fleetCommandAttempts`, `fleetCommandIntervalSec`) | `FlyViewFleetPanel.qml`, `FleetConfirmOverlay.qml`, `FleetTelemetryTable.qml`, `FleetFlightStatusPage.qml` |
| `FleetGoNoGoModel` | `QML_ELEMENT`, in `FleetGoNoGoWindow.qml` | the vehicles, `VehicleSbc`, `FleetDuplicateIdDetector`, `FleetParameterProfiles`, `FleetGeoController`, `BeSwarmFleetSettings` | `FleetGoNoGoWindow.qml` |
| `FleetRestartController` | `QML_SINGLETON` built by the QML engine | `LinkManager` | `RestartAllDialog.qml`, `FleetView.qml`, `MainWindow.qml`, `FlyViewFleetPanel.qml` |
| `BeSwarmFleetSettings` | process singleton (`instance()`, `QML_SINGLETON`) | the `QSettings` group `BeSwarmFleet` | the fleet classes and pages in every area |
| `FleetOperatorLog` | process singleton | `record()` from the fleet classes, `recordFromQml()` | `FleetOperatorLogWindow.qml`, `FleetFlightRecorder` |
| `FleetProximityMonitor` | process singleton with a 500 ms timer | position and `altitudeAMSL` of every vehicle | `FleetFlightRecorder`, `FlyViewMap.qml`, `FlyViewGeoMap.qml`, `FleetProximityBanner.qml`, `FleetTelemetryTable.qml` |
| `FleetRtlLayers` | process singleton, created in `MultiVehicleManager::init()` | `vehicleAdded`, `ParameterManager::parametersReadyChanged` | `FlyViewFleetPanel.qml` |
| `FleetFlightRecorder` | process singleton, created when `MainWindow.qml` binds `Connections { target: FleetFlightRecorder }` | the vehicles' signals, `FleetProximityMonitor`, the `FleetOperatorLog` files | `MainWindow.qml`, the `FleetView` pages, `FleetFlightEndedNotice.qml` |
| `FleetFlightLog` | plain C++ class, owned by `FleetFlightRecorder` while a flight lasts | `FleetFlightRecorder` | `FleetFlightRecorder` |

A process singleton is a function-local static created by `instance()` with `QCoreApplication::instance()` as parent;
its static `create(QQmlEngine*, QJSEngine*)` hands the same object to QML with C++ ownership. `FleetRestartController`
is the exception: it has a public constructor and no `instance()`, so the QML engine builds the only one.

`test/Vehicle` holds the C++ tests of these classes and also the tests of four fleet classes from other areas
(`FleetLogDownloader`, `FleetParameterCompareModel`, `FleetParameterController` and `FleetParameterProfiles`).
`FleetTestBase` connects MockLink vehicles for most of them and for `test/MissionManager/FleetGeoControllerTest` and
`FleetMissionControllerTest`. Section 8 of the main guide has the command that runs them all.

## Upstream files modified by the fork

### `src/Vehicle/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `921689031` feat(fleet): add the Fleet view interfaces; `d825993a9` feat(fleet): add the phase 2 fleet
  interfaces; `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces; `98716ff22` feat(fleet): add fleet
  command controller interface and attempts setting
- **What changed:** adds 26 file names to the `PRIVATE` list of `target_sources(${CMAKE_PROJECT_NAME} ...)`, each in
  alphabetical order among upstream's: `BeSwarmFleetSettings.cc`, `BeSwarmFleetSettings.h` and the 22 files of the 11
  `Fleet*` classes (`FleetCommandController` to `FleetRtlLayers`) between `Autotune.h` and `FTPController.cc`, and
  `VehicleSbc.cc`, `VehicleSbc.h` between `VehicleReadiness.h` and `VehicleSigningController.cc`. The one deleted line
  only splits `target_sources(${CMAKE_PROJECT_NAME}` over two lines (`target_sources(` and `${CMAKE_PROJECT_NAME}`).
- **Why:** this list is the whole registration of the fork's vehicle classes: compiled into the application target,
  their `QML_ELEMENT` and `QML_SINGLETON` declarations reach QML through the module `QGC`.
- **Re-apply on conflict:** take upstream's file and its formatting (the two-line split is not needed) and add the 26
  fork file names back to the `PRIVATE` list in alphabetical order.
  `git diff 6eb58f084 master -- src/Vehicle/CMakeLists.txt | grep '^+ '` lists them (with the
  `${CMAKE_PROJECT_NAME}` line of the split, which is not a file); check that each one is in the merged file. If
  upstream moves the vehicle sources to another target (for example a `qt_add_library`), add the fork files to the
  target that compiles `Vehicle.cc`.
- **Tests:** the build; every test of this file covers one of the classes listed here.

### `src/Vehicle/MultiVehicleManager.h`

- **Status:** modified upstream file
- **Commits:** `3fa5c0fd0` style: undo unrelated reformatting in the upstream files; `d825993a9` feat(fleet): add the
  phase 2 fleet interfaces; `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **What changed:** includes `<QtCore/QSet>`; forward-declares `FleetDuplicateIdDetector` and `FleetMessageModel` and
  adds their `Q_MOC_INCLUDE`s; adds the `CONSTANT` properties `fleetMessages` (`FleetMessageModel*`) and
  `duplicateDetector` (`FleetDuplicateIdDetector*`) after `offlineEditingVehicle`, with their getters `fleetMessages()`
  and `duplicateDetector()`; adds `Q_INVOKABLE bool vehicleAudioMuted(quint32 vehicleId) const`,
  `Q_INVOKABLE void setVehicleAudioMuted(quint32 vehicleId, bool muted)`,
  `Q_INVOKABLE void setAllVehiclesAudioMuted(bool muted)` and the plain `void clearVehicleAudioMutes()` before
  `activeVehicle()`; adds the signal `vehicleAudioMutedChanged(quint32 vehicleId, bool muted)` after
  `activeVehicleChanged`; adds the members `_fleetMessages`, `_duplicateDetector` and
  `QSet<quint32> _audioMutedVehicleIds` after `_selectedVehicles`.
- **Why:** the fleet message list, the duplicate id detector and the per-vehicle speech mute must outlive any single
  vehicle and be reachable from QML as `QGroundControl.multiVehicleManager.fleetMessages` and `.duplicateDetector`; the
  mute is kept by vehicle id so that it survives a reconnect of the same `MAV_SYSID`.
- **Re-apply on conflict:** keep upstream's header and add back the include, the two forward declarations, the two
  `Q_MOC_INCLUDE`s, the two `Q_PROPERTY` lines, the getters, the four mute methods, the signal and the three members.
  The commit `3fa5c0fd0` undid reformatting of upstream lines: do not reformat upstream's own declarations. `Vehicle.cc`
  connects to `vehicleAudioMutedChanged` and `FleetRestartController` calls `clearVehicleAudioMutes()`,
  `fleetMessages()` and `duplicateDetector()`, so keep the names.
- **Tests:** `VehicleAudioMuteTest`, `FleetMessageModelTest`, `FleetDuplicateIdDetectorTest`,
  `FleetRestartControllerTest`.

### `src/Vehicle/MultiVehicleManager.cc`

- **Status:** modified upstream file
- **Commits:** `12c286e54` feat(fleet): add fleet targets, staggered takeoff and RTL altitude layers; `d825993a9`
  feat(fleet): add the phase 2 fleet interfaces; `eff8cbe6e` feat(fleet): mute the speech of chosen vehicles;
  `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces; `fb938f343` feat(branding): use the display name in
  user-facing C++ messages
- **What changed:** includes `FleetDuplicateIdDetector.h`, `FleetMessageModel.h`, `FleetRtlLayers.h` and
  `<QtGui/QGuiApplication>`. The constructor initializer list creates `_fleetMessages(new FleetMessageModel(this))` and
  `_duplicateDetector(new FleetDuplicateIdDetector(this))` after `_selectedVehicles`; its parameter is respaced to
  `QObject* parent` (whitespace only). After `instance()` come the bodies of `vehicleAudioMuted()`,
  `setVehicleAudioMuted()` (inserts or removes the id in `_audioMutedVehicleIds` and emits `vehicleAudioMutedChanged`
  only on a change), `setAllVehiclesAudioMuted()` (applies it to the vehicles connected now) and
  `clearVehicleAudioMutes()` (empties the set and emits `false` for each id that was muted). `init()` calls
  `(void) FleetRtlLayers::instance();` after `_gcsHeartbeatTimer->start()`. In `_vehicleHeartbeatInfo()`, the "Warning:
  A vehicle is using the same system id as %1" message takes `QGuiApplication::applicationDisplayName()` instead of
  `QCoreApplication::applicationName()`.
- **Why:** the two fleet objects are children of the manager so they live as long as it does; `FleetRtlLayers` must
  exist before the first vehicle connects so that every vehicle gets or gives back its RTL altitude layer; the display
  name is the BeSwarm branding (section 7 of the main guide).
- **Re-apply on conflict:** take upstream's file. Add the includes, the two initializers (after `_selectedVehicles`, in
  declaration order), the four mute functions, the `FleetRtlLayers::instance()` call at the end of `init()` before
  `_initialized = true`, and the `applicationDisplayName()` argument of the duplicate system id message. Keep upstream's
  `QObject *parent` spelling. If upstream moves `init()` or the heartbeat handling, put the `FleetRtlLayers` call
  wherever the manager starts its work before vehicles can be created.
- **Tests:** `VehicleAudioMuteTest`, `FleetMessageModelTest`, `FleetDuplicateIdDetectorTest`, `FleetRtlLayersTest`;
  nothing checks the text of the duplicate system id message.

### `src/Vehicle/Vehicle.h`

- **Status:** modified upstream file
- **Commits:** `3fa5c0fd0` style: undo unrelated reformatting in the upstream files; `d825993a9` feat(fleet): add the
  phase 2 fleet interfaces; `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **What changed:** forward-declares `VehicleSbc` and adds `Q_MOC_INCLUDE("VehicleSbc.h")`. After the `readyToFly`
  property it adds `Q_PROPERTY`s `audioMuted` (read and write, `audioMutedChanged`), `firmwareLabel` and
  `fleetFirmwareSupported` (both `NOTIFY firmwareLabelChanged`), `prearmReasons` (`QStringList`) and `prearmReasonsTime`
  (`QDateTime`, both `NOTIFY prearmReasonsChanged`); after `signingController` it adds
  `Q_PROPERTY(VehicleSbc* sbc READ sbc CONSTANT)`. After `readyToFly()` it declares `audioMuted()`, `setAudioMuted()`,
  `firmwareLabel()`, `fleetFirmwareSupported()`, the inline getters `prearmReasons()` and `prearmReasonsTime()`,
  `Q_INVOKABLE void runPrearmChecks()`, and, under `#ifdef QGC_UNITTEST_BUILD`, the test hooks `spokenTextsForTest()`
  and `setPrearmReasonTimeoutForTest(int)`; after `signingController()` it adds `VehicleSbc* sbc() const`. Signals after
  `readyToFlyChanged`: `audioMutedChanged(bool)`, `firmwareLabelChanged()`,
  `statusTextLogged(int componentId, int severity, const QString& htmlText)` and `prearmReasonsChanged()`. Private,
  after `_readyToFly`: `_addPrearmReason()`, `_expirePrearmReasons()`, `_clearPrearmReasons()`, `_prearmReasons`,
  `_prearmReasonSeenMs`, `_prearmReasonsTime`, `QTimer _prearmReasonsTimer`,
  `int _prearmReasonTimeoutMs = _prearmErrorTimeoutMSecs` (35 s) and the test-only `_spokenTextsForTest`; after
  `_signingController`: `VehicleSbc* _sbc = nullptr`.
- **Why:** these are the per-vehicle hooks of the fleet: the onboard computer status, the per-vehicle speech mute, the
  firmware name and fleet support shown in the fleet panel and the Go/No-Go board, the list of pre-arm failures behind
  the "not armable" balloon, and one signal that carries every stored vehicle message to `FleetMessageModel`.
- **Re-apply on conflict:** keep upstream's header and add the fork's declarations back at the same neighbours (after
  the `readyToFly` property, getter and signal, after `signingController`, after `_readyToFly` and
  `_signingController`). Do not reformat upstream lines (commit `3fa5c0fd0`). `_prearmReasonTimeoutMs` defaults to
  upstream's `_prearmErrorTimeoutMSecs`: if upstream renames or removes that constant, keep 35 s. QML reads `sbc`,
  `audioMuted`, `firmwareLabel`, `fleetFirmwareSupported`, `prearmReasons`, `prearmReasonsTime` and calls
  `runPrearmChecks()`, so a renamed property fails only at run time.
- **Tests:** `VehicleSbcTest`, `VehicleAudioMuteTest`, `VehiclePrearmReasonsTest`, `FleetMessageModelTest`; UI:
  `FlyViewFleetPanelUITest` (`_testArmReasonBalloon`, `_testMuteButtonsMuteChosenVehicles`,
  `_testFirmwareLabelsAndWarnings`).

### `src/Vehicle/Vehicle.cc`

- **Status:** modified upstream file
- **Commits:** `a5daa07237079165` fix(fleet): avoid shadowing the vehicle id in the mute connection; `835dcee0f`
  feat(fleet): track the onboard SBC of every vehicle; `d825993a9` feat(fleet): add the phase 2 fleet interfaces;
  `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons; `34b07e108` feat(fleet): collect and
  filter the messages of every vehicle; `eff8cbe6e` feat(fleet): mute the speech of chosen vehicles; `c99b3e530`
  feat(fleet): add the multi-vehicle fleet interfaces
- **What changed:** includes `VehicleSbc.h`. In the constructor for a real link
  (`Vehicle(LinkInterface* link, quint32 vehicleId, ...)`): after the `armedChanged` to `_announceArmedChanged`
  connection, a connection from `MultiVehicleManager::vehicleAudioMutedChanged` that emits `audioMutedChanged(muted)`
  when the id is this vehicle's (the lambda parameter is named `mutedVehicleId` so that it does not shadow the
  constructor's `vehicleId`, which GCC's `-Werror=shadow` rejects); `_sbc = new VehicleSbc(this)` right after
  `_commonInit(link)`; after `_prearmErrorTimer` is set up, the 1 s `_prearmReasonsTimer` connected to
  `_expirePrearmReasons()`, `firmwareTypeChanged`, `firmwareVersionChanged` and `vehicleTypeChanged` forwarded to
  `firmwareLabelChanged`, and `armedChanged(true)` calling `_clearPrearmReasons()`. The destructor stops and disconnects
  `_prearmReasonsTimer`. `_mavlinkMessageReceived()`, right after `_vehicleLinkManager->mavlinkMessageReceived()`,
  passes every message with `compid == MAV_COMP_ID_ONBOARD_COMPUTER` to `_sbc->handleMessage()`. New bodies after
  `setArmed()`: `audioMuted()` and `setAudioMuted()` (delegate to `MultiVehicleManager`), `firmwareLabel()`
  (`fleetFirmwareName()` plus `major.minor.patch` when the version is known), `fleetFirmwareSupported()`,
  `runPrearmChecks()` (clears the reasons and sends `MAV_CMD_RUN_PREARM_CHECKS` without an error message),
  `_addPrearmReason()` (strips `PreArm:` or `PreArm`, trims, keeps arrival order, stamps each reason),
  `_expirePrearmReasons()` and `_clearPrearmReasons()`. `_say()` returns early with a debug line when `audioMuted()`,
  and in test builds records the lowercase text in `_spokenTextsForTest`. `_onStatusTextFromEvent()` emits
  `statusTextLogged(compid, severity, text)` before handing the event to `m_statusTextHandler`. `_textMessageReceived()`
  gives a component 191 text to `_sbc->setLastMessage()` before the PX4 checks, calls `_addPrearmReason(text)` for an
  ArduPilot `PreArm` or PX4 `preflight` message that is not dropped as an event (before the 10 s spoken-repeat limit),
  and emits `statusTextLogged(componentid, severity, text.toHtmlEscaped())` before `handleHTMLEscapedTextMessage()`.
- **Why:** see `Vehicle.h`. The reasons expire one by one after 35 s without a repeat (upstream's
  `_prearmErrorTimeoutMSecs`), so the list shows what still fails; arming clears them. Muting in `_say()` covers every
  spoken text of the vehicle, its link messages included (`VehicleLinkManager.cc`). `statusTextLogged` fires at the two
  places where the vehicle message list stores a message, so the fleet list shows the same messages, events included.
- **Re-apply on conflict:** take upstream's file and re-add each hunk at its anchor: the mute connection with the other
  constructor connections; `_sbc = new VehicleSbc(this)` after `_commonInit(link)` in the link constructor only (the
  offline editing vehicle has no SBC, and every use checks `_sbc`); the pre-arm timer, the `firmwareLabelChanged`
  connections and the `armedChanged` connection that calls `_clearPrearmReasons()` when the vehicle arms, after the
  `_prearmErrorTimer` setup; the timer teardown in the destructor; the component 191 dispatch
  after the link manager sees the message; the new function bodies; the early return in `_say()`; the two
  `statusTextLogged` emits next to the calls into `m_statusTextHandler`; the `setLastMessage()` call at the top of
  `_textMessageReceived()`; `_addPrearmReason(text)` inside the pre-arm branch, after the "Dropping preflight message
  (expected as event)" return. If upstream reroutes status texts (for example a new handler instead of
  `m_statusTextHandler`), emit `statusTextLogged` wherever a message enters the vehicle message list. Uses
  `FirmwarePlugin::fleetFirmwareName()` and `fleetFirmwareSupported()`, which the fork adds to
  `src/FirmwarePlugin/FirmwarePlugin.h` (platform-and-build area).
- **Tests:** `VehicleSbcTest`, `VehicleAudioMuteTest`, `VehiclePrearmReasonsTest`, `FleetMessageModelTest`,
  `FleetGoNoGoModelTest`; UI: `FlyViewFleetPanelUITest`, `FleetSbcColorsUITest`.

### `src/Vehicle/VehicleLinkManager.h`

- **Status:** modified upstream file
- **Commits:** `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids
- **What changed:** adds the signal `void linkAdded(LinkInterface* link);` after `primaryLinkChanged()`.
- **Why:** `FleetDuplicateIdDetector` must learn when a vehicle gets a second link, to ask that link for
  `AUTOPILOT_VERSION` and compare the board id with the first one.
- **Re-apply on conflict:** add the signal back to the `signals:` section.
- **Tests:** `FleetDuplicateIdDetectorTest` (`_testSameIdAcrossLinks`, `_testRedundantLinkIsNotDuplicate`).

### `src/Vehicle/VehicleLinkManager.cc`

- **Status:** modified upstream file
- **Commits:** `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids; `eff8cbe6e`
  feat(fleet): mute the speech of chosen vehicles
- **What changed:** drops `#include "AudioOutput.h"` and replaces the five
  `AudioOutput::instance()->say(<text>.toLower())` calls with `_vehicle->_say(<text>)`: the comm regained and primary
  switch messages in `_commRegainedOnLink()`, and the "Communication lost on %2 link", "Switching communication to
  secondary link" and "Communication lost" messages in `_commLostCheck()`. `_addLink()` emits `linkAdded(link)` right
  after `linkNamesChanged()`.
- **Why:** `Vehicle::_say()` lowercases the text as before and applies the per-vehicle mute, so a muted vehicle's link
  loss stays silent; `linkAdded` feeds the duplicate id detector.
- **Re-apply on conflict:** take upstream's file, then route every spoken text through `_vehicle->_say()` (which already
  lowercases, so drop `.toLower()`); remove the `AudioOutput.h` include if nothing else needs it; emit `linkAdded(link)`
  where `_addLink()` has stored the new link. `_say()` is private: this relies on upstream's
  `friend class VehicleLinkManager` in `Vehicle.h`. If upstream adds new spoken messages here, route them through
  `_say()` too.
- **Tests:** `VehicleAudioMuteTest` (`_testMutedVehicleLinkLossIsSilent`), `FleetDuplicateIdDetectorTest`, upstream's
  `VehicleLinkManagerTest`.

### `src/Vehicle/VehicleReadiness.h`

- **Status:** modified upstream file
- **Commits:** `1957b178d` feat(fleet): take off every vehicle on the ground to 5 m
- **What changed:** adds the public inline
  `QString takeoffArmFlightMode() const { return _actionFlightModes(GuidedAction::Takeoff).armFlightMode; }` after
  `status()`.
- **Why:** TAKEOFF ALL and START MISSION from the ground switch each vehicle to the mode its firmware plugin arms in for
  a takeoff, without an autopilot check in `FleetCommandController`.
- **Re-apply on conflict:** add the getter back. It depends on upstream's protected `_actionFlightModes(GuidedAction)`
  and its `ActionFlightModes::armFlightMode`; if upstream renames them, return the arm mode of the takeoff action from
  whatever replaces them.
- **Tests:** `FleetCommandControllerTest` (`_testTakeoffAll`, `_testStartMissionFromGround`,
  `_testLandReachesVehicleBeingArmed`).

## Upstream QML modified by the fork (`src/Vehicle/VehicleSetup`)

### `src/Vehicle/VehicleSetup/JoystickComponentButtons.qml`

- **Status:** modified upstream file
- **Commits:** `45a054b06` feat(branding): show BeSwarm Vehicle GS in QML and settings text
- **What changed:** the `QGCLabel` next to the button action combo reads
  `qsTr("%1 functions do not support shift actions").arg(QGroundControl.appName)` instead of
  `qsTr("QGC functions do not support shift actions")`.
- **Why:** branding: the user sees the display name (`QGroundControl.appName` returns
  `QGuiApplication::applicationDisplayName()`, itself a fork change in
  `src/QmlControls/QGroundControlQmlGlobal.cc`, planning-and-tools area), "BeSwarm Vehicle GS".
- **Re-apply on conflict:** take upstream's file and put the `%1` with `.arg(QGroundControl.appName)` back into that
  label's text. Section 7 of the main guide lists the other branded texts.
- **Tests:** none.

### `src/Vehicle/VehicleSetup/VehicleConfigView.qml`

- **Status:** modified upstream file
- **Commits:** `bb03a13c7` feat(params): choose, compare and set parameters across vehicles
- **What changed:** adds `property bool _parametersPanelPending: false` after `_showingPrereqMessage`.
  `showSummaryPanel()`, `showPanel()` and `_navigateToComponent()` reset it to `false`. In the
  `Connections { target: QGroundControl.multiVehicleManager }` handler
  `onParameterReadyVehicleAvailableChanged(parametersReady)`, it is set when the parameters go away while
  `_selectedSpecial === "parameters"`, and when they come back with it set the handler clears it, calls
  `showParametersPanel()` and returns before upstream's `_showSummaryPanel()`.
- **Why:** the parameter editor's vehicle selector (`parameterEditor_vehicleCombo`, in `ParameterEditor.qml`) changes
  the active vehicle, which upstream answers by showing the Summary panel; with this the Parameters panel reopens for
  the newly chosen vehicle once its parameters load.
- **Re-apply on conflict:** take upstream's file, add the property, the three resets and the two branches at the top of
  `onParameterReadyVehicleAvailableChanged`. If upstream renames `_selectedSpecial`, `showParametersPanel()` or the
  `"parameters"` key, follow the rename.
- **Tests:** UI: `FleetMultiVehicleUITest::_testParameterEditorSwitchesVehicle`.

## Fleet settings

### `src/Vehicle/BeSwarmFleetSettings.h`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `3f22ce359` feat(fleet): hold, change the mode of and start the mission of every vehicle; `921689031` feat(fleet): add
  the Fleet view interfaces; `eab26d5b8` feat(fleet): build the SBC log address from 100 + MAV_SYSID; `71d94241a`
  fix(fleet): put the RTL altitude back only where the layer is still there; `38f07ae4e` refactor(fleet): read the
  automatic color palette from BeSwarmFleetSettings in QML; `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and
  warn about duplicate ids; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** declares the fleet preferences singleton (`QML_ELEMENT`, `QML_SINGLETON`, `instance()` and `create()`,
  private constructor, `friend class BeSwarmFleetSettingsTest`). Properties by notify signal: `colorsChanged`
  (`autoColors`, `colorEntries`), `sbcChanged` (`sbcLogUrlTemplate`), `thresholdsChanged` (Go/No-Go limits:
  `sbcTemperatureWarnC`, `linkLossWarnPct`, `linkLossFailPct`, `minSatellites`, `warnSatellites`, `maxHdop`, `failHdop`,
  `batteryWarnPct`, `batteryFailPct`), `optionsChanged` (`target`, `returnMode`, `layerBaseM`, `layerStepM`,
  `takeoffLandMode`, `staggerIntervalSec`), `rallyChanged` (`rallySpacingM`, `rallyLayout`, `rallyDirectionDeg`,
  `rallyAltitudeM`), `profilesChanged` (`currentProfile`, `profileExclusions`), `proximityChanged`
  (`proximityAlertEnabled`, `proximityRadiusM`), `commLostGraceChanged` (`commLostGraceSec`) and `missionOffsetsChanged`
  (`missionOffsetMode` `"step"` or `"perVehicle"`, `missionStepX`, `missionStepY`, `missionStepZ`); `groupsChanged` has
  no property. Per `MAV_SYSID` calls: `vehicleColor()`, `setVehicleColor()`, `removeVehicleColor()`, `vehicleGroup()`
  and `setVehicleGroup()` (`"A"`, `"B"`, `"C"` or empty), `sbcLogUrl()`, `sbcLogUrlOverride()`,
  `setSbcLogUrlOverride()`, `missionOffset()` and `setMissionOffset()`, plus the C++-only
  `rtlOriginalAltitude()`/`rtlLayerAltitude()` with their setters and clearers. Also `autoPalette()` (`Q_INVOKABLE`),
  `defaultExclusions()` and the constants `kDefaultProximityRadiusM` 2.0 (`kMinProximityRadiusM` 0.5,
  `kMaxProximityRadiusM` 100.0), `kDefaultCommLostGraceSec` 60 (10 to 600), `kDefaultMissionStepZ` 5.0 and
  `kMaxMissionOffsetM` 1000.0. Defaults are member initializers: for example `sbcLogUrlTemplate`
  `"http://192.168.1.{100+sysid}:25000/"`, `target` `"all"`, `returnMode` `"same"`, `layerBaseM` 20, `layerStepM` 5,
  `takeoffLandMode` `"together"`, `staggerIntervalSec` 3, `minSatellites` 10, `warnSatellites` 6, `maxHdop` 1.5,
  `failHdop` 2.5, `batteryWarnPct` 80, `batteryFailPct` 50, `linkLossWarnPct` 5, `linkLossFailPct` 20,
  `sbcTemperatureWarnC` 80.
- **Why:** the fleet keeps its preferences between runs without Facts (the main guide, section 6, "Settings and stored
  data"): most of them are per `MAV_SYSID` or are lists and maps that the Fact system does not model.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; QML module `QGC` through `QML_SINGLETON`. Qt only
  (`QSettings`, `QColor`).
- **Tests:** `BeSwarmFleetSettingsTest`; UI: `FleetSbcColorsUITest::_testFleetSettingsPage`, `FleetToolsUITest`,
  `FleetMissionUITest`, `FleetViewUITest`.

### `src/Vehicle/BeSwarmFleetSettings.cc`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `3f22ce359` feat(fleet): hold, change the mode of and start the mission of every vehicle; `921689031` feat(fleet): add
  the Fleet view interfaces; `eab26d5b8` feat(fleet): build the SBC log address from 100 + MAV_SYSID; `71d94241a`
  fix(fleet): put the RTL altitude back only where the layer is still there; `b351b5088` fix(fleet): stop the fleet log
  download when its vehicle goes away; `d48e69f67` feat(fleet): download the logs of every vehicle and record operator
  actions; `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids; `d825993a9` feat(fleet):
  add the phase 2 fleet interfaces
- **Purpose:** loads every value from the `QSettings` group `BeSwarmFleet` in the constructor (clamping the proximity
  radius, the comm-lost grace and the mission offsets; ignoring an unknown `missionOffsetMode`) and writes each setter's
  value back at once through `_save()`, which removes the key for an invalid `QVariant`. Per-id values live in subgroups
  keyed by the system id: `colors/<id>` (color name), `groups/<id>`, `sbcLogUrl/<id>`, `rtlOriginal/<id>`,
  `rtlLayer/<id>` and `missionOffsets/<id>` (`"x,y,z"`). `vehicleColor()` returns the stored color, else, with
  `autoColors`, entry `(sysId - 1) % 12` of the 12-color `autoPalette()`, else an invalid color. `sbcLogUrl()` returns
  the per-id override when there is one; otherwise it fills the template: `{100+sysid}` becomes `100 + sysId` (empty
  result when `sysId` is below 1 or the sum passes 254), `{hostname}` the SBC host name (empty result unless it matches
  `^[A-Za-z0-9.-]+$`) and `{sysid}` the id. `defaultExclusions()` lists the parameters a profile never copies
  (`SYSID_THISMAV`, `SYSID_*`, compass and IMU calibration, RC trims, battery calibration, `STAT_*`, serial ports,
  `RTL_ALT_M`). Setters of doubles compare with `qFuzzyCompare` and emit only on a change.
- **Why:** see the header. The SBC log address follows the fleet's network plan, where the IP of each SBC ends in 100 +
  `MAV_SYSID` (`eab26d5b8`), and the port of the default template is the one of the log server
  `deploy/beswarm/sbc/beswarm_sbc_logs.py` (25000).
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Logging category `Vehicle.BeSwarmFleetSettings`. Qt
  only.
- **Tests:** `BeSwarmFleetSettingsTest`.

## Fleet commands

### `src/Vehicle/FleetCommandController.h`

- **Status:** added by the fork
- **Commits:** `c37ab5bdc` fix(fleet): start the mission only on the vehicles its confirmation showed; `86a444f84`
  fix(fleet): let HOLD ALL stop vehicles that are still taking off; `db273cc27` feat(fleet): record a summary of every
  fleet flight; `3f22ce359` feat(fleet): hold, change the mode of and start the mission of every vehicle; `921689031`
  feat(fleet): add the Fleet view interfaces; `e15e056d8` fix(fleet): refuse fleet commands without a target and record
  every command; `d48e69f67` feat(fleet): download the logs of every vehicle and record operator actions; `12c286e54`
  feat(fleet): add fleet targets, staggered takeoff and RTL altitude layers; `d825993a9` feat(fleet): add the phase 2
  fleet interfaces; `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons; `c99b3e530`
  feat(fleet): add the multi-vehicle fleet interfaces; `d8afb7ba78db041d` fix(fleet): let Land and RTL reach a vehicle
  whose arming is already on its way; `1957b178d` feat(fleet): take off every vehicle on the ground to 5 m; `f70d0589d`
  feat(fleet): send RTL and Land the configured number of times at the configured interval; `b21825a10` feat(fleet): add
  takeoff, reboot and resend interval to the fleet command interface; `b164b01ee` feat(fleet): send RTL or Land to every
  vehicle with configurable retries; `98716ff22` feat(fleet): add fleet command controller interface and attempts
  setting
- **Purpose:** declares the controller behind the fleet panel buttons (`QML_ELEMENT`): enums `Command` (`None`, `RTL`,
  `Land`, `Takeoff`, `Reboot`, `ForceArm`, `Hold`, `SetMode`, `StartMission`), `VehicleState` (`Pending`, `Succeeded`,
  `Failed`, `Unsupported`, `Skipped`, `Cancelled`) and `TakeoffStep` (`None`, `Mode`, `Arm`, `Climb`, `Start`);
  properties `busy`, `activeCommand`, `vehicleStatus` (a map by vehicle id of `state`, `attempt`, `maxAttempts`,
  `confirmed`, `step`, `startsAtMs`, `detail`), `takeoffAltitude`, `targetVehicleIds`, `restrictToTargets` and
  `staggerIntervalMs`; `Q_INVOKABLE` methods `rtlAll()`, `landAll()`, `takeoffAll()`, `rebootAll()`,
  `forceArmVehicles(ids)`, `cancel()`, `cancelForRestart()`, `holdAll()`, `setModeAll(mode)`, `startMissionAll(ids)`,
  `commonFlightModes()`, `missionItemCount(id)` and `isTakingOff(id)`; signal `finished(Command)`. Constants: attempts 1
  to 20 (`kMinAttempts`, `kMaxAttempts`), interval 1 to 60 s, `kTakeoffAltitudeMeters` 5.0, `kTakeoffStepTimeoutMs`
  5000, `kTakeoffClimbTimeoutMs` 15000, `kRebootTimeoutMs` 6000, `kForceArmTimeoutMs` 5000,
  `kStartMissionStepTimeoutMs` 5000.
- **Why:** one object sends a command to every target vehicle and tracks each vehicle's result, so the panel can show
  per-vehicle progress and a vehicle that did not follow.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; instantiated once in `src/MainWindow/MainWindow.qml`
  (`id: fleetCommandController`, exposed as `mainWindow.fleetController`), which binds `targetVehicleIds` and
  `restrictToTargets` to `mainWindow.fleetTargetIds` and `mainWindow.fleetRestrictToTargets` (computed from
  `BeSwarmFleetSettings.target`, the groups and the multi-vehicle manager's `selectedVehicles`), and
  `staggerIntervalMs` to `BeSwarmFleetSettings.takeoffLandMode` and `staggerIntervalSec`.
- **Tests:** `FleetCommandControllerTest`; UI: `FlyViewFleetPanelUITest`, `FleetToolsUITest`,
  `FleetSbcColorsUITest::_testTargetGroupAndLayers`.

### `src/Vehicle/FleetCommandController.cc`

- **Status:** added by the fork
- **Commits:** `c37ab5bdc` fix(fleet): start the mission only on the vehicles its confirmation showed; `86a444f84`
  fix(fleet): let HOLD ALL stop vehicles that are still taking off; `804c44f8f` fix(fleet): skip a vehicle that lost its
  link while waiting for its mission start; `db273cc27` feat(fleet): record a summary of every fleet flight; `3f22ce359`
  feat(fleet): hold, change the mode of and start the mission of every vehicle; `921689031` feat(fleet): add the Fleet
  view interfaces; `e15e056d8` fix(fleet): refuse fleet commands without a target and record every command; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions; `12c286e54` feat(fleet): add fleet
  targets, staggered takeoff and RTL altitude layers; `d825993a9` feat(fleet): add the phase 2 fleet interfaces;
  `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons; `c99b3e530` feat(fleet): add the
  multi-vehicle fleet interfaces; `d8afb7ba78db041d` fix(fleet): let Land and RTL reach a vehicle whose arming is
  already on its way; `e4470ffd4` style: fix lint findings in fleet action files; `41f6be4bc` feat(fleet): reboot every
  connected autopilot; `1957b178d` feat(fleet): take off every vehicle on the ground to 5 m; `f70d0589d` feat(fleet):
  send RTL and Land the configured number of times at the configured interval; `b21825a10` feat(fleet): add takeoff,
  reboot and resend interval to the fleet command interface; `b164b01ee` feat(fleet): send RTL or Land to every vehicle
  with configurable retries; `98716ff22` feat(fleet): add fleet command controller interface and attempts setting
- **Purpose:** `_start()` refuses a command when `restrictToTargets` is on and `targetVehicleIds` is empty ("No vehicle
  in the chosen target."), records a replaced command in the operator log, and classifies every target vehicle
  (`_classify()`): RTL and Land skip a disarmed vehicle unless the replaced takeoff already sent its arming; Hold
  targets vehicles that are underway or taking off (`_takingOff()`); SetMode skips vehicles already in the mode and
  marks those without it unsupported; Takeoff skips airborne vehicles and those without
  `supports()->guidedTakeoffWithAltitude()`; StartMission skips lost vehicles, vehicles with fewer than 2 mission items
  (home and one item) and the ids the confirmation did not list. RTL, Land, Hold and SetMode call `setFlightMode()`
  `fleetCommandAttempts` times, every `fleetCommandIntervalSec` seconds (from `FlyViewSettings`, clamped to 1 to 20 and
  1 to 60), and succeed when the vehicle is in the target mode at the last attempt. Takeoff steps through `Mode` (the
  firmware's takeoff arm mode from `VehicleReadiness::takeoffArmFlightMode()`), `Arm` (sent once) and `Climb`
  (`guidedModeTakeoff(5 m)`, done when `airborne()`), each with a timeout. StartMission from the ground arms in the
  takeoff mode and sends `MAV_CMD_MISSION_START`, and in the air switches to `missionFlightMode()`. Reboot calls
  `rebootVehicle()` on every vehicle, armed or not, and counts a vehicle that disappears within 6 s as done. ForceArm
  calls `forceArm()` once on the chosen disarmed vehicles. With `staggerIntervalMs` above 0, Takeoff, StartMission and
  Land start one vehicle after the other. Every command and its result (`"%1 of %2 confirmed"`, `"stopped"`,
  `"replaced by ..."`) go to `FleetOperatorLog`.
- **Why:** the commits that fixed it explain each rule: Land and RTL must reach a vehicle whose arming is on its way
  (`d8afb7ba78db041d`), HOLD ALL must stop a vehicle still taking off (`86a444f84`), START MISSION acts only on the
  vehicles its confirmation showed (`c37ab5bdc`) and skips a vehicle that lost its link while waiting (`804c44f8f`), and
  an emptied target must never become "every vehicle" (`e15e056d8`).
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs: `MultiVehicleManager::vehicles()`,
  `getVehicleById()`, `vehicleRemoved`; `Vehicle::setFlightMode()`, `flightMode()`, `flightModes()`, `rtlFlightMode()`,
  `landFlightMode()`, `pauseFlightMode()`, `missionFlightMode()`, `armed()`, `airborne()`, `underway()`, `setArmed()`,
  `forceArm()`, `rebootVehicle()`, `guidedModeTakeoff()`, `sendMavCommand()`, `supports()->guidedTakeoffWithAltitude()`,
  `readiness()`, `missionManager()->missionItems()`, `vehicleLinkManager()->communicationLost()` and the signals
  `flightModeChanged`, `armedChanged`, `airborneChanged`, `mavCommandResult`; `QGC::showAppMessage()`. Fork APIs:
  `VehicleReadiness::takeoffArmFlightMode()`, the `FlyViewSettings` facts `fleetCommandAttempts` and
  `fleetCommandIntervalSec` (planning-and-tools area), `FleetOperatorLog::record()`. Logging category
  `Vehicle.FleetCommandController`.
- **Tests:** `FleetCommandControllerTest`, `FleetOperatorLogTest` (`_testFleetCommandIsRecorded`,
  `_testReplacedAndStoppedCommandsAreRecorded`).

### `src/Vehicle/FleetRestartController.h`

- **Status:** added by the fork
- **Commits:** `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **Purpose:** declares "Restart All" (`QML_ELEMENT`, `QML_SINGLETON` with a public constructor): property `restarting`,
  `Q_INVOKABLE` method `restartAll()`, signals `restartingChanged`, `restartStarted` and
  `restartFinished(int reconnectedLinks)`, constants `kVehicleRemovalTimeoutMs` 10000 and `kPollIntervalMs` 100.
- **Why:** the operator can make the program forget every vehicle (after a fleet swap or a `MAV_SYSID` change) without
  closing it.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; QML module `QGC`. Includes upstream
  `LinkConfiguration.h` for `SharedLinkConfigurationPtr`.
- **Tests:** `FleetRestartControllerTest`; UI: `FleetToolsUITest::_testRestartAllFromFleetView`.

### `src/Vehicle/FleetRestartController.cc`

- **Status:** added by the fork
- **Commits:** `cae1b8c07` fix(fleet): forget the fleet state on Restart All and drop dead links; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions; `8b871a5f7` feat(fleet): forget every
  vehicle without closing the app; `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **Purpose:** `restartAll()` remembers the configurations of the links that are not dynamic, calls
  `LinkManager::setConnectionsSuspended(tr("Restarting"))` and `disconnectAll()`, and polls every 100 ms until the
  vehicle list is empty or 10 s pass. `_finish()` then forgets the fleet state
  (`MultiVehicleManager::clearVehicleAudioMutes()`, `fleetMessages()->reset()`, `duplicateDetector()->reset()`,
  `FleetGeoController::forgetSent()`), calls `setConnectionsAllowed()`, reconnects each remembered configuration without
  a link through `createConnectedLink()`, records "Restart All" in `FleetOperatorLog` and shows "All vehicles
  forgotten...". Dynamic links (auto-connect, UDP listeners) come back by themselves. `MainWindow.qml` answers
  `restartStarted` with `fleetCommandController.cancelForRestart()`.
- **Why:** reconnecting through the link configurations gives a clean vehicle list while keeping the operator's links;
  the fleet state cleared at the end would otherwise describe vehicles that are gone (`cae1b8c07`).
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs: `LinkManager::links()`,
  `setConnectionsSuspended()`, `disconnectAll()`, `setConnectionsAllowed()`, `createConnectedLink()`,
  `LinkConfiguration::isDynamic()` and `link()`, `MultiVehicleManager::vehicles()`, `QGC::showAppMessage()`. Fork APIs:
  the `MultiVehicleManager` hooks above, `FleetGeoController::forgetSent()` (`src/MissionManager`, planning-and-tools
  area), `FleetOperatorLog`. Logging category `Vehicle.FleetRestartController`.
- **Tests:** `FleetRestartControllerTest`.

### `src/Vehicle/FleetRtlLayers.h`

- **Status:** added by the fork
- **Commits:** `71d94241a` fix(fleet): put the RTL altitude back only where the layer is still there; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions; `12c286e54` feat(fleet): add fleet
  targets, staggered takeoff and RTL altitude layers; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** declares the RTL altitude layers singleton (`QML_ELEMENT`, `QML_SINGLETON`, `instance()`, `create()`):
  properties `enabled` and `busy`, `Q_INVOKABLE` methods `enable(baseM, stepM)`, `disable()`, `layerFor(sysId)` and
  `currentAltitude(sysId)`, signals `enabledChanged`, `busyChanged`, `layersChanged` and
  `finished(int succeeded, int failed)`, the test hooks `resetForTest()` and `reloadForTest()` under
  `QGC_UNITTEST_BUILD`, and `kWriteTimeoutMs` 5000.
- **Why:** with every vehicle returning at its own altitude (base plus index times step), a fleet RTL does not bring
  vehicles to the same height.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; created by `MultiVehicleManager::init()`; QML module
  `QGC`.
- **Tests:** `FleetRtlLayersTest`; UI: `FleetSbcColorsUITest::_testTargetGroupAndLayers`.

### `src/Vehicle/FleetRtlLayers.cc`

- **Status:** added by the fork
- **Commits:** `71d94241a` fix(fleet): put the RTL altitude back only where the layer is still there; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions; `12c286e54` feat(fleet): add fleet
  targets, staggered takeoff and RTL altitude layers; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** `enable()` gives the connected vehicles indexes in ascending id order, stores `returnMode` `"layers"` and
  writes `RTL_ALT_M` = `baseM + index * stepM` to every vehicle whose parameters are ready; before the first layer it
  saves the vehicle's own value with `setRtlOriginalAltitude()`, and it stores each written layer with
  `setRtlLayerAltitude()`. `disable()` writes the saved values back and stores `returnMode` `"same"`. A vehicle that
  connects later (`vehicleAdded`, then `ParameterManager::parametersReadyChanged` with `Qt::SingleShotConnection`) gets
  the index of the layer stored for it in an earlier run when that index is free, otherwise one past the highest index
  in use. With the layers off, a vehicle that still holds the stored layer gets its saved altitude back; otherwise both
  stored values are dropped and nothing is written (`71d94241a`). Writes go through `FleetParameterWriter::write()` with
  a 5 s timeout; the batch result goes to `FleetOperatorLog` ("RTL layers on" or "RTL layers off") and failures to an
  app message. The parameter is read as `noremap.RTL_ALT_M` so that the firmware plugin's name remapping does not apply.
- **Why:** see the header; storing the layer as well as the original keeps a run from writing an old altitude to another
  board that took the same `MAV_SYSID`.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs: `ParameterManager::parameterExists()`,
  `getParameter()`, `parametersReady()`, `parametersReadyChanged`, `ParameterManager::defaultComponentId`,
  `Fact::rawValue()` and `rawValueChanged`, `MultiVehicleManager::vehicles()`, `getVehicleById()`, `vehicleAdded`,
  `QGC::showAppMessage()`. Fork APIs: `FleetParameterWriter` (`src/QmlControls/FleetParameterController.h`,
  planning-and-tools area), `BeSwarmFleetSettings`, `FleetOperatorLog`. Logging category `Vehicle.FleetRtlLayers`.
- **Tests:** `FleetRtlLayersTest`.

## Fleet monitoring

### `src/Vehicle/FleetDuplicateIdDetector.h`

- **Status:** added by the fork
- **Commits:** `cae1b8c07` fix(fleet): forget the fleet state on Restart All and drop dead links; `b0344d915`
  fix(fleet): ignore stalled heartbeat streams in the duplicate id detector; `6caa218c1` feat(fleet): color vehicles by
  MAV_SYSID and warn about duplicate ids; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** declares the detector of two vehicles with the same `MAV_SYSID` (`QML_ELEMENT`,
  `QML_UNCREATABLE("Owned by MultiVehicleManager")`): property `duplicateIds` (ascending), `Q_INVOKABLE` method
  `isDuplicate(sysId)`, `reset()`, the nested `HeartbeatCounter` (testable without links) and the constants `kWindowMs`
  5000, `kDistinctThreshold` 8, `kClearAfterMs` 10000, `kMinMeanIntervalMs` 250, `kMinObservedMs` 4000 and
  `kMaxGapMs` 1200.
- **Why:** two autopilots with one `MAV_SYSID` merge into one vehicle in QGC, whose position and commands then jump
  between two aircraft; the operator must be warned.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; owned by `MultiVehicleManager` (`duplicateDetector`).
  Includes upstream `MAVLinkLib.h`.
- **Tests:** `FleetDuplicateIdDetectorTest`, `FleetGoNoGoModelTest::_testDuplicateIdIsNoGo`,
  `FleetRestartControllerTest::_testRestartForgetsDuplicateIdsAndGeo`; UI: `FleetSbcColorsUITest::_testDuplicateBanner`.

### `src/Vehicle/FleetDuplicateIdDetector.cc`

- **Status:** added by the fork
- **Commits:** `cae1b8c07` fix(fleet): forget the fleet state on Restart All and drop dead links; `b0344d915`
  fix(fleet): ignore stalled heartbeat streams in the duplicate id detector; `6caa218c1` feat(fleet): color vehicles by
  MAV_SYSID and warn about duplicate ids; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** listens to `MAVLinkProtocol::messageReceived` for messages from `MAV_COMP_ID_AUTOPILOT1`. Evidence one:
  per (link, system id), `HeartbeatCounter::add()` sees at least 8 distinct heartbeat sequence numbers in 5 s, with no
  gap above 1.2 s, at least 4 s observed and a mean interval of at least 250 ms (one autopilot at 1 Hz sends about 5).
  Evidence two: when a vehicle gets a second link (`VehicleLinkManager::linkAdded`), it sends `MAV_CMD_REQUEST_MESSAGE`
  for `AUTOPILOT_VERSION` on that link and compares `uid` (or `uid2` when both boards report no `uid`) with the first
  one seen; a mismatching link is asked again every 5 s while it lasts. A new duplicate shows "Two vehicles are using
  MAV_SYSID %1. Change SYSID_THISMAV on one of them." and speaks through `AudioOutput` (not muted per vehicle); an id
  without fresh evidence for 10 s, or whose vehicle is removed, leaves the list. A 1 s `_tick()` also drops the state of
  closed links (`_pruneLinks()`), since a new link can reuse a closed link's address.
- **Why:** heartbeats from two sources on one link double the sequence numbers; two links to one id that report
  different boards are two vehicles. The stricter rate rules come from false alarms on a single stalled 10 Hz stream
  (`b0344d915`).
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs: `MAVLinkProtocol::messageReceived`,
  `getSystemId()`, `getComponentId()`; `LinkManager::sharedLinkInterfacePointerForLink()`;
  `LinkInterface::isConnected()`, `mavlinkChannelIsSet()`, `mavlinkChannel()`, `sendMessageThreadSafe()`;
  `MultiVehicleManager::vehicleAdded`, `vehicleRemoved`, `getVehicleById()`; `VehicleLinkManager::linkNames()`;
  `AudioOutput::say()`, `QGC::showAppMessage()`. Fork API: `VehicleLinkManager::linkAdded`. Logging category
  `Vehicle.FleetDuplicateIdDetector`.
- **Tests:** `FleetDuplicateIdDetectorTest`.

### `src/Vehicle/FleetGoNoGoModel.h`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `71e8e58a4`
  feat(fleet): evaluate go/no-go checks for every vehicle; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** declares the pre-flight board (`QAbstractListModel`, `QML_ELEMENT`): one row per vehicle in
  `MultiVehicleManager` order with the roles `vehicleId`, `color`, `result` and `checks`; properties `fleetResult`,
  `goCount`, `checkCount`, `noGoCount`, `inFlightCount`, `checkKeys`, `updated` and `active` (the 1 s refresh runs only
  while it is on); enums `Result` (`Go`, `Check`, `NoGo`, `InFlight`) and `CheckState` (`Ok`, `Warn`, `Fail`,
  `Unknown`); `refresh()` and `kRefreshIntervalMs` 1000.
- **Why:** before a fleet flight the operator sees in one table which vehicles are ready and why the others are not.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; instantiated in `src/FlyView/FleetGoNoGoWindow.qml`.
- **Tests:** `FleetGoNoGoModelTest`; UI: `FleetToolsUITest::_testGoNoGoWindow`.

### `src/Vehicle/FleetGoNoGoModel.cc`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions; `71e8e58a4` feat(fleet): evaluate
  go/no-go checks for every vehicle; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** evaluates 12 checks per vehicle, in the order of `checkKeys()`: `link` (comm lost fails, which makes
  every other check unknown; message loss against `linkLossWarnPct` and `linkLossFailPct`), `id`
  (`FleetDuplicateIdDetector::isDuplicate()`), `firmware` (`fleetFirmwareSupported()`, and a warning when
  `firmwareLabel()` differs from the most common one), `sbc` (state, `cpuTemperatureC()` against `sbcTemperatureWarnC`,
  software version against the fleet's), `gps` (fix type below 3, satellites below `warnSatellites` or HDOP above
  `failHdop` fail; below `minSatellites` or above `maxHdop` warn), `battery` (`percentRemaining` against
  `batteryFailPct` and `batteryWarnPct`; a critical `chargeState` fails), `sensors` (present, enabled and unhealthy
  `SYS_STATUS` bits, the pre-arm bit ignored), `arming` (`VehicleReadiness::status()`, with `prearmReasons()` as the
  detail), `home`, `params` (`FleetParameterProfiles::differenceCount()` against `currentProfile`), `fence`
  (`FENCE_ENABLE`, a fence on the vehicle, `FleetGeoController::fenceSentState()`) and `rally` (the vehicle's single
  rally point within 0.5 m of `FleetGeoController::expectedRallySlot()`). An armed vehicle is `InFlight`; otherwise any
  fail is `NoGo` and any warning or unknown is `Check`. It rebuilds its rows on `vehicleAdded`, `vehicleRemoved` and
  when a refresh finds another vehicle list, and refreshes on `BeSwarmFleetSettings::thresholdsChanged`.
- **Why:** see the header. The refresh runs only while the window shows (`active`) because the profile comparison was
  costly (`0175853ff`).
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs: `Vehicle::vehicleLinkManager()`,
  `mavlinkLossPercent()`, `gpsFactGroup()` (facts `lock`, `count`, `hdop`), `batteries()` (facts `percentRemaining`,
  `chargeState`), `sensorsPresentBits()`, `sensorsEnabledBits()`, `sensorsHealthBits()`, `readiness()->status()`,
  `firmwareMajorVersion()` and the minor and patch getters, `parameterManager()`, `geoFenceManager()->polygons()` and
  `circles()`, `rallyPointManager()->points()`, `armed()`; `QGCMAVLink::mavSysStatusSensorToString()`;
  `MultiVehicleManager::vehicles()`, `vehicleAdded`, `vehicleRemoved`. Fork APIs: `Vehicle::sbc()`, `firmwareLabel()`,
  `fleetFirmwareSupported()`, `prearmReasons()`, `BeSwarmFleetSettings`, `FleetDuplicateIdDetector`,
  `FleetParameterProfiles` (`src/QmlControls`) and `FleetGeoController` (`src/MissionManager`), both in the
  planning-and-tools area. Logging category `Vehicle.FleetGoNoGoModel`.
- **Tests:** `FleetGoNoGoModelTest`.

### `src/Vehicle/FleetProximityMonitor.h`

- **Status:** added by the fork
- **Commits:** `6a526b513` fix(fleet): time the proximity speech with a monotonic clock; `4beed2962c09364b` feat(fleet):
  warn when two vehicles get too close; `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** declares the proximity alert singleton (`QML_ELEMENT`, `QML_SINGLETON`, `instance()`, `create()`,
  `friend class FleetProximityMonitorTest`): properties `alertPairs` (`[{ vehicleA, vehicleB, distance }]`, closest
  first, `vehicleA < vehicleB`) and `nearest` (`"<id>": { vehicleId, distance, inAlert }`); signals `alertPairsChanged`,
  `nearestChanged`, `pairEntered(a, b, distance)` and `pairLeft(a, b, closestDistance)`; the public `Sample` struct,
  `distance3D()`, `evaluateSamples(samples, nowMs)` and `setSpeakerForTest()` for the tests; constants `kIntervalMs`
  500, `kHysteresisM` 0.5, `kSpeakIntervalMs` 5000. The radius and the on/off switch come from `BeSwarmFleetSettings`
  (`proximityRadiusM`, default 2 m, 0.5 to 100 m; `proximityAlertEnabled`).
- **Why:** the operator is warned, on the maps and by voice, when two vehicles get closer than the radius.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; QML module `QGC`; read by `FlyViewMap.qml`,
  `FlyViewGeoMap.qml`, `FleetProximityBanner.qml`, `FleetTelemetryTable.qml` and `FleetFlightRecorder`.
- **Tests:** `FleetProximityMonitorTest`; UI: `FleetViewUITest::_testProximityBanner`.

### `src/Vehicle/FleetProximityMonitor.cc`

- **Status:** added by the fork
- **Commits:** `6a526b513` fix(fleet): time the proximity speech with a monotonic clock; `4beed2962c09364b` feat(fleet):
  warn when two vehicles get too close; `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** every 500 ms `_evaluate()` builds one `Sample` per vehicle (`coordinate()`, fact `altitudeAMSL`,
  `underway()`, `communicationLost()`) and calls `evaluateSamples()`, which leaves out vehicles without a position, an
  altitude or a link, computes the 3D distance of every pair, keeps each vehicle's nearest other vehicle (also on the
  ground and with the alert off), and puts a pair in alert below the radius when at least one of the two is underway,
  keeping it until it is farther than radius plus 0.5 m. It emits `pairEntered` and `pairLeft` (with the closest
  distance of the alert) and speaks "Vehicle %1 and vehicle %2 too close" for the closest pair when a pair enters and
  every 5 s while the alert lasts, timed with a `QElapsedTimer` (`6a526b513`). The speech goes straight to
  `AudioOutput`: the per-vehicle mute does not silence it.
- **Why:** see the header.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs: `Vehicle::coordinate()`,
  `vehicleFactGroup()->getFact("altitudeAMSL")`, `underway()`, `vehicleLinkManager()->communicationLost()`,
  `MultiVehicleManager::vehicles()`, `AudioOutput::say()`, `QGeoCoordinate::distanceTo()`. Fork API:
  `BeSwarmFleetSettings`. Logging category `Vehicle.FleetProximityMonitor`.
- **Tests:** `FleetProximityMonitorTest`, `FleetFlightLogTest` (`_testRecorderClosestFromAlert`).

### `src/Vehicle/VehicleSbc.h`

- **Status:** added by the fork
- **Commits:** `835dcee0f` feat(fleet): track the onboard SBC of every vehicle; `d825993a9` feat(fleet): add the phase 2
  fleet interfaces
- **Purpose:** declares the onboard computer (SBC, MAVLink component 191 on the vehicle's system id) of one vehicle
  (`QML_ELEMENT`, `QML_UNCREATABLE("Owned by Vehicle")`): `State` (`None`, `Idle`, `Running`, `Error`, `Lost`);
  properties `state`, `cpuTemperatureC` (NaN when unknown), `cpuLoadPct`, `ramUsedMiB`, `ramTotalMiB`, `diskUsedPct`
  and `uptimeSec` (-1 when unknown), `softwareVersion`, `hostname`, `serialNumber`, `logUrl` and `lastMessage`;
  `handleMessage()`, `setLastMessage()`; `Q_INVOKABLE` methods `startScript()`, `stopScript()`, `restartScript()` and
  `reboot()`; signal `commandFinished(command, accepted)`; `kLostTimeoutMs` 5000.
- **Why:** each BeSwarm vehicle carries an SBC that runs the mission software; the operator sees its health in the fleet
  panel and the Go/No-Go board and can start, stop or restart its script or reboot it.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; created by `Vehicle` (`sbc`). Includes upstream
  `QGCMAVLink.h` and `VehicleTypes.h`.
- **Tests:** `VehicleSbcTest`; UI: `FleetSbcColorsUITest::_testSbcLabelAndBalloon`.

### `src/Vehicle/VehicleSbc.cc`

- **Status:** added by the fork
- **Commits:** `d48e69f67` feat(fleet): download the logs of every vehicle and record operator actions; `835dcee0f`
  feat(fleet): track the onboard SBC of every vehicle; `d825993a9` feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** decodes `HEARTBEAT` (`system_status` `MAV_STATE_ACTIVE` is `Running`; `CRITICAL`, `EMERGENCY` and
  `FLIGHT_TERMINATION` are `Error`; anything else is `Idle`; no heartbeat for 5 s is `Lost`), `ONBOARD_COMPUTER_STATUS`
  (hottest core or the board temperature, mean core load, RAM, first storage, uptime) and `COMPONENT_INFORMATION_BASIC`
  (`software_version`, `model_name` as the host name, `serial_number`). `logUrl` comes from
  `BeSwarmFleetSettings::sbcLogUrl(id, hostname)` and follows `sbcChanged`. The commands go to component 191 through
  `sendMavCommandWithHandler()`: `MAV_CMD_USER_1` start, `MAV_CMD_USER_2` stop, `MAV_CMD_USER_3` restart the script, and
  `MAV_CMD_PREFLIGHT_REBOOT_SHUTDOWN` with param3 = 1 reboots the computer. Each result goes to `FleetOperatorLog`
  ("SBC: start script", "SBC: reboot") and a refused command to an app message.
- **Why:** see the header. The SBC side of these messages and commands is `deploy/beswarm/sbc/beswarm_sbc_status.py`
  (platform-and-build area, tested by `tools/tests/test_beswarm_sbc_status.py`): change both sides together.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs: `Vehicle::sendMavCommandWithHandler()`,
  `VehicleTypes::MavCmdAckHandlerInfo_t` and `MavCmdResultFailureCode_t`, `Vehicle::id()`, `QGC::showAppMessage()`, the
  MAVLink decoders. Fork APIs: `BeSwarmFleetSettings::sbcLogUrl()`, `sbcChanged`, `FleetOperatorLog`. Logging category
  `Vehicle.VehicleSbc`.
- **Tests:** `VehicleSbcTest`, `FleetGoNoGoModelTest::_testSbcAndFirmware`.

## Fleet messages

### `src/Vehicle/FleetMessageModel.h`

- **Status:** added by the fork
- **Commits:** `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **Purpose:** declares the message list of every vehicle, newest first (`QAbstractListModel`, `QML_ELEMENT`,
  `QML_UNCREATABLE("Owned by MultiVehicleManager")`, constructed with the manager): roles `vehicleId`, `componentId`,
  `severity`, `text` (HTML escaped), `plainText` and `time`; properties `count` and `vehicleSummaries`
  (`{ vehicleId, total, warnings, errors }` per vehicle id that is connected or has messages); `knownVehicleIds()`,
  `Q_INVOKABLE` methods `clearAll()` and `clearVehicle(id)`, `reset()`, signal `wasReset`, the test hook
  `appendForTest()` under `QGC_UNITTEST_BUILD`, and `kMaxMessages` 2000.
- **Why:** the operator reads and filters the messages of the whole fleet in one window, also those of a vehicle that
  went away.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; owned by `MultiVehicleManager` (`fleetMessages`).
- **Tests:** `FleetMessageModelTest`; UI: `FleetMultiVehicleUITest` (`_testMessagesWindowListTab`,
  `_testMessagesWindowColumnsTab`, `_testVehicleMessagesTabOpensFleetWindow`).

### `src/Vehicle/FleetMessageModel.cc`

- **Status:** added by the fork
- **Commits:** `34b07e108` feat(fleet): collect and filter the messages of every vehicle; `c99b3e530` feat(fleet): add
  the multi-vehicle fleet interfaces
- **Purpose:** on `MultiVehicleManager::vehicleAdded` connects to the vehicle's `statusTextLogged` and prepends each
  message, with a plain text copy (tags removed, the five HTML entities decoded) and the arrival time; drops the oldest
  past 2000. `clearAll()` and `clearVehicle()` also call `Vehicle::clearMessages()` on the connected vehicles, so the
  upstream message list empties too; `reset()` (Restart All, test setup) empties only this list and emits `wasReset`. A
  warning is severity 4 or 5, an error 0 to 3.
- **Why:** see the header.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs: `MultiVehicleManager::vehicles()`,
  `getVehicleById()`, `vehicleAdded`, `vehicleRemoved`; `Vehicle::clearMessages()`. Fork API:
  `Vehicle::statusTextLogged`. Logging category `Vehicle.FleetMessageModel`.
- **Tests:** `FleetMessageModelTest`, `FleetRestartControllerTest::_testRestartClearsEverything`.

### `src/Vehicle/FleetMessageFilterModel.h`

- **Status:** added by the fork
- **Commits:** `c99b3e530` feat(fleet): add the multi-vehicle fleet interfaces
- **Purpose:** declares one view of the fleet messages (`QSortFilterProxyModel`, `QML_ELEMENT`): properties `count`,
  `vehicleId` (-1 shows every vehicle not hidden, an id shows only that vehicle), `maxSeverity` (0 to 7, default 7),
  `textFilter` (case-insensitive) and `hiddenVehicleIds`; `Q_INVOKABLE` methods `vehicleShown()`, `setVehicleShown()`,
  `showOnlyVehicle()` and `showAllVehicles()`.
- **Why:** the messages window shows the list of all vehicles and one column per vehicle, each with its own filter, over
  a single shared list.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; instantiated in `src/FlyView/FleetMessagesWindow.qml`.
- **Tests:** `FleetMessageModelTest` (`_testFilterByVehicle`, `_testFilterBySeverityAndText`,
  `_testFilterByTextUsesPlainText`).

### `src/Vehicle/FleetMessageFilterModel.cc`

- **Status:** added by the fork
- **Commits:** `34b07e108` feat(fleet): collect and filter the messages of every vehicle; `c99b3e530` feat(fleet): add
  the multi-vehicle fleet interfaces
- **Purpose:** takes `MultiVehicleManager::instance()->fleetMessages()` as its source in the constructor, forwards row
  and layout changes to `countChanged`, shows every vehicle again on the source's `wasReset`, and filters in
  `filterAcceptsRow()` by vehicle, severity and the `plainText` role. Filter changes go through `beginFilterChange()`
  and `endFilterChange()`.
- **Why:** see the header.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Uses the Qt API
  `QSortFilterProxyModel::beginFilterChange()` and `endFilterChange()`. Fork APIs:
  `MultiVehicleManager::fleetMessages()`, `FleetMessageModel` roles and `knownVehicleIds()`.
- **Tests:** `FleetMessageModelTest`.

### `src/Vehicle/FleetOperatorLog.h`

- **Status:** added by the fork
- **Commits:** `d48e69f67` feat(fleet): download the logs of every vehicle and record operator actions; `d825993a9`
  feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** declares the record of what the operator did to the fleet (`QAbstractListModel`, `QML_ELEMENT`,
  `QML_SINGLETON`, `instance()`, `create()`): roles `time`, `action`, `vehicles` and `result`; properties `filePath` and
  `count`; `record(action, ids, result)` for C++, `Q_INVOKABLE` methods `recordFromQml()` and `exportCsv(path)`; the
  test hook `setDirectoryForTest()` under `QGC_UNITTEST_BUILD`.
- **Why:** an after-flight review needs a timed record of every fleet command, its target vehicles and its result.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; QML module `QGC`; written by `FleetCommandController`,
  `FleetRestartController`, `FleetRtlLayers`, `VehicleSbc`, `FleetGeoController`, `FleetMissionController`,
  `FleetParameterController`, `FleetParameterProfiles`, `FleetLogDownloader` and `FleetGoNoGoWindow.qml`; read by
  `FleetOperatorLogWindow.qml` and `FleetFlightRecorder`.
- **Tests:** `FleetOperatorLogTest`; UI: `FleetToolsUITest`.

### `src/Vehicle/FleetOperatorLog.cc`

- **Status:** added by the fork
- **Commits:** `d48e69f67` feat(fleet): download the logs of every vehicle and record operator actions; `d825993a9`
  feat(fleet): add the phase 2 fleet interfaces
- **Purpose:** appends each record at once, one line per action, to `<savePath>/BeSwarm/OperatorLog/yyyy-MM-dd.csv` (the
  file of the day of the record): ISO time, action, vehicle ids separated by spaces and result, separated by `;`, with
  `"` around a field that holds `;`, `"` or a new line. The in-memory rows show the ids as "1, 2" or "fleet" when there
  are none. `exportCsv()` copies today's file and returns an error text or an empty string.
- **Why:** writing line by line loses nothing when the program closes or crashes;
  `FleetFlightRecorder::_addOperatorCommands()` parses the same format, so keep the two in step.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs:
  `SettingsManager::instance()->appSettings()->savePath()`. Logging category `Vehicle.FleetOperatorLog`.
- **Tests:** `FleetOperatorLogTest`.

## Fleet flight records

### `src/Vehicle/FleetFlightLog.h`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `c70bf2254` fix(fleet): keep a fleet flight open while armed vehicles are without a link; `30e49ebc7` fix(fleet): keep
  a closed program's flight incomplete and record the closest approach; `db273cc27` feat(fleet): record a summary of
  every fleet flight; `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** declares the plain C++ record of one fleet flight (no `QObject`): input calls `vehicleArmed()`,
  `vehicleDisarmed()`, `vehicleSample()` (with the `VehicleSample` struct), `vehicleMode()`, `vehicleCommLost()`,
  `vehicleCommRegained()`, `vehicleWarning()`, `proximity()`, `closestApproach()` and `operatorCommand()`; queries
  `active()`, `over(nowMs)` and `graceEndMs()`; output `toJson(incomplete)` and the static `csv()`.
- **Why:** the logic of a flight summary (when a flight starts and ends, flight time, distance, battery, waypoints,
  modes, events) is kept apart from the vehicles, so tests feed it made-up times.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; used only by `FleetFlightRecorder`. Qt only
  (`QJsonObject`, `QGeoCoordinate`).
- **Tests:** `FleetFlightLogTest`.

### `src/Vehicle/FleetFlightLog.cc`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `c70bf2254` fix(fleet): keep a fleet flight open while armed vehicles are without a link; `30e49ebc7` fix(fleet): keep
  a closed program's flight incomplete and record the closest approach; `db273cc27` feat(fleet): record a summary of
  every fleet flight; `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** a flight starts at the first arming and is `active()` while a vehicle with a link is armed; it is
  `over()` when none is, and no armed vehicle without a link lost it less than
  `BeSwarmFleetSettings::commLostGraceSec()` ago (default 60 s, 10 to 600 s). Per vehicle it counts flight time while
  armed with a link, maximum relative altitude and distance from home, flown distance (ignoring jumps above 50 m/s),
  battery at start and end, minimum voltage, waypoints, mode segments, warnings (severity 4 or lower), the closest other
  vehicle and the link loss; a vehicle counts as taken off at 1 m of relative altitude or more. `toJson()` writes
  `start`, `end`, `durationSec`, `incomplete`, `totals` (`flew`, `landed`, `lost`, `proximityAlerts`,
  `operatorCommands`, `closest`), `vehicles` and `events`; `csv()` turns that JSON into a table of vehicles and a list
  of events.
- **Why:** the grace keeps a fleet flight whole through a shared radio dropout (`c70bf2254`); the operator sets its
  length (`069af61f2`). The JSON keys are read by the Fleet view pages (`FleetFlightSummaryPage.qml`,
  `FleetSummaryTimeline.qml`): rename them on both sides or not at all.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Fork APIs: `BeSwarmFleetSettings::commLostGraceSec()`
  and `proximityRadiusM()`; the logging category `FleetFlightRecorderLog` from `FleetFlightRecorder.h`.
- **Tests:** `FleetFlightLogTest`.

### `src/Vehicle/FleetFlightRecorder.h`

- **Status:** added by the fork
- **Commits:** `c70bf2254` fix(fleet): keep a fleet flight open while armed vehicles are without a link; `30e49ebc7`
  fix(fleet): keep a closed program's flight incomplete and record the closest approach; `db273cc27` feat(fleet): record
  a summary of every fleet flight; `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** declares the singleton that records fleet flights (`QML_ELEMENT`, `QML_SINGLETON`, `instance()`,
  `create()`): properties `flightActive` and `savedFlights` (file names, newest first); `Q_INVOKABLE` methods
  `loadFlight(fileName)`, `exportCsv(fileName, path)` and `saveIncompleteFlight()`; `folder()`
  (`<savePath>/BeSwarm/FleetFlights`); signals `flightActiveChanged`, `savedFlightsChanged` and
  `flightEnded(fileName, totals)`; `kSampleIntervalMs` 1000.
- **Why:** every fleet flight leaves a summary the operator can open in the Fleet view and export as CSV.
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`; QML module `QGC`; `src/MainWindow/MainWindow.qml` calls
  `saveIncompleteFlight()` in `finishCloseProcess()` before the links close and listens to `flightEnded`.
- **Tests:** `FleetFlightLogTest`; UI: `FleetViewUITest` (`_testFlightEndedNotice`, `_testFlightSummary`).

### `src/Vehicle/FleetFlightRecorder.cc`

- **Status:** added by the fork
- **Commits:** `a5d18eaa2` fix(fleet): save the flight summary atomically and say when it failed; `c70bf2254`
  fix(fleet): keep a fleet flight open while armed vehicles are without a link; `98dc7a8f0` fix(fleet): count the
  closest approach only while a vehicle of the pair flies; `30e49ebc7` fix(fleet): keep a closed program's flight
  incomplete and record the closest approach; `db273cc27` feat(fleet): record a summary of every fleet flight;
  `921689031` feat(fleet): add the Fleet view interfaces
- **Purpose:** connects to every vehicle (`armedChanged`, `flightModeChanged`,
  `VehicleLinkManager::communicationLostChanged`, `textMessageReceived`), to `MultiVehicleManager::vehicleAdded` and
  `vehicleRemoved` (a removed vehicle counts as lost) and to `FleetProximityMonitor::pairEntered` and `pairLeft`. A
  flight starts when a vehicle with a link arms; while it lasts, a 1 s timer samples every armed vehicle with a link
  (position, facts `altitudeRelative` and `distanceToHome`, first battery's `percentRemaining` and `voltage`, mission
  index and count without home, `mavlinkLossPercent()`) and the nearest vehicle from `FleetProximityMonitor::nearest()`
  when one of the two is underway. When only armed vehicles without a link are left, a single-shot timer waits for the
  grace end. At the end it adds the operator log lines of the flight's time span and writes
  `fleet-flight-yyyyMMdd-HHmmss.json` (with `-2`, `-3` ... when taken) through `QSaveFile`, then emits `flightEnded`
  unless the flight is incomplete. `saveIncompleteFlight()` (also on `aboutToQuit`) saves the flight in progress as
  incomplete and stops recording, because closing the links would otherwise end it as if every vehicle was lost
  (`30e49ebc7`). `loadFlight()` and `exportCsv()` only accept a bare file name of the folder.
- **Why:** see the header; the atomic save leaves no truncated summary after a crash (`a5d18eaa2`).
- **Registered in / depends on:** `src/Vehicle/CMakeLists.txt`. Upstream APIs:
  `SettingsManager::appSettings()->savePath()`; `Vehicle::armedChanged`, `flightModeChanged`, `textMessageReceived`,
  `coordinate()`, `vehicleFactGroup()`, `batteries()`, `missionManager()->missionItems()` and `currentIndex()`,
  `firmwarePlugin()->sendHomePositionToVehicle()`, `mavlinkLossPercent()`, `underway()`, `armed()`, `flightMode()`;
  `VehicleLinkManager::communicationLostChanged`; `MultiVehicleManager::vehicles()`, `getVehicleById()`, `vehicleAdded`,
  `vehicleRemoved`. Fork APIs: `FleetFlightLog`, `FleetProximityMonitor`, the file format of `FleetOperatorLog`. Logging
  category `Vehicle.FleetFlightRecorder`.
- **Tests:** `FleetFlightLogTest` (`_testRecorderSavesFile`, `_testRecorderClosestFromAlert`,
  `_testRecorderClosestOnlyWhileFlying`, `_testRecorderKeepsFlightWhileLinkLost`, `_testSaveIncompleteStopsRecording`).

## Tests: shared base and test list

### `test/Vehicle/CMakeLists.txt`

- **Status:** modified upstream file
- **Commits:** `db273cc27` feat(fleet): record a summary of every fleet flight; `4beed2962c09364b` feat(fleet): warn
  when two vehicles get too close; `3f22ce359` feat(fleet): hold, change the mode of and start the mission of every
  vehicle; `d48e69f67` feat(fleet): download the logs of every vehicle and record operator actions; `12c286e54`
  feat(fleet): add fleet targets, staggered takeoff and RTL altitude layers; `c3e1f9460` feat(fleet): keep fleet
  parameter profiles and apply them; `71e8e58a4` feat(fleet): evaluate go/no-go checks for every vehicle; `6caa218c1`
  feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids; `835dcee0f` feat(fleet): track the onboard SBC
  of every vehicle; `0d0dbc4cd` feat(fleet): compare the parameters of every vehicle; `8b871a5f7` feat(fleet): forget
  every vehicle without closing the app; `eff0a268e` feat(fleet): set a parameter on several vehicles across firmware
  renames; `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons; `34b07e108` feat(fleet):
  collect and filter the messages of every vehicle; `eff8cbe6e` feat(fleet): mute the speech of chosen vehicles;
  `b164b01ee` feat(fleet): send RTL or Land to every vehicle with configurable retries
- **What changed:** adds 36 file names to `target_sources(QGCUnitTests PRIVATE ...)`, in alphabetical order among
  upstream's: `BeSwarmFleetSettingsTest`, the 13 `Fleet*Test` pairs, `FleetTestBase`, `VehicleAudioMuteTest`,
  `VehiclePrearmReasonsTest` and `VehicleSbcTest` (`.cc` and `.h` each). Adds 17 `add_qgc_test` lines in alphabetical
  order: `BeSwarmFleetSettingsTest LABELS Unit Vehicle`; `FleetFlightLogTest`, `FleetMessageModelTest`,
  `FleetProximityMonitorTest`, `VehicleAudioMuteTest` and `VehiclePrearmReasonsTest` with `LABELS Integration Vehicle`;
  `FleetCommandControllerTest` with `LABELS Integration Vehicle TIMEOUT 360`; the other `Fleet*Test` and
  `VehicleSbcTest` with `LABELS Integration Vehicle TIMEOUT 240`. `FleetTestBase` has no `add_qgc_test`.
- **Why:** each test must be compiled into `QGCUnitTests` and get a CTest entry; the longer timeouts cover tests that
  connect several MockLink vehicles.
- **Re-apply on conflict:** take upstream's file and add the fork's source names and `add_qgc_test` lines back in
  alphabetical order; `git diff 6eb58f084 master -- test/Vehicle/CMakeLists.txt | grep '^+[^+]'` lists them. If upstream
  changes the `add_qgc_test` signature or the label names, adapt the 17 lines and keep each test's labels and timeout.
  `test/MissionManager/FleetGeoControllerTest` and `FleetMissionControllerTest` include `FleetTestBase.h` through
  upstream's `target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})` of this file: keep
  that line or give those tests another include path.
- **Tests:** the build of `QGCUnitTests`; `ctest --test-dir build -N` must list each of the 17 tests.

### `test/Vehicle/FleetTestBase.h`

- **Status:** added by the fork
- **Commits:** `eab26d5b8` feat(fleet): build the SBC log address from 100 + MAV_SYSID; `6caa218c1` feat(fleet): color
  vehicles by MAV_SYSID and warn about duplicate ids; `835dcee0f` feat(fleet): track the onboard SBC of every vehicle;
  `eff8cbe6e` feat(fleet): mute the speech of chosen vehicles
- **Purpose:** declares `FleetTestBase`, a `UnitTest` base whose `init()` and `cleanup()` are protected slots, with
  helpers to connect MockLink vehicles: `_connectVehicle(autopilot, arm, vehicleType, options, systemId, boardUid)`
  (PX4, ArduCopter or ArduPlane), `_connectVehicleWithSbc()`, `_connectExtraLink(systemId, boardUid)` (a second link
  that joins an existing vehicle with the same id), `_link()`, `_setCommLost()` and `_disconnectLinks()`.
- **Why:** most fleet tests need several vehicles, comm loss on demand and a clean vehicle list between test functions.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (sources only, no `add_qgc_test`). Base of every
  fork test in `test/Vehicle` except `BeSwarmFleetSettingsTest` and `FleetCommandControllerTest`, and of
  `test/MissionManager/FleetGeoControllerTest` and `FleetMissionControllerTest`. Upstream: `UnitTest`,
  `MockConfiguration::Options`, `SharedLinkInterfacePtr`.
- **Tests:** the tests that derive from it.

### `test/Vehicle/FleetTestBase.cc`

- **Status:** added by the fork
- **Commits:** `eab26d5b8` feat(fleet): build the SBC log address from 100 + MAV_SYSID; `b4a0d1b10` fix(plan): leave
  armed vehicles and unchanged fences out of the fleet fence; `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and
  warn about duplicate ids; `835dcee0f` feat(fleet): track the onboard SBC of every vehicle; `eff8cbe6e` feat(fleet):
  mute the speech of chosen vehicles
- **Purpose:** `init()` ignores the ArduPilot MockLink's `GIMBAL_MANAGER_INFORMATION` retry warning, calls
  `MultiVehicleManager::init()`, clears the mutes and `fleetMessages()`, and empties
  `BeSwarmFleetSettings::sbcLogUrlTemplate` (restored in `cleanup()`) so that no test reaches the fleet network.
  `_connectVehicle()` starts the MockLink, expects the "Connected to Vehicle N" app message for every vehicle after the
  first, and waits for `isInitialConnectComplete()` (and for `armed()` when asked). `_startArduCopterLink()` sets
  `MockConfiguration::setSystemId()` and the fork's `setBoardUid()`. `_setCommLost()` waits for the MockLink worker so
  that no heartbeat arrives afterwards. `_disconnectLinks()` waits until every vehicle is removed and deleted.
- **Why:** see the header; waiting for the vehicles to be deleted keeps one from outliving the application at the end of
  the run.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`. Upstream APIs: `MockLink::startPX4MockLink()`,
  `startAPMArduCopterMockLink()`, `startAPMArduPlaneMockLink()`, `startMockLink()`, `setCommLost()`,
  `waitForWorkerIdle()`, `vehicleId()`; `MockConfiguration::setFirmwareType()`, `setVehicleType()`, `setSystemId()`,
  `OptionCompanionParams`; `UnitTest::ignoreLogMessage()`, `expectAppMessage()`, `verifyExpectedLogMessage()`,
  `waitForCondition()`, `dumpFailureContextIfTestFailed()`, `settleEventLoopForCleanup()`, `TestTimeout::longMs()`. Fork
  APIs: `MockConfiguration::setBoardUid()` and the simulated SBC of `MockLink` (`src/Comms/MockLink`, platform-and-build
  area), `MultiVehicleManager::clearVehicleAudioMutes()` and `fleetMessages()`, `BeSwarmFleetSettings`.
- **Tests:** the tests that derive from it.

## Tests of the vehicle-area classes

### `test/Vehicle/BeSwarmFleetSettingsTest.h`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `3f22ce359` feat(fleet): hold, change the mode of and start the mission of every vehicle; `6caa218c1` feat(fleet):
  color vehicles by MAV_SYSID and warn about duplicate ids
- **Purpose:** declares `BeSwarmFleetSettingsTest` (a plain `UnitTest`, friend of `BeSwarmFleetSettings`) with 9 test
  functions: `_testDefaults`, `_testColorsPersist`, `_testSbcLogUrl`, `_testGroupsAndRtlOriginals`,
  `_testSettingsPersist`, `_testProximityDefaults`, `_testProximityRadiusClamped`, `_testCommLostGrace` and
  `_testMissionOffsets`.
- **Why:** the settings feed every fleet feature; their defaults, limits and persistence are checked without vehicles.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`
  (`add_qgc_test(BeSwarmFleetSettingsTest LABELS Unit Vehicle)`).
- **Tests:** is the test of `BeSwarmFleetSettings`.

### `test/Vehicle/BeSwarmFleetSettingsTest.cc`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `3f22ce359` feat(fleet): hold, change the mode of and start the mission of every vehicle; `eab26d5b8` feat(fleet):
  build the SBC log address from 100 + MAV_SYSID; `b351b5088` fix(fleet): stop the fleet log download when its vehicle
  goes away; `6caa218c1` feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids
- **Purpose:** `init()` saves and empties the `QSettings` group `BeSwarmFleet` and `cleanup()` puts it back, so the test
  leaves the user's settings as they were. Each test builds its own `BeSwarmFleetSettings` (private constructor, reached
  as a friend) and a second one to check what was persisted: defaults, color entries and the automatic palette, the SBC
  log address placeholders and overrides, groups and stored RTL altitudes, the clamps of the proximity radius (0.5 to
  100 m) and of the comm-lost grace (10 to 600 s), and the mission offsets. Registered with
  `UT_REGISTER_TEST(BeSwarmFleetSettingsTest, TestLabel::Unit, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`. `UnitTest::expectLogMessage()` for the unknown offset
  mode warning.
- **Tests:** is the test of `BeSwarmFleetSettings`.

### `test/Vehicle/FleetCommandControllerTest.h`

- **Status:** added by the fork
- **Commits:** `c37ab5bdc` fix(fleet): start the mission only on the vehicles its confirmation showed; `86a444f84`
  fix(fleet): let HOLD ALL stop vehicles that are still taking off; `804c44f8f` fix(fleet): skip a vehicle that lost its
  link while waiting for its mission start; `db273cc27` feat(fleet): record a summary of every fleet flight; `3f22ce359`
  feat(fleet): hold, change the mode of and start the mission of every vehicle; `e15e056d8` fix(fleet): refuse fleet
  commands without a target and record every command; `12c286e54` feat(fleet): add fleet targets, staggered takeoff and
  RTL altitude layers; `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons; `d8afb7ba78db041d`
  fix(fleet): let Land and RTL reach a vehicle whose arming is already on its way; `41f6be4bc` feat(fleet): reboot every
  connected autopilot; `1957b178d` feat(fleet): take off every vehicle on the ground to 5 m; `f70d0589d` feat(fleet):
  send RTL and Land the configured number of times at the configured interval; `b164b01ee` feat(fleet): send RTL or Land
  to every vehicle with configurable retries
- **Purpose:** declares `FleetCommandControllerTest` (a plain `UnitTest` with its own MockLink helpers: `_startLink`,
  `_connectVehicle`, `_takeOff`, `_writeMission`, `_setCommLost`, `_setAttempts`, `_setInterval`, the `_ignore*Noise`
  helpers and readers of `vehicleStatus`) with 42 test functions, two of them data driven (`_testCommandAllSucceeds`,
  `_testTakeoffAll`): RTL and Land resends and retries, skipped and unsupported vehicles, link loss and removal, cancel,
  settings snapshots, Takeoff steps and timeouts, Reboot, Force arm, targets and `restrictToTargets`, staggered
  commands, Hold, SetMode, `commonFlightModes()`, Start mission and `missionItemCount()`.
- **Why:** each rule of the controller, and each fix in its history, has a test.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`
  (`add_qgc_test(FleetCommandControllerTest LABELS Integration Vehicle TIMEOUT 360)`).
- **Tests:** is the test of `FleetCommandController`.

### `test/Vehicle/FleetCommandControllerTest.cc`

- **Status:** added by the fork
- **Commits:** `c37ab5bdc` fix(fleet): start the mission only on the vehicles its confirmation showed; `86a444f84`
  fix(fleet): let HOLD ALL stop vehicles that are still taking off; `804c44f8f` fix(fleet): skip a vehicle that lost its
  link while waiting for its mission start; `db273cc27` feat(fleet): record a summary of every fleet flight; `3f22ce359`
  feat(fleet): hold, change the mode of and start the mission of every vehicle; `e15e056d8` fix(fleet): refuse fleet
  commands without a target and record every command; `12c286e54` feat(fleet): add fleet targets, staggered takeoff and
  RTL altitude layers; `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons; `d8afb7ba78db041d`
  fix(fleet): let Land and RTL reach a vehicle whose arming is already on its way; `e4470ffd4` style: fix lint findings
  in fleet action files; `41f6be4bc` feat(fleet): reboot every connected autopilot; `1957b178d` feat(fleet): take off
  every vehicle on the ground to 5 m; `f70d0589d` feat(fleet): send RTL and Land the configured number of times at the
  configured interval; `b164b01ee` feat(fleet): send RTL or Land to every vehicle with configurable retries
- **Purpose:** connects PX4 and ArduPilot MockLink vehicles, drives the controller and checks `vehicleStatus` per
  vehicle. `init()` sets `fleetCommandAttempts` to 1 and `fleetCommandIntervalSec` to 1 (restored in `cleanup()`).
  Registered with `UT_REGISTER_TEST(FleetCommandControllerTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`. Upstream: `MockLink`, `MissionManager` and
  `MissionItem` (to write a mission), `SettingsManager::flyViewSettings()`, `VehicleReadiness`. Fork: the
  `FlyViewSettings` facts `fleetCommandAttempts` and `fleetCommandIntervalSec`,
  `VehicleReadiness::takeoffArmFlightMode()`.
- **Tests:** is the test of `FleetCommandController`.

### `test/Vehicle/FleetDuplicateIdDetectorTest.h`

- **Status:** added by the fork
- **Commits:** `b0344d915` fix(fleet): ignore stalled heartbeat streams in the duplicate id detector; `6caa218c1`
  feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids
- **Purpose:** declares `FleetDuplicateIdDetectorTest` (`FleetTestBase`) with 7 test functions: the heartbeat counter
  for one vehicle, two vehicles, repeated packets, fast sources and a stalled stream, the same id across two links with
  different board ids, and a redundant link of one board that is not a duplicate.
- **Why:** the detector must warn about real duplicates and never about a single vehicle on two links or a bursty link.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetDuplicateIdDetector`.

### `test/Vehicle/FleetDuplicateIdDetectorTest.cc`

- **Status:** added by the fork
- **Commits:** `b0344d915` fix(fleet): ignore stalled heartbeat streams in the duplicate id detector; `6caa218c1`
  feat(fleet): color vehicles by MAV_SYSID and warn about duplicate ids
- **Purpose:** feeds `FleetDuplicateIdDetector::HeartbeatCounter::add()` with made-up sequence numbers and times, and
  for the link cases connects an ArduCopter MockLink with a board uid and a second link with `_connectExtraLink()`
  (another uid or the same). Registered with
  `UT_REGISTER_TEST(FleetDuplicateIdDetectorTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; the fork's
  `MockConfiguration::setBoardUid()`.
- **Tests:** is the test of `FleetDuplicateIdDetector`.

### `test/Vehicle/FleetFlightLogTest.h`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `c70bf2254` fix(fleet): keep a fleet flight open while armed vehicles are without a link; `98dc7a8f0` fix(fleet):
  count the closest approach only while a vehicle of the pair flies; `30e49ebc7` fix(fleet): keep a closed program's
  flight incomplete and record the closest approach; `db273cc27` feat(fleet): record a summary of every fleet flight
- **Purpose:** declares `FleetFlightLogTest` (`FleetTestBase`) with 18 test functions: 13 on `FleetFlightLog` with
  made-up times (flight boundaries, vehicle numbers, how a vehicle's flight ended, lost vehicles, the comm-lost grace
  and its setting, mode segments, events and totals, incomplete flights, CSV, closest approach with and without an
  alert) and 5 on `FleetFlightRecorder` with MockLink vehicles; `_testSaveIncompleteStopsRecording` runs last because it
  stops the recorder for good.
- **Why:** the flight summary must start, continue and end at the right times and carry the right numbers.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`LABELS Integration Vehicle`).
- **Tests:** is the test of `FleetFlightLog` and `FleetFlightRecorder`.

### `test/Vehicle/FleetFlightLogTest.cc`

- **Status:** added by the fork
- **Commits:** `069af61f2` feat(fleet): let the operator set how long a lost link keeps the fleet flight open;
  `c70bf2254` fix(fleet): keep a fleet flight open while armed vehicles are without a link; `98dc7a8f0` fix(fleet):
  count the closest approach only while a vehicle of the pair flies; `30e49ebc7` fix(fleet): keep a closed program's
  flight incomplete and record the closest approach; `db273cc27` feat(fleet): record a summary of every fleet flight
- **Purpose:** `init()` sets the proximity radius to 2 m and the comm-lost grace to its default (both restored in
  `cleanup()`); the recorder tests silence the proximity speech with `FleetProximityMonitor::setSpeakerForTest()` and
  export CSV into a `QTemporaryDir`. Registered with
  `UT_REGISTER_TEST(FleetFlightLogTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `FleetFlightLog`,
  `FleetFlightRecorder`, `FleetProximityMonitor`, `FleetCommandController`, `BeSwarmFleetSettings`.
- **Tests:** is the test of `FleetFlightLog` and `FleetFlightRecorder`.

### `test/Vehicle/FleetGoNoGoModelTest.h`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `71e8e58a4`
  feat(fleet): evaluate go/no-go checks for every vehicle
- **Purpose:** declares `FleetGoNoGoModelTest` (`FleetTestBase`) with 8 test functions: one row per vehicle, not ready
  is No-Go, comm lost is No-Go with unknown checks, armed is In flight, thresholds from the settings, SBC and firmware
  checks, duplicate id is No-Go, and the refresh only while `active`.
- **Why:** the board's verdict must follow each check.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetGoNoGoModel`.

### `test/Vehicle/FleetGoNoGoModelTest.cc`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `71e8e58a4`
  feat(fleet): evaluate go/no-go checks for every vehicle
- **Purpose:** connects ArduCopter MockLink vehicles (some with the simulated SBC, whose state it sets with the fork's
  `MockLink::setSbcSystemStatus()`; one duplicate through `_connectExtraLink()`) and reads the rows of a
  `FleetGoNoGoModel`; `init()` saves `minSatellites` and `cleanup()` restores it. Registered with
  `UT_REGISTER_TEST(FleetGoNoGoModelTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `MockLink` SBC test API.
- **Tests:** is the test of `FleetGoNoGoModel`.

### `test/Vehicle/FleetMessageModelTest.h`

- **Status:** added by the fork
- **Commits:** `34b07e108` feat(fleet): collect and filter the messages of every vehicle
- **Purpose:** declares `FleetMessageModelTest` (`FleetTestBase`) with 11 test functions on `FleetMessageModel` and
  `FleetMessageFilterModel`: newest first, per-vehicle summaries, filters by vehicle, severity and text (on the plain
  text), clear all, clear one vehicle, reset, HTML escaping, messages of a removed vehicle kept, and the 2000 message
  cap.
- **Why:** the fleet messages window depends on these rules.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`LABELS Integration Vehicle`).
- **Tests:** is the test of `FleetMessageModel` and `FleetMessageFilterModel`.

### `test/Vehicle/FleetMessageModelTest.cc`

- **Status:** added by the fork
- **Commits:** `34b07e108` feat(fleet): collect and filter the messages of every vehicle
- **Purpose:** connects two MockLink vehicles, makes them send status texts with `MockLink::sendStatusTextMessage()` and
  checks the shared list and the filters; the cap test fills the list with `FleetMessageModel::appendForTest()`.
  Registered with `UT_REGISTER_TEST(FleetMessageModelTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`.
- **Tests:** is the test of `FleetMessageModel` and `FleetMessageFilterModel`.

### `test/Vehicle/FleetOperatorLogTest.h`

- **Status:** added by the fork
- **Commits:** `e15e056d8` fix(fleet): refuse fleet commands without a target and record every command; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions
- **Purpose:** declares `FleetOperatorLogTest` (`FleetTestBase`) with 3 test functions: a record writes the CSV line, a
  fleet command is recorded with its result, and replaced and stopped commands are recorded.
- **Why:** the operator log is the record of what was sent; its format is also read back by `FleetFlightRecorder`.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetOperatorLog` and of the recording in `FleetCommandController`.

### `test/Vehicle/FleetOperatorLogTest.cc`

- **Status:** added by the fork
- **Commits:** `e15e056d8` fix(fleet): refuse fleet commands without a target and record every command; `d48e69f67`
  feat(fleet): download the logs of every vehicle and record operator actions
- **Purpose:** points the log at a `QTemporaryDir` with `FleetOperatorLog::setDirectoryForTest()` and sets
  `fleetCommandAttempts` to 1 (both undone in `cleanup()`), then reads today's file. Registered with
  `UT_REGISTER_TEST(FleetOperatorLogTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header; the test never writes into the user's save path.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `FleetCommandController`;
  `SettingsManager::flyViewSettings()`.
- **Tests:** is the test of `FleetOperatorLog`.

### `test/Vehicle/FleetProximityMonitorTest.h`

- **Status:** added by the fork
- **Commits:** `4beed2962c09364b` feat(fleet): warn when two vehicles get too close
- **Purpose:** declares `FleetProximityMonitorTest` (`FleetTestBase`, friend of `FleetProximityMonitor`) with 9 test
  functions: 3D distance, alert below the radius, hysteresis, the "one of them flies" rule, lost and no-fix vehicles
  left out, the off switch, speech every 5 s, closest pair first, and samples taken from real vehicles.
- **Why:** the alert must fire when it should and only then.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`LABELS Integration Vehicle`).
- **Tests:** is the test of `FleetProximityMonitor`.

### `test/Vehicle/FleetProximityMonitorTest.cc`

- **Status:** added by the fork
- **Commits:** `4beed2962c09364b` feat(fleet): warn when two vehicles get too close
- **Purpose:** builds its own monitor (private constructor, as a friend) and calls `evaluateSamples()` with made-up
  samples and times, catching the speech with `setSpeakerForTest()`; `_testFromVehicles` uses MockLink vehicles.
  `init()` turns the alert on with a 2 m radius and `cleanup()` restores both settings. Registered with
  `UT_REGISTER_TEST(FleetProximityMonitorTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `BeSwarmFleetSettings`.
- **Tests:** is the test of `FleetProximityMonitor`.

### `test/Vehicle/FleetRestartControllerTest.h`

- **Status:** added by the fork
- **Commits:** `cae1b8c07` fix(fleet): forget the fleet state on Restart All and drop dead links; `8b871a5f7`
  feat(fleet): forget every vehicle without closing the app
- **Purpose:** declares `FleetRestartControllerTest` (`FleetTestBase`) with 4 test functions: Restart All clears the
  vehicles, mutes and messages; reconnects a static link; forgets the duplicate ids and the sent fence and rally; and
  ignores a second call while restarting.
- **Why:** Restart All must leave a clean fleet state and bring the operator's links back.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetRestartController`.

### `test/Vehicle/FleetRestartControllerTest.cc`

- **Status:** added by the fork
- **Commits:** `cae1b8c07` fix(fleet): forget the fleet state on Restart All and drop dead links; `8b871a5f7`
  feat(fleet): forget every vehicle without closing the app
- **Purpose:** connects MockLink vehicles (one with an extra link for a duplicate id, messages added with
  `appendForTest()`), runs `restartAll()` and checks `MultiVehicleManager`, `FleetMessageModel`,
  `FleetMessageFilterModel`, `FleetDuplicateIdDetector`, `FleetGeoController` and `LinkManager` afterwards. Registered
  with `UT_REGISTER_TEST(FleetRestartControllerTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `MockConfiguration`;
  `FleetGeoController` (planning-and-tools area).
- **Tests:** is the test of `FleetRestartController`.

### `test/Vehicle/FleetRtlLayersTest.h`

- **Status:** added by the fork
- **Commits:** `71d94241a` fix(fleet): put the RTL altitude back only where the layer is still there; `12c286e54`
  feat(fleet): add fleet targets, staggered takeoff and RTL altitude layers
- **Purpose:** declares `FleetRtlLayersTest` (`FleetTestBase`) with 8 test functions: enable writes the layers and keeps
  the originals, disable restores them, a new vehicle gets the next layer, restore after a restart of the program, no
  restore when the value is not the layer, layers keep their order across restarts, enable while parameters are loading,
  and `currentAltitude()` reads the vehicle.
- **Why:** the layers change a safety parameter of every vehicle; writing and restoring it must be exact.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetRtlLayers`.

### `test/Vehicle/FleetRtlLayersTest.cc`

- **Status:** added by the fork
- **Commits:** `71d94241a` fix(fleet): put the RTL altitude back only where the layer is still there; `12c286e54`
  feat(fleet): add fleet targets, staggered takeoff and RTL altitude layers
- **Purpose:** connects ArduCopter MockLink vehicles (whose `RTL_ALT_M` is in metres), ignores the parameter-write
  timeout warnings, and resets the singleton with `FleetRtlLayers::resetForTest()`; the restart cases use
  `reloadForTest()`. `cleanup()` restores `returnMode` and clears the stored RTL altitudes of ids 1 to 399. Registered
  with `UT_REGISTER_TEST(FleetRtlLayersTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `ParameterManager`;
  `BeSwarmFleetSettings`.
- **Tests:** is the test of `FleetRtlLayers`.

### `test/Vehicle/VehicleAudioMuteTest.h`

- **Status:** added by the fork
- **Commits:** `eff8cbe6e` feat(fleet): mute the speech of chosen vehicles
- **Purpose:** declares `VehicleAudioMuteTest` (`FleetTestBase`) with 5 test functions: the mute is per vehicle, a muted
  vehicle is silent, its link loss is silent, mute all and clear, and the mute stays with the id but not with new
  vehicles.
- **Why:** the mute hooks are spread over `Vehicle`, `VehicleLinkManager` and `MultiVehicleManager`; this test checks
  them together.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`LABELS Integration Vehicle`).
- **Tests:** is the test of the speech mute in `Vehicle.cc`, `VehicleLinkManager.cc` and `MultiVehicleManager.cc`.

### `test/Vehicle/VehicleAudioMuteTest.cc`

- **Status:** added by the fork
- **Commits:** `eff8cbe6e` feat(fleet): mute the speech of chosen vehicles
- **Purpose:** reads what each vehicle said through the test hook `Vehicle::spokenTextsForTest()` and the
  `audioMutedChanged` signal. Registered with
  `UT_REGISTER_TEST(VehicleAudioMuteTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; the `Vehicle` and
  `MultiVehicleManager` hooks.
- **Tests:** is the test of the speech mute.

### `test/Vehicle/VehiclePrearmReasonsTest.h`

- **Status:** added by the fork
- **Commits:** `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons
- **Purpose:** declares `VehiclePrearmReasonsTest` (`FleetTestBase`) with 5 test functions: reasons collected without
  the prefix, reasons expire, reasons cleared when armed, `runPrearmChecks()` asks the vehicle, and the fleet firmware
  label and support.
- **Why:** the "not armable" balloon and the Go/No-Go `arming` check show these reasons.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`LABELS Integration Vehicle`).
- **Tests:** is the test of the pre-arm reasons and of `firmwareLabel` and `fleetFirmwareSupported` in `Vehicle.cc`.

### `test/Vehicle/VehiclePrearmReasonsTest.cc`

- **Status:** added by the fork
- **Commits:** `82f2c2b60` feat(fleet): force arm chosen vehicles and report pre-arm reasons
- **Purpose:** connects MockLink vehicles, sends `PreArm:` status texts with `MockLink::sendStatusTextMessage()`,
  shortens the expiry with `Vehicle::setPrearmReasonTimeoutForTest()`, and checks with
  `MockLink::receivedMavCommandCount(MAV_CMD_RUN_PREARM_CHECKS)` that `runPrearmChecks()` reached the vehicle (the
  fork's MockLink answers that command). Registered with
  `UT_REGISTER_TEST(VehiclePrearmReasonsTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `MockLink`.
- **Tests:** is the test of the pre-arm reasons.

### `test/Vehicle/VehicleSbcTest.h`

- **Status:** added by the fork
- **Commits:** `835dcee0f` feat(fleet): track the onboard SBC of every vehicle
- **Purpose:** declares `VehicleSbcTest` (`FleetTestBase`) with 6 test functions: state follows the heartbeat, lost and
  back, no SBC, status and info, last message, and commands reach the SBC.
- **Why:** the SBC column of the fleet panel and the Go/No-Go `sbc` check read this object.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `VehicleSbc`.

### `test/Vehicle/VehicleSbcTest.cc`

- **Status:** added by the fork
- **Commits:** `835dcee0f` feat(fleet): track the onboard SBC of every vehicle
- **Purpose:** connects ArduCopter MockLink vehicles with the simulated SBC (`_connectVehicleWithSbc()`) and drives it
  through the fork's MockLink test API (`setSbcSystemStatus()`, `setSbcSilent()`, `sendSbcStatus()`, `sendSbcInfo()`,
  `sendSbcStatusText()`); `init()` sets the log address template to `http://{hostname}.local:25000/` and `cleanup()`
  restores it. Registered with `UT_REGISTER_TEST(VehicleSbcTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `MockLink` SBC test API
  (platform-and-build area); `BeSwarmFleetSettings`.
- **Tests:** is the test of `VehicleSbc`.

## Windows fix of an upstream test

Like the other fixes of upstream tests that only Windows needs ([platform-and-build.md](platform-and-build.md)), this
one could go upstream; once upstream has its own, the merge keeps upstream's version.

### `test/Vehicle/ComponentInformation/ComponentInformationCacheTest.cc`

- **Status:** modified upstream file
- **Commits:** the Windows-tests commit `test: make upstream tests pass on Windows and in other locales`
- **What changed:** `_basic_test()` reads the cached file inside a block, so the `QFile` closes before `_cleanup()`.
- **Why:** Windows cannot delete an open file, so the cleanup left the cached data file of tag 0 behind, and
  `_lru_test()` and `_multi_test()` then found that entry half there (data without meta) and failed.
- **Re-apply on conflict:** close the file before upstream's `_cleanup()` call in `_basic_test()`.
- **Tests:** itself.

## Tests of fleet classes from other areas

These tests sit in `test/Vehicle` but cover classes whose entries are in [planning-and-tools.md](planning-and-tools.md).

### `test/Vehicle/FleetLogDownloaderTest.h`

- **Status:** added by the fork
- **Commits:** `b351b5088` fix(fleet): stop the fleet log download when its vehicle goes away; `d48e69f67` feat(fleet):
  download the logs of every vehicle and record operator actions
- **Purpose:** declares `FleetLogDownloaderTest` (`FleetTestBase`) with 9 test functions on `FleetLogDownloader`
  (`src/AnalyzeView/OnboardLogs`): SBC files over HTTP, a vehicle without an SBC address skipped, a `.bin` from the SBC
  skips the MAVLink download, a tlog without recording, only simple file names downloaded, the same flight not
  overwritten, cancel during the listing, and the vehicle removed while listing or downloading.
- **Why:** the fleet log download talks to every vehicle and SBC at once; these are its edge cases.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetLogDownloader`.

### `test/Vehicle/FleetLogDownloaderTest.cc`

- **Status:** added by the fork
- **Commits:** `b351b5088` fix(fleet): stop the fleet log download when its vehicle goes away; `d48e69f67` feat(fleet):
  download the logs of every vehicle and record operator actions
- **Purpose:** plays the SBC with `FleetLogTestServer`, a `QTcpServer` on localhost that lists and serves files like
  `python -m http.server`, set as a vehicle's log address with `BeSwarmFleetSettings::setSbcLogUrlOverride()`; downloads
  into a `QTemporaryDir`; ignores the MockLink log-list warnings. Registered with
  `UT_REGISTER_TEST(FleetLogDownloaderTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `QtNetwork` (`QTcpServer`,
  `QTcpSocket`); `FleetLogDownloader` and `FleetLogVehicle`.
- **Tests:** is the test of `FleetLogDownloader`.

### `test/Vehicle/FleetParameterCompareModelTest.h`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `0d0dbc4cd`
  feat(fleet): compare the parameters of every vehicle
- **Purpose:** declares `FleetParameterCompareModelTest` (`FleetTestBase`) with 7 test functions on
  `FleetParameterCompareModel` (`src/QmlControls`): rows follow the search, differences marked, cells that cannot be
  compared, the `Fact` behind a cell, columns follow the vehicles, a changed value updates only its row, and an inactive
  model builds nothing.
- **Why:** the "Compare vehicles" tab of the parameter editor shows this model.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetParameterCompareModel`.

### `test/Vehicle/FleetParameterCompareModelTest.cc`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `0d0dbc4cd`
  feat(fleet): compare the parameters of every vehicle
- **Purpose:** compares ArduCopter MockLink vehicles (firmware 4.7.0) with a PX4 and an ArduPlane vehicle, mostly
  through the parameter `WP_SPD` (`_wpSpd()`), with helpers that point the model at a source vehicle and read cells.
  Registered with `UT_REGISTER_TEST(FleetParameterCompareModelTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `ParameterManager`.
- **Tests:** is the test of `FleetParameterCompareModel`.

### `test/Vehicle/FleetParameterControllerTest.h`

- **Status:** added by the fork
- **Commits:** `eff0a268e` feat(fleet): set a parameter on several vehicles across firmware renames
- **Purpose:** declares `FleetParameterControllerTest` (`FleetTestBase`) with 12 test functions on
  `FleetParameterController` (`src/QmlControls`): parameter name aliases across firmware renames, the units mismatch
  reason, a renamed parameter resolved, `prepare()` listing the other vehicles, `applyRawValue()` reaching only the
  selected vehicles, an invalid value, the same value succeeding without a send, `prepareAll()` including the source
  vehicle and selecting the compatible ones, `applyCookedText()` setting all and rejecting an invalid text, a vehicle
  that does not answer, and a target removed while sending.
- **Why:** "Also apply to other vehicles" and "Set on all" write parameters to several vehicles, across firmware
  versions that name them differently.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetParameterController`.

### `test/Vehicle/FleetParameterControllerTest.cc`

- **Status:** added by the fork
- **Commits:** `eff0a268e` feat(fleet): set a parameter on several vehicles across firmware renames
- **Purpose:** writes parameters of ArduCopter MockLink vehicles (firmware 4.7.0), a PX4 and an ArduPlane vehicle, and
  ignores the parameter-write timeout warnings of `Utilities.QGCStateMachine` in `init()`. Registered with
  `UT_REGISTER_TEST(FleetParameterControllerTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `ParameterManager`, `FirmwarePlugin`.
- **Tests:** is the test of `FleetParameterController`.

### `test/Vehicle/FleetParameterProfilesTest.h`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `c3e1f9460`
  feat(fleet): keep fleet parameter profiles and apply them
- **Purpose:** declares `FleetParameterProfilesTest` (`FleetTestBase`) with 7 test functions on
  `FleetParameterProfiles`, `FleetProfileApplyController` and the profile mode of `FleetParameterCompareModel` (all in
  `src/QmlControls`): a profile from a vehicle skips the exclusions, import and export of `.params`, the difference
  count, applying a profile, comparing with a profile, imported old names not applied, and a profile read only once.
- **Why:** profiles feed the Go/No-Go `params` check and the profile apply dialog.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt` (`TIMEOUT 240`).
- **Tests:** is the test of `FleetParameterProfiles` and `FleetProfileApplyController`.

### `test/Vehicle/FleetParameterProfilesTest.cc`

- **Status:** added by the fork
- **Commits:** `0175853ff` fix(params): keep profiles in memory and stop rebuilding the compare table; `c3e1f9460`
  feat(fleet): keep fleet parameter profiles and apply them
- **Purpose:** points the profiles at a `QTemporaryDir` with `FleetParameterProfiles::setProfileDirectoryForTest()`
  (undone and emptied in `cleanup()`) and ignores the parameter-write timeout warnings. Registered with
  `UT_REGISTER_TEST(FleetParameterProfilesTest, TestLabel::Integration, TestLabel::Vehicle)`.
- **Why:** see the header; the test never touches the user's profiles.
- **Registered in / depends on:** `test/Vehicle/CMakeLists.txt`; `FleetTestBase`; `FleetParameterCompareModel`,
  `FleetParameterController`, `FleetParameterProfiles`.
- **Tests:** is the test of `FleetParameterProfiles`.
