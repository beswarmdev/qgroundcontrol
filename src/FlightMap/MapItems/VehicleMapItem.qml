import QtQuick
import QtLocation
import QtPositioning

import QGroundControl
import QGroundControl.Controls

/// Marker for displaying a vehicle location on the map
MapQuickItem {
    id: _root

    property var    vehicle                                                         /// Vehicle object
    property var    map
    property double heading:        vehicle ? vehicle.heading.value : Number.NaN    ///< Vehicle heading, NAN for none
    property real   size:           ScreenTools.defaultFontPixelHeight * 3          /// Default size for icon, most usage overrides this

    anchorPoint.x:  vehicleItem.width  / 2
    anchorPoint.y:  vehicleItem.height / 2
    visible:        coordinate.isValid

    property var    _activeVehicle: QGroundControl.multiVehicleManager.activeVehicle
    property var    _map:           map
    property bool   _multiVehicle:  QGroundControl.multiVehicleManager.vehicles.count > 1
    property int    _colorsRevision: 0  // Read by _fleetColor so that it follows the colors, which are not properties
    property var    _fleetColor: {
        _colorsRevision
        return vehicle ? BeSwarmFleetSettings.vehicleColor(vehicle.id) : null
    }
    property bool   _hasFleetColor: _fleetColor !== null && _fleetColor.valid

    Connections {
        target: BeSwarmFleetSettings

        function onColorsChanged() {
            _root._colorsRevision++
        }
    }

    sourceItem: Item {
        id:         vehicleItem
        objectName: vehicle ? "vehicleMapIcon_" + vehicle.id : ""
        width:      vehicleIcon.width
        height:     vehicleIcon.height
        // A fleet color stays whole so that it matches the panel; the active vehicle stands out by its outline
        opacity:    (vehicle === _activeVehicle || _root._hasFleetColor) ? 1.0 : 0.5

        Repeater {
            model: vehicle ? vehicle.gimbalController.gimbals : []

            Item {
                id:                           canvasItem
                anchors.centerIn:             vehicleItem
                width:                        vehicleItem.width * 2
                height:                       vehicleItem.height * 2
                property var gimbalYaw:       object.absoluteYaw.rawValue
                rotation:                     gimbalYaw + 180
                onGimbalYawChanged:           canvas.requestPaint()
                visible:                      vehicle && !isNaN(gimbalYaw) && QGroundControl.settingsManager.gimbalControllerSettings.showAzimuthIndicatorOnMap.rawValue
                opacity:                      object === vehicle.gimbalController.activeGimbal ? 1.0 : 0.4

                Canvas {
                    id:                           canvas
                    anchors.centerIn:             canvasItem
                    anchors.verticalCenterOffset: vehicleItem.width
                    width:                        vehicleItem.width
                    height:                       vehicleItem.height

                    onPaint:                      paintHeading()

                    function paintHeading() {
                        var context = getContext("2d")
                        // console.log("painting heading " + object.param1Raw + " " + opacity + " " + visible + " " + _index)
                        context.clearRect(0, 0, vehicleIcon.width, vehicleIcon.height);

                        var centerX = canvas.width / 2;
                        var centerY = canvas.height / 2;
                        var length = canvas.height * 1.3
                        var width = canvas.width * 0.6

                        var point1 = [centerX - width , centerY + canvas.height * 0.6]
                        var point2 = [centerX, centerY - canvas.height * 0.5]
                        var point3 = [centerX + width , centerY + canvas.height * 0.6]
                        var point4 = [centerX, centerY + canvas.height * 0.2]

                        // Draw the arrow
                        context.save();
                        context.globalAlpha = 0.9;
                        context.beginPath();
                        context.moveTo(centerX, centerY + canvas.height * 0.2);
                        context.lineTo(point1[0], point1[1]);
                        context.lineTo(point2[0], point2[1]);
                        context.lineTo(point3[0], point3[1]);
                        context.lineTo(point4[0], point4[1]);
                        context.closePath();

                        const gradient = context.createLinearGradient(canvas.width / 2, canvas.height , canvas.width / 2, 0);
                        gradient.addColorStop(0.3, Qt.rgba(255,255,255,0));
                        gradient.addColorStop(0.5, Qt.rgba(255,255,255,0.5));
                        gradient.addColorStop(1, qgcPal.mapIndicator);

                        context.fillStyle = gradient;
                        context.fill();
                        context.restore();
                    }
                }
            }
        }

        Image {
            id:                 vehicleIcon
            objectName:         vehicle ? "vehicleMapIconPlain_" + vehicle.id : ""
            source:             vehicle ? vehicle.vehicleImageOpaque : ""
            mipmap:             true
            width:              _root.size
            sourceSize.width:   _root.size
            fillMode:           Image.PreserveAspectFit
            visible:            !_root._hasFleetColor
            transform: Rotation {
                origin.x:       vehicleIcon.width  / 2
                origin.y:       vehicleIcon.height / 2
                angle:          isNaN(heading) ? 0 : heading
            }
        }

        // The icon's silhouette in the exact fleet color, over a larger one that outlines it
        Item {
            id:             fleetIcon
            anchors.fill:   vehicleIcon
            visible:        _root._hasFleetColor
            transform: Rotation {
                origin.x:       fleetIcon.width  / 2
                origin.y:       fleetIcon.height / 2
                angle:          isNaN(heading) ? 0 : heading
            }

            QGCColoredImage {
                objectName:         vehicle ? "vehicleMapIconOutline_" + vehicle.id : ""
                anchors.centerIn:   parent
                width:              parent.width * 1.2
                height:             parent.height * 1.2
                source:             vehicle ? vehicle.vehicleImageOpaque : ""
                color:              vehicle === _root._activeVehicle ? qgcPal.mapWidgetBorderLight : qgcPal.mapWidgetBorderDark
            }

            QGCColoredImage {
                objectName:     vehicle ? "vehicleMapIconFill_" + vehicle.id : ""
                anchors.fill:   parent
                source:         vehicle ? vehicle.vehicleImageOpaque : ""
                color:          _root._hasFleetColor ? _root._fleetColor : "transparent"
            }
        }

        QGCMapLabel {
            id:                         vehicleLabel
            anchors.top:                parent.bottom
            anchors.horizontalCenter:   parent.horizontalCenter
            map:                        _map
            text:                       visible && vehicle ? qsTr("Vehicle %1").arg(vehicle.id) : ""
            font.pointSize:             ScreenTools.smallFontPointSize
            visible:                    _multiVehicle
        }
    }
}
