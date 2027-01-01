#include "WoW/Source/Ui/LootFrame.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/DB/DBClient/DBCacheInstances.h"
#include "WoW/Source/DB/DBClient/DBClient.h"
#include "WoW/Source/Object/ItemStats.h"
#include "WoW/Source/Object/ObjectClient/Bag_C.h"
#include "WoW/Source/Object/ObjectClient/GameObject_C.h"
#include "WoW/Source/Object/ObjectClient/Item_C.h"
#include "WoW/Source/Object/ObjectClient/Player_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/SoundInterface/SoundInterface2.h"
#include "WoW/Source/UIUtil/Tooltip.h"
#include "WoW/Source/Ui/GameUI.h"
#include "WoW/Source/Ui/Types.h"
#include "WoW/Source/WowSvcs/WowSvcsClient/ClientServices.h"
#include "Engine/Source/Base/CDataStore.h"
#include <cstring>
#include <cstdint>
#include "Engine/Source/FrameScript/FrameScript_Object.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/Os/Time.h"
#include "WoW/Source/Object/ObjectClient/LootRoll.h"
#include "WoW/Source/Game/GameClient/NameCache.h"
#include "Engine/Source/FrameXML/LoadXML.h"
#include "Engine/Source/Frame/CSimpleTexture.h"
#include "WoW/Source/UIUtil/PortraitButton.h"

// STATIC: 0x00D38130
static const int32_t MAX_CURRENCY_TYPES = 3;

static uint32_t s_currencyMultiplier[MAX_CURRENCY_TYPES];

// STATIC: 0x00AF4914
static const char* s_currencyAmountTokens[3] = { "COPPER_AMOUNT", "SILVER_AMOUNT", "GOLD_AMOUNT" };

// STATIC: 0x00AF4920
static const char* s_currencyTextureTokens[3] = { "COPPER_AMOUNT_TEXTURE", "SILVER_AMOUNT_TEXTURE", "GOLD_AMOUNT_TEXTURE" };

// STATIC: 0x00AF492C
static const char* s_currencySymbolTokens[3] = { "COPPER_AMOUNT_SYMBOL", "SILVER_AMOUNT_SYMBOL", "GOLD_AMOUNT_SYMBOL" };

// STATIC: 0x00D3813C
static uint8_t s_lootInitialized;


// VERIFY: c5565767 manual
// OFFSET: 0x007E7C70
void CurrencyBreakdown(int32_t amount, int32_t* coins) {
    STORM_ASSERT(s_lootInitialized);
    STORM_ASSERT(coins);

    for (int32_t denomination = 2; denomination; denomination--) {
        STORM_ASSERT(s_lootInitialized);
        STORM_ASSERT(denomination >= 0 && denomination < MAX_CURRENCY_TYPES);
        int32_t multiplier = static_cast<int32_t>(s_currencyMultiplier[denomination]);

        if (amount < multiplier) {
            coins[denomination] = 0;
        } else {
            coins[denomination] = amount / multiplier;
            amount %= multiplier;
        }
    }

    coins[0] = amount;
}

// VERIFY: b3b4c460 auto
// OFFSET: 0x007E7CC0
void GetCurrencyIcon(int32_t amount, char* buffer, uint32_t size) {
    const char* path = ClientDBStringLookup(SLOOKUP_INVENTORYICONPATH);
    SStrPrintf(buffer, size, "%s%s", path, *path ? "\\" : "");

    if (amount < 10) {
        SStrPack(buffer, "INV_Misc_Coin_05", size);
    } else if (amount < 100) {
        SStrPack(buffer, "INV_Misc_Coin_06", size);
    } else if (amount < 1000) {
        SStrPack(buffer, "INV_Misc_Coin_03", size);
    } else if (amount < 10000) {
        SStrPack(buffer, "INV_Misc_Coin_04", size);
    } else {
        SStrPack(buffer, amount >= 100000 ? "INV_Misc_Coin_02" : "INV_Misc_Coin_01", size);
    }
}

// VERIFY: 4b725563 auto
// OFFSET: 0x007E7D80
void GetCurrencyText(int32_t amount, char* buffer, uint32_t size, const char* separator) {
    int32_t parts[3];
    CurrencyBreakdown(amount, parts);
    *buffer = 0;

    for (int32_t i = 2; i >= 0; i--) {
        int32_t value = parts[i];

        if (!value) {
            continue;
        }

        if (*buffer) {
            SStrPack(buffer, separator, size);
        }

        char text[1024];
        SStrPrintf(text, sizeof(text), FrameScript_GetText(s_currencyAmountTokens[i], -1, GENDER_NOT_APPLICABLE), value);
        SStrPack(buffer, text, size);
    }
}

// VERIFY: cde3bd49 auto
// OFFSET: 0x007E7E10
void GetCurrencyTextureString(int32_t amount, char* buffer, uint32_t size, int32_t height) {
    if (!amount) {
        SStrPrintf(buffer, size, FrameScript_GetText(s_currencyTextureTokens[0], -1, GENDER_NOT_APPLICABLE), 0, height, height);
        return;
    }

    int32_t parts[3];
    CurrencyBreakdown(amount, parts);
    *buffer = 0;

    for (int32_t i = 2; i >= 0; i--) {
        int32_t value = parts[i];

        if (!value) {
            continue;
        }

        if (*buffer) {
            SStrPack(buffer, " ", size);
        }

        char text[1024];
        SStrPrintf(text, sizeof(text), FrameScript_GetText(s_currencyTextureTokens[i], -1, GENDER_NOT_APPLICABLE), value, height, height);
        SStrPack(buffer, text, size);
    }
}

// VERIFY: 072a9880 auto
// OFFSET: 0x007E7EE0
void GetCurrencyShortText(int32_t amount, char* buffer, uint32_t size, const char* separator) {
    if (!amount) {
        SStrPrintf(buffer, size, "%d%s", 0, FrameScript_GetText(s_currencySymbolTokens[0], -1, GENDER_NOT_APPLICABLE));
        return;
    }

    int32_t parts[3];
    CurrencyBreakdown(amount, parts);
    *buffer = 0;

    for (int32_t i = 2; i >= 0; i--) {
        int32_t value = parts[i];

        if (!value) {
            continue;
        }

        if (*buffer) {
            SStrPack(buffer, separator, size);
        }

        char text[1024];
        SStrPrintf(text, sizeof(text), "%d%s", value, FrameScript_GetText(s_currencySymbolTokens[i], -1, GENDER_NOT_APPLICABLE));
        SStrPack(buffer, text, size);
    }
}

// VERIFY: 4a4538a7 auto
// OFFSET: 0x007E7FA0
void LootInitialize() {
    s_currencyMultiplier[0] = 1;
    s_currencyMultiplier[1] = 100;
    s_currencyMultiplier[2] = 10000;
    s_lootInitialized = 1;
}

// VERIFY: 58a0373b auto
// OFFSET: 0x007E7FD0
void LootDestroy() {
    s_lootInitialized = 0;
}
