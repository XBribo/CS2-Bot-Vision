#include "core/config.h"
#include "core/log.h"
#include <cs2_sdk/gameconfig.h>

#include "BotVision.h"

#include "features/smoke/SmokeVision.h"
#include "features/smoke/SmokeDensity.h"
#include "features/smoke/SmokeGrid.h"
#include "memory.h"
#include <cs2_sdk/schema.h>
#include "plugin.h"
#include <cs2_sdk/memory_module.h>

#include <nlohmann/json.hpp>
#include <tier0/dbg.h>

#include <cstdint>
#include <cmath>
#include <cstdio>
#include <string>

namespace cs2bv::bot_vision {
bool Install(const std::string& gamedataPath, char* error, size_t maxLength)
{
    nlohmann::json gamedata;
    if (!cs2_sdk::gameconfig::LoadGamedata(gamedataPath.c_str(), gamedata, error, maxLength)) return false;

    config::LoadStartupConfig(gamedataPath);

    cs2_sdk::modules::Initialize();
    if (!cs2_sdk::modules::server || !cs2_sdk::modules::server->Code())
    {
        if (error && maxLength > 0)
        {
            std::snprintf(error, maxLength, "Server module unavailable: %s",
                          cs2_sdk::modules::server ? cs2_sdk::modules::server->Path() : "");
        }
        return false;
    }

    const cs2_sdk::modules::ModuleInfo& serverModule = cs2_sdk::modules::server->Code();

    char schemaError[128]{};
    if (!cs2_sdk::schema::Init(g_schemaSystem, schemaError, sizeof(schemaError)))
    {
        BV_LOG_WARN("Schema features disabled: %s", schemaError);
    }

    return smoke_vision::Install(gamedata, serverModule, error, maxLength);
}

void Remove() { smoke_vision::Remove(); }

std::pair<int, int> GetActiveEffectCounts() { return smoke_density::ActiveEffectCounts(); }

const char* GetModelStatus() { return smoke_density::Status(); }
void SetGeometryCacheEnabled(bool enabled) { smoke_density::EnableGeometryCache(enabled); }
bool GetGeometryCacheEnabled() { return smoke_density::GeometryCacheEnabled(); }
uint64_t GetGeometryCacheHits() { return smoke_density::CacheHits(); }
uint64_t GetGeometryCacheMisses() { return smoke_density::CacheMisses(); }

void SetBulletHolesEnabled(bool enabled) { smoke_density::EnableBullets(enabled); }

bool GetBulletHolesEnabled() { return smoke_density::BulletsEnabled(); }
const char* GetBulletHolesError() { return smoke_density::BulletError(); }

int64_t GetHitCount() { return smoke_vision::GetHitCount(); }

int64_t GetBlockedCount() { return smoke_vision::GetBlockedCount(); }

const char* GetAutoListStatus() { return smoke_vision::GetAutoListStatus(); }

std::optional<LosResult> TestLos(const float* from, const float* to, bool heOnly)
{
    float raw;
    const float density = heOnly ? smoke_density::HeOnlyDensity(from, to, raw) : smoke_density::InterpolatedDensity(from, to, &raw);
    if (!std::isfinite(density)) return std::nullopt;
    const float threshold = GetDensityThreshold();
    return LosResult{ raw, density, threshold, smoke_effects::BlocksSight(density, threshold) };
}

void SetSmokeMode(int mode) { smoke_vision::SetMode(mode); }

int GetSmokeMode() { return smoke_vision::GetMode(); }

void SetDensityThreshold(float value) { smoke_vision::SetDensityThreshold(value); }

float GetDensityThreshold() { return smoke_vision::GetDensityThreshold(); }

bool IsDensityFnResolved() { return smoke_vision::DensityFunctionReady(); }

const char* GetSafeReadDiag() { return memory::Diagnostics(); }

void SetBotDensityThreshold(int slot, float value) { smoke_vision::SetBotDensityThreshold(slot, value); }

float GetBotDensityThreshold(int slot) { return smoke_vision::GetBotDensityThreshold(slot); }

int GetMaxBots() { return smoke_vision::GetMaxBots(); }

int GetLastBotSlot() { return smoke_vision::GetLastBotSlot(); }

bool IsVisiblePosHooked() { return smoke_vision::IsVisiblePosHooked(); }

int64_t GetIsVisiblePosCalls() { return smoke_vision::GetIsVisiblePosCalls(); }

unsigned int GetLastCtrlHandle() { return smoke_vision::GetLastControllerHandle(); }

uint64_t GetLastPawnPtr() { return smoke_vision::GetLastPawnPointer(); }

void AddRevealSlot(int slot) { smoke_vision::AddRevealSlot(slot); }

void RemoveRevealSlot(int slot) { smoke_vision::RemoveRevealSlot(slot); }

void ClearReveals() { smoke_vision::ClearReveals(); }

uint64_t GetRevealMask() { return smoke_vision::GetRevealMask(); }

unsigned int GetRevealHandle(int slot) { return smoke_vision::GetRevealHandle(slot); }

bool IsVisiblePlayerHooked() { return smoke_vision::IsVisiblePlayerHooked(); }
} // namespace cs2bv::bot_vision
