# DbcSql: the client's DBC files to MySQL/MariaDB tables and back (DbcSql.h), linked by the editor, and DbcSqlTool, its
# command line. No MySQL SDK is needed: the client library is loaded when first used (MySqlClient.h). The table
# definitions (DbcSqlTables.generated.cpp) come from Tools/DBSchema/generate_dbc_schema.py.

add_library(DbcSql STATIC
    DbcSql.cpp
    DbcSqlTables.generated.cpp
    MySqlClient.cpp
)

target_include_directories(DbcSql
    PUBLIC
        ${CMAKE_SOURCE_DIR}
)

add_executable(DbcSqlTool
    DbcSqlTool.cpp
)

target_link_libraries(DbcSqlTool PRIVATE DbcSql)

set_target_properties(DbcSqlTool PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin/Win
)

foreach (config ${CMAKE_CONFIGURATION_TYPES} ${CMAKE_BUILD_TYPE})
    string(TOUPPER ${config} config)
    set_target_properties(DbcSqlTool PROPERTIES RUNTIME_OUTPUT_DIRECTORY_${config} ${CMAKE_SOURCE_DIR}/bin/Win)
endforeach ()

wowdecomp_ide_layout()
