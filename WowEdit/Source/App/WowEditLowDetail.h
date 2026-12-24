#ifndef WOWEDIT_SOURCE_APP_WOWEDITLOWDETAIL_H
#define WOWEDIT_SOURCE_APP_WOWEDITLOWDETAIL_H

// WowEdit: rebuilding the open map's horizon terrain, <map>.wdl (port). Saving already updates the tiles it saves; this
// is for tiles another tool changed and WMOs that were removed. WowEditLowDetailFile.h tells how the file is made.
//
// Console: rebuildLowDetail.

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

// Into the project, from all the map's tiles as they are saved. A tile that cannot be read keeps what the file had for
// it. False when the file could not be written (the console tells why).
bool WowEditLowDetailRebuild(uint32_t& tiles, uint32_t& failed);
void WowEditLowDetailInitialize();

#endif

#endif
