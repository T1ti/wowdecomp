#include "LFGHandler.h"
#include "Engine/Source/Base/CDataStore.h"
#include "WoW/Source/Ui/LFGLIST.h"

// VERIFY: cb07f000 auto
// OFFSET: 0x00553620
void LFGHandler::ReadGroupInfo(CDataStore* msg, LFGListParty* party) {
    uint32_t flags = 0;
    msg->Get(flags);

    if (flags & LFG_LIST_UPDATE_COMMENT) {
        msg->GetString(party->comment, sizeof(party->comment));
    }

    if (flags & LFG_LIST_UPDATE_ROLES) {
        for (uint32_t i = 0; i < 3; i++) {
            msg->Get(party->roles[i]);
        }
    }

    if (flags & LFG_LIST_UPDATE_ENCOUNTERS) {
        msg->Get(party->unk_0128);
        msg->Get(party->encounterMask);
    }
}

// VERIFY: 41fc65c5 manual
// OFFSET: 0x00559050
void LFGHandler::ReadPlayerInfo(CDataStore* msg, LFGLIST* list, LFGListPlayer* player) {
    uint32_t flags = 0;
    msg->Get(flags);

    if (flags & LFG_LIST_UPDATE_CHARACTER_INFO) {
        msg->Get(player->level);
        msg->Get(player->m_class);
        msg->Get(player->race);

        for (uint32_t i = 0; i < MAX_TALENT_TABS; i++) {
            msg->Get(player->talents[i]);
        }

        msg->Get(player->armor);
        msg->Get(player->spellDamage);
        msg->Get(player->spellHeal);
        msg->Get(player->critMelee);
        msg->Get(player->critRanged);
        msg->Get(player->critSpell);
        msg->Get(player->mp5);
        msg->Get(player->mp5Combat);
        msg->Get(player->attackPower);
        msg->Get(player->agility);
        msg->Get(player->maxHealth);
        msg->Get(player->maxMana);
        msg->Get(player->unk_0064);
        msg->Get(player->avgItemLevel);
        msg->Get(player->defenseSkill);
        msg->Get(player->dodge);
        msg->Get(player->block);
        msg->Get(player->parry);
        msg->Get(player->haste);
        msg->Get(player->expertise);
    }

    if (flags & LFG_LIST_UPDATE_COMMENT) {
        msg->GetString(player->comment, sizeof(player->comment));
    }

    if (flags & LFG_LIST_UPDATE_LEADER) {
        uint32_t wasLeader = player->leader;
        uint8_t leader = 0;
        msg->Get(leader);
        player->leader = leader;

        if ((wasLeader != 0) != (leader != 0) && player->party) {
            player->party->RemovePlayer(player);
            player->party->AddPlayer(player);
        }
    }

    if (flags & LFG_LIST_UPDATE_GROUP_GUID) {
        uint64_t current = player->party ? player->party->m_key.m_guid.m_guid : 0;
        uint64_t guid = 0;
        msg->Get(guid);

        if (current != guid) {
            list->RemovePlayer(player);
            LFGListParty* party = guid ? list->m_parties.Ptr(static_cast<uint32_t>(guid), CHashKeyGUID(guid)) : nullptr;
            player->party = party;

            if (party) {
                party->AddPlayer(player);
            } else if (player->indexPlayer < 0) {
                list->AddPlayer(player);
            }
        }
    }

    if (flags & LFG_LIST_UPDATE_ROLES) {
        msg->GetData(&player->roles, sizeof(player->roles));
    }

    if (flags & LFG_LIST_UPDATE_AREA) {
        msg->Get(reinterpret_cast<uint32_t&>(player->areaID));
    }

    if (flags & LFG_LIST_UPDATE_STATUS) {
        msg->Get(player->status);
    }

    if (flags & LFG_LIST_UPDATE_ENCOUNTERS) {
        msg->Get(player->unk_0198);
        msg->Get(player->encounterMask);
    }
}
