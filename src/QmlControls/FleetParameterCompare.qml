import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// The parameters of the vehicle on screen side by side with the same parameters on every other vehicle, or the values
/// of a fleet profile against every vehicle. A value that differs is marked, and clicking a value opens the editor for
/// it on that vehicle.
Item {
    id: root
    objectName: "parameterEditor_compare"

    /// Vehicle of the Configure screen, shown in the first value column
    property var sourceVehicle: null
    property string searchText: ""
    /// ParameterEditor, which opens the editors
    property var editor: null

    readonly property real _nameWidth: ScreenTools.defaultFontPixelWidth * 22
    readonly property real _valueWidth: Math.max(ScreenTools.defaultFontPixelWidth * 16, Math.ceil(sourceTitleMetrics.advanceWidth) + 1)
    readonly property real _buttonWidth: ScreenTools.defaultFontPixelWidth * 14
    readonly property real _spacing: ScreenTools.defaultFontPixelWidth
    readonly property real _tableWidth: _nameWidth + _valueWidth * (1 + compareModel.columns.length) + _buttonWidth + _spacing * (compareModel.columns.length + 2)
    readonly property int _sourceId: sourceVehicle ? sourceVehicle.id : -1
    readonly property bool _profileMode: compareModel.profileName !== ""
    readonly property var _profiles: FleetParameterProfiles.profiles
    readonly property var _choices: _buildChoices()
    readonly property int _choiceIndex: _profileMode ? Math.max(0, _profiles.indexOf(compareModel.profileName) + 1) : 0

    function _buildChoices() {
        let choices = [qsTr("Vehicle %1 (this)").arg(_sourceId)]
        for (let i = 0; i < _profiles.length; i++) {
            choices.push(qsTr("Profile \"%1\"").arg(_profiles[i]))
        }
        return choices
    }

    function _chooseProfile(profileName) {
        compareModel.profileName = profileName
        BeSwarmFleetSettings.currentProfile = profileName
    }

    function _vehicleColor(vehicleId) {
        return BeSwarmFleetSettings.vehicleColor(vehicleId)
    }

    QGCPalette { id: qgcPal }

    TextMetrics {
        id: sourceTitleMetrics
        font.family: ScreenTools.normalFontFamily
        font.pointSize: ScreenTools.defaultFontPointSize
        font.bold: true
        text: qsTr("Vehicle %1 (this)").arg(255)
    }

    FleetParameterCompareModel {
        id: compareModel
        active: root.visible
        sourceVehicle: root.sourceVehicle
        searchText: root.searchText
        onlyDifferences: onlyDifferencesCheck.checked
    }

    Connections {
        target: FleetParameterProfiles

        function onProfilesChanged() {
            // The profile on screen was deleted or renamed
            if (root._profileMode && root._profiles.indexOf(compareModel.profileName) < 0) {
                root._chooseProfile("")
            }
        }
    }

    Flow {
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
            height: compareWithCombo.height
            verticalAlignment: Text.AlignVCenter
            text: qsTr("Compare with")
        }

        QGCComboBox {
            id: compareWithCombo
            objectName: "parameterEditor_compareWith"
            sizeToContents: true
            model: root._choices
            currentIndex: root._choiceIndex
            onActivated: (index) => root._chooseProfile(index === 0 ? "" : root._profiles[index - 1])
        }

        QGCButton {
            objectName: "parameterEditor_componentAutopilot"
            checkable: true
            autoExclusive: true
            checked: compareModel.componentId !== 191
            text: qsTr("Autopilot")
            onClicked: compareModel.componentId = 1
        }

        QGCButton {
            objectName: "parameterEditor_componentSbc"
            checkable: true
            autoExclusive: true
            checked: compareModel.componentId === 191
            text: qsTr("SBC")
            onClicked: compareModel.componentId = 191
        }

        QGCButton {
            objectName: "parameterEditor_manageProfiles"
            text: qsTr("Manage profiles…")
            onClicked: root.editor.openProfiles()
        }

        QGCButton {
            objectName: "parameterEditor_applyProfile"
            visible: root._profileMode
            text: qsTr("Apply profile…")
            onClicked: root.editor.openApplyProfile(compareModel.profileName)
        }
    }

    QGCLabel {
        id: hintLabel
        anchors.top: topRow.bottom
        anchors.topMargin: root._spacing / 2
        anchors.left: parent.left
        anchors.right: parent.right
        elide: Text.ElideRight
        color: qgcPal.textSecondary
        text: root._profileMode
              ? qsTr("Orange: differs from Profile \"%1\". Click a value to edit it on that vehicle.").arg(compareModel.profileName)
              : qsTr("Orange: differs from Vehicle %1. Click a value to edit it on that vehicle.").arg(root._sourceId)
    }

    QGCFlickable {
        id: tableFlickable
        anchors.top: hintLabel.bottom
        anchors.topMargin: root._spacing
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        contentWidth: Math.max(width, root._tableWidth)
        contentHeight: height
        flickableDirection: Flickable.HorizontalFlick

        ColumnLayout {
            id: headerColumn
            width: tableFlickable.contentWidth
            spacing: root._spacing / 2

            RowLayout {
                id: headerRow
                Layout.fillWidth: true
                spacing: root._spacing

                QGCLabel {
                    Layout.preferredWidth: root._nameWidth
                    font.bold: true
                    text: qsTr("Name")
                }

                QGCLabel {
                    objectName: "parameterEditor_compareHeaderSource"
                    Layout.preferredWidth: root._valueWidth
                    font.bold: true
                    elide: Text.ElideRight
                    color: root._profileMode ? qgcPal.colorBlue : qgcPal.textPrimary
                    text: root._profileMode ? qsTr("Profile \"%1\"").arg(compareModel.profileName) : qsTr("Vehicle %1 (this)").arg(root._sourceId)
                }

                Repeater {
                    model: compareModel.columns

                    Item {
                        id: columnHeader
                        objectName: "parameterEditor_compareHeader_" + columnHeader.modelData.vehicleId

                        required property var modelData

                        readonly property var _color: root._vehicleColor(modelData.vehicleId)

                        Layout.preferredWidth: root._valueWidth
                        implicitHeight: columnHeaderLabel.implicitHeight

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            height: ScreenTools.defaultFontPixelHeight / 6
                            visible: columnHeader._color.valid
                            color: columnHeader._color.valid ? columnHeader._color : "transparent"
                        }

                        QGCLabel {
                            id: columnHeaderLabel
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            font.bold: true
                            elide: Text.ElideRight
                            text: columnHeader.modelData.label
                        }
                    }
                }

                Item {
                    Layout.preferredWidth: root._buttonWidth
                }
            }

            RowLayout {
                id: differencesRow
                objectName: "parameterEditor_compareDifferences"
                Layout.fillWidth: true
                visible: root._profileMode
                spacing: root._spacing

                QGCLabel {
                    Layout.preferredWidth: root._nameWidth
                    color: qgcPal.textSecondary
                    text: qsTr("Differences")
                }

                Item {
                    Layout.preferredWidth: root._valueWidth
                }

                Repeater {
                    model: compareModel.columns

                    QGCLabel {
                        required property var modelData

                        Layout.preferredWidth: root._valueWidth
                        font.bold: true
                        color: modelData.differences > 0 ? qgcPal.colorOrange : qgcPal.colorGreen
                        text: modelData.differences
                    }
                }

                Item {
                    Layout.preferredWidth: root._buttonWidth
                }
            }
        }

        QGCListView {
            objectName: "parameterEditor_compareList"
            anchors.top: headerColumn.bottom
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
                        objectName: "parameterEditor_compareSource_" + rowDelegate.name
                        Layout.preferredWidth: root._valueWidth
                        Layout.alignment: Qt.AlignTop
                        elide: Text.ElideRight
                        text: rowDelegate.sourceValue

                        QGCMouseArea {
                            anchors.fill: parent
                            enabled: !root._profileMode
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
                        visible: !root._profileMode
                        small: true
                        text: qsTr("Set on all…")
                        onClicked: root.editor.openSetOnAll(compareModel.fact(rowDelegate.index, root._sourceId))
                    }

                    // The title row is only as wide as its columns: the rest of the width goes here, so each value
                    // stays under its title instead of the columns spreading out
                    Item {
                        Layout.fillWidth: true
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
