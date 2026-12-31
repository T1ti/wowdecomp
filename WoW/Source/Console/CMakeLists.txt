# ConsoleClient.lib in 0.5.3, whose PDB and 12213's asserts have ConsoleVar, ConsoleCommand and ConsoleDetect here too;
# 3.3.5 links them all in one range (0x763680 to 0x76BA30). The engine's later libraries (FFX, SoundEngine, ComSat) use
# its CVars.
file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(ConsoleClient STATIC
    ${PRIVATE_SOURCES}
)

target_include_directories(ConsoleClient
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(ConsoleClient
    PRIVATE
        freetype
)

wowdecomp_ide_layout()
