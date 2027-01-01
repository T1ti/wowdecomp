# A pair with MagicClient (WoW/Source/CMakeLists.txt).
file(GLOB PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(Magic STATIC
    ${PRIVATE_SOURCES}
)

target_include_directories(Magic
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
