#ifndef WOW_SOURCE_GAME_GAMECLIENT_MINIMAP_H
#define WOW_SOURCE_GAME_GAMECLIENT_MINIMAP_H

#include <cstdint>

template <class T>
class TSGrowableArray;
struct MEMBERINFO;
struct POIDIRECTIONDATA;

static constexpr uint32_t NUM_ZOOMS = 6;

// Tile slots for the indoor (WMO) minimap (inferred name).
static const uint32_t MAX_MINIMAP_TILES = 256;

// Called by CGMinimapFrame to fill its blip lists (inferred).
void MinimapGetPartyMembers(MEMBERINFO* members);
void MinimapGetRaidMembers(MEMBERINFO* members);
int32_t MinimapBuildPOIDirectionData(TSGrowableArray<POIDIRECTIONDATA>* directionData);

#endif
