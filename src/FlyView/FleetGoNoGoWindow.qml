import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

import QGroundControl
import QGroundControl.Controls

/// Window of its own with the pre-flight checks of every vehicle, one row per vehicle and one cell per check.
/// Opened with mainWindow.showFleetGoNoGo().
Window {
    id: root
    objectName: "fleetGoNoGoWindow"

    /// The main window, to center this one over it when the saved position is not on any screen
    property var hostWindow

    readonly property string _geometryKey: "FleetGoNoGoWindowGeometry"
    readonly property real _margin: ScreenTools.defaultFontPixelWidth
    readonly property real _droneColumnWidth: ScreenTools.defaultFontPixelWidth * 9
    readonly property real _resultColumnWidth: ScreenTools.defaultFontPixelWidth * 11
    readonly property real _cellWidth: ScreenTools.defaultFontPixelWidth * 13
    readonly property var _columns: [
        { key: "link", title: qsTr("Link") },
        { key: "id", title: qsTr("ID") },
        { key: "firmware", title: qsTr("Firmware") },
        { key: "sbc", title: qsTr("SBC") },
        { key: "gps", title: qsTr("GPS") },
        { key: "battery", title: qsTr("Battery") },
        { key: "sensors", title: qsTr("Sensors") },
        { key: "arming", title: qsTr("Arming") },
        { key: "home", title: qsTr("Home") },
        { key: "params", title: qsTr("Params") },
        { key: "fence", title: qsTr("Fence") },
        { key: "rally", title: qsTr("Rally") }
    ]
    readonly property var _thresholds: [
        { name: "linkLossWarnPct", label: qsTr("Link loss warning (%)"), integer: false },
        { name: "linkLossFailPct", label: qsTr("Link loss NO-GO (%)"), integer: false },
        { name: "minSatellites", label: qsTr("GPS satellites for GO"), integer: true },
        { name: "warnSatellites", label: qsTr("GPS satellites for NO-GO below"), integer: true },
        { name: "maxHdop", label: qsTr("HDOP for GO"), integer: false },
        { name: "failHdop", label: qsTr("HDOP for NO-GO above"), integer: false },
        { name: "batteryWarnPct", label: qsTr("Battery warning below (%)"), integer: true },
        { name: "batteryFailPct", label: qsTr("Battery NO-GO below (%)"), integer: true },
        { name: "sbcTemperatureWarnC", label: qsTr("SBC temperature warning (°C)"), integer: false }
    ]

    /// Shows the board and records in the operator log what it found
    function showBoard() {
        if (!visible) {
            _restoreGeometry()
        }
        board.refresh()
        _recordOpening()
        show()
        raise()
        requestActivate()
    }

    function _recordOpening() {
        let noGoIds = []
        for (let row = 0; row < board.rowCount(); row++) {
            const index = board.index(row, 0)
            if (board.data(index, Qt.UserRole + 3) === FleetGoNoGoModel.Result.NoGo) {
                noGoIds.push(board.data(index, Qt.UserRole + 1))
            }
        }
        FleetOperatorLog.recordFromQml("Go/No-Go", noGoIds, _resultName(board.fleetResult))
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

    /// Untranslated, as written to the operator log
    function _resultName(result) {
        switch (result) {
        case FleetGoNoGoModel.Result.Go:
            return "GO"
        case FleetGoNoGoModel.Result.NoGo:
            return "NO-GO"
        case FleetGoNoGoModel.Result.InFlight:
            return "IN FLIGHT"
        }
        return "CHECK"
    }

    function _resultText(result) {
        return result === FleetGoNoGoModel.Result.InFlight ? qsTr("In flight") : _resultName(result)
    }

    function _resultColor(result) {
        switch (result) {
        case FleetGoNoGoModel.Result.Go:
            return qgcPal.colorGreen
        case FleetGoNoGoModel.Result.NoGo:
            return qgcPal.colorRed
        case FleetGoNoGoModel.Result.InFlight:
            return qgcPal.colorBlue
        }
        return qgcPal.colorOrange
    }

    function _stateColor(state) {
        switch (state) {
        case FleetGoNoGoModel.CheckState.Ok:
            return qgcPal.colorGreen
        case FleetGoNoGoModel.CheckState.Warn:
            return qgcPal.colorOrange
        case FleetGoNoGoModel.CheckState.Fail:
            return qgcPal.colorRed
        }
        return qgcPal.colorGrey
    }

    function _stateSymbol(state) {
        switch (state) {
        case FleetGoNoGoModel.CheckState.Ok:
            return "✓"
        case FleetGoNoGoModel.CheckState.Warn:
            return "!"
        case FleetGoNoGoModel.CheckState.Fail:
            return "✕"
        }
        return "—"
    }

    function _stateName(state) {
        switch (state) {
        case FleetGoNoGoModel.CheckState.Ok:
            return qsTr("GO")
        case FleetGoNoGoModel.CheckState.Warn:
            return qsTr("CHECK")
        case FleetGoNoGoModel.CheckState.Fail:
            return qsTr("NO-GO")
        }
        return qsTr("Unknown")
    }

    function _findCheck(checks, key) {
        for (let i = 0; i < checks.length; i++) {
            if (checks[i].key === key) {
                return checks[i]
            }
        }
        return { key: key, state: FleetGoNoGoModel.CheckState.Unknown, text: "", detail: "" }
    }

    function _updatedText() {
        const updated = board.updated
        return updated && !isNaN(updated.getTime()) ? Qt.formatTime(updated, "hh:mm:ss") : "—"
    }

    visible: false
    title: qsTr("Go / No-Go - %1").arg(QGroundControl.appName)
    color: qgcPal.window
    width: ScreenTools.defaultFontPixelWidth * 120
    height: ScreenTools.defaultFontPixelHeight * 26
    minimumWidth: ScreenTools.defaultFontPixelWidth * 60
    minimumHeight: ScreenTools.defaultFontPixelHeight * 14

    onClosing: _saveGeometry()
    onVisibleChanged: {
        if (!visible) {
            _saveGeometry()
        }
    }

    QGCPalette { id: qgcPal }

    FleetGoNoGoModel {
        id: board
        active: root.visible
    }

    QGCPopupDialogFactory {
        id: thresholdsDialogFactory
        dialogComponent: thresholdsDialogComponent
    }

    Component {
        id: thresholdsDialogComponent

        QGCPopupDialog {
            id: thresholdsDialog
            objectName: "fleetGoNoGoThresholdsDialog"
            title: qsTr("Go / No-Go thresholds")
            buttons: Dialog.Save | Dialog.Cancel

            property var _fields: []

            function _updateAcceptButton() {
                acceptButtonEnabled = _fields.every(field => field.acceptableInput)
            }

            onAccepted: {
                for (let i = 0; i < _fields.length; i++) {
                    BeSwarmFleetSettings[_fields[i].settingName] = Number(_fields[i].text)
                }
            }

            ColumnLayout {
                width: ScreenTools.defaultFontPixelWidth * 60
                spacing: ScreenTools.defaultFontPixelHeight / 2

                QGCLabel {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: qgcPal.textSecondary
                    text: qsTr("The limits are kept between runs.")
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: ScreenTools.defaultFontPixelWidth * 2
                    rowSpacing: ScreenTools.defaultFontPixelHeight / 2

                    Repeater {
                        model: root._thresholds

                        Item {
                            id: thresholdItem

                            required property var modelData

                            Layout.columnSpan: 2
                            Layout.fillWidth: true
                            implicitHeight: thresholdRow.implicitHeight

                            RowLayout {
                                id: thresholdRow
                                anchors.left: parent.left
                                anchors.right: parent.right
                                spacing: ScreenTools.defaultFontPixelWidth * 2

                                QGCLabel {
                                    Layout.fillWidth: true
                                    text: thresholdItem.modelData.label
                                }

                                QGCTextField {
                                    id: thresholdField
                                    objectName: thresholdItem.modelData.name + "Field"

                                    readonly property string settingName: thresholdItem.modelData.name

                                    Layout.preferredWidth: ScreenTools.defaultFontPixelWidth * 12
                                    numericValuesOnly: true
                                    text: String(BeSwarmFleetSettings[thresholdItem.modelData.name])
                                    validator: thresholdItem.modelData.integer ? integerValidator : doubleValidator
                                    validationError: !acceptableInput

                                    IntValidator {
                                        id: integerValidator
                                        bottom: 0
                                    }

                                    DoubleValidator {
                                        id: doubleValidator
                                        bottom: 0
                                        notation: DoubleValidator.StandardNotation
                                    }

                                    onAcceptableInputChanged: thresholdsDialog._updateAcceptButton()
                    Component.onCompleted: {
                        thresholdsDialog._fields.push(thresholdField)
                        thresholdsDialog._updateAcceptButton()
                    }
                                }
                            }
                        }
                    }
                }
            }

        }
    }

    Popup {
        id: detailPopup
        objectName: "fleetGoNoGoDetail"

        property int vehicleId: 0
        property string columnTitle: ""
        property var check: ({ state: FleetGoNoGoModel.CheckState.Unknown, text: "", detail: "" })

        function openFor(vehicleId, columnTitle, check, anchorItem) {
            detailPopup.vehicleId = vehicleId
            detailPopup.columnTitle = columnTitle
            detailPopup.check = check
            const point = anchorItem.mapToItem(null, 0, anchorItem.height)
            detailPopup.x = Math.max(0, Math.min(point.x, root.width - width))
            detailPopup.y = Math.min(point.y, root.height - implicitHeight)
            open()
        }

        width: Math.min(ScreenTools.defaultFontPixelWidth * 50, root.width)
        padding: root._margin
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            color: qgcPal.window
            radius: ScreenTools.defaultFontPixelWidth / 2
            border.color: qgcPal.borderSubtle
            border.width: 1
        }

        contentItem: ColumnLayout {
            spacing: ScreenTools.defaultFontPixelHeight / 4

            QGCLabel {
                Layout.fillWidth: true
                font.bold: true
                wrapMode: Text.WordWrap
                text: qsTr("Vehicle %1 · %2").arg(detailPopup.vehicleId).arg(detailPopup.columnTitle)
            }

            QGCLabel {
                Layout.fillWidth: true
                font.bold: true
                color: root._stateColor(detailPopup.check.state)
                text: root._stateSymbol(detailPopup.check.state) + " " + root._stateName(detailPopup.check.state)
                      + (detailPopup.check.text !== "" ? " · " + detailPopup.check.text : "")
            }

            QGCLabel {
                Layout.fillWidth: true
                visible: detailPopup.check.detail !== ""
                wrapMode: Text.WordWrap
                text: detailPopup.check.detail
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root._margin
        spacing: root._margin

        RowLayout {
            objectName: "fleetGoNoGoSummary"
            Layout.fillWidth: true
            spacing: root._margin

            QGCLabel {
                font.bold: true
                text: qsTr("Fleet")
            }

            Rectangle {
                objectName: "fleetGoNoGoFleetResult"
                implicitWidth: fleetResultLabel.implicitWidth + root._margin * 2
                implicitHeight: fleetResultLabel.implicitHeight + root._margin / 2
                radius: height / 2
                color: root._resultColor(board.fleetResult)

                QGCLabel {
                    id: fleetResultLabel
                    anchors.centerIn: parent
                    font.bold: true
                    color: qgcPal.mapWidgetBorderDark
                    text: root._resultText(board.fleetResult)
                }
            }

            QGCLabel {
                color: qgcPal.colorGreen
                text: qsTr("%1 GO").arg(board.goCount)
            }

            QGCLabel {
                color: qgcPal.colorOrange
                text: qsTr("%1 CHECK").arg(board.checkCount)
            }

            QGCLabel {
                color: qgcPal.colorRed
                text: qsTr("%1 NO-GO").arg(board.noGoCount)
            }

            QGCLabel {
                visible: board.inFlightCount > 0
                color: qgcPal.colorBlue
                text: qsTr("%1 in flight").arg(board.inFlightCount)
            }

            Item {
                Layout.fillWidth: true
            }

            QGCLabel {
                color: qgcPal.textSecondary
                text: qsTr("updated %1").arg(root._updatedText())
            }

            QGCButton {
                objectName: "fleetGoNoGoThresholdsButton"
                text: qsTr("Thresholds…")
                onClicked: thresholdsDialogFactory.open()
            }
        }

        Flickable {
            id: tableFlickable
            objectName: "fleetGoNoGoTable"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            contentWidth: tableColumn.width
            contentHeight: height
            clip: true
            flickableDirection: Flickable.HorizontalFlick

            ColumnLayout {
                id: tableColumn
                height: tableFlickable.height
                spacing: root._margin / 2

                RowLayout {
                    spacing: 0

                    QGCLabel {
                        Layout.preferredWidth: root._droneColumnWidth
                        color: qgcPal.textSecondary
                        text: qsTr("Drone")
                    }

                    QGCLabel {
                        Layout.preferredWidth: root._resultColumnWidth
                        color: qgcPal.textSecondary
                        text: qsTr("Result")
                    }

                    Repeater {
                        model: root._columns

                        QGCLabel {
                            required property var modelData

                            Layout.preferredWidth: root._cellWidth
                            color: qgcPal.textSecondary
                            text: modelData.title
                        }
                    }
                }

                QGCListView {
                    id: boardList
                    Layout.fillHeight: true
                    Layout.preferredWidth: root._droneColumnWidth + root._resultColumnWidth + root._cellWidth * root._columns.length
                    clip: true
                    spacing: root._margin / 2
                    model: board

                    delegate: Rectangle {
                        id: boardRow
                        objectName: "fleetGoNoGoRow_" + boardRow.vehicleId

                        required property var model

                        readonly property int vehicleId: boardRow.model.vehicleId
                        readonly property var _color: boardRow.model.color
                        readonly property bool _hasColor: boardRow._color !== null && boardRow._color.valid
                        readonly property int _result: boardRow.model.result
                        readonly property var _checks: boardRow.model.checks

                        width: boardList.width
                        height: ScreenTools.defaultFontPixelHeight * 2.4
                        radius: ScreenTools.defaultFontPixelWidth / 2
                        color: qgcPal.windowCard

                        Rectangle {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            width: ScreenTools.defaultFontPixelWidth * 0.6
                            radius: Math.min(boardRow.radius, width / 2)
                            visible: boardRow._hasColor
                            color: boardRow._hasColor ? boardRow._color : "transparent"
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: ScreenTools.defaultFontPixelWidth
                            spacing: 0

                            QGCLabel {
                                Layout.preferredWidth: root._droneColumnWidth - ScreenTools.defaultFontPixelWidth
                                font.bold: true
                                text: qsTr("V%1").arg(boardRow.vehicleId)
                            }

                            Item {
                                Layout.preferredWidth: root._resultColumnWidth
                                Layout.fillHeight: true

                                Rectangle {
                                    id: resultChip
                                    objectName: "fleetGoNoGoResult_" + boardRow.vehicleId
                                    anchors.verticalCenter: parent.verticalCenter
                                    implicitWidth: resultChipLabel.implicitWidth + root._margin * 2
                                    implicitHeight: resultChipLabel.implicitHeight + root._margin / 2
                                    radius: height / 2
                                    color: root._resultColor(boardRow._result)

                                    QGCLabel {
                                        id: resultChipLabel
                                        anchors.centerIn: parent
                                        font.bold: true
                                        font.pointSize: ScreenTools.smallFontPointSize
                                        color: qgcPal.mapWidgetBorderDark
                                        text: root._resultText(boardRow._result)
                                    }
                                }
                            }

                            Repeater {
                                model: root._columns

                                Item {
                                    id: cell
                                    objectName: "fleetGoNoGoCell_" + boardRow.vehicleId + "_" + cell.modelData.key

                                    required property var modelData

                                    readonly property var _check: root._findCheck(boardRow._checks, cell.modelData.key)
                                    property int checkState: cell._check.state

                                    Layout.preferredWidth: root._cellWidth
                                    Layout.fillHeight: true

                                    RowLayout {
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        spacing: ScreenTools.defaultFontPixelWidth / 2

                                        QGCLabel {
                                            font.bold: true
                                            color: root._stateColor(cell.checkState)
                                            text: root._stateSymbol(cell.checkState)
                                        }

                                        QGCLabel {
                                            Layout.fillWidth: true
                                            elide: Text.ElideRight
                                            font.pointSize: ScreenTools.smallFontPointSize
                                            text: cell._check.text
                                        }
                                    }

                                    QGCMouseArea {
                                        anchors.fill: parent
                                        onClicked: detailPopup.openFor(boardRow.vehicleId, cell.modelData.title, cell._check, cell)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        QGCLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: qgcPal.textSecondary
            text: qsTr("✓ GO · ! CHECK (look before flying) · ✕ NO-GO (do not fly). Click a cell for details.")
        }
    }
}
