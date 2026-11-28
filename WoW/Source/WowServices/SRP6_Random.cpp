#include "SRP6_Random.h"
#include <cstring>
#include "Engine/Source/BlizzardCore/Source/Packages/Util/SHA1.h"

// VERIFY: 6d10b67a auto
// OFFSET: 0x009A8980
SRP6_Random::SRP6_Random(const void* seed, uint32_t seedLength) {
    SHA1_CONTEXT context;
    SHA1_Init(&context);
    SHA1_Update(&context, static_cast<const uint8_t*>(seed), seedLength);
    SHA1_Final(this->m_randkey1, &context);

    memcpy(this->m_randkey2, this->m_randkey1, sizeof(this->m_randkey2));
    memset(this->m_randpool, 0, sizeof(this->m_randpool));
    this->m_inpool = 0;
}

// VERIFY: 9c44517b auto
// OFFSET: 0x009A89F0
void SRP6_Random::GenerateRandomBytes(uint8_t* data, uint32_t length) {
    if (!length) {
        return;
    }

    while (length > this->m_inpool) {
        memcpy(data, &this->m_randpool[sizeof(this->m_randpool) - this->m_inpool], this->m_inpool);
        data += this->m_inpool;
        length -= this->m_inpool;

        SHA1_CONTEXT context;
        SHA1_Init(&context);
        SHA1_Update(&context, this->m_randkey1, sizeof(this->m_randkey1));
        SHA1_Update(&context, this->m_randpool, sizeof(this->m_randpool));
        SHA1_Update(&context, this->m_randkey2, sizeof(this->m_randkey2));
        SHA1_Final(this->m_randpool, &context);

        this->m_inpool = sizeof(this->m_randpool);
    }

    if (length) {
        memcpy(data, &this->m_randpool[sizeof(this->m_randpool) - this->m_inpool], length);
        this->m_inpool -= length;
    }
}
