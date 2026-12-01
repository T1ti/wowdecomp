#include "WoW/Source/Object/GuildStats.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: 6df25489 auto
// OFFSET: 0x0075B3E0
void GuildStats_C::Unpack(CDataStore* msg) {
    STORM_ASSERT(msg);

    msg->Get(reinterpret_cast<uint32_t&>(this->m_id));
    msg->GetString(this->m_name, sizeof(this->m_name));

    for (uint32_t i = 0; i < 10; i++) {
        msg->GetString(this->m_rankNames[i], sizeof(this->m_rankNames[i]));
    }

    msg->Get(reinterpret_cast<uint32_t&>(this->m_emblemStyle));
    msg->Get(reinterpret_cast<uint32_t&>(this->m_emblemColor));
    msg->Get(reinterpret_cast<uint32_t&>(this->m_borderStyle));
    msg->Get(reinterpret_cast<uint32_t&>(this->m_borderColor));
    msg->Get(reinterpret_cast<uint32_t&>(this->m_background));
    msg->Get(reinterpret_cast<uint32_t&>(this->m_numRanks));
}
