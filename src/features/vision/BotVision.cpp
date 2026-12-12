#include "core/config.h"
#include "core/log.h"
#include <cs2_sdk/gameconfig.h>

#include "BotVision.h"

#include "features/smoke/SmokeVision.h"
#include "features/smoke/SmokeDensity.h"
#include "features/smoke/SmokeGrid.h"
#include <cs2_sdk/schema.h>
#include "plugin.h"

#include <cmath>

namespace cs2bv::bot_vision {
bool Install(char* error, size_t maxLength)
{
    const auto gamedata = cs2_sdk::gameconfig::LoadServerGamedata(error, maxLength);
    if (!gamedata) return false;
    config::LoadStartupConfig(gamedata->path);

    char schemaError[128]{};
    if (!cs2_sdk::schema::Init(g_schemaSystem, schemaError, sizeof(schemaError)))
    {
        BV_LOG_WARN("Schema features disabled: %s", schemaError);
    }

    return smoke_vision::Install(gamedata->data, gamedata->serverCode, error, maxLength);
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
