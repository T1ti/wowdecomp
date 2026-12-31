# MakePathing: the pathing files (PM4) of a map from the client's files (MakePathing.cpp).

add_executable(MakePathing
    MakePathing.cpp
    PathArea.cpp
    PathBuildings.cpp
    PathConfig.cpp
    PathContacts.cpp
    PathData.cpp
    PathFile.cpp
    PathFloor.cpp
    PathFloorLinks.cpp
    PathFloorList.cpp
    PathFloorTree.cpp
    PathInputs.cpp
    PathMap.cpp
    PathMapObj.cpp
    PathModel.cpp
    PathObjectDef.cpp
    PathPolygon.cpp
    PathResources.cpp
    PathSight.cpp
    PathTerrain.cpp
    PathTile.cpp
    PathVertexPool.cpp
    ${CMAKE_SOURCE_DIR}/cmake/utf8.manifest
)

target_include_directories(MakePathing
    PRIVATE
        ${CMAKE_SOURCE_DIR}
)

# The files' last bits are part of the result: every operation rounded as it is written, in SSE (PathPolygon.h)
target_compile_options(MakePathing PRIVATE /fp:precise)

target_link_libraries(MakePathing PRIVATE GameArchives WorldClient WorldCommon WoWCommon DB Tempest Os Base BlizzardCore Storm)

set_target_properties(MakePathing PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(MakePathing PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

wowdecomp_ide_layout()
