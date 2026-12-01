import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Confirmation for the fleet wide commands: a dimmed backdrop over the views and a card with a blinking frame in the
/// middle of the screen. Steps are accepted one after the other, and the callback runs after the last.
/// The first step may list vehicles with a check box each; the callback then receives the ids that are checked.
Item {
    id: root
    objectName: "fleetConfirmOverlay"

    readonly property int currentStep: _currentStep
    readonly property int stepCount: _steps.length
    readonly property int secondStepDelayMs: 1500
    /// Ids of the checked vehicles of the first step, in the order of its rows; empty when it has no vehicle list
    readonly property var selectedVehicleIds: _selectionActive
                                              ? _vehicleRows.filter(row => row.selectable && _selection[row.vehicleId] === true)
                                                            .map(row => row.vehicleId)
                                              : []

    property var _steps: []
    property int _currentStep: 0
    property var _onAccepted: null
    property bool _acceptEnabled: true
    property var _selection: ({})

    readonly property var _step: _currentStep > 0 ? _steps[_currentStep - 1] : undefined
    readonly property var _vehicleRows: _steps.length > 0 && _steps[0].vehicles !== undefined ? _steps[0].vehicles : []
    readonly property bool _listOnly: _steps.length > 0 && _steps[0].listOnly === true
    readonly property bool _selectionActive: _vehicleRows.length > 0 && !_listOnly
    readonly property bool _showVehicles: _step !== undefined && _step.vehicles !== undefined
    // Column of the vehicle names: after the check boxes, or first when the vehicles are only listed
    readonly property int _nameColumn: _listOnly ? 0 : 1
    readonly property color _accentColor: _step ? _step.accentColor : qgcPal.colorRed
    readonly property real _frameWidth: ScreenTools.defaultFontPixelWidth * 0.6
    readonly property real _margin: ScreenTools.defaultFontPixelWidth * 2

    /// steps: array of 1 or 2 { title, message, confirmText, accentColor }. onAccepted runs once, after the last step.
    /// The first step may add vehicles (rows { vehicleId, name, dotColor, now, nowColor, outcome, outcomeColor,
    /// outcomeBold, selectable }), vehicleColumns (4 titles) and selectedCountText. Every vehicle that can be selected
    /// starts checked, onAccepted receives selectedVehicleIds, and %1 in the texts of every step is their count.
    /// With listOnly: true the vehicles are only shown, under 3 column titles: no check box, the rows that are not
    /// selectable are dimmed, and the texts are used as they are.
    function show(steps, onAccepted) {
        unlockTimer.stop()
        _acceptEnabled = true
        _steps = steps
        _onAccepted = onAccepted
        let selection = {}
        for (const row of _vehicleRows) {
            selection[row.vehicleId] = row.selectable
        }
        _selection = selection
        _currentStep = steps.length > 0 ? 1 : 0
    }

    function cancel() {
        unlockTimer.stop()
        _currentStep = 0
        _steps = []
        _onAccepted = null
    }

    function _accept() {
        if (_currentStep < _steps.length) {
            // A double tap must not go through both steps
            _acceptEnabled = false
            _currentStep++
            unlockTimer.restart()
            return
        }

        const callback = _onAccepted
        const vehicleIds = selectedVehicleIds
        cancel()
        if (callback) {
            callback(vehicleIds)
        }
    }

    function _setSelected(vehicleId, selected) {
        let selection = Object.assign({}, _selection)
        selection[vehicleId] = selected
        _selection = selection
    }

    function _text(text) {
        return _selectionActive && text.indexOf("%1") >= 0 ? text.arg(selectedVehicleIds.length) : text
    }

    visible: _currentStep > 0

    QGCPalette { id: qgcPal }

    Timer {
        id: unlockTimer
        interval: root.secondStepDelayMs
        onTriggered: root._acceptEnabled = true
    }

    Rectangle {
        anchors.fill: parent
        color: qgcPal.window
        opacity: 0.7
    }

    DeadMouseArea {
        anchors.fill: parent
    }

    Rectangle {
        id: card
        objectName: "fleetConfirmCard"
        anchors.centerIn: parent
        width: root._vehicleRows.length > 0 ? Math.min(root.width * 0.9, ScreenTools.defaultFontPixelWidth * 90)
                                            : Math.min(root.width * 0.8, ScreenTools.defaultFontPixelWidth * 60)
        height: cardColumn.implicitHeight + root._margin * 2 + root._frameWidth * 2
        color: qgcPal.window
        radius: ScreenTools.defaultFontPixelWidth

        Rectangle {
            anchors.fill: parent
            color: "transparent"
            radius: card.radius
            border.width: root._frameWidth
            border.color: root._accentColor

            SequentialAnimation on opacity {
                running: root.visible
                loops: Animation.Infinite
                NumberAnimation { from: 1; to: 0.35; duration: 600 }
                NumberAnimation { from: 0.35; to: 1; duration: 600 }
            }
        }

        ColumnLayout {
            id: cardColumn
            anchors.fill: parent
            anchors.margins: root._margin + root._frameWidth
            spacing: root._margin

            QGCLabel {
                objectName: "fleetConfirmTitle"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                font.bold: true
                font.pointSize: ScreenTools.largeFontPointSize * 1.5
                color: root._accentColor
                text: root._step ? root._text(root._step.title) : ""
            }

            QGCLabel {
                objectName: "fleetConfirmMessage"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: root._step ? root._text(root._step.message) : ""
            }

            GridLayout {
                objectName: "fleetConfirmVehicleList"
                Layout.fillWidth: true
                visible: root._showVehicles
                columns: root._nameColumn + 3
                columnSpacing: root._margin
                rowSpacing: root._margin / 2

                Repeater {
                    model: root._showVehicles ? root._step.vehicleColumns : []

                    QGCLabel {
                        required property int index
                        required property string modelData

                        Layout.row: 0
                        Layout.column: index
                        color: qgcPal.textSecondary
                        text: modelData
                    }
                }

                Repeater {
                    model: root._showVehicles && !root._listOnly ? root._step.vehicles : []

                    Item {
                        id: checkCell

                        required property int index
                        required property var modelData

                        Layout.row: index + 1
                        Layout.column: 0
                        implicitWidth: vehicleCheck.implicitWidth
                        implicitHeight: vehicleCheck.implicitHeight
                        opacity: modelData.selectable ? 1 : 0.55

                        QGCCheckBox {
                            id: vehicleCheck
                            objectName: checkCell.modelData.selectable ? "fleetConfirmVehicle_" + checkCell.modelData.vehicleId : ""
                            visible: checkCell.modelData.selectable
                            checked: root._selection[checkCell.modelData.vehicleId] === true
                            onClicked: root._setSelected(checkCell.modelData.vehicleId, checked)
                        }
                    }
                }

                Repeater {
                    model: root._showVehicles ? root._step.vehicles : []

                    RowLayout {
                        required property int index
                        required property var modelData

                        Layout.row: index + 1
                        Layout.column: root._nameColumn
                        spacing: ScreenTools.defaultFontPixelWidth
                        opacity: modelData.selectable ? 1 : 0.55

                        Rectangle {
                            Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 0.6
                            Layout.preferredHeight: Layout.preferredWidth
                            radius: width / 2
                            color: modelData.dotColor
                        }

                        QGCLabel {
                            text: modelData.name
                        }
                    }
                }

                Repeater {
                    model: root._showVehicles ? root._step.vehicles : []

                    QGCLabel {
                        required property int index
                        required property var modelData

                        Layout.row: index + 1
                        Layout.column: root._nameColumn + 1
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        opacity: modelData.selectable ? 1 : 0.55
                        color: modelData.nowColor
                        text: modelData.now
                    }
                }

                Repeater {
                    model: root._showVehicles ? root._step.vehicles : []

                    QGCLabel {
                        required property int index
                        required property var modelData

                        Layout.row: index + 1
                        Layout.column: root._nameColumn + 2
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        opacity: modelData.selectable ? 1 : 0.55
                        font.bold: modelData.outcomeBold
                        color: modelData.outcomeColor
                        text: modelData.outcome
                    }
                }
            }

            QGCLabel {
                objectName: "fleetConfirmSelectedCount"
                Layout.fillWidth: true
                visible: root._showVehicles && !root._listOnly
                horizontalAlignment: Text.AlignHCenter
                color: qgcPal.textSecondary
                text: root._showVehicles && !root._listOnly
                      ? root._step.selectedCountText.arg(root.selectedVehicleIds.length)
                                                    .arg(root._vehicleRows.filter(row => row.selectable).length)
                      : ""
            }

            QGCLabel {
                objectName: "fleetConfirmStep"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: root.stepCount === 2
                color: qgcPal.textSecondary
                text: qsTr("Step %1 of %2").arg(root.currentStep).arg(root.stepCount)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: root._margin

                QGCButton {
                    objectName: "fleetConfirmCancelButton"
                    Layout.fillWidth: true
                    pointSize: ScreenTools.largeFontPointSize
                    text: qsTr("Cancel")
                    onClicked: root.cancel()
                }

                QGCButton {
                    objectName: "fleetConfirmAcceptButton"
                    Layout.fillWidth: true
                    pointSize: ScreenTools.largeFontPointSize
                    enabled: root._acceptEnabled && (!root._selectionActive || root.selectedVehicleIds.length > 0)
                    opacity: enabled ? 1 : 0.4
                    backgroundColor: root._accentColor
                    textColor: root._accentColor.hslLightness > 0.5 ? qgcPal.mapWidgetBorderDark : qgcPal.mapWidgetBorderLight
                    text: root._acceptEnabled ? (root._step ? root._text(root._step.confirmText) : "") : qsTr("Wait")
                    onClicked: root._accept()
                }
            }
        }
    }
}
