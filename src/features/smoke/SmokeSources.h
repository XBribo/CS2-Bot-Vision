#pragma once
#include "SmokeEffects.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace cs2bv::smoke_effects {
// Sources store packed XYZ and simulation feedback.
struct SmokeSource
{
    std::uint32_t cell;
    float feedback;
};
static_assert(sizeof(SmokeSource) == 8);

inline bool SourceCenter(Vec3 origin, SmokeSource source, Vec3& center)
{
    const auto x = source.cell & 255, y = (source.cell >> 8) & 255, z = (source.cell >> 16) & 255;
    if (x >= 32 || y >= 32 || z >= 32) return false;
    center = { origin.x + (static_cast<float>(x) - 16) * 20 + 10, origin.y + (static_cast<float>(y) - 16) * 20 + 10,
               origin.z + (static_cast<float>(z) - 16) * 20 + 10 };
    return IsFinite(center);
}

// Captured once when the volume becomes ready. HE admission only needs its initial source centers.
class SmokeSources
{
  public:
    void Reserve(std::size_t count) { points_.reserve(count); }
    void Add(Vec3 center)
    {
        if (points_.empty()) minimum_ = maximum_ = center;
        else
        {
            minimum_ = { std::min(minimum_.x, center.x), std::min(minimum_.y, center.y), std::min(minimum_.z, center.z) };
            maximum_ = { std::max(maximum_.x, center.x), std::max(maximum_.y, center.y), std::max(maximum_.z, center.z) };
        }
        points_.push_back(center);
    }

    template <typename Trace> bool AdmitsHe(Vec3 blast, Trace&& reachable) const
    {
        if (points_.empty()) return false;
        constexpr float rangeSquared = 256.0f * 256.0f;
        const float dx = blast.x - std::clamp(blast.x, minimum_.x, maximum_.x);
        const float dy = blast.y - std::clamp(blast.y, minimum_.y, maximum_.y);
        const float dz = blast.z - std::clamp(blast.z, minimum_.z, maximum_.z);
        if (dx * dx + dy * dy + dz * dz >= rangeSquared) return false;
        for (const auto source : points_)
        {
            const float x = blast.x - source.x, y = blast.y - source.y, z = blast.z - source.z;
            if (x * x + y * y + z * z < rangeSquared && reachable(blast, source)) return true;
        }
        return false;
    }

  private:
    std::vector<Vec3> points_;
    Vec3 minimum_{}, maximum_{};
};
} // namespace cs2bv::smoke_effects
