file(GLOB PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

if (WOWDECOMP_ARCH_64)
    file(GLOB PLATFORM_SOURCES CONFIGURE_DEPENDS "Win64/*.cpp")
else ()
    file(GLOB PLATFORM_SOURCES CONFIGURE_DEPENDS "Win32/*.cpp")
endif ()

# The objects of the client's executable, which are in no library in 0.5.3 and first in 3.3.5's link order (0x401000 to
# 0x40B7F0): compiled once, for Wow and WowClient.
add_library(WowClientMain OBJECT ${PRIVATE_SOURCES} ${PLATFORM_SOURCES})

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
# WorldClient. A shared library reaches the program through free functions the program's own library defines: 0.5.3's
# Object.lib calls MovementGetGlobals, OnCollideFalling and UnitNotifyStopped, which ObjectClient.lib has. WoW/Common is
# not a library: each library that needs one of its sources compiles it.
#
# The world server was almost certainly built from the same shared sources, not only the same headers (no server file is
# known; this is the evidence in the clients):
# - 0.9.1's CMovement (Movement.obj, in the shared Object.lib in 0.5.3) asserts
#   "!m_moveQueue.HasEntries() || !MovementIsWorldServer()". MovementIsWorldServer is one of those free functions: the
#   client's, in ObjectClient.lib (Movement_C.obj), only returns 0. The server's presumably returns 1.
# - 0.5.3's Object.lib has CMovement functions that no code of the client calls directly: GetHandoffData, PutHandoffData,
#   SetServerInitData, OnStuckServer, OnCollideRedirServer.
# - The classes are pairs as the libraries are: the shared CGUnit, and CGUnit_C of the client.
# Inferred: libraries of the server next to the client's (an ObjectServer for ObjectClient), and that the tools linked the
# shared ones. Not known: whether the server was in the client's workspace or had its own.
#
# So what both programs need (object fields, packets, spell data and rules) goes in the shared folder, and what only the
# client does goes in the client's. A shared file should not include a header of a client folder; some here still do.
target_link_libraries(WowClientMain
    PUBLIC
        BLPFile
        Base
        BlizzardCore
        ComSat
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
        ConsoleClient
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
        WowClientMain
)

wowdecomp_ide_layout()
