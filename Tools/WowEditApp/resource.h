// WowEdit.rc resource ids.
//
// Editor commands (WowEdit/Source/App/WowEditCommands.h) use ID_WOWEDIT_FIRST + WOWEDITCMD_*, so the document can
// hand any id in that range to the session; WowEditDoc.cpp checks every one at compile time. Undo, redo, cut, copy and
// paste use the standard MFC ids (ID_EDIT_*). The control bar ids are in the frame's control bar range
// (AFX_IDW_CONTROLBAR_FIRST..LAST), which CFrameWnd::OnBarCheck needs to show and hide them from the View menu.
//
// The ID_PENDING_* commands are the buttons and menu items of Blizzard's WoWEdit that this editor does not have yet:
// they have a prompt and a tooltip but no handler, so MFC shows them disabled.

#define IDR_MAINFRAME                   128
#define IDB_TOOLBAR_ICONS               129
#define IDD_ABOUTBOX                    100
#define IDD_OPEN_MAP                    130
#define IDD_TOOL_PALETTE                132
#define IDD_DISTANCE_BAR                133

#define IDC_MAP_LIST                    1000
#define IDC_BRUSH_RADIUS_TEXT           1001
#define IDC_BRUSH_RADIUS                1002
#define IDC_BRUSH_INNER_TEXT            1003
#define IDC_BRUSH_INNER                 1004
#define IDC_DISTANCE_TEXT0              1010
#define IDC_DISTANCE_TEXT1              1011
#define IDC_DISTANCE_TEXT2              1012
#define IDC_DISTANCE_TEXT3              1013
#define IDC_DISTANCE_SLIDER0            1020
#define IDC_DISTANCE_SLIDER1            1021
#define IDC_DISTANCE_SLIDER2            1022
#define IDC_DISTANCE_SLIDER3            1023

#define ID_WOWEDIT_FIRST                33024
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
#define ID_WOWEDIT_LAST                 33050

#define ID_FILE_OPEN_MAP                33100
#define ID_TOOL_NONE                    33101
#define ID_VIEW_TIME_OF_DAY             33102
#define ID_INDICATOR_FPS                33103

// Not there yet (no handler: shown disabled).
#define ID_PENDING_GOTO                 33200
#define ID_PENDING_CREATURES            33201
#define ID_PENDING_TEXT                 33202
#define ID_PENDING_OBJECT_INFO          33203
#define ID_PENDING_SPELL_VISUALS        33204
#define ID_PENDING_LIGHTING             33205
#define ID_PENDING_MODEL_VIEWER         33206
#define ID_PENDING_MISC                 33207
#define ID_PENDING_ZONE_MUSIC           33208
#define ID_PENDING_PATHS                33209
#define ID_PENDING_WEATHER              33210
#define ID_PENDING_SELECT               33211
#define ID_PENDING_FLATTEN              33212
#define ID_PENDING_IMPASSABLE           33213
#define ID_PENDING_TEXTURE_PAINT        33214
#define ID_PENDING_LAYERS               33215
#define ID_PENDING_LAYER_VIEW           33216
#define ID_PENDING_HOLES                33217
#define ID_PENDING_GROUND_CLUTTER       33218
#define ID_PENDING_TAXI                 33219
#define ID_PENDING_DOODADS              33220
#define ID_PENDING_WMOS                 33221
#define ID_PENDING_SOUND_EMITTERS       33222
#define ID_PENDING_LIGHTS               33223
#define ID_PENDING_CONDITIONS           33224
#define ID_PENDING_LIQUIDS              33225
#define ID_PENDING_ITEMS                33226
#define ID_PENDING_CAMERA_KEYS          33227
#define ID_PENDING_LAYER_COUNT          33228
#define ID_PENDING_COMPASS              33229
#define ID_PENDING_SUNLIGHT             33230
#define ID_PENDING_SEA_LEVEL            33231
#define ID_PENDING_DEATH_PLANE          33232
#define ID_PENDING_DOODAD_WIREFRAME     33233
#define ID_PENDING_ANIMATIONS           33234
#define ID_PENDING_PATHING              33235
#define ID_PENDING_UNKNOWN1             33236
#define ID_PENDING_UNKNOWN2             33237
#define ID_PENDING_UNKNOWN3             33238
#define ID_PENDING_UNKNOWN4             33239
#define ID_PENDING_UNKNOWN5             33240
#define ID_PENDING_WORLD_STATES         33241

// Control bars. The main toolbar is MFC's (AFX_IDW_TOOLBAR, ID_VIEW_TOOLBAR). New ids for the others, so a bar layout
// saved by the earlier set of bars (0xE820, the View dialog bar) is not restored onto these.
#define ID_VIEW_TOOL_PALETTE            0xE821
#define ID_VIEW_DISTANCE_BAR            0xE822
#define ID_VIEW_TOOLS_TOOLBAR           0xE823
#define ID_VIEW_DISPLAY_TOOLBAR         0xE824
