#include "commands.h"
#include "config.h"
#include "features/smoke/SmokeDensity.h"
#include "features/vision/BotVision.h"

#include <tier0/dbg.h>
#include <convar.h>
#include <engine2/ivengineserver2.h>
#include <engine2/isource2server.h>
#include <mathlib/vector.h>
#include <playerslot.h>

#include <cerrno>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace bot_vision = cs2bv::bot_vision;
using cs2bv::commands::PrintToCaller;

namespace {
bool CanModify(const CCommandContext& context)
{
    if (!cs2bv::config::AreCommandsServerOnly() || !context.GetPlayerSlot().IsValid()) return true;
    PrintToCaller(context, "Use the server console or RCON to change BotVision settings.\n");
    return false;
}

bool ReadInt(const CCommandContext& context, const char* argument, int minimum, int maximum, int& value)
{
    char* end = nullptr;
    errno = 0;
    const long parsed = std::strtol(argument, &end, 10);
    if (end == argument || *end != '\0' || errno == ERANGE || parsed < minimum || parsed > maximum)
    {
        PrintToCaller(context, "Integer required (%d-%d).\n", minimum, maximum);
        return false;
    }
    value = static_cast<int>(parsed);
    return true;
}

bool ReadFloat(const CCommandContext& context, const char* argument, float& value)
{
    char* end = nullptr;
    errno = 0;
    const float parsed = std::strtof(argument, &end);
    if (end == argument || *end != '\0' || errno == ERANGE || !std::isfinite(parsed))
    {
        PrintToCaller(context, "Finite float required.\n");
        return false;
    }
    value = parsed;
    return true;
}

bool ReadSlot(const CCommandContext& context, const char* argument, int& slot)
{
    return ReadInt(context, argument, 0, bot_vision::GetMaxBots() - 1, slot);
}

bool ReadDensity(const CCommandContext& context, const char* argument, float& value, bool allowClear = false)
{
    if (!ReadFloat(context, argument, value)) return false;
    if ((allowClear && value < 0.0F) || cs2bv::config::IsValidFixedPointValue(value)) return true;

    PrintToCaller(context, "Density out of range.\n");
    return false;
}
} // namespace

namespace cs2bv::commands {

IVEngineServer2* g_engine = nullptr;
ISource2GameClients* g_gameClients = nullptr;

void PrintToCaller(const CCommandContext& context, const char* fmt, ...) // NOLINT(modernize-avoid-variadic-functions)
{
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    const CPlayerSlot slot = context.GetPlayerSlot();
    if (g_engine && slot.IsValid())
    {
        g_engine->ClientPrintf(slot, buf);
    }
    else
    {
        Msg("%s", buf);
    }
}

} // namespace cs2bv::commands

CON_COMMAND_F(bv_status, // NOLINT(misc-use-anonymous-namespace,bugprone-throwing-static-initialization,misc-unused-parameters)
              "Print BotVision plugin status.",
              FCVAR_NONE)
{
    const auto [he, bullets] = bot_vision::GetActiveEffectCounts();
    PrintToCaller(context,
                  "[BotVision] mode=%d model=%s blocked=%lld/%lld he=%d bullets=%d\n"
                  "  list=%s cache=%d hits=%llu misses=%llu\n"
                  "  reads: %s\n",
                  bot_vision::GetSmokeMode(), bot_vision::GetModelStatus(), static_cast<long long>(bot_vision::GetBlockedCount()),
                  static_cast<long long>(bot_vision::GetHitCount()), he, bullets, bot_vision::GetAutoListStatus(),
                  bot_vision::GetGeometryCacheEnabled(), static_cast<unsigned long long>(bot_vision::GetGeometryCacheHits()),
                  static_cast<unsigned long long>(bot_vision::GetGeometryCacheMisses()), bot_vision::GetSafeReadDiag());
    if (const char* reason = bot_vision::GetBulletHolesError()) PrintToCaller(context, "  bullet holes unavailable: %s\n", reason);
}

CON_COMMAND_F(bv_geometry_cache, "bv_geometry_cache [0|1] - compare cached and uncached smoke geometry.", FCVAR_NONE)
{
    if (args.ArgC() >= 2)
    {
        if (!CanModify(context)) return;
        int enabled = 0;
        if (!ReadInt(context, args.Arg(1), 0, 1, enabled)) return;
        bot_vision::SetGeometryCacheEnabled(enabled != 0);
    }
    PrintToCaller(context, "geometry_cache=%d\n", bot_vision::GetGeometryCacheEnabled());
}

CON_COMMAND_F(bv_test_los, // NOLINT(misc-use-anonymous-namespace,bugprone-throwing-static-initialization)
              "bv_test_los [fromX fromY fromZ] x y z [he] - smoke only; defaults to caller view.",
              FCVAR_NONE)
{
    const bool heOnly = std::strcmp(args.Arg(args.ArgC() - 1), "he") == 0;
    const int count = args.ArgC() - 1 - static_cast<int>(heOnly);
    const bool fromPlayer = count == 3;
    if (!fromPlayer && count != 6)
    {
        PrintToCaller(context, "bv_test_los [x1 y1 z1] x y z [he]\n");
        return;
    }
    float coordinates[6]{};
    float* supplied = fromPlayer ? coordinates + 3 : coordinates;
    for (int arg = 1; arg <= count; ++arg)
    {
        if (!ReadFloat(context, args.Arg(arg), supplied[arg - 1])) return;
    }
    if (fromPlayer)
    {
        const auto slot = context.GetPlayerSlot();
        auto* clients = cs2bv::commands::g_gameClients;
        Vector eye;
        eye.Invalidate();
        if (clients && slot.IsValid() && clients->IsPlayerSlotOccupied(slot) && clients->IsPlayerAlive(slot))
            clients->ClientEarPosition(slot, &eye);
        if (!eye.IsValid())
        {
            PrintToCaller(context, "bv_test_los x1 y1 z1 x2 y2 z2 [he]\n");
            return;
        }
        coordinates[0] = eye.x;
        coordinates[1] = eye.y;
        coordinates[2] = eye.z;
    }
    if (heOnly)
    {
        const auto sample = cs2bv::smoke_density::CompareHe(coordinates, coordinates + 3);
        if (std::isfinite(sample.raw) && std::isfinite(sample.withHe))
            PrintToCaller(context, "raw=%.4f he_only=%.4f removed=%.4f\n", sample.raw, sample.withHe, sample.raw - sample.withHe);
        else
            PrintToCaller(context, "query unavailable (model=%s)\n", cs2bv::smoke_density::Status());
        return;
    }
    char buf[1024];
    bot_vision::TestLos(coordinates[0], coordinates[1], coordinates[2], coordinates[3], coordinates[4], coordinates[5], buf, sizeof(buf));
    PrintToCaller(context, "%s", buf);
}

CON_COMMAND_F(bv_smoke_mode, // NOLINT(misc-use-anonymous-namespace,bugprone-throwing-static-initialization)
              "bv_smoke_mode <0|1>  0=density 1=vanilla.",
              FCVAR_NONE)
{
    if (args.ArgC() < 2)
    {
        PrintToCaller(context, "mode=%d threshold=%.3f model=%s\n", bot_vision::GetSmokeMode(), bot_vision::GetDensityThreshold(),
                      bot_vision::GetModelStatus());
        return;
    }
    if (!CanModify(context)) return;
    int mode = 0;
    if (!ReadInt(context, args.Arg(1), 0, 1, mode)) return;
    if (mode == 0 && !bot_vision::IsDensityFnResolved())
    {
        PrintToCaller(context, "Smoke density unavailable: %s\n", bot_vision::GetModelStatus());
        return;
    }
    bot_vision::SetSmokeMode(mode);
    PrintToCaller(context, "smoke_mode=%d\n", mode);
}

CON_COMMAND_F(bv_density_threshold, // NOLINT(misc-use-anonymous-namespace,bugprone-throwing-static-initialization)
              "bv_density_threshold <d>  mode-0 blocking threshold from config.json.",
              FCVAR_NONE)
{
    if (args.ArgC() >= 2)
    {
        float threshold = 0.0F;
        if (!CanModify(context)) return;
        if (!ReadDensity(context, args.Arg(1), threshold)) return;
        bot_vision::SetDensityThreshold(threshold);
    }
    PrintToCaller(context, "density_threshold=%.3f\n", bot_vision::GetDensityThreshold());
}

CON_COMMAND_F(bv_bot_density, // NOLINT(misc-use-anonymous-namespace,bugprone-throwing-static-initialization)
              "bv_bot_density [<slot> <d>]  per-bot density threshold. "
              "Negative d clears back to global. No args lists all set slots.",
              FCVAR_NONE)
{
    if (args.ArgC() < 2)
    {
        if (!bot_vision::IsVisiblePosHooked())
        {
            PrintToCaller(context, "IsVisiblePos unavailable.\n");
            return;
        }
        PrintToCaller(context,
                      "bot_density: global=%.3f lastSlot=%d\n"
                      "  calls=%lld controller=0x%X pawn=0x%llX\n",
                      bot_vision::GetDensityThreshold(), bot_vision::GetLastBotSlot(), bot_vision::GetIsVisiblePosCalls(),
                      bot_vision::GetLastCtrlHandle(), bot_vision::GetLastPawnPtr());
        const int maxBots = bot_vision::GetMaxBots();
        int shown = 0;
        for (int slot = 0; slot < maxBots; ++slot)
        {
            const float threshold = bot_vision::GetBotDensityThreshold(slot);
            if (threshold >= 0.0F)
            {
                PrintToCaller(context, "  slot %d = %.3f\n", slot, threshold);
                ++shown;
            }
        }
        if (shown == 0) PrintToCaller(context, "  no overrides\n");
        return;
    }
    int slot = 0;
    if (!ReadSlot(context, args.Arg(1), slot)) return;
    if (args.ArgC() >= 3)
    {
        float threshold = 0.0F;
        if (!CanModify(context)) return;
        if (!ReadDensity(context, args.Arg(2), threshold, true)) return;
        bot_vision::SetBotDensityThreshold(slot, threshold);
    }
    const float threshold = bot_vision::GetBotDensityThreshold(slot);
    if (threshold < 0.0F) PrintToCaller(context, "slot %d density=default (%.3f)\n", slot, bot_vision::GetDensityThreshold());
    else
        PrintToCaller(context, "slot %d density=%.3f\n", slot, threshold);
}

CON_COMMAND_F(bv_reveal, // NOLINT(misc-use-anonymous-namespace,bugprone-throwing-static-initialization)
              "bv_reveal <add|remove|list|clear> [slot].",
              FCVAR_NONE)
{
    const char* action = args.ArgC() >= 2 ? args.Arg(1) : "list";
    if (std::strcmp(action, "list") == 0)
    {
        const uint64_t mask = bot_vision::GetRevealMask();
        PrintToCaller(context, "reveal: hook=%s\n", bot_vision::IsVisiblePlayerHooked() ? "active" : "unavailable");
        int shown = 0;
        for (int slot = 0; slot < bot_vision::GetMaxBots(); ++slot)
        {
            if ((mask & (1ULL << slot)) == 0) continue;
            PrintToCaller(context, "  slot %d handle=0x%X\n", slot, bot_vision::GetRevealHandle(slot));
            ++shown;
        }
        if (shown == 0) PrintToCaller(context, "  none\n");
        return;
    }

    if (!CanModify(context)) return;
    if (std::strcmp(action, "clear") == 0)
    {
        bot_vision::ClearReveals();
        PrintToCaller(context, "reveal: cleared\n");
        return;
    }

    const bool add = std::strcmp(action, "add") == 0;
    const bool remove = std::strcmp(action, "remove") == 0;
    if ((!add && !remove) || args.ArgC() < 3)
    {
        PrintToCaller(context, "usage: bv_reveal <add|remove> <slot>, "
                               "bv_reveal <list|clear>\n");
        return;
    }

    int slot = 0;
    if (!ReadSlot(context, args.Arg(2), slot)) return;

    if (add)
    {
        bot_vision::AddRevealSlot(slot);
        PrintToCaller(context, "reveal: slot=%d added (hook=%s)\n", slot, bot_vision::IsVisiblePlayerHooked() ? "active" : "unavailable");
    }
    else
    {
        bot_vision::RemoveRevealSlot(slot);
        PrintToCaller(context, "reveal: slot=%d removed\n", slot);
    }
}

CON_COMMAND_F(bv_bullet_holes, // NOLINT(misc-use-anonymous-namespace,bugprone-throwing-static-initialization)
              "bv_bullet_holes <0|1>  enable bullet-through-smoke holes from config.json.",
              FCVAR_NONE)
{
    if (args.ArgC() >= 2)
    {
        if (!CanModify(context)) return;
        int enabled = 0;
        if (!ReadInt(context, args.Arg(1), 0, 1, enabled)) return;
        bot_vision::SetBulletHolesEnabled(enabled != 0);
    }
    if (const char* reason = bot_vision::GetBulletHolesError()) PrintToCaller(context, "bullet_holes=0 (unavailable: %s)\n", reason);
    else PrintToCaller(context, "bullet_holes=%d\n", bot_vision::GetBulletHolesEnabled() ? 1 : 0);
}
