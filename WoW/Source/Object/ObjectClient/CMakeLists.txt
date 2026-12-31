# GameObjectDefs: in ObjectClient.lib in 0.5.3 too. Lightning: inferred, 3.3.5 links it (0x9A8CB0) after the late objects
# of the libraries before ObjectClient and before those of Magic.
file(GLOB_RECURSE PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_library(ObjectClient STATIC
    ${PRIVATE_SOURCES}
    ${CMAKE_SOURCE_DIR}/WoW/Common/GameObjectDefs.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/ItemTypes.h
    ${CMAKE_SOURCE_DIR}/WoW/Common/Lightning.cpp
    ${CMAKE_SOURCE_DIR}/WoW/Common/Lightning.h
)

target_include_directories(ObjectClient
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
