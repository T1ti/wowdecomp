# WowEditShaders: the editor's own shaders, built by blis (Engine/Tools/ShaderCompiler) into BLS files like the client's.
# They go to WowEditData beside the editor and not with the client's (the Shaders target): players never get them.
get_target_property(WOWEDIT_DIR WowEditApp RUNTIME_OUTPUT_DIRECTORY)
set(WOWEDIT_SHADER_OUTPUT_DIR ${WOWEDIT_DIR}/WowEditData/Shaders)

file(GLOB WOWEDIT_SHADER_INCLUDES CONFIGURE_DEPENDS Include/*.hlsli)
set(WOWEDIT_SHADER_SOURCES)
set(WOWEDIT_SHADER_STAMPS)

foreach (stage Vertex Pixel)
    file(GLOB sources CONFIGURE_DEPENDS ${stage}/*.hlsl)
    set(stamp ${CMAKE_CURRENT_BINARY_DIR}/${stage}.stamp)
    add_custom_command(
        OUTPUT ${stamp}
        COMMAND blis ${CMAKE_CURRENT_SOURCE_DIR}/${stage} -o ${WOWEDIT_SHADER_OUTPUT_DIR}/${stage}
        COMMAND ${CMAKE_COMMAND} -E touch ${stamp}
        DEPENDS blis ${sources} ${WOWEDIT_SHADER_INCLUDES}
        COMMENT "Compiling the editor's shaders (${stage})"
        VERBATIM
    )
    list(APPEND WOWEDIT_SHADER_SOURCES ${sources})
    list(APPEND WOWEDIT_SHADER_STAMPS ${stamp})
endforeach ()

list(APPEND WOWEDIT_SHADER_SOURCES ${WOWEDIT_SHADER_INCLUDES})
add_custom_target(WowEditShaders DEPENDS ${WOWEDIT_SHADER_STAMPS} SOURCES ${WOWEDIT_SHADER_SOURCES})
add_dependencies(WowEditApp WowEditShaders)

# Only listed for the IDE: Visual Studio would run its own fxc on them.
set_source_files_properties(${WOWEDIT_SHADER_SOURCES} PROPERTIES VS_TOOL_OVERRIDE "None")
set_target_properties(WowEditShaders PROPERTIES FOLDER WowEdit)
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} FILES ${WOWEDIT_SHADER_SOURCES})
