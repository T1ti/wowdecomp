// WowEdit.rc resource ids.
//
// Editor commands (WowEdit/Source/App/WowEditCommands.h) use ID_WOWEDIT_FIRST + WOWEDITCMD_*, so the document can
// hand any id in that range to the session; WowEditDoc.cpp checks every one at compile time. Undo and redo use the
// standard MFC ids (ID_EDIT_UNDO, ID_EDIT_REDO). The control bar ids are in the frame's control bar range
// (AFX_IDW_CONTROLBAR_FIRST..LAST), which CFrameWnd::OnBarCheck needs to show and hide them from the View menu.

#define IDR_MAINFRAME                   128
#define IDD_ABOUTBOX                    100
#define IDD_OPEN_MAP                    130
#define IDD_VIEW_BAR                    131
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

#define ID_VIEW_VIEW_BAR                0xE820
#define ID_VIEW_TOOL_PALETTE            0xE821
#define ID_VIEW_DISTANCE_BAR            0xE822
