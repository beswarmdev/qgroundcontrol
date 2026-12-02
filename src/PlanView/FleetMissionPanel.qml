pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Sends the mission of the plan to every target vehicle, each copy moved by the offset of the vehicle: X to the east,
/// Y to the north and Z up, either one step more for each next vehicle or typed per vehicle
Rectangle {
    id: root
    objectName: "fleetMissionPanel"

    required property var planMasterController

    /// FleetMissionController.movedPaths, for the lines on the Plan map
    readonly property var movedPaths: missionController.movedPaths

    readonly property bool _perVehicle: BeSwarmFleetSettings.missionOffsetMode === "perVehicle"
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property real _fieldWidth: ScreenTools.defaultFontPixelWidth * 7
    // The table fits the panel with the longest name, of MAV_SYSID 255, and the altitudes of every row whole: its
    // offset fields and its spacing are narrower than the step fields, and "Now" wraps in what is left
    readonly property real _tableSpacing: _margin / 2
    readonly property real _offsetFieldWidth: ScreenTools.defaultFontPixelWidth * 6
    readonly property real _stripeWidth: ScreenTools.defaultFontPixelWidth * 0.6
    readonly property real _vehicleColumnWidth: Math.max(_textWidth(qsTr("Vehicle")),
                                                         _stripeWidth + _margin / 2 + _textWidth(qsTr("Vehicle %1").arg(255))) + 1
    readonly property real _fliesAtColumnWidth: _widestFliesAtText() + 1
    readonly property var _lostIds: missionController.rows.filter(row => row.lost).map(row => row.vehicleId)
    readonly property var _targetChoices: [
        { value: "all", text: qsTr("All") },
        { value: "A", text: qsTr("Group %1").arg("A") },
        { value: "B", text: qsTr("Group %1").arg("B") },
        { value: "C", text: qsTr("Group %1").arg("C") },
        { value: "selected", text: qsTr("Selected") }
    ]
    // Read by _colorOf() so that bindings follow the colors, which are not properties
    property int _colorsRevision: 0

    function _colorOf(vehicleId) {
        _colorsRevision
        return BeSwarmFleetSettings.vehicleColor(vehicleId)
    }

    function _metres(value) {
        return value === undefined || value === null || isNaN(value) ? "—" : String(Math.round(value * 10) / 10)
    }

    /// A number typed with a dot or a comma ("1.5", "1,5", "-3"); NaN for anything else
    function _parseMetres(text) {
        const normalized = text.trim().replace(",", ".")
        return /^[-+]?(\d+\.?\d*|\.\d+)$/.test(normalized) ? Number(normalized) : NaN
    }

    function _setStep(axis, text) {
        const value = _parseMetres(text)
        if (isNaN(value)) {
            return
        }
        switch (axis) {
        case "x":
            BeSwarmFleetSettings.missionStepX = value
            break
        case "y":
            BeSwarmFleetSettings.missionStepY = value
            break
        default:
            BeSwarmFleetSettings.missionStepZ = value
        }
    }

    function _setOffset(vehicleId, axis, text) {
        const value = _parseMetres(text)
        if (isNaN(value)) {
            return
        }
        let offset = BeSwarmFleetSettings.missionOffset(vehicleId)
        offset[["x", "y", "z"].indexOf(axis)] = value
        BeSwarmFleetSettings.setMissionOffset(vehicleId, offset[0], offset[1], offset[2])
    }

    function _fliesAtText(row) {
        return qsTr("%1–%2 m").arg(_metres(row.minAlt)).arg(_metres(row.maxAlt))
    }

    function _widestFliesAtText() {
        let widest = _textWidth(qsTr("Flies at"))
        for (const row of missionController.rows) {
            widest = Math.max(widest, _textWidth(_fliesAtText(row)))
        }
        return Math.ceil(widest)
    }

    function _textWidth(text) {
        // Read so that the bindings which measure follow the font, which advanceWidth() does not tell them about
        tableMetrics.font
        return tableMetrics.advanceWidth(text)
    }

    function _nowText(row) {
        switch (row.now) {
        case "lost":
            return qsTr("lost, skipped")
        case "flying":
            return qsTr("flying, replaces its mission now")
        case "replaces":
            return qsTr("replaces %1 items").arg(row.nowItems)
        }
        return qsTr("no mission")
    }

    function _nowColor(row) {
        switch (row.now) {
        case "lost":
            return qgcPal.colorGrey
        case "flying":
            return qgcPal.colorOrange
        }
        return qgcPal.textPrimary
    }

    function _checkColor(level) {
        switch (level) {
        case "block":
            return qgcPal.colorRed
        case "warn":
            return qgcPal.colorOrange
        case "ok":
            return qgcPal.colorGreen
        }
        return qgcPal.textSecondary
    }

    function _resultText(result) {
        switch (result.state) {
        case FleetMissionResult.State.Done:
            return qsTr("✓ sent, %1 items").arg(result.itemCount)
        case FleetMissionResult.State.Failed:
            return qsTr("✕ failed")
        case FleetMissionResult.State.Skipped:
            return qsTr("– skipped")
        }
        return qsTr("… sending")
    }

    width: ScreenTools.defaultFontPixelWidth * 56
    color: qgcPal.window
    border.color: qgcPal.borderSubtle
    border.width: 1

    QGCPalette { id: qgcPal; colorGroupEnabled: true }

    FontMetrics {
        id: tableMetrics
        font.family: ScreenTools.normalFontFamily
        font.pointSize: ScreenTools.defaultFontPointSize
    }

    FleetMissionController {
        id: missionController
        // A hidden panel, or the Plan view not shown, recalculates nothing while the vehicles move
        active: root.visible
        plan: root.planMasterController
        targetVehicleIds: mainWindow.fleetTargetIds
        restrictToTargets: mainWindow.fleetRestrictToTargets

        onFinished: (done, total) => resultDialogFactory.open({ doneCount: done, totalCount: total })
    }

    Connections {
        target: BeSwarmFleetSettings

        function onColorsChanged() {
            root._colorsRevision++
        }
    }

    QGCPopupDialogFactory {
        id: resultDialogFactory
        dialogComponent: resultDialogComponent
    }

    Component {
        id: resultDialogComponent

        QGCPopupDialog {
            id: resultDialog
            objectName: "fleetMissionResults"
            title: qsTr("Fleet mission: %1 of %2 vehicles").arg(doneCount).arg(totalCount)
            buttons: Dialog.Close

            property int doneCount: 0
            property int totalCount: 0

            ColumnLayout {
                width: ScreenTools.defaultFontPixelWidth * 70
                spacing: ScreenTools.defaultFontPixelHeight / 2

                Repeater {
                    model: missionController.results

                    RowLayout {
                        id: resultRow
                        objectName: "fleetMissionResult_" + resultRow.object.vehicleId

                        required property var object

                        readonly property var _color: root._colorOf(resultRow.object.vehicleId)

                        Layout.fillWidth: true
                        spacing: ScreenTools.defaultFontPixelWidth

                        Rectangle {
                            Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 0.6
                            Layout.preferredHeight: ScreenTools.defaultFontPixelHeight
                            radius: width / 2
                            visible: resultRow._color.valid
                            color: resultRow._color.valid ? resultRow._color : "transparent"
                        }

                        QGCLabel {
                            Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 12
                            font.bold: true
                            text: qsTr("Vehicle %1").arg(resultRow.object.vehicleId)
                        }

                        QGCLabel {
                            Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 16
                            color: resultRow.object.state === FleetMissionResult.State.Failed ? qgcPal.errorText : qgcPal.textPrimary
                            text: root._resultText(resultRow.object)
                        }

                        QGCLabel {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            color: qgcPal.textSecondary
                            text: resultRow.object.detail
                        }

                        QGCButton {
                            objectName: "fleetMissionRetry_" + resultRow.object.vehicleId
                            visible: resultRow.object.state === FleetMissionResult.State.Failed
                            text: qsTr("Retry Vehicle %1").arg(resultRow.object.vehicleId)
                            onClicked: {
                                resultDialog.close()
                                missionController.retry(resultRow.object.vehicleId)
                            }
                        }
                    }
                }
            }
        }
    }

    QGCFlickable {
        anchors.fill: parent
        anchors.margins: root._margin
        contentWidth: width
        contentHeight: column.height
        clip: true

        ColumnLayout {
            id: column
            width: parent.width
            spacing: ScreenTools.defaultFontPixelHeight / 2

            QGCLabel {
                Layout.fillWidth: true
                font.bold: true
                text: qsTr("Fleet mission")
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("The mission of this plan goes to every target vehicle, each copy moved by the offset of the vehicle: X to the east, Y to the north, Z up, in metres. Home and ROI items stay where they are.")
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: root._margin

                QGCLabel {
                    text: qsTr("Target")
                }

                QGCComboBox {
                    objectName: "fleetMission_target"
                    Layout.fillWidth: true
                    textRole: "text"
                    model: root._targetChoices
                    currentIndex: Math.max(0, root._targetChoices.findIndex(choice => choice.value === BeSwarmFleetSettings.target))
                    onActivated: (index) => BeSwarmFleetSettings.target = root._targetChoices[index].value
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: root._margin

                QGCButton {
                    objectName: "fleetMission_modeStep"
                    Layout.fillWidth: true
                    checkable: true
                    autoExclusive: true
                    checked: !root._perVehicle
                    text: qsTr("Step")
                    onClicked: BeSwarmFleetSettings.missionOffsetMode = "step"
                }

                QGCButton {
                    objectName: "fleetMission_modePerVehicle"
                    Layout.fillWidth: true
                    checkable: true
                    autoExclusive: true
                    checked: root._perVehicle
                    text: qsTr("Per vehicle")
                    onClicked: BeSwarmFleetSettings.missionOffsetMode = "perVehicle"
                }
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: qgcPal.textSecondary
                text: root._perVehicle
                      ? qsTr("Type the offset of each vehicle in the table.")
                      : qsTr("In order of MAV_SYSID, the first vehicle stays on the plan and each next one moves one more step. Vehicles without a link keep their place in the order.")
            }

            RowLayout {
                Layout.fillWidth: true
                visible: !root._perVehicle
                spacing: root._margin

                Repeater {
                    model: [
                        { axis: "x", label: qsTr("X") },
                        { axis: "y", label: qsTr("Y") },
                        { axis: "z", label: qsTr("Z") }
                    ]

                    RowLayout {
                        id: stepField

                        required property var modelData

                        readonly property real _value: stepField.modelData.axis === "x" ? BeSwarmFleetSettings.missionStepX
                                                                                       : (stepField.modelData.axis === "y" ? BeSwarmFleetSettings.missionStepY
                                                                                                                           : BeSwarmFleetSettings.missionStepZ)

                        spacing: root._margin / 2

                        QGCLabel {
                            text: stepField.modelData.label
                        }

                        QGCTextField {
                            objectName: "fleetMission_step" + stepField.modelData.axis.toUpperCase()
                            Layout.preferredWidth: root._fieldWidth
                            numericValuesOnly: true
                            showUnits: true
                            unitsLabel: qsTr("m")
                            text: String(stepField._value)
                            onEditingFinished: {
                                root._setStep(stepField.modelData.axis, text)
                                // Shows the stored value again, which also turns down what was not a number
                                text = Qt.binding(() => String(stepField._value))
                            }
                        }
                    }
                }
            }

            ColumnLayout {
                objectName: "fleetMission_table"
                Layout.fillWidth: true
                spacing: ScreenTools.defaultFontPixelHeight / 4

                RowLayout {
                    Layout.fillWidth: true
                    spacing: root._tableSpacing

                    QGCLabel {
                        Layout.preferredWidth: root._vehicleColumnWidth
                        color: qgcPal.textSecondary
                        text: qsTr("Vehicle")
                    }

                    Repeater {
                        model: [qsTr("X"), qsTr("Y"), qsTr("Z")]

                        QGCLabel {
                            required property string modelData

                            Layout.preferredWidth: root._offsetFieldWidth
                            color: qgcPal.textSecondary
                            text: modelData
                        }
                    }

                    QGCLabel {
                        Layout.preferredWidth: root._fliesAtColumnWidth
                        color: qgcPal.textSecondary
                        text: qsTr("Flies at")
                    }

                    QGCLabel {
                        Layout.fillWidth: true
                        color: qgcPal.textSecondary
                        text: qsTr("Now")
                    }
                }

                Repeater {
                    model: missionController.rows

                    RowLayout {
                        id: tableRow
                        objectName: "fleetMission_row_" + tableRow.modelData.vehicleId

                        required property var modelData

                        readonly property var _color: root._colorOf(tableRow.modelData.vehicleId)
                        readonly property color _textColor: tableRow.modelData.lost ? qgcPal.colorGrey : qgcPal.textPrimary

                        Layout.fillWidth: true
                        spacing: root._tableSpacing

                        RowLayout {
                            // A layout in a layout fills by default, and would then give up the width of the name
                            Layout.fillWidth: false
                            Layout.preferredWidth: root._vehicleColumnWidth
                            spacing: root._margin / 2

                            Rectangle {
                                Layout.preferredWidth: root._stripeWidth
                                Layout.preferredHeight: ScreenTools.defaultFontPixelHeight
                                radius: width / 2
                                visible: tableRow._color.valid
                                color: tableRow._color.valid ? tableRow._color : "transparent"
                            }

                            QGCLabel {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                color: tableRow._textColor
                                text: qsTr("Vehicle %1").arg(tableRow.modelData.vehicleId)
                            }
                        }

                        Repeater {
                            model: ["x", "y", "z"]

                            QGCTextField {
                                id: offsetField

                                required property string modelData

                                objectName: "fleetMission_offset_" + tableRow.modelData.vehicleId + "_" + offsetField.modelData
                                Layout.preferredWidth: root._offsetFieldWidth
                                enabled: root._perVehicle
                                numericValuesOnly: true
                                text: root._metres(tableRow.modelData[offsetField.modelData])
                                onEditingFinished: {
                                    root._setOffset(tableRow.modelData.vehicleId, offsetField.modelData, text)
                                    // Shows the stored value again, which also turns down what was not a number
                                    text = Qt.binding(() => root._metres(tableRow.modelData[offsetField.modelData]))
                                }
                            }
                        }

                        QGCLabel {
                            Layout.preferredWidth: root._fliesAtColumnWidth
                            color: tableRow._textColor
                            text: root._fliesAtText(tableRow.modelData)
                        }

                        QGCLabel {
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                            color: root._nowColor(tableRow.modelData)
                            text: root._nowText(tableRow.modelData)
                        }
                    }
                }
            }

            ColumnLayout {
                objectName: "fleetMission_checks"
                Layout.fillWidth: true
                spacing: ScreenTools.defaultFontPixelHeight / 4

                Repeater {
                    model: missionController.checks

                    RowLayout {
                        id: checkRow

                        required property var modelData

                        Layout.fillWidth: true
                        spacing: root._margin

                        Rectangle {
                            Layout.alignment: Qt.AlignTop
                            Layout.topMargin: ScreenTools.defaultFontPixelHeight * 0.3
                            Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 0.5
                            Layout.preferredHeight: Layout.preferredWidth
                            radius: width / 2
                            color: root._checkColor(checkRow.modelData.level)
                        }

                        QGCLabel {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            font.bold: checkRow.modelData.level === "block"
                            color: checkRow.modelData.level === "info" ? qgcPal.textSecondary : qgcPal.textPrimary
                            text: checkRow.modelData.text
                        }
                    }
                }
            }

            FleetMissionProfileChart {
                objectName: "fleetMission_profile"
                Layout.fillWidth: true
                profile: missionController.profile
                lostIds: root._lostIds
            }

            QGCButton {
                objectName: "fleetMission_send"
                Layout.fillWidth: true
                Layout.topMargin: ScreenTools.defaultFontPixelHeight / 2
                enabled: missionController.canSend
                text: qsTr("Send mission to %1 vehicles").arg(missionController.sendCount)
                onClicked: missionController.sendToFleet()
            }
        }
    }
}
