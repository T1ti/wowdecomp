#include "StdAfx.h"
#include "ChunkToolDlg.h"
#include <cstdio>
#include <cstdlib>
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See ChunkToolDlg.h.

static const int BRUSH_SIZE_MIN = 0; // yards: the hole or chunk under the cursor alone
static const int BRUSH_SIZE_MAX = static_cast<int>(WOWEDITCHUNKBRUSH_MAX_RADIUS);

static bool HasSession() {
    CWowEditDoc* document = theApp.GetDocument();
    return document && document->GetSession();
}

BEGIN_MESSAGE_MAP(CChunkToolDlg, CDialog)
    ON_WM_HSCROLL()
    ON_EN_KILLFOCUS(IDC_CHUNK_BRUSH_SIZE_VALUE, &CChunkToolDlg::OnSizeValueKillFocus)
    ON_BN_CLICKED(IDC_CHUNK_BRUSH, &CChunkToolDlg::OnBrushClicked)
    ON_BN_CLICKED(IDC_CHUNK_HOLE_LINES, &CChunkToolDlg::OnHoleLinesClicked)
END_MESSAGE_MAP()

CChunkToolDlg::CChunkToolDlg() {
    this->m_tool = WOWEDITCHUNKTOOL_NONE;
    this->m_placed = false;
}

bool CChunkToolDlg::Create(CWnd* owner) {
    return CDialog::Create(IDD_CHUNK_TOOL, owner) != FALSE;
}

BOOL CChunkToolDlg::OnInitDialog() {
    CDialog::OnInitDialog();
    static_cast<CSliderCtrl*>(this->GetDlgItem(IDC_CHUNK_BRUSH_SIZE))->SetRange(BRUSH_SIZE_MIN, BRUSH_SIZE_MAX);
    return TRUE;
}

void CChunkToolDlg::Place() {
    if (this->m_placed || !this->GetOwner()) {
        return;
    }

    CRect owner;
    this->GetOwner()->GetClientRect(&owner);
    this->GetOwner()->ClientToScreen(&owner);

    CRect window;
    this->GetWindowRect(&window);
    const int margin = 24;
    this->SetWindowPos(nullptr, owner.right - window.Width() - margin, owner.top + margin * 4, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    this->m_placed = true;
}

void CChunkToolDlg::SetTool(int32_t tool) {
    if (tool == this->m_tool || !this->GetSafeHwnd()) {
        return;
    }

    this->m_tool = tool;
    this->SetWindowText(tool == WOWEDITCHUNKTOOL_HOLES ? _T("Holes") : _T("Impassable Terrain"));

    // The new tool's brush and size, typed text or not.
    this->UpdateBrush();
    this->UpdateSizeValue();
}

void CChunkToolDlg::UpdateBrush() {
    const bool on = WowEditTerrainGetChunkBrushOn(this->m_tool);
    CButton* check = static_cast<CButton*>(this->GetDlgItem(IDC_CHUNK_BRUSH));

    if ((check->GetCheck() == BST_CHECKED) != on) {
        check->SetCheck(on ? BST_CHECKED : BST_UNCHECKED);
    }

    const TCHAR* help;
    if (this->m_tool == WOWEDITCHUNKTOOL_HOLES) {
        help = on ? _T("Shift+drag on the terrain to cut holes, Ctrl+drag to fill them. Size: the holes within it are taken.")
                  : _T("Click on the terrain to cut or fill the hole under the cursor.");
    } else {
        help = on ? _T("Shift+drag on the terrain to set chunks impassable, Ctrl+drag to clear them. Size: the chunks within it are taken.")
                  : _T("Click on the terrain to toggle the chunk under the cursor impassable.");
    }

    CString current;
    this->GetDlgItemText(IDC_CHUNK_TOOL_HELP, current);

    if (current != help) {
        this->SetDlgItemText(IDC_CHUNK_TOOL_HELP, help);
    }

    // Holes alone has lines to show.
    CButton* holeLines = static_cast<CButton*>(this->GetDlgItem(IDC_CHUNK_HOLE_LINES));
    const bool holes = this->m_tool == WOWEDITCHUNKTOOL_HOLES;

    if ((holeLines->IsWindowVisible() != FALSE) != holes) {
        holeLines->ShowWindow(holes ? SW_SHOW : SW_HIDE);
    }

    if ((holeLines->GetCheck() == BST_CHECKED) != WowEditTerrainGetHoleLines()) {
        holeLines->SetCheck(WowEditTerrainGetHoleLines() ? BST_CHECKED : BST_UNCHECKED);
    }

    const BOOL enable = on ? TRUE : FALSE;
    this->GetDlgItem(IDC_CHUNK_BRUSH_SIZE)->EnableWindow(enable);
    this->GetDlgItem(IDC_CHUNK_BRUSH_SIZE_VALUE)->EnableWindow(enable);
}

void CChunkToolDlg::OnHoleLinesClicked() {
    if (HasSession()) {
        WowEditTerrainSetHoleLines(static_cast<CButton*>(this->GetDlgItem(IDC_CHUNK_HOLE_LINES))->GetCheck() == BST_CHECKED);
    }

    this->UpdateBrush();
    this->ReturnFocusToView();
}

void CChunkToolDlg::OnBrushClicked() {
    if (HasSession() && this->m_tool != WOWEDITCHUNKTOOL_NONE) {
        const bool on = static_cast<CButton*>(this->GetDlgItem(IDC_CHUNK_BRUSH))->GetCheck() == BST_CHECKED;
        WowEditTerrainSetChunkBrushOn(this->m_tool, on);
    }

    this->UpdateBrush();
    this->ReturnFocusToView();
}

void CChunkToolDlg::Refresh() {
    if (!this->GetSafeHwnd() || !HasSession() || this->m_tool == WOWEDITCHUNKTOOL_NONE) {
        return;
    }

    this->UpdateBrush();

    CSliderCtrl* slider = static_cast<CSliderCtrl*>(this->GetDlgItem(IDC_CHUNK_BRUSH_SIZE));
    CWnd* capture = CWnd::GetCapture();
    const int position = static_cast<int>(WowEditTerrainGetChunkBrushRadius(this->m_tool) + 0.5f);

    if ((!capture || capture->GetSafeHwnd() != slider->GetSafeHwnd()) && slider->GetPos() != position) {
        slider->SetPos(position);
    }

    if (CWnd::GetFocus() != this->GetDlgItem(IDC_CHUNK_BRUSH_SIZE_VALUE)) {
        this->UpdateSizeValue();
    }
}

void CChunkToolDlg::UpdateSizeValue() {
    char text[32];
    snprintf(text, sizeof(text), "%.0f", WowEditTerrainGetChunkBrushRadius(this->m_tool));

    CString current;
    this->GetDlgItemText(IDC_CHUNK_BRUSH_SIZE_VALUE, current);

    if (current != text) {
        this->SetDlgItemText(IDC_CHUNK_BRUSH_SIZE_VALUE, text);
    }
}

void CChunkToolDlg::ApplySizeValue() {
    if (!HasSession() || this->m_tool == WOWEDITCHUNKTOOL_NONE) {
        return;
    }

    CString text;
    this->GetDlgItemText(IDC_CHUNK_BRUSH_SIZE_VALUE, text);
    text.Trim();

    if (!text.IsEmpty()) {
        WowEditTerrainSetChunkBrushRadius(this->m_tool, static_cast<float>(atof(CStringA(text))));
    }

    this->UpdateSizeValue();
}

void CChunkToolDlg::OnHScroll(UINT code, UINT position, CScrollBar* scrollBar) {
    if (!scrollBar || !HasSession() || this->m_tool == WOWEDITCHUNKTOOL_NONE) {
        return;
    }

    CSliderCtrl* slider = reinterpret_cast<CSliderCtrl*>(scrollBar);

    if (slider->GetDlgCtrlID() != IDC_CHUNK_BRUSH_SIZE) {
        return;
    }

    WowEditTerrainSetChunkBrushRadius(this->m_tool, static_cast<float>(slider->GetPos()));
    this->UpdateSizeValue();

    if (code == TB_ENDTRACK) {
        this->ReturnFocusToView();
    }
}

void CChunkToolDlg::OnSizeValueKillFocus() {
    this->ApplySizeValue();
}

// Enter: the size typed in.
void CChunkToolDlg::OnOK() {
    this->ApplySizeValue();
    this->ReturnFocusToView();
}

// Esc or the close button: puts the tool down, which hides the window.
void CChunkToolDlg::OnCancel() {
    if (HasSession() && this->m_tool != WOWEDITCHUNKTOOL_NONE && WowEditTerrainGetChunkTool() == this->m_tool && AfxGetMainWnd()) {
        AfxGetMainWnd()->SendMessage(WM_COMMAND, this->m_tool == WOWEDITCHUNKTOOL_HOLES ? ID_TOOL_HOLES : ID_TOOL_IMPASSABLE);
    }

    this->ShowWindow(SW_HIDE);
}

// The keyboard back to the 3D view, so the camera keys keep working.
void CChunkToolDlg::ReturnFocusToView() {
    if (CWowEditView* view = theApp.GetView()) {
        view->SetFocus();
    }
}
