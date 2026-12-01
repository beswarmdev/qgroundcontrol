# ============================================================================
# Fleet View Module
# Fleet status, fleet tools and the summary of fleet flights
# ============================================================================

qt_add_library(FleetViewModule STATIC)

qt_add_qml_module(
    FleetViewModule
    URI QGroundControl.FleetView
    VERSION 1.0
    RESOURCE_PREFIX /qml
    QML_FILES
        FleetFlightStatusPage.qml
        FleetFlightSummaryPage.qml
        FleetSummaryTimeline.qml
        FleetView.qml
    NO_PLUGIN
)
