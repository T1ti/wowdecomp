#include "ComponentData.h"

// VERIFY: 84ef6cc9 auto
// OFFSET: 0x004DFDA0
ComponentData::ComponentData() {
    this->flags &= ~ComponentData::DATA_FLAGS::INITIAL_CLEAR_MASK;
    this->preferences.m_raceID = 0;
    this->preferences.m_sexID = 0;
    this->preferences.m_classId = 0;
    this->preferences.m_hairColorId = 0;
    this->preferences.m_skinID = 0;
    this->preferences.m_faceId = 0;
    this->preferences.m_facialHairId = 0;
    this->preferences.m_hairStyleId = 0;
    this->npcSkinTexture[0] = 0;
    this->model2 = nullptr;
    this->geosets[CHARGEOSET_HAIR] = CHARACTER_GEOSET_ID::HAIR_DEFAULT;
    this->geosets[CHARGEOSET_BEARD] = CHARACTER_GEOSET_ID::BEARD_DEFAULT;
    this->geosets[CHARGEOSET_SIDEBURN] = CHARACTER_GEOSET_ID::SIDEBURN_DEFAULT;
    this->geosets[CHARGEOSET_MOUSTACHE] = CHARACTER_GEOSET_ID::MOUSTACHE_DEFAULT;
    this->geosets[CHARGEOSET_GLOVE] = CHARACTER_GEOSET_ID::GLOVE_DEFAULT;
    this->geosets[CHARGEOSET_BOOT] = CHARACTER_GEOSET_ID::BOOT_DEFAULT;
    this->geosets[CHARGEOSET_SHIRT] = CHARACTER_GEOSET_ID::SHIRT_DEFAULT;
    this->geosets[CHARGEOSET_EAR] = CHARACTER_GEOSET_ID::EAR_VARIANT_2;
    this->geosets[CHARGEOSET_SLEEVES] = CHARACTER_GEOSET_ID::SLEEVES_DEFAULT;
    this->geosets[CHARGEOSET_PANTS] = CHARACTER_GEOSET_ID::PANTS_DEFAULT;
    this->geosets[CHARGEOSET_DOUBLET] = CHARACTER_GEOSET_ID::DOUBLET_DEFAULT;
    this->geosets[CHARGEOSET_PANTDOUBLET] = CHARACTER_GEOSET_ID::PANTDOUBLET_DEFAULT;
    this->geosets[CHARGEOSET_TABARD] = CHARACTER_GEOSET_ID::TABARD_DEFAULT;
    this->geosets[CHARGEOSET_ROBE] = CHARACTER_GEOSET_ID::ROBE_DEFAULT;
    this->geosets[CHARGEOSET_LOINCLOTH] = CHARACTER_GEOSET_ID::LOINCLOTH_DEFAULT;
    this->geosets[CHARGEOSET_CAPE] = CHARACTER_GEOSET_ID::CAPE_DEFAULT;
    this->geosets[CHARGEOSET_FACIALJEWELRY] = CHARACTER_GEOSET_ID::FACIALJEWELRY_DEFAULT;
    this->geosets[CHARGEOSET_EYEEFFECTS] = CHARACTER_GEOSET_ID::EYEEFFECTS_DEFAULT;
    this->geosets[CHARGEOSET_BELT] = CHARACTER_GEOSET_ID::BELT_DEFAULT;
}

// VERIFY: 5d26ed7d auto
// OFFSET: 0x004DFE90
void ComponentData::SetPreferences(const CharacterPreferences* preferences) {
    if (!preferences) {
        return;
    }

    this->preferences.m_raceID = preferences->m_raceID;
    this->preferences.m_sexID = preferences->m_sexID;
    this->preferences.m_classId = preferences->m_classId;
    this->preferences.m_hairColorId = preferences->m_hairColorId;
    this->preferences.m_skinID = preferences->m_skinID;
    this->preferences.m_faceId = preferences->m_faceId;
    this->preferences.m_facialHairId = preferences->m_facialHairId;
    this->preferences.m_hairStyleId = preferences->m_hairStyleId;
}
