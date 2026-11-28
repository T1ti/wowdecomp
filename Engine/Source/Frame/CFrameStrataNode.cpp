#include <cstddef>
#include <cstdint>
#include "Engine/Source/Frame/CFrameStrataNode.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: 7f1b23bd manual
// OFFSET: 0x00495BD0
CFrameStrataNode::CFrameStrataNode() {
    this->pendingFrame = nullptr;
    this->batchDirty = 0;
}

// VERIFY: 8460ba54 auto
// OFFSET: 0x00493E90
int32_t CFrameStrataNode::RemoveFrame(CSimpleFrame* frame) {
    if (!frame->m_strataLink.IsLinked()) {
        return 0;
    }

    if (frame == this->pendingFrame) {
        this->pendingFrame = frame->m_strataLink.Next();
    }

    frame->m_strataLink.Unlink();

    if (!(frame->m_frameFlags & CSimpleFrame::FrameFlags::FRAME_BEING_SCROLLED)) {
        this->batchDirty = -1;
    }

    return this->batchDirty != 0;
}

// VERIFY: e04671c7 manual
// OFFSET: 0x00495C50
CFrameStrataNode::~CFrameStrataNode() {
    this->frames.UnlinkAll();
    this->renderList.UnlinkAll();
}
