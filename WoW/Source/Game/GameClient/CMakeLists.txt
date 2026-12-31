# DayNight and LightsAndFog: in GameClient.lib in 0.5.3 too. ValidateName: 12213 builds it as
# Game/GameClient/../ValidateName.cpp. ShipPath: 3.3.5 links it (0x7F7660) at the end of GameClient's range.
file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(GameClient STATIC
    ${PRIVATE_SOURCES}
    ../ShipPath.cpp
    ../ValidateName.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/DayNight.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/LightsAndFog.cpp
)

target_include_directories(GameClient
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(GameClient
    PUBLIC
        pcreposix
        freetype
)

wowdecomp_ide_layout()
