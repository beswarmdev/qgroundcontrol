# ============================================================================
# Vehicle Module
# Core vehicle state management and MAVLink communication
# ============================================================================

target_sources(
    ${CMAKE_PROJECT_NAME}
    PRIVATE
        Autotune.cpp
        Autotune.h
        BeSwarmFleetSettings.cc
        BeSwarmFleetSettings.h
        FleetCommandController.cc
        FleetCommandController.h
        FleetDuplicateIdDetector.cc
        FleetDuplicateIdDetector.h
        FleetFlightLog.cc
        FleetFlightLog.h
        FleetFlightRecorder.cc
        FleetFlightRecorder.h
        FleetGoNoGoModel.cc
        FleetGoNoGoModel.h
        FleetMessageFilterModel.cc
        FleetMessageFilterModel.h
        FleetMessageModel.cc
        FleetMessageModel.h
        FleetOperatorLog.cc
        FleetOperatorLog.h
        FleetProximityMonitor.cc
        FleetProximityMonitor.h
        FleetRestartController.cc
        FleetRestartController.h
        FleetRtlLayers.cc
        FleetRtlLayers.h
        FTPController.cc
        FTPController.h
        FTPManager.cc
        FTPManager.h
        InitialConnectStateMachine.cc
        InitialConnectStateMachine.h
        MavCommandQueue.cc
        MavCommandQueue.h
        MAVLinkLogManager.cc
        MAVLinkLogManager.h
        MessageIntervalManager.cc
        MessageIntervalManager.h
        MultiVehicleManager.cc
        MultiVehicleManager.h
        RemoteIDManager.cc
        RemoteIDManager.h
        RequestMessageCoordinator.cc
        RequestMessageCoordinator.h
        StandardModes.cc
        StandardModes.h
        TerrainProtocolHandler.cc
        TerrainProtocolHandler.h
        TerrainQueryCoordinator.cc
        TerrainQueryCoordinator.h
        TrajectoryPoints.cc
        TrajectoryPoints.h
        Vehicle.cc
        Vehicle.h
        VehicleLinkManager.cc
        VehicleLinkManager.h
        VehicleObjectAvoidance.cc
        VehicleObjectAvoidance.h
        VehicleReadiness.cc
        VehicleReadiness.h
        VehicleSbc.cc
        VehicleSbc.h
        VehicleSigningController.cc
        VehicleSigningController.h
        VehicleSupports.cc
        VehicleSupports.h
        VehicleTypes.h
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

add_subdirectory(Actuators)
add_subdirectory(ComponentInformation)
add_subdirectory(FactGroups)
add_subdirectory(VehicleSetup)
