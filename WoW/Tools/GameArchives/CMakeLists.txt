# GameArchives: the game's archives, opened in the client's order (GameArchives.h), for the tools that read its files
# through SFile: WowEdit and MakePathing. Built only with WOWDECOMP_TOOL_FEATURES.

add_library(GameArchives STATIC
    GameArchives.cpp
)

target_include_directories(GameArchives
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
