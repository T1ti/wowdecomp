#include "StdAfx.h"
#include "ControlBars.h"
#include <cstdio>
#include <gdiplus.h>
#include <shlwapi.h>
#include "resource.h"
#include "WowEditApp.h"
#include "WowEditDoc.h"
#include "WowEditView.h"
#include "WowEdit/Source/App/WowEditRenderDistance.h"
#include "WowEdit/Source/WowEditTerrain.h"

// See ControlBars.h.

static const int BRUSH_RADIUS_MIN = 1; // yards
static const int BRUSH_RADIUS_MAX = 100;

static const int s_distanceTexts[NUM_WOWEDITDISTANCES] = { IDC_DISTANCE_TEXT0, IDC_DISTANCE_TEXT1, IDC_DISTANCE_TEXT2, IDC_DISTANCE_TEXT3 };
static const int s_distanceSliders[NUM_WOWEDITDISTANCES] = { IDC_DISTANCE_SLIDER0, IDC_DISTANCE_SLIDER1, IDC_DISTANCE_SLIDER2, IDC_DISTANCE_SLIDER3 };

// The brush and the distances are engine state: nothing to show before the session starts.
static bool HasSession() {
    CWowEditDoc* document = theApp.GetDocument();
    return document && document->GetSession();
}

// ---- Toolbar icons

static const int ICON_SOURCE_SIZE = 64;
static const int ICON_COLUMNS = 32;

// GDI+ reads the PNG and scales it; the image list gets 32-bit bitmaps with their alpha, which the toolbar draws as
// they are (common controls 6) and greys out itself for a disabled button.
bool LoadToolbarIcons(CImageList& images, int size) {
    ULONG_PTR token = 0;
    Gdiplus::GdiplusStartupInput startup;

    if (Gdiplus::GdiplusStartup(&token, &startup, nullptr) != Gdiplus::Ok) {
        return false;
    }

    bool loaded = false;
    HRSRC resource = FindResource(AfxGetResourceHandle(), MAKEINTRESOURCE(IDB_TOOLBAR_ICONS), _T("PNG"));
    HGLOBAL data = resource ? LoadResource(AfxGetResourceHandle(), resource) : nullptr;
    const DWORD bytes = resource ? SizeofResource(AfxGetResourceHandle(), resource) : 0;
    IStream* stream = data ? SHCreateMemStream(static_cast<const BYTE*>(LockResource(data)), bytes) : nullptr;

    if (stream) {
        Gdiplus::Bitmap sheet(stream);
        const int columns = static_cast<int>(sheet.GetWidth()) / ICON_SOURCE_SIZE;
        const int rows = static_cast<int>(sheet.GetHeight()) / ICON_SOURCE_SIZE;

        // All the icons in one row, at the toolbar's size.
        Gdiplus::Bitmap strip(size * columns * rows, size, PixelFormat32bppARGB);
        Gdiplus::Graphics graphics(&strip);
        graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
        graphics.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);

        for (int row = 0; row < rows; row++) {
            for (int column = 0; column < columns; column++) {
                const Gdiplus::Rect target((row * ICON_COLUMNS + column) * size, 0, size, size);
                graphics.DrawImage(&sheet, target, column * ICON_SOURCE_SIZE, row * ICON_SOURCE_SIZE, ICON_SOURCE_SIZE, ICON_SOURCE_SIZE, Gdiplus::UnitPixel);
            }
        }

        // Its pixels (BGRA, unpremultiplied) into a DIB section for the image list.
        Gdiplus::BitmapData pixels;
        const Gdiplus::Rect all(0, 0, static_cast<INT>(strip.GetWidth()), size);

        if (strip.LockBits(&all, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &pixels) == Gdiplus::Ok) {
            BITMAPINFO info = {};
            info.bmiHeader.biSize = sizeof(info.bmiHeader);
            info.bmiHeader.biWidth = static_cast<LONG>(strip.GetWidth());
            info.bmiHeader.biHeight = -size;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;

            void* bits = nullptr;
            HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);

            if (bitmap) {
                for (int y = 0; y < size; y++) {
                    memcpy(static_cast<BYTE*>(bits) + y * info.bmiHeader.biWidth * 4, static_cast<const BYTE*>(pixels.Scan0) + y * pixels.Stride, info.bmiHeader.biWidth * 4);
                }

                images.DeleteImageList();
                loaded = images.Create(size, size, ILC_COLOR32, 0, columns * rows) && images.Add(CBitmap::FromHandle(bitmap), static_cast<CBitmap*>(nullptr)) >= 0;
                DeleteObject(bitmap);
            }

            strip.UnlockBits(&pixels);
        }

        stream->Release();
    }

    Gdiplus::GdiplusShutdown(token);
    return loaded;
}

// ---- CWowEditToolBar

bool CWowEditToolBar::Create(CFrameWnd* frame, UINT barId, DWORD alignment, const TCHAR* title, CImageList& images, const WowEditToolButton* buttons, int count) {
    const DWORD style = WS_CHILD | WS_VISIBLE | alignment | CBRS_GRIPPER | CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_DYNAMIC;

    if (!this->CreateEx(frame, TBSTYLE_FLAT, style, CRect(0, 0, 0, 0), barId)) {
        return false;
    }

    CToolBarCtrl& control = this->GetToolBarCtrl();
    control.SetExtendedStyle(control.GetExtendedStyle() | TBSTYLE_EX_DRAWDDARROWS);
    control.SetImageList(&images);

    if (!this->SetButtons(nullptr, count)) {
        return false;
    }

    for (int i = 0; i < count; i++) {
        if (buttons[i].id) {
            this->SetButtonInfo(i, buttons[i].id, TBBS_BUTTON | buttons[i].style, buttons[i].image);
        } else {
            this->SetButtonInfo(i, ID_SEPARATOR, TBBS_SEPARATOR, 6);
        }
    }

    IMAGEINFO info;
    images.GetImageInfo(0, &info);
    const CSize image(info.rcImage.right - info.rcImage.left, info.rcImage.bottom - info.rcImage.top);
    this->SetSizes(CSize(image.cx + 7, image.cy + 7), image);
    this->SetWindowText(title);
    this->EnableDocking(CBRS_ALIGN_ANY);
    return true;
}

// ---- CWowEditBar

BOOL CWowEditBar::OnCommand(WPARAM wparam, LPARAM lparam) {
    const BOOL handled = CDialogBar::OnCommand(wparam, lparam);

    if (HIWORD(wparam) == BN_CLICKED) {
        this->ReturnFocusToView();
    }

    return handled;
}

void CWowEditBar::ReturnFocusToView() {
    if (CWowEditView* view = theApp.GetView()) {
        view->SetFocus();
    }
}

void CWowEditBar::SetSlider(CWnd* parent, int id, int position) {
    CSliderCtrl* slider = static_cast<CSliderCtrl*>(parent->GetDlgItem(id));

    if (slider && slider->GetPos() != position) {
        slider->SetPos(position);
    }
}

bool CWowEditBar::IsDragging(CWnd* parent, int id) {
    CWnd* capture = CWnd::GetCapture();
    return capture && capture->GetSafeHwnd() == parent->GetDlgItem(id)->GetSafeHwnd();
}

// ---- CToolPaletteBar

BEGIN_MESSAGE_MAP(CToolPaletteBar, CWowEditBar)
    ON_WM_HSCROLL()
END_MESSAGE_MAP()

void CToolPaletteBar::Initialize() {
    static_cast<CSliderCtrl*>(this->GetDlgItem(IDC_BRUSH_RADIUS))->SetRange(BRUSH_RADIUS_MIN, BRUSH_RADIUS_MAX);
    static_cast<CSliderCtrl*>(this->GetDlgItem(IDC_BRUSH_INNER))->SetRange(0, 100);
}

void CToolPaletteBar::OnUpdateCmdUI(CFrameWnd* target, BOOL disableIfNoHandler) {
    CWowEditBar::OnUpdateCmdUI(target, disableIfNoHandler);

    const bool active = HasSession();
    this->GetDlgItem(IDC_BRUSH_RADIUS)->EnableWindow(active);
    this->GetDlgItem(IDC_BRUSH_INNER)->EnableWindow(active);

    if (!active) {
        return;
    }

    const WowEditBrushSettings brush = WowEditTerrainGetBrush();

    if (!IsDragging(this, IDC_BRUSH_RADIUS)) {
        SetSlider(this, IDC_BRUSH_RADIUS, static_cast<int>(brush.radius + 0.5f));
    }

    if (!IsDragging(this, IDC_BRUSH_INNER)) {
        SetSlider(this, IDC_BRUSH_INNER, static_cast<int>(brush.innerFraction * 100.0f + 0.5f));
    }

    this->UpdateTexts();
}

void CToolPaletteBar::UpdateTexts() {
    const WowEditBrushSettings brush = WowEditTerrainGetBrush();
    char text[64];

    snprintf(text, sizeof(text), "Radius: %.0f yards", brush.radius);
    this->SetDlgItemText(IDC_BRUSH_RADIUS_TEXT, text);

    snprintf(text, sizeof(text), "Inner circle: %.0f%% of the radius", brush.innerFraction * 100.0f);
    this->SetDlgItemText(IDC_BRUSH_INNER_TEXT, text);
}

void CToolPaletteBar::OnHScroll(UINT code, UINT position, CScrollBar* scrollBar) {
    if (!scrollBar || !HasSession()) {
        return;
    }

    CSliderCtrl* slider = reinterpret_cast<CSliderCtrl*>(scrollBar);
    WowEditBrushSettings brush = WowEditTerrainGetBrush();

    switch (slider->GetDlgCtrlID()) {
        case IDC_BRUSH_RADIUS:
            brush.radius = static_cast<float>(slider->GetPos());
            break;

        case IDC_BRUSH_INNER:
            brush.innerFraction = static_cast<float>(slider->GetPos()) / 100.0f;
            break;

        default:
            return;
    }

    WowEditTerrainSetBrush(brush);
    this->UpdateTexts();

    if (code == TB_ENDTRACK) {
        this->ReturnFocusToView();
    }
}

// ---- CDistanceBar

BEGIN_MESSAGE_MAP(CDistanceBar, CWowEditBar)
    ON_WM_HSCROLL()
END_MESSAGE_MAP()

static int ToSlider(const WowEditDistanceInfo& info, float value) {
    return static_cast<int>(value * info.sliderScale + 0.5f);
}

void CDistanceBar::Initialize() {
    for (int i = 0; i < NUM_WOWEDITDISTANCES; i++) {
        const WowEditDistanceInfo& info = WowEditGetDistanceInfo(i);
        static_cast<CSliderCtrl*>(this->GetDlgItem(s_distanceSliders[i]))->SetRange(ToSlider(info, info.min), ToSlider(info, info.max));
    }
}

void CDistanceBar::OnUpdateCmdUI(CFrameWnd* target, BOOL disableIfNoHandler) {
    CWowEditBar::OnUpdateCmdUI(target, disableIfNoHandler);

    const bool active = HasSession();

    for (int i = 0; i < NUM_WOWEDITDISTANCES; i++) {
        this->GetDlgItem(s_distanceSliders[i])->EnableWindow(active);

        if (active && !IsDragging(this, s_distanceSliders[i])) {
            const float value = WowEditGetDistance(i);
            SetSlider(this, s_distanceSliders[i], ToSlider(WowEditGetDistanceInfo(i), value));
            this->UpdateText(i, value);
        }
    }
}

void CDistanceBar::UpdateText(int distance, float value) {
    char text[96];
    snprintf(text, sizeof(text), WowEditGetDistanceInfo(distance).label, value);
    this->SetDlgItemText(s_distanceTexts[distance], text);
}

void CDistanceBar::OnHScroll(UINT code, UINT position, CScrollBar* scrollBar) {
    if (!scrollBar || !HasSession()) {
        return;
    }

    const int id = scrollBar->GetDlgCtrlID();
    int distance = 0;

    while (distance < NUM_WOWEDITDISTANCES && s_distanceSliders[distance] != id) {
        distance++;
    }

    if (distance == NUM_WOWEDITDISTANCES) {
        return;
    }

    CSliderCtrl* slider = reinterpret_cast<CSliderCtrl*>(scrollBar);
    const float value = static_cast<float>(slider->GetPos()) / WowEditGetDistanceInfo(distance).sliderScale;
    this->UpdateText(distance, value);

    // The view distance rebuilds the terrain buffers: once the thumb is let go, not at every step of the drag.
    if (distance != WOWEDITDISTANCE_VIEW || code != TB_THUMBTRACK) {
        WowEditSetDistance(distance, value);
    }

    if (code == TB_ENDTRACK) {
        this->ReturnFocusToView();
    }
}
