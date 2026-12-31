# The character components: all of its sources are in WoW/Common. 0.5.3 has them in Component.lib with sources of its own
# (WoW\Source\Component), linked between Glue.lib and Object.lib, as 3.3.5 links these (0x4E6F90 to 0x4F41B0). 3.3.5 links
# TextureCache, 0.5.3's UIUtil.lib, among them.
file(GLOB PRIVATE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/WoW/Common/ComponentCore/*.cpp"
    "${CMAKE_SOURCE_DIR}/WoW/Common/ComponentCore/*.h"
)

add_library(Component STATIC
    ${PRIVATE_SOURCES}
    ${CMAKE_SOURCE_DIR}/WoW/Common/TextureCache.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/TextureCache.h
)

target_include_directories(Component
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
