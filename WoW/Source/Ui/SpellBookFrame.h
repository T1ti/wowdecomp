#ifndef WOW_SOURCE_UI_SPELLBOOKFRAME_H
#define WOW_SOURCE_UI_SPELLBOOKFRAME_H

#include <cstdint>
#include <windows.h>
#include "Engine/Source/Base/RCString.h"
#include "Engine/Source/Storm/H/stpl.h"
#include "WoW/Source/Object/WGUID.h"
#include "WoW/Source/Ui/TotemInfo.h"
#include "WoW/Source/WowServices/BitField.h"

struct lua_State;
class CGUnit_C;
class CGObject_C;
struct AuraData;

// Spellbook slot capacity for the player and pet spell lists (FrameXML MAXIMUM_LEARNED_SPELLS).
static const uint32_t MAXIMUM_LEARNED_SPELLS = 1024;

struct SpellUsableInfo {
    /* 0000 */ int32_t spellID;
    /* 0004 */ uint8_t usable;
    /* 0005 */ uint8_t noMana;
    /* 0006 */ uint8_t unused_0006[2];
};

struct SpellBookSkillInfo {
    /* 0000 */ int32_t m_skillLine;
    /* 0004 */ uint32_t m_count;
    /* 0008 */ uint32_t m_visibleCount;
};

struct SPELLBYNAME : public TSLinkedNode<SPELLBYNAME> {
    /* 0008 */ int32_t m_spellId;
    /* 000C */ int32_t m_petSpell;
    /* 0010 */ RCString m_subtext;
    /* 001C */ uint32_t m_rank;
};

struct SPELLSBYNAME : public TSHashObject<SPELLSBYNAME, HASHKEY_UTF8I> {
    /* 0018 */ TSList<SPELLBYNAME> m_spells;

    ~SPELLSBYNAME();
};

class CGPlayer_C;
class SpellRec;
class SpellVisualRec;

// Companion list index; names follow the s_companionTypes Lua tokens.
enum COMPANION_TYPE : int32_t {
    COMPANION_TYPE_CRITTER = 0,
    COMPANION_TYPE_MOUNT = 1,
    NUM_COMPANION_TYPES = 2,
    // GetCompanionType result for a non-companion spell; SendCompanionUpdate signals without a type.
    COMPANION_TYPE_NONE = NUM_COMPANION_TYPES,
};

class CGSpellBook {
    friend class CGPlayer_C; // (inferred) uses m_languageSpells
    public:
    // INLINED
    static int32_t GetDuelSpell() { return CGSpellBook::m_duelSpell; }
    static int32_t GetStuckSpell() { return CGSpellBook::m_stuckSpell; }
    static int32_t GetLanguageSpell(uint32_t index) { return CGSpellBook::m_languageSpells[index]; }
    static void GetAppropriateSpellRank(uint32_t* spellId, CGUnit_C* caster, CGUnit_C* target);
    static const char* GetSpellTexture(int32_t slot, int32_t petSpell);
    static BOOL IsSelectedSlot(int32_t slot, int32_t petSpell);
    static int32_t FindSpellByName(const char* name, const char* subtext, int32_t* petSpell);
    static int32_t m_autoRangedSpell;
    static void UpdateCooldowns();
    static BOOL IsTrackingSpell(int32_t spellId);
    static TSGrowableArray<int32_t> m_unlearnedSpells;
    static int32_t m_duelSpell;
    static int32_t m_stuckSpell;
    static uint32_t m_numPetSpells;
    static int32_t m_summonFriendSpell;
    static TSGrowableArray<int32_t> m_companions[NUM_COMPANION_TYPES];

    static void AddKnownSpell(int32_t spellId, BOOL notify, int32_t learned);
    static void AddSpellToNameCache(int32_t spellId, BOOL isPet);
    static void CompanionCallback(int32_t id, const WOWGUID& guid, void* param, bool success);
    static int32_t GetSpellProgressionRank(const SpellRec* spell);
    static int32_t GetCompanionType(const SpellRec* spell);
    static int32_t FindCompanionSlotByID(int32_t spellId, int32_t type);
    static TSGrowableArray<int32_t> m_totemSpells[MAX_TOTEMS];
    static uint32_t m_interruptSchoolMask;
    static uint32_t m_interruptSpecialSchoolMask;
    static uint32_t m_silenceSchoolMask;
    static uint32_t m_silenceSpecialSchoolMask;

    static void ClearSpells();
    static void UpdateCompanions();
    static void UpdateSelection();
    static void UpdateUsablePower();
    static void UpdateSpells(BOOL sortSpells, BOOL sortPetSpells, BOOL updateSchoolMasks);
    static void UpdateUsable();
    static void CastSpell(int32_t spellId, int32_t petSpell, WOWGUID target);
    static void InitializeGame();
    static void ShutdownGame();
    static void MakeKnownSpellModelsLocal();
    static int32_t GetSkinningSpell(const CGObject_C* object);
    static void ReplaceSpell(int32_t oldSpell, int32_t newSpell);
    static void DelKnownSpell(int32_t spellId, BOOL notify);
    static void SendCompanionUpdate(int32_t type);
    static int32_t GetSpellRankOrLevel(const SpellRec* spell);
    static void PickupSpell(int32_t slot, int32_t petSpell);
    static void PickupCompanion(int32_t type, uint32_t index);
    static BOOL IsAuraCaster(WOWGUID guid, const WOWGUID* caster);
    static int32_t FindRaidDispel(int32_t dispelType);
    static bool IsUnlearnedSpell(int32_t spellId);
    static void AddPetSpell(int32_t spellId);
    static void DelSpellFromNameCache(int32_t spellId, int32_t petSpell);
    static uint32_t GetShapeshiftForm(int32_t requireForm);
    static BOOL CanShowAura(const SpellRec* spell, const WOWGUID* caster, bool helpful);
    static BOOL CanApplyAura(const AuraData* aura);
    static int32_t FindRaidBuff(int32_t spellId);
    static BOOL IsShapeshiftSpell(int32_t spellId);
    static int32_t GetKnownSlotFromHighestRankSlot(uint32_t slot);
    static BOOL CanStealAura(const CGUnit_C* unit, const AuraData* aura, const SpellRec* spell);

    private:
    static TSGrowableArray<SpellUsableInfo> m_combatFeedbackSpells;
    static int32_t m_knownSpells[MAXIMUM_LEARNED_SPELLS];
    static uint32_t m_knownHighestRankSpells[MAXIMUM_LEARNED_SPELLS];
    static int32_t m_numHighestRankSpells;

    static void MakeKnownSpellVisualKitsLocal(int32_t SpellVisualRec::* kit);
    static void MakeKnownSpellMissilesLocal();

    friend int32_t GetSpellSlot(int32_t spellId, int32_t petSpell); // (inferred)
    friend int32_t GetSpellIdBySlot(int32_t slot, int32_t petSpell); // (inferred)
    static TSFixedArray<int32_t> m_languageSpells;
};

int32_t IsValidSpell(const char* name, int32_t* petSpell);
int32_t GetSpellSlot(int32_t spellId, int32_t petSpell);
int32_t GetSpellIdBySlot(int32_t slot, int32_t petSpell);
bool HasSpell(int32_t spellId, int32_t petSpell);
bool HasSpell(uint32_t spellId);
void ClearPetSpellInfo();
extern const char* s_companionTypes[NUM_COMPANION_TYPES];
extern TSGrowableArray<SpellUsableInfo> s_shapeshiftSpells;
extern uint32_t s_numSkillInfos;
extern uint32_t s_numSpells;
extern TSGrowableArray<SpellBookSkillInfo*> s_skillInfos;
void PrefetchSpellVisuals(int32_t spellId);

void SpellBookRegisterScriptFunctions();
void SpellBookUnregisterScriptFunctions();

int32_t GetActionBarPageOffset(const CGPlayer_C* player, const SpellRec* spell);
int __cdecl SortSpellUsableInfo(const void* a, const void* b);

int __cdecl SortSkillInfoByName(const void* a, const void* b);
int __cdecl SortSpellsForDisplay(const void* a, const void* b);
int __cdecl SortCompanions(const void* a, const void* b);

extern TSGrowableArray<int32_t> s_trackingSpells;

extern uint32_t s_numSpells;
extern uint32_t s_petSpellList[MAXIMUM_LEARNED_SPELLS];
extern TSBitField<TSFixedArray<uint32_t> > s_knownSpellBits;

int32_t FindSpellSlotByName(const char* name, const char* subtext, int32_t* petSpell);
int32_t GetSpellIdByName(const char* name, int32_t* petSpell);
bool GetSlotFromLua(lua_State* L, uint32_t* slot, int32_t* petSpell, int32_t* nextArg, BOOL allowName);
bool HasPetSpell(int32_t spellId);
extern TSGrowableArray<int32_t> s_openLockSpells;

#endif
