pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls
import QGroundControl.FactControls

/// Collapsible list of every connected vehicle with its link state, arming readiness, firmware and speech mute, or a
/// compact telemetry table of them, plus the mute-all and messages buttons, the arm reason balloon and the fleet wide
/// Hold, RTL, Land, flight mode, Takeoff, Start mission, Force Arm and Reboot buttons
Item {
    id: root
    objectName: "flyViewFleetPanel"

    property real maximumHeight
    /// FleetConfirmOverlay which asks for the confirmation of the commands; shared with the Fleet view
    readonly property var confirmOverlay: mainWindow.fleetConfirmOverlay

    /// Fixed enlargement of the whole panel: width, fonts, buttons, fields, dots and icons
    readonly property real contentScale: 1.5
    readonly property real baseFontPointSize: ScreenTools.defaultFontPointSize
    readonly property bool expanded: _expanded
    /// The fleet commands, shared with the Fleet view
    readonly property FleetCommandController controller: mainWindow.fleetController

    readonly property string _expandedSettingsKey: "FlyViewFleetPanelExpanded"
    readonly property string _tableLayoutSettingsKey: "FleetPanelTableLayout"
    readonly property real _fontPointSize: baseFontPointSize * contentScale
    readonly property real _smallFontPointSize: ScreenTools.smallFontPointSize * contentScale
    readonly property real _margin: ScreenTools.defaultFontPixelWidth / 2 * contentScale
    readonly property real _dotSize: ScreenTools.defaultFontPixelHeight * 0.6 * contentScale
    readonly property real _fieldWidth: ScreenTools.defaultFontPixelWidth * 6 * contentScale
    readonly property real _iconSize: ScreenTools.defaultFontPixelHeight * contentScale
    readonly property var _vehicles: QGroundControl.multiVehicleManager.vehicles
    readonly property var _flyViewSettings: QGroundControl.settingsManager.flyViewSettings
    readonly property int _lostCount: _countLostVehicles()
    readonly property int _armedCount: _countArmedVehicles()
    readonly property bool _allMuted: _vehicles.count > 0 && _countMutedVehicles() === _vehicles.count
    readonly property bool _mixedFirmware: _hasMixedFirmware()
    readonly property string _commonSbcVersion: _findCommonSbcVersion()
    readonly property var _duplicateIds: QGroundControl.multiVehicleManager.duplicateDetector.duplicateIds
    readonly property real _stripeWidth: ScreenTools.defaultFontPixelWidth * 0.6 * contentScale
    property bool _expanded: true
    // The vehicles show as a compact telemetry table instead of cards
    property bool _tableLayout: false
    // Flight modes every target vehicle has, refreshed when the target changes and when the list opens
    property var _commonModes: []
    // Clock for the "starts in N s" status of vehicles that wait their turn in a one-by-one command
    property real _nowMs: Date.now()
    // Read by _vehicleColor() so that bindings follow the colors, which are not properties
    property int _colorsRevision: 0
    // Same for the groups and RTL layers, which the options and the vehicle rows show
    property int _optionsRevision: 0
    readonly property string _target: BeSwarmFleetSettings.target
    readonly property var _targetIds: mainWindow.fleetTargetIds
    readonly property bool _targetEmpty: mainWindow.fleetTargetEmpty
    readonly property string _targetWord: mainWindow.fleetTargetWord
    // The summary and the Stop button of a command may take the panel above its maximum height: the panel grows
    // upwards, so the buttons keep their place instead of moving down when they appear
    readonly property real _commandExtrasHeight: (summaryLabel.visible ? summaryLabel.implicitHeight + column.spacing : 0) +
                                                 (stopButton.visible ? stopButton.implicitHeight + column.spacing : 0)

    function _targetVehicles() {
        let targets = []
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle && (_target === "all" || _targetIds.indexOf(vehicle.id) >= 0)) {
                targets.push(vehicle)
            }
        }
        return targets
    }

    function _countArmedAmong(vehicles) {
        return vehicles.filter(vehicle => vehicle.armed).length
    }

    function _groupCount(group) {
        _optionsRevision
        let count = 0
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle && BeSwarmFleetSettings.vehicleGroup(vehicle.id) === group) {
                count++
            }
        }
        return count
    }

    function _layerGroupText(vehicle) {
        _optionsRevision
        if (!vehicle) {
            return ""
        }
        let parts = []
        const layer = FleetRtlLayers.layerFor(vehicle.id)
        if (!isNaN(layer)) {
            // What the vehicle holds, which is the layer unless the write failed or someone changed it since
            const actual = FleetRtlLayers.currentAltitude(vehicle.id)
            parts.push(qsTr("RTL %1 m").arg(isNaN(actual) ? layer : Math.round(actual * 10) / 10))
        }
        const group = BeSwarmFleetSettings.vehicleGroup(vehicle.id)
        if (group !== "") {
            parts.push(qsTr("Group %1").arg(group))
        }
        return parts.join(" · ")
    }

    function _optionChoices(kind) {
        switch (kind) {
        case "target":
            return [
                { value: "all", title: qsTr("All"), text: qsTr("Every connected drone.") },
                { value: "A", title: qsTr("Group %1").arg("A"), text: qsTr("%1 drones in the group.").arg(_groupCount("A")) },
                { value: "B", title: qsTr("Group %1").arg("B"), text: qsTr("%1 drones in the group.").arg(_groupCount("B")) },
                { value: "C", title: qsTr("Group %1").arg("C"), text: qsTr("%1 drones in the group.").arg(_groupCount("C")) },
                { value: "selected", title: qsTr("Selected"), text: qsTr("Only the drones selected on the map.") }
            ]
        case "return":
            return [
                { value: "same", title: qsTr("Same altitude"), text: qsTr("Every drone returns at the RTL altitude it already has.") },
                { value: "layers", title: qsTr("Layers"), text: qsTr("Each drone returns at its own altitude, one layer above the other, so they do not cross.") }
            ]
        }
        return [
            { value: "together", title: qsTr("Together"), text: qsTr("Every drone takes off or lands at the same time.") },
            { value: "oneByOne", title: qsTr("One by one"), text: qsTr("A drone starts after the previous one. RTL never waits.") }
        ]
    }

    function _currentChoice(kind) {
        switch (kind) {
        case "target":
            return BeSwarmFleetSettings.target
        case "return":
            return BeSwarmFleetSettings.returnMode
        }
        return BeSwarmFleetSettings.takeoffLandMode
    }

    function _chipValueText(kind) {
        switch (kind) {
        case "target":
            if (_target === "all") {
                return qsTr("All")
            }
            return _target === "selected" ? qsTr("Selected") : qsTr("Group %1").arg(_target)
        case "return":
            return BeSwarmFleetSettings.returnMode === "layers" ? qsTr("Layers +%1 m").arg(BeSwarmFleetSettings.layerStepM) : qsTr("Same altitude")
        }
        return BeSwarmFleetSettings.takeoffLandMode === "oneByOne" ? qsTr("Every %1 s").arg(BeSwarmFleetSettings.staggerIntervalSec) : qsTr("Together")
    }

    function _chipChanged(kind) {
        switch (kind) {
        case "target":
            return BeSwarmFleetSettings.target !== "all"
        case "return":
            return BeSwarmFleetSettings.returnMode !== "same"
        }
        return BeSwarmFleetSettings.takeoffLandMode !== "together"
    }

    function _chooseOption(kind, value) {
        switch (kind) {
        case "target":
            BeSwarmFleetSettings.target = value
            break
        case "return":
            if (value === "layers") {
                if (!FleetRtlLayers.enabled) {
                    FleetRtlLayers.enable(BeSwarmFleetSettings.layerBaseM, BeSwarmFleetSettings.layerStepM)
                }
            } else if (FleetRtlLayers.enabled) {
                FleetRtlLayers.disable()
            }
            break
        default:
            BeSwarmFleetSettings.takeoffLandMode = value
        }
        optionsPopup.close()
    }

    function _applyLayerFields(baseText, stepText) {
        const base = Number(baseText)
        const step = Number(stepText)
        if (isNaN(base) || isNaN(step) || base < 0 || step < 0) {
            return
        }
        BeSwarmFleetSettings.layerBaseM = base
        BeSwarmFleetSettings.layerStepM = step
        if (FleetRtlLayers.enabled) {
            FleetRtlLayers.enable(base, step)
        }
    }

    function _findCommonSbcVersion() {
        let counts = {}
        let best = ""
        let bestCount = 0
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (!vehicle || !vehicle.sbc || vehicle.sbc.state === VehicleSbc.State.None || vehicle.sbc.softwareVersion === "") {
                continue
            }
            const version = vehicle.sbc.softwareVersion
            counts[version] = (counts[version] || 0) + 1
            if (counts[version] > bestCount) {
                best = version
                bestCount = counts[version]
            }
        }
        return best
    }

    function _sbcStatus(vehicle) {
        const sbc = vehicle ? vehicle.sbc : null
        if (!sbc || sbc.state === VehicleSbc.State.None) {
            return "none"
        }
        switch (sbc.state) {
        case VehicleSbc.State.Lost:
            return "lost"
        case VehicleSbc.State.Error:
            return "warning"
        }
        if (sbc.cpuTemperatureC >= BeSwarmFleetSettings.sbcTemperatureWarnC
                || (sbc.softwareVersion !== "" && _commonSbcVersion !== "" && sbc.softwareVersion !== _commonSbcVersion)) {
            return "warning"
        }
        return sbc.state === VehicleSbc.State.Running ? "running" : "idle"
    }

    function _sbcColor(status) {
        switch (status) {
        case "lost":
            return qgcPal.colorRed
        case "warning":
            return qgcPal.colorOrange
        case "idle":
            return qgcPal.colorBlue
        case "running":
            return qgcPal.colorGreen
        }
        return qgcPal.colorGrey
    }

    /// The color of the vehicle by MAV_SYSID, or an invalid color when it has none
    function _vehicleColor(vehicle) {
        _colorsRevision
        return vehicle ? BeSwarmFleetSettings.vehicleColor(vehicle.id) : null
    }

    function _isDuplicate(vehicle) {
        return vehicle ? _duplicateIds.indexOf(vehicle.id) >= 0 : false
    }

    function _countLostVehicles() {
        let lost = 0
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle && vehicle.vehicleLinkManager.communicationLost) {
                lost++
            }
        }
        return lost
    }

    function _countArmedVehicles() {
        let armed = 0
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle && vehicle.armed) {
                armed++
            }
        }
        return armed
    }

    function _countMutedVehicles() {
        let muted = 0
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle && vehicle.audioMuted) {
                muted++
            }
        }
        return muted
    }

    function _hasMixedFirmware() {
        let firstLabel = undefined
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (!vehicle) {
                continue
            }
            if (firstLabel === undefined) {
                firstLabel = vehicle.firmwareLabel
            } else if (vehicle.firmwareLabel !== firstLabel) {
                return true
            }
        }
        return false
    }

    function _armableStatus(vehicle) {
        if (!vehicle) {
            return "unknown"
        }
        if (vehicle.armed) {
            return "armed"
        }
        const readiness = vehicle.readiness
        if (!readiness) {
            return "unknown"
        }
        if (readiness.canArm) {
            return "ready"
        }
        if (readiness.status === VehicleReadiness.Status.Unknown || readiness.status === VehicleReadiness.Status.Syncing) {
            return "unknown"
        }
        return "notReady"
    }

    function _armableColor(status) {
        switch (status) {
        case "armed":
        case "ready":
            return qgcPal.colorGreen
        case "notReady":
            return qgcPal.colorRed
        }
        return qgcPal.colorGrey
    }

    function _armableText(status) {
        switch (status) {
        case "armed":
            return qsTr("Armed")
        case "ready":
            return qsTr("Ready")
        case "notReady":
            return qsTr("Not ready")
        }
        return qsTr("Unknown")
    }

    function _setExpanded(value) {
        _expanded = value
        QGroundControl.saveBoolGlobalSetting(_expandedSettingsKey, value)
    }

    function _confirmLand() {
        if (!confirmOverlay) {
            return
        }
        confirmOverlay.show([{
            title: qsTr("LAND %1 VEHICLES").arg(_targetWord),
            message: qsTr("%1 armed vehicles will land at their current position.").arg(_countArmedAmong(_targetVehicles())),
            confirmText: qsTr("LAND %1").arg(_targetWord),
            accentColor: qgcPal.colorRed
        }], function() { root.controller.landAll() })
    }

    function _confirmReboot() {
        if (!confirmOverlay) {
            return
        }
        const targets = _targetVehicles()
        const count = targets.length
        const armed = _countArmedAmong(targets)
        let message = qsTr("%1 vehicles will reboot their flight controller and lose their link until it restarts.").arg(count)
        if (armed > 0) {
            message += "\n" + qsTr("WARNING: %1 of them are ARMED.").arg(armed)
        }
        confirmOverlay.show([{
            title: qsTr("REBOOT %1 AUTOPILOTS").arg(_targetWord),
            message: message,
            confirmText: qsTr("REBOOT %1").arg(_targetWord),
            accentColor: qgcPal.colorOrange
        }, {
            title: qsTr("CONFIRM REBOOT"),
            message: qsTr("Second confirmation: reboot %1 autopilots now?").arg(count),
            confirmText: qsTr("YES, REBOOT NOW"),
            accentColor: qgcPal.colorRed
        }], function() { root.controller.rebootAll() })
    }

    function _forceArmRow(vehicle) {
        const status = _armableStatus(vehicle)
        let row = {
            vehicleId: vehicle.id,
            name: qsTr("Vehicle %1").arg(vehicle.id),
            dotColor: _armableColor(status),
            selectable: true,
            now: qsTr("Unknown"),
            nowColor: qgcPal.textPrimary,
            outcome: qsTr("Arm WITHOUT checks"),
            outcomeColor: qgcPal.errorText,
            outcomeBold: true
        }
        if (vehicle.armed) {
            row.selectable = false
            row.now = qsTr("Armed")
            row.outcome = qsTr("Skipped (already armed)")
            row.outcomeColor = qgcPal.textSecondary
            row.outcomeBold = false
        } else if (vehicle.vehicleLinkManager.communicationLost) {
            row.now = qsTr("Comm lost")
            row.outcome = qsTr("Sent once, may not arrive")
            row.outcomeColor = qgcPal.warningText
        } else if (status === "notReady") {
            const reasons = vehicle.prearmReasons
            row.now = reasons.length > 0 ? qsTr("Not ready: %1").arg(reasons.join(" · ")) : qsTr("Not ready")
            row.nowColor = qgcPal.errorText
        } else if (status === "ready") {
            row.now = qsTr("Ready")
            row.outcome = qsTr("Arm")
            row.outcomeColor = qgcPal.textPrimary
        }
        return row
    }

    function _confirmForceArm() {
        if (!confirmOverlay) {
            return
        }
        let rows = []
        const targets = _targetVehicles()
        for (let i = 0; i < targets.length; i++) {
            rows.push(_forceArmRow(targets[i]))
        }
        confirmOverlay.show([{
            title: qsTr("FORCE ARM VEHICLES"),
            message: qsTr("Choose the vehicles to arm WITHOUT their pre-arm safety checks. Their motors may start."),
            confirmText: qsTr("FORCE ARM %1"),
            accentColor: qgcPal.colorRed,
            vehicles: rows,
            vehicleColumns: [qsTr("Arm"), qsTr("Vehicle"), qsTr("Now"), qsTr("FORCE ARM will")],
            selectedCountText: qsTr("%1 of %2 disarmed vehicles selected")
        }, {
            title: qsTr("CONFIRM FORCE ARM"),
            message: qsTr("Second confirmation: force arm %1 vehicles now?"),
            confirmText: qsTr("YES, FORCE ARM NOW"),
            accentColor: qgcPal.colorRed
        }], function(vehicleIds) { root.controller.forceArmVehicles(vehicleIds) })
    }

    /// Row of the Hold, mode and start mission confirmations; the caller fills in the outcome
    function _modeCommandRow(vehicle) {
        const color = _vehicleColor(vehicle)
        return {
            vehicleId: vehicle.id,
            name: qsTr("Vehicle %1").arg(vehicle.id),
            dotColor: color !== null && color.valid ? color : qgcPal.colorGrey,
            selectable: true,
            now: vehicle.vehicleLinkManager.communicationLost ? qsTr("Comm lost") : vehicle.flightMode,
            nowColor: qgcPal.textPrimary,
            outcome: "",
            outcomeColor: qgcPal.textPrimary,
            outcomeBold: false
        }
    }

    function _skipRow(row, outcome) {
        row.selectable = false
        row.outcome = outcome
        row.outcomeColor = qgcPal.textSecondary
        return row
    }

    function _sendOnceRow(row) {
        row.outcome = qsTr("Sent once, may not arrive")
        row.outcomeColor = qgcPal.warningText
        return row
    }

    function _inMission(vehicle) {
        return vehicle.missionFlightMode !== "" && vehicle.flightMode === vehicle.missionFlightMode
    }

    function _leaveMissionText(vehicle, mode) {
        return _inMission(vehicle) && mode !== vehicle.missionFlightMode ? qsTr("%1 (leaves its mission)").arg(mode) : mode
    }

    function _holdRow(vehicle) {
        let row = _modeCommandRow(vehicle)
        const holdMode = vehicle.pauseFlightMode
        if (holdMode === "") {
            return _skipRow(row, qsTr("Not supported (no hold mode)"))
        }
        if (!vehicle.underway) {
            return _skipRow(row, qsTr("Skipped (not flying)"))
        }
        if (vehicle.vehicleLinkManager.communicationLost) {
            return _sendOnceRow(row)
        }
        row.outcome = _leaveMissionText(vehicle, holdMode)
        row.outcomeBold = true
        return row
    }

    function _setModeRow(vehicle, mode) {
        let row = _modeCommandRow(vehicle)
        if (vehicle.flightModes.indexOf(mode) < 0) {
            return _skipRow(row, qsTr("Not supported (no %1 mode)").arg(mode))
        }
        if (vehicle.flightMode === mode) {
            return _skipRow(row, qsTr("Skipped (already in %1)").arg(mode))
        }
        if (vehicle.vehicleLinkManager.communicationLost) {
            return _sendOnceRow(row)
        }
        row.outcome = _leaveMissionText(vehicle, mode)
        row.outcomeBold = true
        return row
    }

    /// position: place of the vehicle among the ones that start, which delays it in a one by one start
    function _startMissionRow(vehicle, position) {
        let row = _modeCommandRow(vehicle)
        if (vehicle.missionFlightMode === "") {
            return _skipRow(row, qsTr("Not supported (no mission mode)"))
        }
        if (vehicle.vehicleLinkManager.communicationLost) {
            return _sendOnceRow(row)
        }
        row.outcomeBold = true
        if (vehicle.underway) {
            row.outcome = qsTr("Switch to %1").arg(vehicle.missionFlightMode)
        } else if (position > 0 && root.controller.staggerIntervalMs > 0) {
            row.outcome = qsTr("Take off %1 s later").arg(position * root.controller.staggerIntervalMs / 1000)
        } else {
            row.outcome = qsTr("Take off and fly it")
        }
        return row
    }

    /// The target vehicles in the order the controller handles them
    function _sortedTargetVehicles() {
        return _targetVehicles().sort((a, b) => a.id - b.id)
    }

    function _modeCommandStep(rows) {
        return {
            vehicles: rows,
            vehicleColumns: [qsTr("Vehicle"), qsTr("Now"), qsTr("Will be")],
            listOnly: true
        }
    }

    function _confirmHold() {
        if (!confirmOverlay) {
            return
        }
        const rows = _sortedTargetVehicles().map(vehicle => _holdRow(vehicle))
        let step = _modeCommandStep(rows)
        step.title = qsTr("HOLD %1 VEHICLES").arg(_targetWord)
        step.message = qsTr("Every flying vehicle stops where it is until you send another command.")
        step.confirmText = qsTr("HOLD %1").arg(_targetWord)
        step.accentColor = qgcPal.colorBlue
        confirmOverlay.show([step], function() { root.controller.holdAll() })
    }

    function _confirmSetMode(mode) {
        if (!confirmOverlay || mode === "") {
            return
        }
        const rows = _sortedTargetVehicles().map(vehicle => _setModeRow(vehicle, mode))
        let step = _modeCommandStep(rows)
        step.title = qsTr("%1 FOR %2 VEHICLES").arg(mode.toUpperCase()).arg(_targetWord)
        step.message = qsTr("%1 vehicles will switch to %2.").arg(rows.filter(row => row.selectable).length).arg(mode)
        step.confirmText = qsTr("%1 %2").arg(mode.toUpperCase()).arg(_targetWord)
        step.accentColor = qgcPal.colorBlue
        confirmOverlay.show([step], function() { root.controller.setModeAll(mode) })
    }

    function _confirmStartMission() {
        if (!confirmOverlay) {
            return
        }
        let rows = []
        let position = 0
        for (const vehicle of _sortedTargetVehicles()) {
            const row = _startMissionRow(vehicle, position)
            if (row.selectable) {
                position++
            }
            rows.push(row)
        }
        const count = rows.filter(row => row.selectable).length
        let message = qsTr("%1 vehicles will arm, take off and fly their mission.").arg(count)
        if (root.controller.staggerIntervalMs > 0) {
            message += qsTr(" Takeoff: one at a time, every %1 s.").arg(root.controller.staggerIntervalMs / 1000)
        }
        let step = _modeCommandStep(rows)
        step.title = qsTr("START MISSION %1").arg(_targetWord)
        step.message = message
        step.confirmText = qsTr("START MISSION %1").arg(count)
        step.accentColor = qgcPal.colorGreen
        confirmOverlay.show([step], function() { root.controller.startMissionAll() })
    }

    function _refreshCommonModes() {
        const current = modeCombo.currentText
        _commonModes = root.controller ? root.controller.commonFlightModes() : []
        modeCombo.currentIndex = _commonModes.length > 0 ? Math.max(0, _commonModes.indexOf(current)) : -1
    }

    /// Font size that fits the text of a button in its width, so that three or two buttons fit in a row
    function _fittedPointSize(text, width) {
        const needed = buttonFontMetrics.advanceWidth(text)
        if (needed <= width || needed <= 0 || width <= 0) {
            return _fontPointSize
        }
        return Math.max(ScreenTools.smallFontPointSize, _fontPointSize * width / needed)
    }

    function _setTableLayout(value) {
        _tableLayout = value
        QGroundControl.saveBoolGlobalSetting(_tableLayoutSettingsKey, value)
    }

    function _commandName() {
        switch (root.controller.activeCommand) {
        case FleetCommandController.Command.Land:
            return qsTr("Land")
        case FleetCommandController.Command.Takeoff:
            return qsTr("Takeoff")
        case FleetCommandController.Command.Reboot:
            return qsTr("Reboot")
        case FleetCommandController.Command.ForceArm:
            return qsTr("Force arm")
        case FleetCommandController.Command.Hold:
            return qsTr("Hold")
        case FleetCommandController.Command.SetMode:
            return qsTr("Mode")
        case FleetCommandController.Command.StartMission:
            return qsTr("Start mission")
        }
        return qsTr("RTL")
    }

    function _entryFor(vehicleId) {
        return root.controller.vehicleStatus[String(vehicleId)]
    }

    function _linkText(vehicle) {
        if (!vehicle) {
            return ""
        }
        const linkManager = vehicle.vehicleLinkManager
        const linkName = linkManager.primaryLinkName
        if (linkName === "") {
            return qsTr("No link")
        }
        if (linkManager.communicationLost) {
            return qsTr("%1 · Comm Lost").arg(linkName)
        }
        return qsTr("%1 · Loss %2%").arg(linkName).arg(vehicle.mavlinkLossPercent.toFixed(0))
    }

    function _resendStatusText(entry) {
        const command = _commandName()
        switch (entry.state) {
        case FleetCommandController.VehicleState.Pending:
            return entry.confirmed
                    ? qsTr("%1: sent %2 of %3, confirmed").arg(command).arg(entry.attempt).arg(entry.maxAttempts)
                    : qsTr("%1: sent %2 of %3").arg(command).arg(entry.attempt).arg(entry.maxAttempts)
        case FleetCommandController.VehicleState.Succeeded:
            return qsTr("%1: confirmed").arg(command)
        case FleetCommandController.VehicleState.Failed:
            return qsTr("%1: failed after %2 attempts").arg(command).arg(entry.attempt)
        case FleetCommandController.VehicleState.Unsupported:
            return entry.detail ? qsTr("%1: not supported (%2)").arg(command).arg(entry.detail) : qsTr("%1: not supported").arg(command)
        case FleetCommandController.VehicleState.Skipped:
            return entry.detail ? qsTr("%1: skipped (%2)").arg(command).arg(entry.detail) : qsTr("%1: skipped (disarmed)").arg(command)
        case FleetCommandController.VehicleState.Cancelled:
            return qsTr("%1: stopped").arg(command)
        }
        return ""
    }

    function _startMissionStatusText(entry) {
        switch (entry.state) {
        case FleetCommandController.VehicleState.Pending:
            switch (entry.step) {
            case FleetCommandController.TakeoffStep.Mode:
                return qsTr("Start mission: setting mode")
            case FleetCommandController.TakeoffStep.Arm:
                return qsTr("Start mission: arming")
            }
            return qsTr("Start mission: starting")
        case FleetCommandController.VehicleState.Succeeded:
            return qsTr("Start mission: flying it")
        case FleetCommandController.VehicleState.Failed:
            switch (entry.step) {
            case FleetCommandController.TakeoffStep.Mode:
                return qsTr("Start mission: failed (mode)")
            case FleetCommandController.TakeoffStep.Arm:
                return qsTr("Start mission: failed (arming)")
            }
            return qsTr("Start mission: failed (start)")
        }
        return _resendStatusText(entry)
    }

    function _takeoffStatusText(entry) {
        switch (entry.state) {
        case FleetCommandController.VehicleState.Pending:
            switch (entry.step) {
            case FleetCommandController.TakeoffStep.Mode:
                return qsTr("Takeoff: setting mode")
            case FleetCommandController.TakeoffStep.Arm:
                return qsTr("Takeoff: arming")
            }
            return qsTr("Takeoff: climbing to %1 m").arg(root.controller.takeoffAltitude)
        case FleetCommandController.VehicleState.Succeeded:
            return qsTr("Takeoff: airborne")
        case FleetCommandController.VehicleState.Failed:
            switch (entry.step) {
            case FleetCommandController.TakeoffStep.Mode:
                return qsTr("Takeoff: failed (mode)")
            case FleetCommandController.TakeoffStep.Arm:
                return qsTr("Takeoff: failed (arming)")
            }
            return qsTr("Takeoff: failed (no climb)")
        case FleetCommandController.VehicleState.Unsupported:
            return qsTr("Takeoff: not supported")
        case FleetCommandController.VehicleState.Skipped:
            return qsTr("Takeoff: skipped (airborne)")
        case FleetCommandController.VehicleState.Cancelled:
            return qsTr("Takeoff: stopped")
        }
        return ""
    }

    function _rebootStatusText(entry) {
        switch (entry.state) {
        case FleetCommandController.VehicleState.Pending:
            return qsTr("Reboot: sent")
        case FleetCommandController.VehicleState.Succeeded:
            return qsTr("Reboot: accepted")
        case FleetCommandController.VehicleState.Failed:
            return qsTr("Reboot: failed")
        case FleetCommandController.VehicleState.Cancelled:
            return qsTr("Reboot: stopped")
        }
        return ""
    }

    function _forceArmStatusText(entry) {
        switch (entry.state) {
        case FleetCommandController.VehicleState.Pending:
            return qsTr("Force arm: sent")
        case FleetCommandController.VehicleState.Succeeded:
            return qsTr("Force arm: armed")
        case FleetCommandController.VehicleState.Failed:
            return qsTr("Force arm: failed")
        case FleetCommandController.VehicleState.Skipped:
            return qsTr("Force arm: skipped (armed)")
        case FleetCommandController.VehicleState.Cancelled:
            return qsTr("Force arm: stopped")
        }
        return ""
    }

    function _statusText(entry) {
        if (!entry) {
            return ""
        }
        if (entry.state === FleetCommandController.VehicleState.Pending && entry.attempt === 0 && entry.startsAtMs > 0) {
            return qsTr("%1: starts in %2 s").arg(_commandName()).arg(Math.max(1, Math.ceil((entry.startsAtMs - _nowMs) / 1000)))
        }
        switch (root.controller.activeCommand) {
        case FleetCommandController.Command.Takeoff:
            return _takeoffStatusText(entry)
        case FleetCommandController.Command.Reboot:
            return _rebootStatusText(entry)
        case FleetCommandController.Command.ForceArm:
            return _forceArmStatusText(entry)
        case FleetCommandController.Command.StartMission:
            return _startMissionStatusText(entry)
        }
        return _resendStatusText(entry)
    }

    function _statusColor(entry) {
        if (!entry) {
            return qgcPal.textSecondary
        }
        switch (entry.state) {
        case FleetCommandController.VehicleState.Pending:
            return qgcPal.warningText
        case FleetCommandController.VehicleState.Succeeded:
            return qgcPal.successText
        case FleetCommandController.VehicleState.Failed:
            return qgcPal.errorText
        }
        return qgcPal.textSecondary
    }

    function _summaryText() {
        const status = root.controller.vehicleStatus
        let total = 0
        let confirmed = 0
        let failed = 0
        for (const vehicleId in status) {
            total++
            if (status[vehicleId].state === FleetCommandController.VehicleState.Succeeded) {
                confirmed++
            } else if (status[vehicleId].state === FleetCommandController.VehicleState.Failed) {
                failed++
            }
        }
        return qsTr("%1: %2 of %3 confirmed, %4 failed").arg(_commandName()).arg(confirmed).arg(total).arg(failed)
    }

    // Wider in the table layout, so the columns of the table fit
    width: Math.max(ScreenTools.defaultFontPixelWidth * 36 * contentScale,
                    _tableLayout && _expanded ? telemetryTable.contentWidth + _margin * 2 : 0)
    height: Math.min(maximumHeight + _commandExtrasHeight, column.implicitHeight + _margin * 2)
    visible: !QGroundControl.videoManager.fullScreen && _vehicles.count > 0

    on_TargetIdsChanged: _refreshCommonModes()
    on_LostCountChanged: _refreshCommonModes()

    QGCPalette { id: qgcPal }

    FontMetrics {
        id: buttonFontMetrics
        font.family: ScreenTools.normalFontFamily
        font.pointSize: root._fontPointSize
    }

    Timer {
        interval: 500
        repeat: true
        running: root.controller.busy
        onTriggered: root._nowMs = Date.now()
        onRunningChanged: if (running) { root._nowMs = Date.now() }
    }

    Connections {
        target: root._vehicles

        function onCountChanged() {
            root._refreshCommonModes()
        }
    }

    // The main window stops the command and closes the confirmation
    Connections {
        target: FleetRestartController

        function onRestartStarted() {
            armReasonPopup.close()
            sbcPopup.close()
            optionsPopup.close()
        }
    }

    FleetArmReasonPopup {
        id: armReasonPopup
        fontPointSize: root._fontPointSize
        armableStatus: vehicle ? root._armableStatus(vehicle) : "unknown"
        statusColor: root._armableColor(armableStatus)
    }

    Connections {
        target: BeSwarmFleetSettings

        function onColorsChanged() {
            root._colorsRevision++
        }
    }

    Connections {
        target: BeSwarmFleetSettings

        function onGroupsChanged() {
            root._optionsRevision++
        }
    }

    Connections {
        target: FleetRtlLayers

        function onLayersChanged() {
            root._optionsRevision++
        }
    }

    QGCPopupDialogFactory {
        id: fleetGroupsDialogFactory
        dialogComponent: fleetGroupsDialogComponent
    }

    Component {
        id: fleetGroupsDialogComponent

        FleetGroupsDialog { }
    }

    Popup {
        id: optionsPopup
        objectName: "fleetOptionsPopup"

        // "target", "return" or "takeoff"
        property string kind: "target"
        property Item anchorItem: null
        property real _arrowY: ScreenTools.defaultFontPixelHeight * 1.5
        property real _closedMs: 0
        property string _closedKind: ""

        readonly property real _arrowSize: ScreenTools.defaultFontPixelHeight * 0.8

        function openFor(kind, anchorItem) {
            // A press outside closes the balloon before the click on its own chip arrives
            if (_closedKind === kind && Date.now() - _closedMs < 300) {
                _closedKind = ""
                return
            }
            if (opened && optionsPopup.kind === kind) {
                close()
                return
            }
            optionsPopup.kind = kind
            optionsPopup.anchorItem = anchorItem
            _position()
            open()
        }

        function _position() {
            if (!parent || !anchorItem) {
                return
            }
            const margin = ScreenTools.defaultFontPixelHeight
            const anchorY = anchorItem.mapToItem(parent, 0, anchorItem.height / 2).y
            const panelWindowY = parent.mapToItem(null, 0, 0).y
            const windowHeight = parent.Window.height
            let newY = anchorY - _arrowY
            const minY = margin - panelWindowY
            const maxY = windowHeight - margin - panelWindowY - implicitHeight
            newY = Math.max(minY, Math.min(newY, Math.max(minY, maxY)))
            x = -width - ScreenTools.defaultFontPixelWidth
            y = newY
            _arrowY = Math.max(_arrowSize, Math.min(anchorY - newY, implicitHeight - _arrowSize))
        }

        width: ScreenTools.defaultFontPixelWidth * 42 * 1.5
        padding: ScreenTools.defaultFontPixelWidth
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        onClosed: {
            _closedKind = kind
            _closedMs = Date.now()
        }

        background: Rectangle {
            color: qgcPal.window
            radius: ScreenTools.defaultFontPixelWidth / 2
            border.color: qgcPal.borderSubtle
            border.width: 1

            // Behind the balloon, so only the half that points to the panel shows
            Rectangle {
                z: -1
                x: parent.width - optionsPopup._arrowSize / 2
                y: optionsPopup._arrowY - optionsPopup._arrowSize / 2
                width: optionsPopup._arrowSize
                height: optionsPopup._arrowSize
                rotation: 45
                color: qgcPal.window
                border.color: qgcPal.borderSubtle
                border.width: 1
            }
        }

        contentItem: ColumnLayout {
            spacing: ScreenTools.defaultFontPixelHeight / 2

            Repeater {
                model: root._optionChoices(optionsPopup.kind)

                Rectangle {
                    id: choiceRow
                    objectName: "fleetOption_" + optionsPopup.kind + "_" + choiceRow.modelData.value

                    required property var modelData

                    readonly property bool _selected: root._currentChoice(optionsPopup.kind) === choiceRow.modelData.value

                    Layout.fillWidth: true
                    implicitHeight: choiceColumn.implicitHeight + root._margin * 2
                    radius: root._margin
                    color: "transparent"
                    border.color: choiceRow._selected ? qgcPal.colorBlue : qgcPal.borderSubtle
                    border.width: 1

                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: qgcPal.colorBlue
                        opacity: 0.22
                        visible: choiceRow._selected
                    }

                    ColumnLayout {
                        id: choiceColumn
                        anchors.fill: parent
                        anchors.margins: root._margin
                        spacing: 0

                        QGCLabel {
                            font.bold: true
                            font.pointSize: root._fontPointSize
                            text: choiceRow.modelData.title
                        }

                        QGCLabel {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            font.pointSize: root._smallFontPointSize
                            color: qgcPal.textSecondary
                            text: choiceRow.modelData.text
                        }
                    }

                    QGCMouseArea {
                        anchors.fill: parent
                        onClicked: root._chooseOption(optionsPopup.kind, choiceRow.modelData.value)
                    }
                }
            }

            QGCButton {
                objectName: "fleetEditGroupsButton"
                visible: optionsPopup.kind === "target"
                pointSize: root._fontPointSize
                text: qsTr("Edit groups…")
                onClicked: {
                    optionsPopup.close()
                    fleetGroupsDialogFactory.open()
                }
            }

            RowLayout {
                visible: optionsPopup.kind === "return"
                Layout.fillWidth: true
                spacing: root._margin

                QGCLabel {
                    font.pointSize: root._fontPointSize
                    text: qsTr("Base")
                }

                QGCTextField {
                    id: layerBaseField
                    objectName: "fleetLayerBaseField"
                    Layout.preferredWidth: root._fieldWidth
                    font.pointSize: root._fontPointSize
                    numericValuesOnly: true
                    text: String(BeSwarmFleetSettings.layerBaseM)
                    onEditingFinished: root._applyLayerFields(text, layerStepField.text)
                }

                QGCLabel {
                    font.pointSize: root._fontPointSize
                    text: qsTr("m, step")
                }

                QGCTextField {
                    id: layerStepField
                    objectName: "fleetLayerStepField"
                    Layout.preferredWidth: root._fieldWidth
                    font.pointSize: root._fontPointSize
                    numericValuesOnly: true
                    text: String(BeSwarmFleetSettings.layerStepM)
                    onEditingFinished: root._applyLayerFields(layerBaseField.text, text)
                }

                QGCLabel {
                    font.pointSize: root._fontPointSize
                    text: qsTr("m")
                }
            }

            QGCLabel {
                Layout.fillWidth: true
                visible: optionsPopup.kind === "return"
                wrapMode: Text.WordWrap
                font.pointSize: root._smallFontPointSize
                color: qgcPal.textSecondary
                text: qsTr("Writes RTL_ALT_M on every drone now; \"Same altitude\" puts the old values back.")
            }

            RowLayout {
                visible: optionsPopup.kind === "takeoff"
                Layout.fillWidth: true
                spacing: root._margin

                QGCLabel {
                    font.pointSize: root._fontPointSize
                    text: qsTr("One by one: wait")
                }

                QGCTextField {
                    objectName: "fleetStaggerField"
                    Layout.preferredWidth: root._fieldWidth
                    font.pointSize: root._fontPointSize
                    numericValuesOnly: true
                    text: String(BeSwarmFleetSettings.staggerIntervalSec)
                    onEditingFinished: {
                        const seconds = parseInt(text)
                        if (!isNaN(seconds) && seconds > 0) {
                            BeSwarmFleetSettings.staggerIntervalSec = seconds
                        }
                    }
                }

                QGCLabel {
                    font.pointSize: root._fontPointSize
                    text: qsTr("s between drones")
                }
            }
        }
    }

    FleetSbcPopup {
        id: sbcPopup
        fontPointSize: root._fontPointSize
        fleetVersion: root._commonSbcVersion
        sbcStatus: vehicle ? root._sbcStatus(vehicle) : "none"
        statusColor: root._sbcColor(sbcStatus)
    }

    Rectangle {
        anchors.fill: parent
        color: qgcPal.window
        radius: ScreenTools.defaultFontPixelWidth / 2
        opacity: 0.75
    }

    DeadMouseArea {
        anchors.fill: parent
    }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: root._margin
        spacing: root._margin

        Item {
            id: headerItem
            objectName: "fleetPanelHeader"
            Layout.fillWidth: true
            implicitHeight: headerColumn.implicitHeight

            // Below the header buttons, which handle their own clicks
            QGCMouseArea {
                fillItem: headerItem
                onClicked: root._setExpanded(!root._expanded)
            }

            ColumnLayout {
                id: headerColumn
                anchors.fill: parent
                spacing: root._margin / 2

                RowLayout {
                    id: headerRow
                    Layout.fillWidth: true
                    spacing: root._margin

                    QGCLabel {
                        text: qsTr("Fleet (%1)").arg(root._vehicles.count)
                        font.bold: true
                        font.pointSize: root._fontPointSize
                    }

                    QGCLabel {
                        objectName: "fleetArmedCountLabel"
                        visible: root._armedCount > 0
                        text: qsTr("%1 armed").arg(root._armedCount)
                        color: qgcPal.colorGreen
                        font.pointSize: root._fontPointSize
                    }

                    QGCLabel {
                        visible: root._lostCount > 0
                        text: qsTr("%1 lost").arg(root._lostCount)
                        color: qgcPal.colorRed
                        font.pointSize: root._fontPointSize
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    QGCColoredImage {
                        id: muteAllButton
                        objectName: "fleetMuteAllButton"

                        property bool allMuted: root._allMuted

                        width: root._iconSize
                        height: width
                        source: muteAllButton.allMuted ? "/InstrumentValueIcons/volume-off.svg" : "/InstrumentValueIcons/volume-up.svg"
                        color: qgcPal.textPrimary
                        fillMode: Image.PreserveAspectFit
                        sourceSize.height: height

                        QGCMouseArea {
                            anchors.fill: parent
                            onClicked: QGroundControl.multiVehicleManager.setAllVehiclesAudioMuted(!muteAllButton.allMuted)
                        }
                    }

                    QGCColoredImage {
                        objectName: "fleetGoNoGoButton"
                        width: root._iconSize
                        height: width
                        source: "/InstrumentValueIcons/clipboard.svg"
                        color: qgcPal.textPrimary
                        fillMode: Image.PreserveAspectFit
                        sourceSize.height: height

                        QGCMouseArea {
                            anchors.fill: parent
                            onClicked: mainWindow.showFleetGoNoGo()
                        }
                    }

                    QGCColoredImage {
                        objectName: "fleetMessagesButton"
                        width: root._iconSize
                        height: width
                        source: "/InstrumentValueIcons/chat-bubble-dots.svg"
                        color: qgcPal.textPrimary
                        fillMode: Image.PreserveAspectFit
                        sourceSize.height: height

                        QGCMouseArea {
                            anchors.fill: parent
                            onClicked: mainWindow.showFleetMessages(-1)
                        }
                    }

                    QGCColoredImage {
                        objectName: "fleetPanelToggle"
                        width: root._iconSize
                        height: width
                        source: root._expanded ? "/res/chevron-double-down.svg" : "/res/chevron-double-up.svg"
                        color: qgcPal.textPrimary
                        fillMode: Image.PreserveAspectFit
                        sourceSize.height: height
                    }
                }

                // On a line of its own: the first line has no room left when vehicles are armed and lost
                RowLayout {
                    id: headerViewRow
                    Layout.fillWidth: true
                    visible: root._expanded
                    spacing: root._margin

                    Rectangle {
                        implicitWidth: layoutSwitchRow.implicitWidth
                        implicitHeight: layoutSwitchRow.implicitHeight
                        radius: root._margin
                        color: "transparent"
                        border.color: qgcPal.borderSubtle
                        border.width: 1

                        Row {
                            id: layoutSwitchRow

                            Repeater {
                                model: [
                                    { name: "fleetPanel_layoutCards", text: qsTr("Cards"), table: false },
                                    { name: "fleetPanel_layoutTable", text: qsTr("Table"), table: true }
                                ]

                                Item {
                                    id: layoutChoice
                                    objectName: layoutChoice.modelData.name

                                    required property var modelData

                                    readonly property bool _selected: root._tableLayout === layoutChoice.modelData.table

                                    width: layoutChoiceLabel.implicitWidth + root._margin * 2
                                    height: layoutChoiceLabel.implicitHeight + root._margin

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: root._margin
                                        color: qgcPal.colorBlue
                                        opacity: 0.35
                                        visible: layoutChoice._selected
                                    }

                                    QGCLabel {
                                        id: layoutChoiceLabel
                                        anchors.centerIn: parent
                                        font.pointSize: root._smallFontPointSize
                                        font.bold: layoutChoice._selected
                                        color: layoutChoice._selected ? qgcPal.textPrimary : qgcPal.textSecondary
                                        text: layoutChoice.modelData.text
                                    }

                                    QGCMouseArea {
                                        anchors.fill: parent
                                        onClicked: root._setTableLayout(layoutChoice.modelData.table)
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    QGCColoredImage {
                        objectName: "fleetPanel_openFleetView"
                        width: root._iconSize
                        height: width
                        source: "/InstrumentValueIcons/drone.svg"
                        color: qgcPal.textPrimary
                        fillMode: Image.PreserveAspectFit
                        sourceSize.height: height

                        QGCMouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (mainWindow.allowViewSwitch()) {
                                    mainWindow.showFleetView("flightStatus")
                                }
                            }
                        }
                    }
                }
            }
        }

        QGCLabel {
            objectName: "fleetMixedFirmwareLabel"
            Layout.fillWidth: true
            visible: root._expanded && root._mixedFirmware
            wrapMode: Text.WordWrap
            font.pointSize: root._smallFontPointSize
            color: qgcPal.warningText
            text: qsTr("Mixed firmware: check each vehicle before changing parameters")
        }

        FleetTelemetryTable {
            id: telemetryTable
            objectName: "fleetPanel_table"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(contentHeight, ScreenTools.defaultFontPixelHeight * 12 * root.contentScale)
            visible: root._expanded && root._tableLayout
            compact: true
            fontPointSize: root._smallFontPointSize
            rowNamePrefix: "fleetPanel_tableRow_"
        }

        QGCListView {
            id: vehicleList
            objectName: "fleetVehicleList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(contentHeight, ScreenTools.defaultFontPixelHeight * 12 * root.contentScale)
            visible: root._expanded && !root._tableLayout
            clip: true
            spacing: root._margin / 2
            model: QGroundControl.multiVehicleManager.vehicles

            delegate: Rectangle {
                id: rowDelegate
                objectName: rowDelegate._vehicle ? "fleetVehicleRow_" + rowDelegate._vehicle.id : ""

                required property var object

                readonly property var _vehicle: object
                readonly property var _entry: rowDelegate._vehicle ? root._entryFor(rowDelegate._vehicle.id) : undefined
                readonly property bool _commLost: rowDelegate._vehicle ? rowDelegate._vehicle.vehicleLinkManager.communicationLost : false
                readonly property var _color: root._vehicleColor(rowDelegate._vehicle)
                readonly property bool _hasColor: rowDelegate._color !== null && rowDelegate._color.valid
                readonly property bool _duplicate: root._isDuplicate(rowDelegate._vehicle)

                width: vehicleList.width
                height: rowColumn.implicitHeight + root._margin * 2
                color: qgcPal.windowCard
                radius: root._margin
                border.color: qgcPal.colorRed
                border.width: rowDelegate._duplicate ? 2 : 0

                Rectangle {
                    objectName: rowDelegate._vehicle ? "fleetColorStripe_" + rowDelegate._vehicle.id : ""
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: root._stripeWidth
                    radius: Math.min(rowDelegate.radius, width / 2)
                    visible: rowDelegate._hasColor
                    color: rowDelegate._hasColor ? rowDelegate._color : "transparent"
                }

                QGCMouseArea {
                    anchors.fill: parent
                    onClicked: {
                        if (rowDelegate._vehicle) {
                            QGroundControl.multiVehicleManager.activeVehicle = rowDelegate._vehicle
                        }
                    }
                }

                ColumnLayout {
                    id: rowColumn
                    anchors.fill: parent
                    anchors.margins: root._margin
                    anchors.leftMargin: root._margin + (rowDelegate._hasColor ? root._stripeWidth : 0)
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: root._margin

                        QGCLabel {
                            font.bold: true
                            font.pointSize: root._fontPointSize
                            text: rowDelegate._vehicle ? qsTr("Vehicle %1").arg(rowDelegate._vehicle.id) : ""
                        }

                        QGCLabel {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignRight
                            elide: Text.ElideRight
                            font.pointSize: root._fontPointSize
                            text: rowDelegate._vehicle
                                  ? rowDelegate._vehicle.flightMode + " · " + (rowDelegate._vehicle.armed ? qsTr("Armed") : qsTr("Disarmed"))
                                  : ""
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: root._margin

                        Rectangle {
                            id: linkPill
                            objectName: rowDelegate._vehicle ? "fleetLinkPill_" + rowDelegate._vehicle.id : ""
                            implicitWidth: linkPillRow.implicitWidth + root._margin * 2
                            implicitHeight: linkPillRow.implicitHeight + root._margin
                            radius: height / 2
                            color: "transparent"
                            border.color: qgcPal.borderSubtle
                            border.width: 1

                            RowLayout {
                                id: linkPillRow
                                anchors.centerIn: parent
                                spacing: root._margin / 2

                                Rectangle {
                                    objectName: rowDelegate._vehicle ? "fleetLinkDot_" + rowDelegate._vehicle.id : ""
                                    Layout.preferredWidth: root._dotSize
                                    Layout.preferredHeight: root._dotSize
                                    radius: root._dotSize / 2
                                    color: rowDelegate._commLost ? qgcPal.colorRed : qgcPal.colorGreen
                                }

                                QGCLabel {
                                    objectName: rowDelegate._vehicle ? "fleetLinkPillText_" + rowDelegate._vehicle.id : ""
                                    font.pointSize: root._smallFontPointSize
                                    text: rowDelegate._commLost ? qsTr("Lost") : qsTr("Link")
                                }
                            }
                        }

                        Rectangle {
                            id: armableButton
                            objectName: rowDelegate._vehicle ? "fleetArmableButton_" + rowDelegate._vehicle.id : ""

                            readonly property bool _balloonOpen: armReasonPopup.opened && armReasonPopup.vehicle === rowDelegate._vehicle

                            implicitWidth: armableRow.implicitWidth + root._margin * 2
                            implicitHeight: armableRow.implicitHeight + root._margin
                            radius: height / 2
                            color: "transparent"
                            border.color: armableButton._balloonOpen ? qgcPal.colorRed : qgcPal.borderSubtle
                            border.width: 1

                            Rectangle {
                                anchors.fill: parent
                                radius: parent.radius
                                color: qgcPal.colorRed
                                opacity: 0.18
                                visible: armableButton._balloonOpen
                            }

                            RowLayout {
                                id: armableRow
                                anchors.centerIn: parent
                                spacing: root._margin / 2

                                Rectangle {
                                    id: armableDot
                                    objectName: rowDelegate._vehicle ? "fleetArmableDot_" + rowDelegate._vehicle.id : ""
                                    Layout.preferredWidth: root._dotSize
                                    Layout.preferredHeight: root._dotSize
                                    radius: root._dotSize / 2
                                    color: root._armableColor(armableDot.armableStatus)

                                    property string armableStatus: root._armableStatus(rowDelegate._vehicle)
                                }

                                QGCLabel {
                                    objectName: rowDelegate._vehicle ? "fleetArmableText_" + rowDelegate._vehicle.id : ""
                                    font.pointSize: root._smallFontPointSize
                                    text: root._armableText(armableDot.armableStatus)
                                }

                                QGCLabel {
                                    font.pointSize: root._smallFontPointSize
                                    rotation: armableButton._balloonOpen ? 180 : 0
                                    text: "▾"
                                }
                            }

                            QGCMouseArea {
                                anchors.fill: parent
                                onClicked: armReasonPopup.openFor(rowDelegate._vehicle, armableButton)
                            }
                        }

                        Rectangle {
                            id: sbcButton
                            objectName: rowDelegate._vehicle ? "fleetSbcButton_" + rowDelegate._vehicle.id : ""

                            readonly property bool _balloonOpen: sbcPopup.opened && sbcPopup.vehicle === rowDelegate._vehicle

                            implicitWidth: sbcRow.implicitWidth + root._margin * 2
                            implicitHeight: sbcRow.implicitHeight + root._margin
                            radius: height / 2
                            color: "transparent"
                            border.color: sbcButton._balloonOpen ? sbcDot.color : qgcPal.borderSubtle
                            border.width: 1

                            Rectangle {
                                anchors.fill: parent
                                radius: parent.radius
                                color: sbcDot.color
                                opacity: 0.18
                                visible: sbcButton._balloonOpen
                            }

                            RowLayout {
                                id: sbcRow
                                anchors.centerIn: parent
                                spacing: root._margin / 2

                                Rectangle {
                                    id: sbcDot
                                    objectName: rowDelegate._vehicle ? "fleetSbcDot_" + rowDelegate._vehicle.id : ""

                                    property string sbcStatus: root._sbcStatus(rowDelegate._vehicle)

                                    Layout.preferredWidth: root._dotSize
                                    Layout.preferredHeight: root._dotSize
                                    radius: root._dotSize / 2
                                    color: root._sbcColor(sbcDot.sbcStatus)
                                }

                                QGCLabel {
                                    font.pointSize: root._smallFontPointSize
                                    text: qsTr("SBC")
                                }

                                QGCLabel {
                                    font.pointSize: root._smallFontPointSize
                                    rotation: sbcButton._balloonOpen ? 180 : 0
                                    text: "▾"
                                }
                            }

                            QGCMouseArea {
                                anchors.fill: parent
                                onClicked: sbcPopup.openFor(rowDelegate._vehicle, sbcButton)
                            }
                        }

                        Item {
                            Layout.fillWidth: true
                        }

                        Rectangle {
                            id: muteButton
                            objectName: rowDelegate._vehicle ? "fleetMuteButton_" + rowDelegate._vehicle.id : ""

                            property bool muted: rowDelegate._vehicle ? rowDelegate._vehicle.audioMuted : false

                            implicitWidth: muteRow.implicitWidth + root._margin * 2
                            implicitHeight: muteRow.implicitHeight + root._margin
                            radius: height / 2
                            color: muteButton.muted ? qgcPal.colorOrange : "transparent"
                            border.color: muteButton.muted ? qgcPal.colorOrange : qgcPal.borderSubtle
                            border.width: 1

                            RowLayout {
                                id: muteRow
                                anchors.centerIn: parent
                                spacing: root._margin / 2

                                QGCColoredImage {
                                    Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 0.8 * root.contentScale
                                    Layout.preferredHeight: Layout.preferredWidth
                                    source: muteButton.muted ? "/InstrumentValueIcons/volume-off.svg" : "/InstrumentValueIcons/volume-up.svg"
                                    color: muteButton.muted ? qgcPal.mapWidgetBorderDark : qgcPal.textPrimary
                                    fillMode: Image.PreserveAspectFit
                                    sourceSize.height: height
                                }

                                QGCLabel {
                                    font.pointSize: root._smallFontPointSize
                                    color: muteButton.muted ? qgcPal.mapWidgetBorderDark : qgcPal.textPrimary
                                    text: muteButton.muted ? qsTr("Muted") : qsTr("Sound")
                                }
                            }

                            QGCMouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    if (rowDelegate._vehicle) {
                                        rowDelegate._vehicle.audioMuted = !rowDelegate._vehicle.audioMuted
                                    }
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: root._margin / 2

                        QGCLabel {
                            objectName: rowDelegate._vehicle ? "fleetLinkText_" + rowDelegate._vehicle.id : ""
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.pointSize: root._smallFontPointSize
                            color: qgcPal.textSecondary
                            text: root._linkText(rowDelegate._vehicle)
                        }

                        QGCLabel {
                            font.pointSize: root._smallFontPointSize
                            color: qgcPal.textSecondary
                            text: "·"
                        }

                        QGCLabel {
                            objectName: rowDelegate._vehicle ? "fleetFirmwareText_" + rowDelegate._vehicle.id : ""
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.pointSize: root._smallFontPointSize
                            color: rowDelegate._vehicle && !rowDelegate._vehicle.fleetFirmwareSupported ? qgcPal.warningText : qgcPal.textSecondary
                            text: rowDelegate._vehicle ? rowDelegate._vehicle.firmwareLabel : ""
                        }
                    }

                    QGCLabel {
                        objectName: rowDelegate._vehicle ? "fleetLayerText_" + rowDelegate._vehicle.id : ""
                        Layout.fillWidth: true
                        visible: text !== ""
                        elide: Text.ElideRight
                        font.pointSize: root._smallFontPointSize
                        color: qgcPal.colorBlue
                        text: root._layerGroupText(rowDelegate._vehicle)
                    }

                    QGCLabel {
                        objectName: rowDelegate._vehicle ? "fleetIncompatibleText_" + rowDelegate._vehicle.id : ""
                        Layout.fillWidth: true
                        visible: rowDelegate._vehicle && !rowDelegate._vehicle.fleetFirmwareSupported
                        wrapMode: Text.WordWrap
                        font.pointSize: root._smallFontPointSize
                        color: qgcPal.warningText
                        text: qsTr("Not compatible: needs ArduPilot 4.7 or newer")
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: rowDelegate._duplicate
                        spacing: root._margin / 2

                        QGCColoredImage {
                            Layout.preferredWidth: root._iconSize * 0.8
                            Layout.preferredHeight: Layout.preferredWidth
                            source: "/InstrumentValueIcons/exclamation-solid.svg"
                            color: qgcPal.errorText
                            fillMode: Image.PreserveAspectFit
                            sourceSize.height: height
                        }

                        QGCLabel {
                            objectName: rowDelegate._vehicle ? "fleetDuplicateText_" + rowDelegate._vehicle.id : ""
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            font.bold: true
                            font.pointSize: root._smallFontPointSize
                            color: qgcPal.errorText
                            text: rowDelegate._vehicle ? qsTr("Two vehicles use MAV_SYSID %1").arg(rowDelegate._vehicle.id) : ""
                        }
                    }

                    QGCLabel {
                        objectName: rowDelegate._vehicle ? "fleetCommandStatus_" + rowDelegate._vehicle.id : ""
                        Layout.fillWidth: true
                        visible: rowDelegate._entry !== undefined
                        elide: Text.ElideRight
                        font.pointSize: root._smallFontPointSize
                        color: root._statusColor(rowDelegate._entry)
                        text: root._statusText(rowDelegate._entry)
                    }
                }
            }
        }

        // Above the action rows: the panel grows upwards, so the buttons stay where the finger last was
        QGCLabel {
            id: summaryLabel
            objectName: "fleetSummary"
            Layout.fillWidth: true
            visible: root.controller.activeCommand !== FleetCommandController.Command.None
            elide: Text.ElideRight
            font.pointSize: root._fontPointSize
            text: root._summaryText()
        }

        QGCButton {
            id: stopButton
            objectName: "fleetStopButton"
            Layout.fillWidth: true
            visible: root.controller.busy
            pointSize: root._fontPointSize
            heightFactor: 0.3 * root.contentScale
            text: qsTr("Stop")
            onClicked: root.controller.cancel()
        }

        RowLayout {
            objectName: "fleetOptionsRow"
            Layout.fillWidth: true
            spacing: root._margin
            visible: root._expanded

            Repeater {
                model: [
                    { kind: "target", name: "fleetTargetChip", label: qsTr("Target") },
                    { kind: "return", name: "fleetReturnChip", label: qsTr("Return") },
                    { kind: "takeoff", name: "fleetTakeoffChip", label: qsTr("Takeoff / land") }
                ]

                Rectangle {
                    id: chip
                    objectName: chip.modelData.name

                    required property var modelData

                    readonly property bool _changed: root._chipChanged(chip.modelData.kind)
                    readonly property bool _balloonOpen: optionsPopup.opened && optionsPopup.kind === chip.modelData.kind

                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    implicitHeight: chipColumn.implicitHeight + root._margin
                    radius: root._margin
                    color: "transparent"
                    border.color: chip._changed || chip._balloonOpen ? qgcPal.colorBlue : qgcPal.borderSubtle
                    border.width: 1

                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: qgcPal.colorBlue
                        opacity: 0.22
                        visible: chip._changed
                    }

                    ColumnLayout {
                        id: chipColumn
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: root._margin
                        spacing: 0

                        QGCLabel {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.pointSize: root._smallFontPointSize
                            color: qgcPal.textSecondary
                            text: chip.modelData.label
                        }

                        QGCLabel {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.bold: chip._changed
                            font.pointSize: root._smallFontPointSize
                            text: root._chipValueText(chip.modelData.kind) + " ▾"
                        }
                    }

                    QGCMouseArea {
                        anchors.fill: parent
                        onClicked: optionsPopup.openFor(chip.modelData.kind, chip)
                    }
                }
            }
        }

        QGCLabel {
            objectName: "fleetTargetEmptyText"
            Layout.fillWidth: true
            visible: root._expanded && root._targetEmpty
            wrapMode: Text.WordWrap
            font.pointSize: root._smallFontPointSize
            color: qgcPal.warningText
            text: qsTr("No vehicle is in the target: the commands are off.")
        }

        RowLayout {
            objectName: "fleetStopRow"
            Layout.fillWidth: true
            spacing: root._margin
            visible: root._expanded

            QGCButton {
                objectName: "fleetHoldAllButton"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                enabled: !root._targetEmpty
                pointSize: root._fittedPointSize(text, availableWidth)
                heightFactor: 0.3 * root.contentScale
                text: qsTr("HOLD %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorBlue
                textColor: qgcPal.mapWidgetBorderLight
                onClicked: root._confirmHold()
            }

            QGCButton {
                objectName: "fleetRtlAllButton"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                enabled: !root._targetEmpty
                pointSize: root._fittedPointSize(text, availableWidth)
                heightFactor: 0.3 * root.contentScale
                text: qsTr("RTL %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorYellow
                textColor: qgcPal.mapWidgetBorderDark
                onClicked: root.controller.rtlAll()
            }

            QGCButton {
                objectName: "fleetLandAllButton"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                enabled: !root._targetEmpty
                pointSize: root._fittedPointSize(text, availableWidth)
                heightFactor: 0.3 * root.contentScale
                text: qsTr("LAND %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorRed
                textColor: qgcPal.mapWidgetBorderLight
                onClicked: root._confirmLand()
            }
        }

        RowLayout {
            objectName: "fleetModeRow"
            Layout.fillWidth: true
            spacing: root._margin
            visible: root._expanded

            QGCLabel {
                font.pointSize: root._fontPointSize
                text: qsTr("Mode for %1").arg(root._targetWord)
            }

            QGCComboBox {
                id: modeCombo
                objectName: "fleetModeCombo"
                Layout.fillWidth: true
                enabled: !root._targetEmpty && root._commonModes.length > 0
                font.pointSize: root._fontPointSize
                model: root._commonModes
                alternateText: root._commonModes.length === 0 ? qsTr("The target vehicles share no flight mode") : ""
            }

            QGCButton {
                objectName: "fleetModeSetButton"
                enabled: modeCombo.enabled && modeCombo.currentIndex >= 0
                pointSize: root._fontPointSize
                heightFactor: 0.3 * root.contentScale
                text: qsTr("SET")
                onClicked: root._confirmSetMode(modeCombo.currentText)
            }

            Connections {
                target: modeCombo.popup

                function onAboutToShow() {
                    root._refreshCommonModes()
                }
            }
        }

        RowLayout {
            objectName: "fleetTakeoffMissionRow"
            Layout.fillWidth: true
            spacing: root._margin
            visible: root._expanded

            QGCButton {
                objectName: "fleetTakeoffAllButton"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                enabled: !root._targetEmpty
                pointSize: root._fittedPointSize(text, availableWidth)
                heightFactor: 0.3 * root.contentScale
                text: qsTr("TAKEOFF %1 %2 m").arg(root._targetWord).arg(root.controller.takeoffAltitude)
                backgroundColor: qgcPal.colorGreen
                textColor: qgcPal.mapWidgetBorderDark
                onClicked: root.controller.takeoffAll()
            }

            QGCButton {
                objectName: "fleetStartMissionAllButton"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                enabled: !root._targetEmpty
                pointSize: root._fittedPointSize(text, availableWidth)
                heightFactor: 0.3 * root.contentScale
                text: qsTr("START MISSION %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorGreen
                textColor: qgcPal.mapWidgetBorderDark
                onClicked: root._confirmStartMission()
            }
        }

        RowLayout {
            objectName: "fleetForceArmRow"
            Layout.fillWidth: true
            spacing: root._margin
            visible: root._expanded

            QGCButton {
                objectName: "fleetForceArmAllButton"
                Layout.fillWidth: true
                enabled: !root._targetEmpty && root._countArmedAmong(root._targetVehicles()) < root._targetVehicles().length
                pointSize: root._fontPointSize
                heightFactor: 0.3 * root.contentScale
                text: qsTr("FORCE ARM %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorRed
                textColor: qgcPal.mapWidgetBorderLight
                onClicked: root._confirmForceArm()
            }

            QGCButton {
                objectName: "fleetRebootAllButton"
                Layout.fillWidth: true
                enabled: !root._targetEmpty
                pointSize: root._fontPointSize
                heightFactor: 0.3 * root.contentScale
                text: qsTr("REBOOT %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorOrange
                textColor: qgcPal.mapWidgetBorderDark
                onClicked: root._confirmReboot()
            }
        }

        RowLayout {
            objectName: "fleetResendRow"
            Layout.fillWidth: true
            spacing: root._margin
            visible: root._expanded

            QGCLabel {
                font.pointSize: root._fontPointSize
                text: qsTr("Send")
            }

            FactTextField {
                objectName: "fleetAttemptsField"
                Layout.preferredWidth: root._fieldWidth
                font.pointSize: root._fontPointSize
                fact: root._flyViewSettings.fleetCommandAttempts
            }

            QGCLabel {
                font.pointSize: root._fontPointSize
                text: qsTr("times, every")
            }

            FactTextField {
                objectName: "fleetIntervalField"
                Layout.preferredWidth: root._fieldWidth
                font.pointSize: root._fontPointSize
                fact: root._flyViewSettings.fleetCommandIntervalSec
            }
        }
    }

    Component.onCompleted: {
        _expanded = QGroundControl.loadBoolGlobalSetting(_expandedSettingsKey, true)
        _tableLayout = QGroundControl.loadBoolGlobalSetting(_tableLayoutSettingsKey, false)
        _refreshCommonModes()
    }
}
