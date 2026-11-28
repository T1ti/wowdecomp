#include "WoW/Source/Ui/UILCD/Windows/LCDCollection.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Ui/UILCD/Windows/LCDGfx.h"

// VERIFY: 33719c71 manual
// OFFSET: 0x0095B820
CLCDCollection::CLCDCollection() {
}

// VERIFY: 246f193d manual
// OFFSET: [0x0095B950, 0x0095BC40]
CLCDCollection::~CLCDCollection() {
    for (CLCDBASE_NODE* node = this->m_Objects.Head(); node; node = this->m_Objects.Next(node)) {
        delete node->m_pObject;
        node->m_pObject = nullptr;
    }

    this->m_Objects.Clear();
}

// VERIFY: 65a7d5fb manual
// OFFSET: 0x0095B850
bool CLCDCollection::AddObject(CLCDBase* object) {
    CLCDBASE_NODE* node = this->m_Objects.NewNode(TSLIST_LINK_BEFORE, 0, 0);
    node->m_pObject = object;
    return true;
}

// VERIFY: 3680e3d0 manual
// OFFSET: 0x0095B9F0
void CLCDCollection::OnDraw(CLCDGfxBase& gfx) {
    if (!this->IsVisible()) {
        return;
    }

    for (CLCDBASE_NODE* node = this->m_Objects.Head(); node; node = this->m_Objects.Next(node)) {
        CLCDBase* pObject = node->m_pObject;
        STORM_ASSERT(0 != pObject); // 3.0: "0 != pObject"

        if (!pObject->IsVisible()) {
            continue;
        }

        pObject->OnPrepareDraw(gfx);
        HRGN region = CreateRectRgn(pObject->GetOrigin().x, pObject->GetOrigin().y, pObject->GetOrigin().x + pObject->GetWidth(), pObject->GetOrigin().y + pObject->GetHeight());
        SelectClipRgn(gfx.GetHDC(), region);
        DeleteObject(region);

        POINT previousOrigin = { 0, 0 };
        SetViewportOrgEx(gfx.GetHDC(), pObject->GetOrigin().x, pObject->GetOrigin().y, &previousOrigin);
        OffsetViewportOrgEx(gfx.GetHDC(), pObject->GetLogicalOrigin().x, pObject->GetLogicalOrigin().y, nullptr);
        pObject->OnDraw(gfx);
        SelectClipRgn(gfx.GetHDC(), nullptr);
        SetViewportOrgEx(gfx.GetHDC(), previousOrigin.x, previousOrigin.y, nullptr);
        OffsetViewportOrgEx(gfx.GetHDC(), 0, 0, nullptr);
    }
}

// VERIFY: c17c2a81 manual
// OFFSET: 0x0095BB90
void CLCDCollection::OnUpdate(uint32_t timestamp) {
    for (CLCDBASE_NODE* node = this->m_Objects.Head(); node; node = this->m_Objects.Next(node)) {
        CLCDBase* pObject = node->m_pObject;
        STORM_ASSERT(0 != pObject); // 3.0: "0 != pObject"
        pObject->OnUpdate(timestamp);
    }

    CLCDBase::OnUpdate(timestamp);
}

// VERIFY: 08a60d21 manual
// OFFSET: 0x0095BBE0
void CLCDCollection::ShowSubscreen(int32_t subscreen) {
    for (CLCDBASE_NODE* node = this->m_Objects.Head(); node; node = this->m_Objects.Next(node)) {
        CLCDBase* pObject = node->m_pObject;
        STORM_ASSERT(0 != pObject); // 3.0: "0 != pObject"

        if (pObject->GetUserData() != -1) {
            pObject->Show(pObject->GetUserData() == subscreen);
        }
    }
}
