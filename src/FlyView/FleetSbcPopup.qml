import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Balloon on the left of the fleet panel with the state, details and script buttons of the onboard SBC of one vehicle
Popup {
    id: root
    objectName: "fleetSbcPopup"

    property var vehicle: null
    property Item anchorItem: null
    property real fontPointSize: ScreenTools.defaultFontPointSize
    /// "none", "lost", "warning", "idle" or "running"
    property string sbcStatus: "none"
    property color statusColor: qgcPal.colorGrey
    /// Script version most SBCs of the fleet report
    property string fleetVersion: ""

    readonly property var _sbc: vehicle ? vehicle.sbc : null
    readonly property bool _controlsEnabled: _sbc && sbcStatus !== "none" && sbcStatus !== "lost"
    readonly property bool _versionDiffers: _sbc && _sbc.softwareVersion !== "" && fleetVersion !== "" && _sbc.softwareVersion !== fleetVersion
    readonly property bool _temperatureHigh: _sbc && _sbc.cpuTemperatureC >= BeSwarmFleetSettings.sbcTemperatureWarnC
    readonly property real _arrowSize: ScreenTools.defaultFontPixelHeight * 0.8
    readonly property string _unknownText: "—"
    property real _arrowY: ScreenTools.defaultFontPixelHeight * 1.5
    property real _closedMs: 0
    property var _closedVehicle: null

    function openFor(vehicle, anchorItem) {
        // A press outside closes the balloon before the click on its own button arrives
        if (_closedVehicle === vehicle && Date.now() - _closedMs < 300) {
            _closedVehicle = null
            return
        }
        if (opened && root.vehicle === vehicle) {
            close()
            return
        }
        root.vehicle = vehicle
        root.anchorItem = anchorItem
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

    function _scriptText() {
        switch (_sbc ? _sbc.state : VehicleSbc.State.None) {
        case VehicleSbc.State.Running:
            return qsTr("running")
        case VehicleSbc.State.Idle:
            return qsTr("idle")
        case VehicleSbc.State.Error:
            return qsTr("error")
        case VehicleSbc.State.Lost:
            return qsTr("lost")
        }
        return qsTr("no SBC")
    }

    function _cpuText() {
        if (!_sbc || (_sbc.cpuLoadPct < 0 && isNaN(_sbc.cpuTemperatureC))) {
            return _unknownText
        }
        const load = _sbc.cpuLoadPct < 0 ? _unknownText : _sbc.cpuLoadPct
        const temperature = isNaN(_sbc.cpuTemperatureC) ? _unknownText : _sbc.cpuTemperatureC.toFixed(0)
        return qsTr("%1% · %2 °C").arg(load).arg(temperature)
    }

    function _memoryText() {
        if (!_sbc || _sbc.ramUsedMiB < 0 || _sbc.ramTotalMiB < 0) {
            return _unknownText
        }
        return qsTr("%1 of %2 MB").arg(_sbc.ramUsedMiB).arg(_sbc.ramTotalMiB)
    }

    function _diskText() {
        return _sbc && _sbc.diskUsedPct >= 0 ? qsTr("%1% used").arg(_sbc.diskUsedPct) : _unknownText
    }

    function _uptimeText() {
        if (!_sbc || _sbc.uptimeSec < 0) {
            return _unknownText
        }
        return qsTr("%1 h %2 min").arg(Math.floor(_sbc.uptimeSec / 3600)).arg(Math.floor((_sbc.uptimeSec % 3600) / 60))
    }

    function _hostText() {
        if (!_sbc) {
            return _unknownText
        }
        const parts = [_sbc.hostname, _sbc.serialNumber].filter(part => part !== "")
        return parts.length > 0 ? parts.join(" · ") : _unknownText
    }

    width: ScreenTools.defaultFontPixelWidth * 42 * 1.5
    padding: ScreenTools.defaultFontPixelWidth
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    onVehicleChanged: {
        if (!vehicle) {
            close()
        }
    }
    onClosed: {
        _closedVehicle = vehicle
        _closedMs = Date.now()
    }

    QGCPalette { id: qgcPal }

    Connections {
        target: QGroundControl.multiVehicleManager.vehicles

        function onCountChanged() {
            // The vehicle of an open balloon was removed
            if (root.opened && !root.vehicle) {
                root.close()
            }
        }
    }

    background: Rectangle {
        color: qgcPal.window
        radius: ScreenTools.defaultFontPixelWidth / 2
        border.color: qgcPal.borderSubtle
        border.width: 1

        // Behind the balloon, so only the half that points to the panel shows
        Rectangle {
            z: -1
            x: parent.width - root._arrowSize / 2
            y: root._arrowY - root._arrowSize / 2
            width: root._arrowSize
            height: root._arrowSize
            rotation: 45
            color: qgcPal.window
            border.color: qgcPal.borderSubtle
            border.width: 1
        }
    }

    contentItem: ColumnLayout {
        spacing: ScreenTools.defaultFontPixelHeight / 2

        RowLayout {
            Layout.fillWidth: true
            spacing: ScreenTools.defaultFontPixelWidth

            Rectangle {
                Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 0.6
                Layout.preferredHeight: Layout.preferredWidth
                radius: width / 2
                color: root.statusColor
            }

            QGCLabel {
                objectName: "fleetSbcTitle"
                Layout.fillWidth: true
                font.bold: true
                font.pointSize: root.fontPointSize
                wrapMode: Text.WordWrap
                text: qsTr("Vehicle %1 · SBC").arg(root.vehicle ? root.vehicle.id : 0)
            }

            QGCButton {
                objectName: "fleetSbcClose"
                pointSize: root.fontPointSize
                text: "✕"
                onClicked: root.close()
            }
        }

        GridLayout {
            objectName: "fleetSbcDetails"
            Layout.fillWidth: true
            columns: 2
            columnSpacing: ScreenTools.defaultFontPixelWidth
            rowSpacing: ScreenTools.defaultFontPixelHeight / 4

            QGCLabel {
                font.pointSize: root.fontPointSize
                color: qgcPal.textSecondary
                text: qsTr("Script")
            }

            QGCLabel {
                objectName: "fleetSbcScript"
                Layout.fillWidth: true
                font.pointSize: root.fontPointSize
                wrapMode: Text.WordWrap
                text: root._scriptText()
            }

            QGCLabel {
                font.pointSize: root.fontPointSize
                color: qgcPal.textSecondary
                text: qsTr("Last message")
            }

            QGCLabel {
                objectName: "fleetSbcLastMessage"
                Layout.fillWidth: true
                font.pointSize: root.fontPointSize
                wrapMode: Text.WordWrap
                text: root._sbc && root._sbc.lastMessage !== "" ? root._sbc.lastMessage : root._unknownText
            }

            QGCLabel {
                font.pointSize: root.fontPointSize
                color: qgcPal.textSecondary
                text: qsTr("Script version")
            }

            QGCLabel {
                objectName: "fleetSbcVersion"
                Layout.fillWidth: true
                font.pointSize: root.fontPointSize
                wrapMode: Text.WordWrap
                color: root._versionDiffers ? qgcPal.warningText : qgcPal.textPrimary
                text: {
                    const version = root._sbc && root._sbc.softwareVersion !== "" ? root._sbc.softwareVersion : root._unknownText
                    return root._versionDiffers ? version + qsTr(" · fleet uses %1").arg(root.fleetVersion) : version
                }
            }

            QGCLabel {
                font.pointSize: root.fontPointSize
                color: qgcPal.textSecondary
                text: qsTr("Host")
            }

            QGCLabel {
                objectName: "fleetSbcHost"
                Layout.fillWidth: true
                font.pointSize: root.fontPointSize
                wrapMode: Text.WordWrap
                text: root._hostText()
            }

            QGCLabel {
                font.pointSize: root.fontPointSize
                color: qgcPal.textSecondary
                text: qsTr("CPU")
            }

            QGCLabel {
                objectName: "fleetSbcCpu"
                Layout.fillWidth: true
                font.pointSize: root.fontPointSize
                color: root._temperatureHigh ? qgcPal.errorText : qgcPal.textPrimary
                text: root._cpuText()
            }

            QGCLabel {
                font.pointSize: root.fontPointSize
                color: qgcPal.textSecondary
                text: qsTr("Memory")
            }

            QGCLabel {
                objectName: "fleetSbcMemory"
                Layout.fillWidth: true
                font.pointSize: root.fontPointSize
                text: root._memoryText()
            }

            QGCLabel {
                font.pointSize: root.fontPointSize
                color: qgcPal.textSecondary
                text: qsTr("Disk")
            }

            QGCLabel {
                objectName: "fleetSbcDisk"
                Layout.fillWidth: true
                font.pointSize: root.fontPointSize
                text: root._diskText()
            }

            QGCLabel {
                font.pointSize: root.fontPointSize
                color: qgcPal.textSecondary
                text: qsTr("Up for")
            }

            QGCLabel {
                objectName: "fleetSbcUptime"
                Layout.fillWidth: true
                font.pointSize: root.fontPointSize
                text: root._uptimeText()
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: ScreenTools.defaultFontPixelWidth

            QGCButton {
                objectName: "fleetSbcStart"
                pointSize: root.fontPointSize
                enabled: root._controlsEnabled
                text: qsTr("Start script")
                onClicked: root._sbc.startScript()
            }

            QGCButton {
                objectName: "fleetSbcStop"
                pointSize: root.fontPointSize
                enabled: root._controlsEnabled
                text: qsTr("Stop script")
                onClicked: root._sbc.stopScript()
            }

            QGCButton {
                objectName: "fleetSbcRestart"
                pointSize: root.fontPointSize
                enabled: root._controlsEnabled
                text: qsTr("Restart script")
                onClicked: root._sbc.restartScript()
            }

            QGCButton {
                objectName: "fleetSbcReboot"
                pointSize: root.fontPointSize
                enabled: root._controlsEnabled
                text: qsTr("Reboot SBC…")
                onClicked: {
                    const sbc = root._sbc
                    QGroundControl.showMessageDialog(mainWindow, qsTr("Reboot SBC"),
                                                     qsTr("Reboot the SBC of Vehicle %1? Its script stops until the SBC is back.").arg(root.vehicle.id),
                                                     Dialog.Cancel | Dialog.Ok, () => sbc.reboot())
                }
            }

            QGCButton {
                objectName: "fleetSbcMessages"
                pointSize: root.fontPointSize
                text: qsTr("Messages of Vehicle %1").arg(root.vehicle ? root.vehicle.id : 0)
                onClicked: {
                    const id = root.vehicle.id
                    root.close()
                    mainWindow.showFleetMessages(id)
                }
            }
        }
    }
}
