pragma ComponentBehavior: Bound

import QtQuick

import QGroundControl
import QGroundControl.Controls

/// Flight telemetry of every connected vehicle, one row each, colored by the MAV_SYSID. Compact: the columns of the
/// fleet panel; otherwise the columns of the Flight status page. Clicking a row makes that vehicle the active one.
Item {
    id: root

    property bool compact: false
    property real fontPointSize: ScreenTools.defaultFontPointSize
    /// objectName of each row: this prefix + the vehicle id
    property string rowNamePrefix: ""
    /// objectName of each cell: this prefix + "<id>_<column key>"; the cells have no name when it is empty
    property string cellNamePrefix: ""

    /// Size of the whole table; the table scrolls when it gets less
    readonly property real contentWidth: tableColumn.width
    readonly property real contentHeight: tableColumn.height
    /// Height of the column titles and the first row: the least that shows one vehicle whole
    readonly property real minimumContentHeight: Math.min(contentHeight, _rowHeight * 2)

    readonly property var _vehicles: QGroundControl.multiVehicleManager.vehicles
    readonly property real _charWidth: ScreenTools.defaultFontPixelWidth * fontPointSize / ScreenTools.defaultFontPointSize
    readonly property real _cellPadding: _charWidth
    readonly property real _rowHeight: ScreenTools.defaultFontPixelHeight * fontPointSize / ScreenTools.defaultFontPointSize * 1.6
    readonly property real _stripeWidth: _charWidth * 0.6
    readonly property var _columns: compact ? [
        { key: "vehicle", title: qsTr("Vehicle"), chars: 10 },
        { key: "mode", title: qsTr("Mode"), chars: 9 },
        { key: "alt", title: qsTr("Alt"), chars: 6 },
        { key: "battery", title: qsTr("Battery"), chars: 7 },
        { key: "nearest", title: qsTr("Nearest"), chars: 9 },
        { key: "link", title: qsTr("Link"), chars: 9 }
    ] : [
        { key: "vehicle", title: qsTr("Vehicle"), chars: 10 },
        { key: "mode", title: qsTr("Mode"), chars: 11 },
        { key: "alt", title: qsTr("Alt (m)"), chars: 7 },
        { key: "speed", title: qsTr("Speed (m/s)"), chars: 11 },
        { key: "battery", title: qsTr("Battery (% · V)"), chars: 15 },
        { key: "timeLeft", title: qsTr("Time left"), chars: 9 },
        { key: "gps", title: qsTr("GPS (sats · HDOP)"), chars: 17 },
        { key: "waypoint", title: qsTr("Waypoint"), chars: 9 },
        { key: "linkLoss", title: qsTr("Link loss (%)"), chars: 13 },
        { key: "home", title: qsTr("Home (m)"), chars: 9 },
        { key: "nearest", title: qsTr("Nearest"), chars: 17 }
    ]
    readonly property string _unknown: "—"
    // Room for the longest name, of MAV_SYSID 255, and for the nearest vehicle of every row, so neither is cut
    readonly property real _vehicleTextWidth: _boldTextWidth(qsTr("Vehicle %1").arg(255))
    readonly property real _nearestTextWidth: _widestNearestText()
    // Clock for the "lost N s" of the vehicles without a link
    property real _nowMs: Date.now()
    // Read by _vehicleColor() so that bindings follow the colors, which are not properties
    property int _colorsRevision: 0

    function _columnWidth(column) {
        let width = column.chars * _charWidth
        switch (column.key) {
        case "vehicle":
            width = Math.max(width, _stripeWidth + _vehicleTextWidth)
            break
        case "nearest":
            width = Math.max(width, _nearestTextWidth)
            break
        }
        return Math.ceil(width) + _cellPadding
    }

    /// Widest nearest vehicle of the rows, and never less than one under a kilometre away, which keeps the column
    /// still while the vehicles move
    function _widestNearestText() {
        let widest = _boldTextWidth(_nearestFormat("888.8", 255))
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            if (vehicle) {
                widest = Math.max(widest, _boldTextWidth(_nearestText(vehicle)))
            }
        }
        return widest
    }

    function _boldTextWidth(text) {
        // Read so that the bindings which measure follow the font, which advanceWidth() does not tell them about
        boldMetrics.font
        return boldMetrics.advanceWidth(text)
    }

    function _vehicleColor(vehicle) {
        _colorsRevision
        return vehicle ? BeSwarmFleetSettings.vehicleColor(vehicle.id) : null
    }

    function _number(value, decimals) {
        return value === undefined || value === null || isNaN(value) ? _unknown : Number(value).toFixed(decimals)
    }

    function _battery(vehicle) {
        return vehicle.batteries.count > 0 ? vehicle.batteries.get(0) : null
    }

    function _batteryLow(vehicle) {
        const battery = _battery(vehicle)
        const percent = battery ? battery.percentRemaining.rawValue : NaN
        return !isNaN(percent) && percent < BeSwarmFleetSettings.batteryWarnPct
    }

    function _timeText(seconds) {
        if (isNaN(seconds) || seconds <= 0) {
            return _unknown
        }
        const whole = Math.round(seconds)
        const secondsPart = whole % 60
        return Math.floor(whole / 60) + ":" + (secondsPart < 10 ? "0" : "") + secondsPart
    }

    function _nearest(vehicle) {
        return FleetProximityMonitor.nearest[String(vehicle.id)]
    }

    function _nearestText(vehicle) {
        const nearest = _nearest(vehicle)
        if (!nearest) {
            return _unknown
        }
        return _nearestFormat(Number(nearest.distance).toFixed(1), nearest.vehicleId)
    }

    function _nearestFormat(distance, vehicleId) {
        return compact ? qsTr("%1 m · %2").arg(distance).arg(vehicleId)
                       : qsTr("%1 m · Vehicle %2").arg(distance).arg(vehicleId)
    }

    function _cellText(vehicle, key, lostSeconds) {
        if (!vehicle) {
            return ""
        }
        const battery = _battery(vehicle)
        switch (key) {
        case "mode":
            return vehicle.flightMode
        case "alt":
            return _number(vehicle.altitudeRelative.rawValue, 1)
        case "speed":
            return _number(vehicle.groundSpeed.rawValue, 1)
        case "battery": {
            const percent = battery ? battery.percentRemaining.rawValue : NaN
            const voltage = battery ? battery.voltage.rawValue : NaN
            const percentText = isNaN(percent) ? _unknown : qsTr("%1%").arg(percent.toFixed(0))
            if (compact) {
                return percentText
            }
            if (isNaN(percent) && isNaN(voltage)) {
                return _unknown
            }
            return percentText + " · " + (isNaN(voltage) ? _unknown : qsTr("%1 V").arg(voltage.toFixed(1)))
        }
        case "timeLeft":
            return battery ? _timeText(battery.timeRemaining.rawValue) : _unknown
        case "gps":
            return qsTr("%1 · %2").arg(_number(vehicle.gps.count.rawValue, 0)).arg(_number(vehicle.gps.hdop.rawValue, 1))
        case "waypoint": {
            // The size of the mission is no property: read again with the clock, every second
            _nowMs
            const count = mainWindow.fleetController.missionItemCount(vehicle.id)
            const inMission = vehicle.missionFlightMode !== "" && vehicle.flightMode === vehicle.missionFlightMode
            // Item 0 is home, so a mission of count items has count - 1 waypoints
            return inMission && count >= 2 ? qsTr("%1 / %2").arg(vehicle.missionItemIndex.rawValue).arg(count - 1) : _unknown
        }
        case "link":
        case "linkLoss":
            if (vehicle.vehicleLinkManager.communicationLost) {
                return qsTr("lost %1 s").arg(lostSeconds)
            }
            return key === "link" ? qsTr("%1%").arg(vehicle.mavlinkLossPercent.toFixed(0)) : vehicle.mavlinkLossPercent.toFixed(0)
        case "home":
            return _number(vehicle.distanceToHome.rawValue, 0)
        case "nearest":
            return _nearestText(vehicle)
        }
        return ""
    }

    /// Orange for a low battery and red for a vehicle in proximity alert, which a cell shows; null for no warning
    function _warningColor(vehicle, key) {
        if (!vehicle || vehicle.vehicleLinkManager.communicationLost) {
            return null
        }
        switch (key) {
        case "battery":
        case "timeLeft":
            return _batteryLow(vehicle) ? qgcPal.colorOrange : null
        case "nearest": {
            // Red as the proximity alert is: vehicles parked side by side are no danger
            const nearest = _nearest(vehicle)
            return nearest && nearest.inAlert === true ? qgcPal.colorRed : null
        }
        }
        return null
    }

    /// The text color of a cell; a filled cell has its warning color behind the text, which then reads on it
    function _cellColor(vehicle, key, filled) {
        if (!vehicle) {
            return qgcPal.textPrimary
        }
        if (vehicle.vehicleLinkManager.communicationLost) {
            return qgcPal.colorGrey
        }
        const warning = _warningColor(vehicle, key)
        if (!warning) {
            return qgcPal.textPrimary
        }
        if (filled) {
            return key === "nearest" ? qgcPal.mapWidgetBorderLight : qgcPal.mapWidgetBorderDark
        }
        return warning
    }

    implicitWidth: tableColumn.width
    implicitHeight: tableColumn.height

    QGCPalette { id: qgcPal }

    FontMetrics {
        id: boldMetrics
        font.family: ScreenTools.normalFontFamily
        font.pointSize: root.fontPointSize
        font.bold: true
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && QGroundControl.multiVehicleManager.vehicles.count > 0
        onTriggered: root._nowMs = Date.now()
    }

    Connections {
        target: BeSwarmFleetSettings

        function onColorsChanged() {
            root._colorsRevision++
        }
    }

    QGCFlickable {
        anchors.fill: parent
        contentWidth: tableColumn.width
        contentHeight: tableColumn.height
        clip: true

        Column {
            id: tableColumn

            Row {
                height: root._rowHeight

                Repeater {
                    model: root._columns

                    QGCLabel {
                        required property var modelData

                        width: root._columnWidth(modelData)
                        height: root._rowHeight
                        leftPadding: modelData.key === "vehicle" ? root._stripeWidth + root._cellPadding / 2 : root._cellPadding / 2
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                        font.pointSize: root.fontPointSize
                        color: qgcPal.textSecondary
                        text: modelData.title
                    }
                }
            }

            Repeater {
                model: root._vehicles

                Rectangle {
                    id: tableRow

                    required property var object
                    required property int index

                    readonly property var _vehicle: object
                    readonly property bool _commLost: _vehicle ? _vehicle.vehicleLinkManager.communicationLost : false
                    readonly property var _nearest: _vehicle ? FleetProximityMonitor.nearest[String(_vehicle.id)] : undefined
                    readonly property bool _inAlert: _nearest !== undefined && _nearest.inAlert === true
                    readonly property var _color: root._vehicleColor(_vehicle)
                    readonly property bool _hasColor: _color !== null && _color.valid
                    // Counted from the loss itself, which the main window keeps: the table is built again on every open
                    readonly property var _lostAtMs: _commLost ? mainWindow.fleetLinkLostAtMs[_vehicle.id] : undefined
                    readonly property int _lostSeconds: _lostAtMs !== undefined ? Math.max(0, Math.round((root._nowMs - _lostAtMs) / 1000)) : 0

                    objectName: _vehicle ? root.rowNamePrefix + _vehicle.id : ""
                    width: cellRow.width
                    height: root._rowHeight
                    color: _inAlert ? Qt.rgba(qgcPal.colorRed.r, qgcPal.colorRed.g, qgcPal.colorRed.b, 0.3)
                                    : (index % 2 === 0 ? qgcPal.windowCard : "transparent")

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: root._stripeWidth
                        visible: tableRow._hasColor
                        color: tableRow._hasColor ? tableRow._color : "transparent"
                    }

                    Row {
                        id: cellRow
                        height: parent.height

                        Repeater {
                            model: root._columns

                            QGCLabel {
                                id: cell

                                required property var modelData

                                // On the red of a row in alert a warning fills its cell, so its text stays readable
                                readonly property var _fill: tableRow._inAlert ? root._warningColor(tableRow._vehicle, cell.modelData.key) : null

                                objectName: root.cellNamePrefix !== "" && cell.modelData.key !== "vehicle" && tableRow._vehicle
                                            ? root.cellNamePrefix + tableRow._vehicle.id + "_" + cell.modelData.key
                                            : ""
                                width: root._columnWidth(cell.modelData)
                                // Not parent.height: the Repeater unparents the cells while it tears a row down
                                height: root._rowHeight
                                leftPadding: cell.modelData.key === "vehicle" ? root._stripeWidth + root._cellPadding / 2 : root._cellPadding / 2
                                verticalAlignment: Text.AlignVCenter
                                elide: Text.ElideRight
                                font.pointSize: root.fontPointSize
                                font.bold: cell.modelData.key === "vehicle" || cell._fill !== null
                                color: root._cellColor(tableRow._vehicle, cell.modelData.key, cell._fill !== null)
                                text: cell.modelData.key === "vehicle"
                                      ? (tableRow._vehicle ? qsTr("Vehicle %1").arg(tableRow._vehicle.id) : "")
                                      : root._cellText(tableRow._vehicle, cell.modelData.key, tableRow._lostSeconds)

                                Rectangle {
                                    anchors.fill: parent
                                    anchors.leftMargin: root._cellPadding / 4
                                    anchors.rightMargin: root._cellPadding / 4
                                    anchors.topMargin: root._rowHeight * 0.1
                                    anchors.bottomMargin: root._rowHeight * 0.1
                                    z: -1
                                    radius: ScreenTools.defaultBorderRadius
                                    visible: cell._fill !== null
                                    color: cell._fill !== null ? cell._fill : "transparent"
                                }
                            }
                        }
                    }

                    QGCMouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (tableRow._vehicle) {
                                QGroundControl.multiVehicleManager.activeVehicle = tableRow._vehicle
                            }
                        }
                    }
                }
            }
        }
    }
}
