import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

import QGroundControl
import QGroundControl.Controls

/// Window of its own with the messages of every vehicle: the "All messages" tab lists them newest first with a filter
/// per vehicle, the "By vehicle" tab shows one column per vehicle. Opened with mainWindow.showFleetMessages(vehicleId).
Window {
    id: root
    objectName: "fleetMessagesWindow"

    /// The main window, to center this one over it when the saved position is not on any screen
    property var hostWindow
    /// Shows the messages whose MAV_SEVERITY is up to this value
    property int maxSeverity: 7
    property string textFilter: ""

    readonly property var _messages: QGroundControl.multiVehicleManager.fleetMessages
    readonly property string _geometryKey: "FleetMessagesWindowGeometry"
    readonly property string _tabKey: "FleetMessagesWindowTab"
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property real _tabContentHeight: Math.max(0, tabs.height - tabs.contentTopInset - tabs.contentSideInset)
    property bool _tabRestored: false

    /// vehicleId -1 shows every vehicle on the "All messages" tab
    function showForVehicle(vehicleId) {
        if (!visible) {
            _restoreGeometry()
        }
        if (vehicleId >= 0) {
            tabs.currentIndex = 0
            listFilter.showOnlyVehicle(vehicleId)
        }
        show()
        raise()
        requestActivate()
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

    // The state of a vehicle as { text, color }, for the vehicles list and the column headers
    function _vehicleState(vehicleId) {
        const vehicle = QGroundControl.multiVehicleManager.vehicles.count > 0
                      ? QGroundControl.multiVehicleManager.getVehicleById(vehicleId)
                      : null
        if (!vehicle) {
            return { text: qsTr("Disconnected"), color: qgcPal.colorGrey }
        }
        if (vehicle.vehicleLinkManager.communicationLost) {
            return { text: qsTr("Comm lost"), color: qgcPal.colorGrey }
        }
        if (vehicle.armed) {
            return { text: qsTr("Armed"), color: qgcPal.colorGreen }
        }
        const readiness = vehicle.readiness
        if (readiness && readiness.canArm) {
            return { text: qsTr("Ready"), color: qgcPal.colorGreen }
        }
        if (readiness && readiness.status === VehicleReadiness.Status.NotReady) {
            return { text: qsTr("Not ready"), color: qgcPal.colorRed }
        }
        return { text: qsTr("Unknown"), color: qgcPal.colorGrey }
    }

    function _firmwareLabel(vehicleId) {
        const vehicle = QGroundControl.multiVehicleManager.getVehicleById(vehicleId)
        return vehicle ? vehicle.firmwareLabel : ""
    }

    function _severityColor(severity) {
        if (severity <= 3) {
            return qgcPal.errorText
        }
        if (severity <= 5) {
            return qgcPal.warningText
        }
        return qgcPal.textPrimary
    }

    visible: false
    title: qsTr("Vehicle Messages - %1").arg(QGroundControl.appName)
    color: qgcPal.window
    width: ScreenTools.defaultFontPixelWidth * 110
    height: ScreenTools.defaultFontPixelHeight * 32
    minimumWidth: ScreenTools.defaultFontPixelWidth * 55
    minimumHeight: ScreenTools.defaultFontPixelHeight * 16

    onClosing: _saveGeometry()
    onVisibleChanged: {
        if (!visible) {
            _saveGeometry()
        }
    }

    QGCPalette { id: qgcPal }

    FleetMessageFilterModel {
        id: listFilter
        maxSeverity: root.maxSeverity
        textFilter: root.textFilter
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root._margin
        spacing: root._margin

        RowLayout {
            Layout.fillWidth: true
            spacing: root._margin

            QGCButton {
                objectName: "fleetMessagesSeverityAll"
                checkable: true
                autoExclusive: true
                checked: true
                text: qsTr("All")
                onClicked: root.maxSeverity = 7
            }

            QGCButton {
                objectName: "fleetMessagesSeverityWarnings"
                checkable: true
                autoExclusive: true
                text: qsTr("Warnings and errors")
                onClicked: root.maxSeverity = 5
            }

            QGCButton {
                objectName: "fleetMessagesSeverityErrors"
                checkable: true
                autoExclusive: true
                text: qsTr("Errors")
                onClicked: root.maxSeverity = 3
            }

            Item {
                Layout.fillWidth: true
            }

            QGCTextField {
                objectName: "fleetMessagesTextFilter"
                Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 28
                placeholderText: qsTr("Filter text")
                onTextChanged: root.textFilter = text
            }

            QGCButton {
                objectName: "fleetMessagesClearAllButton"
                text: qsTr("Clear all vehicles")
                onClicked: root._messages.clearAll()
            }
        }

        QGCGroupBox {
            id: tabs
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            showDividers: false

            onCurrentIndexChanged: {
                if (root._tabRestored) {
                    QGroundControl.saveGlobalSetting(root._tabKey, String(currentIndex))
                }
            }

            QGCGroupBoxTab {
                title: qsTr("All messages")
                buttonObjectName: "fleetMessagesTabList"

                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: root._tabContentHeight
                    spacing: root._margin

                    QGCFlickable {
                        Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 32
                        Layout.fillHeight: true
                        contentWidth: width
                        contentHeight: vehiclesColumn.height
                        flickableDirection: Flickable.VerticalFlick

                        ColumnLayout {
                            id: vehiclesColumn
                            width: parent.width
                            spacing: ScreenTools.defaultFontPixelHeight / 2

                            QGCLabel {
                                text: qsTr("VEHICLES")
                                color: qgcPal.textSecondary
                            }

                            Repeater {
                                model: root._messages.vehicleSummaries

                                RowLayout {
                                    id: vehicleItem
                                    objectName: "fleetMessagesVehicle_" + vehicleItem.vehicleId

                                    required property var modelData

                                    readonly property int vehicleId: modelData.vehicleId
                                    readonly property var _state: root._vehicleState(vehicleId)

                                    Layout.fillWidth: true
                                    spacing: root._margin

                                    QGCCheckBox {
                                        objectName: "fleetMessagesFilter_" + vehicleItem.vehicleId
                                        checked: listFilter.hiddenVehicleIds.indexOf(vehicleItem.vehicleId) < 0
                                        onClicked: listFilter.setVehicleShown(vehicleItem.vehicleId, checked)
                                    }

                                    Rectangle {
                                        Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 0.6
                                        Layout.preferredHeight: Layout.preferredWidth
                                        radius: width / 2
                                        color: vehicleItem._state.color
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 0

                                        QGCLabel {
                                            font.bold: true
                                            text: qsTr("Vehicle %1").arg(vehicleItem.vehicleId)
                                        }

                                        QGCLabel {
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                            font.pointSize: ScreenTools.smallFontPointSize
                                            color: qgcPal.textSecondary
                                            text: qsTr("%1 · %2 messages").arg(vehicleItem._state.text).arg(vehicleItem.modelData.total)
                                        }
                                    }

                                    Rectangle {
                                        objectName: "fleetMessagesErrors_" + vehicleItem.vehicleId
                                        visible: vehicleItem.modelData.errors > 0
                                        implicitWidth: Math.max(implicitHeight, errorsLabel.implicitWidth + root._margin)
                                        implicitHeight: errorsLabel.implicitHeight
                                        radius: height / 2
                                        color: qgcPal.colorRed

                                        QGCLabel {
                                            id: errorsLabel
                                            anchors.centerIn: parent
                                            font.pointSize: ScreenTools.smallFontPointSize
                                            color: qgcPal.mapWidgetBorderLight
                                            text: vehicleItem.modelData.errors
                                        }
                                    }

                                    Rectangle {
                                        objectName: "fleetMessagesWarnings_" + vehicleItem.vehicleId
                                        visible: vehicleItem.modelData.warnings > 0
                                        implicitWidth: Math.max(implicitHeight, warningsLabel.implicitWidth + root._margin)
                                        implicitHeight: warningsLabel.implicitHeight
                                        radius: height / 2
                                        color: qgcPal.colorOrange

                                        QGCLabel {
                                            id: warningsLabel
                                            anchors.centerIn: parent
                                            font.pointSize: ScreenTools.smallFontPointSize
                                            color: qgcPal.mapWidgetBorderDark
                                            text: vehicleItem.modelData.warnings
                                        }
                                    }

                                    QGCButton {
                                        objectName: "fleetMessagesOnly_" + vehicleItem.vehicleId
                                        small: true
                                        text: qsTr("Only")
                                        onClicked: listFilter.showOnlyVehicle(vehicleItem.vehicleId)
                                    }
                                }
                            }

                            QGCButton {
                                objectName: "fleetMessagesShowAllButton"
                                small: true
                                text: qsTr("Show all")
                                onClicked: listFilter.showAllVehicles()
                            }
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        QGCListView {
                            objectName: "fleetMessagesList"
                            anchors.fill: parent
                            model: listFilter
                            spacing: ScreenTools.defaultFontPixelHeight / 4

                            delegate: RowLayout {
                                id: messageRow

                                required property int vehicleId
                                required property int severity
                                required property string text
                                required property string time

                                width: ListView.view ? ListView.view.width : 0
                                spacing: root._margin

                                QGCLabel {
                                    Layout.alignment: Qt.AlignTop
                                    color: qgcPal.textSecondary
                                    text: messageRow.time
                                }

                                QGCLabel {
                                    Layout.alignment: Qt.AlignTop
                                    font.bold: true
                                    text: qsTr("V%1").arg(messageRow.vehicleId)
                                }

                                QGCLabel {
                                    Layout.fillWidth: true
                                    textFormat: Text.StyledText
                                    wrapMode: Text.WordWrap
                                    color: root._severityColor(messageRow.severity)
                                    text: messageRow.text
                                    onLinkActivated: (link) => {
                                        if (!link.startsWith("param://")) {
                                            Qt.openUrlExternally(link)
                                        }
                                    }
                                }
                            }
                        }

                        QGCLabel {
                            objectName: "fleetMessagesEmptyLabel"
                            anchors.centerIn: parent
                            visible: listFilter.count === 0
                            color: qgcPal.textSecondary
                            text: qsTr("No messages")
                        }
                    }
                }
            }

            QGCGroupBoxTab {
                title: qsTr("By vehicle")
                buttonObjectName: "fleetMessagesTabColumns"

                Item {
                    Layout.fillWidth: true
                    Layout.preferredHeight: root._tabContentHeight

                    QGCFlickable {
                        id: columnsFlickable
                        objectName: "fleetMessagesColumns"
                        anchors.fill: parent
                        contentWidth: columnsRow.width
                        contentHeight: height
                        flickableDirection: Flickable.HorizontalFlick

                        readonly property int _columnCount: root._messages.vehicleSummaries.length
                        readonly property real _columnWidth: Math.max(ScreenTools.defaultFontPixelWidth * 32,
                                                                      (width - root._margin * Math.max(_columnCount - 1, 0)) / Math.max(_columnCount, 1))

                        RowLayout {
                            id: columnsRow
                            height: columnsFlickable.height
                            spacing: root._margin

                            Repeater {
                                model: root._messages.vehicleSummaries

                                Rectangle {
                                    id: vehicleColumn
                                    objectName: "fleetMessagesColumn_" + vehicleColumn.vehicleId

                                    required property var modelData

                                    readonly property int vehicleId: modelData.vehicleId
                                    readonly property var _state: root._vehicleState(vehicleId)

                                    Layout.preferredWidth: columnsFlickable._columnWidth
                                    Layout.fillHeight: true
                                    color: qgcPal.windowCard
                                    radius: ScreenTools.defaultFontPixelWidth / 2

                                    FleetMessageFilterModel {
                                        id: columnFilter
                                        vehicleId: vehicleColumn.vehicleId
                                        maxSeverity: root.maxSeverity
                                        textFilter: root.textFilter
                                    }

                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: root._margin
                                        spacing: root._margin

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: root._margin

                                            Rectangle {
                                                Layout.preferredWidth: ScreenTools.defaultFontPixelHeight * 0.6
                                                Layout.preferredHeight: Layout.preferredWidth
                                                radius: width / 2
                                                color: vehicleColumn._state.color
                                            }

                                            ColumnLayout {
                                                Layout.fillWidth: true
                                                spacing: 0

                                                QGCLabel {
                                                    font.bold: true
                                                    text: qsTr("Vehicle %1").arg(vehicleColumn.vehicleId)
                                                }

                                                QGCLabel {
                                                    Layout.fillWidth: true
                                                    elide: Text.ElideRight
                                                    font.pointSize: ScreenTools.smallFontPointSize
                                                    color: qgcPal.textSecondary
                                                    text: root._firmwareLabel(vehicleColumn.vehicleId)
                                                }
                                            }

                                            QGCButton {
                                                objectName: "fleetMessagesColumnClear_" + vehicleColumn.vehicleId
                                                small: true
                                                text: qsTr("Clear")
                                                onClicked: root._messages.clearVehicle(vehicleColumn.vehicleId)
                                            }
                                        }

                                        QGCListView {
                                            objectName: "fleetMessagesColumnList_" + vehicleColumn.vehicleId
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            model: columnFilter
                                            spacing: ScreenTools.defaultFontPixelHeight / 4

                                            delegate: RowLayout {
                                                id: columnMessageRow

                                                required property int severity
                                                required property string text
                                                required property string time

                                                width: ListView.view ? ListView.view.width : 0
                                                spacing: root._margin

                                                QGCLabel {
                                                    Layout.alignment: Qt.AlignTop
                                                    color: qgcPal.textSecondary
                                                    text: columnMessageRow.time
                                                }

                                                QGCLabel {
                                                    Layout.fillWidth: true
                                                    textFormat: Text.StyledText
                                                    wrapMode: Text.WordWrap
                                                    color: root._severityColor(columnMessageRow.severity)
                                                    text: columnMessageRow.text
                                                    onLinkActivated: (link) => {
                                                        if (!link.startsWith("param://")) {
                                                            Qt.openUrlExternally(link)
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    QGCLabel {
                        objectName: "fleetMessagesNoVehiclesLabel"
                        anchors.centerIn: parent
                        visible: root._messages.vehicleSummaries.length === 0
                        color: qgcPal.textSecondary
                        text: qsTr("No vehicles")
                    }
                }
            }
        }
    }

    Component.onCompleted: {
        tabs.currentIndex = Number(QGroundControl.loadGlobalSetting(_tabKey, "0")) === 1 ? 1 : 0
        _tabRestored = true
    }
}
