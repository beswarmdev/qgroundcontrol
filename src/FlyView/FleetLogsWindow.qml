import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

import QGroundControl
import QGroundControl.Controls

/// Window of its own that downloads the latest flight of every vehicle: the autopilot log over MAVLink (or from the
/// SBC) and the SBC files over HTTP, plus a copy of the ground station telemetry log. Opened with
/// mainWindow.showFleetLogs().
Window {
    id: root
    objectName: "fleetLogsWindow"

    /// The main window, to center this one over it when the saved position is not on any screen
    property var hostWindow

    readonly property string _geometryKey: "FleetLogsWindowGeometry"
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property real _droneColumnWidth: Math.max(ScreenTools.defaultFontPixelWidth * 10, Math.ceil(droneNameMetrics.advanceWidth) + 1 + _margin)

    function showLogs() {
        if (!visible) {
            _restoreGeometry()
        }
        show()
        raise()
        requestActivate()
    }

    function _restoreGeometry() {
        const parts = QGroundControl.loadGlobalSetting(_geometryKey, "").split(",").map(Number)
        const valid = parts.length === 4 && parts.every(value => !isNaN(value))
        const onScreen = valid && Qt.application.screens.some(screen =>
            parts[0] >= screen.virtualX && parts[0] < screen.virtualX + screen.width &&
            parts[1] >= screen.virtualY && parts[1] < screen.virtualY + screen.height)
        if (onScreen) {
            x = parts[0]
            y = parts[1]
            width = Math.max(parts[2], minimumWidth)
            height = Math.max(parts[3], minimumHeight)
        } else if (hostWindow) {
            x = hostWindow.x + Math.max(0, (hostWindow.width - width) / 2)
            y = hostWindow.y + Math.max(0, (hostWindow.height - height) / 2)
        }
    }

    function _saveGeometry() {
        QGroundControl.saveGlobalSetting(_geometryKey, [Math.round(x), Math.round(y), Math.round(width), Math.round(height)].join(","))
    }

    function _stateColor(state) {
        switch (state) {
        case FleetLogVehicle.State.Done:
            return qgcPal.successText
        case FleetLogVehicle.State.Failed:
            return qgcPal.errorText
        case FleetLogVehicle.State.Skipped:
            return qgcPal.textSecondary
        }
        return qgcPal.textPrimary
    }

    function _stateText(state) {
        switch (state) {
        case FleetLogVehicle.State.Listing:
            return qsTr("Listing…")
        case FleetLogVehicle.State.Downloading:
            return qsTr("Downloading…")
        case FleetLogVehicle.State.Done:
            return "✓"
        case FleetLogVehicle.State.Failed:
            return "✕"
        case FleetLogVehicle.State.Skipped:
            return "—"
        }
        return qsTr("Waiting")
    }

    function _isWorking(state) {
        return state === FleetLogVehicle.State.Listing || state === FleetLogVehicle.State.Downloading
    }

    visible: false
    title: qsTr("Fleet logs - %1").arg(QGroundControl.appName)
    color: qgcPal.window
    width: ScreenTools.defaultFontPixelWidth * 110
    height: ScreenTools.defaultFontPixelHeight * 24
    minimumWidth: ScreenTools.defaultFontPixelWidth * 70
    minimumHeight: ScreenTools.defaultFontPixelHeight * 14

    onClosing: _saveGeometry()
    onVisibleChanged: {
        if (!visible) {
            _saveGeometry()
        }
    }

    QGCPalette { id: qgcPal }

    TextMetrics {
        id: droneNameMetrics
        font.family: ScreenTools.normalFontFamily
        font.pointSize: ScreenTools.defaultFontPointSize
        font.bold: true
        text: qsTr("Vehicle %1").arg(255)
    }

    FleetLogDownloader { id: downloader }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root._margin
        spacing: root._margin

        RowLayout {
            Layout.fillWidth: true
            spacing: root._margin

            QGCButton {
                objectName: "fleetLogsDownloadButton"
                enabled: !downloader.busy
                text: qsTr("Download the latest flight from every drone")
                onClicked: downloader.downloadLatestFlight()
            }

            QGCButton {
                objectName: "fleetLogsCancelButton"
                visible: downloader.busy
                text: qsTr("Cancel")
                onClicked: downloader.cancel()
            }

            Item {
                Layout.fillWidth: true
            }

            QGCButton {
                objectName: "fleetLogsOpenFolderButton"
                visible: downloader.folder !== ""
                text: qsTr("Open folder")
                onClicked: Qt.openUrlExternally("file:///" + downloader.folder)
            }
        }

        // The margins and the drone column of the rows, so each title sits over its column
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: root._margin * 1.5
            Layout.rightMargin: root._margin
            spacing: root._margin

            QGCLabel {
                objectName: "fleetLogsDroneTitle"
                Layout.preferredWidth: root._droneColumnWidth - root._margin
                color: qgcPal.textSecondary
                text: qsTr("Drone")
            }

            QGCLabel {
                objectName: "fleetLogsAutopilotTitle"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                color: qgcPal.textSecondary
                text: qsTr("Autopilot log")
            }

            QGCLabel {
                objectName: "fleetLogsSbcTitle"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                color: qgcPal.textSecondary
                text: qsTr("SBC logs")
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0

            QGCListView {
                objectName: "fleetLogsList"
                anchors.fill: parent
                clip: true
                spacing: root._margin / 2
                model: downloader.vehicles

                delegate: Rectangle {
                    id: logRow
                    objectName: "fleetLogsRow_" + logRow.object.vehicleId

                    required property var object

                    readonly property var _color: BeSwarmFleetSettings.vehicleColor(logRow.object.vehicleId)

                    width: ListView.view ? ListView.view.width : 0
                    height: rowLayout.implicitHeight + root._margin
                    radius: root._margin / 2
                    color: qgcPal.windowCard

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: ScreenTools.defaultFontPixelWidth * 0.6
                        radius: Math.min(logRow.radius, width / 2)
                        visible: logRow._color.valid
                        color: logRow._color.valid ? logRow._color : "transparent"
                    }

                    RowLayout {
                        id: rowLayout
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: root._margin * 1.5
                        anchors.rightMargin: root._margin
                        spacing: root._margin

                        QGCLabel {
                            objectName: "fleetLogsDrone_" + logRow.object.vehicleId
                            Layout.preferredWidth: root._droneColumnWidth - root._margin
                            Layout.alignment: Qt.AlignTop
                            font.bold: true
                            text: qsTr("Vehicle %1").arg(logRow.object.vehicleId)
                        }

                        ColumnLayout {
                            objectName: "fleetLogsAutopilot_" + logRow.object.vehicleId
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.alignment: Qt.AlignTop
                            spacing: 0

                            QGCLabel {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: root._stateColor(logRow.object.autopilotState)
                                text: logRow.object.autopilotText
                            }

                            QGCLabel {
                                font.pointSize: ScreenTools.smallFontPointSize
                                color: root._stateColor(logRow.object.autopilotState)
                                text: root._stateText(logRow.object.autopilotState)
                            }

                            ProgressBar {
                                Layout.fillWidth: true
                                visible: root._isWorking(logRow.object.autopilotState)
                                value: logRow.object.autopilotProgress
                            }
                        }

                        ColumnLayout {
                            objectName: "fleetLogsSbc_" + logRow.object.vehicleId
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.alignment: Qt.AlignTop
                            spacing: 0

                            QGCLabel {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                color: root._stateColor(logRow.object.sbcState)
                                text: logRow.object.sbcText
                            }

                            QGCLabel {
                                font.pointSize: ScreenTools.smallFontPointSize
                                color: root._stateColor(logRow.object.sbcState)
                                text: root._stateText(logRow.object.sbcState)
                            }

                            ProgressBar {
                                Layout.fillWidth: true
                                visible: root._isWorking(logRow.object.sbcState)
                                value: logRow.object.sbcProgress
                            }
                        }
                    }
                }
            }

            QGCLabel {
                anchors.centerIn: parent
                visible: downloader.vehicles.count === 0
                color: qgcPal.textSecondary
                text: qsTr("Nothing downloaded yet")
            }
        }

        RowLayout {
            objectName: "fleetLogsTlogRow"
            Layout.fillWidth: true
            spacing: root._margin

            QGCLabel {
                text: qsTr("Ground station telemetry (all drones)")
            }

            QGCLabel {
                Layout.fillWidth: true
                elide: Text.ElideRight
                color: downloader.tlogDone ? qgcPal.successText : qgcPal.textSecondary
                text: downloader.tlogText
            }

            QGCLabel {
                visible: downloader.tlogDone
                font.bold: true
                color: qgcPal.successText
                text: "✓"
            }
        }

        QGCLabel {
            Layout.fillWidth: true
            visible: downloader.folder !== ""
            elide: Text.ElideMiddle
            color: qgcPal.textSecondary
            text: qsTr("Saved to %1").arg(downloader.folder)
        }
    }
}
