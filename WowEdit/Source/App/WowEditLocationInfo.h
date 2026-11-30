#ifndef WOWEDIT_SOURCE_APP_WOWEDITLOCATIONINFO_H
#define WOWEDIT_SOURCE_APP_WOWEDITLOCATIONINFO_H

// WowEdit: Location Info, what the cursor mode reports where it clicks (port).
//
// The point the game's world hit test finds under the click (World::Intersect, WowEditPick.h), and what the client's
// own hit-test debug info says of it (World::HitTestDebug, filled by CMap::SetHitTestDebug): the position, the ADT and
// chunk, the chunk's area (with the editor's area edits) and, on a model, the model and the objects it hangs from. It
// is printed to the console and shown on the view until the cursor mode goes off.

#ifdef WOWDECOMP_TOOL_FEATURES

class C3Vector;

void WowEditLocationInfoReport(const C3Vector& start, const C3Vector& end);
void WowEditLocationInfoClear();
// Queues the last report's lines on the Gxu debug draw.
void WowEditLocationInfoDraw();

#endif

#endif
