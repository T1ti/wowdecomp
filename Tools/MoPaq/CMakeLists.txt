# The MoPaQ library, which writes MPQ archives (h/mpqapi.h), and mopaq, its command line (mopaq). The targets have the
# original's names.

add_library(Mopaq-API STATIC
    src/encrypt.cpp
    src/MPQAPI.cpp
    src/sign.cpp
)

target_include_directories(Mopaq-API
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(Mopaq-API PUBLIC SignatureKey Storm)

add_executable(Mopaq-Exe
    mopaq/fflags.cpp
    mopaq/input.cpp
    mopaq/mopaq.cpp
    ${CMAKE_SOURCE_DIR}/cmake/utf8.manifest
)

target_link_libraries(Mopaq-Exe PRIVATE Mopaq-API)

set_target_properties(Mopaq-Exe PROPERTIES
    OUTPUT_NAME mopaq
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(Mopaq-Exe PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

wowdecomp_ide_layout()
