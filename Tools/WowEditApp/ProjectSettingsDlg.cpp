#include "StdAfx.h"
#include "ProjectSettingsDlg.h"
#include <cstdio>
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/App/WowEditSettings.h"
#include "WowEdit/Source/App/WowEditViewToggles.h"

// See ProjectSettingsDlg.h.

struct SettingSlider {
    int distance; // WOWEDITDISTANCE
    int slider;
    int text;
};

static const SettingSlider s_sliders[] = {
    { WOWEDITDISTANCE_TERRAIN_TILES, IDC_TERRAIN_TILES, IDC_TERRAIN_TILES_TEXT },
    { WOWEDITDISTANCE_DOODADS, IDC_DOODAD_DISTANCE, IDC_DOODAD_DISTANCE_TEXT },
    { WOWEDITDISTANCE_VIEW, IDC_OBJECT_VIEW_DISTANCE, IDC_OBJECT_VIEW_DISTANCE_TEXT },
};

static const int NUM_SLIDERS = sizeof(s_sliders) / sizeof(s_sliders[0]);

BEGIN_MESSAGE_MAP(CProjectSettingsDlg, CDialog)
    ON_WM_HSCROLL()
    ON_BN_CLICKED(IDC_WHOLE_TILES, &CProjectSettingsDlg::OnWholeTiles)
    ON_BN_CLICKED(IDC_TERRAIN_OCCLUSION, &CProjectSettingsDlg::OnTerrainOcclusion)
    ON_BN_CLICKED(IDC_TEXTURE_LIMIT, &CProjectSettingsDlg::OnTextureLimit)
    ON_EN_KILLFOCUS(IDC_DATA_PATH, &CProjectSettingsDlg::OnDataPathChanged)
    ON_EN_KILLFOCUS(IDC_PROJECT_PATH, &CProjectSettingsDlg::OnProjectPathChanged)
    ON_BN_CLICKED(IDC_DATA_PATH_BROWSE, &CProjectSettingsDlg::OnBrowseDataPath)
    ON_BN_CLICKED(IDC_PROJECT_PATH_BROWSE, &CProjectSettingsDlg::OnBrowseProjectPath)
    ON_BN_CLICKED(IDC_LIVE_RELOAD, &CProjectSettingsDlg::OnLiveReloadChanged)
END_MESSAGE_MAP()

// The settings are engine state: nothing to change before the session starts.
static bool HasSession() {
    CWowEditDoc* document = theApp.GetDocument();
    return document && document->GetSession();
}

static int ToSlider(const WowEditDistanceInfo& info, float value) {
    return static_cast<int>(value * info.sliderScale + 0.5f);
}

static void ReturnFocusToView() {
    if (CWowEditView* view = theApp.GetView()) {
        view->SetFocus();
    }
}

bool CProjectSettingsDlg::Create(CWnd* owner) {
    return CDialog::Create(IDD_PROJECT_SETTINGS, owner) != FALSE;
}

BOOL CProjectSettingsDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    for (const SettingSlider& setting : s_sliders) {
        const WowEditDistanceInfo& info = WowEditGetDistanceInfo(setting.distance);
        static_cast<CSliderCtrl*>(this->GetDlgItem(setting.slider))->SetRange(ToSlider(info, info.min), ToSlider(info, info.max));
    }

    char path[260];
    WowEditGetDataPathSetting(path, sizeof(path));
    this->SetDlgItemText(IDC_DATA_PATH, CString(path));
    WowEditGetProjectPathSetting(path, sizeof(path));
    this->SetDlgItemText(IDC_PROJECT_PATH, CString(path));
    this->CheckDlgButton(IDC_LIVE_RELOAD, WowEditGetLiveReload() ? BST_CHECKED : BST_UNCHECKED);
    this->UpdatePathsNote();

    this->Refresh();
    return TRUE;
}

void CProjectSettingsDlg::Place() {
    if (this->m_placed || !this->GetOwner()) {
        return;
    }

    CRect owner;
    this->GetOwner()->GetClientRect(&owner);
    this->GetOwner()->ClientToScreen(&owner);

    CRect window;
    this->GetWindowRect(&window);

    const int margin = 24;
    this->SetWindowPos(nullptr, owner.right - window.Width() - margin * 4, owner.top + margin * 4, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    this->m_placed = true;
}

void CProjectSettingsDlg::UpdateText(int setting, float value) {
    const SettingSlider& slider = s_sliders[setting];
    char text[128];

    if (slider.distance == WOWEDITDISTANCE_TERRAIN_TILES) {
        const int tiles = static_cast<int>(value + 0.5f);
        snprintf(text, sizeof(text), "Terrain: %d tiles out from the camera's (%d x %d)", tiles, 2 * tiles + 1, 2 * tiles + 1);
    } else if (slider.distance == WOWEDITDISTANCE_VIEW) {
        snprintf(text, sizeof(text), "View distance, WMOs load within: %.0f yards", value);
    } else {
        snprintf(text, sizeof(text), WowEditGetDistanceInfo(slider.distance).label, value);
    }

    this->SetDlgItemText(slider.text, text);
}

void CProjectSettingsDlg::Refresh() {
    if (!this->GetSafeHwnd()) {
        return;
    }

    const bool active = HasSession();
    // Game view has the game's view settings: the editor's wait for its end.
    const bool editable = active && !WowEditGetGameView();
    const bool wholeTiles = WowEditGetWholeTiles();
    this->GetDlgItem(IDC_WHOLE_TILES)->EnableWindow(editable);
    this->CheckDlgButton(IDC_WHOLE_TILES, wholeTiles ? BST_CHECKED : BST_UNCHECKED);
    this->GetDlgItem(IDC_TERRAIN_OCCLUSION)->EnableWindow(editable);
    this->CheckDlgButton(IDC_TERRAIN_OCCLUSION, active && WowEditGetTerrainOcclusion() ? BST_CHECKED : BST_UNCHECKED);
    this->GetDlgItem(IDC_TEXTURE_LIMIT)->EnableWindow(editable);
    this->CheckDlgButton(IDC_TEXTURE_LIMIT, WowEditGetTextureLimit() ? BST_CHECKED : BST_UNCHECKED);
    this->GetDlgItem(IDC_LIVE_RELOAD)->EnableWindow(active);

    for (int i = 0; i < NUM_SLIDERS; i++) {
        const SettingSlider& setting = s_sliders[i];
        const bool enabled = editable && (setting.distance != WOWEDITDISTANCE_TERRAIN_TILES || wholeTiles);
        CWnd* slider = this->GetDlgItem(setting.slider);
        slider->EnableWindow(enabled);

        CWnd* capture = CWnd::GetCapture();

        if (active && !(capture && capture->GetSafeHwnd() == slider->GetSafeHwnd())) {
            const float value = WowEditGetDistance(setting.distance);
            const int position = ToSlider(WowEditGetDistanceInfo(setting.distance), value);
            CSliderCtrl* control = static_cast<CSliderCtrl*>(slider);

            if (control->GetPos() != position) {
                control->SetPos(position);
            }

            this->UpdateText(i, value);
        }
    }
}

void CProjectSettingsDlg::OnHScroll(UINT code, UINT position, CScrollBar* scrollBar) {
    if (!scrollBar || !HasSession()) {
        return;
    }

    const int id = scrollBar->GetDlgCtrlID();
    int setting = 0;

    while (setting < NUM_SLIDERS && s_sliders[setting].slider != id) {
        setting++;
    }

    if (setting == NUM_SLIDERS) {
        return;
    }

    const int distance = s_sliders[setting].distance;
    CSliderCtrl* slider = reinterpret_cast<CSliderCtrl*>(scrollBar);
    const float value = static_cast<float>(slider->GetPos()) / WowEditGetDistanceInfo(distance).sliderScale;
    this->UpdateText(setting, value);

    // The terrain tiles and the view distance rebuild the terrain buffers: once the thumb is let go.
    const bool onRelease = distance == WOWEDITDISTANCE_VIEW || distance == WOWEDITDISTANCE_TERRAIN_TILES;

    if (!onRelease || code != TB_THUMBTRACK) {
        WowEditSetDistance(distance, value);
    }

    if (code == TB_ENDTRACK) {
        ReturnFocusToView();
    }
}

void CProjectSettingsDlg::OnTerrainOcclusion() {
    if (HasSession()) {
        WowEditSetTerrainOcclusion(this->IsDlgButtonChecked(IDC_TERRAIN_OCCLUSION) == BST_CHECKED);
    }

    this->Refresh();
    ReturnFocusToView();
}

void CProjectSettingsDlg::OnTextureLimit() {
    if (HasSession()) {
        WowEditSetTextureLimit(this->IsDlgButtonChecked(IDC_TEXTURE_LIMIT) == BST_CHECKED);
    }

    this->Refresh();
    ReturnFocusToView();
}

void CProjectSettingsDlg::OnWholeTiles() {
    if (HasSession()) {
        WowEditSetWholeTiles(this->IsDlgButtonChecked(IDC_WHOLE_TILES) == BST_CHECKED);
    }

    this->Refresh();
    ReturnFocusToView();
}

// ---- Paths

static void GetText(CWnd* dialog, int id, char* text, int size) {
    CString value;
    dialog->GetDlgItemText(id, value);
    value.Trim();
    snprintf(text, size, "%s", CStringA(value).GetString());
}

void CProjectSettingsDlg::UpdatePathsNote() {
    char project[260];
    char data[260];
    WowEditGetProjectPath(project, sizeof(project));
    WowEditGetClientDataPath(data, sizeof(data));

    char note[600];

    if (!_stricmp(project, data)) {
        snprintf(note, sizeof(note), "The project is the client's Data folder: saved files would go among the game's. Client data applies at the next start.");
    } else {
        snprintf(note, sizeof(note), "Project: %s\nClient data applies at the next start.", project);
    }

    this->SetDlgItemText(IDC_PATHS_NOTE, CString(note));
}

void CProjectSettingsDlg::OnDataPathChanged() {
    char path[260];
    GetText(this, IDC_DATA_PATH, path, sizeof(path));
    char saved[260];
    WowEditGetDataPathSetting(saved, sizeof(saved));

    if (strcmp(path, saved)) {
        WowEditSetDataPathSetting(path);
        this->UpdatePathsNote();
    }
}

void CProjectSettingsDlg::OnProjectPathChanged() {
    char path[260];
    GetText(this, IDC_PROJECT_PATH, path, sizeof(path));
    WowEditSetProjectPathSetting(path[0] ? path : "data");

    if (!path[0]) {
        this->SetDlgItemText(IDC_PROJECT_PATH, _T("data"));
    }

    this->UpdatePathsNote();
}

bool CProjectSettingsDlg::Browse(int edit) {
    CFolderPickerDialog picker(nullptr, 0, this);

    if (picker.DoModal() != IDOK) {
        return false;
    }

    this->SetDlgItemText(edit, picker.GetPathName());
    return true;
}

void CProjectSettingsDlg::OnBrowseDataPath() {
    if (this->Browse(IDC_DATA_PATH)) {
        this->OnDataPathChanged();
    }
}

void CProjectSettingsDlg::OnBrowseProjectPath() {
    if (this->Browse(IDC_PROJECT_PATH)) {
        this->OnProjectPathChanged();
    }
}

void CProjectSettingsDlg::OnLiveReloadChanged() {
    WowEditSetLiveReload(this->IsDlgButtonChecked(IDC_LIVE_RELOAD) == BST_CHECKED);
    this->CheckDlgButton(IDC_LIVE_RELOAD, WowEditGetLiveReload() ? BST_CHECKED : BST_UNCHECKED);
}

// Enter in a path box applies it, Escape hides the window.
void CProjectSettingsDlg::OnOK() {
    CWnd* focus = CWnd::GetFocus();

    if (focus && (focus->GetDlgCtrlID() == IDC_DATA_PATH || focus->GetDlgCtrlID() == IDC_PROJECT_PATH)) {
        focus->GetDlgCtrlID() == IDC_DATA_PATH ? this->OnDataPathChanged() : this->OnProjectPathChanged();
        return;
    }

    this->ShowWindow(SW_HIDE);
}

void CProjectSettingsDlg::OnCancel() {
    this->ShowWindow(SW_HIDE);
}
