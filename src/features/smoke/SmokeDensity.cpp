#include "SmokeDensity.h"
#include "SmokeCapture.h"
#include "SmokeBindings.h"
#include <cs2_sdk/hooks.h>
#include "SmokeTraversal.h"
#include "SmokeGeometry.h"
#include "SmokeGrid.h"
#include "core/log.h"
#include "core/game_time.h"
#include <thread>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <entity2/entityinstance.h>
#include <functional>
#include <limits>
#include <optional>
#include <tier0/dbg.h>
#include <utility>

namespace cs2bv::smoke_density {
namespace {
using cs2_sdk::hooks::StagedHook;
using smoke_bindings::GetSmokeDensityInLine;
using smoke_effects::HoleCache;
using smoke_effects::IsFinite;
using smoke_effects::NativeDensityVisitor;
using smoke_effects::SmokeKey;
using smoke_effects::Traversal;
using smoke_effects::Vec3;
StagedHook<Traversal> g_traversalDetour;
StagedHook<GetSmokeDensityInLine> g_lineDetour;
smoke_bindings::Bindings g_bindings;
const void* g_clockOwner = nullptr;
float g_lastTime = -1;
std::thread::id g_serverThread;
bool g_cacheEnabled = true;
bool g_ready = false;
char g_bulletError[256]{};
std::atomic<const char*> g_fault{ nullptr };
bool g_faultReported = false;
const HoleCache& g_holes = smoke_capture::Effects();
HoleCache::Snapshot g_effects;
smoke_effects::GeometryCache g_geometry;
float g_effectsTime = std::numeric_limits<float>::quiet_NaN();
std::uint64_t g_effectsGeneration = 0;
enum class Sampling { Interpolated, NativeHe };
struct QueryFrame
{
    enum class State
    {
        Waiting,
        Inside,
        Returned
    };
    const HoleCache::Snapshot* effects;
    float now;
    std::uint64_t generation;
    const float* from;
    const float* to;
    Sampling sampling;
    float output[3]{};
    State state = State::Waiting;
};
thread_local QueryFrame* g_query = nullptr;
struct QueryScope
{
    QueryFrame* previous = g_query;
    explicit QueryScope(QueryFrame* frame) { g_query = frame; }
    ~QueryScope() { g_query = previous; }
    QueryScope(const QueryScope&) = delete;
    QueryScope& operator=(const QueryScope&) = delete;
};
bool MainThread() { return std::this_thread::get_id() == g_serverThread; }
void Fault(const char* message)
{
    const char* expected = nullptr;
    if (!g_fault.compare_exchange_strong(expected, message, std::memory_order_relaxed)) message = expected;
    if (!MainThread() || g_faultReported) return;
    g_faultReported = true;
    Warning("[BotVision] smoke provider unavailable: %s\n", message);
    BV_LOG_ERROR("Smoke density unavailable: %s", message);
}
bool HasFault() { return g_fault.load() != nullptr; }
game_time::Sample ReadClock()
{
    const auto clock = game_time::Read();
    if (!clock.server) return clock;
    const bool changedServer = clock.server != g_clockOwner;
    const bool hasTime = std::isfinite(clock.time);
    if (changedServer || (hasTime && clock.time < g_lastTime))
    {
        smoke_capture::ResetEffects(changedServer);
        g_geometry.Reset();
    }
    g_clockOwner = clock.server;
    if (changedServer || hasTime) g_lastTime = clock.time;
    return clock;
}
float Now() { return ReadClock().time; }
HoleCache::SmokeView VolumeEffects(void* volume, const QueryFrame& query, SmokeKey& key)
{
    if (!query.effects) return {};
    float startTime = 0;
    auto* entity = reinterpret_cast<CEntityInstance*>(static_cast<char*>(volume) - g_bindings.config.volumeOffset);
    auto* identity = entity->m_pEntity;
    if (!identity)
    {
        Fault("invalid smoke volume");
        return {};
    }
    key.handle = identity->GetRefEHandle().ToInt();
    std::memcpy(&key.effectTick, reinterpret_cast<const char*>(entity) + g_bindings.fields.smokeTick, sizeof(key.effectTick));
    std::memcpy(&startTime, static_cast<const char*>(volume) + g_bindings.config.volumeTimeOffset, sizeof(startTime));
    if (key.handle == 0xffffffffu || !std::isfinite(startTime))
    {
        Fault("invalid smoke volume");
        return {};
    }
    return HoleCache::ForSmokeView(*query.effects, key, startTime, query.now);
}
KHook::Return<float> HookedLine(const float* from, const float* to, float* output)
{
    auto* frame = g_query;
    if (!frame) return { KHook::Action::Ignore };
    if (frame->state != QueryFrame::State::Waiting || output != frame->output || from != frame->from || to != frame->to)
    {
        QueryScope foreign(nullptr);
        return g_lineDetour.Continue(from, to, output);
    }
    // Strip the private query marker.
    frame->state = QueryFrame::State::Inside;
    const auto result = g_lineDetour.Continue(from, to, static_cast<float*>(nullptr));
    frame->state = QueryFrame::State::Returned;
    return result;
}
KHook::Return<void> HookedTraversal(void* volume, const Vec3* from, const Vec3* to, void* container)
{
    if (!g_query || g_query->state != QueryFrame::State::Inside || static_cast<const void*>(from) != g_query->from ||
        static_cast<const void*>(to) != g_query->to)
        return { KHook::Action::Ignore };
    NativeDensityVisitor visitor;
    if (!visitor.Bind(container, g_bindings.visitor, volume))
    {
        Fault("unexpected density visitor");
        return { KHook::Action::Ignore };
    }
    const QueryFrame& query = *g_query;
    QueryScope scope(nullptr);
    const auto traverse = [&](auto& visit) {
        std::function<bool(const Vec3&, std::uint32_t)> cells = std::ref(visit);
        return g_traversalDetour.Continue(volume, from, to, &cells);
    };
    if (query.sampling == Sampling::NativeHe)
    {
        SmokeKey key;
        const auto effects = VolumeEffects(volume, query, key);
        if (g_fault || effects.Empty()) return g_traversalDetour.Continue(volume, from, to, container);
        auto visit = [&](const Vec3& center, std::uint32_t cell) {
            if (query.generation != g_holes.Generation()) return false;
            return visitor.AccumulateHe(center, cell, HoleCache::HeFactor(center, effects));
        };
        return traverse(visit);
    }
    std::optional<smoke_effects::EdgeSampler> grid;
    HoleCache::SmokeView effects;
    std::optional<smoke_effects::GeometryCache::View> cache;
    auto visit = [&](const Vec3& center, std::uint32_t cell) {
        if (query.generation != g_holes.Generation()) return false;
        if (!grid)
        {
            Vec3 origin;
            std::memcpy(&origin, static_cast<const char*>(volume) + g_bindings.config.volumeOriginOffset, sizeof(origin));
            if (!IsFinite(origin))
            {
                Fault("invalid smoke origin");
                return false;
            }
            grid.emplace(*from, *to, origin);
            SmokeKey key;
            effects = VolumeEffects(volume, query, key);
            if (g_fault) return false;
            if (!effects.Empty() && g_cacheEnabled && g_geometry.ShouldCache(effects, key, query.now, query.generation))
                cache.emplace(g_geometry.Bind(effects, key, query.now, query.generation));
        }
        const float sum = visitor.Sum(); // The native sampler borrows this accumulator.
        visitor.Sum() = sum + grid->Cell(center, cell, [&](Vec3 p, std::uint32_t index) {
            float density = visitor.Sample(p, index);
            if (!effects.Empty())
            {
                const auto geometry = cache ? cache->Sample(p, index) : smoke_effects::PrepareGeometry(p, effects);
                density = smoke_effects::EvaluateGeometry(geometry, p, density, g_bindings.bullets.pointDensity, volume);
            }
            if (!std::isfinite(density) || density < 0) Fault("invalid voxel density");
            return density;
        });
        return true;
    };
    return traverse(visit);
}
const HoleCache::Snapshot& EffectsAt(float now, std::uint64_t generation)
{
    if (now != g_effectsTime || generation != g_effectsGeneration)
    {
        g_effects = g_holes.Prepare(now);
        if (!smoke_capture::BulletsEnabled()) g_effects.bulletCount = 0;
        g_effectsTime = now;
        g_effectsGeneration = generation;
    }
    return g_effects;
}
float QueryDensity(const float* start, const float* end, Sampling sampling, float* raw)
{
    if (!MainThread() || !Ready() || !start || !end) return std::numeric_limits<float>::quiet_NaN();
    Vec3 from, to;
    std::memcpy(&from, start, sizeof(from));
    std::memcpy(&to, end, sizeof(to));
    if (!IsFinite(from) || !IsFinite(to)) return std::numeric_limits<float>::quiet_NaN();
    if (!*g_bindings.smokeListHead)
    {
        if (raw) *raw = 0;
        return 0;
    }
    const float now = Now();
    if (!std::isfinite(now)) return std::numeric_limits<float>::quiet_NaN();
    const auto generation = g_holes.Generation();
    const auto query = [&](QueryFrame* frame) {
        QueryScope scope(frame);
        const float result = g_bindings.density(&from.x, &to.x, frame ? frame->output : nullptr);
        return g_fault || generation != g_holes.Generation() || (frame && frame->state != QueryFrame::State::Returned) ||
                       !std::isfinite(result) || result < 0.0F
                   ? std::numeric_limits<float>::quiet_NaN()
                   : result;
    };
    if (raw)
    {
        *raw = query(nullptr);
        if (!std::isfinite(*raw) || (sampling == Sampling::NativeHe && *raw == 0)) return *raw;
    }
    const auto& effects = EffectsAt(now, generation);
    HoleCache::PreparedView candidates = effects;
    if (sampling == Sampling::NativeHe) candidates.bullets = {};
    std::optional<HoleCache::Snapshot> snapshot;
    if (HoleCache::MayAffectRay(from, to, candidates))
    {
        snapshot.emplace(effects);
        snapshot->bulletCount = candidates.bullets.size();
    }
    else if (sampling == Sampling::NativeHe) return *raw;
    QueryFrame frame{ snapshot ? &*snapshot : nullptr, now, generation, &from.x, &to.x, sampling };
    return query(&frame);
}
} // namespace

float InterpolatedDensity(const float* from, const float* to, float* raw) { return QueryDensity(from, to, Sampling::Interpolated, raw); }
float HeOnlyDensity(const float* from, const float* to, float& raw) { return QueryDensity(from, to, Sampling::NativeHe, &raw); }

bool Install(const nlohmann::json& data, const cs2_sdk::modules::ModuleInfo& server, void*& visibilityTarget, char* error, size_t maxLength)
{
    if (!smoke_bindings::Resolve(data, server, g_bindings, error, maxLength)) return false;
    g_serverThread = std::this_thread::get_id();
    g_clockOwner = nullptr;
    g_lastTime = -1;
    g_fault = nullptr;
    g_faultReported = false;
    smoke_capture::Initialize(g_bindings, { &MainThread, &HasFault, &Fault, &ReadClock });
    g_geometry.Reset();
    if (!smoke_capture::CreateEventHooks() || !g_traversalDetour.Prepare(g_bindings.traverse, &HookedTraversal) ||
        !g_lineDetour.Prepare(reinterpret_cast<void*>(g_bindings.density), &HookedLine) || !smoke_capture::CreateSourceHooks() ||
        !smoke_capture::EnableObservers() || !g_traversalDetour.Enable() || !g_lineDetour.Enable() || !smoke_capture::EnableHeEmitter())
    {
        Remove();
        if (error && maxLength) std::snprintf(error, maxLength, "failed to install smoke effect hooks");
        return false;
    }
    g_bulletError[0] = '\0';
    if (smoke_bindings::ResolveBullets(data, server, g_bindings.bullets, g_bulletError, sizeof(g_bulletError)) && !smoke_capture::InstallBulletHooks())
        std::snprintf(g_bulletError, sizeof(g_bulletError), "failed to install pellet hooks");
    if (*g_bulletError) BV_LOG_WARN("Bullet holes unavailable: %s", g_bulletError);
    visibilityTarget = g_bindings.visibility;
    g_ready = true;
    return true;
}
void Remove()
{
    g_ready = false;
    smoke_capture::RemoveEventHooks();
    g_lineDetour.Remove();
    g_traversalDetour.Remove();
    smoke_capture::RemoveSourceHooks();
    g_bindings = {};
    g_clockOwner = nullptr;
    g_query = nullptr;
    smoke_capture::Clear();
    g_geometry.Reset();
}

bool Ready() { return g_ready && !g_fault; }
bool ListResolved() { return g_bindings.smokeListHead != nullptr; }
const char* Status()
{
    if (const char* fault = g_fault.load()) return fault;
    return g_ready ? "filtered-voxel" : "unavailable";
}
std::pair<int, int> ActiveEffectCounts()
{
    if (!MainThread() || !g_ready) return {};
    const float now = Now();
    const auto& effects = EffectsAt(now, g_holes.Generation());
    return { static_cast<int>(effects.heCount), static_cast<int>(effects.bulletCount) };
}
void EnableBullets(bool enabled)
{
    smoke_capture::EnableBullets(enabled);
    g_effectsTime = std::numeric_limits<float>::quiet_NaN();
    g_geometry.Reset();
}
bool BulletsEnabled() { return smoke_capture::BulletsEnabled(); }
const char* BulletError() { return !Ready() ? Status() : *g_bulletError ? g_bulletError : nullptr; }
void EnableGeometryCache(bool enabled)
{
    g_cacheEnabled = enabled;
    g_geometry.Reset();
}
bool GeometryCacheEnabled() { return g_cacheEnabled; }
uint64_t CacheHits() { return g_geometry.Hits(); }
uint64_t CacheMisses() { return g_geometry.Misses(); }
} // namespace cs2bv::smoke_density
