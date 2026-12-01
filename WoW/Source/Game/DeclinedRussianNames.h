#ifndef WOW_SOURCE_GAME_DECLINEDRUSSIANNAMES_H
#define WOW_SOURCE_GAME_DECLINEDRUSSIANNAMES_H

#include <cstdint>

int32_t RussianNameNeedsDeclensions(const char* name);
int32_t GetNumRussianNameDeclensionSets(const char* name, int32_t sex);
int32_t GetRussianNameDeclensions(char* declinedNames, const char* name, int32_t sex, uint32_t set);
bool IsRussianDeclensionValid(const char* name, const char* declension);

#endif
