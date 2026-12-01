#ifndef WOW_SOURCE_GAME_DECLINEDNAMES_H
#define WOW_SOURCE_GAME_DECLINEDNAMES_H

#include <cstdint>
#include "WoW/Source/Game/Types.h"

int32_t NameNeedsDeclensions(int32_t locale, const char* name);
uint32_t GetNumNameDeclensionSets(int32_t locale, const char* name, int32_t sex);
int32_t GetNameDeclensions(int32_t locale, char* declinedNames, const char* name, int32_t sex, uint32_t set);
VALIDATE_NAME_RESULT ValidateCharacterNameDeclension(int32_t locale, const char* name, const char* declension);

#endif
