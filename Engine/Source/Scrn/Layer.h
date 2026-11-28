#ifndef ENGINE_SOURCE_SCRN_LAYER_H
#define ENGINE_SOURCE_SCRN_LAYER_H

#include <cstdint>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Storm/H/Types.h"
#include "Engine/Source/Storm/H/stpl.h"

class CILayer : public CHandleObject {
    public:
    /* 0008 */ RECTF rect;
    /* 0018 */ RECTF visible;
    /* 0028 */ float zorder;
    /* 002C */ uint32_t flags;
    /* 0030 */ void* param;
    /* 0034 */ void (*m_paintFunc)(void* param, const RECTF* rect, const RECTF* visible, float elapsedSec);
    /* 0038 */ TSLink<CILayer> zorderlink;

    virtual ~CILayer();
};

void ILayerDestroy();
void ILayerInitialize();

#endif
