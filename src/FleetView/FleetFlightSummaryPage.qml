pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Summary of a saved fleet flight: totals, a table per vehicle with the events, or a timeline of the flight
Item {
    id: root
    objectName: "fleetView_flightSummaryPage"

    readonly property var _savedFlights: FleetFlightRecorder.savedFlights
    readonly property var _flightChoices: _savedFlights.map(fileName => ({ fileName: fileName, text: _flightTitle(fileName) }))
    readonly property string _fileName: flightCombo.currentIndex >= 0 && flightCombo.currentIndex < _savedFlights.length
                                        ? _savedFlights[flightCombo.currentIndex]
                                        : ""
    readonly property var _flight: _fileName !== "" ? FleetFlightRecorder.loadFlight(_fileName) : ({})
    readonly property bool _hasFlight: _flight.vehicles !== undefined
    readonly property var _totals: _flight.totals ? _flight.totals : ({})
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property string _unknown: "—"
    property bool _timelineTab: false

    /// "fleet-flight-20261201-143102.json" as "2026-12-01 14:31:02"
    function _flightTitle(fileName) {
        const match = /(\d{4})(\d{2})(\d{2})-(\d{2})(\d{2})(\d{2})/.exec(fileName)
        return match ? match[1] + "-" + match[2] + "-" + match[3] + " " + match[4] + ":" + match[5] + ":" + match[6] : fileName
    }

    function _known(value) {
        return value !== undefined && value !== null && !(typeof value === "number" && isNaN(value))
    }

    function _number(value, decimals, partial) {
        if (!_known(value)) {
            return _unknown
        }
        return Number(value).toFixed(decimals) + (partial ? "+" : "")
    }

    function _duration(seconds, partial) {
        if (!_known(seconds)) {
            return _unknown
        }
        const whole = Math.round(seconds)
        return qsTr("%1 min %2 s").arg(Math.floor(whole / 60)).arg(whole % 60) + (partial ? "+" : "")
    }

    function _closestText(closest) {
        if (!closest || !_known(closest.distance)) {
            return _unknown
        }
        return qsTr("%1 m · Vehicle %2 and Vehicle %3 at %4").arg(Number(closest.distance).toFixed(1))
                                                               .arg(closest.vehicleA).arg(closest.vehicleB).arg(closest.time)
    }

    function _batteryText(vehicle) {
        const start = _known(vehicle.batteryStartPct) ? qsTr("%1%").arg(Math.round(vehicle.batteryStartPct)) : _unknown
        let end = _known(vehicle.batteryEndPct) ? qsTr("%1%").arg(Math.round(vehicle.batteryEndPct)) : _unknown
        if (vehicle.lost) {
            end = "?"
        }
        return start + " → " + end
    }

    function _waypointsText(vehicle) {
        if (!_known(vehicle.waypointsTotal) || vehicle.waypointsTotal === 0) {
            return _unknown
        }
        return qsTr("%1/%2").arg(_number(vehicle.waypointsReached, 0, vehicle.lost)).arg(vehicle.waypointsTotal)
    }

    function _vehicleClosestText(vehicle) {
        return _known(vehicle.closestM) ? qsTr("%1 m (Vehicle %2)").arg(Number(vehicle.closestM).toFixed(1)).arg(vehicle.closestId) : _unknown
    }

    function _cellText(vehicle, key) {
        switch (key) {
        case "flightTime":
            return _duration(vehicle.flightTimeSec, vehicle.lost)
        case "maxAlt":
            return _number(vehicle.maxAltM, 1, vehicle.lost)
        case "maxHome":
            return _number(vehicle.maxHomeDistM, 0, vehicle.lost)
        case "flown":
            return _number(vehicle.distanceM, 0, vehicle.lost)
        case "battery":
            return _batteryText(vehicle)
        case "minVoltage":
            return _number(vehicle.minVoltage, 1, false)
        case "waypoints":
            return _waypointsText(vehicle)
        case "ended":
            return _known(vehicle.ended) && vehicle.ended !== "" ? vehicle.ended : _unknown
        case "closest":
            return _vehicleClosestText(vehicle)
        case "warnings":
            return _number(vehicle.warnings, 0, vehicle.lost)
        case "linkLoss":
            return _number(vehicle.linkLossPct, 0, false)
        }
        return ""
    }

    function _eventColor(level) {
        switch (level) {
        case "error":
            return qgcPal.colorRed
        case "warning":
            return qgcPal.colorOrange
        }
        return qgcPal.textPrimary
    }

    QGCPalette { id: qgcPal }

    QGCFileDialog {
        id: exportDialog
        folder: QGroundControl.settingsManager.appSettings.savePath.rawValue
        nameFilters: [ qsTr("CSV files (*.csv)"), qsTr("All Files (*)") ]
        defaultSuffix: "csv"
        title: qsTr("Export the fleet flight")

        onAcceptedForSave: (file) => {
            close()
            if (!FleetFlightRecorder.exportCsv(root._fileName, file)) {
                QGroundControl.showMessageDialog(mainWindow, qsTr("Export CSV"), qsTr("Could not write %1").arg(file))
            }
        }
    }

    component SummaryTable: ColumnLayout {
        id: summaryTable

        /// The page, whose flight and cell texts the table shows
        property var page: null
        property var columns: []
        property string rowNamePrefix: ""

        readonly property real _charWidth: ScreenTools.defaultFontPixelWidth
        readonly property var _vehicles: summaryTable.page && summaryTable.page._flight.vehicles ? summaryTable.page._flight.vehicles : []
        // Every column as wide as its title and its widest cell, so neither is cut
        readonly property var _columnWidths: summaryTable.columns.map(column => summaryTable._columnWidth(column))

        function _columnWidth(column) {
            // Read so that the bindings which measure follow the fonts, which advanceWidth() does not tell them about
            summaryMetrics.font
            summaryBoldMetrics.font
            let widest = summaryMetrics.advanceWidth(column.title)
            for (const vehicle of summaryTable._vehicles) {
                // The name is bold and starts after the color stripe
                widest = Math.max(widest, column.key === "vehicle"
                                  ? summaryBoldMetrics.advanceWidth(qsTr("Vehicle %1").arg(vehicle.vehicleId)) + summaryTable._charWidth
                                  : summaryMetrics.advanceWidth(summaryTable.page._cellText(vehicle, column.key)))
            }
            return Math.max(column.chars * summaryTable._charWidth, Math.ceil(widest) + 1)
        }

        spacing: 0

        QGCPalette { id: tablePal }

        FontMetrics {
            id: summaryMetrics
            font.family: ScreenTools.normalFontFamily
            font.pointSize: ScreenTools.defaultFontPointSize
        }

        FontMetrics {
            id: summaryBoldMetrics
            font.family: ScreenTools.normalFontFamily
            font.pointSize: ScreenTools.defaultFontPointSize
            font.bold: true
        }

        RowLayout {
            spacing: summaryTable._charWidth

            Repeater {
                model: summaryTable.columns

                QGCLabel {
                    required property var modelData
                    required property int index

                    Layout.preferredWidth: summaryTable._columnWidths[index]
                    elide: Text.ElideRight
                    color: tablePal.textSecondary
                    text: modelData.title
                }
            }
        }

        Repeater {
            model: summaryTable._vehicles

            Rectangle {
                id: summaryRow
                objectName: summaryTable.rowNamePrefix + summaryRow.modelData.vehicleId

                required property var modelData
                required property int index

                readonly property var _color: BeSwarmFleetSettings.vehicleColor(summaryRow.modelData.vehicleId)

                implicitWidth: rowCells.implicitWidth + summaryTable._charWidth
                implicitHeight: rowCells.implicitHeight + ScreenTools.defaultFontPixelHeight / 3
                color: summaryRow.index % 2 === 0 ? tablePal.windowCard : "transparent"

                Rectangle {
                    width: summaryTable._charWidth * 0.6
                    height: parent.height
                    visible: summaryRow._color.valid
                    color: summaryRow._color.valid ? summaryRow._color : "transparent"
                }

                RowLayout {
                    id: rowCells
                    x: summaryTable._charWidth
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: summaryTable._charWidth

                    Repeater {
                        model: summaryTable.columns

                        QGCLabel {
                            id: summaryCell

                            required property var modelData
                            required property int index

                            Layout.preferredWidth: summaryTable._columnWidths[summaryCell.index] - (summaryCell.modelData.key === "vehicle" ? summaryTable._charWidth : 0)
                            elide: Text.ElideRight
                            font.bold: summaryCell.modelData.key === "vehicle"
                            color: summaryRow.modelData.lost && summaryCell.modelData.key === "ended" ? tablePal.colorOrange : tablePal.textPrimary
                            text: summaryCell.modelData.key === "vehicle"
                                  ? qsTr("Vehicle %1").arg(summaryRow.modelData.vehicleId)
                                  : summaryTable.page._cellText(summaryRow.modelData, summaryCell.modelData.key)
                        }
                    }
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: root._margin

        RowLayout {
            Layout.fillWidth: true
            spacing: root._margin * 2

            QGCLabel {
                font.pointSize: ScreenTools.largeFontPointSize
                font.bold: true
                text: qsTr("Flight summary")
            }

            QGCComboBox {
                id: flightCombo
                objectName: "fleetSummary_flightCombo"
                sizeToContents: true
                visible: root._savedFlights.length > 0
                textRole: "text"
                model: root._flightChoices
            }

            Item {
                Layout.fillWidth: true
            }

            QGCButton {
                objectName: "fleetSummary_openLogs"
                text: qsTr("Open fleet logs")
                onClicked: mainWindow.showFleetLogs()
            }

            QGCButton {
                objectName: "fleetSummary_exportCsv"
                enabled: root._hasFlight
                text: qsTr("Export CSV")
                onClicked: exportDialog.openForSave()
            }
        }

        QGCLabel {
            objectName: "fleetSummary_empty"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root._hasFlight
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            color: qgcPal.textSecondary
            text: qsTr("No fleet flight recorded yet")
        }

        QGCLabel {
            Layout.fillWidth: true
            visible: root._hasFlight && root._flight.incomplete === true
            wrapMode: Text.WordWrap
            color: qgcPal.warningText
            text: qsTr("Incomplete: the application closed during this flight.")
        }

        Flow {
            Layout.fillWidth: true
            visible: root._hasFlight
            spacing: root._margin * 3

            Repeater {
                model: [
                    { key: "duration", title: qsTr("Duration"), value: root._duration(root._flight.durationSec, false) },
                    { key: "vehicles", title: qsTr("Vehicles"),
                      value: qsTr("%1 flew · %2 landed · %3 lost").arg(root._number(root._totals.flew, 0, false))
                                                                   .arg(root._number(root._totals.landed, 0, false))
                                                                   .arg(root._number(root._totals.lost, 0, false)) },
                    { key: "closest", title: qsTr("Closest approach"), value: root._closestText(root._totals.closest) },
                    { key: "proximity", title: qsTr("Proximity alerts"), value: root._number(root._totals.proximityAlerts, 0, false) },
                    { key: "operator", title: qsTr("Operator commands"), value: root._number(root._totals.operatorCommands, 0, false) }
                ]

                Column {
                    id: total

                    required property var modelData

                    QGCLabel {
                        font.pointSize: ScreenTools.smallFontPointSize
                        color: qgcPal.textSecondary
                        text: total.modelData.title
                    }

                    QGCLabel {
                        objectName: "fleetSummary_total_" + total.modelData.key
                        font.bold: true
                        text: total.modelData.value
                    }
                }
            }
        }

        RowLayout {
            visible: root._hasFlight
            spacing: root._margin

            QGCButton {
                objectName: "fleetSummary_tabTable"
                checkable: true
                autoExclusive: true
                checked: !root._timelineTab
                text: qsTr("Table")
                onClicked: root._timelineTab = false
            }

            QGCButton {
                objectName: "fleetSummary_tabTimeline"
                checkable: true
                autoExclusive: true
                checked: root._timelineTab
                text: qsTr("Timeline")
                onClicked: root._timelineTab = true
            }
        }

        QGCFlickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root._hasFlight
            contentWidth: Math.max(width, tabColumn.implicitWidth)
            contentHeight: tabColumn.implicitHeight
            clip: true

            ColumnLayout {
                id: tabColumn
                width: Math.max(parent.width, implicitWidth)
                spacing: root._margin

                SummaryTable {
                    objectName: "fleetSummary_table"
                    page: root
                    visible: !root._timelineTab
                    rowNamePrefix: "fleetSummary_row_"
                    columns: [
                        { key: "vehicle", title: qsTr("Vehicle"), chars: 11 },
                        { key: "flightTime", title: qsTr("Flight time"), chars: 12 },
                        { key: "maxAlt", title: qsTr("Max alt (m)"), chars: 11 },
                        { key: "maxHome", title: qsTr("Max from home (m)"), chars: 17 },
                        { key: "flown", title: qsTr("Flown (m)"), chars: 10 },
                        { key: "battery", title: qsTr("Battery"), chars: 12 },
                        { key: "minVoltage", title: qsTr("Min voltage (V)"), chars: 15 },
                        { key: "waypoints", title: qsTr("Waypoints"), chars: 10 },
                        { key: "ended", title: qsTr("Ended"), chars: 22 },
                        { key: "closest", title: qsTr("Closest"), chars: 17 },
                        { key: "warnings", title: qsTr("Warnings"), chars: 9 },
                        { key: "linkLoss", title: qsTr("Link loss (%)"), chars: 13 }
                    ]
                }

                QGCLabel {
                    visible: !root._timelineTab
                    Layout.topMargin: root._margin
                    font.bold: true
                    text: qsTr("Events")
                }

                ColumnLayout {
                    objectName: "fleetSummary_events"
                    visible: !root._timelineTab
                    spacing: ScreenTools.defaultFontPixelHeight / 4

                    Repeater {
                        model: root._flight.events ? root._flight.events : []

                        RowLayout {
                            id: eventRow

                            required property var modelData

                            spacing: root._margin * 2

                            QGCLabel {
                                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 9
                                color: qgcPal.textSecondary
                                text: eventRow.modelData.time
                            }

                            QGCLabel {
                                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 11
                                text: eventRow.modelData.vehicleId === 0 ? qsTr("Operator") : qsTr("Vehicle %1").arg(eventRow.modelData.vehicleId)
                            }

                            QGCLabel {
                                color: root._eventColor(eventRow.modelData.level)
                                text: eventRow.modelData.text
                            }
                        }
                    }
                }

                FleetSummaryTimeline {
                    Layout.fillWidth: true
                    visible: root._timelineTab
                    flight: root._flight
                }

                SummaryTable {
                    objectName: "fleetSummary_timelineTable"
                    page: root
                    visible: root._timelineTab
                    rowNamePrefix: "fleetSummary_timelineRow_"
                    columns: [
                        { key: "vehicle", title: qsTr("Vehicle"), chars: 11 },
                        { key: "flightTime", title: qsTr("Flight time"), chars: 12 },
                        { key: "battery", title: qsTr("Battery"), chars: 12 },
                        { key: "closest", title: qsTr("Closest"), chars: 17 },
                        { key: "ended", title: qsTr("Ended"), chars: 22 }
                    ]
                }
            }
        }
    }
}
