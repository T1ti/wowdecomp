file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(LiquidSystem STATIC
    ${PRIVATE_SOURCES}
)

target_include_directories(LiquidSystem
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
