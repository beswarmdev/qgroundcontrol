import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

Rectangle {
    id: root
    objectName: "settingsPage_BeSwarmFleet"

    readonly property var _palette: BeSwarmFleetSettings.autoPalette()
    readonly property real _margins: ScreenTools.defaultFontPixelHeight
    readonly property real _swatchSize: ScreenTools.defaultFontPixelHeight * 1.5
    // Wide enough for the longest id, MAV_SYSID 255, so the labels stay whole and the columns of both lists in line
    readonly property real _sysIdLabelWidth: Math.max(ScreenTools.defaultFontPixelWidth * 12, Math.ceil(sysIdMetrics.advanceWidth) + 1)
    readonly property var _vehicles: QGroundControl.multiVehicleManager.vehicles
    readonly property var _rowIds: _buildRowIds()
    // Read by _buildRowIds() so that the rows follow the stored colors, which are not properties
    property int _colorsRevision: 0

    function _connectedIds() {
        let ids = []
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle) {
                ids.push(vehicle.id)
            }
        }
        return ids
    }

    function _buildRowIds() {
        _colorsRevision
        let ids = _connectedIds()
        const entries = BeSwarmFleetSettings.colorEntries
        for (let i = 0; i < entries.length; i++) {
            if (ids.indexOf(entries[i].sysId) < 0) {
                ids.push(entries[i].sysId)
            }
        }
        return ids.sort((a, b) => a - b)
    }

    function _hasStoredColor(sysId) {
        _colorsRevision
        const entries = BeSwarmFleetSettings.colorEntries
        for (let i = 0; i < entries.length; i++) {
            if (entries[i].sysId === sysId) {
                return true
            }
        }
        return false
    }

    function _colorOf(sysId) {
        _colorsRevision
        return BeSwarmFleetSettings.vehicleColor(sysId)
    }

    function _hostnameOf(sysId) {
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle && vehicle.id === sysId && vehicle.sbc) {
                return vehicle.sbc.hostname
            }
        }
        return ""
    }

    function _addSysId() {
        const sysId = parseInt(addSysIdField.text)
        if (isNaN(sysId) || sysId < 1 || sysId > 255) {
            return
        }
        if (!_hasStoredColor(sysId)) {
            BeSwarmFleetSettings.setVehicleColor(sysId, _palette[(sysId - 1) % _palette.length])
        }
        addSysIdField.text = ""
        addRow.visible = false
    }

    color: qgcPal.window
    anchors.fill: parent

    QGCPalette { id: qgcPal; colorGroupEnabled: true }

    TextMetrics {
        id: sysIdMetrics
        font.family: ScreenTools.normalFontFamily
        font.pointSize: ScreenTools.defaultFontPointSize
        text: qsTr("MAV_SYSID %1").arg(255)
    }

    Connections {
        target: BeSwarmFleetSettings

        function onColorsChanged() {
            root._colorsRevision++
        }
    }

    Popup {
        id: palettePopup
        objectName: "fleetColorPalette"

        property int sysId: 0
        property color currentColor: "transparent"

        function openFor(sysId, anchorItem) {
            palettePopup.sysId = sysId
            palettePopup.currentColor = root._colorOf(sysId)
            const point = anchorItem.mapToItem(root, 0, anchorItem.height)
            palettePopup.x = point.x
            palettePopup.y = point.y + ScreenTools.defaultFontPixelHeight / 4
            open()
        }

        padding: ScreenTools.defaultFontPixelWidth
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            color: qgcPal.window
            radius: ScreenTools.defaultFontPixelWidth / 2
            border.color: qgcPal.borderSubtle
            border.width: 1
        }

        contentItem: GridLayout {
            columns: 6
            columnSpacing: ScreenTools.defaultFontPixelWidth
            rowSpacing: ScreenTools.defaultFontPixelWidth

            Repeater {
                model: root._palette

                Rectangle {
                    id: swatch

                    required property string modelData

                    Layout.preferredWidth: root._swatchSize
                    Layout.preferredHeight: root._swatchSize
                    radius: ScreenTools.defaultFontPixelWidth / 2
                    color: swatch.modelData
                    border.color: Qt.colorEqual(swatch.modelData, palettePopup.currentColor) ? qgcPal.mapWidgetBorderLight : "transparent"
                    border.width: 3

                    QGCMouseArea {
                        anchors.fill: parent
                        onClicked: {
                            BeSwarmFleetSettings.setVehicleColor(palettePopup.sysId, swatch.modelData)
                            palettePopup.close()
                        }
                    }
                }
            }
        }
    }

    QGCFlickable {
        anchors.margins: root._margins
        anchors.fill: parent
        contentWidth: column.width
        contentHeight: column.height
        clip: true

        ColumnLayout {
            id: column
            width: Math.min(root.width - root._margins * 2, ScreenTools.defaultFontPixelWidth * 90)
            spacing: root._margins

            QGCLabel {
                text: qsTr("Drone colors by MAV_SYSID")
                font.bold: true
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("The color follows the MAV_SYSID, so a drone keeps it between runs. It shows as a stripe on the drone's row in the fleet panel and on its icon on the map.")
            }

            ColumnLayout {
                objectName: "fleetColorTable"
                Layout.fillWidth: true
                spacing: ScreenTools.defaultFontPixelHeight / 2

                Repeater {
                    model: root._rowIds

                    RowLayout {
                        id: colorRow

                        required property int modelData

                        readonly property bool _connected: root._connectedIds().indexOf(modelData) >= 0
                        readonly property var _color: root._colorOf(modelData)

                        objectName: "fleetColorRow_" + modelData
                        Layout.fillWidth: true
                        spacing: ScreenTools.defaultFontPixelWidth * 2

                        QGCLabel {
                            Layout.preferredWidth: root._sysIdLabelWidth
                            text: qsTr("MAV_SYSID %1").arg(colorRow.modelData)
                        }

                        Rectangle {
                            objectName: "fleetColorSwatch_" + colorRow.modelData
                            Layout.preferredWidth: root._swatchSize
                            Layout.preferredHeight: root._swatchSize
                            radius: ScreenTools.defaultFontPixelWidth / 2
                            color: colorRow._color.valid ? colorRow._color : "transparent"
                            border.color: qgcPal.borderSubtle
                            border.width: 1

                            QGCMouseArea {
                                anchors.fill: parent
                                onClicked: palettePopup.openFor(colorRow.modelData, parent)
                            }
                        }

                        QGCLabel {
                            Layout.fillWidth: true
                            color: colorRow._connected ? qgcPal.colorGreen : qgcPal.textSecondary
                            text: colorRow._connected ? qsTr("connected") : qsTr("not connected")
                        }

                        QGCButton {
                            text: qsTr("Remove")
                            enabled: root._hasStoredColor(colorRow.modelData)
                            onClicked: BeSwarmFleetSettings.removeVehicleColor(colorRow.modelData)
                        }
                    }
                }
            }

            QGCButton {
                objectName: "fleetColorAddButton"
                visible: !addRow.visible
                text: qsTr("+ Add MAV_SYSID")
                onClicked: addRow.visible = true
            }

            RowLayout {
                id: addRow
                visible: false
                spacing: ScreenTools.defaultFontPixelWidth

                QGCTextField {
                    id: addSysIdField
                    objectName: "fleetColorAddField"
                    Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 10
                    numericValuesOnly: true
                    placeholderText: qsTr("1 - 255")
                    validator: IntValidator {
                        bottom: 1
                        top: 255
                    }
                    onAccepted: root._addSysId()
                }

                QGCButton {
                    text: qsTr("Add")
                    enabled: addSysIdField.acceptableInput
                    onClicked: root._addSysId()
                }

                QGCButton {
                    text: qsTr("Cancel")
                    onClicked: {
                        addSysIdField.text = ""
                        addRow.visible = false
                    }
                }
            }

            QGCCheckBox {
                objectName: "fleetAutoColorsCheck"
                text: qsTr("Give unlisted ids an automatic color")
                checked: BeSwarmFleetSettings.autoColors
                onClicked: BeSwarmFleetSettings.autoColors = checked
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: qgcPal.warningText
                text: qsTr("Warn when two drones use the same MAV_SYSID (always on)")
            }

            QGCLabel {
                Layout.topMargin: root._margins
                text: qsTr("SBC logs")
                font.bold: true
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Address of the folder the SBC of each drone serves over HTTP, used to download its logs after a flight.")
            }

            QGCTextField {
                id: templateField
                objectName: "fleetSbcLogTemplateField"
                Layout.fillWidth: true
                text: BeSwarmFleetSettings.sbcLogUrlTemplate
                onEditingFinished: BeSwarmFleetSettings.sbcLogUrlTemplate = text
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: qgcPal.textSecondary
                text: qsTr("{100+sysid} is 100 + MAV_SYSID, the last part of the SBC's IP; {sysid} is the MAV_SYSID; {hostname} is the host name the SBC reports.")
            }

            Repeater {
                model: root._rowIds

                RowLayout {
                    id: overrideRow

                    required property int modelData

                    Layout.fillWidth: true
                    spacing: ScreenTools.defaultFontPixelWidth * 2

                    QGCLabel {
                        Layout.preferredWidth: root._sysIdLabelWidth
                        text: qsTr("MAV_SYSID %1").arg(overrideRow.modelData)
                    }

                    QGCTextField {
                        id: overrideField
                        objectName: "fleetSbcLogOverride_" + overrideRow.modelData
                        Layout.fillWidth: true
                        text: BeSwarmFleetSettings.sbcLogUrlOverride(overrideRow.modelData)
                        placeholderText: {
                            // Bound to the template so that the placeholder follows it
                            templateField.text
                            return BeSwarmFleetSettings.sbcLogUrl(overrideRow.modelData, root._hostnameOf(overrideRow.modelData))
                        }
                        onEditingFinished: BeSwarmFleetSettings.setSbcLogUrlOverride(overrideRow.modelData, text.trim())
                    }
                }
            }

            QGCLabel {
                Layout.topMargin: root._margins
                text: qsTr("Proximity alert")
                font.bold: true
            }

            QGCCheckBox {
                objectName: "fleetSettings_proximityEnabled"
                text: qsTr("Warn when two vehicles get too close")
                checked: BeSwarmFleetSettings.proximityAlertEnabled
                onClicked: BeSwarmFleetSettings.proximityAlertEnabled = checked
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("A red band at the top of the window, a spoken warning and a red circle on the map show when another vehicle comes inside the radius around a vehicle, as long as at least one of the two is flying. The band and the speech show on every screen.")
            }

            RowLayout {
                spacing: ScreenTools.defaultFontPixelWidth
                enabled: BeSwarmFleetSettings.proximityAlertEnabled

                QGCLabel {
                    text: qsTr("Radius")
                }

                QGCTextField {
                    objectName: "fleetSettings_proximityRadius"
                    Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 10
                    numericValuesOnly: true
                    showUnits: true
                    unitsLabel: qsTr("m")
                    text: String(BeSwarmFleetSettings.proximityRadiusM)
                    onEditingFinished: {
                        // "1,5" and "1.5" both mean 1.5 m
                        const normalized = text.trim().replace(",", ".")
                        const radius = /^\d+\.?\d*$|^\.\d+$/.test(normalized) ? Number(normalized) : NaN
                        // BeSwarmFleetSettings::kMinProximityRadiusM and kMaxProximityRadiusM, which QML cannot read
                        if (radius >= 0.5 && radius <= 100) {
                            BeSwarmFleetSettings.proximityRadiusM = radius
                        }
                        // Shows the stored value again, which also turns down what was not a radius
                        text = Qt.binding(() => String(BeSwarmFleetSettings.proximityRadiusM))
                    }
                }
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: qgcPal.textSecondary
                text: qsTr("Distance in 3D between the positions of the vehicles, from 0.5 to 100 m.")
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: qgcPal.warningText
                text: qsTr("Common GPS is off by 1 to 3 m, so with a small radius the alert can sound when the vehicles are apart and stay quiet when they are close. For a small radius, use RTK.")
            }

            QGCLabel {
                Layout.topMargin: root._margins
                text: qsTr("Fleet flight summary")
                font.bold: true
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("When the links of armed vehicles drop, the fleet flight stays open this long in case a link comes back. If none comes back, the flight ends at the last loss.")
            }

            RowLayout {
                spacing: ScreenTools.defaultFontPixelWidth

                QGCLabel {
                    text: qsTr("Wait for a lost link")
                }

                QGCTextField {
                    objectName: "fleetSettings_commLostGrace"
                    Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 10
                    numericValuesOnly: true
                    showUnits: true
                    unitsLabel: qsTr("s")
                    text: String(BeSwarmFleetSettings.commLostGraceSec)
                    onEditingFinished: {
                        const normalized = text.trim()
                        const seconds = /^\d+$/.test(normalized) ? Number(normalized) : NaN
                        // BeSwarmFleetSettings::kMinCommLostGraceSec and kMaxCommLostGraceSec, which QML cannot read
                        if (seconds >= 10 && seconds <= 600) {
                            BeSwarmFleetSettings.commLostGraceSec = seconds
                        }
                        // Shows the stored value again, which also turns down what was not a wait
                        text = Qt.binding(() => String(BeSwarmFleetSettings.commLostGraceSec))
                    }
                }
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: qgcPal.textSecondary
                text: qsTr("Whole seconds, from 10 to 600 s.")
            }
        }
    }
}
