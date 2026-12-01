import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Writes a profile to the vehicles the user marks: the autopilot and SBC parameters that differ, with the ones a
/// vehicle cannot take listed apart
QGCPopupDialog {
    id: root
    objectName: "parameterEditor_profileApplyDialog"
    title: qsTr("Apply profile \"%1\"").arg(profileName)
    buttons: Dialog.Save | Dialog.Cancel
    // The values of a previous Save may still be on their way: the list below is prepared again when they are done
    acceptButtonEnabled: !applyController.busy && applyController.selectedChanges > 0

    property string profileName
    /// FleetProfileApplyController of the editor, which outlives this dialog while the values are written
    property var applyController

    readonly property real _rowSpacing: ScreenTools.defaultFontPixelHeight / 2

    onAccepted: applyController.apply()

    Component.onCompleted: applyController.prepare(profileName)

    QGCPalette { id: qgcPal; colorGroupEnabled: true }

    Connections {
        target: root.applyController

        function onBusyChanged() {
            if (!root.applyController.busy) {
                root.applyController.prepare(root.profileName)
            }
        }
    }

    ColumnLayout {
        width: Math.min(mainWindow.width * 0.75, ScreenTools.defaultFontPixelWidth * 80)
        spacing: root._rowSpacing

        QGCLabel {
            objectName: "parameterEditor_profileApplyBusy"
            Layout.fillWidth: true
            visible: root.applyController.busy
            wrapMode: Text.WordWrap
            color: qgcPal.warningText
            text: qsTr("Applying… the previous values are still being written. Save is available when they are done.")
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Autopilot and SBC parameters that differ from the profile. Calibration and ids are never copied.")
        }

        Repeater {
            model: root.applyController.vehicles

            ColumnLayout {
                id: vehicleItem

                required property var object

                property bool _expanded: false
                readonly property var _color: BeSwarmFleetSettings.vehicleColor(vehicleItem.object.vehicleId)

                Layout.fillWidth: true
                spacing: 0

                RowLayout {
                    Layout.fillWidth: true
                    spacing: ScreenTools.defaultFontPixelWidth

                    Rectangle {
                        Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 0.6
                        Layout.preferredHeight: ScreenTools.defaultFontPixelHeight
                        radius: width / 2
                        visible: vehicleItem._color.valid
                        color: vehicleItem._color.valid ? vehicleItem._color : "transparent"
                    }

                    QGCCheckBox {
                        objectName: "parameterEditor_profileApplyVehicle_" + vehicleItem.object.vehicleId
                        text: vehicleItem.object.vehicleLabel
                        enabled: vehicleItem.object.changes.length > 0
                        checked: vehicleItem.object.selected
                        onClicked: vehicleItem.object.selected = checked
                    }

                    QGCLabel {
                        objectName: "parameterEditor_profileApplyChanges_" + vehicleItem.object.vehicleId
                        text: vehicleItem.object.changes.length > 0
                              ? qsTr("%1 changes").arg(vehicleItem.object.changes.length)
                              : qsTr("already equal (0 changes)")

                        QGCMouseArea {
                            anchors.fill: parent
                            enabled: vehicleItem.object.changes.length > 0
                            onClicked: vehicleItem._expanded = !vehicleItem._expanded
                        }
                    }

                    QGCLabel {
                        visible: vehicleItem.object.changes.length > 0
                        text: vehicleItem._expanded ? "▴" : "▾"
                    }

                    QGCLabel {
                        objectName: "parameterEditor_profileApplyNotApplicable_" + vehicleItem.object.vehicleId
                        visible: vehicleItem.object.notApplicable.length > 0
                        color: qgcPal.warningText
                        text: qsTr("%1 not applicable").arg(vehicleItem.object.notApplicable.length)
                    }

                    Item {
                        Layout.fillWidth: true
                    }
                }

                ColumnLayout {
                    objectName: "parameterEditor_profileApplyList_" + vehicleItem.object.vehicleId
                    Layout.fillWidth: true
                    Layout.leftMargin: ScreenTools.defaultFontPixelWidth * 4
                    visible: vehicleItem._expanded
                    spacing: 0

                    Repeater {
                        model: vehicleItem._expanded ? vehicleItem.object.changes : []

                        QGCLabel {
                            required property var modelData

                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.pointSize: ScreenTools.smallFontPointSize
                            text: (modelData.componentId === 191 ? qsTr("SBC ") : "") + modelData.name + "   "
                                  + modelData.currentText + " → " + modelData.newText
                        }
                    }

                    Repeater {
                        model: vehicleItem._expanded ? vehicleItem.object.notApplicable : []

                        QGCLabel {
                            required property var modelData

                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            font.pointSize: ScreenTools.smallFontPointSize
                            color: qgcPal.warningText
                            text: modelData.name + "   " + modelData.reason
                        }
                    }
                }
            }
        }

        QGCLabel {
            objectName: "parameterEditor_profileApplyCount"
            text: qsTr("Saves %1 values on %2 vehicles").arg(root.applyController.selectedChanges).arg(root.applyController.selectedVehicles)
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Warning: Modifying values while vehicle is in flight can lead to vehicle instability and possible vehicle loss. ") +
                  qsTr("Make sure you know what you are doing and double-check your values before Save!")
        }
    }
}
