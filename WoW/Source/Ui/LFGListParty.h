#ifndef WOW_SOURCE_UI_LFGLISTPARTY_H
#define WOW_SOURCE_UI_LFGLISTPARTY_H

#include <cstddef>
#include <cstdint>
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/Object/ObjectClient/Object_C.h"
#include "WoW/Source/Ui/LFGRoles.h"
#include "WoW/Source/Ui/TalentInfo.h"

struct LFGListParty;

struct LFGListPlayer : public TSHashObject<LFGListPlayer, CHashKeyGUID> {
    public:
    /* 0020 */ int32_t indexPlayer;
    /* 0024 */ int32_t indexParty;
    /* 0028 */ LFGListParty* party;
    /* 002C */ uint8_t level;
    /* 002D */ uint8_t m_class;
    /* 002E */ uint8_t race;
    /* 002F */ uint8_t talents[MAX_TALENT_TABS]; // points spent per talent tab
    /* 0034 */ uint32_t armor;
    /* 0038 */ uint32_t spellDamage;
    /* 003C */ uint32_t spellHeal;
    /* 0040 */ uint32_t critMelee;
    /* 0044 */ uint32_t critRanged;
    /* 0048 */ uint32_t critSpell;
    /* 004C */ float mp5;
    /* 0050 */ float mp5Combat;
    /* 0054 */ uint32_t attackPower;
    /* 0058 */ uint32_t agility;
    /* 005C */ uint32_t maxHealth;
    /* 0060 */ uint32_t maxMana;
    /* 0064 */ uint32_t unk_0064;
    /* 0068 */ float avgItemLevel;
    /* 006C */ uint32_t defenseSkill;
    /* 0070 */ uint32_t dodge;
    /* 0074 */ uint32_t block;
    /* 0078 */ uint32_t parry;
    /* 007C */ uint32_t haste;
    /* 0080 */ uint32_t expertise;
    /* 0084 */ int32_t areaID;
    /* 0088 */ uint8_t status; // SearchLFGGetResults "status" (FrameXML LFRFrame.lua)
    /* 008C */ uint32_t leader;
    /* 0090 */ ROLE_FLAGS_8 roles;
    /* 0091 */ char comment[256];
    /* 0198 */ uint64_t unk_0198;
    /* 01A0 */ uint32_t encounterMask;

    LFGListPlayer() : indexPlayer(-1), indexParty(-1), party(nullptr), leader(0) {
    }

    LFGListPlayer(const LFGListPlayer& source);
};

struct LFGListParty : public TSHashObject<LFGListParty, CHashKeyGUID> {
    public:
    /* 0020 */ int32_t indexParty;
    /* 0024 */ char comment[256];
    /* 0124 */ uint8_t roles[3]; // Counts for tank, healer, and damage roles.
    /* 0128 */ uint64_t unk_0128;
    /* 0130 */ uint32_t encounterMask;
    /* 0134 */ TSGrowableArray<LFGListPlayer*> playerList;

    LFGListParty() : indexParty(-1) {
    }

    LFGListParty(const LFGListParty& source);
    void AddPlayer(LFGListPlayer* player);
    void RemovePlayer(LFGListPlayer* player);
    LFGListPlayer* GetMember(uint32_t index) const;
    uint32_t GetNumMembers() const;
    LFGListPlayer* GetLeader() const { return this->playerList.Count() ? this->playerList.m_data[0] : nullptr; } // (inferred)
};

#endif
