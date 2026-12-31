# The records of the client databases. 0.5.3 had them in DBClient.lib (DB\DBClient\AutoCode); 3.3.5 links them
# (0x8A65D0 to 0x8BE1A0) far from DBClient's objects (0x6337A0), next to LiquidSystem and Battlenet: a library of their own.
# Its name is inferred from DB/WowClientDB.h.
file(GLOB PRIVATE_SOURCES CONFIGURE_DEPENDS "*.cpp" "Rec/*.cpp")

add_library(DB STATIC
    ${PRIVATE_SOURCES}
)

target_include_directories(DB
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
