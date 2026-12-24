#ifndef TOOLS_MOPAQ_SRC_ENCRYPT_H
#define TOOLS_MOPAQ_SRC_ENCRYPT_H

#include <cstdint>

// Before the others
void InitializeHashSource();
uint32_t Hash(const char* str, uint32_t type);
void Encrypt(void* data, uint32_t bytes, uint32_t key);
void Decrypt(void* data, uint32_t bytes, uint32_t key);

#endif
