#ifndef WOW_SOURCE_OBJECT_ITEM_H
#define WOW_SOURCE_OBJECT_ITEM_H

#include <cstddef>
#include <cstdint>
#include <windows.h>
#include "WoW/Source/Object/Object.h"
#include "WoW/Source/Object/WGUID.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Common/ItemTypes.h"

class CGItemData;

class CGItem {
    public:
    static const int32_t NUM_MIRROR_FIELDS = 47;
    static const uint32_t s_mirrorFields[NUM_MIRROR_FIELDS];

    static uint32_t DescriptorToMirrorOffset(uint32_t offset, uint32_t size, int32_t local, uint32_t base);
    static uint32_t GetSavedIndexFromDataIndex(uint32_t index, uint32_t count, int32_t unused_local);
    static int32_t TotalFieldsSaved();
    static uint32_t GetDataSize();
    static uint32_t TotalFields() {
        return GetDataSize() / sizeof(uint32_t);
    }

    /* 0004 */ CGItemData* m_item;
    /* 0008 */ void* m_itemMirror;

    virtual uint32_t GetItemStaticFlags(int32_t index) const = 0;
    bool IsPetition() const;

    // INLINED (name inferred)
    bool IsWrapped() const;


    int32_t GetSpellCharges(int32_t slot) const;
    BOOL IsUsable() const;
    int32_t GetStackCount() const;
    const WOWGUID& GetOwner() const;
    const WOWGUID& GetContainedIn() const;
    const WOWGUID& GetCreator() const;
    uint32_t GetItemDynamicFlags() const;
    uint32_t GetExpiration() const;
    int32_t GetPetitionID() const;
    uint32_t GetEnchantmentID(int32_t slot) const;
    uint32_t GetEnchantmentExpiration(int32_t slot) const;
    int32_t GetEnchantmentCharges(int32_t slot);
    uint32_t GetDurability() const;
    uint32_t GetMaxDurability() const;
    int32_t GetNumPetitionSignatures() const;
};

struct ItemEnchantment {
    /* 0000 */ uint32_t id;
    /* 0004 */ uint32_t duration;
    /* 0008 */ int16_t charges;
    /* 000A */ uint16_t unk_000A;
};

class CGItemData {
    public:
    // DWORD indices relative to this data block, not absolute network-field indices.
    enum FIELD_ID : uint32_t {
        ITEM_FIELD_OWNER = 0,
        ITEM_FIELD_CONTAINED = 2,
        ITEM_FIELD_CREATOR = 4,
        ITEM_FIELD_GIFTCREATOR = 6,
        ITEM_FIELD_STACK_COUNT = 8,
        ITEM_FIELD_DURATION = 9,
        ITEM_FIELD_SPELL_CHARGES = 10,
        ITEM_FIELD_FLAGS = 15,
        ITEM_FIELD_ENCHANTMENT_1_1 = 16,
        ITEM_FIELD_ENCHANTMENT_1_3 = 18,
        ITEM_FIELD_ENCHANTMENT_2_1 = 19,
        ITEM_FIELD_ENCHANTMENT_2_3 = 21,
        ITEM_FIELD_ENCHANTMENT_3_1 = 22,
        ITEM_FIELD_ENCHANTMENT_3_3 = 24,
        ITEM_FIELD_ENCHANTMENT_4_1 = 25,
        ITEM_FIELD_ENCHANTMENT_4_3 = 27,
        ITEM_FIELD_ENCHANTMENT_5_1 = 28,
        ITEM_FIELD_ENCHANTMENT_5_3 = 30,
        ITEM_FIELD_ENCHANTMENT_6_1 = 31,
        ITEM_FIELD_ENCHANTMENT_6_3 = 33,
        ITEM_FIELD_ENCHANTMENT_7_1 = 34,
        ITEM_FIELD_ENCHANTMENT_7_3 = 36,
        ITEM_FIELD_ENCHANTMENT_8_1 = 37,
        ITEM_FIELD_ENCHANTMENT_8_3 = 39,
        ITEM_FIELD_ENCHANTMENT_9_1 = 40,
        ITEM_FIELD_ENCHANTMENT_9_3 = 42,
        ITEM_FIELD_ENCHANTMENT_10_1 = 43,
        ITEM_FIELD_ENCHANTMENT_10_3 = 45,
        ITEM_FIELD_ENCHANTMENT_11_1 = 46,
        ITEM_FIELD_ENCHANTMENT_11_3 = 48,
        ITEM_FIELD_ENCHANTMENT_12_1 = 49,
        ITEM_FIELD_ENCHANTMENT_12_3 = 51,
        ITEM_FIELD_PROPERTY_SEED = 52,
        ITEM_FIELD_RANDOM_PROPERTIES_ID = 53,
        ITEM_FIELD_DURABILITY = 54,
        ITEM_FIELD_MAXDURABILITY = 55,
        ITEM_FIELD_CREATE_PLAYED_TIME = 56,
        ITEM_FIELD_PAD = 57,
        ITEM_END = 58,
    };

    // Descriptor spans are measured in DWORDs.
    enum FIELD_SIZE : uint32_t {
        ITEM_FIELD_OWNER_SIZE = 2,
        ITEM_FIELD_CONTAINED_SIZE = 2,
        ITEM_FIELD_CREATOR_SIZE = 2,
        ITEM_FIELD_GIFTCREATOR_SIZE = 2,
        ITEM_FIELD_SPELL_CHARGES_SIZE = 5,
        ITEM_FIELD_ENCHANTMENT_1_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_2_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_3_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_4_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_5_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_6_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_7_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_8_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_9_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_10_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_11_1_SIZE = 2,
        ITEM_FIELD_ENCHANTMENT_12_1_SIZE = 2,
    };


    // Zero-based indices in the contiguous enchantment update-field array.
    enum ENCHANTMENT_SLOT : int32_t {
        PERMANENT = 0,
        PETITION = 0,
        TEMPORARY = 1,
        SOCKET_1 = 2,
        SOCKET_2 = 3,
        SOCKET_3 = 4,
        SOCKET_BONUS = 5,
        PRISMATIC = 6,
        RANDOM_PROPERTY_1 = 7,
        RANDOM_PROPERTY_2 = 8,
        RANDOM_PROPERTY_3 = 9,
        RANDOM_PROPERTY_4 = 10,
        RANDOM_PROPERTY_5 = 11,
    };

    static const int32_t NUM_ENCHANTMENTS = 12;
    static const int32_t NUM_FIELDS = 58;
    /* 0000 */ WOWGUID m_itemFieldOwner;
    /* 0008 */ WOWGUID m_itemFieldContained;
    /* 0010 */ WOWGUID m_itemFieldCreator;
    /* 0018 */ WOWGUID m_itemFieldGiftcreator;
    /* 0020 */ int32_t m_itemFieldStackCount;
    /* 0024 */ uint32_t m_itemFieldDuration;
    /* 0028 */ int32_t m_itemFieldSpellCharges [FIELD_SIZE::ITEM_FIELD_SPELL_CHARGES_SIZE];
    /* 003C */ uint32_t m_itemFieldFlags;
    // Keep one contiguous 12-record update-field array: native generic readers
    // use a 12-byte stride and the mirror handler covers the whole 0x90-byte span.
    // Zero-based slots 2..4 hold gem enchantments; 5 holds the socket bonus;
    // 6 holds the prismatic-socket enchantment. These roles do not change the
    // shared record representation or the full-array enchantment scans.
    /* 0040 */ ItemEnchantment m_itemFieldEnchantment [NUM_ENCHANTMENTS];
    /* 00D0 */ uint32_t m_itemFieldPropertySeed;
    /* 00D4 */ int32_t m_itemFieldRandomPropertiesId;
    /* 00D8 */ uint32_t m_itemFieldDurability;
    /* 00DC */ uint32_t m_itemFieldMaxdurability;
    /* 00E0 */ uint32_t m_itemFieldCreatePlayedTime;
    /* 00E4 */ uint32_t m_itemFieldPad;
};

// INLINED (name inferred)
inline int32_t CGItem::GetSpellCharges(int32_t slot) const {
    STORM_ASSERT(slot >= 0);
    STORM_ASSERT(slot < NUM_ITEM_SPELLS);
    return this->m_item->m_itemFieldSpellCharges[slot];
}

// INLINED
inline int32_t CGItem::GetStackCount() const {
    return this->m_item->m_itemFieldStackCount;
}

// INLINED
inline const WOWGUID& CGItem::GetOwner() const {
    return this->m_item->m_itemFieldOwner;
}

// INLINED
inline const WOWGUID& CGItem::GetContainedIn() const {
    return this->m_item->m_itemFieldContained;
}

// INLINED
inline const WOWGUID& CGItem::GetCreator() const {
    return this->m_item->m_itemFieldCreator;
}

// INLINED
inline uint32_t CGItem::GetItemDynamicFlags() const {
    return this->m_item->m_itemFieldFlags;
}

// INLINED
inline uint32_t CGItem::GetExpiration() const {
    return this->m_item->m_itemFieldDuration;
}

// INLINED
inline int32_t CGItem::GetPetitionID() const {
    return this->IsPetition() ? this->m_item->m_itemFieldEnchantment[CGItemData::ENCHANTMENT_SLOT::PETITION].id : 0;
}

// INLINED
inline uint32_t CGItem::GetDataSize() {
    return sizeof(CGObjectData) + sizeof(CGItemData);
}

inline bool CGItem::IsWrapped() const {
    return (this->m_item->m_itemFieldFlags & ITEM_DYNAMIC_FLAGS::ITEM_DFLAG_WRAPPED) != 0;
}

#endif
