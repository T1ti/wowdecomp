# WowEdit64 / WowEdit32: the world editor, an MFC application (Tools/WowEditApp/WowEditApp.h) around the editor core
# (WowEdit/Source/App/WowEditEngine.h). Built only with WOWDECOMP_TOOL_FEATURES. The executable provides its own entry
# point and start-up (WowEdit/Source/App/WowEditStartup.h): it links the engine and the world, not the game.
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

# The engine, then the client libraries the world needs. Not the game: Battlenet, Glue, Magic, Minigame, Net, Object,
# ObjectMgrClient, SoundInterface, Ui, WowServices, WowSvcs, nor the interface engine (Frame, FrameXML). The world calls
# the game through its game services (WoW/Source/WorldClient/WorldGameServices.h), which the editor leaves empty. Game
# stays for the world's shadows and projected textures (Game/GameClient/shadow.cpp, ProjectTex.cpp). Client objects with
# no game in them: the video hardware table (ConsoleDevice) and the system message output (WowClientShared), and the
# free camera, which the linker takes from UIUtil (CSimpleCamera) without CGCamera and the rest of it.
target_link_libraries(WowEditApp
    PRIVATE
        WowEdit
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
        WoWCommon
        Console
        ConsoleDevice
        DB
        Game
        ObjectAlloc
        UIUtil
        WorldClient
        LiquidSystem
        dbghelp
        ${WOWEDITAPP_CRT_LIBRARY}
)

# The crash logger of WowClient (console window and a crash log next to the executable), when it is on.
if (WOWCLIENT_CRASH_LOG)
    target_link_libraries(WowEditApp PRIVATE CrashLog)
endif ()

wowdecomp_ide_layout()
