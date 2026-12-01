import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Creates, loads, saves, renames and deletes the fleet parameter profiles, and edits the parameters that are never
/// copied between drones
QGCPopupDialog {
    id: root
    objectName: "parameterEditor_profilesDialog"
    title: qsTr("Fleet parameter profiles")
    buttons: Dialog.Close

    property string _selected: ""

    readonly property var _profiles: FleetParameterProfiles.profiles
    readonly property real _rowSpacing: ScreenTools.defaultFontPixelHeight / 2

    function _summary(name) {
        const info = FleetParameterProfiles.info(name)
        if (!info || info.firmware === undefined) {
            return ""
        }
        return qsTr("%1 · %2 autopilot, %3 SBC parameters").arg(info.firmware).arg(info.autopilotCount).arg(info.sbcCount)
    }

    function _showError(error) {
        if (error !== "") {
            QGroundControl.showMessageDialog(root, qsTr("Fleet parameter profiles"), error)
        }
    }

    function _baseName(path) {
        const file = path.split(/[\\/]/).pop()
        const dot = file.lastIndexOf(".")
        return dot > 0 ? file.substring(0, dot) : file
    }

    function _askName(title, initialText, callback) {
        nameDialogFactory.open({ title: title, initialText: initialText, callback: callback })
    }

    function _newFromVehicle(vehicle) {
        _askName(qsTr("New profile from Vehicle %1").arg(vehicle.id), qsTr("Vehicle %1").arg(vehicle.id), function(name) {
            root._showError(FleetParameterProfiles.createFromVehicle(name, vehicle))
        })
    }

    function _saveExclusions() {
        const lines = exclusionsArea.text.split("\n").map(line => line.trim()).filter(line => line !== "")
        BeSwarmFleetSettings.profileExclusions = lines
    }

    onClosed: _saveExclusions()

    QGCPalette { id: qgcPal; colorGroupEnabled: true }

    QGCFileDialog {
        id: fileDialog
        folder: QGroundControl.settingsManager.appSettings.parameterSavePath
        nameFilters: [ qsTr("Parameter Files (*.params)"), qsTr("All Files (*)") ]
        defaultSuffix: "params"

        onAcceptedForLoad: (file) => {
            close()
            root._askName(qsTr("Name of the profile"), root._baseName(file), function(name) {
                root._showError(FleetParameterProfiles.importParamsFile(name, file))
            })
        }

        onAcceptedForSave: (file) => {
            close()
            root._showError(FleetParameterProfiles.exportParamsFile(root._selected, file))
        }
    }

    QGCPopupDialogFactory {
        id: nameDialogFactory
        dialogComponent: nameDialogComponent
    }

    Component {
        id: nameDialogComponent

        QGCPopupDialog {
            id: nameDialog
            objectName: "parameterEditor_profileNameDialog"
            buttons: Dialog.Ok | Dialog.Cancel
            acceptButtonEnabled: nameField.text.trim() !== ""

            property string initialText
            property var callback

            onAccepted: nameDialog.callback(nameField.text.trim())

            ColumnLayout {
                width: ScreenTools.defaultFontPixelWidth * 40
                spacing: root._rowSpacing

                QGCLabel {
                    text: qsTr("Profile name")
                }

                QGCTextField {
                    id: nameField
                    objectName: "parameterEditor_profileNameField"
                    Layout.fillWidth: true
                    text: nameDialog.initialText
                    focus: visible
                    onAccepted: nameDialog._accept()
                }
            }
        }
    }

    QGCMenu {
        id: vehicleMenu

        Instantiator {
            model: QGroundControl.multiVehicleManager.vehicles

            delegate: QGCMenuItem {
                required property var object

                text: qsTr("Vehicle %1").arg(object.id)
                onTriggered: root._newFromVehicle(object)
            }

            onObjectAdded: (index, object) => vehicleMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => vehicleMenu.removeItem(object)
        }
    }

    RowLayout {
        spacing: ScreenTools.defaultFontPixelWidth * 2

        ColumnLayout {
            Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 50
            Layout.alignment: Qt.AlignTop
            spacing: root._rowSpacing

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: ScreenTools.defaultFontPixelHeight * 12
                color: qgcPal.windowInset
                radius: ScreenTools.defaultFontPixelWidth / 2

                QGCListView {
                    id: profileList
                    objectName: "parameterEditor_profileList"
                    anchors.fill: parent
                    anchors.margins: ScreenTools.defaultFontPixelWidth / 2
                    clip: true
                    spacing: ScreenTools.defaultFontPixelHeight / 4
                    model: root._profiles

                    delegate: Rectangle {
                        id: profileRow

                        required property string modelData

                        width: ListView.view ? ListView.view.width : 0
                        height: profileColumn.implicitHeight + ScreenTools.defaultFontPixelHeight / 2
                        radius: ScreenTools.defaultFontPixelWidth / 2
                        color: profileRow.modelData === root._selected ? qgcPal.accentSubtle : "transparent"

                        ColumnLayout {
                            id: profileColumn
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.margins: ScreenTools.defaultFontPixelWidth / 2
                            spacing: 0

                            QGCLabel {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.bold: true
                                text: profileRow.modelData
                            }

                            QGCLabel {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                font.pointSize: ScreenTools.smallFontPointSize
                                color: qgcPal.textSecondary
                                text: root._summary(profileRow.modelData)
                            }
                        }

                        QGCMouseArea {
                            anchors.fill: parent
                            onClicked: root._selected = profileRow.modelData
                        }
                    }
                }

                QGCLabel {
                    anchors.centerIn: parent
                    visible: root._profiles.length === 0
                    color: qgcPal.textSecondary
                    text: qsTr("No profiles yet")
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: ScreenTools.defaultFontPixelWidth

                QGCButton {
                    objectName: "parameterEditor_profileNewFromVehicle"
                    text: qsTr("New from vehicle")
                    enabled: QGroundControl.multiVehicleManager.vehicles.count > 0
                    onClicked: vehicleMenu.popup()
                }

                QGCButton {
                    objectName: "parameterEditor_profileLoadFile"
                    text: qsTr("Load .params file…")
                    onClicked: {
                        fileDialog.title = qsTr("Load a parameter file as profile")
                        fileDialog.openForLoad()
                    }
                }

                QGCButton {
                    objectName: "parameterEditor_profileSaveFile"
                    text: qsTr("Save as file…")
                    enabled: root._selected !== ""
                    onClicked: {
                        fileDialog.title = qsTr("Save the profile as a parameter file")
                        fileDialog.openForSave()
                    }
                }

                QGCButton {
                    objectName: "parameterEditor_profileRename"
                    text: qsTr("Rename")
                    enabled: root._selected !== ""
                    onClicked: {
                        const from = root._selected
                        root._askName(qsTr("Rename profile"), from, function(name) {
                            const error = FleetParameterProfiles.rename(from, name)
                            if (error === "") {
                                root._selected = name
                            }
                            root._showError(error)
                        })
                    }
                }

                QGCButton {
                    objectName: "parameterEditor_profileDelete"
                    text: qsTr("Delete")
                    enabled: root._selected !== ""
                    onClicked: {
                        const name = root._selected
                        QGroundControl.showMessageDialog(root, qsTr("Delete profile"),
                                                         qsTr("Delete the profile \"%1\"? This cannot be undone.").arg(name),
                                                         Dialog.Cancel | Dialog.Ok, function() {
                                                             FleetParameterProfiles.remove(name)
                                                             root._selected = ""
                                                         })
                    }
                }
            }
        }

        ColumnLayout {
            Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 40
            Layout.alignment: Qt.AlignTop
            spacing: root._rowSpacing

            QGCLabel {
                font.bold: true
                text: qsTr("Never copied between drones")
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: qgcPal.textSecondary
                text: qsTr("Calibration, ids, serial ports, statistics and the RTL altitude of the altitude layers stay as they are on each drone. One name per line; * matches any text.")
            }

            ScrollView {
                Layout.fillWidth: true
                Layout.preferredHeight: ScreenTools.defaultFontPixelHeight * 9

                TextArea {
                    id: exclusionsArea
                    objectName: "parameterEditor_profileExclusions"
                    font.pointSize: ScreenTools.defaultFontPointSize
                    color: qgcPal.textPrimary
                    selectByMouse: true
                    text: BeSwarmFleetSettings.profileExclusions.join("\n")
                    background: Rectangle {
                        color: qgcPal.windowInset
                        radius: ScreenTools.defaultFontPixelWidth / 2
                    }
                }
            }
        }
    }
}
