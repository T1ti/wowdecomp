# Blip: writes BLP textures (Blip.cpp).

add_executable(Blip
    Blip.cpp
    ${CMAKE_SOURCE_DIR}/cmake/utf8.manifest
)

target_link_libraries(Blip PRIVATE SignatureKey BLPFile Images Tempest Os Base BlizzardCore Storm)

set_target_properties(Blip PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(Blip PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

wowdecomp_ide_layout()
