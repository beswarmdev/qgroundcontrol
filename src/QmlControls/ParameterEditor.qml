import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

import QGroundControl
import QGroundControl.Controls
import QGroundControl.FactControls

Item {
    id:         _root
    objectName: "parameterEditor"

    readonly property int vehicleId: controller.vehicle ? controller.vehicle.id : -1

    property Fact   _editorDialogFact: Fact { }
    property int    _rowHeight:         ScreenTools.defaultFontPixelHeight * 2
    property int    _rowWidth:          10 // Dynamic adjusted at runtime
    property bool   _searchFilter:      searchText.text.trim() != "" || controller.showModifiedOnly || controller.showFavoritesOnly  ///< true: showing results of search
    property var    _searchResults      ///< List of parameter names from search results
    property var    _activeVehicle:     QGroundControl.multiVehicleManager.activeVehicle
    property bool   _showRCToParam:     _activeVehicle.px4Firmware
    property var    _appSettings:       QGroundControl.settingsManager.appSettings
    property var    _controller:        controller
    property var    _favorites:         controller.favoriteParameterNames
    property real   _margins:           ScreenTools.defaultFontPixelHeight / 2
    property var    _vehicles:          QGroundControl.multiVehicleManager.vehicles
    property bool   _multipleVehicles:  _vehicles.count > 1
    property var    _vehicleLabels:     _buildVehicleLabels()
    property int    _vehicleIndex:      _indexOfControllerVehicle()
    property bool   _compareMode:       false
    property bool   _compareOpened:     false   // The compare tab was shown once, so its content exists
    readonly property string _searchDisplayText: searchText.displayText

    function _buildVehicleLabels() {
        let labels = []
        for (let i = 0; i < _vehicles.count; i++) {
            const vehicle = _vehicles.get(i)
            labels.push(qsTr("Vehicle %1 · %2").arg(vehicle.id).arg(vehicle.firmwareLabel))
        }
        return labels
    }

    function _indexOfControllerVehicle() {
        for (let i = 0; i < _vehicles.count; i++) {
            if (_vehicles.get(i) === controller.vehicle) {
                return i
            }
        }
        return -1
    }

    function _openEditorFor(vehicle, paramFact) {
        if (!vehicle || !paramFact) {
            return
        }
        _editorDialogFact = paramFact
        fleetEditController.prepare(vehicle, paramFact)
        editorDialogFactory.open()
    }

    function _openEditor(paramFact) {
        _openEditorFor(controller.vehicle, paramFact)
    }

    /// Opens the editor for the parameter of the vehicle on screen; false when it has no such parameter
    function editParameter(paramName) {
        const paramFact = controller.getParameterFact(-1, paramName, false)
        if (!paramFact) {
            return false
        }
        _openEditor(paramFact)
        return true
    }

    function openSetOnAll(paramFact) {
        if (!paramFact) {
            return
        }
        setOnAllDialogFactory.open({ fact: paramFact, sourceVehicle: controller.vehicle, fleetController: fleetSetOnAllController })
    }

    function openProfiles() {
        profilesDialogFactory.open()
    }

    function openApplyProfile(profileName) {
        if (profileName === "") {
            return
        }
        profileApplyDialogFactory.open({ profileName: profileName, applyController: profileApplyController })
    }

    ParameterEditorController {
        id: controller
    }

    // One controller per dialog, so one never cancels the sends of the other
    FleetParameterController {
        id: fleetEditController
    }

    FleetParameterController {
        id: fleetSetOnAllController
    }

    // Here, not in the dialog, so that the values are still written after the dialog closes
    FleetProfileApplyController {
        id: profileApplyController
    }

    Connections {
        target: _root._vehicles

        function onCountChanged() {
            // The compare tab is only there with two or more vehicles
            if (_root._vehicles.count < 2 && parameterTabs.currentIndex === 3) {
                parameterTabs.currentIndex = 0
            }
        }
    }

    Timer {
        id:         clearTimer
        interval:   100;
        running:    false;
        repeat:     false
        onTriggered: {
            searchText.text = ""
            controller.searchText = ""
        }
    }

    QGCMenu {
        id:                 toolsMenu
        QGCMenuItem {
            text:           qsTr("Refresh")
            onTriggered:	controller.refresh()
        }
        QGCMenuItem {
            text:           qsTr("Reset all to firmware's defaults")
            onTriggered:    QGroundControl.showMessageDialog(_root, qsTr("Reset All"),
                                                         qsTr("Select Reset to reset all parameters to their defaults.\n\nNote that this will also completely reset everything, including UAVCAN nodes, all vehicle settings, setup and calibrations."),
                                                         Dialog.Cancel | Dialog.Reset,
                                                         function() { controller.resetAllToDefaults() })
        }
        QGCMenuItem {
            text:           qsTr("Reset to vehicle's configuration defaults")
            visible:        !_activeVehicle.apmFirmware
            onTriggered:    QGroundControl.showMessageDialog(_root, qsTr("Reset All"),
                                                         qsTr("Select Reset to reset all parameters to the vehicle's configuration defaults."),
                                                         Dialog.Cancel | Dialog.Reset,
                                                         function() { controller.resetAllToVehicleConfiguration() })
        }
        QGCMenuSeparator { }
        QGCMenuItem {
            objectName:     "parameterEditor_toolLoadFromFile"
            text:           qsTr("Load from file for review...")
            onTriggered: {
                fileDialog.title =          qsTr("Load Parameters")
                fileDialog.openForLoad()
            }
        }
        QGCMenuItem {
            text:           qsTr("Save to file...")
            onTriggered: {
                fileDialog.title =          qsTr("Save Parameters")
                fileDialog.openForSave()
            }
        }
        QGCMenuSeparator { }
        QGCMenuItem {
            text:           qsTr("Clear all favorites")
            onTriggered:    controller.clearAllFavorites()
        }
        QGCMenuSeparator { visible: _showRCToParam }
        QGCMenuItem {
            text:           qsTr("Clear all RC to Param")
            onTriggered:	_activeVehicle.clearAllParamMapRC()
            visible:        _showRCToParam
        }
        QGCMenuSeparator { }
        QGCMenuItem {
            text:           qsTr("Reboot Vehicle")
            onTriggered:    QGroundControl.showMessageDialog(_root, qsTr("Reboot Vehicle"),
                                                         qsTr("Select Ok to reboot vehicle."),
                                                         Dialog.Cancel | Dialog.Ok,
                                                         function() { _activeVehicle.rebootVehicle() })
        }
    }


    QGCFileDialog {
        id:             fileDialog
        folder:         _appSettings.parameterSavePath
        nameFilters:    [ qsTr("Parameter Files (*.%1)").arg(_appSettings.parameterFileExtension), qsTr("Mission Planner Files (*.param)"), qsTr("All Files (*)") ]

        onAcceptedForSave: (file) => {
            controller.saveToFile(file)
            close()
        }

        onAcceptedForLoad: (file) => {
            close()
            if (controller.buildDiffFromFile(file)) {
                parameterDiffDialogFactory.open()
            }
        }
    }

    QGCPopupDialogFactory {
        id: editorDialogFactory

        dialogComponent: editorDialogComponent
    }

    Component {
        id: editorDialogComponent

        ParameterEditorDialog {
            fact:                       _editorDialogFact
            showRCToParam:              _showRCToParam
            fleetParameterController:   fleetEditController
        }
    }

    QGCPopupDialogFactory {
        id: setOnAllDialogFactory

        dialogComponent: setOnAllDialogComponent
    }

    Component {
        id: setOnAllDialogComponent

        FleetSetOnAllDialog { }
    }

    QGCPopupDialogFactory {
        id: profilesDialogFactory

        dialogComponent: profilesDialogComponent
    }

    Component {
        id: profilesDialogComponent

        FleetProfilesDialog { }
    }

    QGCPopupDialogFactory {
        id: profileApplyDialogFactory

        dialogComponent: profileApplyDialogComponent
    }

    Component {
        id: profileApplyDialogComponent

        FleetProfileApplyDialog { }
    }

    QGCPopupDialogFactory {
        id: parameterDiffDialogFactory

        dialogComponent: parameterDiffDialog
    }

    Component {
        id: parameterDiffDialog

        ParameterDiffDialog {
            paramController: _controller
        }
    }

    RowLayout {
        id:             header
        anchors.left:   parent.left
        anchors.right:  parent.right

        RowLayout {
            Layout.alignment:   Qt.AlignLeft
            spacing:            ScreenTools.defaultFontPixelWidth

            QGCLabel {
                text:       qsTr("Vehicle")
                visible:    _multipleVehicles
            }

            QGCComboBox {
                objectName:     "parameterEditor_vehicleCombo"
                visible:        _multipleVehicles
                model:          _vehicleLabels
                currentIndex:   _vehicleIndex
                sizeToContents: true

                onActivated: (index) => QGroundControl.multiVehicleManager.activeVehicle = _vehicles.get(index)
            }

            QGCTextField {
                id:                     searchText
                objectName:             "parameterEditor_searchField"
                placeholderText:        qsTr("Search")
                onDisplayTextChanged:   controller.searchText = displayText
            }

            QGCButton {
                text: qsTr("Clear")
                onClicked: {
                    if(ScreenTools.isMobile) {
                        Qt.inputMethod.hide();
                    }
                    clearTimer.start()
                }
            }

            QGCCheckBox {
                text:       qsTr("Hide read-only")
                checked:    controller.hideReadOnly
                onClicked:  controller.hideReadOnly = checked
            }
        }

        QGCButton {
            Layout.alignment:   Qt.AlignRight
            objectName:         "parameterEditor_toolsButton"
            text:               qsTr("Tools")
            onClicked:          toolsMenu.popup()
        }
    }

    QGCGroupBox {
        id:                 parameterTabs
        anchors.left:       parent.left
        anchors.right:      parent.right
        anchors.top:        header.bottom
        anchors.topMargin:  _margins
        anchors.bottom:     parent.bottom
        showDividers:       false
        contentSpacing:     0

        onCurrentIndexChanged: {
            controller.showModifiedOnly  = (currentIndex === 1)
            controller.showFavoritesOnly = (currentIndex === 2)
            _compareMode                 = (currentIndex === 3)
            _compareOpened               = _compareOpened || _compareMode
        }

        QGCGroupBoxTab { title: qsTr("Full List") }
        QGCGroupBoxTab { title: qsTr("Modified") }
        QGCGroupBoxTab { title: qsTr("Favorites") }
        QGCGroupBoxTab {
            title:              qsTr("Compare vehicles")
            buttonObjectName:   "parameterEditor_compareTab"
            tabVisible:         _multipleVehicles
        }

        Item {
            Layout.fillWidth:   true
            Layout.fillHeight:  true

            /// Group buttons
            QGCFlickable {
                id :                groupScroll
                width:              ScreenTools.defaultFontPixelWidth * 25
                anchors.top:        parent.top
                anchors.bottom:     parent.bottom
                clip:               true
                pixelAligned:       true
                contentHeight:      groupedViewCategoryColumn.height
                flickableDirection: Flickable.VerticalFlick
                visible:            !_searchFilter && !_compareMode

                ColumnLayout {
                    id:             groupedViewCategoryColumn
                    anchors.left:   parent.left
                    anchors.right:  parent.right
                    spacing:        Math.ceil(ScreenTools.defaultFontPixelHeight * 0.25)

                    Repeater {
                        model: controller.categories

                        Column {
                            Layout.fillWidth:   true
                            spacing:            Math.ceil(ScreenTools.defaultFontPixelHeight * 0.25)


                            SectionHeader {
                                id:             categoryHeader
                                anchors.left:   parent.left
                                anchors.right:  parent.right
                                text:           object.name
                                checked:        object == controller.currentCategory

                                onCheckedChanged: {
                                    if (checked) {
                                        controller.currentCategory  = object
                                    }
                                }
                            }

                            Repeater {
                                model: categoryHeader.checked ? object.groups : 0

                                QGCButton {
                                    width:          ScreenTools.defaultFontPixelWidth * 25
                                    text:           object.name
                                    height:         _rowHeight
                                    checked:        object == controller.currentGroup
                                    autoExclusive:  true

                                    onClicked: {
                                        if (!checked) _rowWidth = 10
                                        checked = true
                                        controller.currentGroup = object
                                    }
                                }
                            }
                        }
                    }
                }
            }

            HorizontalHeaderView {
                id:                 headerView
                anchors.left:       tableView.left
                anchors.right:      tableView.right
                anchors.top:        parent.top
                syncView:           tableView
                clip:               true
                visible:            !_compareMode

                delegate: Rectangle {
                    implicitWidth:  column === 0 ? ScreenTools.implicitCheckBoxHeight + ScreenTools.defaultFontPixelWidth
                                                 : headerLabel.contentWidth + ScreenTools.defaultFontPixelWidth
                    implicitHeight: headerLabel.contentHeight + ScreenTools.defaultFontPixelHeight * 0.5
                    color:          qgcPal.windowCard

                    QGCLabel {
                        id:                     headerLabel
                        anchors.left:           parent.left
                        anchors.leftMargin:     ScreenTools.defaultFontPixelWidth / 2
                        anchors.verticalCenter: parent.verticalCenter
                        text:                   display
                        font.bold:              true
                    }

                    // Top border
                    Rectangle {
                        anchors.top:    parent.top
                        width:          parent.width
                        height:         1
                        color:          qgcPal.borderSubtle
                    }

                    // Left border
                    Rectangle {
                        anchors.left:   parent.left
                        height:         parent.height
                        width:          1
                        color:          qgcPal.borderSubtle
                    }

                    // Right border (last column only)
                    Rectangle {
                        anchors.right:  parent.right
                        height:         parent.height
                        width:          1
                        color:          qgcPal.borderSubtle
                        visible:        column == 3
                    }

                    // Bottom border
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width:          parent.width
                        height:         1
                        color:          qgcPal.borderSubtle
                    }
                }
            }

            TableView {
                id:                 tableView
                anchors.leftMargin: ScreenTools.defaultFontPixelWidth
                anchors.top:        headerView.bottom
                anchors.bottom:     parent.bottom
                anchors.left:       _searchFilter ? parent.left : groupScroll.right
                anchors.right:      parent.right
                columnSpacing:      0
                rowSpacing:         0
                model:              controller.parameters
                contentWidth:       width
                clip:               true
                visible:            !_compareMode

                // Qt is supposed to adjust column widths automatically when larger widths come into view.
                // But it doesn't work. So we have to do it force a layout manually when we scroll.
                Timer {
                    id:             forceLayoutTimer
                    interval:       500
                    repeat:         false
                    onTriggered:    tableView.forceLayout()
                }

                onTopRowChanged: forceLayoutTimer.start()
                onModelChanged: {
                    positionViewAtRow(0, TableView.AlignLeft | TableView.AlignTop)
                    forceLayoutTimer.start()
                }

                delegate: Rectangle {
                    implicitWidth:  column === 0 ? ScreenTools.implicitCheckBoxHeight + ScreenTools.defaultFontPixelWidth
                                                 : column === 1 ? nameRow.implicitWidth + ScreenTools.defaultFontPixelWidth
                                                 : column === 2 ? ScreenTools.defaultFontPixelWidth * 16
                                                                : label.contentWidth + ScreenTools.defaultFontPixelWidth
                    implicitHeight: label.contentHeight + ScreenTools.defaultFontPixelHeight * 0.5
                    color:          row % 2 === 0 ? "transparent" : qgcPal.windowCard
                    clip:           true

                    // Bottom grid line
                    Rectangle {
                        anchors.bottom: parent.bottom
                        width:          parent.width
                        height:         1
                        color:          qgcPal.borderSubtle
                    }

                    // Left grid line
                    Rectangle {
                        anchors.left:   parent.left
                        height:         parent.height
                        width:          1
                        color:          qgcPal.borderSubtle
                    }

                    // Right grid line (last column only)
                    Rectangle {
                        anchors.right:  parent.right
                        height:         parent.height
                        width:          1
                        color:          qgcPal.borderSubtle
                        visible:        column == 3
                    }

                    QGCCheckBox {
                        visible:                column === 0
                        anchors.centerIn:       parent
                        checked:                _root._favorites.indexOf(fact.name) >= 0
                        z:                      1
                        onClicked:              controller.toggleFavorite(fact.name)
                    }

                    Row {
                        id:                     nameRow
                        visible:                column === 1
                        anchors.left:           parent.left
                        anchors.leftMargin:     ScreenTools.defaultFontPixelWidth / 2
                        anchors.verticalCenter: parent.verticalCenter
                        spacing:               lockIcon.visible ? ScreenTools.defaultFontPixelWidth / 3 : 0

                        QGCLabel {
                            text:               column === 1 ? display : ""
                            anchors.verticalCenter: parent.verticalCenter
                        }

                        QGCColoredImage {
                            id:                 lockIcon
                            visible:            fact.readOnly
                            source:             "qrc:/InstrumentValueIcons/lock-closed.svg"
                            color:              qgcPal.textPrimary
                            width:              ScreenTools.defaultFontPixelHeight * 0.8
                            height:             width
                            sourceSize.width:   width
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }

                    QGCLabel {
                        id:                 label
                        visible:            column !== 0 && column !== 1
                        anchors.left:       parent.left
                        anchors.leftMargin: ScreenTools.defaultFontPixelWidth / 2
                        anchors.verticalCenter: parent.verticalCenter
                        width:              column == 2 ? ScreenTools.defaultFontPixelWidth * 15 : implicitWidth
                        text:               column == 2 ? col1String() : display
                        color:              column == 2 && fact.defaultValueAvailable && !fact.valueEqualsDefault ? qgcPal.modifiedParamValue : qgcPal.textPrimary
                        font.bold:          column == 2 && fact.defaultValueAvailable && !fact.valueEqualsDefault
                        maximumLineCount:   1
                        elide:              column == 2 ? Text.ElideRight : Text.ElideNone

                        function col1String() {
                            if (fact.enumStrings.length === 0) {
                                return fact.valueString + " " + fact.units
                            }
                            if (fact.bitmaskStrings.length != 0) {
                                return fact.selectedBitmaskStrings.join(',')
                            }
                            return fact.enumStringValue
                        }
                    }

                    QGCMouseArea {
                        anchors.fill: parent
                        visible:      column !== 0
                        onClicked: mouse => _openEditor(fact)
                    }
                }
            }

            // Built when the tab is first opened, so the other tabs do not pay for it
            Loader {
                anchors.fill:   parent
                active:         _compareOpened
                visible:        _compareMode

                sourceComponent: FleetParameterCompare {
                    sourceVehicle:  controller.vehicle
                    searchText:     _root._searchDisplayText
                    editor:         _root
                }
            }
        }
    }
}
