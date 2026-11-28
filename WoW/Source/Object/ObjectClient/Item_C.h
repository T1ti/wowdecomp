#ifndef WOW_SOURCE_OBJECT_OBJECTCLIENT_ITEM_C_H
#define WOW_SOURCE_OBJECT_OBJECTCLIENT_ITEM_C_H

#include "WoW/Common/ComponentCore/Types.h"

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/Magic/MagicClient/SpellEnums.h"
#include "WoW/Source/Object/Item.h"
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"

struct CClientObjCreate;
class CImVector;
class ItemStats_C;
class ItemGroupSoundsRec;
class LockRec;

struct INVENTORYART : public TSHashObject<INVENTORYART, HASHKEY_NONE> {
    /* 0018 */ char* texture;

    ~INVENTORYART();
};

struct ITEMBYNAME : public TSHashObject<ITEMBYNAME, HASHKEY_UTF8I> {
    /* 0018 */ int32_t m_itemId;
};

int32_t GetItemIDByName(const char* name);

extern const uint32_t s_inventoryTypeSlots[INVTYPE_COUNT];

class CGItem_C : public CGObject_C, public CGItem {
    public:
    // Client runtime state, separate from replicated and template item flags.
    enum ITEM_CLIENT_FLAGS : uint32_t {
        ITEM_CLIENT_NONE                     = 0x00000000u,
        ITEM_CLIENT_LOCKED                   = 0x00000001u,
        ITEM_CLIENT_STATS_INITIALIZED        = 0x00000002u,
        ITEM_CLIENT_PURCHASE_DATA_PENDING    = 0x00000004u,
    };

    static const int32_t BIND_TRADE_PERIOD_SECONDS = 7200;

    static void Initialize();
    static void Shutdown();
    struct ItemPurchaseData {
        static const int32_t NUM_REFUND_ITEMS = 5;
        static const int32_t REFUND_PERIOD_SECONDS = 7200;

        /* 0000 */ uint32_t m_money;
        /* 0004 */ uint32_t m_honorPoints;
        /* 0008 */ uint32_t m_arenaPoints;
        /* 000C */ uint32_t m_itemId [NUM_REFUND_ITEMS];
        /* 0020 */ uint32_t m_itemCount [NUM_REFUND_ITEMS];
        /* 0034 */ uint32_t unknown_0034;
        /* 0038 */ uint32_t m_purchasePlayedTime; // Played-time baseline; readers add the refund period.
    };

    static char* BuildItemName(char* buffer, uint32_t size, int32_t itemId, int32_t randomPropertiesId);
    static void GetCooldowns(int32_t itemId, uint32_t& cooldown, uint32_t& categoryCooldown, uint32_t& category);
    static BOOL IsMetal(int32_t materialId);
    static int32_t NumBaseCharges(int32_t itemId);
    static void RemoveNameFromCache(const char* name);
    static const char* GetInventoryArt(int32_t displayId);
    const char* GetInventoryArt() const;
    static void GetInventoryArtPath(char* buffer, uint32_t size, int32_t displayId);
    void GetInventoryArtPath(char* buffer, uint32_t size) const;

    /* 00DC */ TSList<void> m_itemMirrorLists [CGItemData::NUM_FIELDS];
    /* 0394 */ uint32_t m_itemFlags;
    /* 0398 */ CGUnitVirtualItem m_virtualItem;
    private:
    static constexpr int32_t NUM_ITEM_ENCHANTMENTS = CGItemData::NUM_ENCHANTMENTS;

    /* 03A0 */ uint32_t m_expirationTime;
    /* 03A4 */ uint32_t m_enchantmentExpiration [NUM_ITEM_ENCHANTMENTS];

    public:
    /* 03D4 */ ItemPurchaseData* m_itemPurchaseData;
    private:
    /* 03D8 */ const ItemGroupSoundsRec* m_groupSounds;

    public:
    /* 03DC */ uint8_t unknown_03DC [4];

    ~CGItem_C() override;
    void PostReenable() override;
    int32_t GetSelectionHighlightColor(CImVector* outPtr) const override;
    void OnRightClick() override;
    const char* GetObjectName() const override;
    int32_t GetPageTextID(void (*callback)(int32_t, const WOWGUID&, void*, bool)) const override;
    uint32_t GetItemStaticFlags(int32_t index) const override;
    void Disable() override;

    CGItem_C(uint32_t time, const CClientObjCreate& create);
    uint32_t GetBagFamily() const;
    const ItemGroupSoundsRec* GetItemGroupSounds() const { return m_groupSounds; } // (inferred)
    static BOOL CanGoInSlot(int32_t itemId, uint32_t slot, int32_t bypass);
    BOOL CanGoInSlot(uint32_t slot, int32_t bypass);
    uint32_t GetClassID() const;
    int32_t GetCurrentSpellCharges();
    uint32_t GetDisplayID() const;
    uint32_t GetEnchantmentTimeLeft(int32_t slot) const;
    int32_t UseItem(WOWGUID* target, int32_t confirmed);
    static void ConfirmBindOnUse();
    BOOL CanBeUsed();
    uint32_t GetExpirationTimeLeft() const;
    char* GetFullItemName(char* buffer, uint32_t size) const;
    INVENTORY_TYPES GetInventoryType() const;
    static char* GetStatName(uint32_t stat, char* buffer, int32_t size);
    int32_t GetNumSockets();
    int32_t GetOnUseSlot() const;
    int32_t GetPrismaticSocketCount();
    int32_t GetRandomItemSlot() const;
    int32_t GetRandomPropertyPoints() const;
    SHEATHE_TYPE GetSheatheType() const;
    uint32_t GetSpellItemEnchantmentId() const;
    ItemStats_C* GetStats() const;
    uint32_t GetSubtypeID() const;
    int32_t GetUsableSpellCharges() const;
    bool HasEnchantments();
    BOOL HasOnUseEnchant() const;
    bool HasSoulboundEnchant();
    BOOL HasUseEffect();
    bool IsBound();
    void Unlock();
    void Lock();
    static void SignalEvent(CGItem_C* item, uint32_t event);
    static int32_t GetUseSpell(int32_t itemId);
    static int32_t GetRandomPropertyValue(int32_t slot, int32_t randomPropertiesId, int32_t points);
    static BOOL IsLocked(const LockRec* lock, int32_t itemLevel, int32_t* spellId, int32_t* skillValue, int32_t* requiredSkill, int32_t* lockIndex, CGItem_C** key, int32_t* entry);
    int32_t GetRandomPropertyValue(int32_t slot);
    int32_t GetRepairCost();
    int32_t GetEnchantmentSpell(SPELL_EFFECT effect);
    void GetSpellCooldownInfo(uint32_t& cooldown, uint32_t& categoryCooldown, uint32_t& category);
    bool IsBoundForTrade();
    bool IsPetition();
    bool IsInstanceBound() const;
    bool IsPermanentlyBoundForTrade();
    bool IsZoneBound() const;
    void PostInit(uint32_t time, const CClientObjCreate& create, bool reenable);
    void PostInitWithStats();
    void RequestItemCacheInfo();
    void RequestItemPurchaseData();
    void SetItemPurchaseData(ItemPurchaseData* data);
    void SetStorage(uint32_t* storage, uint32_t* saved);
    void SetTranslated();
    void UpdateEnchantments();
    int32_t GetItemEnchantmentVisualID() const;
    void UpdateEnchantmentTime(int32_t slot, int32_t timeLeft);
    void UpdateExpirationTime(int32_t timeLeft);
    void UpdateSockets(uint32_t gem1, uint32_t gem2, uint32_t gem3, uint32_t socketBonus);

    private:
    static WOWGUID s_bindOnUseTarget;
    static WOWGUID s_bindOnUseItem;
};

#endif
