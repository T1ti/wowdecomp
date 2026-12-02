// WowEdit.rc resource ids.
//
// The editor's commands are handled by its tools and view settings (EditTools.h), which take the view toggles
// (ID_VIEW_GRID..ID_VIEW_MARKERS, then ID_VIEW_SUN..ID_VIEW_PERF_DISPLAY) and the times of day as id ranges. Undo, redo, cut, copy and paste use the standard
// MFC ids (ID_EDIT_*). The control bar ids are in the frame's control bar range
// (AFX_IDW_CONTROLBAR_FIRST..LAST), which CFrameWnd::OnBarCheck needs to show and hide them from the View menu.
//
// The ID_PENDING_* commands are the buttons and menu items of Blizzard's WoWEdit that this editor does not have yet:
// they have a prompt and a tooltip but no handler, so MFC shows them disabled.

#define IDR_MAINFRAME                   128
#define IDB_TOOLBAR_ICONS               129
#define IDD_ABOUTBOX                    100
#define IDD_WORLD_TOOL                  130
#define IDD_TERRAIN_TOOL                132
#define IDD_DISTANCE_BAR                133
#define IDD_PROJECT_SETTINGS            134
#define IDD_PLACEMENT_PREVIEW           135

#define IDC_MAP_LIST                    1000
#define IDC_BRUSH_MODES                 1001
#define IDC_BRUSH_STRENGTH_PRESSURE     1002
#define IDC_BRUSH_STRENGTH              1003
#define IDC_BRUSH_SIZE_PRESSURE         1004
#define IDC_BRUSH_SIZE                  1005
#define IDC_BRUSH_SIZE_VALUE            1006
#define IDC_BRUSH_FALLOFF_PRESSURE      1007
#define IDC_BRUSH_FALLOFF               1008
#define IDC_DISTANCE_TEXT0              1010
#define IDC_DISTANCE_TEXT1              1011
#define IDC_DISTANCE_TEXT2              1012
#define IDC_DISTANCE_TEXT3              1013
#define IDC_QUALITY_TEXT                1014
#define IDC_DISTANCE_SLIDER0            1020
#define IDC_DISTANCE_SLIDER1            1021
#define IDC_DISTANCE_SLIDER2            1022
#define IDC_DISTANCE_SLIDER3            1023
#define IDC_QUALITY_SLIDER              1024
#define IDC_WHOLE_TILES                 1030
#define IDC_TERRAIN_TILES               1031
#define IDC_TERRAIN_TILES_TEXT          1032
#define IDC_DOODAD_DISTANCE             1033
#define IDC_DOODAD_DISTANCE_TEXT        1034
#define IDC_OBJECT_VIEW_DISTANCE        1035
#define IDC_OBJECT_VIEW_DISTANCE_TEXT   1036
#define IDC_DATA_PATH                   1039
#define IDC_DATA_PATH_BROWSE            1040
#define IDC_PROJECT_PATH                1041
#define IDC_PROJECT_PATH_BROWSE         1042
#define IDC_PATHS_NOTE                  1043
#define IDC_TERRAIN_OCCLUSION           1044
#define IDC_TEXTURE_LIMIT               1045
#define IDC_PREVIEW_LABEL               1046
#define IDC_PREVIEW_ASSET               1047
#define IDC_LIVE_RELOAD                 1049
// Project Settings: the page tabs, then the Database page's controls (IDC_DATABASE_FIRST..IDC_DATABASE_LAST,
// shown with its tab). Each database's fields follow its HOST id in DATABASEFIELD order (ProjectSettingsDlg.cpp).
#define IDC_SETTINGS_TABS               1099
#define IDC_DATABASE_FIRST              1100
#define IDC_DATA_SOURCE_GROUP           1100
#define IDC_DBC_GROUP                   1101
#define IDC_EMULATOR_GROUP              1102
#define IDC_DATA_SOURCE_FILES           1103
#define IDC_DATA_SOURCE_DATABASE        1104
#define IDC_DBC_HOST                    1110
#define IDC_DBC_PORT                    1111
#define IDC_DBC_NAME                    1112
#define IDC_DBC_USER                    1113
#define IDC_DBC_PASSWORD                1114
#define IDC_DBC_HOST_LABEL              1115
#define IDC_DBC_PORT_LABEL              1116
#define IDC_DBC_NAME_LABEL              1117
#define IDC_DBC_USER_LABEL              1118
#define IDC_DBC_PASSWORD_LABEL          1119
#define IDC_EMULATOR_HOST               1120
#define IDC_EMULATOR_PORT               1121
#define IDC_EMULATOR_NAME               1122
#define IDC_EMULATOR_USER               1123
#define IDC_EMULATOR_PASSWORD           1124
#define IDC_EMULATOR_HOST_LABEL         1125
#define IDC_EMULATOR_PORT_LABEL         1126
#define IDC_EMULATOR_NAME_LABEL         1127
#define IDC_EMULATOR_USER_LABEL         1128
#define IDC_EMULATOR_PASSWORD_LABEL     1129
#define IDC_DBC_TEST                    1130
#define IDC_DBC_STATUS                  1131
#define IDC_EMULATOR_TEST               1132
#define IDC_EMULATOR_STATUS             1133
#define IDC_CLIENT_LIBRARY_LABEL        1134
#define IDC_CLIENT_LIBRARY              1135
#define IDC_CLIENT_LIBRARY_BROWSE       1136
#define IDC_DBC_TABLES_GROUP            1137
#define IDC_DBC_IMPORT                  1138
#define IDC_DBC_EXPORT                  1139
#define IDC_DBC_TABLES_STATUS           1140
#define IDC_DBC_FAST_IMPORT             1141
#define IDC_DATABASE_LAST               1141
// The first-start database prompt (DatabaseDlgs.h).
#define IDD_DATABASE_SETUP              136
#define IDC_SETUP_TEXT                  1150
#define IDC_SETUP_DATABASES             1151
#define IDC_SETUP_FILES                 1152
// The DBC import/export window (DatabaseDlgs.h).
#define IDD_DBC_TRANSFER                137
#define IDC_TRANSFER_TEXT               1160
#define IDC_TRANSFER_PROGRESS           1161
#define IDC_TRANSFER_LOG                1162
// The list windows (DbListDlg.h): the shared controls, then the ones a table's list adds at run time (its filters,
// IDC_LIST_CUSTOM_FIRST..LAST; its helper buttons, IDC_LIST_HELPER_FIRST..LAST).
#define IDD_DB_LIST                     138
#define IDC_LIST_FILTER_LABEL           1200
#define IDC_LIST_FILTER                 1201
#define IDC_LIST_ID_LABEL               1202
#define IDC_LIST_ID                     1203
#define IDC_LIST_CLEAR                  1204
#define IDC_LIST_IDS_ONLY               1205
#define IDC_LIST_MODIFIED_LABEL         1206
#define IDC_LIST_MODIFIED               1207
#define IDC_LIST_FLAG_FILTER            1208
#define IDC_LIST_SQL_WHERE              1209
#define IDC_LIST_APPLY                  1210
#define IDC_LIST_ROWS                   1211
#define IDC_LIST_STATUS                 1212
#define IDC_LIST_ADD                    1213
#define IDC_LIST_EDIT                   1214
#define IDC_LIST_COPY                   1215
#define IDC_LIST_DELETE                 1216
#define IDC_LIST_EXPORT                 1217
#define IDC_LIST_IMPORT                 1218
#define IDC_LIST_PREVIEW_LABEL          1219
#define IDC_LIST_PREVIEW                1220
#define IDC_LIST_SELECTING              1221
#define IDC_LIST_HISTORY                1222
#define IDC_LIST_VALIDATE               1223
#define IDC_LIST_SELECT_NONE            1224
#define IDC_LIST_SELECT                 1225
#define IDC_LIST_CUSTOM_FIRST           1300
#define IDC_LIST_CUSTOM_LAST            1339
#define IDC_LIST_HELPER_FIRST           1340
#define IDC_LIST_HELPER_LAST            1379
// The record editor (DbRecordDlg.h) and the text prompt (SQL Where).
#define IDD_DB_RECORD                   139
#define IDC_RECORD_FIELDS               1230
#define IDC_RECORD_FIELD_LABEL          1231
#define IDC_RECORD_VALUE                1232
#define IDC_RECORD_PICK                 1233
#define IDC_RECORD_REFERENCE            1234
#define IDD_DB_TEXT_PROMPT              140
#define IDC_PROMPT_LABEL                1240
#define IDC_PROMPT_TEXT                 1241

#define ID_VIEW_GAME                    33027
#define ID_VIEW_GRID                    33028
#define ID_VIEW_AREAS                   33029
#define ID_VIEW_SLOPES                  33030
#define ID_VIEW_TERRAIN                 33031
#define ID_VIEW_SHADOWS                 33032
#define ID_VIEW_FOG                     33033
#define ID_VIEW_DOODADS                 33034
#define ID_VIEW_DETAIL_DOODADS          33035
#define ID_VIEW_WMOS                    33036
#define ID_VIEW_WATER                   33037
#define ID_VIEW_SKY                     33038
#define ID_VIEW_PARTICULATES            33039
#define ID_VIEW_WIREFRAME               33040
#define ID_VIEW_NORMALS                 33041
#define ID_VIEW_COLLISION               33042
#define ID_VIEW_MARKERS                 33043
#define ID_TIME_DAWN                    33044
#define ID_TIME_NOON                    33045
#define ID_TIME_DUSK                    33046
#define ID_TIME_MIDNIGHT                33047
#define ID_VIEW_AZERTY                  33048
#define ID_TOOL_BRUSH                   33049
#define ID_TOOL_AREA_PAINT              33050
#define ID_TOOL_FLIGHT_BOUNDS           33051
#define ID_TOOL_LOCATION_INFO           33052

// The view toggles after Markers, a second range.
#define ID_VIEW_SUN                     33060
#define ID_VIEW_DOODAD_WIREFRAME        33061
#define ID_VIEW_ANIMATIONS              33062
#define ID_VIEW_SPECULAR                33063
#define ID_VIEW_LAYER_COUNT             33064
#define ID_VIEW_DEATH_PLANE             33065
#define ID_VIEW_TAXI_PATHS              33066
#define ID_VIEW_FRAME_STATS             33067
#define ID_VIEW_PERF_DISPLAY            33068

#define ID_VIEW_WORLD_TOOL              33100
#define ID_TOOL_NONE                    33101
#define ID_VIEW_TIME_OF_DAY             33102
#define ID_INDICATOR_FPS                33103

// Not there yet (no handler: shown disabled), but for the two TEST placement previews (EditTools.h), which keep the
// slots of the Creatures and Doodads buttons, and the Spells list (ID_LIST_SPELLS, DbListDlg.h).
#define ID_PENDING_MINIMAP_VIEW     33200
#define ID_TOOL_PREVIEW_CREATURE    33201
#define ID_LIST_SPELLS              33202
#define ID_PENDING_QUESTS           33203
#define ID_PENDING_LIGHTING         33204
#define ID_PENDING_MISC             33205
#define ID_PENDING_ZONE_MUSIC       33206
#define ID_PENDING_FLIGHT_PATHS     33207
#define ID_PENDING_GRADE            33209
#define ID_PENDING_TERRAIN_COPY     33210
#define ID_PENDING_TERRAIN_PASTE    33211
#define ID_PENDING_HOLES            33212
#define ID_PENDING_IMPASSABLE       33213
#define ID_PENDING_TEXTURE_TOOLS    33214
#define ID_PENDING_LAYER_ALPHAS     33215
#define ID_PENDING_SHOW_LAYERS      33216
#define ID_PENDING_MULTIPLE_CHUNKS  33217
#define ID_PENDING_GROUND_EFFECTS   33218
#define ID_TOOL_PREVIEW_DOODAD      33220
#define ID_PENDING_SOUND_POINTS     33221
#define ID_PENDING_LIGHTS           33222
#define ID_PENDING_LIQUIDS          33223
#define ID_PENDING_COMPASS          33225
#define ID_PENDING_SEA_LEVEL        33227
#define ID_PENDING_CREATURE_DISPLAY 33230
#define ID_PENDING_IDLE             33233
#define ID_PENDING_PATHING          33234
#define ID_PENDING_GOTO             33236
#define ID_PENDING_TEXT             33237
#define ID_PENDING_OBJECT_INFO      33238
#define ID_PENDING_SPELL_VISUALS    33239
#define ID_PENDING_MODEL_VIEWER     33240
#define ID_PENDING_WEATHER          33241
#define ID_PENDING_WMOS             33242
#define ID_PENDING_CONDITIONS       33243
#define ID_PENDING_ITEMS            33244
#define ID_PENDING_WORLD_STATES     33245
#define ID_PENDING_UNKNOWN1         33246
#define ID_PENDING_UNKNOWN2         33247
#define ID_PENDING_UNKNOWN3         33248
#define ID_PENDING_UNKNOWN4         33249
#define ID_PENDING_UNKNOWN5         33250
#define ID_PENDING_UNKNOWN6         33251
#define ID_PENDING_UNKNOWN7         33252
#define ID_PENDING_UNKNOWN8         33253
#define ID_PENDING_UNKNOWN9         33254
#define ID_PENDING_UNKNOWN10        33255
#define ID_PENDING_UNKNOWN11        33256
#define ID_PENDING_UNKNOWN12        33257
#define ID_PENDING_UNKNOWN13        33258
#define ID_PENDING_UNKNOWN14        33259
#define ID_VIEW_PROJECT_SETTINGS        33260
#define ID_PROJECT_RELOAD_ASSETS        33261

// Control bars. The main toolbar is MFC's (AFX_IDW_TOOLBAR, ID_VIEW_TOOLBAR). New ids for the others, so a bar layout
// saved by the earlier set of bars (0xE820, the View dialog bar; 0xE821, Brush Settings) is not restored onto these.
#define ID_VIEW_DISTANCE_BAR            0xE822
#define ID_VIEW_TOOLS_TOOLBAR           0xE823
#define ID_VIEW_DISPLAY_TOOLBAR         0xE824
