import QtQuick

import QGroundControl
import QGroundControl.Controls

/// Height of every vehicle along its moved path: one line per vehicle in its MAV_SYSID color, dashed for a vehicle
/// without a link, with the distance along the path and the altitude in metres on the axes
Item {
    id: root

    /// FleetMissionController.profile: [{ vehicleId, points: [[metres along the path, altitude], …] }]
    property var profile: []
    /// Ids of the vehicles without a link
    property var lostIds: []

    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property real _axisLeft: ScreenTools.defaultFontPixelWidth * 6
    readonly property real _axisBottom: ScreenTools.defaultFontPixelHeight * 1.5
    // Read by the paint so that it follows the colors, which are not properties
    property int _colorsRevision: 0

    function _bounds() {
        let bounds = { minX: 0, maxX: 0, minY: Infinity, maxY: -Infinity }
        for (const line of profile) {
            for (const point of line.points) {
                bounds.maxX = Math.max(bounds.maxX, point[0])
                bounds.minY = Math.min(bounds.minY, point[1])
                bounds.maxY = Math.max(bounds.maxY, point[1])
            }
        }
        if (!isFinite(bounds.minY)) {
            return null
        }
        bounds.minY = Math.floor(bounds.minY)
        bounds.maxY = Math.max(bounds.minY + 1, Math.ceil(bounds.maxY))
        bounds.maxX = Math.max(1, bounds.maxX)
        return bounds
    }

    function _lineColor(vehicleId) {
        const color = BeSwarmFleetSettings.vehicleColor(vehicleId)
        return color.valid ? color.toString() : qgcPal.colorBlue.toString()
    }

    implicitHeight: ScreenTools.defaultFontPixelHeight * 10

    onProfileChanged: canvas.requestPaint()
    onLostIdsChanged: canvas.requestPaint()
    on_ColorsRevisionChanged: canvas.requestPaint()

    QGCPalette { id: qgcPal }

    Connections {
        target: BeSwarmFleetSettings

        function onColorsChanged() {
            root._colorsRevision++
        }
    }

    Rectangle {
        anchors.fill: parent
        color: qgcPal.windowCard
        radius: ScreenTools.defaultBorderRadius
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        anchors.margins: root._margin

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const bounds = root._bounds()
            const plotLeft = root._axisLeft
            const plotBottom = height - root._axisBottom
            const plotWidth = Math.max(1, width - plotLeft)
            const plotHeight = Math.max(1, plotBottom)

            ctx.strokeStyle = qgcPal.textSecondary.toString()
            ctx.fillStyle = qgcPal.textSecondary.toString()
            ctx.lineWidth = 1
            ctx.font = Math.round(ScreenTools.smallFontPointSize) + "pt \"" + ScreenTools.normalFontFamily + "\""
            ctx.beginPath()
            ctx.moveTo(plotLeft, 0)
            ctx.lineTo(plotLeft, plotBottom)
            ctx.lineTo(width, plotBottom)
            ctx.stroke()
            if (!bounds) {
                return
            }

            // The lines keep off the axes and the edges, so no line lies on the frame
            const inset = root._margin
            const drawWidth = Math.max(1, plotWidth - inset * 2)
            const drawHeight = Math.max(1, plotHeight - inset * 2)
            const toX = (metres) => plotLeft + inset + (metres / bounds.maxX) * drawWidth
            const toY = (altitude) => plotBottom - inset - ((altitude - bounds.minY) / (bounds.maxY - bounds.minY)) * drawHeight

            ctx.textAlign = "right"
            ctx.textBaseline = "top"
            ctx.fillText(qsTr("%1 m").arg(bounds.maxY), plotLeft - root._margin / 2, toY(bounds.maxY))
            ctx.textBaseline = "bottom"
            ctx.fillText(qsTr("%1 m").arg(bounds.minY), plotLeft - root._margin / 2, toY(bounds.minY))
            ctx.textBaseline = "top"
            ctx.textAlign = "left"
            ctx.fillText("0", plotLeft, plotBottom + root._margin / 2)
            ctx.textAlign = "right"
            ctx.fillText(qsTr("%1 m along the path").arg(Math.round(bounds.maxX)), width, plotBottom + root._margin / 2)

            ctx.lineWidth = 2
            for (const line of root.profile) {
                if (line.points.length === 0) {
                    continue
                }
                ctx.strokeStyle = root._lineColor(line.vehicleId)
                ctx.setLineDash(root.lostIds.indexOf(line.vehicleId) >= 0 ? [6, 4] : [])
                ctx.beginPath()
                ctx.moveTo(toX(line.points[0][0]), toY(line.points[0][1]))
                for (let i = 1; i < line.points.length; i++) {
                    ctx.lineTo(toX(line.points[i][0]), toY(line.points[i][1]))
                }
                ctx.stroke()
            }
        }
    }
}
