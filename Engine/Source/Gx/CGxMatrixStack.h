#ifndef ENGINE_SOURCE_GX_CGXMATRIXSTACK_H
#define ENGINE_SOURCE_GX_CGXMATRIXSTACK_H

#include "Engine/Source/Storm/H/storm.h"
#include <cstddef>
#include <cstdint>
#include "Engine/Source/Tempest/C44Matrix.h"

// 0.5.3's CGxMatrixStack::Push asserts against it.
static const uint32_t Gx_MaxMatrixStackDepth = 4;

class CGxMatrixStack {
    public:
    enum EMatrixFlags {
        F_Identity = 0x1
    };

    /* 0000 */ uint32_t m_level;
    /* 0004 */ int8_t m_dirty;
    /* 0005 */ uint8_t unused_0005[3];
    /* 0008 */ C44Matrix m_mtx [Gx_MaxMatrixStackDepth];
    /* 0108 */ uint32_t m_flags [Gx_MaxMatrixStackDepth];

    CGxMatrixStack();
#if defined(WOWDECOMP_ASSERTIONS)
    // 12213 CGxDevice.h inline destructor; 3.3.5a has no destructor code.
    ~CGxMatrixStack() {
        STORM_ASSERT(m_level == 0);
    }
#endif
    void Identity();

    // INLINED
    void Push() {
        this->m_level++;

        if (this->m_level >= Gx_MaxMatrixStackDepth - 1) {
            this->m_level = Gx_MaxMatrixStackDepth - 1;
        }

        this->m_mtx[this->m_level] = this->m_mtx[this->m_level - 1];
        this->m_flags[this->m_level] = this->m_flags[this->m_level - 1];
        this->m_dirty = 1;
    }

    // INLINED
    void Pop() {
        this->m_dirty = 1;

        if (this->m_level) {
            this->m_level--;
        }
    }

    // INLINED: the top matrix, to write to.
    C44Matrix& Top() {
        this->m_dirty = 1;
        this->m_flags[this->m_level] &= ~F_Identity;
        return this->m_mtx[this->m_level];
    }

    const C44Matrix& TopConst() const { return this->m_mtx[this->m_level]; } // INLINED
};

#endif
