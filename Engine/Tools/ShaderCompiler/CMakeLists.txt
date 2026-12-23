# blis, the shader compiler (HLSL to BLS), and blsutil, which dumps and compares BLS files; and the Shaders target,
# which builds Engine/Shaders. Nothing of the client depends on any of it.
#
# Part of the main project unless it is configured with -DWOWDECOMP_SHADERS=OFF. On its own, without
# the client or its dependencies:
#   cmake -S Engine/Tools/ShaderCompiler -B <build directory>

cmake_minimum_required(VERSION 3.12)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(ShaderCompiler CXX)
endif ()

if (NOT WIN32)
    message(FATAL_ERROR "The shader compiler is Microsoft's: Windows only.")
endif ()

find_package(Threads REQUIRED)

add_library(ShaderCompilerCore STATIC
    bls.cpp
    bls.h
    compiler.h
    compiler_d3d.cpp
    shader.cpp
    shader.h
)

add_executable(blis
    blis.cpp
)

add_executable(blsutil
    blsutil.cpp
)

target_link_libraries(blis PRIVATE ShaderCompilerCore Threads::Threads)
target_link_libraries(blsutil PRIVATE ShaderCompilerCore)

foreach (target ShaderCompilerCore blis blsutil)
    target_compile_features(${target} PRIVATE cxx_std_17)
    target_compile_definitions(${target} PRIVATE _CRT_SECURE_NO_WARNINGS)
endforeach ()

# The shaders, laid out like the client's data: Shaders/Vertex/<target>/*.bls, Shaders/Pixel/<target>/*.bls and
# Shaders/Effects/*.wfx. To see them in a development client, let WOWDECOMP_SHADER_OUTPUT_DIR be the Shaders directory
# beside its executable (docs/Shaders.md).
get_filename_component(SHADER_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../Shaders ABSOLUTE)
set(WOWDECOMP_SHADER_OUTPUT_DIR ${CMAKE_BINARY_DIR}/Shaders CACHE PATH "Where the Shaders target writes")

file(GLOB_RECURSE SHADER_SOURCES CONFIGURE_DEPENDS ${SHADER_SOURCE_DIR}/*.hlsl ${SHADER_SOURCE_DIR}/*.hlsli)
file(GLOB SHADER_EFFECTS CONFIGURE_DEPENDS ${SHADER_SOURCE_DIR}/Effects/*.wfx)

# The directory is in the stamp's name, so that another directory is written even if no source changed.
string(MD5 SHADER_OUTPUT_HASH "${WOWDECOMP_SHADER_OUTPUT_DIR}")
set(SHADER_STAMP ${CMAKE_CURRENT_BINARY_DIR}/Shaders-${SHADER_OUTPUT_HASH}.stamp)

add_custom_command(
    OUTPUT ${SHADER_STAMP}
    COMMAND blis ${SHADER_SOURCE_DIR}/Vertex -o ${WOWDECOMP_SHADER_OUTPUT_DIR}/Vertex
    COMMAND blis ${SHADER_SOURCE_DIR}/Pixel -o ${WOWDECOMP_SHADER_OUTPUT_DIR}/Pixel
    COMMAND blsutil effects ${SHADER_SOURCE_DIR}/Effects ${WOWDECOMP_SHADER_OUTPUT_DIR}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${WOWDECOMP_SHADER_OUTPUT_DIR}/Effects
    COMMAND ${CMAKE_COMMAND} -E copy ${SHADER_EFFECTS} ${WOWDECOMP_SHADER_OUTPUT_DIR}/Effects
    COMMAND ${CMAKE_COMMAND} -E touch ${SHADER_STAMP}
    DEPENDS blis blsutil ${SHADER_SOURCES} ${SHADER_EFFECTS}
    COMMENT "Compiling the shaders to ${WOWDECOMP_SHADER_OUTPUT_DIR}"
    VERBATIM
)

add_custom_target(Shaders ALL DEPENDS ${SHADER_STAMP} SOURCES ${SHADER_SOURCES} ${SHADER_EFFECTS})
# Only listed for the IDE: Visual Studio would run its own fxc on them.
set_source_files_properties(${SHADER_SOURCES} PROPERTIES VS_TOOL_OVERRIDE "None")

# Optional: the client's own Shaders directory, extracted from its MPQs, to check the built files against.
set(WOWDECOMP_ORIGINAL_SHADERS "" CACHE PATH "The client's extracted Shaders directory, for the ShadersCompare target")

if (WOWDECOMP_ORIGINAL_SHADERS)
    # The instructions differ in many, so what counts is what they compute.
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if (Python3_Interpreter_FOUND)
        set(COMPARE_LOGIC COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/CompareLogic.py $<TARGET_FILE:blsutil> ${WOWDECOMP_ORIGINAL_SHADERS} ${WOWDECOMP_SHADER_OUTPUT_DIR})
    else ()
        message(WARNING "No Python: ShadersCompare only checks the shaders' interfaces, not their results")
    endif ()

    # -b: the client has all its shaders for Shader Model 2, most of which are not restored.
    add_custom_target(ShadersCompare
        COMMAND blsutil compare ${WOWDECOMP_ORIGINAL_SHADERS}/Vertex/vs_3_0 ${WOWDECOMP_SHADER_OUTPUT_DIR}/Vertex/vs_3_0
        COMMAND blsutil compare ${WOWDECOMP_ORIGINAL_SHADERS}/Pixel/ps_3_0 ${WOWDECOMP_SHADER_OUTPUT_DIR}/Pixel/ps_3_0
        COMMAND blsutil compare ${WOWDECOMP_ORIGINAL_SHADERS}/Vertex/vs_2_0 ${WOWDECOMP_SHADER_OUTPUT_DIR}/Vertex/vs_2_0 -b
        COMMAND blsutil compare ${WOWDECOMP_ORIGINAL_SHADERS}/Pixel/ps_2_0 ${WOWDECOMP_SHADER_OUTPUT_DIR}/Pixel/ps_2_0 -b
        ${COMPARE_LOGIC}
        COMMENT "Comparing the shaders with the client's"
        VERBATIM
    )
    add_dependencies(ShadersCompare Shaders)
endif ()

if (COMMAND wowdecomp_ide_layout)
    wowdecomp_ide_layout()
    # It leaves custom targets out.
    set_target_properties(Shaders PROPERTIES FOLDER Engine)
    if (TARGET ShadersCompare)
        set_target_properties(ShadersCompare PROPERTIES FOLDER Engine)
    endif ()
endif ()
source_group(TREE ${SHADER_SOURCE_DIR} FILES ${SHADER_SOURCES} ${SHADER_EFFECTS})
