#include "LFGListParty.h"
#include <cstring>
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: d16f7f09 manual
// OFFSET: 0x00553490
LFGListPlayer* LFGListParty::GetMember(uint32_t index) const {
    if (index + 1 >= this->playerList.Count()) {
        return nullptr;
    }

    return this->playerList.m_data[index + 1];
}

// VERIFY: 56468a50 manual
// OFFSET: 0x005534C0
uint32_t LFGListParty::GetNumMembers() const {
    uint32_t count = this->playerList.Count();
    return count <= 1 ? 0 : count - 1;
}

// VERIFY: b8ecd60a manual
// OFFSET: 0x00556E60
void LFGListParty::AddPlayer(LFGListPlayer* player) {
    if (player->indexParty >= 0) {
        return;
    }

    uint32_t count = this->playerList.Count();
    this->playerList.SetCount(count + 1);

    if (player->leader) {
        for (int32_t i = count; i > 0; i--) {
            this->playerList.m_data[i] = this->playerList.m_data[i - 1];
            this->playerList.m_data[i]->indexParty = i;
        }

        this->playerList.m_data[0] = player;
        player->indexParty = 0;
    } else {
        this->playerList.m_data[count] = player;
        player->indexParty = count;
    }
}

// VERIFY: 493e9107 manual
// OFFSET: 0x00556EF0
void LFGListParty::RemovePlayer(LFGListPlayer* player) {
    int32_t index = player->indexParty;

    if (index < 0) {
        return;
    }

    uint32_t count = this->playerList.Count();
    STORM_ASSERT(static_cast<uint32_t>(player->indexParty) < count); // 12213: "player->indexParty < count"
    STORM_ASSERT(player == playerList[player->indexParty]);

    for (; static_cast<uint32_t>(index) < count - 1; index++) {
        this->playerList.m_data[index] = this->playerList.m_data[index + 1];
        this->playerList.m_data[index]->indexParty = index;
    }

    this->playerList.SetCount(count - 1);
    player->indexParty = -1;
}

// VERIFY: 2ee43711 auto
// OFFSET: 0x00558160
LFGListParty::LFGListParty(const LFGListParty& source) : indexParty(-1) {
    SStrCopy(this->comment, source.comment, sizeof(this->comment));
    this->roles[0] = source.roles[0];
    this->roles[1] = source.roles[1];
    this->roles[2] = source.roles[2];
    this->unk_0128 = source.unk_0128;
    this->encounterMask = source.encounterMask;
}

// VERIFY: b695eb19 manual
// OFFSET: 0x00558200
LFGListPlayer::LFGListPlayer(const LFGListPlayer& source) : indexPlayer(source.indexPlayer), indexParty(source.indexParty), party(source.party), level(source.level), m_class(source.m_class), race(source.race), armor(source.armor), spellDamage(source.spellDamage), spellHeal(source.spellHeal), critMelee(source.critMelee), critRanged(source.critRanged), critSpell(source.critSpell), mp5(source.mp5), mp5Combat(source.mp5Combat), attackPower(source.attackPower), agility(source.agility), maxHealth(source.maxHealth), maxMana(source.maxMana), unk_0064(source.unk_0064), avgItemLevel(source.avgItemLevel), defenseSkill(source.defenseSkill), dodge(source.dodge), block(source.block), parry(source.parry), haste(source.haste), expertise(source.expertise), areaID(source.areaID), status(source.status), leader(source.leader), roles(source.roles), unk_0198(source.unk_0198), encounterMask(source.encounterMask) {
    this->talents[0] = source.talents[0];
    this->talents[1] = source.talents[1];
    this->talents[2] = source.talents[2];
    memcpy(this->comment, source.comment, sizeof(this->comment));
}
