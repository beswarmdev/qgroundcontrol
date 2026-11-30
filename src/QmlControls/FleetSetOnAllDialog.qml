import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

import QGroundControl
import QGroundControl.Controls

/// Sets one parameter on the vehicles the user marks, all of them at first. The value is typed as for the edited
/// vehicle and copied, as its raw value, to the marked vehicles that can take it.
QGCPopupDialog {
    id: root
    objectName: "parameterEditor_setOnAllDialog"
    title: qsTr("Set %1 on all vehicles").arg(fact.name)
    buttons: Dialog.Save | Dialog.Cancel
    acceptButtonEnabled: fleetController.selectedCount > 0

    property Fact fact
    /// Vehicle of the parameter being set
    property var sourceVehicle
    /// FleetParameterController of the editor, so the editor and this dialog never cancel each other
    property var fleetController

    readonly property real _rowSpacing: ScreenTools.defaultFontPixelHeight / 2

    function _valueText(target) {
        const typed = valueField.text + (fact.units !== "" ? " " + fact.units : "")
        const asName = target.parameterName !== fact.name ? qsTr(" (as %1)").arg(target.parameterName) : ""
        return qsTr("now %1 → %2").arg(target.valueText).arg(typed) + asName
    }

    onAccepted: {
        const error = fleetController.applyCookedText(valueField.text)
        if (error !== "") {
            errorLabel.text = error
            preventClose = true
        }
    }

    Component.onCompleted: fleetController.prepareAll(sourceVehicle, fact)

    QGCPalette { id: qgcPal; colorGroupEnabled: true }

    ColumnLayout {
        width: Math.min(mainWindow.width * 0.75, ScreenTools.defaultFontPixelWidth * 70)
        spacing: root._rowSpacing

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.fact.shortDescription
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: ScreenTools.defaultFontPixelWidth

            QGCTextField {
                id: valueField
                objectName: "parameterEditor_setOnAllValue"
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 14
                text: root.fact.valueString
                focus: visible
                inputMethodHints: (root.fact.typeIsString || ScreenTools.isiOS) ? Qt.ImhNone : Qt.ImhFormattedNumbersOnly
            }

            QGCLabel {
                text: root.fact.units
            }

            Item {
                Layout.fillWidth: true
            }

            QGCLabel {
                color: qgcPal.textSecondary
                text: qsTr("Min %1 · Max %2 · Default %3").arg(root.fact.minString).arg(root.fact.maxString).arg(root.fact.defaultValueString)
            }
        }

        QGCLabel {
            id: errorLabel
            objectName: "parameterEditor_setOnAllError"
            Layout.fillWidth: true
            visible: text !== ""
            wrapMode: Text.WordWrap
            color: qgcPal.errorText
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: ScreenTools.defaultFontPixelWidth

            QGCLabel {
                font.bold: true
                text: qsTr("Vehicles")
            }

            Item {
                Layout.fillWidth: true
            }

            QGCButton {
                objectName: "parameterEditor_setOnAllSelectNone"
                small: true
                text: qsTr("Select none")
                onClicked: root.fleetController.selectNone()
            }
        }

        Repeater {
            model: root.fleetController.targets

            RowLayout {
                id: targetRow

                required property var object

                Layout.fillWidth: true
                spacing: ScreenTools.defaultFontPixelWidth

                QGCCheckBox {
                    objectName: "parameterEditor_setOnAllTarget_" + targetRow.object.vehicleId
                    text: targetRow.object.vehicleLabel
                    enabled: targetRow.object.applicable
                    checked: targetRow.object.selected
                    onClicked: targetRow.object.selected = checked
                }

                QGCLabel {
                    objectName: "parameterEditor_setOnAllInfo_" + targetRow.object.vehicleId
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: targetRow.object.applicable ? qgcPal.textPrimary : qgcPal.warningText
                    text: targetRow.object.applicable ? root._valueText(targetRow.object) : targetRow.object.reason
                }
            }
        }

        QGCLabel {
            objectName: "parameterEditor_setOnAllCount"
            text: qsTr("Saves on %1 vehicles").arg(root.fleetController.selectedCount)
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Warning: Modifying values while vehicle is in flight can lead to vehicle instability and possible vehicle loss. ") +
                  qsTr("Make sure you know what you are doing and double-check your values before Save!")
        }
    }
}
