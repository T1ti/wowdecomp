#ifndef WOW_TOOLS_MAKEPATCH_BAKEDTEXTURES_H
#define WOW_TOOLS_MAKEPATCH_BAKEDTEXTURES_H

#include "GameFiles.h"

// Humanoid NPCs have their skin and clothes in one texture, textures\BakedNpcTextures\<name>, that their record in
// CreatureDisplayInfoExtra.dbc names. Warns of those the patch's records name and the client will not find; WowEdit
// makes them (Project > Bake NPC Textures). Unlike the minimap's tiles, they go by their name as it is.
void CheckBakedTextures(const GameFiles& files);

#endif
