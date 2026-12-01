#include "GuildStats.h"
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/Storm/H/storm.h"

// VERIFY: 9781c6fd auto
// OFFSET: 0x0098E3F0
void GuildStats_C::Pack(CDataStore* msg) {
    STORM_ASSERT(msg);

    msg->Put(static_cast<uint32_t>(this->m_id));
    msg->PutString(this->m_name);

    for (uint32_t i = 0; i < 10; i++) {
        msg->PutString(this->m_rankNames[i]);
    }

    msg->Put(static_cast<uint32_t>(this->m_emblemStyle));
    msg->Put(static_cast<uint32_t>(this->m_emblemColor));
    msg->Put(static_cast<uint32_t>(this->m_borderStyle));
    msg->Put(static_cast<uint32_t>(this->m_borderColor));
    msg->Put(static_cast<uint32_t>(this->m_background));
    msg->Put(static_cast<uint32_t>(this->m_numRanks));
}
