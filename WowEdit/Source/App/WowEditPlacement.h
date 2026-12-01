#ifndef WOWEDIT_SOURCE_APP_WOWEDITPLACEMENT_H
#define WOWEDIT_SOURCE_APP_WOWEDITPLACEMENT_H

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class C3Vector;
class CM2Shared;

// WowEdit: placement previews (port). TEST: a first try at the spawning tools, to build the real ones on later; it
// places nothing. A creature (CreatureDisplayInfo ID) or a doodad (M2 or MDX path) follows the terrain cursor as an
// instance of its own in the map's M2 scene, lit and fogged as a placed exterior doodad, until Esc.
bool WowEditPlacementPreviewCreature(int32_t displayId);
bool WowEditPlacementPreviewDoodad(const char* fileName);
bool WowEditPlacementIsActive();
void WowEditPlacementClear();
void WowEditPlacementRefresh();
const char* WowEditPlacementModelPath();
const CM2Shared* WowEditPlacementSharedModel();
void WowEditPlacementUpdate(const C3Vector* position);

#endif

#endif
