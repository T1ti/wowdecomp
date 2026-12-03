#ifndef WOWEDIT_SOURCE_APP_WOWEDITMODELS_H
#define WOWEDIT_SOURCE_APP_WOWEDITMODELS_H

// WowEdit: the M2 models the editor puts in the world itself, outside the map's own (port): the placement preview
// (WowEditPlacement.h) and the Spawn Tool's spawns (WowEditSpawns.h).
//
// Each is an instance of its own in the map's M2 scene (World::s_m2Scene), made the way the game makes the model of a
// creature or a doodad, and lit as a placed exterior doodad. A creature's display is dressed as the game dresses it:
// a monster's with its display's geosets and skins (CCharacterComponent::ApplyMonsterGeosets, ReplaceMonsterSkin); a
// humanoid NPC's, whose display has extra info (CreatureDisplayInfoExtra), with a character component of its own
// holding its baked skin, its face and hair and its NPC items, as the dress-up frame dresses a creature
// (CGDressUpModelFrame). Such a model is drawn once its component has composed its textures.
//
// The scene takes a model off its animate list and clears its draw flags once it has drawn it (CM2Scene::Animate), so
// its owner shows it each frame it should be drawn (WowEditShowModel), as the world does for its doodads
// (CWorldScene::AddDoodadDefModelToModelScene).

#ifdef WOWDECOMP_TOOL_FEATURES

#include <cstdint>

class CCharacterComponent;
class CM2Model;

struct WowEditModel {
    CM2Model* model = nullptr;
    CCharacterComponent* component = nullptr; // a humanoid NPC's dressing; it holds a reference to the model
};

// A doodad model by its asset path (an M2; an .mdx or .mdl path opens the .m2 next to it, as the display tables and
// MDDF name them). False when the file is missing or not an M2 (the game would show its error cube). Lit as an
// exterior doodad; standing (ANIM_STAND).
bool WowEditCreateModel(const char* fileName, WowEditModel& model);
// A creature's model by its display (CreatureDisplayInfo ID), dressed; *scale is the display's scale (the display's
// and its model data's). False without a model to show.
bool WowEditCreateCreatureModel(int32_t displayId, WowEditModel& model, float* scale);
// A game object's model by its display (GameObjectDisplayInfo ID). False without an M2 to show: a WMO display
// (transports, some buildings) is not made.
bool WowEditCreateGameObjectModel(int32_t displayId, WowEditModel& model);
void WowEditReleaseModel(WowEditModel& model);
// Whether a display has a model file to show (the Spawn Tool's Validate): its record, its model's, and the file.
bool WowEditCreatureModelExists(int32_t displayId);
bool WowEditGameObjectModelExists(int32_t displayId);
// Drawn this frame (see above); a dressed model once its textures are ready.
void WowEditShowModel(WowEditModel& model);

#endif

#endif
