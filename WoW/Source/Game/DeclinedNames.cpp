#include "DeclinedNames.h"
#include "Engine/Source/Storm/H/storm.h"
#include "WoW/Source/Client.h"
#include "WoW/Source/Game/DeclinedRussianNames.h"
#include "WoW/Source/Game/ValidateName.h"

// VERIFY: ab213c53 auto
// OFFSET: 0x0076DD20
int32_t NameNeedsDeclensions(int32_t locale, const char* name) {
    STORM_ASSERT(name);

    return locale == LOCALE_ru_RU && RussianNameNeedsDeclensions(name);
}

// VERIFY: d8c709a0 auto
// OFFSET: 0x0076DD40
uint32_t GetNumNameDeclensionSets(int32_t locale, const char* name, int32_t sex) {
    STORM_ASSERT(name);

    if (locale == LOCALE_ru_RU) {
        return GetNumRussianNameDeclensionSets(name, sex);
    }

    return 0;
}

// VERIFY: d0bee4f8 auto
// OFFSET: 0x0076DD60
int32_t GetNameDeclensions(int32_t locale, char* declinedNames, const char* name, int32_t sex, uint32_t set) {
    STORM_ASSERT(declinedNames);
    STORM_ASSERT(name);

    if (locale == LOCALE_ru_RU) {
        return GetRussianNameDeclensions(declinedNames, name, sex, set);
    }

    return 0;
}

// VERIFY: e5fa55cb manual
// OFFSET: 0x0076DD90
VALIDATE_NAME_RESULT ValidateCharacterNameDeclension(int32_t locale, const char* name, const char* declension) {
    if (locale != LOCALE_ru_RU) {
        return NAME_FAILURE;
    }

    VALIDATE_NAME_RESULT result = ValidateCharacterNameConst(8, declension, true, true, false, false, 5);

    if (!result) {
        return IsRussianDeclensionValid(name, declension) ? NAME_SUCCESS : NAME_DECLENSION_DOESNT_MATCH_BASE_NAME;
    }

    return result;
}
