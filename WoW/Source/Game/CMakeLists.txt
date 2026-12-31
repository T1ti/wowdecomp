# ShipPath and ValidateName are GameClient's (GameClient/CMakeLists.txt). WGUID: 3.3.5 links it (0x76DC20) between
# GameTime and DeclinedNames, in Game.lib's range.
file(GLOB PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")
list(REMOVE_ITEM PRIVATE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/ShipPath.cpp ${CMAKE_CURRENT_SOURCE_DIR}/ValidateName.cpp)

add_library(Game STATIC
    ${PRIVATE_SOURCES}
    ${CMAKE_SOURCE_DIR}/WoW/Source/Object/WGUID.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/WowTime.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/WowTime.h
)

target_include_directories(Game
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
