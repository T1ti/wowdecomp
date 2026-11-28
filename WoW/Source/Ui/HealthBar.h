#ifndef WOW_SOURCE_UI_HEALTHBAR_H
#define WOW_SOURCE_UI_HEALTHBAR_H

#include "Engine/Source/Storm/H/storm.h"
#include <typeinfo>
#include <cstddef>
#include <cstdint>
#include "Engine/Source/Base/CDataAllocator.h"
#include "Engine/Source/Frame/CSimpleStatusBar.h"
#include "WoW/Source/Object/WGUID.h"

class CGUnit_C;
class CImVector;
class CSimpleFrame;

class CGSimpleHealthBar : public CSimpleStatusBar {
    public:
    static CDataAllocator s_healthBarHeap;
    static void* Alloc(std::size_t bytes) { // (inferred)
        STORM_ASSERT(bytes <= s_healthBarHeap.BytesPerData());
        return s_healthBarHeap.GetData(0, typeid(CGSimpleHealthBar).raw_name(), SLOG_OBJECT);
    }

    static void operator delete(void* ptr);

    /* 02C8 */ WOWGUID m_unitGUID;
    /* 02D0 */ uint32_t m_scaleColor;

    ~CGSimpleHealthBar() override;
    void SetValue(float value) override;
    void SetStatusBarColor(const CImVector& color) override;

    CGSimpleHealthBar(CSimpleFrame* parent);
    void SetUnit(CGUnit_C* unit);

    private:
    void InstallMirrorHandlers();
    void RemoveMirrorHandlers();
};

#endif
