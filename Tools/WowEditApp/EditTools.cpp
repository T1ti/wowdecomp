#include "StdAfx.h"
#include "EditTools.h"
#include <cstdint>
#include <climits>
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "resource.h"
#include "WowEdit/Source/App/WowEditDoodads.h"
#include "WowEdit/Source/App/WowEditOverlays.h"
#include "WowEdit/Source/App/WowEditPathing.h"
#include "WowEdit/Source/App/WowEditPlacement.h"
#include "WowEdit/Source/App/WowEditSelection.h"
#include "WowEdit/Source/App/WowEditSession.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"
#include "WowEdit/Source/App/WowEditWorldView.h"
#include "WowEdit/Source/WowEdit.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See EditTools.h.

// ---- View settings

// The View menu's toggles, from Grid to Markers and from Sun to See-Through WMOs (resource.h keeps their ids in those ranges).
static const struct {
    UINT id;
    int32_t view;
} s_viewToggles[] = {
    { ID_VIEW_GRID, WOWEDITVIEW_GRID },
    { ID_VIEW_AREAS, WOWEDITVIEW_AREAS },
    { ID_VIEW_SLOPES, WOWEDITVIEW_SLOPES },
    { ID_VIEW_TERRAIN, WOWEDITVIEW_TERRAIN },
    { ID_VIEW_SHADOWS, WOWEDITVIEW_SHADOWS },
    { ID_VIEW_FOG, WOWEDITVIEW_FOG },
    { ID_VIEW_DOODADS, WOWEDITVIEW_DOODADS },
    { ID_VIEW_DETAIL_DOODADS, WOWEDITVIEW_DETAIL_DOODADS },
    { ID_VIEW_WMOS, WOWEDITVIEW_WMOS },
    { ID_VIEW_WATER, WOWEDITVIEW_WATER },
    { ID_VIEW_SKY, WOWEDITVIEW_SKY },
    { ID_VIEW_PARTICULATES, WOWEDITVIEW_PARTICULATES },
    { ID_VIEW_WIREFRAME, WOWEDITVIEW_WIREFRAME },
    { ID_VIEW_NORMALS, WOWEDITVIEW_NORMALS },
    { ID_VIEW_COLLISION, WOWEDITVIEW_COLLISION },
    { ID_VIEW_MARKERS, WOWEDITVIEW_MARKERS },
    { ID_VIEW_SUN, WOWEDITVIEW_SUN },
    { ID_VIEW_DOODAD_WIREFRAME, WOWEDITVIEW_DOODAD_WIREFRAME },
    { ID_VIEW_ANIMATIONS, WOWEDITVIEW_ANIMATIONS },
    { ID_VIEW_SPECULAR, WOWEDITVIEW_SPECULAR },
    { ID_VIEW_LAYER_COUNT, WOWEDITVIEW_LAYER_COUNT },
    { ID_VIEW_DEATH_PLANE, WOWEDITVIEW_DEATH_PLANE },
    { ID_VIEW_TAXI_PATHS, WOWEDITVIEW_TAXI_PATHS },
    { ID_VIEW_FRAME_STATS, WOWEDITVIEW_FRAME_STATS },
    { ID_VIEW_PERF_DISPLAY, WOWEDITVIEW_PERF_DISPLAY },
    { ID_VIEW_SEE_THROUGH_WMOS, WOWEDITVIEW_SEE_THROUGH_WMOS },
    { ID_VIEW_PATHING, WOWEDITVIEW_PATHING },
    { ID_VIEW_CAMERA_INFO, WOWEDITVIEW_CAMERA_INFO },
};

static_assert(sizeof(s_viewToggles) / sizeof(s_viewToggles[0]) == NUM_WOWEDITVIEWS, "an id for each view toggle");

static const WowEditViewToggle* FindViewToggle(UINT id) {
    for (const auto& entry : s_viewToggles) {
        if (entry.id == id) {
            return WowEditFindViewToggle(entry.view);
        }
    }

    return nullptr;
}

// The time of day of each Time menu item, in minutes.
static int32_t TimeOfDay(UINT id) {
    switch (id) {
        case ID_TIME_DAWN:
            return 6 * 60;
        case ID_TIME_NOON:
            return 12 * 60;
        case ID_TIME_DUSK:
            return 19 * 60;
        default:
            return 0;
    }
}

BEGIN_MESSAGE_MAP(CViewSettings, CCmdTarget)
    ON_COMMAND_RANGE(ID_VIEW_GRID, ID_VIEW_MARKERS, &CViewSettings::OnViewToggle)
    ON_UPDATE_COMMAND_UI_RANGE(ID_VIEW_GRID, ID_VIEW_MARKERS, &CViewSettings::OnUpdateViewToggle)
    ON_COMMAND_RANGE(ID_VIEW_SUN, ID_VIEW_CAMERA_INFO, &CViewSettings::OnViewToggle)
    ON_UPDATE_COMMAND_UI_RANGE(ID_VIEW_SUN, ID_VIEW_CAMERA_INFO, &CViewSettings::OnUpdateViewToggle)
    ON_COMMAND(ID_VIEW_GAME, &CViewSettings::OnViewGame)
    ON_UPDATE_COMMAND_UI(ID_VIEW_GAME, &CViewSettings::OnUpdateViewGame)
    ON_COMMAND_RANGE(ID_TIME_DAWN, ID_TIME_MIDNIGHT, &CViewSettings::OnTime)
    ON_UPDATE_COMMAND_UI_RANGE(ID_TIME_DAWN, ID_TIME_MIDNIGHT, &CViewSettings::OnUpdateTime)
    ON_COMMAND(ID_VIEW_AZERTY, &CViewSettings::OnViewAzerty)
    ON_UPDATE_COMMAND_UI(ID_VIEW_AZERTY, &CViewSettings::OnUpdateViewAzerty)
END_MESSAGE_MAP()

void CViewSettings::OnViewToggle(UINT id) {
    const WowEditViewToggle* toggle = FindViewToggle(id);

    if (toggle && !WowEditIsViewToggleLocked(toggle->view)) {
        toggle->set(!toggle->get());
    }
}

// A toggle this build does not have (Collision and Performance Display without WOWDECOMP_DEBUG_FEATURES), or one game
// view holds, is shown disabled.
void CViewSettings::OnUpdateViewToggle(CCmdUI* cmdUI) {
    const WowEditViewToggle* toggle = FindViewToggle(cmdUI->m_nID);
    cmdUI->Enable(toggle && !WowEditIsViewToggleLocked(toggle->view));
    cmdUI->SetCheck(toggle && toggle->get() ? 1 : 0);
}

void CViewSettings::OnViewGame() {
    WowEditSetGameView(!WowEditGetGameView());
}

void CViewSettings::OnUpdateViewGame(CCmdUI* cmdUI) {
    cmdUI->Enable(TRUE);
    cmdUI->SetCheck(WowEditGetGameView() ? 1 : 0);
}

void CViewSettings::OnTime(UINT id) {
    WowEditWorldSetTimeOfDay(TimeOfDay(id));
}

void CViewSettings::OnUpdateTime(CCmdUI* cmdUI) {
    cmdUI->SetCheck(WowEditWorldGetTimeOfDay() == TimeOfDay(cmdUI->m_nID) ? 1 : 0);
}

void CViewSettings::OnViewAzerty() {
    WowEditWorldSetAzerty(!WowEditWorldGetAzerty());
    WowEditSaveKeyboard(WowEditWorldGetAzerty());
}

void CViewSettings::OnUpdateViewAzerty(CCmdUI* cmdUI) {
    cmdUI->SetCheck(WowEditWorldGetAzerty() ? 1 : 0);
}

// ---- Tools

void CEditTool::Toggle() {
    if (!this->CanUse()) {
        return;
    }

    const bool up = !this->IsUp();

    if (up && this->IsExclusive()) {
        this->m_document.PutDownTools();
    }

    this->SetUp(up);
}

void CEditTool::Update(CCmdUI* cmdUI) {
    cmdUI->Enable(this->CanUse());
    cmdUI->SetCheck(this->IsUp() ? 1 : 0);
}

// ---- Terrain

BEGIN_MESSAGE_MAP(CTerrainTool, CEditTool)
    ON_COMMAND(ID_TOOL_BRUSH, &CTerrainTool::OnToolBrush)
    ON_UPDATE_COMMAND_UI(ID_TOOL_BRUSH, &CTerrainTool::OnUpdateToolBrush)
END_MESSAGE_MAP()

bool CTerrainTool::IsUp() {
    return WowEditTerrainGetBrush().enabled;
}

void CTerrainTool::SetUp(bool up) {
    WowEditBrushSettings brush = WowEditTerrainGetBrush();
    brush.enabled = up;
    WowEditTerrainSetBrush(brush);
}

void CTerrainTool::OnToolBrush() {
    this->Toggle();
}

void CTerrainTool::OnUpdateToolBrush(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

// ---- Area List

BEGIN_MESSAGE_MAP(CAreaTool, CEditTool)
    ON_COMMAND(ID_TOOL_AREA_PAINT, &CAreaTool::OnToolAreaPaint)
    ON_UPDATE_COMMAND_UI(ID_TOOL_AREA_PAINT, &CAreaTool::OnUpdateToolAreaPaint)
END_MESSAGE_MAP()

bool CAreaTool::IsUp() {
    return this->m_document.GetSession()->IsAreaPainting();
}

// The tool brings out the Area IDs overlay while it is up, and leaves it as it found it.
void CAreaTool::SetUp(bool up) {
    if (up == this->IsUp()) {
        return;
    }

    this->m_document.GetSession()->SetAreaPainting(up);
    const WowEditViewToggle* overlay = WowEditFindViewToggle(WOWEDITVIEW_AREAS);

    if (up) {
        this->m_overlayWasOn = overlay->get();
        overlay->set(true);
    } else if (!this->m_overlayWasOn) {
        overlay->set(false);
    }
}

// Not before a map is open.
bool CAreaTool::CanUse() {
    return this->m_document.GetMapId() >= 0;
}

void CAreaTool::OnToolAreaPaint() {
    this->Toggle();
}

void CAreaTool::OnUpdateToolAreaPaint(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

// ---- Holes and Impassable Terrain

bool CChunkTool::IsUp() {
    return WowEditTerrainGetChunkTool() == this->m_tool;
}

void CChunkTool::SetUp(bool up) {
    if (up) {
        WowEditTerrainSetChunkTool(this->m_tool);
    } else if (this->IsUp()) {
        WowEditTerrainSetChunkTool(WOWEDITCHUNKTOOL_NONE);
    }
}

// Not before a map is open.
bool CChunkTool::CanUse() {
    return this->m_document.GetMapId() >= 0;
}

BEGIN_MESSAGE_MAP(CHolesTool, CChunkTool)
    ON_COMMAND(ID_TOOL_HOLES, &CHolesTool::OnToolHoles)
    ON_UPDATE_COMMAND_UI(ID_TOOL_HOLES, &CHolesTool::OnUpdateToolHoles)
END_MESSAGE_MAP()

CHolesTool::CHolesTool(CWowEditDoc& document) : CChunkTool(document, WOWEDITCHUNKTOOL_HOLES) {
}

void CHolesTool::OnToolHoles() {
    this->Toggle();
}

void CHolesTool::OnUpdateToolHoles(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

BEGIN_MESSAGE_MAP(CImpassableTool, CChunkTool)
    ON_COMMAND(ID_TOOL_IMPASSABLE, &CImpassableTool::OnToolImpassable)
    ON_UPDATE_COMMAND_UI(ID_TOOL_IMPASSABLE, &CImpassableTool::OnUpdateToolImpassable)
END_MESSAGE_MAP()

CImpassableTool::CImpassableTool(CWowEditDoc& document) : CChunkTool(document, WOWEDITCHUNKTOOL_IMPASSABLE) {
}

void CImpassableTool::SetUp(bool up) {
    if (up == this->IsUp()) {
        return;
    }

    CChunkTool::SetUp(up);
    const WowEditViewToggle* grid = WowEditFindViewToggle(WOWEDITVIEW_GRID);

    if (up) {
        this->m_gridWasOn = grid->get();
        this->m_overlayWas = WowEditTerrainGetOverlay();
        grid->set(true);
        WowEditTerrainSetOverlay(WOWEDITOVERLAY_IMPASSABLE);
        WowEditPrepareTerrainOverlays();
        return;
    }

    if (!this->m_gridWasOn) {
        grid->set(false);
    }

    // Unless another overlay was turned on meanwhile.
    if (WowEditTerrainGetOverlay() == WOWEDITOVERLAY_IMPASSABLE) {
        WowEditTerrainSetOverlay(this->m_overlayWas);
    }
}

void CImpassableTool::OnToolImpassable() {
    this->Toggle();
}

void CImpassableTool::OnUpdateToolImpassable(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

// ---- Spawn Tool

BEGIN_MESSAGE_MAP(CSpawnTool, CEditTool)
    ON_COMMAND(ID_VIEW_SPAWN_TOOL, &CSpawnTool::OnToolSpawn)
    ON_UPDATE_COMMAND_UI(ID_VIEW_SPAWN_TOOL, &CSpawnTool::OnUpdateToolSpawn)
END_MESSAGE_MAP()

bool CSpawnTool::IsUp() {
    return this->m_up;
}

// The frame brings the window out and puts it away to match (CMainFrame::UpdateToolWindows).
void CSpawnTool::SetUp(bool up) {
    this->m_up = up;
    WowEditSetToolSelectKinds(up ? WOWEDITSELECT_SPAWNS : WOWEDITSELECT_NONE);
}

void CSpawnTool::OnToolSpawn() {
    this->Toggle();
}

void CSpawnTool::OnUpdateToolSpawn(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

// ---- Location Info

BEGIN_MESSAGE_MAP(CLocationInfoTool, CEditTool)
    ON_COMMAND(ID_TOOL_LOCATION_INFO, &CLocationInfoTool::OnToolLocationInfo)
    ON_UPDATE_COMMAND_UI(ID_TOOL_LOCATION_INFO, &CLocationInfoTool::OnUpdateToolLocationInfo)
END_MESSAGE_MAP()

bool CLocationInfoTool::IsUp() {
    return WowEditGetCursorMode();
}

void CLocationInfoTool::SetUp(bool up) {
    WowEditSetCursorMode(up);
}

// Not before a map is open.
bool CLocationInfoTool::CanUse() {
    return this->m_document.GetMapId() >= 0;
}

void CLocationInfoTool::OnToolLocationInfo() {
    this->Toggle();
}

void CLocationInfoTool::OnUpdateToolLocationInfo(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

// ---- Flight Bounds

BEGIN_MESSAGE_MAP(CFlightBoundsTool, CEditTool)
    ON_COMMAND(ID_TOOL_FLIGHT_BOUNDS, &CFlightBoundsTool::OnToolFlightBounds)
    ON_UPDATE_COMMAND_UI(ID_TOOL_FLIGHT_BOUNDS, &CFlightBoundsTool::OnUpdateToolFlightBounds)
END_MESSAGE_MAP()

bool CFlightBoundsTool::IsUp() {
    return WowEditGetFlightBounds();
}

void CFlightBoundsTool::SetUp(bool up) {
    WowEditSetFlightBounds(up);
}

// Not before a map is open.
bool CFlightBoundsTool::CanUse() {
    return this->m_document.GetMapId() >= 0;
}

void CFlightBoundsTool::OnToolFlightBounds() {
    this->Toggle();
}

void CFlightBoundsTool::OnUpdateToolFlightBounds(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

// ---- Pathing Tool

BEGIN_MESSAGE_MAP(CPathingTool, CEditTool)
    ON_COMMAND(ID_TOOL_PATHING, &CPathingTool::OnToolPathing)
    ON_UPDATE_COMMAND_UI(ID_TOOL_PATHING, &CPathingTool::OnUpdateToolPathing)
END_MESSAGE_MAP()

bool CPathingTool::IsUp() {
    return this->m_up;
}

// Up: the Pathing view on, with a color for each layer unless the window's Classic view is checked; down: back to what it
// was, and to the classic view, the Display bar's.
void CPathingTool::SetUp(bool up) {
    if (up == this->m_up) {
        return;
    }

    this->m_up = up;

    if (up) {
        this->m_viewWasOn = WowEditGetPathing();
        WowEditSetPathingClassic(this->m_classic);

        if (!this->m_viewWasOn) {
            WowEditSetPathing(true);
        }
    } else {
        this->m_classic = WowEditGetPathingClassic();
        WowEditSetPathingClassic(true);

        if (!this->m_viewWasOn) {
            WowEditSetPathing(false);
        }
    }
}

// Not before a map is open.
bool CPathingTool::CanUse() {
    return this->m_document.GetMapId() >= 0;
}

void CPathingTool::OnToolPathing() {
    this->Toggle();
}

void CPathingTool::OnUpdateToolPathing(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

// ---- Doodads tool

BEGIN_MESSAGE_MAP(CDoodadsTool, CEditTool)
    ON_COMMAND(ID_TOOL_DOODADS, &CDoodadsTool::OnToolDoodads)
    ON_UPDATE_COMMAND_UI(ID_TOOL_DOODADS, &CDoodadsTool::OnUpdateToolDoodads)
END_MESSAGE_MAP()

bool CDoodadsTool::IsUp() {
    return WowEditGetMouseOverOn();
}

void CDoodadsTool::SetUp(bool up) {
    WowEditSetMouseOverOn(up);
}

// Not before a map is open.
bool CDoodadsTool::CanUse() {
    return this->m_document.GetMapId() >= 0;
}

void CDoodadsTool::OnToolDoodads() {
    this->Toggle();
}

void CDoodadsTool::OnUpdateToolDoodads(CCmdUI* cmdUI) {
    this->Update(cmdUI);
}

// ---- Placement preview (TEST: WowEditPlacement.h)

class CPlacementPreviewDlg : public CDialog {
    public:
    explicit CPlacementPreviewDlg(bool creature) : CDialog(IDD_PLACEMENT_PREVIEW), m_creature(creature) {
    }

    protected:
    BOOL OnInitDialog() override {
        CDialog::OnInitDialog();
        this->SetWindowText(this->m_creature ? _T("TEST: Creature Placement Preview") : _T("TEST: Doodad Placement Preview"));
        this->SetDlgItemText(IDC_PREVIEW_LABEL, this->m_creature ? _T("Creature display ID") : _T("Model path (.m2 or .mdx)"));
        static_cast<CEdit*>(this->GetDlgItem(IDC_PREVIEW_ASSET))->SetLimitText(this->m_creature ? 10 : 259);
        return TRUE;
    }

    void OnOK() override {
        bool loaded;
        if (this->m_creature) {
            BOOL valid;
            const UINT id = this->GetDlgItemInt(IDC_PREVIEW_ASSET, &valid, FALSE);
            loaded = valid && id > 0 && id <= INT_MAX && WowEditPlacementPreviewCreature(static_cast<int32_t>(id));
        } else {
            CString path;
            this->GetDlgItemText(IDC_PREVIEW_ASSET, path);
            path.Trim();
            loaded = WowEditPlacementPreviewDoodad(CStringA(path));
        }

        if (!loaded) {
            AfxMessageBox(this->m_creature ? _T("Enter a CreatureDisplayInfo ID with an available model.")
                                         : _T("Enter the asset path of an available doodad model."), MB_OK | MB_ICONEXCLAMATION);
            this->GetDlgItem(IDC_PREVIEW_ASSET)->SetFocus();
            return;
        }

        CDialog::OnOK();
    }

    private:
    bool m_creature;
};

BEGIN_MESSAGE_MAP(CPlacementPreviewTool, CEditTool)
    ON_COMMAND(ID_TOOL_PREVIEW_CREATURE, &CPlacementPreviewTool::OnPreviewCreature)
    ON_COMMAND(ID_TOOL_PREVIEW_DOODAD, &CPlacementPreviewTool::OnPreviewDoodad)
    ON_UPDATE_COMMAND_UI(ID_TOOL_PREVIEW_CREATURE, &CPlacementPreviewTool::OnUpdatePreview)
    ON_UPDATE_COMMAND_UI(ID_TOOL_PREVIEW_DOODAD, &CPlacementPreviewTool::OnUpdatePreview)
END_MESSAGE_MAP()

bool CPlacementPreviewTool::IsUp() {
    return WowEditPlacementIsActive();
}

void CPlacementPreviewTool::SetUp(bool up) {
    if (!up) {
        WowEditPlacementClear();
    }
}

bool CPlacementPreviewTool::CanUse() {
    return this->m_document.GetMapId() >= 0;
}

void CPlacementPreviewTool::OpenPreview(bool creature) {
    if (!this->CanUse()) {
        return;
    }

    CPlacementPreviewDlg dialog(creature);
    if (dialog.DoModal() == IDOK) {
        this->m_document.PutDownTools(this);
        if (CWowEditView* view = theApp.GetView()) {
            view->SetFocus();
        }
    }
}

void CPlacementPreviewTool::OnPreviewCreature() {
    this->OpenPreview(true);
}

void CPlacementPreviewTool::OnPreviewDoodad() {
    this->OpenPreview(false);
}

void CPlacementPreviewTool::OnUpdatePreview(CCmdUI* cmdUI) {
    cmdUI->Enable(this->CanUse());
}
