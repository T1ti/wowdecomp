#include "WoW/Source/WorldClient/CMap.h"
#include "Engine/Source/Base/Status.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Services/SysMessage.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/WorldClient/MapLoad.h"

// VERIFY: 6db55b9e manual
// OFFSET: 0x007D9990
HTEXTURE CMap::LoadTexture(const char* fileName) {
    CStatus status;
    HTEXTURE texture = TextureCreate(fileName, CGxTexFlags(GxTex_LinearMipLinear, 1, 1, 0, 0, 0, 1), &status, 0);
    SysMsgAdd(&status);

    if (!texture) {
        DebugLog("Failed to load texture: %s\n", fileName);
    }

    return texture;
}
