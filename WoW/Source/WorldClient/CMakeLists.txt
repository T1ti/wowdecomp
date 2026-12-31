# AaBsp: in WorldClient.lib in 0.5.3 too; 3.3.5 links it (0x79ADC0) between WorldScene and MapWater. AaBspBuild (the rest of
# 0.5.3's AaBsp.cpp) and IffFile are tool features.
file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(WorldClient STATIC
    ${PRIVATE_SOURCES}
    ${CMAKE_SOURCE_DIR}/WoW/Common/AaBsp.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/AaBsp.h
    ${CMAKE_SOURCE_DIR}/WoW/Common/AaBspBuild.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/IffFile.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/IffFile.h
    ${CMAKE_SOURCE_DIR}/WoW/Common/MapDefs.h
    ${CMAKE_SOURCE_DIR}/WoW/Common/PathingDefs.h
    ${CMAKE_SOURCE_DIR}/WoW/Common/Types.h
)

target_include_directories(WorldClient
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
