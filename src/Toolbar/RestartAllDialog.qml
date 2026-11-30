import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

import QGroundControl
import QGroundControl.Controls

/// Asks before the application forgets every vehicle and connects the links again. Nothing is sent to the vehicles.
QGCPopupDialog {
    id: root
    objectName: "restartAllDialog"
    title: qsTr("Restart All")
    buttons: Dialog.Ok | Dialog.Cancel

    property int _vehicleCount: 0
    property var _armedIds: []

    function _countVehicles() {
        const vehicles = QGroundControl.multiVehicleManager.vehicles
        let armedIds = []
        for (let i = 0; i < vehicles.count; i++) {
            const vehicle = vehicles.get(i)
            if (vehicle && vehicle.armed) {
                armedIds.push(vehicle.id)
            }
        }
        _vehicleCount = vehicles.count
        _armedIds = armedIds
    }

    function _armedWarningText() {
        if (_armedIds.length === 1) {
            return qsTr("Vehicle %1 is ARMED: for a few seconds it does not hear this ground station, as if you closed the program.").arg(_armedIds[0])
        }
        return qsTr("%1 vehicles are ARMED: for a few seconds they do not hear this ground station, as if you closed the program.").arg(_armedIds.length)
    }

    onAccepted: FleetRestartController.restartAll()

    Component.onCompleted: _countVehicles()

    QGCPalette { id: qgcPal; colorGroupEnabled: true }

    ColumnLayout {
        width: ScreenTools.defaultFontPixelWidth * 60
        spacing: ScreenTools.defaultFontPixelHeight / 2

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.bold: true
            text: qsTr("Start fresh, as if you had just opened the program.")
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: ScreenTools.defaultFontPixelWidth * 2

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 0

                QGCLabel {
                    font.bold: true
                    text: qsTr("Forgets")
                }

                QGCLabel {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("• the %1 vehicles in the list").arg(root._vehicleCount)
                }

                QGCLabel {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("• their messages and speech mutes")
                }

                QGCLabel {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("• fleet command status and the vehicle tracks on the map")
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 0

                QGCLabel {
                    font.bold: true
                    text: qsTr("Keeps")
                }

                QGCLabel {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("• settings and saved links")
                }

                QGCLabel {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("• plans")
                }

                QGCLabel {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: qsTr("• maps and video")
                }
            }
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("Nothing is sent to the vehicles. The ones still transmitting show up again by themselves in a few seconds, as new vehicles.")
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: qgcPal.textSecondary
            text: qsTr("The telemetry log so far is closed and saved, as when you close the program.")
        }

        QGCLabel {
            objectName: "restartAllArmedWarning"
            Layout.fillWidth: true
            visible: root._armedIds.length > 0
            wrapMode: Text.WordWrap
            color: qgcPal.errorText
            text: root._armedWarningText()
        }
    }
}
