cmake_minimum_required(VERSION 3.10)

if (${CMAKE_SOURCE_DIR} STREQUAL ${CMAKE_BINARY_DIR})
    message(FATAL_ERROR
        "In-source builds not allowed.
        Please make a new directory (called a build directory) and run CMake from there.
        You may need to remove CMakeCache.txt."
    )
endif ()

project(wowdecomp CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (NOT CMAKE_SYSTEM_NAME MATCHES "Windows")
    message(FATAL_ERROR "wowdecomp targets Windows only.")
endif ()

# x64 is the target. Win32 stays buildable: it is the configuration whose struct layouts can be
# checked against Wow.exe 3.3.5a (12340).
if (CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(WOWDECOMP_ARCH_64 1)
    add_compile_definitions(WOWDECOMP_ARCH_64=1)
elseif (CMAKE_SIZEOF_VOID_P EQUAL 4)
    set(WOWDECOMP_ARCH_32 1)
    add_compile_definitions(WOWDECOMP_ARCH_32=1)
    # x87 floating point like the VS2005 original; keeps Win32 code comparable with the binary (re/tools/verify.py).
    if (MSVC)
        add_compile_options(/arch:IA32 /fp:fast)
    endif ()
    # 32-bit time_t like the original build: time/localtime/mktime resolve to _time32/_localtime32/_mktime32.
    add_compile_definitions(_USE_32BIT_TIME_T)
else ()
    message(FATAL_ERROR "Unsupported pointer size.")
endif ()

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

add_compile_definitions(
    WIN32
    _WINDOWS
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    _CRT_SECURE_NO_WARNINGS
)

# Off by default: the client checks MPQ file MD5s (signaturefile) and GlueXML/FrameXML/AddOn .toc.sig files like the
# original. ON accepts unsigned or modified game data and interface files.
option(WOWDECOMP_DISABLE_SIGNATURE_CHECKS "Skip MPQ file signature and .toc signature checks" OFF)
if (WOWDECOMP_DISABLE_SIGNATURE_CHECKS)
    add_compile_definitions(DISABLE_SIGNATURE_CHECKS=1)
endif ()

# Off by default: debug features (0.5.3 debug commands, CVars and render modes stripped from the 3.3.5 release build)
# are compiled only when ON, and the console is then always available (no -console argument needed).
# The release build stays identical to the original.
option(WOWDECOMP_DEBUG_FEATURES "Build the debug-feature shells stripped from the release client" OFF)
if (WOWDECOMP_DEBUG_FEATURES)
    add_compile_definitions(WOWDECOMP_DEBUG_FEATURES=1)
endif ()

# Off by default: tool features (the art-tool and editor code the engine shared with Blizzard's internal tools and
# that the retail branches compiled out: the OsGui Win32 control toolkit, the M2/skin and WMO writers, the CAaBsp
# tree builder, the Gxu debug-draw module, and the WowEdit/ editor library). Shells and restorations live behind
# #ifdef WOWDECOMP_TOOL_FEATURES.
option(WOWDECOMP_TOOL_FEATURES "Build the tool/editor code shells stripped from the release client" OFF)
if (WOWDECOMP_TOOL_FEATURES)
    add_compile_definitions(WOWDECOMP_TOOL_FEATURES=1)
endif ()

# The options are global compile definitions: in a tree with any of them ON, the game client (Wow, WowClient) is built
# with the matching hooks too (inactive unless used, but compiled in). A client faithful to the release, with no tool
# or debug code, comes from a build tree with them all OFF; build the editor in a tree of its own.
if (WOWDECOMP_TOOL_FEATURES OR WOWDECOMP_DEBUG_FEATURES)
    message(STATUS "wowdecomp: tool or debug features ON; this tree's game client is not the release one (use a tree with them OFF)")
endif ()

# Off by default: the debug assertions found in the 3.3.5.12213 Mac build (SErrDisplayError with
# STORM_ERROR_ASSERTION). The 3.3.5a Windows release compiled them out; ON restores them (STORM_ASSERT).
option(WOWDECOMP_ASSERTIONS "Build the debug assertions compiled out of the release client" OFF)
if (WOWDECOMP_ASSERTIONS)
    add_compile_definitions(WOWDECOMP_ASSERTIONS=1)
endif ()

# On by default on Windows, whose shader compiler it needs: blis and the Shaders target, which builds Engine/Shaders
# into the client's BLS files. The client does not depend on either: it loads the shaders of its MPQs. They also build
# on their own, without this project (Engine/Tools/ShaderCompiler/CMakeLists.txt).
set(WOWDECOMP_SHADERS_DEFAULT OFF)
if (WIN32)
    set(WOWDECOMP_SHADERS_DEFAULT ON)
endif ()
option(WOWDECOMP_SHADERS "Build the shader compiler and the shader sources" ${WOWDECOMP_SHADERS_DEFAULT})

# On by default on Windows: the tools that make archives, keys and signed patches (docs/Deployment.md). They link Storm;
# the client does not depend on them.
option(WOWDECOMP_DEPLOY_TOOLS "Build mopaq, Signature, Blip and MakePatch" ${WOWDECOMP_SHADERS_DEFAULT})

# Empty by default: the client has Blizzard's public keys, and only takes the interface and the list of files
# (signaturefile) that Blizzard signed. A directory made by "Signature MakeClientKeys" gives it that one's instead, for
# data signed with MakePatch -k.
set(WOWDECOMP_SIGNING_KEYS "" CACHE PATH "Directory of the client's own signing keys (SigningKeys.h)")
if (WOWDECOMP_SIGNING_KEYS)
    if (NOT EXISTS "${WOWDECOMP_SIGNING_KEYS}/SigningKeys.h")
        message(FATAL_ERROR "WOWDECOMP_SIGNING_KEYS: no SigningKeys.h in ${WOWDECOMP_SIGNING_KEYS}; Signature MakeClientKeys makes it")
    endif ()
    add_compile_definitions(WOWDECOMP_SIGNING_KEYS=1)
    include_directories(${WOWDECOMP_SIGNING_KEYS})
endif ()

# Game identity (build 12340, version 3.3.5, client name) lives in GameVersion.h at the repository root.
# WaystoneVersion.h is regenerated from git on every build; the login screen shows its build number.
set(WAYSTONE_VERSION_HEADER ${CMAKE_BINARY_DIR}/generated/WaystoneVersion.h)
add_custom_target(WaystoneVersion
    COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -DOUTPUT=${WAYSTONE_VERSION_HEADER} -P ${CMAKE_SOURCE_DIR}/cmake/GenerateWaystoneVersion.cmake
    BYPRODUCTS ${WAYSTONE_VERSION_HEADER}
    VERBATIM
)
include_directories(${CMAKE_BINARY_DIR}/generated)

# Visual Studio: projects go in solution folders after their top-level source directory, and every CMakeLists.txt
# below ends with wowdecomp_ide_layout() (filters that follow the folders, headers listed in the projects).
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_property(TARGET WaystoneVersion PROPERTY FOLDER CMakePredefinedTargets)
include(${CMAKE_SOURCE_DIR}/cmake/IdeLayout.cmake)

# Third-party code is linked, not decompiled, for now.
if (EXISTS ${CMAKE_SOURCE_DIR}/ThirdParty/CMakeLists.txt)
    add_subdirectory(ThirdParty)
endif ()

add_subdirectory(Engine/Source/BLPFile)
add_subdirectory(Engine/Source/Base)
add_subdirectory(Engine/Source/BlizzardCore)
add_subdirectory(Engine/Source/ComSat)
add_subdirectory(Engine/Source/Event)
add_subdirectory(Engine/Source/FFX)
add_subdirectory(Engine/Source/Frame)
add_subdirectory(Engine/Source/FrameScript)
add_subdirectory(Engine/Source/FrameXML)
add_subdirectory(Engine/Source/Gx)
add_subdirectory(Engine/Source/Gxu)
add_subdirectory(Engine/Source/Images)
add_subdirectory(Engine/Source/jpeg)
add_subdirectory(Engine/Source/lua-5.1)
add_subdirectory(Engine/Source/Model2)
add_subdirectory(Engine/Source/Os)
add_subdirectory(Engine/Source/pcre)
add_subdirectory(Engine/Source/Scrn)
add_subdirectory(Engine/Source/Services)
add_subdirectory(Engine/Source/ShaderEffect)
add_subdirectory(Engine/Source/SoundEngine)
add_subdirectory(Engine/Source/SteelseriesMouse)
add_subdirectory(Engine/Source/Storm)
add_subdirectory(Engine/Source/Tempest)
add_subdirectory(WoW/Source/Battlenet)
add_subdirectory(WoW/Source/Component)
add_subdirectory(WoW/Source/Console)
add_subdirectory(WoW/Source/DB)
add_subdirectory(WoW/Source/DB/DBClient)
add_subdirectory(WoW/Source/Game)
add_subdirectory(WoW/Source/Game/GameClient)
add_subdirectory(WoW/Source/Glue)
add_subdirectory(WoW/Source/Magic)
add_subdirectory(WoW/Source/Magic/MagicClient)
add_subdirectory(WoW/Source/LiquidSystem)
add_subdirectory(WoW/Source/Minigame)
add_subdirectory(WoW/Source/Net)
add_subdirectory(WoW/Source/Object)
add_subdirectory(WoW/Source/Object/ObjectClient)
add_subdirectory(WoW/Source/ObjectAlloc)
add_subdirectory(WoW/Source/ObjectMgrClient)
add_subdirectory(WoW/Source/SoundInterface)
add_subdirectory(WoW/Source/UIUtil)
add_subdirectory(WoW/Source/Ui)
add_subdirectory(WoW/Source/WorldClient)
add_subdirectory(WoW/Source/WorldCommon)
add_subdirectory(WoW/Source/WowServices)
add_subdirectory(WoW/Source/WowSvcs)
add_subdirectory(WoW/Source)
if (WOWDECOMP_TOOL_FEATURES)
    add_subdirectory(WowEdit)
endif ()
if (WIN32)
    add_subdirectory(Tools/WowClient)
endif ()
if (WIN32 AND WOWDECOMP_TOOL_FEATURES)
    add_subdirectory(WoW/Tools/GameArchives)
    # Its results hang on SSE arithmetic (WoW/Tools/MakePathing/PathPolygon.h).
    if (WOWDECOMP_ARCH_64)
        add_subdirectory(WoW/Tools/MakePathing)
    endif ()
    add_subdirectory(Tools/MySqlClient)
    add_subdirectory(Tools/DbcSql)
    add_subdirectory(Tools/DbObject)
    add_subdirectory(Tools/WowEditApp)
endif ()
if (WOWDECOMP_SHADERS)
    add_subdirectory(Engine/Tools/ShaderCompiler)
endif ()
if (WOWDECOMP_DEPLOY_TOOLS)
    add_subdirectory(Engine/Tools/Signature)
    add_subdirectory(Engine/Tools/Blip)
    add_subdirectory(Tools/MoPaq)
    add_subdirectory(WoW/Tools/MakePatch)
endif ()
if (TARGET WowEditApp)
    # The programs its windows run, next to it (Tools/WowEditApp/ToolRunDlg.h): their commands are grayed without them.
    foreach (tool MakePathing MakePatch)
        if (TARGET ${tool})
            add_dependencies(WowEditApp ${tool})
        endif ()
    endforeach ()
    if (WOWDECOMP_SHADERS)
        add_subdirectory(WowEdit/Shaders)
    else ()
        message(WARNING "WOWDECOMP_SHADERS is off: the editor's shaders are not built, and it has no grid, brush or overlays")
    endif ()
endif ()
if (WOWDECOMP_ARCH_64)
    add_subdirectory(Tools/XvidDecoder)
endif ()

add_dependencies(Glue WaystoneVersion)
add_dependencies(Ui WaystoneVersion)

# WowEditApp has its own resource script (Tools/WowEditApp/WowEdit.rc), which declares this icon too: icon images
# from two scripts would collide.
foreach (target Wow WowClient MapViewer M2Viewer GxTest MpqTest BlpTest DbcTest AssetCheck)
    if (TARGET ${target})
        target_sources(${target} PRIVATE ${CMAKE_SOURCE_DIR}/waystone.rc)
    endif ()
endforeach ()

# Repository-root headers go with the client executable.
if (TARGET Wow)
    target_sources(Wow PRIVATE ${CMAKE_SOURCE_DIR}/GameVersion.h)
endif ()

# Visual Studio: WowClient is the startup project (F5 builds and launches it), run from its output directory like
# launching the exe directly.
if (TARGET WowClient)
    set_property(DIRECTORY ${CMAKE_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT WowClient)
    set_property(TARGET WowClient PROPERTY VS_DEBUGGER_WORKING_DIRECTORY $<TARGET_FILE_DIR:WowClient>)
endif ()
