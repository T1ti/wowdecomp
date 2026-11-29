file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(pcreposix STATIC
    ${PRIVATE_SOURCES}
)

target_include_directories(pcreposix
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(pcreposix
    PRIVATE
        pcre
)

wowdecomp_ide_layout()
