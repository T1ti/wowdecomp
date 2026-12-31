#include <cfloat>
#include <cstdint>
#include <cstdlib>
#include "SRgn.h"
#include "Engine/Source/Storm/H/SCritSect.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "Engine/Source/Storm/H/storm.h"

#define SOURCE_NEWRECT 0x1
#define SOURCE_OVERLAPPED 0x2
#define SOURCE_PARAMONLY 0x10000

// STATIC: 0x00CB7408
static TSExportTableSyncReuse<RGN, HSRGN, HLOCKEDRGN, CCritSect> s_rgntable;

// VERIFY: 6020b8a4 manual
// OFFSET: 0x00776070
static int32_t IsNullRect(const RECTF* rect) {
    return rect->left >= rect->right || rect->bottom >= rect->top;
}

// INLINED
static int32_t CheckForIntersection(const RECTF* sourcerect, const RECTF* targetrect) {
    return sourcerect->left < targetrect->right && sourcerect->bottom < targetrect->top && sourcerect->right > targetrect->left && sourcerect->top > targetrect->bottom;
}

// INLINED
static int32_t CompareRects(const RECTF* rect1, const RECTF* rect2) {
    return rect1->left == rect2->left && rect1->bottom == rect2->bottom && rect1->right == rect2->right && rect1->top == rect2->top;
}

// INLINED
static void DeleteRect(RECTF* rect) {
    rect->left = FLT_MAX;
    rect->bottom = FLT_MAX;
    rect->right = FLT_MAX;
    rect->top = FLT_MAX;
}

// INLINED
static void DeleteSourceRect(TSGrowableArray<_SOURCE>* sourcearray, uint32_t index) {
    _SOURCE* source = &(*sourcearray)[index];
    DeleteRect(&source->rect);
    source->param = nullptr;
    source->sequence = -1;
    source->flags = 0;
}

// VERIFY: 60491716 manual
// OFFSET: 0x00776140
static void ProcessBooleanOperation(TSGrowableArray<_SOURCE>* sourcearray, int32_t combinemode) {
    for (uint32_t i = 0; i < sourcearray->Count(); i++) {
        _SOURCE* source = &(*sourcearray)[i];

        switch (combinemode) {
            case SRGN_AND:
                if (!(source->flags & SOURCE_OVERLAPPED)) {
                    DeleteSourceRect(sourcearray, i);
                }
                break;
            case SRGN_XOR:
                if (source->flags & SOURCE_OVERLAPPED) {
                    DeleteSourceRect(sourcearray, i);
                }
                break;
            case SRGN_DIFF:
                if (source->flags & (SOURCE_NEWRECT | SOURCE_OVERLAPPED)) {
                    DeleteSourceRect(sourcearray, i);
                }
                break;
            case SRGN_COPY:
                if (source->flags & SOURCE_NEWRECT) {
                    DeleteSourceRect(sourcearray, i);
                }
                break;
            default:
                break;
        }

        source->flags = 0;
    }
}

// VERIFY: e160523f manual
// OFFSET: 0x00776260
static void AddSourceRect(TSGrowableArray<_SOURCE>* sourcearray, const RECTF* rect, void* param, int32_t sequence, uint32_t flags) {
    _SOURCE* source = sourcearray->New();
    source->rect = *rect;
    source->param = param;
    source->sequence = sequence;
    source->flags = flags;
}

// VERIFY: 08c9fdeb manual
// OFFSET: 0x007762A0
static void FragmentSourceRectangles(TSGrowableArray<_SOURCE>* sourcearray, uint32_t firstindex, uint32_t lastindex, int32_t previousoverlap, const RECTF* rect, void* param, int32_t sequence) {
    int32_t overlapsexisting = previousoverlap;

    for (uint32_t index = firstindex; index < lastindex; index++) {
        const RECTF* checkrect = &(*sourcearray)[index].rect;

        if (!CheckForIntersection(checkrect, rect)) {
            continue;
        }

        if (CompareRects(checkrect, rect)) {
            (*sourcearray)[index].flags |= SOURCE_OVERLAPPED;
            overlapsexisting = 1;
            continue;
        }

        const RECTF* overlaprect[2] = { rect, checkrect };
        int32_t minleft = checkrect->left < rect->left;
        int32_t maxleft = rect->left < checkrect->left;
        int32_t minbottom = checkrect->bottom < rect->bottom;
        int32_t maxbottom = rect->bottom < checkrect->bottom;
        int32_t minright = checkrect->right < rect->right;
        int32_t maxright = rect->right < checkrect->right;
        int32_t mintop = checkrect->top < rect->top;
        int32_t maxtop = rect->top < checkrect->top;

        RECTF newrect[5];
        newrect[0].left = overlaprect[minbottom]->left;
        newrect[0].bottom = overlaprect[minbottom]->bottom;
        newrect[0].right = overlaprect[minbottom]->right;
        newrect[0].top = overlaprect[maxbottom]->bottom;
        newrect[1].left = overlaprect[maxtop]->left;
        newrect[1].bottom = overlaprect[mintop]->top;
        newrect[1].right = overlaprect[maxtop]->right;
        newrect[1].top = overlaprect[maxtop]->top;
        newrect[2].left = overlaprect[minleft]->left;
        newrect[2].bottom = overlaprect[maxbottom]->bottom;
        newrect[2].right = overlaprect[maxleft]->left;
        newrect[2].top = overlaprect[mintop]->top;
        newrect[3].left = overlaprect[minright]->right;
        newrect[3].bottom = overlaprect[maxbottom]->bottom;
        newrect[3].right = overlaprect[maxright]->right;
        newrect[3].top = overlaprect[mintop]->top;
        newrect[4].left = overlaprect[maxleft]->left;
        newrect[4].bottom = overlaprect[maxbottom]->bottom;
        newrect[4].right = overlaprect[minright]->right;
        newrect[4].top = overlaprect[mintop]->top;

        int32_t overlaps[5][2];

        for (int32_t i = 0; i < 5; i++) {
            if (IsNullRect(&newrect[i])) {
                overlaps[i][0] = 0;
                overlaps[i][1] = 0;
            } else {
                overlaps[i][0] = CheckForIntersection(rect, &newrect[i]);
                overlaps[i][1] = CheckForIntersection(checkrect, &newrect[i]);
            }
        }

        for (int32_t i = 0; i < 5; i++) {
            if (overlaps[i][0]) {
                FragmentSourceRectangles(sourcearray, index + 1, lastindex, overlapsexisting || overlaps[i][1], &newrect[i], param, sequence);
            }

            if (overlaps[i][1]) {
                _SOURCE* source = &(*sourcearray)[index];
                AddSourceRect(sourcearray, &newrect[i], source->param, source->sequence, (source->flags & ~(SOURCE_NEWRECT | SOURCE_OVERLAPPED)) | (overlaps[i][0] ? SOURCE_OVERLAPPED : 0));
            }
        }

        DeleteSourceRect(sourcearray, index);
        return;
    }

    AddSourceRect(sourcearray, rect, param, sequence, (overlapsexisting ? SOURCE_OVERLAPPED : 0) | SOURCE_NEWRECT);
}

// VERIFY: c9c28f6e manual
// OFFSET: 0x007767C0
static void OptimizeSource(TSGrowableArray<_SOURCE>* sourcearray) {
    uint32_t index = 0;

    while (index < sourcearray->Count()) {
        if (IsNullRect(&(*sourcearray)[index].rect)) {
            uint32_t count = sourcearray->Count() - 1;
            (*sourcearray)[index] = (*sourcearray)[count];
            sourcearray->SetCount(count);
        } else {
            index++;
        }
    }
}

// INLINED
static void InvalidateRegion(RGN* rgn) {
    rgn->dirty = 1;
    DeleteRect(&rgn->foundparamsrect);
}

// INLINED
static void ClearRegion(RGN* rgn) {
    rgn->source.SetCount(0);
    rgn->combined.SetCount(0);
    rgn->foundparams.SetCount(0);
    DeleteRect(&rgn->foundparamsrect);
    rgn->sequence = 0;
    rgn->dirty = 0;
}

// VERIFY: ddb70c17 auto
// OFFSET: 0x00776900
RGN::~RGN() {
}

// VERIFY: ece264b9 manual
// OFFSET: 0x00776AB0
void STORMAPI SRgnDestroy() {
    s_rgntable.Destroy();
}

// VERIFY: 182f77be manual
// OFFSET: 0x00777420
void STORMAPI SRgnCombineRectf(HSRGN handle, const RECTF* rect, void* param, int32_t combinemode) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (!rect) {
        DebugValidate("rect");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (combinemode < SRGN_AND) {
        DebugValidate("combinemode >= 1");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (combinemode > SRGN_PARAMONLY) {
        DebugValidate("combinemode <= 6");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.Lock(handle, &lockedhandle, 0);

    if (!rgn) {
        return;
    }

    if (combinemode == SRGN_OR || combinemode == SRGN_PARAMONLY) {
        if (!IsNullRect(rect)) {
            AddSourceRect(&rgn->source, rect, param, ++rgn->sequence, combinemode == SRGN_PARAMONLY ? SOURCE_PARAMONLY : 0);
        }
    } else {
        if (!IsNullRect(rect)) {
            FragmentSourceRectangles(&rgn->source, 0, rgn->source.Count(), 0, rect, param, ++rgn->sequence);
        }

        ProcessBooleanOperation(&rgn->source, combinemode);
        OptimizeSource(&rgn->source);
    }

    InvalidateRegion(rgn);
    s_rgntable.Unlock(lockedhandle);
}

// VERIFY: 31d5dafb manual
// OFFSET: 0x00777590
void STORMAPI SRgnGetBoundingRectf(HSRGN handle, RECTF* rect) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (!rect) {
        DebugValidate("rect");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    rect->left = FLT_MAX;
    rect->bottom = FLT_MAX;
    rect->right = FLT_MIN;
    rect->top = FLT_MIN;

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.Lock(handle, &lockedhandle, 0);

    if (!rgn) {
        return;
    }

    const _SOURCE* source = rgn->source.Ptr();
    uint32_t count = rgn->source.Count();

    for (uint32_t i = 0; i < count; i++) {
        if (source[i].flags & SOURCE_PARAMONLY) {
            continue;
        }

        rect->left = source[i].rect.left <= rect->left ? source[i].rect.left : rect->left;
        rect->bottom = source[i].rect.bottom <= rect->bottom ? source[i].rect.bottom : rect->bottom;
        rect->right = source[i].rect.right >= rect->right ? source[i].rect.right : rect->right;
        rect->top = source[i].rect.top >= rect->top ? source[i].rect.top : rect->top;
    }

    s_rgntable.Unlock(lockedhandle);

    if (IsNullRect(rect)) {
        rect->left = 0.0f;
        rect->bottom = 0.0f;
        rect->right = 0.0f;
        rect->top = 0.0f;
    }
}

// VERIFY: 04309b8a manual
// OFFSET: 0x00777940
void STORMAPI SRgnDelete(HSRGN handle) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    s_rgntable.Delete(handle);
}

// VERIFY: 3c5dae2f manual
// OFFSET: 0x00777980
void STORMAPI SRgnCreate(HSRGN* handle, uint32_t reserved) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    *handle = nullptr;

    if (reserved) {
        DebugValidate("!reserved");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.NewLock(handle, &lockedhandle);
    ClearRegion(rgn);
    s_rgntable.Unlock(lockedhandle);
}

#if defined(WOWDECOMP_TOOL_FEATURES)

// The rest of the regions, from 0.5.3 (0x006441E0-0x00645AD0): 3.3.5 only links what its frames need. The combined
// rectangles do not overlap; they are made when they are asked for.

static RECTF RectfFromRecti(const RECT* rect) { // (name inferred)
    return { static_cast<float>(rect->left), static_cast<float>(rect->top), static_cast<float>(rect->right), static_cast<float>(rect->bottom) };
}

static RECT RectiFromRectf(const RECTF& rect) { // (name inferred)
    return { static_cast<LONG>(rect.left), static_cast<LONG>(rect.bottom), static_cast<LONG>(rect.right), static_cast<LONG>(rect.top) };
}

static float MinValue(float a, float b) { // (names inferred)
    return a <= b ? a : b;
}

static float MaxValue(float a, float b) {
    return a >= b ? a : b;
}

static void AddCombinedRect(TSGrowableArray<RECTF>* combinedarray, const RECTF* rect) {
    *combinedarray->New() = *rect;
}

static void DeleteCombinedRect(TSGrowableArray<RECTF>* combinedarray, uint32_t index) {
    DeleteRect(&(*combinedarray)[index]);
}

// Adds what of the rectangle is in none of those from firstindex to lastindex.
static void FragmentCombinedRectangles(TSGrowableArray<RECTF>* combinedarray, uint32_t firstindex, uint32_t lastindex, const RECTF* rect) {
    for (uint32_t index = firstindex; index < lastindex; index++) {
        const RECTF check = (*combinedarray)[index];

        if (!CheckForIntersection(rect, &check)) {
            continue;
        }

        const float bottom = MaxValue(rect->bottom, check.bottom);
        const float top = MinValue(rect->top, check.top);
        const RECTF newrect[4] = {
            { rect->left, rect->bottom, rect->right, check.bottom },
            { rect->left, check.top, rect->right, rect->top },
            { rect->left, bottom, check.left, top },
            { check.right, bottom, rect->right, top },
        };

        for (uint32_t i = 0; i < ARRSIZE(newrect); i++) {
            if (!IsNullRect(&newrect[i])) {
                FragmentCombinedRectangles(combinedarray, index + 1, lastindex, &newrect[i]);
            }
        }

        return;
    }

    AddCombinedRect(combinedarray, rect);
}

// Joins neighbors: whole sides, and of a part of a side the rows that they share.
static void CombineRectangles(TSGrowableArray<RECTF>* combinedarray) {
    for (uint32_t loop0 = 1; loop0 < combinedarray->Count(); loop0++) {
        for (uint32_t loop1 = 0; loop1 < loop0; loop1++) {
            RECTF* rect1 = &(*combinedarray)[loop0];
            RECTF* rect2 = &(*combinedarray)[loop1];

            if (rect1->left == rect2->left && rect1->right == rect2->right && (rect1->bottom == rect2->top || rect2->bottom == rect1->top)) {
                rect1->bottom = MinValue(rect1->bottom, rect2->bottom);
                rect1->top = MaxValue(rect1->top, rect2->top);
                DeleteRect(rect2);
                break;
            }

            if (rect1->left != rect2->right && rect2->left != rect1->right) {
                continue;
            }

            if (rect1->bottom == rect2->bottom && rect1->top == rect2->top) {
                rect1->left = MinValue(rect1->left, rect2->left);
                rect1->right = MaxValue(rect1->right, rect2->right);
                DeleteRect(rect2);
                break;
            }

            if (rect1->bottom < rect2->top && rect2->bottom < rect1->top) {
                const RECTF newrect[5] = {
                    { rect1->left, rect1->bottom, rect1->right, rect2->bottom },
                    { rect2->left, rect2->bottom, rect2->right, rect1->bottom },
                    { rect1->left, rect2->top, rect1->right, rect1->top },
                    { rect2->left, rect1->top, rect2->right, rect2->top },
                    { MinValue(rect1->left, rect2->left), MaxValue(rect1->bottom, rect2->bottom), MaxValue(rect1->right, rect2->right), MinValue(rect1->top, rect2->top) },
                };

                for (uint32_t i = 0; i < ARRSIZE(newrect); i++) {
                    if (!IsNullRect(&newrect[i])) {
                        AddCombinedRect(combinedarray, &newrect[i]);
                    }
                }

                DeleteCombinedRect(combinedarray, loop0);
                DeleteCombinedRect(combinedarray, loop1);
                break;
            }
        }
    }
}

static int SortRectCallback(const void* elem1, const void* elem2) {
    const RECTF* rect1 = static_cast<const RECTF*>(elem1);
    const RECTF* rect2 = static_cast<const RECTF*>(elem2);

    if (rect1->top != rect2->top) {
        return rect1->top > rect2->top ? 1 : -1;
    }

    return rect1->left > rect2->left ? 1 : rect1->left < rect2->left ? -1 : 0;
}

static void ProduceCombinedRectangles(RGN* rgn) {
    TSGrowableArray<RECTF>* combinedarray = &rgn->combined;
    combinedarray->SetCount(0);

    for (uint32_t i = 0; i < rgn->source.Count(); i++) {
        if (!(rgn->source[i].flags & SOURCE_PARAMONLY)) {
            FragmentCombinedRectangles(combinedarray, 0, combinedarray->Count(), &rgn->source[i].rect);
        }
    }

    CombineRectangles(combinedarray);
    qsort(combinedarray->Ptr(), combinedarray->Count(), sizeof(RECTF), SortRectCallback);

    // The deleted ones have come last.
    while (combinedarray->Count() && IsNullRect(&(*combinedarray)[combinedarray->Count() - 1])) {
        combinedarray->SetCount(combinedarray->Count() - 1);
    }

    rgn->dirty = 0;
}

static int SortFoundParamsCallback(const void* elem1, const void* elem2) {
    return static_cast<const _FOUNDPARAM*>(elem1)->sequence - static_cast<const _FOUNDPARAM*>(elem2)->sequence;
}

static void FindSourceParams(RGN* rgn, const RECTF* rect) {
    if (CompareRects(rect, &rgn->foundparamsrect)) {
        return;
    }

    rgn->foundparams.SetCount(0);

    for (uint32_t i = 0; i < rgn->source.Count(); i++) {
        const _SOURCE& source = rgn->source[i];

        if (!CheckForIntersection(rect, &source.rect)) {
            continue;
        }

        uint32_t param = 0;

        while (param < rgn->foundparams.Count() && rgn->foundparams[param].sequence != source.sequence) {
            param++;
        }

        if (param == rgn->foundparams.Count()) {
            _FOUNDPARAM* found = rgn->foundparams.New();
            found->param = source.param;
            found->sequence = source.sequence;
        }
    }

    qsort(rgn->foundparams.Ptr(), rgn->foundparams.Count(), sizeof(_FOUNDPARAM), SortFoundParamsCallback);
    rgn->foundparamsrect = *rect;
}

void STORMAPI SRgnClear(HSRGN handle) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.Lock(handle, &lockedhandle, 0);

    if (!rgn) {
        return;
    }

    ClearRegion(rgn);
    s_rgntable.Unlock(lockedhandle);
}

void STORMAPI SRgnCombineRecti(HSRGN handle, const RECT* rect, void* param, int32_t combinemode) {
    if (!rect) {
        DebugValidate("rect");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    RECTF rectf = RectfFromRecti(rect);
    SRgnCombineRectf(handle, &rectf, param, combinemode);
}

void STORMAPI SRgnDuplicate(HSRGN orighandle, HSRGN* handle, uint32_t reserved) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    *handle = nullptr;

    if (!orighandle) {
        DebugValidate("orighandle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (reserved) {
        DebugValidate("!reserved");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    HLOCKEDRGN origlockedhandle;
    RGN* origrgn = s_rgntable.Lock(orighandle, &origlockedhandle, 0);

    if (!origrgn) {
        return;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.NewLock(handle, &lockedhandle);
    rgn->source = origrgn->source;
    rgn->combined = origrgn->combined;
    rgn->foundparams = origrgn->foundparams;
    rgn->foundparamsrect = origrgn->foundparamsrect;
    rgn->sequence = origrgn->sequence;
    rgn->dirty = origrgn->dirty;
    s_rgntable.Unlock(lockedhandle);
    s_rgntable.Unlock(origlockedhandle);
}

void STORMAPI SRgnGetBoundingRecti(HSRGN handle, RECT* rect) {
    if (!rect) {
        DebugValidate("rect");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    RECTF rectf;
    SRgnGetBoundingRectf(handle, &rectf);
    *rect = RectiFromRectf(rectf);
}

// The parameters of what the rectangle touches, in the order they were combined. buffer null: only how many
void STORMAPI SRgnGetRectParamsf(HSRGN handle, const RECTF* rect, uint32_t* numparams, void** buffer) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (!rect) {
        DebugValidate("rect");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (!numparams) {
        DebugValidate("numparams");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (IsNullRect(rect)) {
        *numparams = 0;
        return;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.Lock(handle, &lockedhandle, 0);

    if (!rgn) {
        *numparams = 0;
        return;
    }

    if (rgn->dirty) {
        ProduceCombinedRectangles(rgn);
    }

    FindSourceParams(rgn, rect);

    if (buffer) {
        *numparams = *numparams < rgn->foundparams.Count() ? *numparams : rgn->foundparams.Count();

        for (uint32_t i = 0; i < *numparams; i++) {
            buffer[i] = rgn->foundparams[i].param;
        }
    } else {
        *numparams = rgn->foundparams.Count();
    }

    s_rgntable.Unlock(lockedhandle);
}

void STORMAPI SRgnGetRectParamsi(HSRGN handle, const RECT* rect, uint32_t* numparams, void** buffer) {
    if (!rect) {
        DebugValidate("rect");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    RECTF rectf = RectfFromRecti(rect);
    SRgnGetRectParamsf(handle, &rectf, numparams, buffer);
}

void STORMAPI SRgnGetRectsf(HSRGN handle, uint32_t* numrects, RECTF* buffer) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    if (!numrects) {
        DebugValidate("numrects");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.Lock(handle, &lockedhandle, 0);

    if (!rgn) {
        *numrects = 0;
        return;
    }

    if (rgn->dirty) {
        ProduceCombinedRectangles(rgn);
    }

    if (buffer) {
        *numrects = *numrects < rgn->combined.Count() ? *numrects : rgn->combined.Count();

        for (uint32_t i = 0; i < *numrects; i++) {
            buffer[i] = rgn->combined[i];
        }
    } else {
        *numrects = rgn->combined.Count();
    }

    s_rgntable.Unlock(lockedhandle);
}

void STORMAPI SRgnGetRectsi(HSRGN handle, uint32_t* numrects, RECT* buffer) {
    static_assert(sizeof(RECT) == sizeof(RECTF), "SRgnGetRectsi converts in place");
    RECTF* rects = reinterpret_cast<RECTF*>(buffer);
    SRgnGetRectsf(handle, numrects, rects);

    for (uint32_t i = 0; buffer && i < *numrects; i++) {
        buffer[i] = RectiFromRectf(rects[i]);
    }
}

int32_t STORMAPI SRgnIsPointInRegionf(HSRGN handle, float x, float y) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.Lock(handle, &lockedhandle, 0);

    if (!rgn) {
        return 0;
    }

    int32_t result = 0;

    for (uint32_t i = 0; i < rgn->source.Count() && !result; i++) {
        const _SOURCE& source = rgn->source[i];
        result = !(source.flags & SOURCE_PARAMONLY) && x >= source.rect.left && y >= source.rect.bottom && x < source.rect.right && y < source.rect.top;
    }

    s_rgntable.Unlock(lockedhandle);
    return result;
}

int32_t STORMAPI SRgnIsPointInRegioni(HSRGN handle, int32_t x, int32_t y) {
    return SRgnIsPointInRegionf(handle, static_cast<float>(x), static_cast<float>(y));
}

// Whether any of the rectangle is in the region
int32_t STORMAPI SRgnIsRectInRegionf(HSRGN handle, const RECTF* rect) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    if (!rect) {
        DebugValidate("rect");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.Lock(handle, &lockedhandle, 0);

    if (!rgn) {
        return 0;
    }

    int32_t result = 0;

    for (uint32_t i = 0; i < rgn->source.Count() && !result; i++) {
        const _SOURCE& source = rgn->source[i];
        result = !(source.flags & SOURCE_PARAMONLY) && CheckForIntersection(rect, &source.rect);
    }

    s_rgntable.Unlock(lockedhandle);
    return result;
}

int32_t STORMAPI SRgnIsRectInRegioni(HSRGN handle, const RECT* rect) {
    if (!rect) {
        DebugValidate("rect");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return 0;
    }

    RECTF rectf = RectfFromRecti(rect);
    return SRgnIsRectInRegionf(handle, &rectf);
}

void STORMAPI SRgnOffsetf(HSRGN handle, float xoffset, float yoffset) {
    if (!handle) {
        DebugValidate("handle");
        SErrSetLastError(STORM_ERROR_INVALID_PARAMETER);
        return;
    }

    HLOCKEDRGN lockedhandle;
    RGN* rgn = s_rgntable.Lock(handle, &lockedhandle, 0);

    if (!rgn) {
        return;
    }

    for (uint32_t i = 0; i < rgn->source.Count(); i++) {
        RECTF& rect = rgn->source[i].rect;
        rect.left += xoffset;
        rect.bottom += yoffset;
        rect.right += xoffset;
        rect.top += yoffset;
    }

    InvalidateRegion(rgn);
    s_rgntable.Unlock(lockedhandle);
}

void STORMAPI SRgnOffseti(HSRGN handle, int32_t xoffset, int32_t yoffset) {
    SRgnOffsetf(handle, static_cast<float>(xoffset), static_cast<float>(yoffset));
}

#endif
