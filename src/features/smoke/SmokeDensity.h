#pragma once
#include <cs2_sdk/memory_module.h>
#include <nlohmann/json.hpp>
#include <cstdint>
#include <utility>

namespace cs2bv::smoke_density {
bool Install(
    const nlohmann::json& gamedata, const cs2_sdk::modules::ModuleInfo& server, void*& visibilityTarget, char* error, size_t maxLength);
void Remove();
float Density(const float* from, const float* to, bool corrected);
struct HeDensity
{
    float raw, withHe;
};
HeDensity CompareHe(const float* from, const float* to);
bool Ready();
bool ListResolved();
const char* Status();
// Both counts use the same timestamp.
std::pair<int, int> ActiveEffectCounts();
void EnableBullets(bool enabled);
bool BulletsEnabled();
const char* BulletError();
void EnableGeometryCache(bool enabled);
bool GeometryCacheEnabled();
uint64_t CacheHits();
uint64_t CacheMisses();
} // namespace cs2bv::smoke_density
