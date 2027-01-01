#ifndef ENGINE_SOURCE_FRAME_CLAYOUTFRAME_H
#define ENGINE_SOURCE_FRAME_CLAYOUTFRAME_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Frame/Types.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CRect.h"

class C2Vector;
class CFramePoint;
class CStatus;
class XMLNode;

class CLayoutFrame {
    public:
    // Packed counter, flag-value encoding and callback input values, separate from LayoutFlags.
    enum PackedLayoutValues : uint32_t {
        LAYOUT_VALUE_SHIFT = 8,
        LAYOUT_COUNTER_MASK = 0xFFu,
        LAYOUT_CTOR_PRESERVE_MASK = 0xFF0000FF,
        PROTECTION_SOURCE_MASK = 0xF7FFu,
        PROTECTION_RECURSION_VALUE = 0x800,
        PROTECTION_DEPENDENCY_VALUE = 0x200,
        PROTECTION_DIRTY_VALUE = 0x400,
    };

    enum ResizeLimits : uint32_t {
        RESIZE_RETRY_BUDGET = 6,
        RESIZE_PASS_LIMIT = 32,
    };

    enum LayoutFlags : uint32_t {
        // The low byte is a resize retry counter; it is not part of this flag domain.
        LAYOUT_RECT_VALID = 0x100,
        LAYOUT_DEFERRED_RESIZE = 0x200,
        LAYOUT_RESIZE_PENDING = 0x400,
        LAYOUT_RECT_UNRESOLVED = 0x800,
        LAYOUT_CLAMPED_TO_SCREEN = 0x1000,
        LAYOUT_EXPLICITLY_PROTECTED = 0x10000,
        LAYOUT_DEPENDENCY_PROTECTED = 0x20000,
        LAYOUT_PROTECTION_DIRTY = 0x40000,
        LAYOUT_PROTECTION_RECURSION = 0x80000,
        LAYOUT_RECT_STATE_MASK = 0x900,
        LAYOUT_RESIZE_STATE_MASK = 0xc00,
        LAYOUT_PROTECTED_MASK = 0x30000,
        LAYOUT_PROTECTION_STATE_MASK = 0x70000,
        LAYOUT_PROTECTION_BLOCK_MASK = 0x90000,
    };

    enum GuardFlags : uint32_t {
        GUARD_NONE = 0,
        GUARD_LEFT = 0x01,
        GUARD_TOP = 0x02,
        GUARD_RIGHT = 0x04,
        GUARD_BOTTOM = 0x08,
        GUARD_CENTER_X = 0x10,
        GUARD_CENTER_Y = 0x20,
    };

    struct FRAMENODE : public TSLinkedNode<FRAMENODE> {
        /* 0008 */ CLayoutFrame* frame;
        /* 000C */ uint32_t dependency;
    };

    static void ResizePending();

    /* 0004 */ TSLink<CLayoutFrame> m_resizeLink;
    /* 000C */ CFramePoint* m_points[FRAMEPOINT_NUMPOINTS];
    /* 0030 */ TSList<CLayoutFrame::FRAMENODE, TSGetLink<CLayoutFrame::FRAMENODE> > m_resizeList;
    /* 003C */ GuardFlags m_guard; // Guards recursive frame-point queries.
    /* 0040 */ uint32_t m_layoutFlags;
    /* 0044 */ CRect m_rect;
    /* 0054 */ float m_width;
    /* 0058 */ float m_height;
    /* 005C */ float m_layoutScale;
    /* 0060 */ float m_layoutDepth;
    /* 0064 */ CRect m_resizeRect;

    virtual ~CLayoutFrame();
    virtual void LoadXML(const XMLNode* node, CStatus* status);
    virtual CLayoutFrame* GetLayoutParent();
    virtual void PropagateProtectFlagToParent(uint32_t flag);
    virtual int32_t AreChildrenProtected(int32_t& deferred);
    virtual bool SetLayoutScale(float scale, bool force);
    virtual bool SetLayoutDepth(float depth, bool force);
    virtual void SetWidth(float radius);
    virtual void SetHeight(float radius);
    virtual void SetSize(float width, float height);
    virtual float GetWidth();
    virtual float GetHeight();
    virtual void GetSize(float& width, float& height, BOOL ignoreRect);
    virtual void GetClampRectInsets(float& left, float& right, float& top, float& bottom);
    virtual BOOL IsAttachmentOrigin();
    virtual BOOL CanBeAnchorFor(CLayoutFrame* frame);
    virtual CLayoutFrame* GetLayoutFrameByName(const char* name);
    virtual BOOL IsObjectLoaded();
    protected:
    virtual void OnFrameSizeChanged(const CRect& rect);

    public:
    CLayoutFrame();
    void AddToResizeList();
    int32_t AreDependentsProtected(int32_t& deferred);
    float Bottom();
    int32_t CalculateRect(CRect* rect);
    float CenterX();
    float CenterY();
    int32_t DragBy(CLayoutFrame* top, float offsetX, float offsetY, FRAMEPOINT point);
    int32_t FlattenFrame(CLayoutFrame* relative, float width, float height, float offsetX, float offsetY);
    CFramePoint* GetFramePoint(FRAMEPOINT point);
    int32_t GetFramePointX(const FRAMEPOINT* points, int32_t count, float& x);
    int32_t GetFramePointY(const FRAMEPOINT* points, int32_t count, float& y);
    void GetHorizontalFramePoint(const FRAMEPOINT* points, int32_t count, float& x);
    float GetLayoutScale() const { return this->m_layoutScale; }
    // INLINED (name inferred): 12213 CLayoutFrame.h point lookup.
    CFramePoint* GetPoint(FRAMEPOINT whichPoint) const {
        STORM_ASSERT(whichPoint < sizeof(this->m_points) / sizeof(this->m_points[0])); // 12213: "whichPoint < ARRSIZE(m_points)"
        return this->m_points[whichPoint];
    }
    int32_t IsResizeDeferred() const { return (this->m_layoutFlags & LayoutFlags::LAYOUT_DEFERRED_RESIZE) != 0; } // INLINED
    int32_t GetRect(CRect* rect);
    BOOL HasAnyFramepoints();
    void GetVerticalFramePoint(const FRAMEPOINT* points, int32_t count, float& y);
    uint32_t IsProtected();
    BOOL IsResizeDependency(CLayoutFrame* pNewDependentFrame);
    uint32_t IsResizePending();
    float Left();
    void MarkFramePointsUnused();
    void OnProtectedAttach(CLayoutFrame* frame);
    void OnProtectedDetach(CLayoutFrame* frame);
    void ProtectFramepoints(uint32_t flag);
    int32_t PtInFrameRect(const C2Vector& pt);
    void RegisterResize(CLayoutFrame* frame, uint32_t dependency);
    void Resize(BOOL force);
    float Right();
    void SetAllPoints(CLayoutFrame* relative, int32_t doResize);
    void SetClampedToScreen(int32_t clamped);
    void SetDeferredResize(BOOL enable);
    void SetPoint(FRAMEPOINT point, CLayoutFrame* relative, FRAMEPOINT relativePoint, float offsetX, float offsetY, int32_t doResize);
    void SetProtectFlag(uint32_t flag);
    void SetProtected();
    float Top();
    int32_t UnflattenFrame(CLayoutFrame* relative);
    void UnregisterResize(CLayoutFrame* frame, uint32_t dependency);

    protected:
    void DestroyLayout();
    int32_t OnFrameResize();
};

void GetRectFramePoints(const CRect& rect, C2Vector* points);

#endif
