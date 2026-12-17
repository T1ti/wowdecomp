#include "WoW/Source/DebugFeatures.h"

#ifdef WOWDECOMP_DEBUG_FEATURES

#include <cmath>
#include <cstdint>
#include "Engine/Source/Base/SIMD.h"
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Gxu/Gxu.h"
#include "Engine/Source/Model2/Attachment.h"
#include "Engine/Source/Model2/M2Cache.h"
#include "Engine/Source/Model2/M2Data.h"
#include "Engine/Source/Model2/M2Model.h"
#include "Engine/Source/Model2/M2Scene.h"
#include "Engine/Source/Model2/M2Shared.h"
#include "Engine/Source/Model2/Types.h"
#include "Engine/Source/ShaderEffect/CShaderEffect.h"
#include "Engine/Source/Tempest/C3Vector.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/CImVector.h"
#include "WoW/Source/Object/Types.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/Object/ObjectClient/Vehicle_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/UIUtil/Camera.h"
#include "WoW/Source/WorldClient/World.h"

// Port addition, no counterpart in any Blizzard client: first-person arms, in the manner of the Elder Scrolls
// games. All names here are port-made.
//
// 3.3.5 has no first-person body: once the camera is closer than 1.8315 yd, CGCamera::CalcTargetCamera fades the
// player out, and at fade 0 CGWorldFrame::SetPlayerFadeCameraValue hides the active player (Player_C_SetPlayer-
// RenderDisabled, CGPlayer_C::ShouldRender). The hidden model keeps animating, so its animation state stays live.
//
// While the player is hidden that way, this file draws a second copy of the player model (CM2Scene::Duplicate-
// Model, the way portraits and the paperdoll copy a unit) in its own CM2Scene, in a pass after the world:
// - pose: every frame the copy takes the real model's bone animation state (sequences, blends, the active bone
//   list), on a scene clock kept equal to the world scene's, so it plays exactly what the unit plays;
// - parts: the head bone and the bones that hang off the spine below the "upper body" key bone (the legs) are
//   collapsed; attachments other than the hands, elbows and hand spell effects (shoulders, helm, cloak, sheathed
//   weapons, chest and head effects) are removed from the copy;
// - when: as in the Elder Scrolls games, the hands are raised only with weapons drawn, in combat, or while an
//   action animation plays (attacks, parries, casts, channels, shots); otherwise they drop out of view;
// - hands: WoW animations are made for a third-person camera; their hands swing far outside a first-person view.
//   During an action, the hand position the animation gives (relative to its shoulder, measured from a neutral
//   half-raised offset) is mapped into a framed zone in front of the camera (a resting point, a scaled share of
//   the animated motion, a clamp to the screen). Between actions (ready stances, standing, running) the hands hold
//   a fixed guard pose low in the frame, the weapon angled forward and up (a bow upright). The target is smoothed,
//   and the upper arm and forearm are turned to reach it (two-bone IK through procedural bone transforms; the
//   elbow bends down and outward). The wrist is turned back by most of what the IK turned the forearm, so the
//   hand keeps the orientation the animation gives it relative to the body: weapons point the way the animators
//   aimed them instead of up at the camera; grips, gestures and hand spell effects still come from the animation.
//   Two hands close together (two-handed weapons, bows) are placed as a pair, keeping their spacing;
// - effects: the hand spell effect attachments are scaled down and faded, since they sit much closer to the eye
//   than in third person and would fill the screen. Hiding the player also hides every effect attached to it
//   (CM2Model::AnimateMT draws an attached model only while its parent draws), so a second copy stands at the
//   real body's place with all its geosets off and only its body effect attachments (base, torso, feet, specials)
//   kept, drawn with the world projection and depth before the arms;
// - placement: the copy is anchored to the camera (it follows the view pitch) and to the animated chest, position
//   and rotation, so the torso stays out of view and lunges or bends do not push mesh through the camera;
// - render: its own projection (firstPersonArmsFov) and a cleared depth buffer, so the arms never clip into walls;
// - kneeling: during interaction animations (loot, kneel, use, work) CGCamera::CalcTargetCamera lowers the camera
//   by as much as the hidden body's chest drops (CameraArmsEyeDrop).
// The copy is rebuilt when the real model's attachments, textures or geosets change (equipment, sheathing,
// spell effects). firstPersonWorldFov optionally widens the world view while the arms are shown.
// Defaults were tuned on Character\Human\Male\HumanMale.M2 with an offline preview of the same math.

static CVar* s_cvArms;
static CVar* s_cvArmsFov;
static CVar* s_cvWorldFov;
static CVar* s_cvArmsIK;
static CVar* s_cvArmsHandDistance;
static CVar* s_cvArmsHandSpread;
static CVar* s_cvArmsHandHeight;
static CVar* s_cvArmsMotion;
static CVar* s_cvArmsSmoothing;
static CVar* s_cvArmsHandKeep;
static CVar* s_cvArmsEffectScale;
static CVar* s_cvArmsEffectAlpha;
static CVar* s_cvArmsFollowTorso;
static CVar* s_cvArmsGuardHeight;
static CVar* s_cvArmsAlwaysRaised;
static CVar* s_cvBodyEffects;
static CVar* s_cvArmsClearCenter;
static CVar* s_cvFollowKneel;
static CVar* s_cvArmsEyeForward;
static CVar* s_cvArmsEyeUp;
static CVar* s_cvArmsLean;
static CVar* s_cvArmsForward;
static CVar* s_cvArmsRight;
static CVar* s_cvArmsUp;
static CVar* s_cvArmsFollowBody;
static CVar* s_cvArmsNearClip;

// Set by CGCamera::CalcTargetCamera (CameraArmsSetActive), consumed by the render pass. s_activeSerial changes
// every time the camera reports, so a camera that stops reporting (model camera, cinematic) turns the arms off.
static BOOL s_active;
static WOWGUID s_activeGuid;
static uint32_t s_activeSerial;
static uint32_t s_renderSerial;

static const uint16_t NO_BONE = 0xFFFF;
static const float COLLAPSED_SCALE = 0.001f;
static const float ARMS_FAR_CLIP = 50.0f;
static const float DEG_TO_RAD_F = 0.017453292f;
static const float RAD_TO_DEG_F = 57.29578f;

// Hand mapping (view space, model units; +x forward, +y left, +z up, the camera at the origin). The target of a
// hand is base + gain * (animated hand - animated shoulder), then clamped to the frame. Tuned on HumanMale.
static const float HAND_GAIN_FORWARD = 0.45f;
static const float HAND_GAIN_SIDE = 0.55f;
static const float HAND_GAIN_UP = 0.40f;
static const float HAND_NEUTRAL_FORWARD = 0.25f; // the animated offset that lands on the resting point: half raised
static const float HAND_NEUTRAL_OUTWARD = 0.10f;
static const float HAND_NEUTRAL_UP = -0.30f;
static const float HAND_ACTION_FORWARD = 0.05f;  // actions rest this much farther than the guard
static const float HAND_DISTANCE_MIN = 0.40f;
static const float HAND_DISTANCE_MAX = 0.80f;
static const float HAND_PAIR_RIGHT = 0.15f;      // a pair of hands rests this far right of the centre
static const float HAND_ELEVATION_MIN = -40.0f;  // degrees
static const float HAND_ELEVATION_MAX = 20.0f;
static const float HAND_AZIMUTH_LIMIT = 42.0f;
static const float HAND_PAIR_NEAR = 0.18f;       // hands closer than this are one pair, farther than FAR two hands
static const float HAND_PAIR_FAR = 0.34f;
static const float HAND_SMOOTHING_RESET = 0.25f; // seconds without a frame restart the smoothing
// The clear zone around the crosshair (degrees, an ellipse in azimuth and elevation): hands landing in it are
// pushed to its edge. It reaches from just below the centre up past the top of the frame, so a single hand leaves
// sideways (or down when low) and a pair of hands, which sits in the middle, leaves downward.
static const float CLEAR_ZONE_AZIMUTH = 26.0f;    // half width
static const float CLEAR_ZONE_CENTER = 14.0f;     // elevation of its centre
static const float CLEAR_ZONE_HALF_HEIGHT = 27.0f; // bottom edge at -13 degrees
static const float HANDS_RAISE_TIME = 0.15f;     // seconds to bring the hands up into view
static const float HANDS_LOWER_TIME = 0.35f;     // seconds to drop them out of view
static const float HANDS_LOWERED_DROP = 0.45f;   // yards the hands drop when lowered
static const float ACTION_BLEND_IN = 0.08f;      // seconds from the guard pose to following an action
static const float ACTION_BLEND_OUT = 0.30f;     // seconds back to the guard pose

// Guard pose weapon direction (view space: forward, left, up; side +1 right hand, -1 left hand).
static const C3Vector GUARD_MELEE_DIRECTION(0.50f, 0.25f, 0.85f);  // y times side: angled inward; about 55 degrees up
static const C3Vector GUARD_PAIR_DIRECTION(0.55f, 0.30f, 0.80f);   // both hands on one weapon, across to the left
static const C3Vector GUARD_BOW_DIRECTION(0.25f, -0.05f, 1.0f);    // left hand, bow upright

// AnimationData ids during which the hands act (attacks, parries, blocks, casts, channels, shots, specials); the
// hands follow the animation then. Port-made classification from the 3.3.5 animation names.
static const uint16_t s_actionAnimations[] = {
    2, 16, 17, 18, 19, 20, 21, 22, 23, 24, 31, 32, 33, 36, 46, 47, 49, 51, 52, 53, 54, 55, 56, 57, 58, 59,
    85, 86, 87, 88, 105, 106, 107, 109, 110, 111, 112, 117, 118, 124, 125, 126,
};

// AnimationData ids of interactions (looting, kneeling, using, working, eating, fishing, carrying): the hands
// follow them as actions, and the camera lowers with the body. Port-made classification from the 3.3.5 names.
static const uint16_t s_interactionAnimations[] = {
    50, 61, 62, 63, 75, 114, 115, 116, 122, 123, 128, 129, 133, 134, 136, 138, 140, 141, 142, 152, 188, 189, 199, 502,
};

static const float EYE_DROP_BLEND = 0.25f;  // seconds to start or stop following the body down
static const float EYE_DROP_SMOOTHING = 0.10f;
static const float EYE_DROP_MAX = 1.5f;     // yards

// Attachments the body effects copy keeps: effect points on the body (the hands' are drawn with the arms; head,
// breath and name points sit at the camera).
static const uint32_t s_bodyEffectAttachments[] = {
    MODEL_ATTACHMENT_ID::ATTACH_KNEER,
    MODEL_ATTACHMENT_ID::ATTACH_KNEEL,
    MODEL_ATTACHMENT_ID::ATTACH_HIPR,
    MODEL_ATTACHMENT_ID::ATTACH_HIPL,
    MODEL_ATTACHMENT_ID::ATTACH_TORSOBLOODFRONT,
    MODEL_ATTACHMENT_ID::ATTACH_TORSOBLOODBACK,
    MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_BASE,
    MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPECIAL1,
    MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPECIAL2,
    MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPECIAL3,
    MODEL_ATTACHMENT_ID::ATTACH_TORSOSPELL,
    MODEL_ATTACHMENT_ID::ATTACH_LEFTFOOT,
    MODEL_ATTACHMENT_ID::ATTACH_RIGHTFOOT,
};

// Attachments whose effects (spell hand glows) are scaled and faded in the arms; their bones carry no mesh.
static const uint32_t s_effectAttachments[] = {
    MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPELLLEFTHAND,
    MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPELLRIGHTHAND,
    MODEL_ATTACHMENT_ID::ATTACH_SPELLHANDOMNI,
    MODEL_ATTACHMENT_ID::ATTACH_SPELLHANDDIRECTED,
};

enum ARM_SIDE {
    ARM_RIGHT = 0,
    ARM_LEFT = 1,
    NUM_ARM_SIDES = 2,
};

// The IK chain of one arm: the key arm bone (shoulder joint), the bone below it (elbow) and the next one towards
// the hand attachment's bone (wrist).
struct ArmChain {
    uint16_t upper;
    uint16_t elbow;
    uint16_t wrist;
    uint16_t hand;  // the hand attachment's bone: its x axis runs along a held weapon (weapon models lie along +x)
};

static CM2Scene* s_scene;
static CM2Model* s_arms;
static CM2Model* s_source;
static uint32_t s_signature;
static BOOL s_armsSetUp;
static uint16_t s_chestBone;
static C3Vector s_headPivot;
static ArmChain s_chains[NUM_ARM_SIDES];
static BOOL s_chainValid[NUM_ARM_SIDES];
static uint16_t s_effectBones[sizeof(s_effectAttachments) / sizeof(s_effectAttachments[0])];
static C3Vector s_smoothedTarget[NUM_ARM_SIDES];
static BOOL s_smoothedValid;
static uint32_t s_lastFrameTime;
static float s_raised;          // 0 lowered out of view .. 1 raised
static float s_action;          // 0 guard pose .. 1 following the animation
static BOOL s_rangedGuard;      // ranged weapon drawn: the left hand holds the bow upright
static float s_interaction;     // 0 .. 1 an interaction animation plays (camera follows the body down)
static float s_eyeDrop;         // yards the camera is lowered
static uint32_t s_eyeDropTime;
static CM2Scene* s_bodyScene;
static CM2Model* s_body;
static BOOL s_bodySetUp;

// Attachments the arm copy keeps: hand items, elbow pieces and hand spell effects.
static const uint32_t s_keptAttachments[] = {
    MODEL_ATTACHMENT_ID::ATTACH_SHIELD,
    MODEL_ATTACHMENT_ID::ATTACH_HANDR,
    MODEL_ATTACHMENT_ID::ATTACH_HANDL,
    MODEL_ATTACHMENT_ID::ATTACH_ELBOWR,
    MODEL_ATTACHMENT_ID::ATTACH_ELBOWL,
    MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPELLLEFTHAND,
    MODEL_ATTACHMENT_ID::ATTACH_UNITEFFECT_SPELLRIGHTHAND,
    MODEL_ATTACHMENT_ID::ATTACH_HANDARROW,
    MODEL_ATTACHMENT_ID::ATTACH_BULLET,
    MODEL_ATTACHMENT_ID::ATTACH_SPELLHANDOMNI,
    MODEL_ATTACHMENT_ID::ATTACH_SPELLHANDDIRECTED,
    MODEL_ATTACHMENT_ID::ATTACH_SHIELDNOGLOVE,
};

void CameraArmsRegisterCVars() {
    s_cvArms = CVar::Register("firstPersonArms", "First person shows the player's arms (0 off, 1 on)", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsFov = CVar::Register("firstPersonArmsFov", "Field of view of the arms, same scale as the camera FOV (3.3.5: 90, vertical angle 0.6 times it)", CVAR_FLAGS::CVAR_NONE, "80", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvWorldFov = CVar::Register("firstPersonWorldFov", "World field of view while the arms are shown, camera FOV scale (0 keeps the camera FOV)", CVAR_FLAGS::CVAR_NONE, "0", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsIK = CVar::Register("firstPersonArmsIK", "Arms: keep the hands framed (1) or play the raw animation (0)", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsHandDistance = CVar::Register("firstPersonArmsHandDistance", "Arms: resting hand distance in front of the camera, yards", CVAR_FLAGS::CVAR_NONE, "0.55", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsHandSpread = CVar::Register("firstPersonArmsHandSpread", "Arms: resting hand distance from the centre line, yards", CVAR_FLAGS::CVAR_NONE, "0.33", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsHandHeight = CVar::Register("firstPersonArmsHandHeight", "Arms: hand height relative to the camera for a half-raised animated hand during actions, yards", CVAR_FLAGS::CVAR_NONE, "-0.17", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsMotion = CVar::Register("firstPersonArmsMotion", "Arms: share of the animated hand motion shown (1 default, higher moves more)", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsSmoothing = CVar::Register("firstPersonArmsSmoothing", "Arms: hand smoothing time constant, seconds (0 off)", CVAR_FLAGS::CVAR_NONE, "0.04", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsHandKeep = CVar::Register("firstPersonArmsHandKeep", "Arms: how much the hands keep their animated orientation (0 follow the forearm, 1 as animated)", CVAR_FLAGS::CVAR_NONE, "0.85", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsEffectScale = CVar::Register("firstPersonArmsEffectScale", "Arms: size of the hand spell effects (1 as in third person)", CVAR_FLAGS::CVAR_NONE, "0.5", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsEffectAlpha = CVar::Register("firstPersonArmsEffectAlpha", "Arms: opacity of the hand spell effects (1 as in third person)", CVAR_FLAGS::CVAR_NONE, "0.75", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsGuardHeight = CVar::Register("firstPersonArmsGuardHeight", "Arms: guard pose hand height relative to the camera, yards", CVAR_FLAGS::CVAR_NONE, "-0.20", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsAlwaysRaised = CVar::Register("firstPersonArmsAlwaysRaised", "Arms: 1 keeps the hands raised out of combat with weapons sheathed", CVAR_FLAGS::CVAR_NONE, "0", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvFollowKneel = CVar::Register("firstPersonFollowKneel", "First person: the camera lowers with the body during interactions such as looting or kneeling (0 off, 1 full)", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsClearCenter = CVar::Register("firstPersonArmsClearCenter", "Arms: keep the hands out of the middle of the screen (0 off, 1 on)", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvBodyEffects = CVar::Register("firstPersonBodyEffects", "First person shows the spell effects attached to the hidden body (base, torso, feet)", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsFollowTorso = CVar::Register("firstPersonArmsFollowTorso", "Arms: how much the view turns with the animated chest (0 none, 1 full)", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsEyeForward = CVar::Register("firstPersonArmsEyeForward", "Arms: eye point forward of the head bone pivot, model units", CVAR_FLAGS::CVAR_NONE, "0.08", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsEyeUp = CVar::Register("firstPersonArmsEyeUp", "Arms: eye point above the head bone pivot, model units", CVAR_FLAGS::CVAR_NONE, "0.10", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsLean = CVar::Register("firstPersonArmsLean", "Arms: body lean back about the eye, degrees", CVAR_FLAGS::CVAR_NONE, "0", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsForward = CVar::Register("firstPersonArmsForward", "Arms: camera position forward of the eye point, yards (negative: behind)", CVAR_FLAGS::CVAR_NONE, "-0.20", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsRight = CVar::Register("firstPersonArmsRight", "Arms: camera position right of the eye point, yards", CVAR_FLAGS::CVAR_NONE, "0", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsUp = CVar::Register("firstPersonArmsUp", "Arms: camera position above the eye point, yards", CVAR_FLAGS::CVAR_NONE, "0", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsFollowBody = CVar::Register("firstPersonArmsFollowBody", "Arms: how much the view rides with the animated chest (0 rest pose, 1 full)", CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEBUG, false, nullptr, false);
    s_cvArmsNearClip = CVar::Register("firstPersonArmsNearClip", "Arms: near clip distance, yards", CVAR_FLAGS::CVAR_NONE, "0.02", nullptr, CATEGORY_DEBUG, false, nullptr, false);
}

// ---- Small math: 3x3 rotations in column-vector form (v' = M v), as opposed to C44Matrix's row vectors. ----

struct Mat3 {
    float m[3][3];
};

static Mat3 Mat3Identity() {
    Mat3 r = { { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } } };
    return r;
}

static Mat3 Mat3Mul(const Mat3& a, const Mat3& b) {
    Mat3 r;

    for (int32_t i = 0; i < 3; i++) {
        for (int32_t j = 0; j < 3; j++) {
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
        }
    }

    return r;
}

static Mat3 Mat3Transpose(const Mat3& a) {
    Mat3 r;

    for (int32_t i = 0; i < 3; i++) {
        for (int32_t j = 0; j < 3; j++) {
            r.m[i][j] = a.m[j][i];
        }
    }

    return r;
}

static C3Vector Mat3Apply(const Mat3& a, const C3Vector& v) {
    return C3Vector(
        a.m[0][0] * v.x + a.m[0][1] * v.y + a.m[0][2] * v.z,
        a.m[1][0] * v.x + a.m[1][1] * v.y + a.m[1][2] * v.z,
        a.m[2][0] * v.x + a.m[2][1] * v.y + a.m[2][2] * v.z);
}

static float Dot(const C3Vector& a, const C3Vector& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static C3Vector Cross(const C3Vector& a, const C3Vector& b) {
    return C3Vector(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static float Length(const C3Vector& v) {
    return sqrtf(Dot(v, v));
}

static C3Vector Normalized(const C3Vector& v) {
    float length = Length(v);
    return length > 0.000001f ? v * (1.0f / length) : C3Vector(0.0f, 0.0f, 0.0f);
}

static float Clamp(float value, float low, float high) {
    return value < low ? low : (value > high ? high : value);
}

// Rotation part of a row-vector bone matrix as a column-vector rotation (its rows are the images of the axes, the
// columns here), Gram-Schmidt orthonormalized.
static Mat3 RotationOf(const C44Matrix& matrix) {
    C3Vector x = Normalized(C3Vector(matrix.a0, matrix.a1, matrix.a2));
    C3Vector y = C3Vector(matrix.b0, matrix.b1, matrix.b2);
    y = Normalized(y - x * Dot(x, y));
    C3Vector z = Cross(x, y);

    Mat3 r = { { { x.x, y.x, z.x }, { x.y, y.y, z.y }, { x.z, y.z, z.z } } };
    return r;
}

// The rotation that turns direction u onto direction v (Rodrigues).
static Mat3 RotationBetween(const C3Vector& from, const C3Vector& to) {
    C3Vector u = Normalized(from);
    C3Vector v = Normalized(to);
    C3Vector axis = Cross(u, v);
    float s = Length(axis);
    float c = Clamp(Dot(u, v), -1.0f, 1.0f);

    if (s < 0.000001f) {
        return Mat3Identity();
    }

    axis = axis * (1.0f / s);
    float t = 1.0f - c;
    Mat3 r = { {
        { c + axis.x * axis.x * t, axis.x * axis.y * t - axis.z * s, axis.x * axis.z * t + axis.y * s },
        { axis.y * axis.x * t + axis.z * s, c + axis.y * axis.y * t, axis.y * axis.z * t - axis.x * s },
        { axis.z * axis.x * t - axis.y * s, axis.z * axis.y * t + axis.x * s, c + axis.z * axis.z * t },
    } };
    return r;
}

// The rotation r turned by only a share k of its angle, about the same axis (k 0: none, 1: r).
static Mat3 ScaledRotation(const Mat3& r, float k) {
    float cosine = Clamp((r.m[0][0] + r.m[1][1] + r.m[2][2] - 1.0f) * 0.5f, -1.0f, 1.0f);
    float angle = acosf(cosine);

    if (angle < 0.00001f || k == 0.0f) {
        return Mat3Identity();
    }

    C3Vector axis(r.m[2][1] - r.m[1][2], r.m[0][2] - r.m[2][0], r.m[1][0] - r.m[0][1]);

    if (Length(axis) < 0.0001f) {
        // Half a turn: the axis is the column of r + I with the largest length.
        C3Vector a(r.m[0][0] + 1.0f, r.m[1][0], r.m[2][0]);
        C3Vector b(r.m[0][1], r.m[1][1] + 1.0f, r.m[2][1]);
        C3Vector c(r.m[0][2], r.m[1][2], r.m[2][2] + 1.0f);
        axis = Length(a) > Length(b) ? (Length(a) > Length(c) ? a : c) : (Length(b) > Length(c) ? b : c);
    }

    axis = Normalized(axis);
    float turned = angle * k;
    float s = sinf(turned);
    float c = cosf(turned);
    float t = 1.0f - c;
    Mat3 result = { {
        { c + axis.x * axis.x * t, axis.x * axis.y * t - axis.z * s, axis.x * axis.z * t + axis.y * s },
        { axis.y * axis.x * t + axis.z * s, c + axis.y * axis.y * t, axis.y * axis.z * t - axis.x * s },
        { axis.z * axis.x * t - axis.y * s, axis.z * axis.y * t + axis.x * s, c + axis.z * axis.z * t },
    } };
    return result;
}

// A column-vector rotation as the row-vector matrix the bone procedural transform takes.
static C44Matrix RowMatrix(const Mat3& r) {
    return C44Matrix(
        r.m[0][0], r.m[1][0], r.m[2][0], 0.0f,
        r.m[0][1], r.m[1][1], r.m[2][1], 0.0f,
        r.m[0][2], r.m[1][2], r.m[2][2], 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f);
}

// ---- State ----

static BOOL ArmsEnabled() {
    return s_cvArms && s_cvArms->m_intValue;
}

static BOOL ArmsAllowedFor(CGUnit_C* unit) {
    if (!unit || unit->m_obj->m_guid != ClntObjMgrGetActivePlayer()) {
        return 0;
    }

    if (unit->m_unit->unitFieldHealth <= 0) {
        return 0;
    }

    if (unit->m_mountModel || (unit->m_vehicle && unit->m_vehicle->m_vehicleRec) || unit->IsSeatedInVehicle() || (unit->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI)) {
        return 0;
    }

    CM2Model* model = unit->m_worldModel;

    if (!model || !(model->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED)) {
        return 0;
    }

    return model->HasBone(KEY_BONE_HEAD) && model->HasBone(KEY_BONE_SPINE_LOW) && model->HasBone(KEY_BONE_SHOULDER_L) && model->HasBone(KEY_BONE_SHOULDER_R);
}

void CameraArmsSetActive(CGUnit_C* unit, BOOL firstPerson) {
    s_activeSerial++;
    s_active = ArmsEnabled() && firstPerson && ArmsAllowedFor(unit);

    if (s_active) {
        s_activeGuid = unit->m_obj->m_guid;
    }
}

float CameraArmsWorldFov(float fov) {
    if (!s_active || !s_cvWorldFov || s_cvWorldFov->m_floatValue <= 0.0f) {
        return fov;
    }

    return Clamp(s_cvWorldFov->m_floatValue * DEG_TO_RAD_F, 0.1f, 3.0f);
}

// ---- Skeleton setup ----

static uint16_t BoneIndexOfKey(M2Data* data, uint32_t key) {
    if (key >= data->boneIndicesById.count) {
        return NO_BONE;
    }

    uint16_t index = data->boneIndicesById[key];
    return index < data->bones.count ? index : NO_BONE;
}

static uint16_t ParentOf(M2Data* data, uint16_t bone) {
    uint16_t parent = data->bones[bone].parentIndex;
    return parent < data->bones.count ? parent : NO_BONE;
}

static BOOL IsAncestor(M2Data* data, uint16_t ancestor, uint16_t bone) {
    for (uint16_t i = ParentOf(data, bone); i != NO_BONE; i = ParentOf(data, i)) {
        if (i == ancestor) {
            return 1;
        }
    }

    return 0;
}

static C44Matrix* ProceduralOf(CM2Model* model, uint16_t index) {
    M2ModelBone* bone = &model->m_bones[index];

    if (!bone->proceduralTransform) {
        bone->proceduralTransform = static_cast<C44Matrix*>(SIMD::AllocA16(sizeof(C44Matrix), __FILE__, __LINE__));
        *bone->proceduralTransform = C44Matrix();
    }

    bone->flags |= M2CompBone::FLAGS::PROCEDURAL_TRANSFORM;
    return bone->proceduralTransform;
}

static void CollapseBone(CM2Model* model, uint16_t index) {
    *ProceduralOf(model, index) = C44Matrix(
        COLLAPSED_SCALE, 0.0f, 0.0f, 0.0f,
        0.0f, COLLAPSED_SCALE, 0.0f, 0.0f,
        0.0f, 0.0f, COLLAPSED_SCALE, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f);
}

static BOOL FindArmChain(M2Data* data, uint32_t armKey, uint32_t handAttachment, ArmChain& chain) {
    uint16_t upper = BoneIndexOfKey(data, armKey);

    if (upper == NO_BONE || handAttachment >= data->attachmentIndicesById.count) {
        return 0;
    }

    uint16_t attachment = data->attachmentIndicesById[handAttachment];

    if (attachment >= data->attachments.count) {
        return 0;
    }

    // Walk from the hand attachment's bone up to the arm bone, remembering the last two bones before it.
    uint16_t below1 = NO_BONE;
    uint16_t below2 = NO_BONE;

    for (uint16_t i = data->attachments[attachment].boneIndex; i != NO_BONE && i < data->bones.count; i = ParentOf(data, i)) {
        if (i == upper) {
            if (below1 == NO_BONE || below2 == NO_BONE) {
                return 0;
            }

            chain.upper = upper;
            chain.elbow = below1;
            chain.wrist = below2;
            chain.hand = data->attachments[attachment].boneIndex;
            return 1;
        }

        below2 = below1;
        below1 = i;
    }

    return 0;
}

// Once the copy is initialized: collapse the head and every branch that leaves the spine below the upper body key
// bone (the legs), find the chest (the nearest common ancestor of the two shoulders) and the arm chains.
static BOOL SetUpArms(CM2Model* arms) {
    M2Data* data = arms->m_shared->m_data;
    uint16_t head = BoneIndexOfKey(data, KEY_BONE_HEAD);
    uint16_t spine = BoneIndexOfKey(data, KEY_BONE_SPINE_LOW);
    uint16_t shoulderL = BoneIndexOfKey(data, KEY_BONE_SHOULDER_L);
    uint16_t shoulderR = BoneIndexOfKey(data, KEY_BONE_SHOULDER_R);

    if (head == NO_BONE || spine == NO_BONE || shoulderL == NO_BONE || shoulderR == NO_BONE) {
        return 0;
    }

    s_chestBone = NO_BONE;

    for (uint16_t i = ParentOf(data, shoulderL); i != NO_BONE; i = ParentOf(data, i)) {
        if (IsAncestor(data, i, shoulderR)) {
            s_chestBone = i;
            break;
        }
    }

    CollapseBone(arms, head);

    for (uint32_t i = 0; i < data->bones.count; i++) {
        uint16_t parent = ParentOf(data, static_cast<uint16_t>(i));

        if (i == spine || parent == NO_BONE || IsAncestor(data, static_cast<uint16_t>(i), spine)) {
            continue;
        }

        if (parent != spine && IsAncestor(data, parent, spine)) {
            CollapseBone(arms, static_cast<uint16_t>(i));
        }
    }

    s_chainValid[ARM_RIGHT] = FindArmChain(data, KEY_BONE_ARM_R, MODEL_ATTACHMENT_ID::ATTACH_HANDR, s_chains[ARM_RIGHT]);
    s_chainValid[ARM_LEFT] = FindArmChain(data, KEY_BONE_ARM_L, MODEL_ATTACHMENT_ID::ATTACH_HANDL, s_chains[ARM_LEFT]);
    for (uint32_t i = 0; i < sizeof(s_effectAttachments) / sizeof(s_effectAttachments[0]); i++) {
        uint32_t id = s_effectAttachments[i];
        uint16_t attachment = id < data->attachmentIndicesById.count ? data->attachmentIndicesById[id] : NO_BONE;
        s_effectBones[i] = attachment < data->attachments.count ? data->attachments[attachment].boneIndex : NO_BONE;

        if (s_effectBones[i] >= data->bones.count) {
            s_effectBones[i] = NO_BONE;
        }
    }

    s_headPivot = data->bones[head].pivot;
    s_smoothedValid = 0;
    return 1;
}

static BOOL IsEffectAttachment(uint32_t id) {
    for (uint32_t i = 0; i < sizeof(s_effectAttachments) / sizeof(s_effectAttachments[0]); i++) {
        if (s_effectAttachments[i] == id) {
            return 1;
        }
    }

    return 0;
}

// Hand spell effects sit much closer to the eye than in third person: their attachment bones (no mesh) are scaled
// and the effect models faded.
static void UpdateHandEffects(CM2Model* arms) {
    float scale = Clamp(s_cvArmsEffectScale->m_floatValue, 0.01f, 4.0f);
    float alpha = Clamp(s_cvArmsEffectAlpha->m_floatValue, 0.0f, 1.0f);

    for (uint32_t i = 0; i < sizeof(s_effectBones) / sizeof(s_effectBones[0]); i++) {
        if (s_effectBones[i] != NO_BONE) {
            *ProceduralOf(arms, s_effectBones[i]) = C44Matrix(
                scale, 0.0f, 0.0f, 0.0f,
                0.0f, scale, 0.0f, 0.0f,
                0.0f, 0.0f, scale, 0.0f,
                0.0f, 0.0f, 0.0f, 1.0f);
        }
    }

    for (CM2Model* child = arms->m_attachList; child; child = child->m_attachNext) {
        if (IsEffectAttachment(child->m_attachmentId)) {
            child->SetFadeAlpha(alpha);
        }
    }
}

static void ReleaseArms() {
    if (s_arms) {
        s_arms->Release();
        s_arms = nullptr;
    }

    if (s_body) {
        s_body->Release();
        s_body = nullptr;
    }

    s_bodySetUp = 0;

    s_source = nullptr;
    s_signature = 0;
    s_armsSetUp = 0;
    s_smoothedValid = 0;
}

static void HashValue(uint32_t& hash, uintptr_t value) {
    for (uint32_t i = 0; i < sizeof(value); i++) {
        hash = (hash ^ static_cast<uint8_t>(value >> (i * 8))) * 16777619u;
    }
}

static void HashChildren(uint32_t& hash, CM2Model* model) {
    for (CM2Model* child = model->m_attachList; child; child = child->m_attachNext) {
        HashValue(hash, reinterpret_cast<uintptr_t>(child));
        HashValue(hash, reinterpret_cast<uintptr_t>(child->m_shared));
        HashValue(hash, child->m_attachmentId);
        HashChildren(hash, child);
    }
}

// What the copy was duplicated from: the model, its attachment tree, its replaced textures and its geosets.
static uint32_t SourceSignature(CM2Model* model) {
    uint32_t hash = 2166136261u;
    HashValue(hash, reinterpret_cast<uintptr_t>(model));
    HashValue(hash, reinterpret_cast<uintptr_t>(model->m_shared));
    HashChildren(hash, model);

    M2Data* data = model->m_shared->m_data;

    for (uint32_t i = 0; i < data->textures.count; i++) {
        HashValue(hash, reinterpret_cast<uintptr_t>(model->m_textures[i]));
    }

    M2SkinProfile* skin = model->m_shared->m_skinData;

    if (skin) {
        for (uint32_t i = 0; i < skin->skinSections.count; i++) {
            HashValue(hash, model->m_skinSections[i]);
        }
    }

    return hash;
}

static BOOL IsListed(const uint32_t* list, uint32_t count, uint32_t id) {
    for (uint32_t i = 0; i < count; i++) {
        if (list[i] == id) {
            return 1;
        }
    }

    return 0;
}

// Removes every attachment whose id is not in the kept list.
static void PruneAttachments(CM2Model* arms, const uint32_t* kept, uint32_t keptCount) {
    uint32_t removed[NUM_ATTACH_SLOTS + 1];
    uint32_t count = 0;

    for (CM2Model* child = arms->m_attachList; child; child = child->m_attachNext) {
        uint32_t id = child->m_attachmentId;

        if (IsListed(kept, keptCount, id)) {
            continue;
        }

        BOOL listed = 0;

        for (uint32_t i = 0; i < count; i++) {
            listed |= removed[i] == id;
        }

        if (!listed && count < NUM_ATTACH_SLOTS + 1) {
            removed[count++] = id;
        }
    }

    for (uint32_t i = 0; i < count; i++) {
        arms->DetachAllChildrenById(removed[i]);
    }
}

static void EnableDrawRecursive(CM2Model* model, BOOL root) {
    model->m_runtimeFlags |= root ? (M2_FLAGS::M2_DRAW_ENABLED | M2_FLAGS::M2_PARTICLES_ENABLED) : (M2_FLAGS::M2_ATTACHED_DRAW_ENABLED | M2_FLAGS::M2_ATTACHED_PARTICLES_ENABLED);

    for (CM2Model* child = model->m_attachList; child; child = child->m_attachNext) {
        EnableDrawRecursive(child, 0);
    }
}

static uint16_t* TranslateListLink(CM2Model* source, CM2Model* arms, uint16_t* link, uint32_t boneCount) {
    if (!link) {
        return nullptr;
    }

    if (link == &source->m_animListHead) {
        return &arms->m_animListHead;
    }

    uintptr_t offset = reinterpret_cast<uintptr_t>(link) - reinterpret_cast<uintptr_t>(source->m_bones);
    uint32_t index = static_cast<uint32_t>(offset / sizeof(M2ModelBone));

    if (index >= boneCount) {
        return nullptr;
    }

    return &arms->m_bones[index].activeNext;
}

// Gives the copy the source's animation state: per-bone sequences and blends, and the model's active bone list
// (indices plus back links, translated into the copy). The copy's own procedural transforms (collapsed bones, arm
// IK) stay; the source's (head and spine twist, vehicle pitch) are not taken.
static void CopyAnimationState(CM2Model* source, CM2Model* arms) {
    uint32_t count = source->m_shared->m_data->bones.count;

    for (uint32_t i = 0; i < count; i++) {
        const M2ModelBone& from = source->m_bones[i];
        M2ModelBone& to = arms->m_bones[i];

        to.translation = from.translation;
        to.rotation = from.rotation;
        to.scale = from.scale;
        to.sequence = from.sequence;
        to.secondarySequence = from.secondarySequence;
        to.flags = (from.flags & ~M2CompBone::FLAGS::PROCEDURAL_TRANSFORM) | (to.flags & M2CompBone::FLAGS::PROCEDURAL_TRANSFORM);
        to.sequenceId = from.sequenceId;
        to.variationIndex = from.variationIndex;
        to.activeNext = from.activeNext;
        to.animListPrev = TranslateListLink(source, arms, from.animListPrev, count);
        to.blendEndTime = from.blendEndTime;
        to.invBlendDuration = from.invBlendDuration;
        to.blendWeightMax = from.blendWeightMax;
        to.blendFactor = from.blendFactor;
    }

    arms->m_animListHead = source->m_animListHead;
}

// ---- View space: the camera at the origin, +x forward, +y left, +z up, in model units ----

struct ArmsView {
    Mat3 rotation;    // model to view: the lean after undoing the chest's animated rotation
    C3Vector eye;     // model space point that sits at -offset from the camera
    C3Vector offset;  // camera position relative to the eye point (forward, left, up)

    C3Vector ToView(const C3Vector& p) const {
        return Mat3Apply(this->rotation, p - this->eye) - this->offset;
    }

    C3Vector ToModel(const C3Vector& q) const {
        return Mat3Apply(Mat3Transpose(this->rotation), q + this->offset) + this->eye;
    }

    C3Vector DirectionToModel(const C3Vector& q) const {
        return Mat3Apply(Mat3Transpose(this->rotation), q);
    }
};

// Model space globals of the copy's last Animate: m_boneMatrices map bone space to view space, m_matrixF4 model
// space to view space.
struct ArmsPose {
    CM2Model* model;
    C44Matrix toModel;

    C44Matrix Global(uint16_t bone) const {
        return this->model->m_boneMatrices[bone] * this->toModel;
    }

    C3Vector Point(uint16_t bone) const {
        return this->model->m_shared->m_data->bones[bone].pivot * this->Global(bone);
    }
};

static ArmsView MakeView(const ArmsPose* pose) {
    ArmsView view;
    C3Vector eye = s_headPivot;
    eye.x += s_cvArmsEyeForward->m_floatValue;
    eye.z += s_cvArmsEyeUp->m_floatValue;

    Mat3 chest = Mat3Identity();

    if (pose && s_chestBone != NO_BONE) {
        C44Matrix global = pose->Global(s_chestBone);
        C3Vector animated = eye * global;
        eye = eye + (animated - eye) * Clamp(s_cvArmsFollowBody->m_floatValue, 0.0f, 1.0f);
        chest = ScaledRotation(RotationOf(global), Clamp(s_cvArmsFollowTorso->m_floatValue, 0.0f, 1.0f));
    }

    // Lean (model space, the top tipping backward), applied after undoing the chest rotation.
    float lean = s_cvArmsLean->m_floatValue * DEG_TO_RAD_F;
    float c = cosf(lean);
    float s = sinf(lean);
    Mat3 leanRotation = { { { c, 0.0f, -s }, { 0.0f, 1.0f, 0.0f }, { s, 0.0f, c } } };

    view.rotation = Mat3Mul(leanRotation, Mat3Transpose(chest));
    view.eye = eye;
    view.offset = C3Vector(s_cvArmsForward->m_floatValue, -s_cvArmsRight->m_floatValue, s_cvArmsUp->m_floatValue);
    return view;
}

// Model to world: world(p) = camera + scale * (q.x * forward + q.y * left + q.z * up), q = view.ToView(p).
static C44Matrix ArmsWorldTransform(const ArmsView& view, CGCamera* camera, float scale) {
    C3Vector forward = camera->Forward();
    C3Vector up = camera->Up();
    C3Vector left = Cross(up, forward);

    // Column j of the view rotation is model axis j in view space (forward, left, up).
    const Mat3& r = view.rotation;
    C3Vector axisX = (forward * r.m[0][0] + left * r.m[1][0] + up * r.m[2][0]) * scale;
    C3Vector axisY = (forward * r.m[0][1] + left * r.m[1][1] + up * r.m[2][1]) * scale;
    C3Vector axisZ = (forward * r.m[0][2] + left * r.m[1][2] + up * r.m[2][2]) * scale;
    C3Vector origin = camera->m_position - (forward * view.offset.x + left * view.offset.y + up * view.offset.z) * scale - (axisX * view.eye.x + axisY * view.eye.y + axisZ * view.eye.z);

    return C44Matrix(
        axisX.x, axisX.y, axisX.z, 0.0f,
        axisY.x, axisY.y, axisY.z, 0.0f,
        axisZ.x, axisZ.y, axisZ.z, 0.0f,
        origin.x, origin.y, origin.z, 1.0f);
}

// ---- Hand targets and IK ----

static BOOL IsInteractionAnimation(uint32_t id) {
    for (uint32_t i = 0; i < sizeof(s_interactionAnimations) / sizeof(s_interactionAnimations[0]); i++) {
        if (s_interactionAnimations[i] == id) {
            return 1;
        }
    }

    return 0;
}

static BOOL IsActionAnimation(uint32_t id) {
    for (uint32_t i = 0; i < sizeof(s_actionAnimations) / sizeof(s_actionAnimations[0]); i++) {
        if (s_actionAnimations[i] == id) {
            return 1;
        }
    }

    return IsInteractionAnimation(id);
}

// Moves value towards target at a constant rate: a full 0..1 change takes riseTime upward, fallTime downward.
static float Approach(float value, float target, float elapsed, float riseTime, float fallTime) {
    float time = target > value ? riseTime : fallTime;
    float step = time > 0.0f ? elapsed / time : 1.0f;
    return target > value ? (value + step < target ? value + step : target) : (value - step > target ? value - step : target);
}

static float SmoothStep(float t) {
    return t * t * (3.0f - 2.0f * t);
}

// During actions: the animated hand offset from its shoulder (view space) to a framed hand target (view space).
// side: +1 right hand, -1 left hand; pair: the midpoint of both hands, resting slightly right of the centre.
static C3Vector MapHand(const C3Vector& offset, float side, BOOL pair) {
    float motion = s_cvArmsMotion->m_floatValue > 0.0f ? s_cvArmsMotion->m_floatValue : 0.0f;
    float outward = pair ? -offset.y : -offset.y * side - HAND_NEUTRAL_OUTWARD;

    float x = Clamp(s_cvArmsHandDistance->m_floatValue + HAND_ACTION_FORWARD + HAND_GAIN_FORWARD * motion * (offset.x - HAND_NEUTRAL_FORWARD), HAND_DISTANCE_MIN, HAND_DISTANCE_MAX);
    float y = pair ? -(HAND_PAIR_RIGHT + HAND_GAIN_SIDE * motion * outward) : -side * (s_cvArmsHandSpread->m_floatValue + HAND_GAIN_SIDE * motion * outward);
    float z = s_cvArmsHandHeight->m_floatValue + HAND_GAIN_UP * motion * (offset.z - HAND_NEUTRAL_UP);

    // Keep it in the frame at that depth.
    float elevation = Clamp(atan2f(z, x) * RAD_TO_DEG_F, HAND_ELEVATION_MIN, HAND_ELEVATION_MAX);
    float azimuth = Clamp(atan2f(-y, x) * RAD_TO_DEG_F, -HAND_AZIMUTH_LIMIT, HAND_AZIMUTH_LIMIT);

    return C3Vector(x, -x * tanf(azimuth * DEG_TO_RAD_F), x * tanf(elevation * DEG_TO_RAD_F));
}

// Between actions: the fixed guard pose, low in the frame.
static C3Vector GuardHand(float side, BOOL pair) {
    float y = pair ? -HAND_PAIR_RIGHT : -side * s_cvArmsHandSpread->m_floatValue;
    return C3Vector(s_cvArmsHandDistance->m_floatValue, y, s_cvArmsGuardHeight->m_floatValue);
}

// Pushes a hand target (view space) out of the clear zone around the crosshair, keeping its depth. side: +1 right
// hand, -1 left hand (which way a centred hand leaves); down: 0 radially out of the zone, 1 straight down.
static C3Vector KeepCenterClear(const C3Vector& target, float side, float down) {
    if (target.x <= 0.01f) {
        return target;
    }

    float azimuth = atan2f(-target.y, target.x) * RAD_TO_DEG_F;
    float elevation = atan2f(target.z, target.x) * RAD_TO_DEG_F;
    float u = azimuth / CLEAR_ZONE_AZIMUTH;
    float v = (elevation - CLEAR_ZONE_CENTER) / CLEAR_ZONE_HALF_HEIGHT;
    float r = sqrtf(u * u + v * v);

    if (r >= 1.0f) {
        return target;
    }

    // Radially out of the ellipse.
    float ru = r > 0.001f ? u / r : side;
    float rv = r > 0.001f ? v / r : 0.0f;
    float radialAzimuth = ru * CLEAR_ZONE_AZIMUTH;
    float radialElevation = CLEAR_ZONE_CENTER + rv * CLEAR_ZONE_HALF_HEIGHT;

    // Straight down to the ellipse's lower edge.
    float downElevation = CLEAR_ZONE_CENTER - CLEAR_ZONE_HALF_HEIGHT * sqrtf(1.0f - u * u);

    azimuth = radialAzimuth * (1.0f - down) + azimuth * down;
    elevation = radialElevation * (1.0f - down) + downElevation * down;

    return C3Vector(target.x, -target.x * tanf(azimuth * DEG_TO_RAD_F), target.x * tanf(elevation * DEG_TO_RAD_F));
}

static float PairWeight(const C3Vector wrist[NUM_ARM_SIDES]) {
    float gap = Length(wrist[ARM_RIGHT] - wrist[ARM_LEFT]);
    return Clamp((HAND_PAIR_FAR - gap) / (HAND_PAIR_FAR - HAND_PAIR_NEAR), 0.0f, 1.0f);
}

static void HandTargets(const ArmsPose& pose, const ArmsView& view, C3Vector targets[NUM_ARM_SIDES], float& pair) {
    C3Vector shoulder[NUM_ARM_SIDES];
    C3Vector wrist[NUM_ARM_SIDES];
    float action = SmoothStep(s_action);

    for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
        float side = i == ARM_RIGHT ? 1.0f : -1.0f;
        shoulder[i] = view.ToView(pose.Point(s_chains[i].upper));
        wrist[i] = view.ToView(pose.Point(s_chains[i].wrist));
        targets[i] = GuardHand(side, 0) * (1.0f - action) + MapHand(wrist[i] - shoulder[i], side, 0) * action;
    }

    // Two hands on one weapon (or close together): place the pair as one, keeping their spacing.
    pair = PairWeight(wrist);

    if (pair > 0.0f) {
        C3Vector middle = (wrist[ARM_RIGHT] + wrist[ARM_LEFT]) * 0.5f;
        C3Vector shoulders = (shoulder[ARM_RIGHT] + shoulder[ARM_LEFT]) * 0.5f;
        C3Vector middleTarget = GuardHand(1.0f, 1) * (1.0f - action) + MapHand(middle - shoulders, 1.0f, 1) * action;

        for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
            targets[i] = targets[i] * (1.0f - pair) + (middleTarget + (wrist[i] - middle)) * pair;
        }
    }

    if (s_cvArmsClearCenter->m_intValue) {
        for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
            targets[i] = KeepCenterClear(targets[i], i == ARM_RIGHT ? 1.0f : -1.0f, pair);
        }
    }

    // Lowered: below the frame.
    float drop = (1.0f - SmoothStep(s_raised)) * HANDS_LOWERED_DROP;

    for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
        targets[i].z -= drop;
    }
}

// The guard pose weapon direction of one hand (view space), and how much it applies.
static float GuardDirection(int32_t sideIndex, float pair, C3Vector& direction) {
    float side = sideIndex == ARM_RIGHT ? 1.0f : -1.0f;
    float guard = 1.0f - SmoothStep(s_action);

    if (s_rangedGuard) {
        direction = GUARD_BOW_DIRECTION;
        return sideIndex == ARM_LEFT ? guard : 0.0f;
    }

    C3Vector single(GUARD_MELEE_DIRECTION.x, GUARD_MELEE_DIRECTION.y * side, GUARD_MELEE_DIRECTION.z);
    direction = single * (1.0f - pair) + GUARD_PAIR_DIRECTION * pair;
    return guard;
}

// Two-bone IK: turns the upper arm about the shoulder and the forearm about the elbow so the wrist reaches the
// target (model space), the elbow bending down and outward. Writes the procedural transforms (parent space,
// applied after the animated rotation).
static void SolveArm(CM2Model* arms, const ArmsPose& pose, const ArmsView& view, const ArmChain& chain, float side, const C3Vector& target, const C3Vector& guardDirection, float guard) {
    M2Data* data = arms->m_shared->m_data;
    C3Vector shoulder = pose.Point(chain.upper);
    C3Vector elbow = pose.Point(chain.elbow);
    C3Vector wrist = pose.Point(chain.wrist);

    float upperLength = Length(elbow - shoulder);
    float lowerLength = Length(wrist - elbow);
    C3Vector toTarget = target - shoulder;
    float distance = Length(toTarget);

    if (upperLength < 0.0001f || lowerLength < 0.0001f || distance < 0.0001f) {
        return;
    }

    distance = Clamp(distance, fabsf(upperLength - lowerLength) + 0.001f, upperLength + lowerLength - 0.001f);
    C3Vector direction = toTarget * (1.0f / Length(toTarget));

    C3Vector pole = view.DirectionToModel(C3Vector(0.0f, -0.4f * side, -1.0f));
    C3Vector bend = pole - direction * Dot(pole, direction);

    if (Length(bend) < 0.000001f) {
        C3Vector down = view.DirectionToModel(C3Vector(0.0f, 0.0f, -1.0f));
        bend = down - direction * Dot(down, direction);
    }

    bend = Normalized(bend);

    float along = (upperLength * upperLength - lowerLength * lowerLength + distance * distance) / (2.0f * distance);
    float height = sqrtf(upperLength * upperLength - along * along > 0.0f ? upperLength * upperLength - along * along : 0.0f);
    C3Vector newElbow = shoulder + direction * along + bend * height;
    C3Vector reached = shoulder + direction * distance;

    Mat3 turnUpper = RotationBetween(elbow - shoulder, newElbow - shoulder);
    Mat3 turnLower = RotationBetween(Mat3Apply(turnUpper, wrist - elbow), reached - newElbow);

    uint16_t upperParent = ParentOf(data, chain.upper);
    uint16_t elbowParent = ParentOf(data, chain.elbow);

    if (upperParent == NO_BONE || elbowParent == NO_BONE) {
        return;
    }

    // A model space turn about a joint is the bone's parent-space turn Rp^T D Rp.
    Mat3 upperFrame = RotationOf(pose.Global(upperParent));
    Mat3 elbowFrame = Mat3Mul(turnUpper, RotationOf(pose.Global(elbowParent)));
    *ProceduralOf(arms, chain.upper) = RowMatrix(Mat3Mul(Mat3Transpose(upperFrame), Mat3Mul(turnUpper, upperFrame)));
    *ProceduralOf(arms, chain.elbow) = RowMatrix(Mat3Mul(Mat3Transpose(elbowFrame), Mat3Mul(turnLower, elbowFrame)));

    // The hand: turned back by a share of what the IK turned it, so it keeps its animated, body relative
    // orientation (weapons point the way the animation aims them); in the guard pose then turned so the weapon
    // axis points the guard direction.
    uint16_t wristParent = ParentOf(data, chain.wrist);

    if (wristParent == NO_BONE) {
        return;
    }

    Mat3 turned = Mat3Mul(turnLower, turnUpper);
    Mat3 wristTurn = ScaledRotation(Mat3Transpose(turned), Clamp(s_cvArmsHandKeep->m_floatValue, 0.0f, 1.0f));

    if (guard > 0.0f && chain.hand < data->bones.count) {
        Mat3 hand = Mat3Mul(wristTurn, Mat3Mul(turned, RotationOf(pose.Global(chain.hand))));
        C3Vector axis(hand.m[0][0], hand.m[1][0], hand.m[2][0]);
        C3Vector desired = view.DirectionToModel(Normalized(guardDirection));
        wristTurn = Mat3Mul(ScaledRotation(RotationBetween(axis, desired), guard), wristTurn);
    }

    Mat3 wristFrame = Mat3Mul(turned, RotationOf(pose.Global(wristParent)));
    *ProceduralOf(arms, chain.wrist) = RowMatrix(Mat3Mul(Mat3Transpose(wristFrame), Mat3Mul(wristTurn, wristFrame)));
}

static void ResetArmIK(CM2Model* arms) {
    for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
        if (s_chainValid[i]) {
            *ProceduralOf(arms, s_chains[i].upper) = C44Matrix();
            *ProceduralOf(arms, s_chains[i].elbow) = C44Matrix();
            *ProceduralOf(arms, s_chains[i].wrist) = C44Matrix();
        }
    }
}

static void UpdateArmIK(CM2Model* arms, const ArmsPose& pose, const ArmsView& view, float elapsed) {
    if (!s_chainValid[ARM_RIGHT] || !s_chainValid[ARM_LEFT]) {
        return;
    }

    C3Vector targets[NUM_ARM_SIDES];
    float pair = 0.0f;
    HandTargets(pose, view, targets, pair);

    float smoothing = s_cvArmsSmoothing->m_floatValue;

    if (!s_smoothedValid || smoothing <= 0.0f || elapsed > HAND_SMOOTHING_RESET) {
        for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
            s_smoothedTarget[i] = targets[i];
        }

        s_smoothedValid = 1;
    } else if (elapsed > 0.0f) {
        float k = 1.0f - expf(-elapsed / smoothing);

        for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
            s_smoothedTarget[i] = s_smoothedTarget[i] + (targets[i] - s_smoothedTarget[i]) * k;
        }
    }

    for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
        C3Vector direction;
        float guard = GuardDirection(i, pair, direction);
        SolveArm(arms, pose, view, s_chains[i], i == ARM_RIGHT ? 1.0f : -1.0f, view.ToModel(s_smoothedTarget[i]), direction, guard);
    }
}

static float ModelScale(CM2Model* model) {
    const C44Matrix& m = model->m_worldTransform;
    float scale = sqrtf(m.a0 * m.a0 + m.a1 * m.a1 + m.a2 * m.a2);
    return scale > 0.0001f ? scale : 1.0f;
}

// ---- Render pass ----

// Whether the sequence a bone plays (or blends from) is an action animation. M2ModelBone::sequenceId and
// M2ModelBoneSeq::m_sequenceIndex are only set on the bone a sequence was started on (the root for whole-body
// animations); CM2Model::AnimateST hands the playing sequence down to every descendant as m_animIndex.
static BOOL IsSequenceOf(CM2Model* model, uint16_t bone, BOOL (*classify)(uint32_t)) {
    M2Data* data = model->m_shared->m_data;
    const M2ModelBone& state = model->m_bones[bone];
    uint16_t sequences[2] = { state.sequence.m_animIndex, state.secondarySequence.m_animIndex };

    for (uint32_t i = 0; i < 2; i++) {
        if (sequences[i] < data->sequences.count && classify(data->sequences[sequences[i]].id)) {
            return 1;
        }
    }

    return 0;
}

static BOOL IsActionSequence(CM2Model* model, uint16_t bone) {
    return IsSequenceOf(model, bone, IsActionAnimation);
}

// Raised with weapons drawn, in combat or during an action; following the animation during an action.
static void UpdateHandState(CGUnit_C* unit, CM2Model* source, float elapsed, BOOL reset) {
    BOOL action = 0;

    for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
        if (s_chainValid[i]) {
            action |= IsActionSequence(source, s_chains[i].upper) || IsActionSequence(source, s_chains[i].wrist);
        }
    }

    BOOL raised = action || unit->m_sheatheState != WEAPONMODE_SHEATHEDMODE || (unit->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_IN_COMBAT) || s_cvArmsAlwaysRaised->m_intValue;
    s_rangedGuard = unit->m_sheatheState == WEAPONMODE_RANGEDMODE;

    if (reset) {
        s_raised = raised ? 1.0f : 0.0f;
        s_action = action ? 1.0f : 0.0f;
        return;
    }

    s_raised = Approach(s_raised, raised ? 1.0f : 0.0f, elapsed, HANDS_RAISE_TIME, HANDS_LOWER_TIME);
    s_action = Approach(s_action, action ? 1.0f : 0.0f, elapsed, ACTION_BLEND_IN, ACTION_BLEND_OUT);
}

static void SetSceneAsWorld(CM2Scene* scene) {
    uint32_t delta = World::s_m2Scene->m_time - scene->m_time;

    if (delta) {
        scene->AdvanceTime(delta);
    }

    scene->SetFloat18(World::s_m2Scene->m_float18);
    scene->m_passMask = World::s_m2Scene->m_passMask;
}

// As the world scene (CWorldScene::Render, CGWorldFrame::OnWorldRender): the view is still the world's.
static void DrawScene(CM2Scene* scene, CGCamera* camera) {
    scene->m_flags |= CM2Scene::SCENE_FLAGS::WORLD_ANIMATION_ACTIVE;
    scene->Animate(camera->m_position);
    scene->m_flags &= ~CM2Scene::SCENE_FLAGS::WORLD_ANIMATION_ACTIVE;
    scene->Draw(M2PASS_0);
    scene->Draw(M2PASS_2);
    scene->Draw(M2PASS_1);
}

static CM2Scene* CreateWorldClockScene() {
    CM2Scene* scene = M2CreateScene();

    if (scene) {
        scene->SetTime(World::s_m2Scene->m_time);
    }

    return scene;
}

static void FollowSource(CM2Model* source, CM2Model* copy) {
    CopyAnimationState(source, copy);
    copy->m_lightingCallback = source->m_lightingCallback;
    copy->m_lightingArg = source->m_lightingArg;
    copy->SetAnimating(1);
    EnableDrawRecursive(copy, 1);
}

// The body effects copy: at the real body's place, no geosets, only body effect attachments; world depth.
static void RenderBodyEffects(CM2Model* source, CGCamera* camera) {
    if (!s_body || !s_cvBodyEffects->m_intValue || !(s_body->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) || s_body->m_shared != source->m_shared) {
        return;
    }

    if (!s_bodySetUp) {
        M2SkinProfile* skin = s_body->m_shared->m_skinData;

        if (skin && s_body->m_skinSections) {
            for (uint32_t i = 0; i < skin->skinSections.count; i++) {
                s_body->m_skinSections[i] = 0;
            }
        }

        s_bodySetUp = 1;
    }

    if (!s_body->m_attachList) {
        return;
    }

    FollowSource(source, s_body);
    s_body->SetWorldTransform(source->m_worldTransform);

    if (!s_body->IsDrawable(0, 1)) {
        return;
    }

    SetSceneAsWorld(s_bodyScene);
    DrawScene(s_bodyScene, camera);
}

void CameraArmsRender(CGCamera* camera) {
    BOOL active = s_active && s_activeSerial != s_renderSerial && World::s_m2Scene;
    s_renderSerial = s_activeSerial;

    CGUnit_C* unit = active ? static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(s_activeGuid, TYPE_UNIT, __FILE__, __LINE__)) : nullptr;

    if (!unit || !ArmsAllowedFor(unit)) {
        s_active = 0;
        ReleaseArms();
        return;
    }

    CM2Model* source = unit->m_worldModel;

    if (!s_scene) {
        s_scene = CreateWorldClockScene();
    }

    if (!s_bodyScene) {
        s_bodyScene = CreateWorldClockScene();
    }

    if (!s_scene || !s_bodyScene) {
        return;
    }

    uint32_t signature = SourceSignature(source);

    if (!s_arms || s_source != source || s_signature != signature) {
        ReleaseArms();
        s_arms = s_scene->DuplicateModel(source, 0);
        s_body = s_bodyScene->DuplicateModel(source, 0);

        if (!s_arms) {
            return;
        }

        s_source = source;
        s_signature = signature;
        PruneAttachments(s_arms, s_keptAttachments, sizeof(s_keptAttachments) / sizeof(s_keptAttachments[0]));
        s_arms->SetWorldTransform(source->m_worldTransform);

        if (s_body) {
            PruneAttachments(s_body, s_bodyEffectAttachments, sizeof(s_bodyEffectAttachments) / sizeof(s_bodyEffectAttachments[0]));
            s_body->SetWorldTransform(source->m_worldTransform);
        }
    }

    // World projection and depth: before the arms clear the depth buffer.
    RenderBodyEffects(source, camera);

    if (!(s_arms->m_runtimeFlags & M2_FLAGS::M2_INITIALIZED) || s_arms->m_shared != source->m_shared) {
        return;
    }

    BOOL firstFrame = !s_armsSetUp;

    if (!s_armsSetUp) {
        if (!SetUpArms(s_arms)) {
            return;
        }

        s_armsSetUp = 1;
    }

    // Same clock as the world scene, so the copied sequence start times mean the same thing.
    SetSceneAsWorld(s_scene);

    uint32_t now = World::s_m2Scene->m_time;
    float elapsed = firstFrame ? 0.0f : static_cast<float>(now - s_lastFrameTime) * 0.001f;
    s_lastFrameTime = now;

    UpdateHandState(unit, source, elapsed, firstFrame || elapsed > HAND_SMOOTHING_RESET);

    if (s_raised <= 0.0f && s_cvArmsIK->m_intValue) {
        s_smoothedValid = 0;
        return;
    }

    FollowSource(source, s_arms);

    if (!s_arms->IsDrawable(0, 1)) {
        return;
    }

    // First pass: this frame's animated pose with the arm IK cleared, for the chest the view rides with and the
    // hands the IK frames. ForceAnimate, since Animate skips a model already animated at the scene's frame stamp
    // (CM2Scene::Animate below moves it on for the final pass).
    ResetArmIK(s_arms);
    UpdateHandEffects(s_arms);
    s_arms->ForceAnimate();

    ArmsView view = MakeView(nullptr);
    float determinant = s_arms->m_matrixF4.Determinant();

    if (s_arms->m_boneMatrices && fabsf(determinant) > 0.0000001f) {
        ArmsPose pose;
        pose.model = s_arms;
        pose.toModel = s_arms->m_matrixF4.Inverse(determinant);
        view = MakeView(&pose);

        if (s_cvArmsIK->m_intValue) {
            UpdateArmIK(s_arms, pose, view, elapsed);
        }
    }

    s_arms->SetWorldTransform(ArmsWorldTransform(view, camera, ModelScale(source)));

    C44Matrix savedProjection;
    GxXformProjection(savedProjection);

    float fov = Clamp(s_cvArmsFov->m_floatValue * DEG_TO_RAD_F, 0.1f, 3.0f);
    float nearClip = s_cvArmsNearClip->m_floatValue > 0.001f ? s_cvArmsNearClip->m_floatValue : 0.001f;

    // As CSimpleCamera::SetGxProjectionAndView: the vertical angle is 0.6 times the camera FOV.
    C44Matrix projection;
    GxuXformCreateProjection_Exact(fov * 0.6f, camera->m_aspect, nearClip, ARMS_FAR_CLIP, projection);
    GxXformSetProjection(projection);
    CShaderEffect::UpdateProjMatrix();

    GxSceneClear(GxBufferBit_Depth, CImVector());
    DrawScene(s_scene, camera);

    GxXformSetProjection(savedProjection);
    CShaderEffect::UpdateProjMatrix();
}

// ---- Kneeling: the camera follows the body down ----

// Yards to lower the camera this frame: while an interaction animation plays, how far the hidden body's chest has
// dropped below its rest height (from the real model's last animated pose), blended in and out and smoothed.
float CameraArmsEyeDrop(CGUnit_C* unit) {
    uint32_t now = World::s_m2Scene ? World::s_m2Scene->m_time : 0;
    float elapsed = s_eyeDropTime && now >= s_eyeDropTime ? static_cast<float>(now - s_eyeDropTime) * 0.001f : 0.0f;
    s_eyeDropTime = now;

    float target = 0.0f;
    BOOL interaction = 0;
    CM2Model* model = s_active && s_armsSetUp && unit ? unit->m_worldModel : nullptr;

    if (model && model == s_source && s_chestBone != NO_BONE && s_cvFollowKneel->m_floatValue > 0.0f && model->m_boneMatrices) {
        for (int32_t i = 0; i < NUM_ARM_SIDES; i++) {
            interaction |= s_chainValid[i] && IsSequenceOf(model, s_chains[i].upper, IsInteractionAnimation);
        }

        interaction |= IsSequenceOf(model, s_chestBone, IsInteractionAnimation);
        float determinant = model->m_matrixF4.Determinant();

        if (fabsf(determinant) > 0.0000001f) {
            C44Matrix global = model->m_boneMatrices[s_chestBone] * model->m_matrixF4.Inverse(determinant);
            C3Vector rest = model->m_shared->m_data->bones[s_chestBone].pivot;
            float drop = (rest.z - (rest * global).z) * ModelScale(model) * Clamp(s_cvFollowKneel->m_floatValue, 0.0f, 1.0f);
            target = Clamp(drop, 0.0f, EYE_DROP_MAX);
        }
    }

    s_interaction = Approach(s_interaction, interaction ? 1.0f : 0.0f, elapsed, EYE_DROP_BLEND, EYE_DROP_BLEND);
    target *= SmoothStep(s_interaction);

    if (elapsed <= 0.0f || elapsed > HAND_SMOOTHING_RESET) {
        s_eyeDrop = target;
    } else {
        s_eyeDrop += (target - s_eyeDrop) * (1.0f - expf(-elapsed / EYE_DROP_SMOOTHING));
    }

    return s_active ? s_eyeDrop : 0.0f;
}

#endif
