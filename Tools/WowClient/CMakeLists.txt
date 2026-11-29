if (WOWDECOMP_ARCH_64)
    set(WOWCLIENT_OUTPUT_NAME WowClient64)
else ()
    set(WOWCLIENT_OUTPUT_NAME WowClient32)
endif ()

set(WOWCLIENT_OUTPUT_OVERRIDE "" CACHE STRING "WowClient executable name instead of WowClient64/WowClient32 (re/tools/build sets Waystone / WaystoneDev)")
if (WOWCLIENT_OUTPUT_OVERRIDE)
    set(WOWCLIENT_OUTPUT_NAME ${WOWCLIENT_OUTPUT_OVERRIDE})
endif ()

option(WOWCLIENT_CRASH_LOG "Crash logger with console window and WowClient_crash.log (re/tools/build release mode turns it off)" ON)
if (WOWCLIENT_CRASH_LOG)
    # An object library, so the editor (Tools/WowEditApp) links the same crash logger.
    add_library(CrashLog OBJECT crash_log.cpp)
endif ()

# The client's objects come from WowClientMain and WowClientShared (WoW/Source/CMakeLists.txt).
add_executable(WowClient WIN32)

set_target_properties(WowClient PROPERTIES
    OUTPUT_NAME ${WOWCLIENT_OUTPUT_NAME}
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(WowClient PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

target_link_options(WowClient PRIVATE "/INCREMENTAL:NO" "/ENTRY:start")

target_link_libraries(WowClient
    PRIVATE
        WowClientShared
        WowClientMain
        dbghelp
)

if (WOWCLIENT_CRASH_LOG)
    target_link_libraries(WowClient PRIVATE CrashLog)
endif ()

wowdecomp_ide_layout()
