pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls
import QGroundControl.FlyView

/// Flight status of the fleet: how many vehicles fly and are lost, the fleet commands and the telemetry of every vehicle
Item {
    id: root
    objectName: "fleetView_flightStatusPage"

    readonly property var _vehicles: QGroundControl.multiVehicleManager.vehicles
    readonly property var _controller: mainWindow.fleetController
    readonly property var _confirmOverlay: mainWindow.fleetConfirmOverlay
    readonly property var _targetIds: mainWindow.fleetTargetIds
    readonly property string _targetWord: mainWindow.fleetTargetWord
    readonly property bool _targetEmpty: mainWindow.fleetTargetEmpty
    readonly property int _flyingCount: _countVehicles(vehicle => vehicle.underway)
    readonly property int _lostCount: _countVehicles(vehicle => vehicle.vehicleLinkManager.communicationLost)
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property var _targetChoices: [
        { value: "all", text: qsTr("All") },
        { value: "A", text: qsTr("Group %1").arg("A") },
        { value: "B", text: qsTr("Group %1").arg("B") },
        { value: "C", text: qsTr("Group %1").arg("C") },
        { value: "selected", text: qsTr("Selected") }
    ]
    // Flight modes every target vehicle has, refreshed when the target changes and when the menu opens
    property var _commonModes: []

    function _countVehicles(predicate) {
        let count = 0
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle && predicate(vehicle)) {
                count++
            }
        }
        return count
    }

    function _refreshCommonModes() {
        _commonModes = _controller ? _controller.commonFlightModes() : []
    }

    on_TargetIdsChanged: _refreshCommonModes()
    on_LostCountChanged: _refreshCommonModes()

    Connections {
        target: root._vehicles

        function onCountChanged() {
            root._refreshCommonModes()
        }
    }

    // The flight modes of a vehicle may come after it connects
    Instantiator {
        model: QGroundControl.multiVehicleManager.vehicles

        delegate: Connections {
            required property var object

            target: object

            function onFlightModesChanged() {
                root._refreshCommonModes()
            }
        }
    }

    Popup {
        id: modeMenu
        objectName: "fleetStatus_modeMenu"

        // Room from the button down to the bottom of the window, set when the menu opens: the modes scroll in it
        property real maximumHeight: 0

        height: Math.min(implicitHeight, maximumHeight)
        padding: root._margin
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        onAboutToShow: root._refreshCommonModes()

        background: Rectangle {
            color: qgcPal.window
            radius: ScreenTools.defaultBorderRadius
            border.color: qgcPal.borderSubtle
            border.width: 1
        }

        contentItem: QGCFlickable {
            implicitWidth: modeColumn.implicitWidth
            implicitHeight: modeColumn.implicitHeight
            contentWidth: width
            contentHeight: modeColumn.implicitHeight
            flickableDirection: Flickable.VerticalFlick

            ColumnLayout {
                id: modeColumn
                width: parent.width
                spacing: root._margin / 2

                Repeater {
                    model: root._commonModes

                    QGCButton {
                        id: modeButton

                        required property string modelData

                        objectName: "fleetStatus_mode_" + modeButton.modelData
                        Layout.fillWidth: true
                        text: modeButton.modelData
                        onClicked: {
                            modeMenu.close()
                            root._confirmOverlay.confirmSetMode(modeButton.modelData)
                        }
                    }
                }

                QGCLabel {
                    visible: root._commonModes.length === 0
                    color: qgcPal.warningText
                    text: qsTr("The target vehicles share no flight mode")
                }
            }
        }
    }

    QGCPalette { id: qgcPal }

    ColumnLayout {
        anchors.fill: parent
        spacing: root._margin

        RowLayout {
            Layout.fillWidth: true
            spacing: root._margin * 2

            QGCLabel {
                font.pointSize: ScreenTools.largeFontPointSize
                font.bold: true
                text: qsTr("Flight status")
            }

            QGCLabel {
                objectName: "fleetStatus_summary"
                color: qgcPal.textSecondary
                text: qsTr("%1 vehicles · %2 flying · %3 lost").arg(root._vehicles.count).arg(root._flyingCount).arg(root._lostCount)
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: root._margin

            RowLayout {
                spacing: root._margin / 2

                QGCLabel {
                    text: qsTr("Target")
                }

                QGCComboBox {
                    objectName: "fleetStatus_target"
                    sizeToContents: true
                    textRole: "text"
                    model: root._targetChoices
                    currentIndex: Math.max(0, root._targetChoices.findIndex(choice => choice.value === BeSwarmFleetSettings.target))
                    onActivated: (index) => BeSwarmFleetSettings.target = root._targetChoices[index].value
                }
            }

            QGCButton {
                objectName: "fleetStatus_holdAll"
                enabled: !root._targetEmpty
                text: qsTr("HOLD %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorBlue
                textColor: qgcPal.mapWidgetBorderLight
                onClicked: root._confirmOverlay.confirmHold()
            }

            QGCButton {
                objectName: "fleetStatus_rtlAll"
                enabled: !root._targetEmpty
                text: qsTr("RTL %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorYellow
                textColor: qgcPal.mapWidgetBorderDark
                onClicked: root._controller.rtlAll()
            }

            QGCButton {
                objectName: "fleetStatus_landAll"
                enabled: !root._targetEmpty
                text: qsTr("LAND %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorRed
                textColor: qgcPal.mapWidgetBorderLight
                onClicked: root._confirmOverlay.confirmLand()
            }

            QGCButton {
                id: modeAllButton
                objectName: "fleetStatus_modeAll"
                enabled: !root._targetEmpty && root._commonModes.length > 0
                text: qsTr("Mode for %1…").arg(root._targetWord)
                onClicked: {
                    modeMenu.parent = modeAllButton
                    modeMenu.y = modeAllButton.height
                    modeMenu.maximumHeight = root.Window.height - modeAllButton.mapToItem(null, 0, modeAllButton.height).y - root._margin
                    modeMenu.open()
                }
            }

            QGCButton {
                objectName: "fleetStatus_startMissionAll"
                enabled: !root._targetEmpty
                text: qsTr("START MISSION %1").arg(root._targetWord)
                backgroundColor: qgcPal.colorGreen
                textColor: qgcPal.mapWidgetBorderDark
                onClicked: root._confirmOverlay.confirmStartMission()
            }

            QGCButton {
                objectName: "fleetStatus_stop"
                visible: root._controller.busy
                text: qsTr("Stop")
                onClicked: root._controller.cancel()
            }
        }

        QGCLabel {
            Layout.fillWidth: true
            visible: root._targetEmpty
            wrapMode: Text.WordWrap
            color: qgcPal.warningText
            text: qsTr("No vehicle is in the target: the commands are off.")
        }

        QGCLabel {
            Layout.fillWidth: true
            visible: !root._targetEmpty && root._commonModes.length === 0 && root._vehicles.count > 0
            wrapMode: Text.WordWrap
            color: qgcPal.textSecondary
            text: qsTr("The target vehicles share no flight mode")
        }

        FleetTelemetryTable {
            objectName: "fleetStatus_table"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root._vehicles.count > 0
            rowNamePrefix: "fleetStatus_row_"
            cellNamePrefix: "fleetStatus_cell_"
        }

        QGCLabel {
            objectName: "fleetStatus_empty"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root._vehicles.count === 0
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: qgcPal.textSecondary
            text: qsTr("No vehicles connected")
        }
    }

    Component.onCompleted: _refreshCommonModes()
}
