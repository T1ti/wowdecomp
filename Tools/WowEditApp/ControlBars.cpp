#include "StdAfx.h"
#include "ControlBars.h"
#include <cstdio>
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
