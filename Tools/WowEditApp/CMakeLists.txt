# WowEdit64 / WowEdit32: the world editor, an MFC application (Tools/WowEditApp/WowEditApp.h) around the editor core
# (WowEdit/Source/App/WowEditEngine.h). Built only with WOWDECOMP_TOOL_FEATURES. The executable provides its own entry
# point, start-up and program-level functions (WowEdit/Source/App/WowEditStartup.h, WowEditClient.cpp) around the
# engine and client libraries.
file(GLOB APP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")

if (WOWDECOMP_ARCH_64)
    set(WOWEDITAPP_OUTPUT_NAME WowEdit64)
else ()
    set(WOWEDITAPP_OUTPUT_NAME WowEdit32)
endif ()

# MFC in a shared DLL: Storm replaces the global operator new and delete (SMem.cpp), which the static MFC library
# defines too.
set(CMAKE_MFC_FLAG 2)

# operator new[] comes from the CRT, which forwards to Storm's operator new (3.3.5: 0x88B05A jmp 0x401010; Storm has no
# new[] of its own). mfc140.dll exports one too, on MFC's heap, while delete[] stays Storm's: name the CRT import
# library explicitly, last: after Storm, which keeps new, delete and delete[], and before mfc140.lib, which MFC's
# headers add as a default library.
set(WOWEDITAPP_CRT_LIBRARY $<IF:$<CONFIG:Debug>,msvcrtd,msvcrt>)

add_executable(WowEditApp WIN32
    ${APP_SOURCES}
    WowEdit.rc
)

target_compile_definitions(WowEditApp PRIVATE _AFXDLL)

set_target_properties(WowEditApp PROPERTIES
    OUTPUT_NAME ${WOWEDITAPP_OUTPUT_NAME}
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(WowEditApp PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

target_include_directories(WowEditApp
    PRIVATE
        ${CMAKE_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_options(WowEditApp PRIVATE "/INCREMENTAL:NO" "/ENTRY:start" "/MAP")

# The engine and the client libraries, as Blizzard's tools linked them: the 0.5.3 client's PDB shows each part of the
# game split into a shared library and a client one (WorldCommon / WorldClient, Object / ObjectClient, Game /
# GameClient, Magic / MagicClient, DBClient...), the libraries a tool on the same engine links. WorldClient calls the
# game libraries directly (the object manager, the units, the world frame, the sound interface), so the editor links
# them; the linker takes from them only what is reached. What the client's own executable defines (Client.cpp,
# LoadingScreen.cpp, the bot check: not in a library) the editor defines itself (WowEdit/Source/App/WowEditClient.cpp).
# WowClientShared: the client objects the editor shares (the video hardware table, the system message output).
target_link_libraries(WowEditApp
    PRIVATE
        WowEdit
        GameArchives
        DbcSql
        DbObject
        WowClientShared
        BLPFile
        Base
        BlizzardCore
        ConsoleBase
        Event
        FrameScript
        lua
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
        Storm
        ComSat
        FFX
        Frame
        FrameXML
        SteelseriesMouse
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
        dbghelp
        ${WOWEDITAPP_CRT_LIBRARY}
)

# The crash logger of WowClient (console window and a crash log next to the executable), when it is on.
if (WOWCLIENT_CRASH_LOG)
    target_link_libraries(WowEditApp PRIVATE CrashLog)
endif ()

wowdecomp_ide_layout()
