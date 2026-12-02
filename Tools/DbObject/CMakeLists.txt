# DbObject: the editor's database object interface (DbObject.h): the tables' columns, a row to load, change and save,
# and the SELECT of a list window (DbQuery.h), over a MySQL/MariaDB connection (Tools/MySqlClient).

add_library(DbObject STATIC
    DbObject.cpp
    DbQuery.cpp
)

target_include_directories(DbObject
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

target_link_libraries(DbObject PUBLIC MySqlClient)

wowdecomp_ide_layout()
