#include "core/config.h"
#include "core/log.h"
#include <cs2_sdk/gameconfig.h>

#include "BotVision.h"

#include "features/smoke/SmokeVision.h"
#include "features/smoke/SmokeDensity.h"
#include "features/smoke/SmokeGrid.h"
#include <cs2_sdk/schema.h>
#include "plugin.h"
#include <cs2_sdk/memory_module.h>

#include <nlohmann/json.hpp>
#include <tier0/dbg.h>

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

std::optional<LosResult> TestLos(const float* from, const float* to, bool heOnly)
{
    float raw;
    const float density = heOnly ? smoke_density::HeOnlyDensity(from, to, raw) : smoke_density::InterpolatedDensity(from, to, &raw);
    if (!std::isfinite(density)) return std::nullopt;
    const float threshold = smoke_vision::GetDensityThreshold();
    return LosResult{ raw, density, threshold, smoke_effects::BlocksSight(density, threshold) };
}
} // namespace cs2bv::bot_vision
