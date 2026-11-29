#include "StdAfx.h"
#include "TerrainDlg.h"
#include <cstdio>
#include <cstdlib>
#include <gdiplus.h>
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See TerrainDlg.h.

static const int BRUSH_SIZE_MIN = 1; // yards
static const int BRUSH_SIZE_MAX = 100;
static const int MODE_ICON_SIZE = 32;
static const int MODE_SPACING_X = 84;
static const int MODE_SPACING_Y = 70;

enum BRUSHICON {
    BRUSHICON_DOT,
    BRUSHICON_SOFT,
    BRUSHICON_MEDIUM,
    BRUSHICON_HARD,
    BRUSHICON_PLATEAU,
    BRUSHICON_SMOOTH,
};

struct BrushMode {
    int32_t mode;
    const char* name;
    BRUSHICON icon;
};

static const BrushMode s_modes[] = {
    { WOWEDITBRUSHMODE_VERT, "Vert", BRUSHICON_DOT },
    { WOWEDITBRUSHMODE_HILL_SOFT, "Hill Soft", BRUSHICON_SOFT },
    { WOWEDITBRUSHMODE_HILL_MEDIUM, "Hill Medium", BRUSHICON_MEDIUM },
    { WOWEDITBRUSHMODE_HILL_STRONG, "Hill Strong", BRUSHICON_HARD },
    { WOWEDITBRUSHMODE_PLATEAU, "Plateau", BRUSHICON_PLATEAU },
    { WOWEDITBRUSHMODE_SMOOTH, "Smooth", BRUSHICON_SMOOTH },
};

static_assert(sizeof(s_modes) / sizeof(s_modes[0]) == NUM_WOWEDITBRUSHMODES, "a Terrain window entry for each brush mode");

static bool HasSession() {
    CWowEditDoc* document = theApp.GetDocument();
    return document && document->GetSession();
}

// ---- The mode icons: a brush's profile seen from above, drawn with GDI+ (black, with its alpha).

static void FillDisc(Gdiplus::Graphics& graphics, float radius, BYTE alpha) {
    const float center = MODE_ICON_SIZE / 2.0f;
    Gdiplus::SolidBrush brush(Gdiplus::Color(alpha, 0, 0, 0));
    graphics.FillEllipse(&brush, center - radius, center - radius, radius * 2.0f, radius * 2.0f);
}

// Solid out to the inner radius, fading out to the outer one.
static void FillSoftDisc(Gdiplus::Graphics& graphics, float inner, float outer, BYTE alpha) {
    const float center = MODE_ICON_SIZE / 2.0f;
    Gdiplus::GraphicsPath path;
    path.AddEllipse(center - outer, center - outer, outer * 2.0f, outer * 2.0f);

    Gdiplus::PathGradientBrush brush(&path);
    brush.SetCenterColor(Gdiplus::Color(alpha, 0, 0, 0));
    Gdiplus::Color edge(0, 0, 0, 0);
    INT count = 1;
    brush.SetSurroundColors(&edge, &count);
    brush.SetFocusScales(inner / outer, inner / outer);
    graphics.FillEllipse(&brush, center - outer, center - outer, outer * 2.0f, outer * 2.0f);
}

static void DrawBrushIcon(Gdiplus::Graphics& graphics, BRUSHICON icon) {
    switch (icon) {
        case BRUSHICON_DOT:
            FillDisc(graphics, 6.0f, 255);
            break;

        case BRUSHICON_SOFT:
            FillSoftDisc(graphics, 2.0f, 14.0f, 255);
            break;

        case BRUSHICON_MEDIUM:
            FillSoftDisc(graphics, 6.0f, 12.0f, 255);
            break;

        case BRUSHICON_HARD:
            FillDisc(graphics, 9.0f, 255);
            break;

        case BRUSHICON_PLATEAU: {
            const Gdiplus::PointF outline[] = { { 3.0f, 24.0f }, { 10.0f, 13.0f }, { 22.0f, 13.0f }, { 29.0f, 24.0f } };
            Gdiplus::SolidBrush brush(Gdiplus::Color(255, 0, 0, 0));
            graphics.FillPolygon(&brush, outline, 4);
            break;
        }

        case BRUSHICON_SMOOTH:
            FillSoftDisc(graphics, 6.0f, 12.0f, 110);
            FillDisc(graphics, 4.0f, 255);
            break;
    }
}

static bool MakeModeIcons(CImageList& images) {
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartupInput startup;

    if (Gdiplus::GdiplusStartup(&token, &startup, nullptr) != Gdiplus::Ok) {
        return false;
    }

    bool made = images.Create(MODE_ICON_SIZE, MODE_ICON_SIZE, ILC_COLOR32, 0, NUM_WOWEDITBRUSHMODES) != FALSE;

    for (const BrushMode& mode : s_modes) {
        if (!made) {
            break;
        }

        Gdiplus::Bitmap icon(MODE_ICON_SIZE, MODE_ICON_SIZE, PixelFormat32bppARGB);
        Gdiplus::Graphics graphics(&icon);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
        DrawBrushIcon(graphics, mode.icon);

        // Its pixels (BGRA, unpremultiplied) into a DIB section for the image list.
        Gdiplus::BitmapData pixels;
        const Gdiplus::Rect all(0, 0, MODE_ICON_SIZE, MODE_ICON_SIZE);
        made = false;

        if (icon.LockBits(&all, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &pixels) == Gdiplus::Ok) {
            BITMAPINFO info = {};
            info.bmiHeader.biSize = sizeof(info.bmiHeader);
            info.bmiHeader.biWidth = MODE_ICON_SIZE;
            info.bmiHeader.biHeight = -MODE_ICON_SIZE;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;

            void* bits = nullptr;
            HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);

            if (bitmap) {
                for (int y = 0; y < MODE_ICON_SIZE; y++) {
                    memcpy(static_cast<BYTE*>(bits) + y * MODE_ICON_SIZE * 4, static_cast<const BYTE*>(pixels.Scan0) + y * pixels.Stride, MODE_ICON_SIZE * 4);
                }

                made = images.Add(CBitmap::FromHandle(bitmap), static_cast<CBitmap*>(nullptr)) >= 0;
                DeleteObject(bitmap);
            }

            icon.UnlockBits(&pixels);
        }
    }

    Gdiplus::GdiplusShutdown(token);
    return made;
}

// ---- CTerrainDlg

BEGIN_MESSAGE_MAP(CTerrainDlg, CDialog)
    ON_WM_SIZE()
    ON_WM_GETMINMAXINFO()
    ON_WM_HSCROLL()
    ON_NOTIFY(LVN_ITEMCHANGED, IDC_BRUSH_MODES, &CTerrainDlg::OnModeChanged)
    ON_EN_KILLFOCUS(IDC_BRUSH_SIZE_VALUE, &CTerrainDlg::OnSizeValueKillFocus)
END_MESSAGE_MAP()

CTerrainDlg::CTerrainDlg() {
    this->m_placed = false;
    this->m_refreshing = false;
}

bool CTerrainDlg::Create(CWnd* owner) {
    return CDialog::Create(IDD_TERRAIN_TOOL, owner) != FALSE;
}

BOOL CTerrainDlg::OnInitDialog() {
    CDialog::OnInitDialog();

    this->m_modes.SubclassDlgItem(IDC_BRUSH_MODES, this);
    this->m_modes.SetExtendedStyle(this->m_modes.GetExtendedStyle() | LVS_EX_DOUBLEBUFFER);

    if (MakeModeIcons(this->m_modeIcons)) {
        this->m_modes.SetImageList(&this->m_modeIcons, LVSIL_NORMAL);
    }

    this->m_modes.SetIconSpacing(MODE_SPACING_X, MODE_SPACING_Y);

    for (int i = 0; i < NUM_WOWEDITBRUSHMODES; i++) {
        this->m_modes.InsertItem(i, s_modes[i].name, i);
        this->m_modes.SetItemData(i, static_cast<DWORD_PTR>(s_modes[i].mode));
    }

    static_cast<CSliderCtrl*>(this->GetDlgItem(IDC_BRUSH_STRENGTH))->SetRange(0, 100);
    static_cast<CSliderCtrl*>(this->GetDlgItem(IDC_BRUSH_SIZE))->SetRange(BRUSH_SIZE_MIN, BRUSH_SIZE_MAX);
    static_cast<CSliderCtrl*>(this->GetDlgItem(IDC_BRUSH_FALLOFF))->SetRange(0, 100);

    // The layout the window grows from.
    CRect client;
    this->GetClientRect(&client);
    this->m_initialClient = client.Size();

    CRect window;
    this->GetWindowRect(&window);
    this->m_minimumSize = window.Size();

    for (CWnd* child = this->GetWindow(GW_CHILD); child; child = child->GetWindow(GW_HWNDNEXT)) {
        Child entry;
        entry.window = child->GetSafeHwnd();
        child->GetWindowRect(&entry.rect);
        this->ScreenToClient(&entry.rect);
        this->m_children.push_back(entry);
    }

    return TRUE;
}

void CTerrainDlg::Place() {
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

void CTerrainDlg::OnSize(UINT type, int cx, int cy) {
    CDialog::OnSize(type, cx, cy);

    if (this->m_children.empty() || type == SIZE_MINIMIZED) {
        return;
    }

    // The mode list takes the room; the sliders the width; the size box keeps to the right; the rest keep to the
    // bottom.
    const int dx = cx - this->m_initialClient.cx;
    const int dy = cy - this->m_initialClient.cy;
    HDWP positions = BeginDeferWindowPos(static_cast<int>(this->m_children.size()));

    for (const Child& child : this->m_children) {
        CRect rect = child.rect;

        switch (::GetDlgCtrlID(child.window)) {
            case IDC_BRUSH_MODES:
                rect.right += dx;
                rect.bottom += dy;
                break;

            case IDC_BRUSH_STRENGTH:
            case IDC_BRUSH_SIZE:
            case IDC_BRUSH_FALLOFF:
                rect.right += dx;
                rect.OffsetRect(0, dy);
                break;

            case IDC_BRUSH_SIZE_VALUE:
                rect.OffsetRect(dx, dy);
                break;

            default:
                rect.OffsetRect(0, dy);
                break;
        }

        if (positions) {
            positions = DeferWindowPos(positions, child.window, nullptr, rect.left, rect.top, rect.Width(), rect.Height(), SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    if (positions) {
        EndDeferWindowPos(positions);
    }

    this->m_modes.Arrange(LVA_DEFAULT);
}

void CTerrainDlg::OnGetMinMaxInfo(MINMAXINFO* info) {
    CDialog::OnGetMinMaxInfo(info);

    if (this->m_minimumSize.cx > 0) {
        info->ptMinTrackSize.x = this->m_minimumSize.cx;
        info->ptMinTrackSize.y = this->m_minimumSize.cy * 2 / 3;
    }
}

static bool IsDragging(CWnd* parent, int id) {
    CWnd* capture = CWnd::GetCapture();
    return capture && capture->GetSafeHwnd() == parent->GetDlgItem(id)->GetSafeHwnd();
}

static void SetSlider(CWnd* parent, int id, int position) {
    CSliderCtrl* slider = static_cast<CSliderCtrl*>(parent->GetDlgItem(id));

    if (!IsDragging(parent, id) && slider->GetPos() != position) {
        slider->SetPos(position);
    }
}

void CTerrainDlg::Refresh() {
    if (!this->GetSafeHwnd() || !HasSession()) {
        return;
    }

    const WowEditBrushSettings brush = WowEditTerrainGetBrush();
    this->m_refreshing = true;

    for (int i = 0; i < this->m_modes.GetItemCount(); i++) {
        const bool selected = static_cast<int32_t>(this->m_modes.GetItemData(i)) == brush.mode;

        if (selected != ((this->m_modes.GetItemState(i, LVIS_SELECTED) & LVIS_SELECTED) != 0)) {
            this->m_modes.SetItemState(i, selected ? LVIS_SELECTED : 0, LVIS_SELECTED);
        }
    }

    SetSlider(this, IDC_BRUSH_STRENGTH, static_cast<int>(brush.strength * 100.0f + 0.5f));
    SetSlider(this, IDC_BRUSH_SIZE, static_cast<int>(brush.radius + 0.5f));
    SetSlider(this, IDC_BRUSH_FALLOFF, static_cast<int>(brush.innerFraction * 100.0f + 0.5f));

    if (CWnd::GetFocus() != this->GetDlgItem(IDC_BRUSH_SIZE_VALUE)) {
        this->UpdateSizeValue();
    }

    this->m_refreshing = false;
}

void CTerrainDlg::UpdateSizeValue() {
    char text[32];
    snprintf(text, sizeof(text), "%.0f", WowEditTerrainGetBrush().radius);

    CString current;
    this->GetDlgItemText(IDC_BRUSH_SIZE_VALUE, current);

    if (current != text) {
        this->SetDlgItemText(IDC_BRUSH_SIZE_VALUE, text);
    }
}

void CTerrainDlg::ApplySizeValue() {
    if (!HasSession()) {
        return;
    }

    CString text;
    this->GetDlgItemText(IDC_BRUSH_SIZE_VALUE, text);
    const float radius = static_cast<float>(atof(text));

    if (radius > 0.0f) {
        WowEditBrushSettings brush = WowEditTerrainGetBrush();
        brush.radius = radius;
        WowEditTerrainSetBrush(brush);
    }

    this->UpdateSizeValue();
}

void CTerrainDlg::OnHScroll(UINT code, UINT position, CScrollBar* scrollBar) {
    if (!scrollBar || !HasSession()) {
        return;
    }

    CSliderCtrl* slider = reinterpret_cast<CSliderCtrl*>(scrollBar);
    WowEditBrushSettings brush = WowEditTerrainGetBrush();

    switch (slider->GetDlgCtrlID()) {
        case IDC_BRUSH_STRENGTH:
            brush.strength = static_cast<float>(slider->GetPos()) / 100.0f;
            break;

        case IDC_BRUSH_SIZE:
            brush.radius = static_cast<float>(slider->GetPos());
            break;

        case IDC_BRUSH_FALLOFF:
            brush.innerFraction = static_cast<float>(slider->GetPos()) / 100.0f;
            break;

        default:
            return;
    }

    WowEditTerrainSetBrush(brush);
    this->UpdateSizeValue();

    if (code == TB_ENDTRACK) {
        this->ReturnFocusToView();
    }
}

void CTerrainDlg::OnModeChanged(NMHDR* header, LRESULT* result) {
    const NMLISTVIEW* change = reinterpret_cast<const NMLISTVIEW*>(header);
    *result = 0;

    if (this->m_refreshing || !HasSession() || !(change->uChanged & LVIF_STATE) || !(change->uNewState & LVIS_SELECTED)) {
        return;
    }

    WowEditBrushSettings brush = WowEditTerrainGetBrush();
    brush.mode = static_cast<int32_t>(this->m_modes.GetItemData(change->iItem));
    WowEditTerrainSetBrush(brush);
}

void CTerrainDlg::OnSizeValueKillFocus() {
    this->ApplySizeValue();
}

// Enter: the size typed in.
void CTerrainDlg::OnOK() {
    this->ApplySizeValue();
    this->ReturnFocusToView();
}

// Esc or the close button: puts the terrain tools down, which hides the window.
void CTerrainDlg::OnCancel() {
    if (HasSession() && WowEditTerrainGetBrush().enabled && AfxGetMainWnd()) {
        AfxGetMainWnd()->SendMessage(WM_COMMAND, ID_TOOL_BRUSH);
    }

    this->ShowWindow(SW_HIDE);
}

// The keyboard back to the 3D view, so the camera keys keep working.
void CTerrainDlg::ReturnFocusToView() {
    if (CWowEditView* view = theApp.GetView()) {
        view->SetFocus();
    }
}
