pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls
import QGroundControl.FactControls

/// Collapsible list of every connected vehicle with its link state, arming readiness, firmware and speech mute, plus the
/// mute-all and messages buttons, the arm reason balloon and the fleet wide RTL, Takeoff, Land, Force Arm and Reboot buttons
Item {
    id: root
    objectName: "flyViewFleetPanel"

    property real maximumHeight
    /// FleetConfirmOverlay which asks for the confirmation of Land, Force Arm and Reboot
    property var confirmOverlay

    /// Fixed enlargement of the whole panel: width, fonts, buttons, fields, dots and icons
    readonly property real contentScale: 1.5
    readonly property real baseFontPointSize: ScreenTools.defaultFontPointSize
    readonly property bool expanded: _expanded
    readonly property alias controller: fleetController

    readonly property string _expandedSettingsKey: "FlyViewFleetPanelExpanded"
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
    // Read by _vehicleColor() so that bindings follow the colors, which are not properties
    property int _colorsRevision: 0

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
            title: qsTr("LAND ALL VEHICLES"),
            message: qsTr("%1 armed vehicles will land at their current position.").arg(_countArmedVehicles()),
            confirmText: qsTr("LAND ALL"),
            accentColor: qgcPal.colorRed
        }], function() { fleetController.landAll() })
    }

    function _confirmReboot() {
        if (!confirmOverlay) {
            return
        }
        const count = _vehicles.count
        const armed = _countArmedVehicles()
        let message = qsTr("%1 vehicles will reboot their flight controller and lose their link until it restarts.").arg(count)
        if (armed > 0) {
            message += "\n" + qsTr("WARNING: %1 of them are ARMED.").arg(armed)
        }
        confirmOverlay.show([{
            title: qsTr("REBOOT ALL AUTOPILOTS"),
            message: message,
            confirmText: qsTr("REBOOT ALL"),
            accentColor: qgcPal.colorOrange
        }, {
            title: qsTr("CONFIRM REBOOT"),
            message: qsTr("Second confirmation: reboot %1 autopilots now?").arg(count),
            confirmText: qsTr("YES, REBOOT NOW"),
            accentColor: qgcPal.colorRed
        }], function() { fleetController.rebootAll() })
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
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle) {
                rows.push(_forceArmRow(vehicle))
            }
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
        }], function(vehicleIds) { fleetController.forceArmVehicles(vehicleIds) })
    }

    function _commandName() {
        switch (fleetController.activeCommand) {
        case FleetCommandController.Command.Land:
            return qsTr("Land")
        case FleetCommandController.Command.Takeoff:
            return qsTr("Takeoff")
        case FleetCommandController.Command.Reboot:
            return qsTr("Reboot")
        case FleetCommandController.Command.ForceArm:
            return qsTr("Force arm")
        }
        return qsTr("RTL")
    }

    function _entryFor(vehicleId) {
        return fleetController.vehicleStatus[String(vehicleId)]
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
            return qsTr("%1: not supported").arg(command)
        case FleetCommandController.VehicleState.Skipped:
            return qsTr("%1: skipped (disarmed)").arg(command)
        case FleetCommandController.VehicleState.Cancelled:
            return qsTr("%1: stopped").arg(command)
        }
        return ""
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
            return qsTr("Takeoff: climbing to %1 m").arg(fleetController.takeoffAltitude)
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
        switch (fleetController.activeCommand) {
        case FleetCommandController.Command.Takeoff:
            return _takeoffStatusText(entry)
        case FleetCommandController.Command.Reboot:
            return _rebootStatusText(entry)
        case FleetCommandController.Command.ForceArm:
            return _forceArmStatusText(entry)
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
        const status = fleetController.vehicleStatus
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

    width: ScreenTools.defaultFontPixelWidth * 36 * contentScale
    height: Math.min(maximumHeight, column.implicitHeight + _margin * 2)
    visible: !QGroundControl.videoManager.fullScreen && _vehicles.count > 0

    QGCPalette { id: qgcPal }

    FleetCommandController { id: fleetController }

    Connections {
        target: root._vehicles

        function onCountChanged() {
            // Nothing is left to command, so a pending confirmation has no meaning
            if (root._vehicles.count === 0 && root.confirmOverlay) {
                root.confirmOverlay.cancel()
            }
        }
    }

    Connections {
        target: FleetRestartController

        function onRestartStarted() {
            fleetController.cancel()
            armReasonPopup.close()
            sbcPopup.close()
            if (root.confirmOverlay) {
                root.confirmOverlay.cancel()
            }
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
            implicitHeight: headerRow.implicitHeight

            // Below the header buttons, which handle their own clicks
            QGCMouseArea {
                fillItem: headerItem
                onClicked: root._setExpanded(!root._expanded)
            }

            RowLayout {
                id: headerRow
                anchors.fill: parent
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

        QGCListView {
            id: vehicleList
            objectName: "fleetVehicleList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: Math.min(contentHeight, ScreenTools.defaultFontPixelHeight * 12 * root.contentScale)
            visible: root._expanded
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
            objectName: "fleetSummary"
            Layout.fillWidth: true
            visible: fleetController.activeCommand !== FleetCommandController.Command.None
            elide: Text.ElideRight
            font.pointSize: root._fontPointSize
            text: root._summaryText()
        }

        QGCButton {
            objectName: "fleetStopButton"
            Layout.fillWidth: true
            visible: fleetController.busy
            pointSize: root._fontPointSize
            heightFactor: 0.3 * root.contentScale
            text: qsTr("Stop")
            onClicked: fleetController.cancel()
        }

        RowLayout {
            objectName: "fleetRtlRow"
            Layout.fillWidth: true
            spacing: root._margin
            visible: root._expanded

            QGCButton {
                objectName: "fleetRtlAllButton"
                Layout.fillWidth: true
                pointSize: root._fontPointSize
                heightFactor: 0.3 * root.contentScale
                text: qsTr("RTL ALL")
                backgroundColor: qgcPal.colorYellow
                textColor: qgcPal.mapWidgetBorderDark
                onClicked: fleetController.rtlAll()
            }
        }

        RowLayout {
            objectName: "fleetTakeoffLandRow"
            Layout.fillWidth: true
            spacing: root._margin
            visible: root._expanded

            QGCButton {
                objectName: "fleetTakeoffAllButton"
                Layout.fillWidth: true
                pointSize: root._fontPointSize
                heightFactor: 0.3 * root.contentScale
                text: qsTr("TAKEOFF ALL %1 m").arg(fleetController.takeoffAltitude)
                backgroundColor: qgcPal.colorGreen
                textColor: qgcPal.mapWidgetBorderDark
                onClicked: fleetController.takeoffAll()
            }

            QGCButton {
                objectName: "fleetLandAllButton"
                Layout.fillWidth: true
                pointSize: root._fontPointSize
                heightFactor: 0.3 * root.contentScale
                text: qsTr("LAND ALL")
                backgroundColor: qgcPal.colorRed
                textColor: qgcPal.mapWidgetBorderLight
                onClicked: root._confirmLand()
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
                enabled: root._armedCount < root._vehicles.count
                pointSize: root._fontPointSize
                heightFactor: 0.3 * root.contentScale
                text: qsTr("FORCE ARM ALL")
                backgroundColor: qgcPal.colorRed
                textColor: qgcPal.mapWidgetBorderLight
                onClicked: root._confirmForceArm()
            }

            QGCButton {
                objectName: "fleetRebootAllButton"
                Layout.fillWidth: true
                pointSize: root._fontPointSize
                heightFactor: 0.3 * root.contentScale
                text: qsTr("REBOOT ALL")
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

    Component.onCompleted: _expanded = QGroundControl.loadBoolGlobalSetting(_expandedSettingsKey, true)
}
