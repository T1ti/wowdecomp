# MySqlClient: a MySQL/MariaDB connection (MySqlClient.h), shared by the DBC import and export (Tools/DbcSql) and the
# editor's database object interface (Tools/DbObject). No MySQL SDK is needed: the client library is loaded when first
# used.

add_library(MySqlClient STATIC
    MySqlClient.cpp
)

target_include_directories(MySqlClient
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

wowdecomp_ide_layout()
