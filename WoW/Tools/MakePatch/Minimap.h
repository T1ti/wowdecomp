#ifndef WOW_TOOLS_MAKEPATCH_MINIMAP_H
#define WOW_TOOLS_MAKEPATCH_MINIMAP_H

#include "GameFiles.h"

// The minimap's tiles have the MD5 of their contents as their name, with textures\Minimap\md5translate.trs to find them
// by (Minimap.cpp's LoadMD5Names). Takes the patch's tiles, by the name they are found by
// (textures\Minimap\Azeroth\map32_48.blp, textures\Minimap\WMO\...), renames them, and brings the list up to date.
bool TranslateMinimaps(GameFiles& files);

#endif
