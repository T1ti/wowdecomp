file(GLOB PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

if (WOWDECOMP_ARCH_64)
    file(GLOB PLATFORM_SOURCES CONFIGURE_DEPENDS "Win64/*.cpp")
else ()
    file(GLOB PLATFORM_SOURCES CONFIGURE_DEPENDS "Win32/*.cpp")
endif ()

# The client's objects are compiled once, in two object libraries: WowClientMain (linked into Wow and WowClient), and
# WowClientShared, the client objects with no game in them (the video hardware table, the system message output),
# which the editor links too. An object library adds its objects only to the targets that link it directly.
set(SHARED_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Hardware.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/WowSysMessageOutput.cpp
)
list(REMOVE_ITEM PRIVATE_SOURCES ${SHARED_SOURCES})

add_library(WowClientMain OBJECT ${PRIVATE_SOURCES} ${PLATFORM_SOURCES})
add_library(WowClientShared OBJECT ${SHARED_SOURCES})

target_link_libraries(WowClientShared
    PUBLIC
        Base
        ConsoleBase
        DB
        Gxu
        Os
        Scrn
        Services
        Storm
        Tempest
)

add_executable(Wow WIN32)

if (WOWDECOMP_ARCH_64)
    set(WOW_OUTPUT_NAME Wow64)
else ()
    set(WOW_OUTPUT_NAME Wow32)
endif ()

set_target_properties(Wow PROPERTIES
    OUTPUT_NAME ${WOW_OUTPUT_NAME}
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(Wow PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

target_link_options(Wow PRIVATE "/INCREMENTAL:NO" "/ENTRY:start" "/MAP")

# The engine and client libraries the client objects use; Wow and WowClient get them through WowClientMain.
#
# WoW's libraries are Blizzard's, from 0.5.3's PDB (each function's object and library) and 3.3.5's link order: 3.3.5 links
# the objects of each library in one range, and the ranges in the order of 0.5.3's libraries. Parts of the game are pairs of
# a shared library and the client's: Object / ObjectClient, Game / GameClient, Magic / MagicClient, WorldCommon /
# WorldClient. That the server and the tools linked the shared ones is inferred. A shared library reaches the program
# through free functions the program's own library defines: 0.5.3's Object.lib calls MovementGetGlobals, OnCollideFalling
# and UnitNotifyStopped, which ObjectClient.lib has. WoW/Common is not a library: each library that needs one of its
# sources compiles it.
target_link_libraries(WowClientMain
    PUBLIC
        BLPFile
        Base
        BlizzardCore
        ComSat
        ConsoleBase
        Event
        FFX
        Frame
        FrameScript
        lua
        FrameXML
        Gx
        Gxu
        Images
        Model2
        Os
        Scrn
        Services
        ShaderEffect
        Tempest
        SoundEngine
        SteelseriesMouse
        Storm
        Battlenet
        Component
        Console
        ConsoleDevice
        DB
        DBClient
        Game
        GameClient
        Glue
        LiquidSystem
        Magic
        MagicClient
        Minigame
        NetClient
        Object
        ObjectAlloc
        ObjectClient
        ObjectMgrClient
        SoundInterface
        UIUtil
        Ui
        WorldClient
        WorldCommon
        WowServices
        WowSvcsClient
)

target_link_libraries(Wow
    PRIVATE
        WowClientShared
        WowClientMain
)

wowdecomp_ide_layout()
