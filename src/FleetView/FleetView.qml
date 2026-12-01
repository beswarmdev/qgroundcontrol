pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls

/// The Fleet view: a side menu that leads to every fleet tool, and the pages of the fleet
Rectangle {
    id: root
    objectName: "fleetView"

    /// Key of the page on show: "flightStatus" or "flightSummary"
    readonly property string currentSection: _currentSection

    property string _currentSection: "flightStatus"

    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property real _navWidth: ScreenTools.defaultFontPixelWidth * 28
    readonly property var _navGroups: [
        {
            title: qsTr("In flight"),
            items: [
                { key: "flightStatus", text: qsTr("Flight status"), icon: "/InstrumentValueIcons/dashboard.svg" },
                { key: "messages", text: qsTr("Messages"), icon: "/InstrumentValueIcons/chat-bubble-dots.svg" }
            ]
        },
        {
            title: qsTr("Before flight"),
            items: [
                { key: "goNoGo", text: qsTr("Go / No-Go"), icon: "/InstrumentValueIcons/clipboard.svg" },
                { key: "fleetMission", text: qsTr("Fleet mission"), icon: "/InstrumentValueIcons/map.svg" },
                { key: "fenceRally", text: qsTr("Fence & rally"), icon: "/InstrumentValueIcons/shield.svg" },
                { key: "parameters", text: qsTr("Parameters"), icon: "/InstrumentValueIcons/tuning.svg" },
                { key: "parameterProfiles", text: qsTr("Parameter profiles"), icon: "/InstrumentValueIcons/layers.svg" }
            ]
        },
        {
            title: qsTr("After flight"),
            items: [
                { key: "flightSummary", text: qsTr("Flight summary"), icon: "/InstrumentValueIcons/chart-bar.svg" },
                { key: "fleetLogs", text: qsTr("Fleet logs"), icon: "/InstrumentValueIcons/inbox-download.svg" },
                { key: "operatorLog", text: qsTr("Operator log"), icon: "/InstrumentValueIcons/list-bullet.svg" }
            ]
        },
        {
            title: qsTr("Settings"),
            items: [
                { key: "restartAll", text: qsTr("Restart All"), icon: "/InstrumentValueIcons/reload.svg" },
                { key: "fleetSettings", text: qsTr("Fleet settings"), icon: "/InstrumentValueIcons/cog.svg" }
            ]
        }
    ]

    /// Shows the page of this key of the side menu, or runs the action of an item that opens something else
    function showSection(section) {
        switch (section) {
        case "flightStatus":
        case "flightSummary":
            _currentSection = section
            break
        case "messages":
            mainWindow.showFleetMessages(-1)
            break
        case "goNoGo":
            mainWindow.showFleetGoNoGo()
            break
        case "fleetMission":
            planView.openFleetPanel("mission")
            mainWindow.showPlanView()
            break
        case "fenceRally":
            planView.openFleetPanel("fenceRally")
            mainWindow.showPlanView()
            break
        // The parameter page has no way to open its profile manager from outside: both open the parameters
        case "parameters":
        case "parameterProfiles":
            mainWindow.showVehicleConfigParametersPage()
            break
        case "fleetLogs":
            mainWindow.showFleetLogs()
            break
        case "operatorLog":
            mainWindow.showOperatorLog()
            break
        case "restartAll":
            mainWindow.showRestartAllDialog()
            break
        case "fleetSettings":
            mainWindow.showSettingsTool("BeSwarm Fleet")
            break
        }
    }

    color: qgcPal.window

    QGCPalette { id: qgcPal }

    // Blocks clicks from reaching the map below
    DeadMouseArea {
        anchors.fill: parent
    }

    QGCFlickable {
        id: navScroll
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: root._margin
        width: root._navWidth
        contentHeight: navColumn.height
        flickableDirection: Flickable.VerticalFlick
        clip: true

        Column {
            id: navColumn
            width: navScroll.width
            spacing: root._margin

            Repeater {
                model: root._navGroups

                Column {
                    id: navGroup

                    required property var modelData

                    width: navColumn.width
                    spacing: root._margin / 2

                    QGCLabel {
                        width: parent.width
                        font.pointSize: ScreenTools.smallFontPointSize
                        font.bold: true
                        font.capitalization: Font.AllUppercase
                        color: qgcPal.textSecondary
                        text: navGroup.modelData.title
                    }

                    Repeater {
                        model: navGroup.modelData.items

                        SubMenuButton {
                            id: navButton

                            required property var modelData

                            objectName: "fleetView_nav_" + navButton.modelData.key
                            width: navGroup.width
                            imageResource: navButton.modelData.icon
                            text: navButton.modelData.text
                            checked: root._currentSection === navButton.modelData.key
                            enabled: navButton.modelData.key !== "restartAll" || !FleetRestartController.restarting
                            onClicked: {
                                if (mainWindow.allowViewSwitch()) {
                                    root.showSection(navButton.modelData.key)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: divider
        anchors.left: navScroll.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: root._margin
        anchors.topMargin: root._margin
        anchors.bottomMargin: root._margin
        width: 1
        color: qgcPal.borderSubtle
    }

    Loader {
        id: pageLoader
        anchors.left: divider.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.margins: root._margin
        sourceComponent: root._currentSection === "flightSummary" ? flightSummaryPage : flightStatusPage
    }

    Component {
        id: flightStatusPage

        Item {
            objectName: "fleetView_flightStatusPage"

            QGCLabel {
                anchors.centerIn: parent
                font.pointSize: ScreenTools.largeFontPointSize
                text: qsTr("Flight status")
            }
        }
    }

    Component {
        id: flightSummaryPage

        Item {
            objectName: "fleetView_flightSummaryPage"

            QGCLabel {
                anchors.centerIn: parent
                font.pointSize: ScreenTools.largeFontPointSize
                text: qsTr("Flight summary")
            }
        }
    }
}
