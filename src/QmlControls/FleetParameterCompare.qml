import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// The parameters of the vehicle on screen side by side with the same parameters on every other vehicle. A value that
/// differs is marked, and clicking a value opens the editor for it on that vehicle.
Item {
    id: root
    objectName: "parameterEditor_compare"

    /// Vehicle of the Configure screen, shown in the first value column
    property var sourceVehicle: null
    property string searchText: ""
    /// ParameterEditor, which opens the editors
    property var editor: null

    readonly property real _nameWidth: ScreenTools.defaultFontPixelWidth * 22
    readonly property real _valueWidth: ScreenTools.defaultFontPixelWidth * 16
    readonly property real _buttonWidth: ScreenTools.defaultFontPixelWidth * 14
    readonly property real _spacing: ScreenTools.defaultFontPixelWidth
    readonly property real _tableWidth: _nameWidth + _valueWidth * (1 + compareModel.columns.length) + _buttonWidth + _spacing * (compareModel.columns.length + 2)
    readonly property int _sourceId: sourceVehicle ? sourceVehicle.id : -1

    QGCPalette { id: qgcPal }

    FleetParameterCompareModel {
        id: compareModel
        sourceVehicle: root.sourceVehicle
        searchText: root.searchText
        onlyDifferences: onlyDifferencesCheck.checked
    }

    RowLayout {
        id: topRow
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        spacing: root._spacing

        QGCCheckBox {
            id: onlyDifferencesCheck
            objectName: "parameterEditor_compareOnlyDifferences"
            text: qsTr("Only differences")
        }

        QGCLabel {
            Layout.fillWidth: true
            elide: Text.ElideRight
            color: qgcPal.textSecondary
            text: qsTr("Orange: differs from Vehicle %1. Click a value to edit it on that vehicle.").arg(root._sourceId)
        }
    }

    QGCFlickable {
        id: tableFlickable
        anchors.top: topRow.bottom
        anchors.topMargin: root._spacing
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        contentWidth: Math.max(width, root._tableWidth)
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick

        RowLayout {
            id: headerRow
            width: tableFlickable.contentWidth
            spacing: root._spacing

            QGCLabel {
                Layout.preferredWidth: root._nameWidth
                font.bold: true
                text: qsTr("Name")
            }

            QGCLabel {
                Layout.preferredWidth: root._valueWidth
                font.bold: true
                elide: Text.ElideRight
                text: qsTr("Vehicle %1 (this)").arg(root._sourceId)
            }

            Repeater {
                model: compareModel.columns

                QGCLabel {
                    required property var modelData

                    Layout.preferredWidth: root._valueWidth
                    font.bold: true
                    elide: Text.ElideRight
                    text: modelData.label
                }
            }

            Item {
                Layout.preferredWidth: root._buttonWidth
            }
        }

        QGCListView {
            objectName: "parameterEditor_compareList"
            anchors.top: headerRow.bottom
            anchors.topMargin: root._spacing / 2
            anchors.bottom: parent.bottom
            width: tableFlickable.contentWidth
            model: compareModel

            delegate: Item {
                id: rowDelegate

                required property int index
                required property string name
                required property string sourceValue
                required property var cells

                width: ListView.view ? ListView.view.width : 0
                height: rowLayout.implicitHeight + ScreenTools.defaultFontPixelHeight / 2

                RowLayout {
                    id: rowLayout
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: root._spacing

                    QGCLabel {
                        Layout.preferredWidth: root._nameWidth
                        Layout.alignment: Qt.AlignTop
                        font.bold: true
                        elide: Text.ElideRight
                        text: rowDelegate.name
                    }

                    QGCLabel {
                        Layout.preferredWidth: root._valueWidth
                        Layout.alignment: Qt.AlignTop
                        elide: Text.ElideRight
                        text: rowDelegate.sourceValue

                        QGCMouseArea {
                            anchors.fill: parent
                            onClicked: root.editor._openEditorFor(root.sourceVehicle, compareModel.fact(rowDelegate.index, root._sourceId))
                        }
                    }

                    Repeater {
                        model: rowDelegate.cells

                        Item {
                            id: cell
                            objectName: "parameterEditor_compareCell_" + rowDelegate.name + "_" + cell.modelData.vehicleId

                            required property var modelData

                            readonly property int cellState: modelData.state
                            readonly property bool _different: cellState === FleetParameterCompareModel.CellState.Different
                            readonly property bool _notComparable: cellState === FleetParameterCompareModel.CellState.NotComparable

                            Layout.preferredWidth: root._valueWidth
                            Layout.alignment: Qt.AlignTop
                            implicitHeight: cellColumn.implicitHeight

                            Rectangle {
                                anchors.fill: parent
                                visible: cell._different
                                color: qgcPal.colorOrange
                                opacity: 0.22
                            }

                            ColumnLayout {
                                id: cellColumn
                                anchors.left: parent.left
                                anchors.right: parent.right
                                spacing: 0

                                QGCLabel {
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                    font.bold: cell._different
                                    font.italic: cell._notComparable
                                    color: cell._different ? qgcPal.warningText : (cell._notComparable ? qgcPal.textSecondary : qgcPal.textPrimary)
                                    text: cell.modelData.valueText + (cell.modelData.note !== "" ? " · " + cell.modelData.note : "")
                                }

                                QGCLabel {
                                    Layout.fillWidth: true
                                    visible: cell.modelData.parameterName !== ""
                                    elide: Text.ElideRight
                                    font.pointSize: ScreenTools.smallFontPointSize
                                    color: qgcPal.textSecondary
                                    text: qsTr("as %1").arg(cell.modelData.parameterName)
                                }
                            }

                            QGCMouseArea {
                                anchors.fill: parent
                                enabled: !cell._notComparable
                                onClicked: root.editor._openEditorFor(
                                               QGroundControl.multiVehicleManager.getVehicleById(cell.modelData.vehicleId),
                                               compareModel.fact(rowDelegate.index, cell.modelData.vehicleId))
                            }
                        }
                    }

                    QGCButton {
                        objectName: "parameterEditor_setOnAll_" + rowDelegate.name
                        Layout.preferredWidth: root._buttonWidth
                        Layout.alignment: Qt.AlignTop
                        small: true
                        text: qsTr("Set on all…")
                        onClicked: root.editor.openSetOnAll(compareModel.fact(rowDelegate.index, root._sourceId))
                    }
                }
            }
        }
    }

    QGCLabel {
        anchors.centerIn: parent
        visible: compareModel.count === 0
        color: qgcPal.textSecondary
        text: qsTr("No parameters match")
    }
}
