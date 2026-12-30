#ifndef WOW_TOOLS_GAMEARCHIVES_GAMEARCHIVES_H
#define WOW_TOOLS_GAMEARCHIVES_GAMEARCHIVES_H

// The archives of the game's Data directory, opened with the client's names, order and priorities (s_archives in
// WoW/Source/Client.cpp, WoW/Source/WowServices/PatchFiles.cpp), but for the alternate and streaming ones.
//
// SFile::SetBasePath comes first: the archives are in Data under it.

#include <cstdint>
#include "Engine/Source/BlizzardCore/SFile2-Core.h"
#include "Engine/Source/Storm/H/stpl.h"

// The highest base archive has the first, those under it one less each; patches count up from the second.
static const int32_t GAMEARCHIVE_BASE_PRIORITY = 63;
static const int32_t GAMEARCHIVE_PATCH_PRIORITY = 64;

// Told of an archive that does not open. isFatal: the game needs it, or it is there and has to open (openAll).
typedef void (*GAMEARCHIVES_REPORT)(const char* path, bool isFatal);

// Whether Data has the archives of a language, "enUS"
bool GameArchivesHasLocale(const char* locale);

// Adds the archives to the list, for GameArchivesClose. openAll: an optional one that is there has to open, too.
// False, and none is left open, when one that has to does not.
bool GameArchivesOpen(const char* locale, bool openAll, GAMEARCHIVES_REPORT report, TSGrowableArray<SArchive*>& archives, uint8_t& expansionLevel);
void GameArchivesClose(TSGrowableArray<SArchive*>& archives);

#endif
