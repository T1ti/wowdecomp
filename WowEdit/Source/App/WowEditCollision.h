#ifndef WOWEDIT_SOURCE_APP_WOWEDITCOLLISION_H
#define WOWEDIT_SOURCE_APP_WOWEDITCOLLISION_H

// WowEdit: the WMOs' collision, a button of WoWEdit's Display bar ("Show / Hide WMO Invisible Collision", next to the WMO
// groups'). WoWEdit has it since 2014 (6.0, Warlords of Draenor); its 2010 bar does not.
//
// The reference is a screenshot of the 2014 editor in Draenor's Nagrand, with both buttons on (names are the port's):
//   - Which faces: all that collide, those that are collision only (SMOPoly::F_COLLISION) and those that render and collide
//     themselves (F_RENDER without F_DETAIL), as CMapObj::RenderGroupCollidableFaces picks them. Despite the button's name,
//     not the invisible ones alone: every rock there is drawn whole, and many of Nagrand's rocks have no collision-only face
//     in the files (6.0's 6ng_rockshelfwmo_01m: 1032 faces that render and collide, none collision only).
//   - In place of the WMO groups: nothing of the detailed walls shows outside their simpler collision. So the WMOs toggle
//     hides it too.
//   - The look: white, lit as the exterior WMOs by the time of day (warm white in the sun, bluish gray in the shade), then
//     the edges, a pixel wide, in half transparent blue (measured: the lines' darkest pixels have a brightness of 139, as
//     pure blue at half over the white faces).
// The client's debug renderer of the same faces, CMapObj::RenderGroupCollidable (showMapObjBSP collidable), has the same two
// passes in gray and black under a light of its own. It streams the whole group twice each frame; here each group's faces
// stay in static buffers.

#ifdef WOWDECOMP_TOOL_FEATURES

void WowEditSetMapObjCollision(bool show);
bool WowEditGetMapObjCollision();
// From the world view before the scene renders: whether the WMO groups draw as their collision this frame. Not without the
// overlays (the map stitcher).
void WowEditPrepareMapObjCollision(bool overlays);

#endif

#endif
