import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Balloon on the left of the fleet panel that tells whether one vehicle can arm and, when it cannot, the pre-arm
/// reasons the vehicle reported in the last 35 s, with buttons to ask the vehicle again and to open its messages
Popup {
    id: root
    objectName: "fleetArmReasonPopup"

    property var vehicle: null
    property Item anchorItem: null
    property real fontPointSize: ScreenTools.defaultFontPointSize
    /// "armed", "ready", "notReady" or "unknown"
    property string armableStatus: "unknown"
    property color statusColor: qgcPal.colorGrey

    readonly property bool _commLost: vehicle ? vehicle.vehicleLinkManager.communicationLost : false
    readonly property var _reasons: vehicle ? vehicle.prearmReasons : []
    readonly property real _secondaryPointSize: fontPointSize * 0.85
    readonly property real _arrowSize: ScreenTools.defaultFontPixelHeight * 0.8
    property real _arrowY: ScreenTools.defaultFontPixelHeight * 1.5
    property real _nowMs: Date.now()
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
        _nowMs = Date.now()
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

    function _titleText() {
        const id = vehicle ? vehicle.id : 0
        switch (armableStatus) {
        case "armed":
            return qsTr("Vehicle %1 · Armed").arg(id)
        case "ready":
            return qsTr("Vehicle %1 · Ready to arm").arg(id)
        case "notReady":
            return qsTr("Vehicle %1 · Not ready to arm").arg(id)
        }
        return qsTr("Vehicle %1 · Arming readiness unknown").arg(id)
    }

    function _bodyText() {
        switch (armableStatus) {
        case "ready":
            return qsTr("All pre-arm checks passed.")
        case "armed":
            return qsTr("The vehicle is armed.")
        case "unknown":
            return _commLost ? qsTr("No link to the vehicle.") : qsTr("Waiting for the vehicle's health report.")
        }
        return _reasons.length === 0 ? qsTr("The vehicle has not said why yet. Use Check again.") : ""
    }

    function _reasonAgeSeconds() {
        if (!vehicle || _reasons.length === 0) {
            return 0
        }
        return Math.max(0, Math.round((_nowMs - vehicle.prearmReasonsTime.getTime()) / 1000))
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

        Timer {
            interval: 1000
            repeat: true
            running: root.visible
            onTriggered: root._nowMs = Date.now()
        }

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
                objectName: "fleetArmReasonTitle"
                Layout.fillWidth: true
                font.bold: true
                font.pointSize: root.fontPointSize
                wrapMode: Text.WordWrap
                text: root._titleText()
            }

            QGCButton {
                objectName: "fleetArmReasonClose"
                pointSize: root.fontPointSize
                text: "✕"
                onClicked: root.close()
            }
        }

        QGCLabel {
            objectName: "fleetArmReasonBody"
            Layout.fillWidth: true
            visible: text !== ""
            font.pointSize: root.fontPointSize
            wrapMode: Text.WordWrap
            text: root._bodyText()
        }

        ColumnLayout {
            objectName: "fleetArmReasonList"
            Layout.fillWidth: true
            visible: root.armableStatus === "notReady" && root._reasons.length > 0
            spacing: 0

            Repeater {
                model: root._reasons

                QGCLabel {
                    required property string modelData

                    Layout.fillWidth: true
                    font.pointSize: root.fontPointSize
                    wrapMode: Text.WordWrap
                    text: "• " + modelData
                }
            }
        }

        QGCLabel {
            objectName: "fleetArmReasonAge"
            Layout.fillWidth: true
            visible: root._reasons.length > 0
            font.pointSize: root._secondaryPointSize
            color: qgcPal.textSecondary
            text: qsTr("Reported by the vehicle %1 s ago").arg(root._reasonAgeSeconds())
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: ScreenTools.defaultFontPixelWidth

            QGCButton {
                objectName: "fleetArmReasonCheckAgain"
                pointSize: root.fontPointSize
                text: qsTr("Check again")
                enabled: root.vehicle ? !root.vehicle.armed : false
                onClicked: root.vehicle.runPrearmChecks()
            }

            QGCButton {
                objectName: "fleetArmReasonMessages"
                pointSize: root.fontPointSize
                text: qsTr("Messages")
                onClicked: {
                    const id = root.vehicle.id
                    root.close()
                    mainWindow.showFleetMessages(id)
                }
            }
        }
    }
}
