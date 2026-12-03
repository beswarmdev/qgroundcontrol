import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

import QGroundControl
import QGroundControl.Controls

/// Window of its own with what the operator did to the fleet, one row per action, the newest at the bottom.
/// Opened with mainWindow.showOperatorLog().
Window {
    id: root
    objectName: "fleetOperatorLogWindow"

    /// The main window, to center this one over it when the saved position is not on any screen
    property var hostWindow

    readonly property string _geometryKey: "FleetOperatorLogWindowGeometry"
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property real _timeColumnWidth: ScreenTools.defaultFontPixelWidth * 10
    readonly property real _actionColumnWidth: ScreenTools.defaultFontPixelWidth * 34
    readonly property real _dronesColumnWidth: ScreenTools.defaultFontPixelWidth * 18

    function showLog() {
        if (!visible) {
            _restoreGeometry()
        }
        show()
        raise()
        requestActivate()
        Qt.callLater(() => logList.positionViewAtEnd())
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

    visible: false
    title: qsTr("Operator log - %1").arg(QGroundControl.appName)
    color: qgcPal.window
    width: ScreenTools.defaultFontPixelWidth * 100
    height: ScreenTools.defaultFontPixelHeight * 24
    minimumWidth: ScreenTools.defaultFontPixelWidth * 60
    minimumHeight: ScreenTools.defaultFontPixelHeight * 12

    onClosing: _saveGeometry()
    onVisibleChanged: {
        if (!visible) {
            _saveGeometry()
        }
    }

    QGCPalette { id: qgcPal }

    Connections {
        target: FleetOperatorLog

        function onCountChanged() {
            Qt.callLater(() => logList.positionViewAtEnd())
        }
    }

    QGCFileDialog {
        id: exportDialog
        folder: QGroundControl.settingsManager.appSettings.savePath.rawValue
        nameFilters: [ qsTr("CSV files (*.csv)"), qsTr("All Files (*)") ]
        defaultSuffix: "csv"
        title: qsTr("Export the operator log")

        onAcceptedForSave: (file) => {
            close()
            const error = FleetOperatorLog.exportCsv(file)
            if (error !== "") {
                QGroundControl.showMessageDialog(mainWindow, qsTr("Export CSV"), error)
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root._margin
        spacing: root._margin

        RowLayout {
            Layout.fillWidth: true
            spacing: root._margin

            QGCLabel {
                Layout.preferredWidth: root._timeColumnWidth
                color: qgcPal.textSecondary
                text: qsTr("Time")
            }

            QGCLabel {
                Layout.preferredWidth: root._actionColumnWidth
                color: qgcPal.textSecondary
                text: qsTr("Action")
            }

            QGCLabel {
                Layout.preferredWidth: root._dronesColumnWidth
                color: qgcPal.textSecondary
                text: qsTr("Drones")
            }

            QGCLabel {
                Layout.fillWidth: true
                color: qgcPal.textSecondary
                text: qsTr("Result")
            }

            QGCButton {
                objectName: "fleetOperatorLogExportButton"
                text: qsTr("Export CSV…")
                onClicked: exportDialog.openForSave()
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0

            QGCListView {
                id: logList
                objectName: "fleetOperatorLogList"
                anchors.fill: parent
                clip: true
                spacing: root._margin / 2
                model: FleetOperatorLog

                delegate: RowLayout {
                    id: logRow

                    required property string time
                    required property string action
                    required property string vehicles
                    required property string result

                    width: ListView.view ? ListView.view.width : 0
                    spacing: root._margin

                    QGCLabel {
                        Layout.preferredWidth: root._timeColumnWidth
                        Layout.alignment: Qt.AlignTop
                        color: qgcPal.textSecondary
                        text: logRow.time
                    }

                    QGCLabel {
                        Layout.preferredWidth: root._actionColumnWidth
                        Layout.alignment: Qt.AlignTop
                        font.bold: true
                        wrapMode: Text.WordWrap
                        text: logRow.action
                    }

                    QGCLabel {
                        Layout.preferredWidth: root._dronesColumnWidth
                        Layout.alignment: Qt.AlignTop
                        wrapMode: Text.WordWrap
                        text: logRow.vehicles
                    }

                    QGCLabel {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        wrapMode: Text.WordWrap
                        text: logRow.result
                    }
                }
            }

            QGCLabel {
                anchors.centerIn: parent
                visible: FleetOperatorLog.count === 0
                color: qgcPal.textSecondary
                text: qsTr("Nothing done since the program started")
            }
        }

        QGCLabel {
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            color: qgcPal.textSecondary
            text: qsTr("Written as it happens to %1").arg(FleetOperatorLog.filePath)
        }
    }
}
