import QtQuick

import QGroundControl
import QGroundControl.Controls

/// Red band that names the closest pair of vehicles in proximity alert and how many other pairs are in alert
Rectangle {
    id: root
    objectName: "fleetProximityBanner"

    readonly property var _pairs: FleetProximityMonitor.alertPairs
    readonly property var _closest: _pairs.length > 0 ? _pairs[0] : null

    function _text() {
        if (!_closest) {
            return ""
        }
        let text = qsTr("Vehicle %1 and Vehicle %2 are %3 m apart (limit %4 m)")
                       .arg(_closest.vehicleA)
                       .arg(_closest.vehicleB)
                       .arg(Number(_closest.distance).toFixed(1))
                       .arg(Number(BeSwarmFleetSettings.proximityRadiusM.toFixed(1)))
        if (_pairs.length > 1) {
            text += qsTr(" · +%1 more").arg(_pairs.length - 1)
        }
        return text
    }

    implicitHeight: bannerLabel.implicitHeight + ScreenTools.defaultFontPixelHeight / 2
    color: qgcPal.colorRed
    visible: _pairs.length > 0

    QGCPalette { id: qgcPal }

    QGCLabel {
        id: bannerLabel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.margins: ScreenTools.defaultFontPixelWidth
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        font.bold: true
        color: qgcPal.mapWidgetBorderLight
        text: root._text()
    }
}
