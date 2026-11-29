#include "MapWeather.h"
#include "WoW/Source/WorldClient/WorldConstants.h"
#include <cfloat>
#include <new>
#include "Engine/Source/ConsoleBase/ConsoleVar.h"
#include "Engine/Source/ConsoleBase/Types.h"
#include "Engine/Source/Storm/H/storm.h"
#include "Engine/Source/Tempest/CMath.h"
#include "WoW/Source/WorldClient/Sand.h"
#include "WoW/Source/WorldClient/Rain.h"
#include <cmath>
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"
#include "WoW/Source/WorldClient/World.h"
#include "Engine/Source/Os/TimeManager.h"
#include "WoW/Source/DB/Rec/WeatherRec.h"
#include "WoW/Source/WorldClient/Map.h"
#include "WoW/Source/WorldClient/DayNight.h"
#include "WoW/Source/WorldClient/DayNight__DNInfo.h"
#include "Engine/Source/Os/Time.h"
#include "Engine/Source/ConsoleBase/IConsole.h"
#include "Rain.h"
#include <cstdint>
#include "Engine/Source/Base/Handle.h"
#include "Engine/Source/Gx/CGxDevice/CGxShader.h"
#include "Engine/Source/Gx/CGxTexFlags.h"
#include "Engine/Source/Gx/CGxVertexPCT.h"
#include "Engine/Source/Gx/Gx.h"
#include "Engine/Source/Services/Texture.h"
#include "Engine/Source/ShaderEffect/ShaderEffect.h"
#include "Engine/Source/Tempest/C33Matrix.h"
#include "Engine/Source/Tempest/C44Matrix.h"
#include "Engine/Source/Tempest/C4Vector.h"
#include "Engine/Source/Tempest/CRandom.h"
#include "WoW/Source/WorldClient/CPortalView.h"
#include "WoW/Source/WorldClient/FrameTime.h"
#include "WoW/Source/WorldClient/MapWeather.h"
#include "Engine/Source/Gx/CGxVertexPT.h"
#include "Engine/Source/ShaderEffect/Types.h"
#include "WoW/Source/Object/Types.h"
#include "Engine/Source/Gx/CGxBuf.h"
#include "Engine/Source/Tempest/C2Vector.h"
#include "Engine/Source/Tempest/C3Spline.h"
#include "Engine/Source/Tempest/C3Spline_CatmullRom.h"
#include "WoW/Source/Object/CMoveSpline.h"
#include "WoW/Source/Object/MovementShared.h"
#include "WoW/Source/Object/ObjectClient/Movement_C.h"
#include "Sand.h"
#include "Engine/Source/Gx/CGxVertexPC.h"
#include "Engine/Source/Tempest/CRect.h"
#include "Mists.h"
#include "Engine/Source/Gx/CGxDevice/CGxDevice.h"
#ifdef WOWDECOMP_TOOL_FEATURES
#include "WoW/Source/WorldClient/WorldGameServices.h"
#endif

// STATIC: 0x00ADF1F8
float s_weatherDensity = 0.66f;

// STATIC: 0x00CD8528
uint8_t s_weatherTypeForced;

// VERIFY: 63454e2e manual
// OFFSET: 0x00783B30
int32_t Weather::TimeToFixed(float seconds) {
    float ticks = seconds * 1024.0f;
    return CMath::fint_(ticks - 0.5f);
}

// INLINED
WeatherGridCell::WeatherGridCell() {
    this->m_cellIndex.x = -9999;
    this->m_cellIndex.y = -9999;

    for (uint32_t i = 0; i < sizeof(this->m_heights) / sizeof(this->m_heights[0]); i++) {
        this->m_heights[i] = FLT_MAX;
    }
}

// VERIFY: 4502f4fc auto
// OFFSET: 0x00783BD0
static float __stdcall GetHeightOrDefault(const C3Vector* position) {
    float height;

    if (CMap::QueryHeight(*position, 200.0f, &height)) {
        return height;
    }

    return position->z - 200.0f;
}

// VERIFY: 4e33c407 manual
// OFFSET: 0x00783C10
float WeatherGridCell::GetHeight(const C3Vector* position) {
    float x = position->x - this->m_cellIndex.x * 33.333332f;
    float y = position->y - this->m_cellIndex.y * 33.333332f;

    if (x < 0.0f || y < 0.0f) {
        return FLT_MAX;
    }

    float scaledY = y * 0.96f;
    int32_t cellY = CMath::fint_(scaledY - 0.5f);
    float scaledX = x * 0.96f;
    int32_t cellX = CMath::fint_(scaledX - 0.5f);

    if (cellX < 0 || cellY < 0 || cellX >= 32 || cellY >= 32) {
        return FLT_MAX;
    }

    float* height = &this->m_heights[cellY * 32 + cellX];

    if (*height == FLT_MAX) {
        *height = GetHeightOrDefault(position);
    }

    return *height;
}

// VERIFY: 46769949 auto
// OFFSET: 0x00783CE0
float WeatherGrid::GetSubCellHeight(const C2iVector* cell, float z) {
    WeatherGridCell* gridCell = this->m_cells[cell->y >> 5][cell->x >> 5];
    float* height = &gridCell->m_heights[(cell->y & 0x1F) * 32 + (cell->x & 0x1F)];
    C3Vector position(cell->x * 1.0416666f + this->m_minCell.x * 33.333332f + 0.52083331f, cell->y * 1.0416666f + this->m_minCell.y * 33.333332f + 0.52083331f, z);

    if (*height != FLT_MAX) {
        return *height;
    }

    float result;

    if (CMap::QueryHeight(position, 200.0f, &result)) {
        *height = result;
    } else {
        *height = z - 200.0f;
    }

    return *height;
}

// VERIFY: bbd3deed manual
// OFFSET: 0x00783DC0
CiRect* WeatherGrid::GetCellBounds(CiRect* bounds) {
    bounds->minY = 0xFFFF;
    bounds->maxY = -0xFFFF;
    bounds->minX = 0xFFFF;
    bounds->maxX = -0xFFFF;

    for (uint32_t y = 0; y < 5; y++) {
        for (uint32_t x = 0; x < 5; x++) {
            WeatherGridCell* cell = this->m_cells[y][x];

            if (!cell) {
                continue;
            }

            if (cell->m_cellIndex.x < bounds->minX) {
                bounds->minX = cell->m_cellIndex.x;
            }

            if (cell->m_cellIndex.x > bounds->maxX) {
                bounds->maxX = cell->m_cellIndex.x;
            }

            if (cell->m_cellIndex.y < bounds->minY) {
                bounds->minY = cell->m_cellIndex.y;
            }

            if (cell->m_cellIndex.y > bounds->maxY) {
                bounds->maxY = cell->m_cellIndex.y;
            }
        }
    }

    return bounds;
}

// VERIFY: b61c5f42 manual
// OFFSET: 0x00783FB0
WeatherGridBase::~WeatherGridBase() {
}

// VERIFY: d6faa539 manual
// OFFSET: 0x00784AB0
WeatherGrid::WeatherGrid() {
    this->unused_0004 = 0.0f;
    this->unused_0008 = 0.0f;
    this->unused_000C = 0.0f;
    this->m_originCell.x = 0;
    this->m_originCell.y = 0;
    this->m_minCell.x = 0;
    this->m_minCell.y = 0;
    this->m_minSample.x = 0;
    this->m_minSample.y = 0;

    for (uint32_t y = 0; y < 5; y++) {
        for (uint32_t x = 0; x < 5; x++) {
            this->m_cells[y][x] = new (SMemAlloc(sizeof(WeatherGridCell), __FILE__, __LINE__, 0)) WeatherGridCell();
        }
    }
}

// VERIFY: 6499eaa9 auto
// OFFSET: [0x00784B80, 0x00786850]
WeatherGrid::~WeatherGrid() {
    for (uint32_t y = 0; y < 5; y++) {
        for (uint32_t x = 0; x < 5; x++) {
            if (this->m_cells[y][x]) {
                SMemFree(this->m_cells[y][x], "delete", SLOG_FUNCTION, 0);
            }
        }
    }
}

// VERIFY: b6c66264 auto
// OFFSET: 0x00784B60
void WeatherGrid::GetCellSpacing(float* cellSize, float* cellsPerYard) {
    *cellSize = 1.0416666f;
    *cellsPerYard = 0.96f;
}

// VERIFY: 8e6d2779 auto
// OFFSET: 0x00784BE0
float WeatherGrid::GetHeight(const C3Vector* position) {
    uint32_t x = static_cast<int32_t>(floor(position->x * OO_COORD_TO_CHUNK)) - this->m_minCell.x;
    uint32_t y = static_cast<int32_t>(floor(position->y * OO_COORD_TO_CHUNK)) - this->m_minCell.y;

    if (x > 4 || y > 4) {
        return FLT_MAX;
    }

    return this->m_cells[y][x]->GetHeight(position);
}

// VERIFY: efebdce6 manual
// OFFSET: 0x00784C60
bool WeatherGrid::Raycast(const C3Vector* start, const C3Vector* end, C3Vector* hit) {
    *hit = *start;
    int32_t startX = static_cast<int32_t>(floor(start->x * 0.96f)) - this->m_minSample.x;
    int32_t startY = static_cast<int32_t>(floor(start->y * 0.96f)) - this->m_minSample.y;
    int32_t endX = static_cast<int32_t>(floor(end->x * 0.96f)) - this->m_minSample.x;
    int32_t endY = static_cast<int32_t>(floor(end->y * 0.96f)) - this->m_minSample.y;
    C3Vector delta(end->x - start->x, end->y - start->y, end->z - start->z);
    C2iVector distance;
    distance.x = abs(endX - startX);
    distance.y = abs(endY - startY);
    int32_t steps;
    int32_t error;
    int32_t errorDiagonal;
    int32_t errorStraight;
    int32_t straightX;
    int32_t straightY;
    int32_t diagonalX;

    if (distance.MajorAxis()) {
        steps = distance.y;
        error = 2 * distance.x - distance.y;
        errorDiagonal = 2 * (distance.x - distance.y);
        errorStraight = 2 * distance.x;
        straightX = 0;
        diagonalX = 1;
        straightY = 1;
    } else {
        steps = distance.x;
        error = 2 * distance.y - distance.x;
        errorStraight = 2 * distance.y;
        errorDiagonal = 2 * (distance.y - distance.x);
        straightX = 1;
        diagonalX = 1;
        straightY = 0;
    }

    int32_t diagonalY = 1;

    if (end->x < start->x) {
        straightX = -straightX;
        diagonalX = -1;
    }

    if (end->y < start->y) {
        straightY = -straightY;
        diagonalY = -1;
    }

    int32_t count = steps <= 0 ? 1 : steps;
    C2iVector cell;
    cell.x = startX;
    cell.y = startY;
    float step = 1.0f / count;
    int32_t i = 0;

    while (cell.x >= 0 && cell.y >= 0 && cell.x < 160 && cell.y < 160) {
        float t = i * step;
        hit->x = delta.x * t + start->x;
        hit->y = delta.y * t + start->y;
        hit->z = delta.z * t + start->z;
        float z = hit->z;
        float height = this->GetSubCellHeight(&cell, hit->z);

        if (height > z) {
            hit->z = height;
            return true;
        }

        if (error > 0) {
            error += errorDiagonal;
            cell.x += diagonalX;
            cell.y += diagonalY;
        } else {
            error += errorStraight;
            cell.x += straightX;
            cell.y += straightY;
        }

        if (i == count) {
            *hit = *end;
        }

        if (++i > count) {
            return false;
        }
    }

    *hit = *start;
    return false;
}

// VERIFY: 32392fc5 auto
// OFFSET: 0x00784F20
void WeatherGrid::UpdateOriginCell(const C3Vector* position) {
    int32_t x = static_cast<int32_t>(floor(position->x * OO_COORD_TO_CHUNK));
    int32_t y = static_cast<int32_t>(floor(position->y * OO_COORD_TO_CHUNK));

    if (x == this->m_originCell.x && y == this->m_originCell.y) {
        return;
    }

    this->m_originCell.y = y;
    this->m_minCell.y = y - 2;
    this->m_minCell.x = x - 2;
    this->m_originCell.x = x;
    this->m_minSample.x = 32 * this->m_minCell.x;
    this->m_minSample.y = 32 * this->m_minCell.y;
    WeatherGridCell* cells[25];

    for (uint32_t row = 0; row < 5; row++) {
        for (uint32_t col = 0; col < 5; col++) {
            cells[row * 5 + col] = this->m_cells[row][col];
            this->m_cells[row][col] = nullptr;
        }
    }

    for (int32_t row = 0; row < 5; row++) {
        for (int32_t col = 0; col < 5; col++) {
            for (uint32_t i = 0; i < 25; i++) {
                if (cells[i] && cells[i]->m_cellIndex.x == col + this->m_minCell.x && cells[i]->m_cellIndex.y == row + this->m_minCell.y) {
                    this->m_cells[row][col] = cells[i];
                    cells[i] = nullptr;
                    break;
                }
            }
        }
    }

    for (int32_t row = 0; row < 5; row++) {
        for (int32_t col = 0; col < 5; col++) {
            if (this->m_cells[row][col]) {
                continue;
            }

            for (uint32_t i = 0; i < 25; i++) {
                if (!cells[i]) {
                    continue;
                }

                WeatherGridCell* cell = cells[i];
                this->m_cells[row][col] = cell;
                cells[i] = nullptr;
                cell->m_cellIndex.x = col + this->m_minCell.x;
                cell->m_cellIndex.y = row + this->m_minCell.y;

                for (uint32_t j = 0; j < sizeof(cell->m_heights) / sizeof(cell->m_heights[0]); j++) {
                    cell->m_heights[j] = FLT_MAX;
                }

                break;
            }
        }
    }
}

// VERIFY: 9756c64f manual
// OFFSET: 0x007844F0
void Snow::SetStormIntensity(float intensity) {
    uint8_t useShaders = this->m_useWeatherShaders;
    this->m_intensity = intensity;
    float rate = useShaders ? 14000.0f : 1300.0f;
    this->m_particlesPerFrame = s_weatherDensity * rate * intensity;
    this->m_maxBuildTime = rate * 0.00016276042f;
    float mistRate = useShaders ? 48.0f : 24.0f;
    float excess = intensity - 0.5f;
    float scale = excess >= 0.0f ? s_weatherDensity * (excess + excess) : s_weatherDensity * (0.0f + 0.0f);
    this->m_mists.m_spawnRate = mistRate * scale;
}

// VERIFY: 3630477a manual
// OFFSET: 0x00784850
void Weather::SetStormIntensity(float target, float current) {
    uint32_t now = OsGetAsyncTimeMs();
    float delta = current - target;
    float t = (now - this->m_intensityStartTime) * 0.001f / (fabs(delta + 0.001f) * 10.0f);

    if (t < 0.0f) {
        t = 0.0f;
    } else if (t >= 1.0f) {
        t = 1.0f;
    }

    this->m_intensity = target + delta * t;
    float intensity = (this->m_intensity - 0.25f) * 1.3333334f;

    if (intensity < 0.0f) {
        intensity = 0.0f;
    }

    if (this->m_rain) {
        this->m_rain->SetStormIntensity(intensity);
    }

    if (this->m_snow) {
        this->m_snow->SetStormIntensity(intensity);
    }

    if (this->m_sand) {
        this->m_sand->SetStormIntensity(intensity);
    }

    float elapsed = (now - this->m_fogStartTime) * 0.001f;
    float fade = elapsed / (fabs((this->m_targetFogIntensity - this->m_startFogIntensity) * 4.0f + 0.001f) * 10.0f);

    if (fade < 0.0f) {
        fade = 0.0f;
    } else if (fade >= 1.0f) {
        fade = 1.0f;
    }

    this->m_fogIntensity = this->m_startFogIntensity + fade * (this->m_targetFogIntensity - this->m_startFogIntensity);
    float blend = elapsed / (fabs(0.001f + 4.0f * (this->m_targetDensityBlend - this->m_startDensityBlend)) * 5.0f);

    if (blend < 0.0f) {
        blend = 0.0f;
    } else if (1.0f <= blend) {
        blend = 1.0f;
    }

    this->m_densityBlend = blend * (this->m_targetDensityBlend - this->m_startDensityBlend) + this->m_startDensityBlend;
    DayNight::GetInfo()->weatherIntensity = this->m_fogIntensity * this->m_densityBlend;
    DayNight::ResetFogAccumulators(false);
    this->m_densityChanged = 0;
}

// VERIFY: c46e1162 manual
// OFFSET: 0x00787780
Weather::Weather() {
    this->m_targetIntensity = 0.0f;
    this->m_startIntensity = 0.0f;
    this->m_intensity = 0.0f;
    this->m_targetFogIntensity = 0.0f;
    this->m_startFogIntensity = 0.0f;
    this->m_fogIntensity = 0.0f;
    this->m_intensityStartTime = 0;
    this->m_fogStartTime = 0;
    this->m_pendingType = WEATHER_EFFECT_PENDING_NONE;
    this->m_densityChanged = 0;
    this->m_immediate = 0;
    this->m_densityBlend = 1.0f;
    this->m_startDensityBlend = 1.0f;
    this->m_targetDensityBlend = 1.0f;
    this->m_color.b = 0xFF;
    this->m_color.g = 0xFF;
    this->m_color.r = 0xFF;
    this->m_color.a = 0xFF;
    this->m_rain = nullptr;
    this->m_snow = nullptr;
    this->m_sand = nullptr;
    this->m_grid = nullptr;
    this->m_playerVelocityX = 0.0f;
    this->m_playerVelocityY = 0.0f;
    this->m_playerVelocityZ = 0.0f;
    this->m_transportVelocityX = 0.0f;
    this->m_transportVelocityY = 0.0f;
    this->m_transportVelocityZ = 0.0f;
    this->m_positionX = 0.0f;
    this->m_positionY = 0.0f;
    this->m_positionZ = 0.0f;
    this->m_onTaxi = 0;
    this->m_facing = 0.0f;
    this->m_speed = 0.0f;
    this->m_hasUpdated = 0;

    this->m_grid = new (SMemAlloc(sizeof(WeatherGrid), __FILE__, __LINE__, 0)) WeatherGrid();

    CVar::Register("weatherDensity", nullptr, CVAR_FLAGS::CVAR_NONE, "2", CVarHandler_weatherDensity, CATEGORY_DEFAULT, false, nullptr, false);
    s_useShaders = CVar::Register("useWeatherShaders", nullptr, CVAR_FLAGS::CVAR_NONE, "1", nullptr, CATEGORY_DEFAULT, false, nullptr, false);

    uint32_t forcedType = 0;

    if (SRegLoadValue("Internal", "force-weather-type-on", 0, &forcedType) && forcedType > 0 && forcedType < 4) {
        this->SetType(forcedType, 1.0f, nullptr, false, 1.0f);
        s_weatherTypeForced = 1;
    }

    this->m_precipTexture[0] = '\0';
}

// VERIFY: 99319c82 manual
// OFFSET: 0x0078D540
Weather::~Weather() {
    this->Clear();

    delete this->m_grid;
    this->m_grid = nullptr;

    this->m_playerDeltas.Clear();
    this->m_transportDeltas.Clear();
}

// VERIFY: f3eaf113 auto
// OFFSET: 0x0078D0B0
void Weather::Clear() {
    if (this->m_rain) {
        Rain* rain = this->m_rain;
        rain->~Rain();
        SMemFree(rain, "delete", SLOG_FUNCTION, 0);
    }

    this->m_rain = nullptr;

    if (this->m_snow) {
        Snow* snow = this->m_snow;
        snow->~Snow();
        SMemFree(snow, "delete", SLOG_FUNCTION, 0);
    }

    this->m_snow = nullptr;

    if (this->m_sand) {
        Sand* sand = this->m_sand;
        sand->~Sand();
        SMemFree(sand, "delete", SLOG_FUNCTION, 0);
    }

    this->m_sand = nullptr;
}

// VERIFY: 8429a026 auto
// OFFSET: 0x0078D130
void Weather::Reset() {
    if (s_weatherTypeForced) {
        return;
    }

    this->Clear();
    this->m_startIntensity = 0.0f;
    this->m_pendingType = WEATHER_EFFECT_PENDING_NONE;
    this->m_targetIntensity = 0.0f;
    this->m_precipTexture[0] = '\0';
    this->m_intensity = 0.0f;
    this->m_startFogIntensity = 0.0f;
    this->m_targetFogIntensity = 0.0f;
    this->m_fogIntensity = 0.0f;
    this->m_targetDensityBlend = 1.0f;
    this->m_startDensityBlend = 1.0f;
    this->m_densityBlend = 1.0f;
}

// VERIFY: 2089fdca manual
// OFFSET: 0x00784A30
bool Weather::GetActiveEffectBounds(CAaBox* bounds) {
    if (this->m_rain) {
        *bounds = this->m_rain->m_bbox;
        return true;
    }

    if (this->m_snow) {
        *bounds = this->m_snow->m_bbox;
        return true;
    }

    if (this->m_sand) {
        *bounds = this->m_sand->GetBoundingBox();
        return true;
    }

    return false;
}

// OFFSET: 0x0078CA50
void Weather::Render() {
    if (!this->m_hasUpdated) {
        return;
    }

    if (this->m_rain) {
        this->m_rain->Render();
    }

    if (this->m_snow) {
        this->m_snow->Render();
    }

    if (this->m_sand) {
        this->m_sand->Render();
    }
}

// VERIFY: 2ffa4bed manual
// OFFSET: 0x0078D170
void Weather::Update() {
    this->UpdatePosDeltas();
#ifdef WOWDECOMP_TOOL_FEATURES
    WOWGUID activePlayer = WorldGame::GetActivePlayer();
#else
    WOWGUID activePlayer = ClntObjMgrGetActivePlayer();
#endif

    if (activePlayer) {
#ifdef WOWDECOMP_TOOL_FEATURES
        CGUnit_C* player = static_cast<CGUnit_C*>(WorldGame::ObjectPtr(activePlayer, TYPE_PLAYER, __FILE__, __LINE__));
#else
        CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(activePlayer, TYPE_PLAYER, __FILE__, __LINE__));
#endif

        if (player) {
            C3Vector delta(this->m_playerVelocityX, this->m_playerVelocityY, 0.0f);

            if (CMath::sqrt_(delta.y * delta.y + delta.x * delta.x) < 1.0f || (player->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI)) {
                this->m_facing = player->GetFacing();
            } else {
                delta.Normalize();
                float angle = atan2f(delta.y, delta.x);
                this->m_facing = angle;

                if (angle < 0.0f) {
                    this->m_facing = angle + TWO_PI;
                }
            }

            this->m_onTaxi = (player->m_unit->unitFieldFlags & UNIT_FLAGS::UNIT_FLAG_ON_TAXI) != 0;
            C3Vector position = player->GetPosition();
            this->m_positionX = position.x;
            this->m_positionY = position.y;
            this->m_positionZ = position.z;

            Weather* weather = World::s_weather;

            if (weather->m_transportVelocityX * weather->m_transportVelocityX + weather->m_transportVelocityY * weather->m_transportVelocityY + weather->m_transportVelocityZ * weather->m_transportVelocityZ <= 2.0f) {
                this->m_speed = player->m_movement->m_currentSpeed;
            } else {
                this->m_speed = CMath::sqrt_(this->m_transportVelocityX * this->m_transportVelocityX + this->m_transportVelocityY * this->m_transportVelocityY);
            }
        }
    }

    bool stormUpdated = false;

    if (this->m_pendingType != WEATHER_EFFECT_PENDING_NONE) {
        int32_t active = 0;

        if (this->m_rain) {
            active = this->m_rain->CountActivePackets();
        }

        if (this->m_snow) {
            active += this->m_snow->CountActivePackets();
        }

        if (this->m_sand) {
            active += this->m_sand->CountActivePackets();
        }

        if (active > 0 && this->m_immediate) {
            this->SetStormIntensity(this->m_startIntensity, this->m_targetIntensity < 0.25f ? this->m_targetIntensity : 0.25f);
            stormUpdated = true;

            if (this->m_snow) {
                this->m_snow->m_fadeOut = 1;
                this->m_snow->m_mists.m_fadeOut = 1;
            }

            if (this->m_rain) {
                this->m_rain->m_fadeOut = 1;
                this->m_rain->m_mists.m_fadeOut = 1;
            }

            if (this->m_sand) {
                this->m_sand->m_fadeOut = 1;
                this->m_sand->m_mists.m_fadeOut = 1;
            }
        } else {
            this->Clear();

            switch (this->m_pendingType) {
                case WEATHER_EFFECT_RAIN: {
                    void* mem = SMemAlloc(sizeof(Rain), __FILE__, __LINE__, 0);
                    this->m_rain = mem ? new (mem) Rain(130.0f, 75.0f) : nullptr;
                    break;
                }

                case WEATHER_EFFECT_SNOW: {
                    void* mem = SMemAlloc(sizeof(Snow), __FILE__, __LINE__, 0);
                    this->m_snow = mem ? new (mem) Snow(90.0f, 60.0f) : nullptr;
                    break;
                }

                case WEATHER_EFFECT_SAND: {
                    void* mem = SMemAlloc(sizeof(Sand), __FILE__, __LINE__, 0);
                    this->m_sand = mem ? new (mem) Sand(40.0f, 25.0f) : nullptr;
                    break;
                }
            }

            this->m_intensityStartTime = OsGetAsyncTimeMs();
            this->m_startIntensity = this->m_intensity;
            this->m_pendingType = WEATHER_EFFECT_PENDING_NONE;
        }
    }

    if (this->m_rain || this->m_snow || this->m_sand) {
        this->m_grid->UpdateOriginCell(&CWorldScene::s_activeWorldView);
    }

    bool changed = fabsf(this->m_intensity - this->m_targetIntensity) >= 0.00000023841858f || fabsf(this->m_fogIntensity - this->m_targetFogIntensity) >= 0.00000023841858f || fabsf(this->m_densityBlend - this->m_targetDensityBlend) >= 0.00000023841858f;

    if ((changed && !stormUpdated) || this->m_densityChanged) {
        this->SetStormIntensity(this->m_startIntensity, this->m_targetIntensity);
    }

    this->m_hasUpdated = 1;
}

// VERIFY: f7fa9fb7 manual
// OFFSET: 0x00783B60
uint32_t Weather::GetType() const {
    if (this->m_rain) {
        return WEATHER_EFFECT_RAIN;
    }

    if (this->m_snow) {
        return WEATHER_EFFECT_SNOW;
    }

    if (this->m_sand) {
        return WEATHER_EFFECT_SAND;
    }

    return WEATHER_EFFECT_NONE;
}

// VERIFY: 9b9ae04a manual
// OFFSET: 0x007846A0
void Weather::SetType(uint32_t type, float intensity, const WeatherRec* rec, bool immediate, float transitionTime) {
    if (s_weatherTypeForced || type > WEATHER_EFFECT_SAND) {
        return;
    }

    this->m_immediate = immediate;
    bool unchanged = true;

    if (this->GetType() != type) {
        this->m_precipTexture[0] = '\0';
        unchanged = false;
    }

    bool copied = false;

    if (rec) {
        this->m_color.Set(1.0f, rec->m_effectColor[0], rec->m_effectColor[1], rec->m_effectColor[2]);

        if (SStrLen(rec->m_effectTexture) > 0 && SStrCmpI(this->m_precipTexture, rec->m_effectTexture, STORM_MAX_STR)) {
            unchanged = false;
            SStrCopy(this->m_precipTexture, rec->m_effectTexture, STORM_MAX_STR);
            copied = true;
        }
    }

    if (SStrLen(this->m_precipTexture) <= 0 && !copied) {
        this->FillInDefaultPrecipTexturePath(type);
        unchanged = false;
    }

    if (this->GetType() != type || !unchanged) {
        this->m_pendingType = type;
    }

    float density = intensity < 0.0f ? 0.0f : (intensity >= 1.0f ? 1.0f : intensity);
    this->m_startIntensity = this->m_targetIntensity;
    this->m_targetIntensity = density;

    float time;

    if (this->GetType() == WEATHER_EFFECT_NONE) {
        this->m_targetDensityBlend = transitionTime;
        time = transitionTime;
    } else if (type == WEATHER_EFFECT_NONE) {
        time = this->m_targetDensityBlend;
    } else {
        time = transitionTime;
    }

    this->m_startDensityBlend = this->m_targetDensityBlend;
    this->m_targetDensityBlend = time;

    if (!immediate) {
        this->m_densityChanged = 1;
        this->m_startIntensity = density;
        this->m_intensity = density;
        this->m_startDensityBlend = time;
        this->m_densityBlend = time;
    }

    this->m_targetFogIntensity = density < 0.0f ? 0.0f : (density >= 0.25f ? 0.25f : density);
    this->m_startFogIntensity = this->m_startIntensity < 0.0f ? 0.0f : (this->m_startIntensity >= 0.25f ? 0.25f : this->m_startIntensity);

    uint32_t now = OsGetAsyncTimeMs();
    this->m_intensityStartTime = now;
    this->m_fogStartTime = now;
}

// VERIFY: 54aaddcb manual
// OFFSET: 0x0078C500
void Weather::UpdatePosDeltas() {
    uint32_t total = 0;

    for (PosDelta* delta = this->m_playerDeltas.Head(); delta;) {
        total += delta->m_time;
        PosDelta* next = this->m_playerDeltas.Next(delta);

        if (total >= 150) {
            this->m_playerDeltas.DeleteNode(this->m_playerDeltas.Head());
        }

        delta = next;
    }

    total = 0;

    for (PosDelta* delta = this->m_transportDeltas.Head(); delta;) {
        total += delta->m_time;
        PosDelta* next = this->m_transportDeltas.Next(delta);

        if (total >= 150) {
            this->m_transportDeltas.DeleteNode(this->m_transportDeltas.Head());
        }

        delta = next;
    }

    C3Vector playerPos;
    C3Vector playerVelocity;
    C3Vector transportPos;
#ifdef WOWDECOMP_TOOL_FEATURES
    WOWGUID activePlayer = WorldGame::GetActivePlayer();
#else
    WOWGUID activePlayer = ClntObjMgrGetActivePlayer();
#endif

    if (activePlayer) {
#ifdef WOWDECOMP_TOOL_FEATURES
        CGUnit_C* player = static_cast<CGUnit_C*>(WorldGame::ObjectPtr(activePlayer, TYPE_PLAYER, __FILE__, __LINE__));
#else
        CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(activePlayer, TYPE_PLAYER, __FILE__, __LINE__));
#endif

        if (player) {
            playerPos = player->GetPosition();
            playerVelocity = player->m_movement->m_moveDir * player->m_movement->m_currentSpeed;

            if (player->GetTransportGUID()) {
#ifdef WOWDECOMP_TOOL_FEATURES
                CGObject_C* transport = WorldGame::ObjectPtr(WOWGUID{ player->GetTransportGUID() }, TYPE_OBJECT, __FILE__, __LINE__);
#else
                CGObject_C* transport = ClntObjMgrObjectPtr(WOWGUID{ player->GetTransportGUID() }, TYPE_OBJECT, __FILE__, __LINE__);
#endif

                if (transport) {
                    transportPos = transport->GetPosition();
                }
            }
        }
    }

    uint32_t now = OsGetAsyncTimeMs();
    static C3Vector s_lastTransportPos = transportPos;
    static uint32_t s_lastTime = now;

    if (now != s_lastTime) {
        C3Vector delta = transportPos - s_lastTransportPos;
        PosDelta* node = this->m_transportDeltas.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        node->m_delta = delta;
        node->m_time = now - s_lastTime;
    }

    s_lastTransportPos = transportPos;

    if (now - s_lastTime) {
        C3Vector delta = playerPos - C3Vector(this->m_positionX, this->m_positionY, this->m_positionZ);
        PosDelta* node = this->m_playerDeltas.NewNode(TSLIST_LINK_BEFORE, 0, 0);
        node->m_delta = delta;
        node->m_time = now - s_lastTime;
    }

    s_lastTime = now;

    C3Vector playerSum;
    total = 0;

    for (PosDelta* delta = this->m_playerDeltas.Head(); delta; delta = this->m_playerDeltas.Next(delta)) {
        total += delta->m_time;
        playerSum.x += delta->m_delta.x;
        playerSum.y += delta->m_delta.y;
        playerSum.z += delta->m_delta.z;
    }

    float playerScale = 1.0f / (static_cast<float>(total + 1) * 0.001f);
    this->m_playerVelocityX = playerSum.x * playerScale;
    this->m_playerVelocityY = playerSum.y * playerScale;
    this->m_playerVelocityZ = playerSum.z * playerScale;

    C3Vector transportSum;
    total = 0;

    for (PosDelta* delta = this->m_transportDeltas.Head(); delta; delta = this->m_transportDeltas.Next(delta)) {
        total += delta->m_time;
        transportSum.x += delta->m_delta.x;
        transportSum.y += delta->m_delta.y;
        transportSum.z += delta->m_delta.z;
    }

    float transportScale = 1.0f / (static_cast<float>(total + 1) * 0.001f);
    this->m_transportVelocityX = transportSum.x * transportScale;
    this->m_transportVelocityY = transportSum.y * transportScale;
    this->m_transportVelocityZ = transportSum.z * transportScale;

    if (fabs(playerVelocity.x) < 2.3841858e-07f && fabs(playerVelocity.y) < 2.3841858e-07f && fabs(playerVelocity.z) < 2.3841858e-07f && this->m_transportVelocityX * this->m_transportVelocityX + this->m_transportVelocityY * this->m_transportVelocityY + this->m_transportVelocityZ * this->m_transportVelocityZ <= 2.0f) {
        this->m_playerVelocityX = 0.0f;
        this->m_playerVelocityY = 0.0f;
        this->m_playerVelocityZ = 0.0f;
    }
}

// VERIFY: e5f3f9ba auto
// OFFSET: 0x00783B90
void Weather::FillInDefaultPrecipTexturePath(uint32_t type) {
    if (type == WEATHER_EFFECT_RAIN) {
        SStrCopy(this->m_precipTexture, "textures\\Weather\\RainDrop01.blp", STORM_MAX_STR);
    } else if (type == WEATHER_EFFECT_SNOW) {
        SStrCopy(this->m_precipTexture, "textures\\Weather\\SnowFlake01.blp", STORM_MAX_STR);
    }
}

// STATIC: 0x00CD852C
CVar* s_useShaders;

// VERIFY: 01bb4d2e auto
// OFFSET: 0x00784040
bool CVarHandler_weatherDensity(CVar* var, const char* oldValue, const char* value, void* arg) {
    switch (SStrToInt(value)) {
        case 0: {
            s_weatherDensity = 0.1f;
            break;
        }

        case 1: {
            s_weatherDensity = 0.33f;
            break;
        }

        case 2: {
            s_weatherDensity = 0.66f;
            break;
        }

        case 3: {
            s_weatherDensity = 1.0f;
            break;
        }

        default: {
            ConsoleWriteA("Value out of range (%d - %d)\n", DEFAULT_COLOR, 0, 3);
            return false;
        }
    }

    if (World::s_weather) {
        World::s_weather->m_densityChanged = 1;
    }

    return true;
}

// STATIC: 0x00ADF220
static float s_maxWindTilt = 45.0f;

// STATIC: 0x00ADF224
static float s_maxWindSpeed = 30.0f;

// STATIC: 0x00ADF228
static float s_rainWindLead = 1.75f; // (inferred name)

const char* const RainParticleBuffer::s_packetName = ".?AU?$Packet@UDrop@Rain@@$0BIAA@$02@@";

const char* const RainPatterParticleBuffer::s_packetName = ".?AU?$Packet@UPatter@Rain@@$0BIAA@$02@@";

// VERIFY: f932ffe5 manual
// OFFSET: 0x007840B0
void Rain::SetStormIntensity(float percent) {
    STORM_ASSERT(percent >= 0.0f && percent <= 1.0f);
    uint8_t useShaders = this->m_useWeatherShaders;
    this->m_intensity = percent;
    float rate = useShaders ? 35000.0f : 6500.0f;
    this->m_particlesPerFrame = s_weatherDensity * rate * percent;
    this->m_maxBuildTime = rate * 0.00016276042f;
    float mistRate = useShaders ? 38.0f : 18.0f;
    float excess = percent - 0.5f;
    float scale = excess >= 0.0f ? s_weatherDensity * (excess + excess) : s_weatherDensity * (0.0f + 0.0f);
    this->m_mists.m_spawnRate = mistRate * scale;
}

// VERIFY: 1e7d808e manual
// OFFSET: 0x00784140
void __stdcall Rain::GetMotionBlurMatrix(C33Matrix* matrix) {
    C3Vector wind(World::s_weather->m_playerVelocityX, World::s_weather->m_playerVelocityY, World::s_weather->m_playerVelocityZ);
    float lengthSq = wind.y * wind.y + wind.x * wind.x;
    float tilt = CMath::sqrt_(lengthSq) / s_maxWindSpeed;

    if (tilt < 0.0f) {
        tilt = 0.0f;
    } else if (tilt >= 1.0f) {
        tilt = 1.0f;
    }

    float angle = tilt * s_maxWindTilt;

    if (fabs(lengthSq) < 0.001f) {
        return;
    }

    float invLength = 1.0f / CMath::sqrt_(lengthSq);
    float dirY = wind.y * invLength;
    float dirZ = invLength * 0.0f * 0.0f;
    float dirX = wind.x * invLength;
    C3Vector axis(dirY - dirZ, dirZ - dirX, dirX * 0.0f - 0.0f * dirY);
    float axisSq = axis.SquaredMag();

    if (fabs(axisSq) < 0.001f) {
        return;
    }

    float invAxis = 1.0f / CMath::sqrt_(axisSq);
    axis.x *= invAxis;
    axis.y *= invAxis;
    axis.z *= invAxis;
    matrix->Rotate(angle * DEG_TO_RAD, axis, true);
}

// VERIFY: 1f283a72 manual
// OFFSET: 0x00784270
float Rain::GetWindTiltFactor() {
    if (fabs(World::s_weather->m_playerVelocityZ * World::s_weather->m_playerVelocityZ + World::s_weather->m_playerVelocityY * World::s_weather->m_playerVelocityY + World::s_weather->m_playerVelocityX * World::s_weather->m_playerVelocityX) >= 0.001f) {
        return 0.0f;
    }

    return 2.0f;
}

// VERIFY: 79ce2133 auto
// OFFSET: 0x007842D0
void __stdcall Rain::RealizePacket(Packet<RainParticleBuffer>* packet) {
    RainDropVertex* vertices = reinterpret_cast<RainDropVertex*>(g_theGxDevicePtr->BufLock(packet->m_vertexBufHandle));

    for (uint32_t i = 0; i < packet->m_currParticle; i++) {
        RainDropParticle& drop = packet->m_particlesBuffer.m_particles[i];

        for (uint32_t j = 0; j < 3; j++) {
            vertices->p = drop.m_position;
            vertices->n = drop.m_velocity;
            CImVector color;
            color.b = 0;
            color.g = 0;
            color.r = 0;
            color.a = static_cast<uint8_t>(j);

            if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
                CImVector swapped;
                swapped.b = 0;
                swapped.g = 0;
                swapped.r = 0;
                swapped.a = static_cast<uint8_t>(j);
                vertices->c = swapped;
            } else {
                vertices->c = color;
            }

            vertices->tc.x = drop.m_startTime;
            vertices->tc.y = drop.m_impactTime;
            vertices++;
        }
    }

    GxBufUnlock(packet->m_vertexBufHandle, 0);
}

// VERIFY: 7ae1056b manual
// OFFSET: 0x007843E0
void __stdcall Rain::RealizePacket(Packet<RainPatterParticleBuffer>* packet) {
    CGxVertexPCT* vertices = reinterpret_cast<CGxVertexPCT*>(g_theGxDevicePtr->BufLock(packet->m_vertexBufHandle));

    for (uint32_t i = 0; i < packet->m_currParticle; i++) {
        RainPatterParticle& patter = packet->m_particlesBuffer.m_particles[i];

        for (uint32_t j = 0; j < 3; j++) {
            vertices->p = patter.m_position;
            CImVector color;
            color.b = 0;
            color.g = 0;
            color.r = 0;
            color.a = static_cast<uint8_t>(j);

            if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
                CImVector swapped;
                swapped.b = 0;
                swapped.g = 0;
                swapped.r = 0;
                swapped.a = static_cast<uint8_t>(j);
                vertices->c = swapped;
            } else {
                vertices->c = color;
            }

            vertices->tc.x = patter.m_startTime;
            vertices->tc.y = patter.m_endTime;
            vertices++;
        }
    }

    GxBufUnlock(packet->m_vertexBufHandle, 0);
}

// VERIFY: ed8fe804 manual
// OFFSET: 0x00785140
void Rain::InitDrop(RainDropParticle* drop, float time) {
    C3Vector size(this->m_bbox.t.x - this->m_bbox.b.x, this->m_bbox.t.y - this->m_bbox.b.y, this->m_bbox.t.z - this->m_bbox.b.z);
    float randomY = CRandom::ufloat_(g_rndSeed);
    C3Vector offset((CRandom::ufloat_(g_rndSeed) - 0.5f) * size.x, (randomY - 0.5f) * size.y, size.z * 0.0f);
    float randomAngle = CRandom::ufloat_(g_rndSeed);
    float angle = (randomAngle - 0.5f) * (this->m_intensity * 0.20943952f + 0.052359879f) - 1.57f;
    float c = cos(angle);
    float s = sin(angle);
    float baseSpeed = this->m_intensity * 9.49f + 0.01f;
    float spread = (CRandom::ufloat_(g_rndSeed) - 0.5f) * this->m_intensity;
    float speed = spread + spread + baseSpeed;
    float fall = -28.0f - this->m_intensity * 4.0f;
    float randomFall = CRandom::ufloat_(g_rndSeed) * this->m_intensity;
    drop->m_velocity.x = s * speed;
    drop->m_velocity.y = speed * c;
    drop->m_velocity.z = randomFall * -2.0f + fall;
    float t = -(size.z * 0.5f / drop->m_velocity.z);
    drop->m_position.x = offset.x - drop->m_velocity.x * t;
    drop->m_position.y = offset.y - drop->m_velocity.y * t;
    drop->m_position.z = offset.z - t * drop->m_velocity.z;
    Weather* weather = World::s_weather;
    C3Vector axis(0.0f, 0.0f, 0.0f);
    CMath::sincos_(weather->m_facing - HALF_PI, &axis.y, &axis.x);
    float tilt = weather->m_speed * 0.055555556f;

    if (tilt < 0.0f) {
        tilt = 0.0f;
    } else if (tilt >= 1.0f) {
        tilt = 1.0f;
    }

    C44Matrix rotation = C44Matrix::Rotation(tilt * 1.134464f, axis, false);
    drop->m_position = rotation * drop->m_position;
    C3Vector wind(World::s_weather->m_playerVelocityX, World::s_weather->m_playerVelocityY, World::s_weather->m_playerVelocityZ);
    drop->m_position.x = wind.x * s_rainWindLead + drop->m_position.x;
    drop->m_position.y = wind.y * s_rainWindLead + drop->m_position.y;
    drop->m_position.z = s_rainWindLead * wind.z + drop->m_position.z;
    drop->m_position.x = drop->m_position.x + CWorldScene::s_activeWorldView.x;
    drop->m_position.y = drop->m_position.y + CWorldScene::s_activeWorldView.y;
    drop->m_position.z = drop->m_position.z + CWorldScene::s_activeWorldView.z;
    C3Vector end(drop->m_velocity.x * t + drop->m_position.x, drop->m_velocity.y * t + drop->m_position.y, drop->m_position.z + t * drop->m_velocity.z);

    if (World::s_weather->m_grid->GetHeight(&drop->m_position) < drop->m_position.z) {
        float scale = 2.0f;
        bool fast = World::s_weather->m_onTaxi || World::s_weather->m_transportVelocityZ * World::s_weather->m_transportVelocityZ + World::s_weather->m_transportVelocityY * World::s_weather->m_transportVelocityY + World::s_weather->m_transportVelocityX * World::s_weather->m_transportVelocityX > 2.0f;

        if (fast) {
            scale = 1.0f;
        }

        C3Vector farPoint(drop->m_velocity.x * t * scale + end.x, drop->m_velocity.y * t * scale + end.y, scale * (t * drop->m_velocity.z) + end.z);
        C3Vector hit(0.0f, 0.0f, 0.0f);

        if (fast || World::s_weather->m_grid->Raycast(&drop->m_position, &farPoint, &hit)) {
            if (fast) {
                hit = farPoint;
            }

            float invSpeed = 1.0f / CMath::sqrt_(drop->m_velocity.z * drop->m_velocity.z + drop->m_velocity.y * drop->m_velocity.y + drop->m_velocity.x * drop->m_velocity.x);
            float dx = drop->m_position.x - hit.x;
            float dy = drop->m_position.y - hit.y;
            float dz = drop->m_position.z - hit.z;
            float distance = CMath::sqrt_(dy * dy + dz * dz + dx * dx) * invSpeed;
            drop->m_position.x = hit.x - drop->m_velocity.x * distance;
            drop->m_position.y = hit.y - drop->m_velocity.y * distance;
            drop->m_position.z = hit.z - distance * drop->m_velocity.z;
            drop->m_startTime = time;
            float ex = drop->m_position.x - hit.x;
            float ey = drop->m_position.y - hit.y;
            float ez = drop->m_position.z - hit.z;
            drop->m_impactTime = invSpeed * CMath::sqrt_(ez * ez + ex * ex + ey * ey) + time;
            return;
        }
    }

    drop->m_startTime = 0.0f;
    drop->m_impactTime = 0.0f;
}

// VERIFY: 46e19b2b manual
// OFFSET: 0x00785640
void Rain::UpdatePacket(Packet<RainParticleBuffer>* packet, Packet<RainPatterParticleBuffer>* patter, float count) {
    float tickSec = FrameTime::s_tickTimeSec;
    float available = static_cast<float>(6144 - packet->m_currParticle);

    if (count <= available) {
        available = count;
    }

    int32_t spawn = CMath::fint_(available - 0.5f);

    for (int32_t i = 0; i < spawn; i++) {
        RainDropParticle* drop = &packet->m_particlesBuffer.m_particles[packet->m_currParticle];
        this->InitDrop(drop, CRandom::ufloat_(g_rndSeed) * tickSec + packet->m_packetBuildTime);
        float life = (-2.0f / drop->m_velocity.z + drop->m_impactTime) * 1024.0f;
        uint32_t endTick = CMath::fint_(life - 0.5f) + packet->m_packetStartTick;

        if (endTick > packet->m_packetEndTick) {
            packet->m_packetEndTick = endTick;
        }

        if (drop->m_impactTime != drop->m_startTime && !World::s_weather->m_onTaxi && World::s_weather->m_transportVelocityZ * World::s_weather->m_transportVelocityZ + World::s_weather->m_transportVelocityY * World::s_weather->m_transportVelocityY + World::s_weather->m_transportVelocityX * World::s_weather->m_transportVelocityX <= 2.0f) {
            RainPatterParticle* splash = &patter->m_particlesBuffer.m_particles[patter->m_currParticle++];
            float dt = drop->m_impactTime - drop->m_startTime;
            splash->m_position.x = drop->m_velocity.x * dt + drop->m_position.x;
            splash->m_position.y = drop->m_velocity.y * dt + drop->m_position.y;
            splash->m_position.z = dt * drop->m_velocity.z + drop->m_position.z;
            splash->m_startTime = drop->m_impactTime;
            splash->m_endTime = drop->m_impactTime + 0.25f;
            uint32_t splashEnd = CMath::fint_(splash->m_endTime * 1024.0f - 0.5f) + patter->m_packetStartTick;

            if (splashEnd > patter->m_packetEndTick) {
                patter->m_packetEndTick = splashEnd;
            }
        }

        packet->m_currParticle++;
    }

    packet->m_packetBuildTime = packet->m_packetBuildTime + tickSec;
}

// VERIFY: 253ec7c3 manual
// OFFSET: 0x00786A90
int32_t Rain::CountActivePackets() {
    int32_t packets = 0;

    for (Packet<RainParticleBuffer>* packet = this->m_rainDropPacketList.m_activePackets.Head(); packet; packet = this->m_rainDropPacketList.m_activePackets.Next(packet)) {
        if (static_cast<uint32_t>(CWorld::s_elapsedTicks) < packet->m_packetEndTick) {
            packets++;
        }
    }

    int32_t mists = 0;

    for (uint32_t i = 0; i < this->m_mists.m_mists.Count(); i++) {
        Mists::Mist& mist = this->m_mists.m_mists.m_data[i];

        if (mist.m_startTick && static_cast<uint32_t>(CWorld::s_elapsedTicks) > mist.m_startTick && static_cast<uint32_t>(CWorld::s_elapsedTicks) <= mist.m_endTick) {
            mists++;
        }
    }

    return mists + packets;
}

// VERIFY: 35de1ab3 manual
// OFFSET: 0x00787CE0
void Rain::UpdatePackets() {
    if (this->m_fadeOut && this->m_rainDropPacketPtr) {
        this->m_rainDropPacketList.m_activePacketsCount--;
        this->m_rainDropPacketList.m_freePacketsCount++;
        this->m_rainDropPacketList.m_freePackets.LinkToTail(this->m_rainDropPacketPtr);
        this->m_rainDropPacketPtr = nullptr;
    }

    uint32_t now = CWorld::s_elapsedTicks;
    Packet<RainParticleBuffer>* packet = this->m_rainDropPacketList.m_activePackets.Head();

    while (packet) {
        Packet<RainParticleBuffer>* next = this->m_rainDropPacketList.m_activePackets.Next(packet);

        if (now > packet->m_packetEndTick) {
            this->m_rainDropPacketList.m_activePacketsCount--;
            this->m_rainDropPacketList.m_freePacketsCount++;
            this->m_rainDropPacketList.m_freePackets.LinkToTail(packet);
        } else if (this->m_fadeOut && World::s_weather->m_fogIntensity <= 0.25f && now <= packet->m_packetStartTick) {
            this->m_rainDropPacketList.m_activePacketsCount--;
            this->m_rainDropPacketList.m_freePacketsCount++;
            this->m_rainDropPacketList.m_freePackets.LinkToTail(packet);
        } else if ((packet->m_packetEndTick - packet->m_packetStartTick) * 0.0009765625f >= 60.0f) {
            DebugLog("Rain packet lifetime was too long.  curTime: %g, baseTime: %g, lastTime: %g, buildTime: %g\n", now * 0.0009765625, packet->m_packetStartTick * 0.0009765625, packet->m_packetEndTick * 0.0009765625, packet->m_packetBuildTime);
            this->m_rainDropPacketList.m_activePacketsCount--;
            this->m_rainDropPacketList.m_freePacketsCount++;
            this->m_rainDropPacketList.m_freePackets.LinkToTail(packet);
        } else if (!packet->m_vertexBufHandle->m_hasData || !packet->m_vertexBufHandle->m_valid) {
            Rain::RealizePacket(packet);
        }

        packet = next;
    }

    Packet<RainPatterParticleBuffer>* patter = this->m_rainPatterPacketList.m_activePackets.Head();

    while (patter) {
        Packet<RainPatterParticleBuffer>* next = this->m_rainPatterPacketList.m_activePackets.Next(patter);

        if (now > patter->m_packetEndTick) {
            this->m_rainPatterPacketList.m_activePacketsCount--;
            this->m_rainPatterPacketList.m_freePacketsCount++;
            this->m_rainPatterPacketList.m_freePackets.LinkToTail(patter);
        } else if (!patter->m_vertexBufHandle->m_hasData || !patter->m_vertexBufHandle->m_valid) {
            Rain::RealizePacket(patter);
        }

        patter = next;
    }

    if (this->m_fadeOut) {
        return;
    }

    float tick = 0.016667f;

    if (FrameTime::s_tickTimeSec < 0.016667f) {
        tick = FrameTime::s_tickTimeSec;
    }

    float count = tick * this->m_particlesPerFrame;

    if (count <= 1.0f) {
        return;
    }

    if (!this->m_rainDropPacketPtr) {
        this->m_rainDropPacketPtr = this->m_rainDropPacketList.Alloc();
        float buildTicks = 6144.0f / this->m_particlesPerFrame * 1024.0f;
        this->m_rainDropPacketPtr->m_packetStartTick = now + CMath::fint_(buildTicks - 0.5f);
        this->m_rainPatterPacketPtr = this->m_rainPatterPacketList.Alloc();
        this->m_rainPatterPacketPtr->m_packetStartTick = this->m_rainDropPacketPtr->m_packetStartTick;
    }

    this->UpdatePacket(this->m_rainDropPacketPtr, this->m_rainPatterPacketPtr, count);
    Packet<RainParticleBuffer>* current = this->m_rainDropPacketPtr;

    if (current->m_currParticle >= 6144 || this->m_maxBuildTime <= current->m_packetBuildTime || now > current->m_packetStartTick) {
        Rain::RealizePacket(this->m_rainDropPacketPtr);
        Packet<RainPatterParticleBuffer>* splash = this->m_rainPatterPacketPtr;
        this->m_rainDropPacketPtr = nullptr;
        Rain::RealizePacket(splash);
        this->m_rainPatterPacketPtr = nullptr;
    }
}

// VERIFY: e7a71254 manual
// OFFSET: 0x007891B0
void Rain::RenderPatterPacketsSW() {
    if (!this->m_rainPatterPacketList.m_activePackets.Head()) {
        return;
    }

    CGxTex* texture = TextureGetGxTex(this->m_rainDropSplashTex, 0, nullptr);

    if (!texture) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Mod2x);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_ColorOp0, GxTexOp_Mod);
    GxRsSet(GxRs_AlphaOp0, GxTexOp_Mod);
    GxRsSet(GxRs_MatDiffuse, *reinterpret_cast<int32_t*>(&World::s_weather->m_color));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 1);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_FogStart, 70.0f);
    GxRsSet(GxRs_FogEnd, 75.0f);
    GxRsSet(GxRs_FogColor, static_cast<int32_t>(0x80808080));
    GxRsSet(GxRs_Texture0, texture);
    C44Matrix view;
    GxXformView(view);
    C3Vector right(view.a0 * 0.083333336f, view.b0 * 0.083333336f, view.c0 * 0.083333336f);
    C3Vector up(view.a1 * 0.16666667f, view.b1 * 0.16666667f, view.c1 * 0.16666667f);
    C3Vector left(-right.x, -right.y, -right.z);
    C3Vector camera = *World::GetCamPos();
    uint32_t now = CWorld::s_elapsedTicks;

    for (Packet<RainPatterParticleBuffer>* packet = this->m_rainPatterPacketList.m_activePackets.Head(); packet; packet = this->m_rainPatterPacketList.m_activePackets.Next(packet)) {
        if (packet->m_packetStartTick >= now) {
            continue;
        }

        float age = (now - packet->m_packetStartTick) * 0.0009765625f;
        CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPT), 3 * packet->m_currParticle);
        CGxVertexPT* vertices = reinterpret_cast<CGxVertexPT*>(g_theGxDevicePtr->BufLock(vertexBuf));
        uint32_t vertexCount = 0;

        for (uint32_t i = 0; i < packet->m_currParticle; i++) {
            const RainPatterParticle& particle = packet->m_particlesBuffer.m_particles[i];

            if (particle.m_startTime > age || particle.m_endTime < age) {
                continue;
            }

            C3Vector center = particle.m_position - camera;
            float scale = 1.0f / CMath::sqrt_(center.x * center.x + center.z * center.z + center.y * center.y);
            C3Vector toCamera(-(center.x * scale), -(center.y * scale), -(center.z * scale));
            float facing = toCamera.x * 0.0f + toCamera.y * 0.0f + toCamera.z;

            if (facing <= 0.0f) {
                facing = 0.0f;
            }

            center.x = center.x - up.x * (0.5f * facing);
            center.y = center.y - up.y * (0.5f * facing);
            center.z = center.z - up.z * (0.5f * facing) + facing * 0.083333336f;
            float u = static_cast<float>(floor((age - particle.m_startTime) * 4.0f * 3.99f)) * 0.25f;
            float v = static_cast<float>(floor((1.0f - facing) * 3.99f)) * 0.25f;
            vertices[0].p = left + center;
            vertices[0].tc.x = u;
            vertices[0].tc.y = v + 0.25f;
            vertices[1].p = center + up;
            vertices[1].tc.x = u + 0.125f;
            vertices[1].tc.y = v + 0.04296875f;
            vertices[2].p = center + right;
            vertices[2].tc.x = u + 0.25f;
            vertices[2].tc.y = v + 0.25f;
            vertices += 3;
            vertexCount += 3;
        }

        g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
        vertexBuf->m_hasData = 1;

        if (vertexCount) {
            GxPrimVertexPtr(vertexBuf, GxVBF_PT);
            CGxBatch batch;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = vertexCount;
            batch.m_minIndex = 0;
            batch.m_maxIndex = 0;
            g_theGxDevicePtr->Draw(&batch, 0);
        }
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: fc199a69 manual
// OFFSET: 0x007898A0
void Rain::RenderDropPacketsSW() {
    if (!this->m_rainDropPacketList.m_activePackets.Head()) {
        return;
    }

    CGxTex* texture = TextureGetGxTex(this->m_rainDropTex, 0, nullptr);

    if (!texture) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Mod2x);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_ColorOp0, GxTexOp_Mod);
    GxRsSet(GxRs_AlphaOp0, GxTexOp_Mod);
    GxRsSet(GxRs_MatDiffuse, *reinterpret_cast<int32_t*>(&World::s_weather->m_color));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 1);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_FogStart, 70.0f);
    GxRsSet(GxRs_FogEnd, 75.0f);
    GxRsSet(GxRs_FogColor, static_cast<int32_t>(0x80808080));
    GxRsSet(GxRs_Texture0, texture);
    C3Vector camera = *World::GetCamPos();
    uint32_t now = CWorld::s_elapsedTicks;
    C33Matrix blur(1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    Rain::GetMotionBlurMatrix(&blur);
    float tilt = Rain::GetWindTiltFactor();

    for (Packet<RainParticleBuffer>* packet = this->m_rainDropPacketList.m_activePackets.Head(); packet; packet = this->m_rainDropPacketList.m_activePackets.Next(packet)) {
        if (packet->m_packetStartTick >= now) {
            continue;
        }

        float age = (now - packet->m_packetStartTick) * 0.0009765625f;
        CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPT), 3 * packet->m_currParticle);
        CGxVertexPT* vertices = reinterpret_cast<CGxVertexPT*>(g_theGxDevicePtr->BufLock(vertexBuf));
        uint32_t vertexCount = 0;

        for (uint32_t i = 0; i < packet->m_currParticle; i++) {
            const RainDropParticle& particle = packet->m_particlesBuffer.m_particles[i];
            C2Vector tex0(0.0f, 1.0f);
            C2Vector tex1(1.0f, 1.0f);
            C2Vector tex2(0.5f, 0.0f);
            C3Vector offset = particle.m_position - camera;
            float tailTime = particle.m_impactTime - tilt / particle.m_velocity.z;

            if (age < particle.m_startTime || tailTime < age) {
                continue;
            }

            float headTime = (age >= particle.m_impactTime ? particle.m_impactTime : age) - particle.m_startTime;
            float trailTime = (tailTime <= age ? tailTime : age) - particle.m_startTime;
            C3Vector head = offset + particle.m_velocity * headTime;
            C3Vector tail = offset + particle.m_velocity * trailTime;
            C3Vector toCamera(-head.x, -head.y, -head.z);
            float scale = 1.0f / CMath::sqrt_(toCamera.z * toCamera.z + toCamera.y * toCamera.y + toCamera.x * toCamera.x);
            toCamera.x *= scale;
            toCamera.y *= scale;
            toCamera.z *= scale;
            C3Vector direction(-particle.m_velocity.x, -particle.m_velocity.y, -particle.m_velocity.z);
            scale = 1.0f / CMath::sqrt_(direction.z * direction.z + direction.y * direction.y + direction.x * direction.x);
            direction.x *= scale;
            direction.y *= scale;
            direction.z *= scale;
            C3Vector side(direction.z * toCamera.y - direction.y * toCamera.z, toCamera.z * direction.x - direction.z * toCamera.x, toCamera.x * direction.y - toCamera.y * direction.x);
            scale = 1.0f / CMath::sqrt_(side.z * side.z + side.y * side.y + side.x * side.x);
            side.x *= scale;
            side.y *= scale;
            side.z *= scale;
            vertices[0].p = side * -0.05f + head;
            vertices[0].tc = tex0;
            vertices[1].p = head + side * 0.05f;
            vertices[1].tc = tex1;
            C3Vector streak = direction * 2.0f;
            vertices[2].p.x = blur.a0 * streak.x + blur.a1 * streak.y + blur.a2 * streak.z + tail.x;
            vertices[2].p.y = blur.b0 * streak.x + blur.b1 * streak.y + blur.b2 * streak.z + tail.y;
            vertices[2].p.z = blur.c0 * streak.x + blur.c1 * streak.y + blur.c2 * streak.z + tail.z;
            vertices[2].tc = tex2;
            vertices += 3;
            vertexCount += 3;
        }

        g_theGxDevicePtr->BufUnlock(vertexBuf, 0);
        vertexBuf->m_hasData = 1;

        if (vertexCount) {
            GxPrimVertexPtr(vertexBuf, GxVBF_PT);
            CGxBatch batch;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = vertexCount;
            batch.m_minIndex = 0;
            batch.m_maxIndex = 0;
            GxDraw(&batch, 0);
        }
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: b4ae734d manual
// OFFSET: 0x0078A030
void Rain::RenderPatterPackets() {
    if (!this->m_rainPatterPacketList.m_activePackets.Head()) {
        return;
    }

    CGxTex* texture = TextureGetGxTex(this->m_rainDropSplashTex, 0, nullptr);

    if (!texture) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Mod2x);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 1);
    GxRsSet(GxRs_Culling, 0);
    float fog[4] = { CShaderEffect::s_fogMul * -0.2f, 15.0f, 1.0f, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 0, fog, 1);
    C4Vector color(World::s_weather->m_color);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 7, reinterpret_cast<const float*>(&color), 1);
    GxRsSet(GxRs_FogColor, static_cast<int32_t>(0x80808080));
    GxRsSet(GxRs_Texture0, texture);
    GxRsSet(GxRs_VertexShader, this->m_shaderPatter);
    C44Matrix view;
    GxXformView(view);
    C44Matrix projection;
    GxXformProjNative(projection);

    float camera[4] = { CWorldScene::s_activeWorldView.x, CWorldScene::s_activeWorldView.y, CWorldScene::s_activeWorldView.z, 1.0f };
    C44Matrix viewProj = (view * projection).Transpose();
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 1, camera, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 2, reinterpret_cast<const float*>(&viewProj), 4);
    float rightX = view.a0 * 0.083333336f;
    float rightY = view.b0 * 0.083333336f;
    float rightZ = 0.083333336f * view.c0;
    float right[4] = { rightX, rightY, rightZ, 0.0f };
    float up[4] = { view.a1 * 0.16666667f, view.b1 * 0.16666667f, 0.16666667f * view.c1, 0.0f };
    float left[4] = { -rightX, -rightY, -rightZ, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 8, left, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 9, up, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 10, right, 1);
    float texV[4] = { 0.0f, 0.25f, 0.0f, 0.0f };
    float anim[4] = { 0.125f, 0.04296875f, 0.0f, 0.0f };
    float texScale[4] = { 0.25f, 0.25f, 0.0f, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 11, texV, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 12, anim, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 13, texScale, 1);
    uint32_t now = CWorld::s_elapsedTicks;

    for (Packet<RainPatterParticleBuffer>* packet = this->m_rainPatterPacketList.m_activePackets.Head(); packet; packet = this->m_rainPatterPacketList.m_activePackets.Next(packet)) {
        if (packet->m_packetStartTick >= now) {
            continue;
        }

        float age[4] = { (now - packet->m_packetStartTick) * 0.0009765625f, 0.0f, 0.0f, 0.0f };
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 6, age, 1);
        GxPrimVertexPtr(packet->m_vertexBufHandle, GxVBF_PCT);
        CGxBatch batch;
        batch.m_primType = GxPrim_Triangles;
        batch.m_start = 0;
        batch.m_count = 3 * packet->m_currParticle;
        batch.m_minIndex = 0;
        batch.m_maxIndex = 0;
        g_theGxDevicePtr->Draw(&batch, 0);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 81f86833 manual
// OFFSET: 0x0078A640
void Rain::RenderDropPackets() {
    if (!this->m_rainDropPacketList.m_activePackets.Head()) {
        return;
    }

    CGxTex* texture = TextureGetGxTex(this->m_rainDropTex, 0, nullptr);

    if (!texture) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Mod2x);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 1);
    GxRsSet(GxRs_Culling, 0);
    float fog[4] = { CShaderEffect::s_fogMul * -0.2f, 15.0f, 1.0f, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 0, fog, 1);
    C4Vector color(World::s_weather->m_color);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 7, reinterpret_cast<const float*>(&color), 1);
    GxRsSet(GxRs_FogColor, static_cast<int32_t>(0x80808080));
    GxRsSet(GxRs_Texture0, texture);
    GxRsSet(GxRs_VertexShader, this->m_shaderRain);
    C44Matrix view;
    GxXformView(view);
    C44Matrix projection;
    GxXformProjNative(projection);

    float camera[4] = { CWorldScene::s_activeWorldView.x, CWorldScene::s_activeWorldView.y, CWorldScene::s_activeWorldView.z, 1.0f };
    C44Matrix viewProj = (view * projection).Transpose();
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 1, camera, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 2, reinterpret_cast<const float*>(&viewProj), 4);
    C33Matrix blur(1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    Rain::GetMotionBlurMatrix(&blur);
    float row0[4] = { blur.a0, blur.b0, blur.c0, 0.0f };
    float row1[4] = { blur.a1, blur.b1, blur.c1, 0.0f };
    float row2[4] = { blur.a2, blur.b2, blur.c2, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 8, row0, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 9, row1, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 10, row2, 1);
    float tilt[4] = { Rain::GetWindTiltFactor(), 0.0f, 0.0f, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 11, tilt, 1);
    float texV[4] = { 0.0f, 1.0f, 0.0f, 0.0f };
    float texU[4] = { 1.0f, 1.0f, 0.0f, 0.0f };
    float half[4] = { 0.5f, 0.0f, 0.0f, 0.0f };
    float widthLeft[4] = { -0.05f, -0.05f, -0.05f, 0.0f };
    float widthRight[4] = { 0.05f, 0.05f, 0.05f, 0.0f };
    float zero0[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float zero1[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float zero2[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    float length[4] = { 2.0f, 2.0f, 2.0f, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 12, texV, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 13, texU, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 14, half, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 15, widthLeft, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 16, widthRight, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 17, zero0, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 18, zero1, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 19, zero2, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 20, length, 1);
    uint32_t now = CWorld::s_elapsedTicks;

    for (Packet<RainParticleBuffer>* packet = this->m_rainDropPacketList.m_activePackets.Head(); packet; packet = this->m_rainDropPacketList.m_activePackets.Next(packet)) {
        if (packet->m_packetStartTick >= now) {
            continue;
        }

        float age[4] = { (now - packet->m_packetStartTick) * 0.0009765625f, 0.0f, 0.0f, 0.0f };
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 6, age, 1);
        GxPrimVertexPtr(packet->m_vertexBufHandle, GxVBF_PNCT);
        CGxBatch batch;
        batch.m_primType = GxPrim_Triangles;
        batch.m_start = 0;
        batch.m_count = 3 * packet->m_currParticle;
        batch.m_minIndex = 0;
        batch.m_maxIndex = 0;
        g_theGxDevicePtr->Draw(&batch, 0);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 4b415121 auto
// OFFSET: 0x0078AE20
void Rain::Render() {
    this->UpdatePackets();

    if (CWorldScene::s_worldPortalView.m_maxViewDepth < 0.0f) {
        return;
    }

    if (this->m_useWeatherShaders) {
        this->RenderDropPackets();
        this->RenderPatterPackets();
    } else {
        this->RenderDropPacketsSW();
        this->RenderPatterPacketsSW();
    }

    this->m_mists.Render();
}

// VERIFY: 42550704 manual
// OFFSET: 0x00789110
Rain::~Rain() {
    HandleClose(reinterpret_cast<HOBJECT>(this->m_rainDropTex));
    HandleClose(reinterpret_cast<HOBJECT>(this->m_rainDropSplashTex));

    if (this->m_shaderRain) {
        g_theGxDevicePtr->ShaderDestroy(this->m_shaderRain);
    }

    if (this->m_shaderPatter) {
        g_theGxDevicePtr->ShaderDestroy(this->m_shaderPatter);
    }
}

// VERIFY: 7c030b6b manual
// OFFSET: 0x0078CA90
Rain::Rain(float width, float height) : m_bbox(C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, 0.0f, 0.0f)), m_mists(12.0f, C3Vector(44.0f, 44.0f, 25.0f), "textures\\Weather\\SnowMist01.blp", -1.57f, 0.34906587f, 5.0f, 1.2f, 128) {
    this->m_useWeatherShaders = 1;
    this->m_fadeOut = 0;
    this->m_rainDropPacketList.m_activePacketsCount = 0;
    this->m_rainDropPacketList.m_freePacketsCount = 0;
    this->m_rainPatterPacketList.m_activePacketsCount = 0;
    this->m_rainPatterPacketList.m_freePacketsCount = 0;
    this->m_rainDropPacketPtr = nullptr;
    this->m_rainPatterPacketPtr = nullptr;
    this->m_rainDropTex = nullptr;
    this->m_shaderRain = nullptr;
    this->m_rainDropSplashTex = nullptr;
    this->m_shaderPatter = nullptr;
    this->SetStormIntensity(0.0f);
    float halfWidth = width * 0.5f;
    float halfHeight = 0.5f * height;
    this->m_bbox.b.x = -halfWidth;
    this->m_bbox.b.y = -halfWidth;
    this->m_bbox.b.z = -halfHeight;
    this->m_bbox.t.x = halfWidth;
    this->m_bbox.t.y = halfWidth;
    this->m_bbox.t.z = halfHeight;
    g_theGxDevicePtr->ShaderCreate(&this->m_shaderRain, GxSh_Vertex, "Shaders\\Vertex", "rain", 1);
    CStatus status;
    this->m_rainDropTex = TextureCreate(World::s_weather->m_precipTexture, CGxTexFlags(GxTex_LinearMipLinear, 0, 0, 0, 0, 0, 1, 0, 0, 0), &status, 1);
    g_theGxDevicePtr->ShaderCreate(&this->m_shaderPatter, GxSh_Vertex, "Shaders\\Vertex", "patter", 1);
    this->m_rainDropSplashTex = TextureCreate("textures\\Weather\\RainDropSplash01.blp", CGxTexFlags(GxTex_LinearMipLinear, 0, 0, 0, 0, 0, 1, 0, 0, 0), &status, 1);

    if (!this->m_shaderRain || !this->m_shaderRain->Valid() || !this->m_shaderPatter || !this->m_shaderPatter->Valid()) {
        this->m_useWeatherShaders = 0;
    }

    if (!s_useShaders->m_intValue) {
        this->m_useWeatherShaders = 0;
    }
}

// VERIFY: 68a2d07d manual
// OFFSET: 0x007850C0
RainParticleBuffer::RainParticleBuffer()
    : m_particleCount(6144) {
}

// INLINED
RainPatterParticleBuffer::RainPatterParticleBuffer() {
    this->m_particleCount = 6144;

    for (uint32_t i = 0; i < 6144; i++) {
        this->m_particles[i].m_position.x = 0.0f;
        this->m_particles[i].m_position.y = 0.0f;
        this->m_particles[i].m_position.z = 0.0f;
        this->m_particles[i].unused_000C = 0.0f;
    }
}

const char* const SnowFlakeParticleBuffer::s_packetName = ".?AU?$Packet@UFlake@Snow@@$0BIAA@$00@@";

// VERIFY: da6ee014 manual
// OFFSET: 0x00784010
C3Vector* Weather::GetPosition(C3Vector* position) {
    position->x = this->m_positionX;
    position->y = this->m_positionY;
    position->z = this->m_positionZ;
    return position;
}

// VERIFY: 735159a8 manual
// OFFSET: 0x00785100
SnowFlakeParticleBuffer::SnowFlakeParticleBuffer()
    : m_particleCount(6144) {
}

// VERIFY: d04403c6 manual
// OFFSET: 0x00785880
void Snow::InitFlake(SnowFlakeParticle* flake, float time, const C3Vector* origin, const C3Vector* wind) {
    C3Vector size(this->m_bbox.t.x - this->m_bbox.b.x, this->m_bbox.t.y - this->m_bbox.b.y, this->m_bbox.t.z - this->m_bbox.b.z);
    float randomY = CRandom::ufloat_(g_rndSeed);
    float randomX = CRandom::ufloat_(g_rndSeed);
    C3Vector offset((randomX - 0.5f) * size.x, (randomY - 0.5f) * size.y, size.z * 0.0f);
    float randomAngle = CRandom::ufloat_(g_rndSeed);
    float angle = (TWO_PI - this->m_intensity * 5.9341197f) * (randomAngle - 0.5f) - 1.57f;
    float c = cos(angle);
    float s = sin(angle);
    float baseSpeed = this->m_intensity * 5.985f + 0.015f;
    float speed = (CRandom::ufloat_(g_rndSeed) - 0.5f) * this->m_intensity + baseSpeed;
    float fall = -2.0f - this->m_intensity * 3.5f;
    float randomFall = CRandom::ufloat_(g_rndSeed) * this->m_intensity;
    flake->m_velocity.x = s * speed;
    flake->m_velocity.y = speed * c;
    flake->m_velocity.z = randomFall * -1.0f + fall;
    float t = -(size.z * 0.5f / flake->m_velocity.z);
    flake->m_position.x = offset.x - flake->m_velocity.x * t;
    flake->m_position.y = offset.y - flake->m_velocity.y * t;
    flake->m_position.z = offset.z - t * flake->m_velocity.z;
    Weather* weather = World::s_weather;
    C3Vector axis(0.0f, 0.0f, 0.0f);
    CMath::sincos_(weather->m_facing - HALF_PI, &axis.y, &axis.x);
    float tilt = weather->m_speed * 0.055555556f;

    if (tilt < 0.0f) {
        tilt = 0.0f;
    } else if (tilt >= 1.0f) {
        tilt = 1.0f;
    }

    C44Matrix rotation = C44Matrix::Rotation(tilt * 1.134464f, axis, false);
    flake->m_position = rotation * flake->m_position;
    flake->m_position.x = wind->x * 1.75f + flake->m_position.x;
    flake->m_position.y = wind->y * 1.75f + flake->m_position.y;
    flake->m_position.z = 1.75f * wind->z + flake->m_position.z;
    flake->m_position.x = flake->m_position.x + origin->x;
    flake->m_position.y = flake->m_position.y + origin->y;
    flake->m_position.z = flake->m_position.z + origin->z;
    C3Vector end(flake->m_velocity.x * t + flake->m_position.x, flake->m_velocity.y * t + flake->m_position.y, flake->m_position.z + t * flake->m_velocity.z);

    if (World::s_weather->m_grid->GetHeight(&flake->m_position) < flake->m_position.z) {
        float scale = 2.0f;
        bool fast = World::s_weather->m_onTaxi || World::s_weather->m_transportVelocityZ * World::s_weather->m_transportVelocityZ + World::s_weather->m_transportVelocityY * World::s_weather->m_transportVelocityY + World::s_weather->m_transportVelocityX * World::s_weather->m_transportVelocityX > 2.0f;

        if (fast) {
            scale = 1.0f;
        }

        C3Vector farPoint(flake->m_velocity.x * t * scale + end.x, flake->m_velocity.y * t * scale + end.y, scale * (t * flake->m_velocity.z) + end.z);
        C3Vector hit(0.0f, 0.0f, 0.0f);

        if (fast || World::s_weather->m_grid->Raycast(&flake->m_position, &farPoint, &hit)) {
            if (fast) {
                hit = farPoint;
            }

            float invSpeed = 1.0f / CMath::sqrt_(flake->m_velocity.z * flake->m_velocity.z + flake->m_velocity.y * flake->m_velocity.y + flake->m_velocity.x * flake->m_velocity.x);
            float dx = flake->m_position.x - hit.x;
            float dy = flake->m_position.y - hit.y;
            float dz = flake->m_position.z - hit.z;
            float distance = CMath::sqrt_(dx * dx + dy * dy + dz * dz) * invSpeed;
            flake->m_position.x = hit.x - flake->m_velocity.x * distance;
            flake->m_position.y = hit.y - flake->m_velocity.y * distance;
            flake->m_position.z = hit.z - distance * flake->m_velocity.z;
            flake->m_startTime = time;
            float ex = flake->m_position.x - hit.x;
            float ey = flake->m_position.y - hit.y;
            float ez = flake->m_position.z - hit.z;
            flake->m_endTime = invSpeed * CMath::sqrt_(ey * ey + ez * ez + ex * ex) + time;
            return;
        }
    }

    flake->m_startTime = 0.0f;
    flake->m_endTime = -0.25f;
}

// VERIFY: 5d175e0a manual
// OFFSET: 0x00785D60
void Snow::UpdatePacket(Packet<SnowFlakeParticleBuffer>* packet, float count, const C3Vector* origin, const C3Vector* wind) {
    float tickSec = FrameTime::s_tickTimeSec;
    float available = static_cast<float>(6144 - packet->m_currParticle);

    if (count <= available) {
        available = count;
    }

    int32_t spawn = CMath::fint_(available - 0.5f);

    for (int32_t i = 0; i < spawn; i++) {
        SnowFlakeParticle* flake = &packet->m_particlesBuffer.m_particles[packet->m_currParticle];
        this->InitFlake(flake, CRandom::ufloat_(g_rndSeed) * tickSec + packet->m_packetBuildTime, origin, wind);
        float end = 0.0f;

        if (flake->m_endTime > 0.0f) {
            end = flake->m_endTime;
        }

        float life = (end + 0.25f) * 1024.0f;
        uint32_t endTick = CMath::fint_(life - 0.5f) + packet->m_packetStartTick;

        if (endTick > packet->m_packetEndTick) {
            packet->m_packetEndTick = endTick;
        }

        packet->m_currParticle++;
    }

    packet->m_packetBuildTime = packet->m_packetBuildTime + tickSec;
}

// VERIFY: 2ea6bffd manual
// OFFSET: 0x00786B10
int32_t Snow::CountActivePackets() {
    int32_t packets = 0;

    for (Packet<SnowFlakeParticleBuffer>* packet = this->m_snowFlakePacketList.m_activePackets.Head(); packet; packet = this->m_snowFlakePacketList.m_activePackets.Next(packet)) {
        if (static_cast<uint32_t>(CWorld::s_elapsedTicks) < packet->m_packetEndTick) {
            packets++;
        }
    }

    int32_t mists = 0;

    for (uint32_t i = 0; i < this->m_mists.m_mists.Count(); i++) {
        Mists::Mist& mist = this->m_mists.m_mists.m_data[i];

        if (mist.m_startTick && static_cast<uint32_t>(CWorld::s_elapsedTicks) > mist.m_startTick && static_cast<uint32_t>(CWorld::s_elapsedTicks) <= mist.m_endTick) {
            mists++;
        }
    }

    return mists + packets;
}

// VERIFY: 7169f077 manual
// OFFSET: 0x00788090
void Snow::UpdatePackets() {
    if (this->m_fadeOut && this->m_snowFlakePacketPtr) {
        this->m_snowFlakePacketList.m_activePacketsCount--;
        this->m_snowFlakePacketList.m_freePacketsCount++;
        this->m_snowFlakePacketList.m_freePackets.LinkToTail(this->m_snowFlakePacketPtr);
        this->m_snowFlakePacketPtr = nullptr;
    }

    uint32_t now = CWorld::s_elapsedTicks;
    Packet<SnowFlakeParticleBuffer>* packet = this->m_snowFlakePacketList.m_activePackets.Head();

    while (packet) {
        Packet<SnowFlakeParticleBuffer>* next = this->m_snowFlakePacketList.m_activePackets.Next(packet);

        if (now > packet->m_packetEndTick) {
            this->m_snowFlakePacketList.m_activePacketsCount--;
            this->m_snowFlakePacketList.m_freePacketsCount++;
            this->m_snowFlakePacketList.m_freePackets.LinkToTail(packet);
            packet = next;
            continue;
        }

        bool expired = this->m_fadeOut && World::s_weather->m_fogIntensity <= 0.25f && now <= packet->m_packetStartTick;

        if (!expired) {
            C3Vector* camera = World::GetCamPos();
            float dz = packet->m_origin.z - camera->z;
            float dy = packet->m_origin.y - camera->y;
            float dx = packet->m_origin.x - camera->x;
            expired = CMath::sqrt_(dx * dx + dy * dy + dz * dz) > 200.0f;
        }

        if (expired) {
            this->m_snowFlakePacketList.m_activePacketsCount--;
            this->m_snowFlakePacketList.m_freePacketsCount++;
            this->m_snowFlakePacketList.m_freePackets.LinkToTail(packet);
        } else if ((packet->m_packetEndTick - packet->m_packetStartTick) * 0.0009765625f >= 60.0f) {
            DebugLog("Snow packet lifetime was too long.  curTime: %g, baseTime: %g, lastTime: %g, buildTime: %g\n", now * 0.0009765625, packet->m_packetStartTick * 0.0009765625, packet->m_packetEndTick * 0.0009765625, packet->m_packetBuildTime);
            this->m_snowFlakePacketList.m_activePacketsCount--;
            this->m_snowFlakePacketList.m_freePacketsCount++;
            this->m_snowFlakePacketList.m_freePackets.LinkToTail(packet);
        } else if (!packet->m_vertexBufHandle->m_hasData || !packet->m_vertexBufHandle->m_valid) {
            RealizeParticlePacket(packet);
        }

        packet = next;
    }

    if (this->m_fadeOut) {
        return;
    }

    C3Vector origin = CWorldScene::s_activeWorldView;
    C3Vector wind(World::s_weather->m_playerVelocityX, World::s_weather->m_playerVelocityY, World::s_weather->m_playerVelocityZ);

    if (World::s_weather->m_onTaxi) {
#ifdef WOWDECOMP_TOOL_FEATURES
        WOWGUID active = WorldGame::GetActivePlayer();
#else
        WOWGUID active = ClntObjMgrGetActivePlayer();
#endif

        if (active) {
#ifdef WOWDECOMP_TOOL_FEATURES
            CGUnit_C* player = static_cast<CGUnit_C*>(WorldGame::ObjectPtr(active, TYPE_PLAYER, __FILE__, __LINE__));
#else
            CGUnit_C* player = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(active, TYPE_PLAYER, __FILE__, __LINE__));
#endif

            if (player && player->m_movement->m_spline && !(player->m_movement->m_spline->flags & SPLINEFLAG_NO_SPLINE)) {
#ifdef WOWDECOMP_TOOL_FEATURES
                C3Spline_CatmullRom* spline = WorldGame::UnitGetSpline(player);
#else
                C3Spline_CatmullRom* spline = player->GetSpline();
#endif

                if (spline && spline->pointCount > 2) {
#ifdef WOWDECOMP_TOOL_FEATURES
                    float elapsed = WorldGame::UnitGetSplineElapsedTime(player);
                    float duration = WorldGame::UnitGetSplineDuration(player);
#else
                    float elapsed = player->GetSplineElapsedTime();
                    float duration = player->GetSplineDuration();
#endif

                    if (duration > 0.0f) {
                        Weather* weather = World::s_weather;
                        float speed = weather->m_speed;
                        float lead;

                        if (fequalz(speed, 0.0f, 0.001f)) {
                            lead = 0.0f;
                        } else {
                            C3Vector position;
                            C3Vector delta = CWorldScene::s_activeWorldView - *weather->GetPosition(&position);
                            lead = CMath::sqrt_(delta.z * delta.z + delta.y * delta.y + delta.x * delta.x) / speed;
                        }

                        C3Vector velocity(0.0f, 0.0f, 0.0f);
                        float t = fclamp((elapsed - lead + 2350.0f) / duration, 0.0f, 1.0f);
                        spline->Vel(t, velocity, C3Spline::EVAL_ARCLENGTH);
                        spline->Vel(1.0f, velocity, C3Spline::EVAL_ARCLENGTH);
                        spline->Vel(0.0f, velocity, C3Spline::EVAL_ARCLENGTH);
                        spline->Vel(2.0f, velocity, C3Spline::EVAL_ARCLENGTH);
                        velocity.NormalizeSafe();
                        C3Vector scaled(velocity.x * speed, velocity.y * speed, speed * velocity.z);
                        velocity = scaled;

                        if (scaled.z < -10.0f) {
                            static float s_low = CMath::exp_(1.0f);
                            static float s_high = CMath::exp_(2.25f);
                            float fallScale = static_cast<float>(CMath::exp_(velocity.z * -0.1f));
                            float factor = fclamp((fallScale - s_low) / (s_high - s_low), 0.0f, 1.0f);
                            origin.z = origin.z - factor * (this->m_bbox.t.z - this->m_bbox.b.z);
                        }
                    }
                }
            }
        }
    }

    float tick = 0.016667f;

    if (FrameTime::s_tickTimeSec < 0.016667f) {
        tick = FrameTime::s_tickTimeSec;
    }

    float count = tick * this->m_particlesPerFrame;

    if (count <= 1.0f) {
        return;
    }

    if (!this->m_snowFlakePacketPtr) {
        this->m_snowFlakePacketPtr = this->m_snowFlakePacketList.Alloc();
        float buildTicks = 6144.0f / this->m_particlesPerFrame * 1024.0f;
        this->m_snowFlakePacketPtr->m_packetStartTick = now + CMath::fint_(buildTicks - 0.5f);
        this->m_snowFlakePacketPtr->m_origin = origin;
    }

    this->UpdatePacket(this->m_snowFlakePacketPtr, count, &origin, &wind);
    Packet<SnowFlakeParticleBuffer>* current = this->m_snowFlakePacketPtr;

    if (current->m_currParticle >= 6144 || this->m_maxBuildTime <= current->m_packetBuildTime || now > current->m_packetStartTick) {
        RealizeParticlePacket(this->m_snowFlakePacketPtr);
        this->m_snowFlakePacketPtr = nullptr;
    }
}

// VERIFY: 380fceb3 manual
// OFFSET: 0x0078AE70
Snow::~Snow() {
    HandleClose(reinterpret_cast<HOBJECT>(this->m_snowFlakeTex));

    if (this->m_shaderPtr) {
        g_theGxDevicePtr->ShaderDestroy(this->m_shaderPtr);
    }
}

// VERIFY: eb52147a manual
// OFFSET: 0x0078AEE0
void Snow::RenderPackets() {
    if (!this->m_snowFlakePacketList.m_activePackets.Head()) {
        return;
    }

    CGxTex* texture = TextureGetGxTex(this->m_snowFlakeTex, 0, nullptr);

    if (!texture) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    float pointScale = 24.0f;

    if (g_theGxDevicePtr->Caps().m_pointScaleMax < 24.0f) {
        pointScale = g_theGxDevicePtr->Caps().m_pointScaleMax;
    }

    GxRsSet(GxRs_PointScaleMax, pointScale);
    GxRsSet(GxRs_PointSprite, 1);
    GxRsSet(GxRs_Texture0, texture);
    C4Vector color(World::s_weather->m_color);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 8, reinterpret_cast<const float*>(&color), 1);
    GxRsSet(GxRs_VertexShader, this->m_shaderPtr);
    C44Matrix view;
    GxXformView(view);
    C44Matrix projection;
    GxXformProjNative(projection);

    float camera[4] = { CWorldScene::s_activeWorldView.x, CWorldScene::s_activeWorldView.y, CWorldScene::s_activeWorldView.z, 1.0f };
    C44Matrix viewProj = (view * projection).Transpose();
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 1, camera, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 2, reinterpret_cast<const float*>(&viewProj), 4);
    float params[4] = { -0.02f, 1.0f, 14.0f, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 7, params, 1);
    uint32_t now = CWorld::s_elapsedTicks;

    for (Packet<SnowFlakeParticleBuffer>* packet = this->m_snowFlakePacketList.m_activePackets.Head(); packet; packet = this->m_snowFlakePacketList.m_activePackets.Next(packet)) {
        if (packet->m_packetStartTick >= now) {
            continue;
        }

        float age[4] = { (now - packet->m_packetStartTick) * 0.0009765625f, 0.0f, 0.0f, 0.0f };
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 6, age, 1);
        GxPrimVertexPtr(packet->m_vertexBufHandle, GxVBF_PNT);
        CGxBatch batch;
        batch.m_primType = GxPrim_Points;
        batch.m_start = 0;
        batch.m_count = packet->m_currParticle;
        batch.m_minIndex = 0;
        batch.m_maxIndex = 0;
        g_theGxDevicePtr->Draw(&batch, 0);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 48bcd365 manual
// OFFSET: 0x0078B370
void Snow::RenderPacketsSW() {
    if (!this->m_snowFlakePacketList.m_activePackets.Head()) {
        return;
    }

    CGxTex* texture = TextureGetGxTex(this->m_snowFlakeTex, 0, nullptr);

    if (!texture) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Fog, 0);
    g_theGxDevicePtr->RsSet(GxRs_Texture0, texture);

    C44Matrix view;
    GxXformView(view);
    float upX = view.a1;
    float upY = view.b1;
    float upZ = view.c1;
    C3Vector corners[3];
    C3Vector right(view.a0 - upX, view.b0 - upY, view.c0 - upZ);
    C3Vector left(-view.a0 - upX, -view.b0 - upY, -view.c0 - upZ);
    float upScale = 1.0f / CMath::sqrt_(upZ * upZ + upY * upY + upX * upX);
    float rightScale = 1.0f / CMath::sqrt_(right.y * right.y + right.x * right.x + right.z * right.z);
    float leftScale = 1.0f / CMath::sqrt_(left.x * left.x + left.z * left.z + left.y * left.y);
    corners[0].x = upX * upScale * 0.083333336f;
    corners[0].y = upY * upScale * 0.083333336f;
    corners[0].z = upZ * upScale * 0.083333336f;
    corners[1].x = right.x * rightScale * 0.083333336f;
    corners[1].y = right.y * rightScale * 0.083333336f;
    corners[1].z = right.z * rightScale * 0.083333336f;
    corners[2].x = left.x * leftScale * 0.083333336f;
    corners[2].y = left.y * leftScale * 0.083333336f;
    corners[2].z = 0.083333336f * (leftScale * left.z);

    C3Vector camera = *World::GetCamPos();
    uint32_t now = CWorld::s_elapsedTicks;
    CImVector color = World::s_weather->m_color;
    GxFormatColor(color);

    for (Packet<SnowFlakeParticleBuffer>* packet = this->m_snowFlakePacketList.m_activePackets.Head(); packet; packet = this->m_snowFlakePacketList.m_activePackets.Next(packet)) {
        if (packet->m_packetStartTick >= now) {
            continue;
        }

        float age = (now - packet->m_packetStartTick) * 0.0009765625f;
        CGxBuf* buf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPCT), 3 * packet->m_currParticle);
        CGxVertexPCT* vertices = reinterpret_cast<CGxVertexPCT*>(g_theGxDevicePtr->BufLock(buf));
        uint32_t vertexCount = 0;

        for (uint32_t i = 0; i < packet->m_currParticle; i++) {
            static C2Vector s_texCoords[3] = { C2Vector(0.5f, -0.75f), C2Vector(-0.5f, 1.5f), C2Vector(1.5f, 1.5f) };
            const SnowFlakeParticle& flake = packet->m_particlesBuffer.m_particles[i];

            if (age < flake.m_startTime || flake.m_endTime + 0.25f < age) {
                continue;
            }

            float elapsed = (age >= flake.m_endTime ? flake.m_endTime : age) - flake.m_startTime;
            float faded = age - flake.m_endTime;
            float fadeTime = faded >= 0.0f ? faded : 0.0f;
            C3Vector position(flake.m_velocity.x * elapsed + flake.m_position.x, flake.m_velocity.y * elapsed + flake.m_position.y, flake.m_velocity.z * elapsed + flake.m_position.z);
            float fade = 1.0f - fadeTime * 4.0f;
            float fadeAlpha = 0.0f;

            if (fade >= 0.0f) {
                fadeAlpha = fade >= 1.0f ? 1.0f : fade;
            }

            float alpha = elapsed <= 1.0f ? elapsed : 1.0f;

            if (fadeAlpha < 1.0f) {
                alpha = fadeAlpha;
            }

            color.a = static_cast<uint8_t>(static_cast<int32_t>(alpha * 255.0f));
            C3Vector relative(position.x - camera.x, position.y - camera.y, position.z - camera.z);

            for (uint32_t j = 0; j < 3; j++) {
                C3Vector* p = &vertices->p;
                p->x = relative.x + corners[j].x;
                p->y = relative.y + corners[j].y;
                p->z = relative.z + corners[j].z;
                vertices->c = color;
                vertices->tc = s_texCoords[j];
                vertices++;
            }

            vertexCount += 3;
        }

        g_theGxDevicePtr->BufUnlock(buf, 0);
        buf->m_hasData = 1;

        if (vertexCount) {
            GxPrimVertexPtr(buf, GxVBF_PCT);
            CGxBatch batch;
            batch.m_primType = GxPrim_Triangles;
            batch.m_start = 0;
            batch.m_count = vertexCount;
            batch.m_minIndex = 0;
            batch.m_maxIndex = 0;
            g_theGxDevicePtr->Draw(&batch, 0);
        }
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: d0ca6942 auto
// OFFSET: 0x0078BA60
void Snow::Render() {
    this->UpdatePackets();

    if (CWorldScene::s_worldPortalView.m_maxViewDepth < 0.0f) {
        return;
    }

    if (this->m_useWeatherShaders) {
        this->RenderPackets();
    } else {
        this->RenderPacketsSW();
    }

    this->m_mists.Render();
}

// VERIFY: 97f25e33 manual
// OFFSET: 0x0078CD30
Snow::Snow(float width, float height) : m_bbox(C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, 0.0f, 0.0f)), m_mists(12.0f, C3Vector(44.0f, 44.0f, 25.0f), "textures\\Weather\\SnowMist01.blp", -1.57f, 0.34906587f, 9.0f, 3.0f, 128) {
    this->m_useWeatherShaders = 1;
    this->m_fadeOut = 0;
    this->m_snowFlakePacketList.m_activePacketsCount = 0;
    this->m_snowFlakePacketList.m_freePacketsCount = 0;
    this->m_snowFlakePacketPtr = nullptr;
    this->m_snowFlakeTex = nullptr;
    this->m_shaderPtr = nullptr;
    this->SetStormIntensity(0.0f);
    float halfWidth = width * 0.5f;
    float halfHeight = 0.5f * height;
    this->m_bbox.b.x = -halfWidth;
    this->m_bbox.b.y = -halfWidth;
    this->m_bbox.b.z = -halfHeight;
    this->m_bbox.t.x = halfWidth;
    this->m_bbox.t.y = halfWidth;
    this->m_bbox.t.z = halfHeight;
    g_theGxDevicePtr->ShaderCreate(&this->m_shaderPtr, GxSh_Vertex, "Shaders\\Vertex", "snowpoint", 1);
    CStatus status;
    this->m_snowFlakeTex = TextureCreate(World::s_weather->m_precipTexture, CGxTexFlags(GxTex_LinearMipLinear, 0, 0, 0, 0, 0, 1, 0, 0, 0), &status, 1);

    if (!this->m_shaderPtr || !this->m_shaderPtr->Valid() || !g_theGxDevicePtr->Caps().m_pointSprite) {
        this->m_useWeatherShaders = 0;
    }

    if (!s_useShaders->m_intValue) {
        this->m_useWeatherShaders = 0;
    }
}

// STATIC: 0x00ADF22C
static float s_sandWindLead = 1.75f; // (inferred name)

const char* const SandGrainParticleBuffer::s_packetName = ".?AU?$Packet@UGrain@Sand@@$0BIAA@$00@@";

// VERIFY: 185d2837 auto
// OFFSET: 0x00783FE0
CAaBox Sand::GetBoundingBox() const {
    return this->m_bbox;
}

// OFFSET: 0x0078C3E0
void Sand::Render() {
    this->UpdatePackets();

    if (CWorldScene::s_worldPortalView.m_maxViewDepth < 0.0f) {
        return;
    }

    if (this->m_useWeatherShaders) {
        this->RenderPacketsShader();
    } else {
        this->RenderPackets();
    }

    this->m_mists.Render();
}

// VERIFY: 4118ecdc manual
// OFFSET: 0x00784580
void Sand::SetStormIntensity(float intensity) {
    uint8_t useShaders = this->m_useWeatherShaders;
    float rate = useShaders ? 32000.0f : 6000.0f;
    this->m_maxBuildTime = 0.00016276042f * rate;
    this->m_particlesPerFrame = rate * s_weatherDensity * intensity;
    float mistRate = useShaders ? s_weatherDensity * 64.0f : s_weatherDensity * 32.0f;
    this->m_mists.m_spawnRate = intensity * mistRate;
}

// INLINED
SandGrainParticleBuffer::SandGrainParticleBuffer()
    : m_particleCount(6144) {
}

// VERIFY: 903fb1ef manual
// OFFSET: 0x00785EA0
void Sand::InitGrain(SandGrainParticle* grain, float time) {
    C3Vector size(this->m_bbox.t.x - this->m_bbox.b.x, this->m_bbox.t.y - this->m_bbox.b.y, this->m_bbox.t.z - this->m_bbox.b.z);
    float randomZ = CRandom::ufloat_(g_rndSeed);
    float randomY = CRandom::ufloat_(g_rndSeed);
    float randomX = CRandom::ufloat_(g_rndSeed);
    grain->m_position.x = (randomX * 0.15f + 0.85f) * size.x;
    grain->m_position.y = (randomY - 0.5f) * size.y;
    grain->m_position.z = (randomZ - 0.5f) * size.z;
    float angle = (CRandom::ufloat_(g_rndSeed) - 0.5f) * 0.34906587f - 1.57f;
    float c = cos(angle);
    float s = sin(angle);
    float speed = (CRandom::ufloat_(g_rndSeed) - 0.5f) * 0.66666669f + 18.666666f;
    float rise = CRandom::ufloat_(g_rndSeed);
    grain->m_velocity.x = s * speed;
    grain->m_velocity.y = speed * c;
    grain->m_velocity.z = (rise - 0.5f) * 0.16666667f + 0.83333331f;
    C44Matrix rotation = C44Matrix::RotationAroundZ(-World::s_weather->m_facing);
    grain->m_velocity = rotation * grain->m_velocity;
    grain->m_position = rotation * grain->m_position;
    C3Vector wind(World::s_weather->m_playerVelocityX, World::s_weather->m_playerVelocityY, World::s_weather->m_playerVelocityZ);
    grain->m_position.x = wind.x * s_sandWindLead + grain->m_position.x;
    grain->m_position.y = wind.y * s_sandWindLead + grain->m_position.y;
    grain->m_position.z = s_sandWindLead * wind.z + grain->m_position.z;
    grain->m_position.x = grain->m_position.x + CWorldScene::s_activeWorldView.x;
    grain->m_position.y = grain->m_position.y + CWorldScene::s_activeWorldView.y;
    grain->m_position.z = grain->m_position.z + CWorldScene::s_activeWorldView.z;
    float distance = (CRandom::ufloat_(g_rndSeed) - 0.5f) * 0.3f + 3.2f;

    if (World::s_weather->m_grid->GetHeight(&grain->m_position) >= grain->m_position.z) {
        grain->m_startTime = 0.0f;
        grain->m_endTime = 0.0f;
        return;
    }

    C3Vector end(distance * grain->m_velocity.x + grain->m_position.x, grain->m_velocity.y * distance + grain->m_position.y, distance * grain->m_velocity.z + grain->m_position.z);
    C3Vector hit(0.0f, 0.0f, 0.0f);
    World::s_weather->m_grid->Raycast(&grain->m_position, &end, &hit);
    grain->m_startTime = time;
    float dz = grain->m_position.z - hit.z;
    float dy = grain->m_position.y - hit.y;
    float dx = grain->m_position.x - hit.x;
    grain->m_endTime = time + CMath::sqrt_(dx * dx + dy * dy + dz * dz) / CMath::sqrt_(grain->m_velocity.z * grain->m_velocity.z + grain->m_velocity.y * grain->m_velocity.y + grain->m_velocity.x * grain->m_velocity.x);
}

// VERIFY: 2f65fdf5 manual
// OFFSET: 0x00786210
void Sand::UpdatePacket(Packet<SandGrainParticleBuffer>* packet, float count) {
    float tickSec = FrameTime::s_tickTimeSec;
    float available = static_cast<float>(6144 - packet->m_currParticle);

    if (count <= available) {
        available = count;
    }

    int32_t spawn = CMath::fint_(available - 0.5f);

    for (int32_t i = 0; i < spawn; i++) {
        SandGrainParticle* grain = &packet->m_particlesBuffer.m_particles[packet->m_currParticle];
        this->InitGrain(grain, CRandom::ufloat_(g_rndSeed) * tickSec + packet->m_packetBuildTime);
        uint32_t endTick = CMath::fint_(grain->m_endTime * 1024.0f - 0.5f) + packet->m_packetStartTick;

        if (endTick > packet->m_packetEndTick) {
            packet->m_packetEndTick = endTick;
        }

        packet->m_currParticle++;
    }

    packet->m_packetBuildTime = packet->m_packetBuildTime + tickSec;
}

// VERIFY: f0ecffd5 manual
// OFFSET: 0x00786B10
int32_t Sand::CountActivePackets() {
    int32_t packets = 0;

    for (Packet<SandGrainParticleBuffer>* packet = this->m_sandGrainPacketList.m_activePackets.Head(); packet; packet = this->m_sandGrainPacketList.m_activePackets.Next(packet)) {
        if (static_cast<uint32_t>(CWorld::s_elapsedTicks) < packet->m_packetEndTick) {
            packets++;
        }
    }

    int32_t mists = 0;

    for (uint32_t i = 0; i < this->m_mists.m_mists.Count(); i++) {
        Mists::Mist& mist = this->m_mists.m_mists.m_data[i];

        if (mist.m_startTick && static_cast<uint32_t>(CWorld::s_elapsedTicks) > mist.m_startTick && static_cast<uint32_t>(CWorld::s_elapsedTicks) <= mist.m_endTick) {
            mists++;
        }
    }

    return mists + packets;
}

// VERIFY: 4b54c0ca manual
// OFFSET: 0x00788660
void Sand::UpdatePackets() {
    if (this->m_fadeOut && this->m_sandGrainPacketPtr) {
        this->m_sandGrainPacketList.m_activePacketsCount--;
        this->m_sandGrainPacketList.m_freePacketsCount++;
        this->m_sandGrainPacketList.m_freePackets.LinkToTail(this->m_sandGrainPacketPtr);
        this->m_sandGrainPacketPtr = nullptr;
    }

    uint32_t now = CWorld::s_elapsedTicks;
    Packet<SandGrainParticleBuffer>* packet = this->m_sandGrainPacketList.m_activePackets.Head();

    while (packet) {
        Packet<SandGrainParticleBuffer>* next = this->m_sandGrainPacketList.m_activePackets.Next(packet);

        if (now > packet->m_packetEndTick) {
            this->m_sandGrainPacketList.m_activePacketsCount--;
            this->m_sandGrainPacketList.m_freePacketsCount++;
            this->m_sandGrainPacketList.m_freePackets.LinkToTail(packet);
        } else if (this->m_fadeOut && World::s_weather->m_fogIntensity <= 0.25f && now <= packet->m_packetStartTick) {
            this->m_sandGrainPacketList.m_activePacketsCount--;
            this->m_sandGrainPacketList.m_freePacketsCount++;
            this->m_sandGrainPacketList.m_freePackets.LinkToTail(packet);
        } else if ((packet->m_packetEndTick - packet->m_packetStartTick) * 0.0009765625f >= 60.0f) {
            DebugLog("Sand packet lifetime was too long.  curTime: %g, baseTime: %g, lastTime: %g, buildTime: %g\n", now * 0.0009765625, packet->m_packetStartTick * 0.0009765625, packet->m_packetEndTick * 0.0009765625, packet->m_packetBuildTime);
            this->m_sandGrainPacketList.m_activePacketsCount--;
            this->m_sandGrainPacketList.m_freePacketsCount++;
            this->m_sandGrainPacketList.m_freePackets.LinkToTail(packet);
        } else if (!packet->m_vertexBufHandle->m_hasData || !packet->m_vertexBufHandle->m_valid) {
            RealizeParticlePacket(packet);
        }

        packet = next;
    }

    if (this->m_fadeOut) {
        return;
    }

    float tick = 0.016667f;

    if (FrameTime::s_tickTimeSec < 0.016667f) {
        tick = FrameTime::s_tickTimeSec;
    }

    float count = tick * this->m_particlesPerFrame;

    if (count <= 1.0f) {
        return;
    }

    if (!this->m_sandGrainPacketPtr) {
        this->m_sandGrainPacketPtr = this->m_sandGrainPacketList.Alloc();
        float buildTicks = 6144.0f / this->m_particlesPerFrame * 1024.0f;
        this->m_sandGrainPacketPtr->m_packetStartTick = now + CMath::fint_(buildTicks - 0.5f);
    }

    this->UpdatePacket(this->m_sandGrainPacketPtr, count);
    Packet<SandGrainParticleBuffer>* current = this->m_sandGrainPacketPtr;

    if (current->m_currParticle >= 6144 || this->m_maxBuildTime <= current->m_packetBuildTime || now > current->m_packetStartTick) {
        RealizeParticlePacket(this->m_sandGrainPacketPtr);
        this->m_sandGrainPacketPtr = nullptr;
    }
}

// VERIFY: 64b22fde manual
// OFFSET: 0x0078BAA0
Sand::~Sand() {
    if (this->m_shader) {
        g_theGxDevicePtr->ShaderDestroy(this->m_shader);
    }
}

// VERIFY: b7b22b4a manual
// OFFSET: 0x0078BB00
void Sand::RenderPackets() {
    if (!this->m_sandGrainPacketList.m_activePackets.Head()) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    C3Vector camera = *World::GetCamPos();
    uint32_t now = CWorld::s_elapsedTicks;
    CImVector color = DayNight::GetInfo()->fog.color;

    for (Packet<SandGrainParticleBuffer>* packet = this->m_sandGrainPacketList.m_activePackets.Head(); packet; packet = this->m_sandGrainPacketList.m_activePackets.Next(packet)) {
        if (packet->m_packetStartTick >= now) {
            continue;
        }

        float age = (now - packet->m_packetStartTick) * 0.0009765625f;
        CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPC), packet->m_currParticle);
        CGxVertexPC* vertices = reinterpret_cast<CGxVertexPC*>(g_theGxDevicePtr->BufLock(vertexBuf));
        uint32_t count = 0;

        for (uint32_t i = 0; i < packet->m_currParticle; i++) {
            SandGrainParticle& grain = packet->m_particlesBuffer.m_particles[i];

            if (age < grain.m_startTime || age > grain.m_endTime) {
                continue;
            }

            float duration = grain.m_endTime - grain.m_startTime;
            float t = age - grain.m_startTime;

            if (t < 0.0f) {
                t = 0.0f;
            } else if (t >= duration) {
                t = duration;
            }

            float fadeIn = 1.0f - 5.0f * t;

            if (fadeIn < 0.0f) {
                fadeIn = 0.0f;
            } else if (fadeIn >= 1.0f) {
                fadeIn = 1.0f;
            }

            float invFade = 1.0f / (duration - (duration - 0.2f));
            float fadeOut = duration * invFade + t * (-1.0f * invFade);

            if (fadeOut < 0.0f) {
                fadeOut = 0.0f;
            } else if (fadeOut >= 1.0f) {
                fadeOut = 1.0f;
            }

            int32_t alpha = static_cast<int32_t>((1.0f - fadeIn) * fadeOut * 255.0f);
            color.a = static_cast<uint8_t>(alpha);
            vertices->p.x = grain.m_velocity.x * t + grain.m_position.x - camera.x;
            vertices->p.y = grain.m_velocity.y * t + grain.m_position.y - camera.y;
            vertices->p.z = grain.m_velocity.z * t + grain.m_position.z - camera.z;

            if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
                CImVector swapped;
                swapped.b = color.r;
                swapped.g = color.g;
                swapped.r = color.b;
                swapped.a = static_cast<uint8_t>(alpha);
                vertices->c = swapped;
            } else {
                vertices->c = color;
            }

            vertices++;
            count++;
        }

        GxBufUnlock(vertexBuf, 0);

        if (count) {
            GxPrimVertexPtr(vertexBuf, GxVBF_PC);
            CGxBatch batch;
            batch.m_primType = GxPrim_Points;
            batch.m_start = 0;
            batch.m_count = count;
            batch.m_minIndex = 0;
            batch.m_maxIndex = 0;
            g_theGxDevicePtr->Draw(&batch, 0);
        }
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: 7e3f120a manual
// OFFSET: 0x0078BEE0
void Sand::RenderPacketsShader() {
    if (!this->m_sandGrainPacketList.m_activePackets.Head()) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_PointSprite, 1);
    GxRsSet(GxRs_PointScaleMin, 1.0f);
    float pointScale = 24.0f;

    if (g_theGxDevicePtr->Caps().m_pointScaleMax < 24.0f) {
        pointScale = g_theGxDevicePtr->Caps().m_pointScaleMax;
    }

    GxRsSet(GxRs_PointScaleMax, pointScale);
    GxRsSet(GxRs_VertexShader, this->m_shader);
    C44Matrix view;
    GxXformView(view);
    C44Matrix projection;
    GxXformProjNative(projection);

    float camera[4] = { CWorldScene::s_activeWorldView.x, CWorldScene::s_activeWorldView.y, CWorldScene::s_activeWorldView.z, 1.0f };
    C44Matrix viewProj = (view * projection).Transpose();
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 3, camera, 1);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 4, reinterpret_cast<const float*>(&viewProj), 4);
    CRect window;
    window.minY = 0.0f;
    window.minX = 0.0f;
    window.maxY = 0.0f;
    window.maxX = 0.0f;
    g_theGxDevicePtr->CapsWindowSize(window);
    float params[4] = { -0.05f, 1.5f, (window.maxY - window.minY) * 0.0025f, 0.0f };
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 9, params, 1);
    C4Vector fog(DayNight::GetInfo()->fog.color);
    g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 0, reinterpret_cast<const float*>(&fog), 1);
    uint32_t now = CWorld::s_elapsedTicks;

    for (Packet<SandGrainParticleBuffer>* packet = this->m_sandGrainPacketList.m_activePackets.Head(); packet; packet = this->m_sandGrainPacketList.m_activePackets.Next(packet)) {
        if (packet->m_packetStartTick >= now) {
            continue;
        }

        float age[4] = { (now - packet->m_packetStartTick) * 0.0009765625f, 0.0f, 0.0f, 0.0f };
        g_theGxDevicePtr->ShaderConstantsSet(GxSh_Vertex, 8, age, 1);
        GxPrimVertexPtr(packet->m_vertexBufHandle, GxVBF_PNT);
        CGxBatch batch;
        batch.m_primType = GxPrim_Points;
        batch.m_start = 0;
        batch.m_count = packet->m_currParticle;
        batch.m_minIndex = 0;
        batch.m_maxIndex = 0;
        g_theGxDevicePtr->Draw(&batch, 0);
    }

    g_theGxDevicePtr->RsPop();
}

// VERIFY: cd8bb19f manual
// OFFSET: 0x0078CF20
Sand::Sand(float width, float height) : m_bbox(C3Vector(0.0f, 0.0f, 0.0f), C3Vector(0.0f, 0.0f, 0.0f)), m_mists(12.0f, C3Vector(44.0f, 44.0f, 25.0f), "textures\\Weather\\WeatherMistGrainy01.blp", -1.57f, 0.34906587f, 15.0f, 4.5f, 128) {
    this->m_useWeatherShaders = 1;
    this->m_fadeOut = 0;
    this->m_sandGrainPacketList.m_activePacketsCount = 0;
    this->m_sandGrainPacketList.m_freePacketsCount = 0;
    this->m_sandGrainPacketPtr = nullptr;
    this->m_shader = nullptr;
    this->SetStormIntensity(0.0f);
    float halfWidth = width * 0.5f;
    float halfHeight = 0.5f * height;
    this->m_bbox.b.x = -halfWidth;
    this->m_bbox.b.y = -halfWidth;
    this->m_bbox.b.z = -halfHeight;
    this->m_bbox.t.x = halfWidth;
    this->m_bbox.t.y = halfWidth;
    this->m_bbox.t.z = halfHeight;
    g_theGxDevicePtr->ShaderCreate(&this->m_shader, GxSh_Vertex, "Shaders\\Vertex", "sand", 1);

    if (!this->m_shader || !this->m_shader->Valid() || !g_theGxDevicePtr->Caps().m_pointParameters) {
        this->m_useWeatherShaders = 0;
    }

    if (!s_useShaders->m_intValue) {
        this->m_useWeatherShaders = 0;
    }
}

// INLINED
Mists::Mist::Mist() {
    this->m_maxHeights = 64;
    this->m_position.x = 0.0f;
    this->m_position.y = 0.0f;
    this->m_position.z = 0.0f;
    this->m_velocity.x = 0.0f;
    this->m_velocity.y = 0.0f;
    this->m_velocity.z = 0.0f;
    this->m_startTick = 0;
}

// VERIFY: 03b6110f manual
// OFFSET: 0x00786330
void Mists::CreateMist(Mist* mist, uint32_t startTick) {
    this->InitMist(mist, startTick);
    int32_t ticks = mist->m_endTick - mist->m_startTick;
    C3Vector position = mist->m_position;
    float life = ticks * 0.0009765625f;
    float cellSize;
    float cellsPerYard;
    World::s_weather->m_grid->GetCellSpacing(&cellSize, &cellsPerYard);
    float speed = CMath::sqrt_(mist->m_velocity.x * mist->m_velocity.x + mist->m_velocity.y * mist->m_velocity.y);
    float invSpeed = 1.0f / speed;
    float stepX = mist->m_velocity.x * invSpeed * cellSize;
    float stepY = mist->m_velocity.y * invSpeed * cellSize;
    float stepZ = cellSize * (invSpeed * 0.0f);
    int32_t count = static_cast<int32_t>(static_cast<int64_t>(speed * life / CMath::sqrt_(stepY * stepY + stepX * stepX)));
    mist->m_heightCount = count;

    if (count >= 64) {
        count = 64;
    }

    mist->m_heightCount = count;

    for (int32_t i = 0; i < mist->m_heightCount; i++) {
        mist->m_heights[i] = World::s_weather->m_grid->GetHeight(&position);
        position.x += stepX;
        position.y += stepY;
        position.z += stepZ;
    }

    if (mist->m_heightCount - 3 <= 0) {
        return;
    }

    int32_t index = 0;

    while (mist->m_heights[index + 3] - mist->m_heights[index] <= 1.0f && mist->m_heights[index + 2] - mist->m_heights[index] <= 0.75f && mist->m_heights[index + 1] - mist->m_heights[index] <= 0.5f) {
        if (++index >= mist->m_heightCount - 3) {
            return;
        }
    }

    float endTicks = static_cast<float>(index + 1) / mist->m_heightCount * life * 1024.0f;
    mist->m_heightCount = index;
    mist->m_endTick = CMath::fint_(endTicks - 0.5f) + mist->m_startTick;

    if (!index) {
        mist->m_endTick = 0;
        mist->m_startTick = 0;
    }
}

// VERIFY: 7b333740 manual
// OFFSET: 0x00786560
void Mists::InitMist(Mist* mist, uint32_t startTick) {
    mist->m_startTick = startTick;
    float angle = (CRandom::ufloat_(g_rndSeed) - 0.5f) * this->m_angleVariance + this->m_angle;
    float c = cos(angle);
    float s = sin(angle);
    float speed = (CRandom::ufloat_(g_rndSeed) - 0.5f) * this->m_speedVariance + this->m_speed;
    float rise = CRandom::ufloat_(g_rndSeed);
    mist->m_velocity.x = s * speed;
    mist->m_velocity.y = speed * c;
    mist->m_velocity.z = (rise - 0.5f) * 0.033333335f + 0.33333334f;
    C44Matrix rotation = C44Matrix::RotationAroundZ(-World::s_weather->m_facing);
    mist->m_velocity = rotation * mist->m_velocity;
    float randomZ = CRandom::ufloat_(g_rndSeed);
    float randomY = CRandom::ufloat_(g_rndSeed);
    float randomX = CRandom::ufloat_(g_rndSeed);
    mist->m_position.x = (randomX - 0.5f) * this->m_extents.x;
    mist->m_position.y = (randomY - 0.5f) * this->m_extents.y;
    mist->m_position.z = (randomZ - 0.5f) * this->m_extents.z;
    mist->m_position = rotation * mist->m_position;
    float z = CWorldScene::s_activeWorldView.z - 1.5f * mist->m_velocity.z;
    float y = CWorldScene::s_activeWorldView.y - mist->m_velocity.y * 1.5f;
    mist->m_position.x = CWorldScene::s_activeWorldView.x - mist->m_velocity.x * 1.5f + mist->m_position.x;
    mist->m_position.y = y + mist->m_position.y;
    mist->m_position.z = z + mist->m_position.z;
    float height = World::s_weather->m_grid->GetHeight(&mist->m_position);

    if (height < mist->m_position.z) {
        height = mist->m_position.z;
    }

    mist->m_position.z = height + this->m_size * 0.5f;
    mist->m_acceleration = (CRandom::ufloat_(g_rndSeed) - 0.5f) * 3.3333333f;
    float life = ((CRandom::ufloat_(g_rndSeed) - 0.5f) * 0.3f + 2.7f) * 1024.0f;
    mist->m_endTick = CMath::fint_(life - 0.5f) + mist->m_startTick;
}

// VERIFY: 58cf251e manual
// OFFSET: 0x00786E10
void Mists::Render() {
    CGxTex* texture = TextureGetGxTex(this->m_texture, 0, nullptr);

    if (!texture) {
        return;
    }

    DayNight::DNInfo* info = DayNight::GetInfo();
    float halfSize = this->m_size * 0.5f;
    C44Matrix view;
    GxXformView(view);
    float rightX = view.a0 * halfSize;
    float rightY = view.b0 * halfSize;
    float rightZ = view.c0 * halfSize;
    float upX = view.a1 * halfSize;
    float upY = view.b1 * halfSize;
    float upZ = halfSize * view.c1;
    C3Vector corners[4];
    corners[0] = C3Vector(-rightX + upX, -rightY + upY, -rightZ + upZ);
    corners[1] = C3Vector(upX + rightX, upY + rightY, upZ + rightZ);
    corners[2] = C3Vector(rightX - upX, rightY - upY, rightZ - upZ);
    corners[3] = C3Vector(-upX - rightX, -rightY - upY, -rightZ - upZ);
    uint32_t now = CWorld::s_elapsedTicks;
    C2Vector texCoords[4] = { C2Vector(0.0f, 0.0f), C2Vector(1.0f, 0.0f), C2Vector(1.0f, 1.0f), C2Vector(0.0f, 1.0f) };
    float tickSec = FrameTime::s_tickTimeSec;
    uint32_t prevTick = CWorld::s_elapsedTicks - FrameTime::s_tickTimeFixed;
    uint32_t tickFixed = FrameTime::s_tickTimeFixed;
    float tickSecSquared = FrameTime::s_tickTimeSec * FrameTime::s_tickTimeSec;
    this->m_spawnAccum = FrameTime::s_tickTimeSec * this->m_spawnRate + this->m_spawnAccum;

    if (static_cast<float>(this->m_mists.Count()) < this->m_spawnAccum) {
        this->m_spawnAccum = static_cast<float>(this->m_mists.Count());
    }

    CGxBuf* vertexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Vertex, sizeof(CGxVertexPCT), 4 * this->m_mists.Count());
    CGxVertexPCT* vertices = reinterpret_cast<CGxVertexPCT*>(g_theGxDevicePtr->BufLock(vertexBuf));
    CGxBuf* indexBuf = g_theGxDevicePtr->BufStream(GxPoolTarget_Index, sizeof(uint16_t), 6 * this->m_mists.Count());
    uint16_t* indices = reinterpret_cast<uint16_t*>(g_theGxDevicePtr->BufLock(indexBuf));
    uint16_t vertexCount = 0;

    for (uint32_t i = 0; i < this->m_mists.Count(); i++) {
        Mist* mist = &this->m_mists.m_data[i];

        if (mist->m_startTick && now > mist->m_endTick) {
            mist->m_startTick = 0;
        }

        if (this->m_fadeOut && now <= mist->m_startTick) {
            mist->m_startTick = 0;
        }

        if (!mist->m_startTick && 1.0f <= this->m_spawnAccum && !this->m_fadeOut) {
            this->m_spawnAccum = this->m_spawnAccum - 1.0f;
            float offset = CRandom::ufloat_(g_rndSeed) * tickFixed;
            this->CreateMist(mist, prevTick + CMath::fint_(offset - 0.5f));
        }

        if (!mist->m_startTick) {
            continue;
        }

        float life = (mist->m_endTick - mist->m_startTick) * 0.0009765625f;
        float acceleration = tickSecSquared * mist->m_acceleration * 0.5f;
        float moveY = mist->m_velocity.y * tickSec + acceleration;
        float moveZ = tickSec * mist->m_velocity.z + acceleration;
        mist->m_position.x = mist->m_velocity.x * tickSec + acceleration + mist->m_position.x;
        mist->m_position.y = moveY + mist->m_position.y;
        mist->m_position.z = moveZ + mist->m_position.z;
        float prevAge = prevTick <= mist->m_startTick ? 0.0f : (prevTick - mist->m_startTick) * 0.0009765625f;
        float invLife = 1.0f / life;
        float prevT = prevAge * invLife;
        float curT = 0.0009765625f * (invLife * (now - mist->m_startTick));

        if (curT >= 1.0f) {
            curT = 1.0f;
        }

        int32_t index0 = CMath::fint_(prevT * mist->m_heightCount - 0.5f);
        int32_t index1 = CMath::fint_(mist->m_heightCount * curT - 0.5f);

        if (index1 == index0) {
            index1 = index0 + 1;
        }

        if (index1 >= mist->m_heightCount - 1) {
            index1 = mist->m_heightCount - 1;
        }

        float height0 = mist->m_heights[index0];
        float height = height0 + (mist->m_heights[index1] - height0) * (mist->m_heightCount * prevT - index0) + this->m_size * 0.5f;

        if (height > mist->m_position.z) {
            mist->m_acceleration = mist->m_acceleration + 1.6666666f;
            float rise = height - mist->m_position.z;
            float limit = this->m_size * 0.25f;
            mist->m_position.z = limit <= rise ? limit + mist->m_position.z : rise + mist->m_position.z;
        }

        CImVector color = info->fog.color;
        float age = (now - mist->m_startTick) * 0.0009765625f;
        float fadeIn = this->m_fadeTime * (1.0f / this->m_fadeTime) + 1.0f / this->m_fadeTime * -1.0f * age;

        if (fadeIn < 0.0f) {
            fadeIn = 0.0f;
        } else if (fadeIn >= 1.0f) {
            fadeIn = 1.0f;
        }

        float invFade = 1.0f / (life - (life - this->m_fadeTime));
        float fadeOut = life * invFade + age * (-1.0f * invFade);

        if (fadeOut < 0.0f) {
            fadeOut = 0.0f;
        } else if (fadeOut >= 1.0f) {
            fadeOut = 1.0f;
        }

        float alpha = (1.0f - fadeIn) * fadeOut;

        for (uint32_t j = 0; j < 4; j++) {
            C3Vector position(corners[j].x + mist->m_position.x - CWorldScene::s_activeWorldView.x, corners[j].y + mist->m_position.y - CWorldScene::s_activeWorldView.y, mist->m_position.z + corners[j].z - CWorldScene::s_activeWorldView.z);
            float proximity = 1.5f - CMath::sqrt_(position.y * position.y + position.z * position.z + position.x * position.x) * 0.083333336f;

            if (proximity < 0.0f) {
                proximity = 0.0f;
            } else if (proximity >= 1.0f) {
                proximity = 1.0f;
            }

            int32_t a = static_cast<int32_t>((1.0f - proximity) * alpha * 255.0f);
            vertices->p = position;
            color.a = static_cast<uint8_t>(a);

            if (g_theGxDevicePtr->Caps().m_colorFormat == GxCF_rgba) {
                CImVector swapped;
                swapped.b = color.r;
                swapped.g = color.g;
                swapped.r = color.b;
                swapped.a = static_cast<uint8_t>(a);
                vertices->c = swapped;
            } else {
                vertices->c = color;
            }

            vertices->tc = texCoords[j];
            vertices++;
        }

        indices[1] = vertexCount + 1;
        indices[0] = vertexCount;
        indices[3] = vertexCount;
        indices[2] = vertexCount + 2;
        indices[4] = vertexCount + 2;
        indices[5] = vertexCount + 3;
        vertexCount += 4;
        indices += 6;
    }

    GxBufUnlock(indexBuf, 0);
    GxBufUnlock(vertexBuf, 0);

    if (!vertexCount) {
        return;
    }

    g_theGxDevicePtr->RsPush();
    GxRsSet(GxRs_BlendingMode, GxBlend_Alpha);
    GxRsSet(GxRs_AlphaRef, static_cast<int32_t>(CGxDevice::s_alphaRef[g_theGxDevicePtr->m_appRenderStates.m_data[GxRs_BlendingMode].mValue.m_data.i[0]]));
    GxRsSet(GxRs_Fog, 0);
    GxRsSet(GxRs_DepthWrite, 0);
    GxRsSet(GxRs_Culling, 0);
    GxRsSet(GxRs_Lighting, 0);
    GxRsSet(GxRs_Texture0, texture);
    GxPrimVertexPtr(vertexBuf, GxVBF_PCT);
    g_theGxDevicePtr->PrimIndexPtr(indexBuf);
    CGxBatch batch;
    batch.m_primType = GxPrim_Triangles;
    batch.m_start = 0;
    batch.m_count = (6 * vertexCount) >> 2;
    batch.m_minIndex = 0;
    batch.m_maxIndex = vertexCount - 1;
    g_theGxDevicePtr->Draw(&batch, 1);
    g_theGxDevicePtr->RsPop();
}

// VERIFY: b91247de manual
// OFFSET: 0x0078C420
Mists::Mists(float size, const C3Vector& extents, const char* textureName, float angle, float angleVariance, float speed, float speedVariance, uint32_t count) {
    this->m_extents = extents;
    this->unused_0010.x = 0.0f;
    this->unused_0010.y = 0.0f;
    this->unused_0010.z = 0.0f;
    this->m_fadeOut = 0;
    this->m_size = size;
    this->m_texture = nullptr;
    this->m_spawnRate = 0.0f;
    this->m_angle = angle;
    this->m_angleVariance = angleVariance;
    this->m_spawnAccum = 0.0f;
    this->m_speed = speed;
    this->m_speedVariance = speedVariance;
    this->m_fadeTime = 0.4f;
    this->m_mists.SetCount(count);
    CStatus status;
    this->m_texture = TextureCreate(textureName, CGxTexFlags(GxTex_LinearMipLinear, 0, 0, 0, 0, 0, 1, 0, 0, 0), &status, 1);
}

// INLINED
Mists::~Mists() {
    HandleClose(reinterpret_cast<HOBJECT>(this->m_texture));
}
