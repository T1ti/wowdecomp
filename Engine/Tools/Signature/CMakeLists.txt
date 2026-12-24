# Signature: makes the keys and signatures of the files the client checks (Main.cpp). SignatureKey is what the archive
# and patch tools use of it.

add_library(SignatureKey STATIC
    Key.cpp
)

target_include_directories(SignatureKey
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

# Storm initializes its SFile, which is in BlizzardCore: it only links with it.
target_link_libraries(SignatureKey PUBLIC BlizzardCore Storm advapi32)

add_executable(Signature
    EncryptRSA.cpp
    Export.cpp
    GetHash.cpp
    Main.cpp
    MakeClientKeys.cpp
    MakeKey.cpp
    MakePublic.cpp
    Random.cpp
    Sign.cpp
    SignAppend.cpp
    Verify.cpp
    ${CMAKE_SOURCE_DIR}/cmake/utf8.manifest
)

target_link_libraries(Signature PRIVATE SignatureKey)

set_target_properties(Signature PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(Signature PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

wowdecomp_ide_layout()
