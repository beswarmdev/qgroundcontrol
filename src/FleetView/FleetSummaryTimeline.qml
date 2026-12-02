pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// Timeline of one fleet flight: a band per vehicle colored by its flight modes, with marks where it came too close to
/// another vehicle, got a warning or lost its link, and dashed lines at the commands of the operator
Item {
    id: root
    objectName: "fleetSummary_timeline"

    /// A flight as FleetFlightRecorder.loadFlight() returns it
    property var flight: ({})

    readonly property real _duration: Math.max(1, Number(flight.durationSec) || 0)
    readonly property var _vehicles: flight.vehicles ? flight.vehicles : []
    // Events without a time cannot be placed
    readonly property var _events: flight.events ? flight.events.filter(event => typeof event.sec === "number") : []
    readonly property var _operatorEvents: _events.filter(event => event.kind === "operator")
    readonly property var _modeNames: _collectModes()
    // Without the reds and oranges, which belong to the Too close and Warning marks and the errors
    readonly property var _palette: Array.from(BeSwarmFleetSettings.autoPalette()).filter(color => !_isAlertHue(color))
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property real _labelWidth: ScreenTools.defaultFontPixelWidth * 12
    readonly property real _bandHeight: ScreenTools.defaultFontPixelHeight * 1.4
    readonly property var _marks: [
        { kind: "proximity", text: qsTr("Too close"), color: qgcPal.colorRed },
        { kind: "warning", text: qsTr("Warning"), color: qgcPal.colorOrange },
        { kind: "commLost", text: qsTr("Link lost"), color: qgcPal.textPrimary }
    ]

    function _collectModes() {
        let names = []
        for (const vehicle of _vehicles) {
            for (const segment of (vehicle.modes || [])) {
                if (names.indexOf(segment.mode) < 0) {
                    names.push(segment.mode)
                }
            }
        }
        return names
    }

    function _isAlertHue(color) {
        const hue = color.hsvHue * 360
        return color.hsvSaturation > 0.3 && (hue < 40 || hue > 345)
    }

    function _modeColor(mode) {
        const index = _modeNames.indexOf(mode)
        return index >= 0 && _palette.length > 0 ? _palette[index % _palette.length] : qgcPal.colorGrey
    }

    function _markColor(kind) {
        const mark = _marks.find(item => item.kind === kind)
        return mark ? mark.color : qgcPal.textSecondary
    }

    /// Proximity marks go on both vehicles of the pair
    function _marksOf(vehicleId) {
        return _events.filter(event => _marks.some(mark => mark.kind === event.kind)
                                       && (event.vehicleId === vehicleId || (event.kind === "proximity" && event.otherId === vehicleId)))
    }

    function _clock(seconds) {
        const whole = Math.max(0, Math.round(seconds))
        const secondsPart = whole % 60
        return Math.floor(whole / 60) + ":" + (secondsPart < 10 ? "0" : "") + secondsPart
    }

    implicitHeight: column.implicitHeight

    QGCPalette { id: qgcPal }

    ColumnLayout {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: root._margin / 2

        Item {
            id: bandsArea
            Layout.fillWidth: true
            implicitHeight: bandsColumn.implicitHeight

            readonly property real barLeft: root._labelWidth + root._margin
            readonly property real barWidth: Math.max(1, width - barLeft)

            Column {
                id: bandsColumn
                width: parent.width
                spacing: root._margin / 2

                Repeater {
                    model: root._vehicles

                    Item {
                        id: band
                        objectName: "fleetSummary_timelineBand_" + band.modelData.vehicleId

                        required property var modelData

                        readonly property var _color: BeSwarmFleetSettings.vehicleColor(band.modelData.vehicleId)

                        width: bandsColumn.width
                        height: root._bandHeight

                        Rectangle {
                            width: root._margin * 0.6
                            height: parent.height
                            visible: band._color.valid
                            color: band._color.valid ? band._color : "transparent"
                        }

                        QGCLabel {
                            x: root._margin
                            width: root._labelWidth - root._margin
                            height: parent.height
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                            font.bold: true
                            text: qsTr("Vehicle %1").arg(band.modelData.vehicleId)
                        }

                        Rectangle {
                            x: bandsArea.barLeft
                            width: bandsArea.barWidth
                            height: parent.height
                            color: qgcPal.windowCard
                        }

                        Repeater {
                            model: band.modelData.modes || []

                            Rectangle {
                                id: segment

                                required property var modelData

                                x: bandsArea.barLeft + bandsArea.barWidth * Math.max(0, segment.modelData.start) / root._duration
                                y: parent.height * 0.15
                                width: Math.max(1, bandsArea.barWidth * (segment.modelData.end - segment.modelData.start) / root._duration)
                                height: parent.height * 0.7
                                color: root._modeColor(segment.modelData.mode)
                            }
                        }

                        Repeater {
                            model: root._marksOf(band.modelData.vehicleId)

                            Rectangle {
                                id: mark

                                required property var modelData

                                x: bandsArea.barLeft + bandsArea.barWidth * mark.modelData.sec / root._duration - width / 2
                                width: Math.max(2, root._margin * 0.4)
                                height: parent.height
                                color: root._markColor(mark.modelData.kind)
                            }
                        }
                    }
                }
            }

            // Dashed lines at the commands of the operator, across every band
            Canvas {
                id: operatorLines
                anchors.fill: parent

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()

                Connections {
                    target: root

                    function onFlightChanged() {
                        operatorLines.requestPaint()
                    }
                }

                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    ctx.strokeStyle = qgcPal.textPrimary.toString()
                    ctx.lineWidth = 1
                    ctx.setLineDash([4, 3])
                    for (const event of root._operatorEvents) {
                        const x = Math.round(bandsArea.barLeft + bandsArea.barWidth * event.sec / root._duration) + 0.5
                        ctx.beginPath()
                        ctx.moveTo(x, 0)
                        ctx.lineTo(x, height)
                        ctx.stroke()
                    }
                }
            }
        }

        // Time axis: the start, quarters and the end of the flight
        Item {
            Layout.fillWidth: true
            implicitHeight: ScreenTools.defaultFontPixelHeight

            Repeater {
                model: 5

                QGCLabel {
                    required property int index

                    x: Math.min(bandsArea.barLeft + bandsArea.barWidth * index / 4 - (index === 0 ? 0 : width / 2), parent.width - width)
                    font.pointSize: ScreenTools.smallFontPointSize
                    color: qgcPal.textSecondary
                    text: root._clock(root._duration * index / 4)
                }
            }
        }

        Flow {
            objectName: "fleetSummary_timelineLegend"
            Layout.fillWidth: true
            spacing: root._margin

            Repeater {
                model: root._modeNames

                Row {
                    id: modeLegend

                    required property string modelData

                    spacing: root._margin / 2

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: ScreenTools.defaultFontPixelHeight * 0.8
                        height: width
                        color: root._modeColor(modeLegend.modelData)
                    }

                    QGCLabel {
                        font.pointSize: ScreenTools.smallFontPointSize
                        text: modeLegend.modelData
                    }
                }
            }

            Repeater {
                model: root._marks

                Row {
                    id: markLegend

                    required property var modelData

                    spacing: root._margin / 2

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(2, root._margin * 0.4)
                        height: ScreenTools.defaultFontPixelHeight
                        color: markLegend.modelData.color
                    }

                    QGCLabel {
                        font.pointSize: ScreenTools.smallFontPointSize
                        text: markLegend.modelData.text
                    }
                }
            }

            QGCLabel {
                font.pointSize: ScreenTools.smallFontPointSize
                text: qsTr("┆ Operator command")
            }
        }
    }
}
