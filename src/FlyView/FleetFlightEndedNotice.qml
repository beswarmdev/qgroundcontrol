import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Notice that a fleet flight ended, with its totals and a button that opens its summary. It goes away when closed,
/// when the summary opens or after a minute.
Rectangle {
    id: root
    objectName: "fleetFlightEndedNotice"

    /// True from the end of a flight until the notice goes away; the owner decides where it shows
    readonly property bool active: _active

    readonly property int hideAfterMs: 60000

    property bool _active: false
    property bool _saved: true
    property string _totalsText: ""

    /// fileName and totals as FleetFlightRecorder.flightEnded gives them; an empty fileName: the save failed
    function showFlight(fileName, totals) {
        const flight = FleetFlightRecorder.loadFlight(fileName)
        const seconds = typeof flight.durationSec === "number" ? flight.durationSec : totals.durationSec
        const minutes = typeof seconds === "number" ? String(Math.round(seconds / 60)) : "—"
        _saved = fileName !== ""
        _totalsText = qsTr("%1 min · %2 landed · %3 lost · %4 proximity alerts")
                          .arg(minutes)
                          .arg(totals.landed !== undefined ? totals.landed : 0)
                          .arg(totals.lost !== undefined ? totals.lost : 0)
                          .arg(totals.proximityAlerts !== undefined ? totals.proximityAlerts : 0)
        _active = true
        hideTimer.restart()
    }

    function dismiss() {
        hideTimer.stop()
        _active = false
    }

    implicitWidth: noticeRow.implicitWidth + ScreenTools.defaultFontPixelWidth * 2
    implicitHeight: noticeRow.implicitHeight + ScreenTools.defaultFontPixelHeight / 2
    radius: ScreenTools.defaultFontPixelWidth / 2
    color: qgcPal.windowCard
    border.color: qgcPal.colorBlue
    border.width: 2

    QGCPalette { id: qgcPal }

    Timer {
        id: hideTimer
        interval: root.hideAfterMs
        onTriggered: root._active = false
    }

    RowLayout {
        id: noticeRow
        anchors.centerIn: parent
        spacing: ScreenTools.defaultFontPixelWidth

        QGCLabel {
            font.bold: true
            text: qsTr("Fleet flight ended")
        }

        QGCLabel {
            objectName: "fleetFlightEndedNotice_totals"
            text: root._totalsText
        }

        QGCLabel {
            objectName: "fleetFlightEndedNotice_notSaved"
            visible: !root._saved
            font.bold: true
            color: qgcPal.errorText
            text: qsTr("The summary could not be saved")
        }

        QGCButton {
            objectName: "fleetFlightEndedNotice_open"
            visible: root._saved
            text: qsTr("Open summary")
            onClicked: {
                if (mainWindow.allowViewSwitch()) {
                    root.dismiss()
                    mainWindow.showFleetView("flightSummary")
                }
            }
        }

        QGCColoredImage {
            objectName: "fleetFlightEndedNotice_close"
            Layout.preferredWidth: ScreenTools.defaultFontPixelHeight
            Layout.preferredHeight: Layout.preferredWidth
            source: "/res/XDelete.svg"
            color: qgcPal.textPrimary
            fillMode: Image.PreserveAspectFit
            sourceSize.height: height

            QGCMouseArea {
                anchors.fill: parent
                onClicked: root.dismiss()
            }
        }
    }
}
