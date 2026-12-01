import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtPositioning

import QGroundControl
import QGroundControl.Controls

/// Sends the fence of the plan and one rally point per vehicle (on a line or a grid around the first rally point of
/// the plan) to every connected vehicle
Rectangle {
    id: root
    objectName: "fleetGeoPanel"

    required property var planMasterController

    /// One { vehicleId, slot, coordinate, color } per connected vehicle, for the preview on the map
    readonly property var previewSlots: _buildPreviewSlots()

    readonly property var _vehicles: QGroundControl.multiVehicleManager.vehicles
    readonly property var _rallyPoints: planMasterController.rallyPointController.points
    readonly property var _fence: planMasterController.geoFenceController
    readonly property var _vehicleIds: _buildVehicleIds()
    readonly property int _armedCount: _countArmed()
    readonly property var _centre: _findCentre()
    readonly property bool _hasCentre: _centre.isValid
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    // Read by the functions below so that they follow the colors, which are not properties
    property int _colorsRevision: 0

    function _buildVehicleIds() {
        let ids = []
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle) {
                ids.push(vehicle.id)
            }
        }
        return ids.sort((a, b) => a - b)
    }

    function _findCentre() {
        // The coordinate of the first point is read through the list so that moving it updates the preview
        _rallyPoints.count
        return _rallyPoints.count > 0 ? _rallyPoints.get(0).coordinate : QtPositioning.coordinate()
    }

    function _colorOf(vehicleId) {
        _colorsRevision
        return BeSwarmFleetSettings.vehicleColor(vehicleId)
    }

    function _buildPreviewSlots() {
        // Read so that the preview follows the rally values
        BeSwarmFleetSettings.rallySpacingM
        BeSwarmFleetSettings.rallyLayout
        BeSwarmFleetSettings.rallyDirectionDeg
        BeSwarmFleetSettings.rallyAltitudeM
        if (!_hasCentre || _vehicleIds.length === 0) {
            return []
        }
        const coordinates = geo.rallySlots(_centre, _vehicleIds.length)
        let slots = []
        for (let i = 0; i < coordinates.length; i++) {
            slots.push({ vehicleId: _vehicleIds[i], slot: i + 1, coordinate: coordinates[i], color: _colorOf(_vehicleIds[i]) })
        }
        return slots
    }

    function _coordinateText(coordinate) {
        return coordinate.latitude.toFixed(6) + ", " + coordinate.longitude.toFixed(6)
    }

    function _stateText(state, doneText, failedText, pendingText, skippedText) {
        switch (state) {
        case FleetGeoResult.State.Done:
            return doneText
        case FleetGeoResult.State.Failed:
            return failedText
        case FleetGeoResult.State.Skipped:
            return skippedText
        }
        return pendingText
    }

    function _showResults(ok, failed, skipped) {
        resultDialogFactory.open({ okCount: ok, totalCount: ok + failed, skippedCount: skipped })
    }

    // Armed vehicles are left out: a fence sent to a drone in the air takes effect at once
    function _countArmed() {
        let count = 0
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle && vehicle.armed) {
                count++
            }
        }
        return count
    }

    width: ScreenTools.defaultFontPixelWidth * 40
    color: qgcPal.window
    border.color: qgcPal.borderSubtle
    border.width: 1

    QGCPalette { id: qgcPal; colorGroupEnabled: true }

    FleetGeoController {
        id: geo

        onFinished: (succeeded, failed, skipped) => root._showResults(succeeded, failed, skipped)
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
            objectName: "fleetGeoResultDialog"
            title: skippedCount > 0 ? qsTr("Fence and rally: %1 of %2 drones, %3 skipped").arg(okCount).arg(totalCount).arg(skippedCount)
                                    : qsTr("Fence and rally: %1 of %2 drones").arg(okCount).arg(totalCount)
            buttons: Dialog.Close

            property int okCount: 0
            property int totalCount: 0
            property int skippedCount: 0

            ColumnLayout {
                width: ScreenTools.defaultFontPixelWidth * 70
                spacing: ScreenTools.defaultFontPixelHeight / 2

                Repeater {
                    model: geo.results

                    ColumnLayout {
                        id: resultItem

                        required property var object

                        readonly property var _color: root._colorOf(resultItem.object.vehicleId)
                        readonly property bool _failed: resultItem.object.fenceState === FleetGeoResult.State.Failed
                                                        || resultItem.object.rallyState === FleetGeoResult.State.Failed

                        Layout.fillWidth: true
                        spacing: 0

                        RowLayout {
                            objectName: "fleetGeoResult_" + resultItem.object.vehicleId
                            Layout.fillWidth: true
                            spacing: ScreenTools.defaultFontPixelWidth

                            Rectangle {
                                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 0.6
                                Layout.preferredHeight: ScreenTools.defaultFontPixelHeight
                                radius: width / 2
                                visible: resultItem._color.valid
                                color: resultItem._color.valid ? resultItem._color : "transparent"
                            }

                            QGCLabel {
                                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 12
                                font.bold: true
                                text: qsTr("Vehicle %1").arg(resultItem.object.vehicleId)
                            }

                            QGCLabel {
                                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 10
                                color: resultItem.object.fenceState === FleetGeoResult.State.Failed ? qgcPal.errorText : qgcPal.textPrimary
                                text: root._stateText(resultItem.object.fenceState, qsTr("✓ fence"), qsTr("✕ fence"), qsTr("… fence"), qsTr("– fence"))
                            }

                            QGCLabel {
                                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 16
                                color: resultItem.object.rallyState === FleetGeoResult.State.Failed ? qgcPal.errorText : qgcPal.textPrimary
                                text: resultItem.object.rallyState === FleetGeoResult.State.Done
                                      ? qsTr("✓ rally slot %1").arg(resultItem.object.slot)
                                      : root._stateText(resultItem.object.rallyState, "", qsTr("✕ rally"), qsTr("… rally"), qsTr("– rally"))
                            }

                            QGCLabel {
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                                color: qgcPal.textSecondary
                                text: resultItem.object.detail
                            }

                            QGCButton {
                                objectName: "fleetGeoRetry_" + resultItem.object.vehicleId
                                visible: resultItem._failed
                                text: qsTr("Retry Vehicle %1").arg(resultItem.object.vehicleId)
                                onClicked: {
                                    resultDialog.close()
                                    geo.retry(resultItem.object.vehicleId)
                                }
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
                wrapMode: Text.WordWrap
                font.bold: true
                text: qsTr("Fleet fence and rally")
            }

            QGCLabel {
                Layout.topMargin: ScreenTools.defaultFontPixelHeight / 2
                font.bold: true
                text: qsTr("Fence")
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("The fence of this plan (%1 polygons, %2 circles) goes to every drone that is not armed.")
                      .arg(root._fence.polygons.count).arg(root._fence.circles.count)
            }

            QGCLabel {
                objectName: "fleetGeoNoFenceText"
                Layout.fillWidth: true
                visible: root._fence.polygons.count + root._fence.circles.count === 0
                wrapMode: Text.WordWrap
                color: qgcPal.warningText
                text: qsTr("No fence in this plan: the fences of the drones are left unchanged.")
            }

            QGCCheckBox {
                id: enableFenceCheck
                objectName: "fleetGeoEnableFence"
                Layout.fillWidth: true
                checked: true
                text: qsTr("Enable the fence on every drone (FENCE_ENABLE = 1)")
            }

            QGCLabel {
                Layout.topMargin: ScreenTools.defaultFontPixelHeight / 2
                font.bold: true
                text: qsTr("Rally points, one per drone")
            }

            QGCLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: root._hasCentre ? qgcPal.textPrimary : qgcPal.warningText
                text: root._hasCentre
                      ? qsTr("Centre") + ": " + root._coordinateText(root._centre)
                      : qsTr("Centre") + ": " + qsTr("place one rally point in the plan")
            }

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: root._margin
                rowSpacing: ScreenTools.defaultFontPixelHeight / 4

                QGCLabel {
                    text: qsTr("Spacing (m)")
                }

                QGCTextField {
                    objectName: "fleetGeoSpacing"
                    Layout.fillWidth: true
                    numericValuesOnly: true
                    text: String(BeSwarmFleetSettings.rallySpacingM)
                    onEditingFinished: {
                        const value = Number(text)
                        if (!isNaN(value) && value >= 1) {
                            BeSwarmFleetSettings.rallySpacingM = value
                        }
                        text = String(BeSwarmFleetSettings.rallySpacingM)
                    }
                }

                QGCLabel {
                    text: qsTr("Layout")
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: root._margin

                    QGCButton {
                        objectName: "fleetGeoLayoutLine"
                        Layout.fillWidth: true
                        checkable: true
                        autoExclusive: true
                        checked: BeSwarmFleetSettings.rallyLayout !== "grid"
                        text: qsTr("Line")
                        onClicked: BeSwarmFleetSettings.rallyLayout = "line"
                    }

                    QGCButton {
                        objectName: "fleetGeoLayoutGrid"
                        Layout.fillWidth: true
                        checkable: true
                        autoExclusive: true
                        checked: BeSwarmFleetSettings.rallyLayout === "grid"
                        text: qsTr("Grid")
                        onClicked: BeSwarmFleetSettings.rallyLayout = "grid"
                    }
                }

                QGCLabel {
                    text: qsTr("Direction (°)")
                }

                QGCTextField {
                    objectName: "fleetGeoDirection"
                    Layout.fillWidth: true
                    numericValuesOnly: true
                    text: String(BeSwarmFleetSettings.rallyDirectionDeg)
                    onEditingFinished: {
                        const value = Number(text)
                        if (!isNaN(value)) {
                            BeSwarmFleetSettings.rallyDirectionDeg = value
                        }
                        text = String(BeSwarmFleetSettings.rallyDirectionDeg)
                    }
                }

                QGCLabel {
                    text: qsTr("Altitude (m)")
                }

                QGCTextField {
                    objectName: "fleetGeoAltitude"
                    Layout.fillWidth: true
                    numericValuesOnly: true
                    text: String(BeSwarmFleetSettings.rallyAltitudeM)
                    onEditingFinished: {
                        const value = Number(text)
                        if (!isNaN(value)) {
                            BeSwarmFleetSettings.rallyAltitudeM = value
                        }
                        text = String(BeSwarmFleetSettings.rallyAltitudeM)
                    }
                }

                QGCLabel {
                    text: qsTr("Order")
                }

                QGCLabel {
                    text: qsTr("by MAV_SYSID")
                }
            }

            Repeater {
                model: root._vehicleIds

                RowLayout {
                    id: slotRow

                    required property int modelData
                    required property int index

                    readonly property var _color: root._colorOf(slotRow.modelData)

                    Layout.fillWidth: true
                    spacing: root._margin

                    Rectangle {
                        Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 0.6
                        Layout.preferredHeight: ScreenTools.defaultFontPixelHeight
                        radius: width / 2
                        visible: slotRow._color.valid
                        color: slotRow._color.valid ? slotRow._color : "transparent"
                    }

                    QGCLabel {
                        Layout.fillWidth: true
                        text: qsTr("Vehicle %1").arg(slotRow.modelData)
                    }

                    QGCLabel {
                        color: qgcPal.textSecondary
                        text: qsTr("slot %1").arg(slotRow.index + 1)
                    }
                }
            }

            QGCLabel {
                objectName: "fleetGeoArmedText"
                Layout.fillWidth: true
                visible: root._armedCount > 0
                wrapMode: Text.WordWrap
                color: qgcPal.warningText
                text: qsTr("%1 armed drones will be skipped: land them first.").arg(root._armedCount)
            }

            QGCButton {
                objectName: "fleetGeoSendButton"
                Layout.fillWidth: true
                Layout.topMargin: ScreenTools.defaultFontPixelHeight / 2
                enabled: root._hasCentre && !geo.busy && root._vehicleIds.length > 0
                text: qsTr("Send fence and rally to %1 drones").arg(root._vehicleIds.length)
                onClicked: geo.sendToFleet(root.planMasterController, enableFenceCheck.checked)
            }
        }
    }
}
