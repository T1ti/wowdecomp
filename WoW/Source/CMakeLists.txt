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
        WoWCommon
        Battlenet
        Console
        ConsoleDevice
        DB
        Game
        Glue
        LiquidSystem
        Magic
        Minigame
        Net
        Object
        ObjectAlloc
        ObjectMgrClient
        SoundInterface
        UIUtil
        Ui
        WorldClient
        WorldCommon
        WowServices
        WowSvcs
)

target_link_libraries(Wow
    PRIVATE
        WowClientShared
        WowClientMain
)

wowdecomp_ide_layout()
