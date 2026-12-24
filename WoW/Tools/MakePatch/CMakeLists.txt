# MakePatch: a directory of data files to a patch archive the client accepts (MakePatch.cpp).

add_executable(MakePatch
    BakedTextures.cpp
    GameFiles.cpp
    MakeSign.cpp
    MakePatch.cpp
    Minimap.cpp
    ${CMAKE_SOURCE_DIR}/cmake/utf8.manifest
)

target_include_directories(MakePatch
    PRIVATE
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(MakePatch PRIVATE Mopaq-API SignatureKey)

set_target_properties(MakePatch PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(MakePatch PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

wowdecomp_ide_layout()
