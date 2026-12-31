# A pair with ObjectClient (WoW/Source/CMakeLists.txt).
file(GLOB PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")
# Compiled into Game (Game/CMakeLists.txt).
list(REMOVE_ITEM PRIVATE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/WGUID.cpp)

add_library(Object STATIC
    ${PRIVATE_SOURCES}
)

target_include_directories(Object
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
