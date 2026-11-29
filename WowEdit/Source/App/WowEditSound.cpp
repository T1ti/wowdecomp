#include "WoW/Source/SoundInterface/SoundInterface2.h"

#ifdef WOWDECOMP_TOOL_FEATURES

// The sound kit objects the map holds, without the sound interface (port).
//
// WowEdit does not link SoundInterface: its interface (SI2) follows the player, the game interface and voice chat.
// The world reaches SI2 through its game services (WoW/Source/WorldClient/WorldGameServices.h), which the editor leaves
// empty, but its doodads and chunks still hold sound kit objects (CMapDoodadDef::soundKitObject,
// CMapChunk::soundHandleList) and build sound kit properties. These replace SoundInterface2.cpp's members for them:
// there is no sound to stop, and nothing plays the properties. Linking SoundInterface into the editor would make them
// duplicates.

SE2SoundKitObject::SE2SoundKitObject() {
    this->m_advancedId = 0;
    this->unused_0010 = 0;
}

SE2SoundKitObject::~SE2SoundKitObject() {
}

void SE2SoundKitProperties::ResetToDefaults() {
}

#endif
