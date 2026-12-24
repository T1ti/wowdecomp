#ifndef WOWEDIT_SOURCE_APP_WOWEDITBAKEDNPCS_H
#define WOWEDIT_SOURCE_APP_WOWEDITBAKEDNPCS_H

// WowEdit: the baked textures of humanoid NPCs (port).
//
// The client composes a player's skin texture from the skin, the face, the hair and the clothes while it runs, but
// takes an NPC's ready made: Textures\BakedNpcTextures\<BakeName>, of the display's CreatureDisplayInfoExtra record. So
// a new record, or one with other clothes, needs its texture made. Blizzard's tool for it is not known; its newer
// textures are called CreatureDisplayExtra-<ID>.blp, which is the name to give a new record. (The older names are 128
// bits in hexadecimal, of something that is neither in the record nor the texture.)
//
// The texture is composed here by the client's own code for players (CCharacterComponent), and written as Blizzard's:
// 256x256, DXT1, with mipmaps.
//
// Console: bakeNpc <CreatureDisplayInfoExtra ID> [file] bakes one record, into the project or to the file.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

// The records whose texture is missing from the client data and the project, and those whose texture is one of the
// project's.
void WowEditCountBakedNpcs(uint32_t& missing, uint32_t& inProject);
// Makes the missing ones, and the project's again if asked. Returns how many it made.
uint32_t WowEditBakeNpcs(bool again, uint32_t& failed);
// Makes the texture of a record: into the project, by its name, or to the file if not null. False when it could not
// (the console tells why).
bool WowEditBakeNpc(int32_t extraId, const char* fileName);
void WowEditBakedNpcsInitialize();

#endif

#endif
