import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Puts each MAV_SYSID in group A, B, C or none, for the fleet commands with Target set to a group
QGCPopupDialog {
    id: root
    objectName: "fleetGroupsDialog"
    title: qsTr("Fleet groups")
    buttons: Dialog.Close

    readonly property var _vehicles: QGroundControl.multiVehicleManager.vehicles
    readonly property var _rowIds: _buildRowIds()
    readonly property var _groups: [
        { key: "A", label: qsTr("A") },
        { key: "B", label: qsTr("B") },
        { key: "C", label: qsTr("C") },
        { key: "", label: "—" }
    ]
    // Read by the functions below so that the dialog follows colors and groups, which are not properties
    property int _revision: 0

    function _buildRowIds() {
        _revision
        let ids = []
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle) {
                ids.push(vehicle.id)
            }
        }
        const entries = BeSwarmFleetSettings.colorEntries
        for (let i = 0; i < entries.length; i++) {
            if (ids.indexOf(entries[i].sysId) < 0) {
                ids.push(entries[i].sysId)
            }
        }
        return ids.sort((a, b) => a - b)
    }

    function _groupOf(sysId) {
        _revision
        return BeSwarmFleetSettings.vehicleGroup(sysId)
    }

    function _colorOf(sysId) {
        _revision
        return BeSwarmFleetSettings.vehicleColor(sysId)
    }

    QGCPalette { id: qgcPal; colorGroupEnabled: true }

    Connections {
        target: BeSwarmFleetSettings

        function onColorsChanged() {
            root._revision++
        }

        function onGroupsChanged() {
            root._revision++
        }
    }

    ColumnLayout {
        width: ScreenTools.defaultFontPixelWidth * 60
        spacing: ScreenTools.defaultFontPixelHeight / 2

        Repeater {
            model: root._rowIds

            RowLayout {
                id: groupRow

                required property int modelData

                readonly property var _color: root._colorOf(modelData)
                readonly property string _group: root._groupOf(modelData)

                Layout.fillWidth: true
                spacing: ScreenTools.defaultFontPixelWidth

                Rectangle {
                    Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 0.6
                    Layout.preferredHeight: ScreenTools.defaultFontPixelHeight * 1.5
                    radius: width / 2
                    visible: groupRow._color.valid
                    color: groupRow._color.valid ? groupRow._color : "transparent"
                }

                QGCLabel {
                    Layout.fillWidth: true
                    text: qsTr("Vehicle %1").arg(groupRow.modelData)
                }

                Repeater {
                    model: root._groups

                    QGCButton {
                        required property var modelData

                        objectName: "fleetGroup_" + groupRow.modelData + "_" + (modelData.key === "" ? "none" : modelData.key)
                        checked: groupRow._group === modelData.key
                        text: modelData.label
                        onClicked: BeSwarmFleetSettings.setVehicleGroup(groupRow.modelData, modelData.key)
                    }
                }
            }
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: qgcPal.textSecondary
            text: qsTr("Kept by MAV_SYSID between runs. A drone in no group only gets commands with Target = All.")
        }
    }
}
