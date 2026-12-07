#pragma once
#include "SmokeEffects.h"

namespace cs2bv::smoke_effects {
inline bool BlocksSight(float density, float threshold) { return density > 0 && density >= threshold; }

struct GridRay
{
    double start[3], delta[3];
    GridRay(Vec3 from, Vec3 to)
        : start{ from.x, from.y, from.z }, delta{ double(to.x) - from.x, double(to.y) - from.y, double(to.z) - from.z }
    {
    }
    bool Clip(Vec3 center, double half, double& enter, double& exit) const
    {
        const double c[]{ center.x, center.y, center.z };
        enter = 0;
        exit = 1;
        for (int i = 0; i < 3; ++i)
        {
            const double offset = start[i] - c[i];
            if (delta[i] == 0)
            {
                if (std::abs(offset) > half) return false;
                continue;
            }
            const double a = (-half - offset) / delta[i], b = (half - offset) / delta[i];
            enter = std::max(enter, std::min(a, b));
            exit = std::min(exit, std::max(a, b));
            if (enter > exit) return false;
        }
        return true;
    }
};

inline constexpr auto MortonAxis = [] {
    std::array<unsigned, 32> axis{};
    for (unsigned i = 0; i < axis.size(); ++i)
        for (unsigned bit = 0; bit < 5; ++bit) axis[i] |= ((i >> bit) & 1u) << (3 * bit);
    return axis;
}();

// One entry per corner parity, local to this traversal.
class EdgeSampler
{
    struct Corner { int key = -1; float density = 0; };
    std::array<Corner, 8> corners_{};
    GridRay ray_;
    Vec3 origin_;

  public:
    EdgeSampler(Vec3 from, Vec3 to, Vec3 origin) : ray_(from, to), origin_(origin) {}

    template<class Sample> float Cell(Vec3 center, unsigned nativeCell, Sample&& sample)
    {
        double enter, exit;
        if (!ray_.Clip(center, 10, enter, exit)) return sample(center, nativeCell);
        const double t = (enter + exit) * .5;
        const double origin[]{ origin_.x, origin_.y, origin_.z };
        int base[3];
        float f[3];
        for (int i = 0; i < 3; ++i)
        {
            const double grid = std::clamp((ray_.start[i] - origin[i]) + t * ray_.delta[i], -320.0, 320.0) / 20 + 15.5;
            base[i] = static_cast<int>(std::floor(grid));
            f[i] = static_cast<float>(grid - base[i]);
        }
        const auto corner = [&](int x, int y, int z) {
            if (static_cast<unsigned>(x | y | z) >= 32) return 0.0f;
            const int key = MortonAxis[x] | (MortonAxis[y] << 1) | (MortonAxis[z] << 2);
            auto& entry = corners_[key & 7];
            if (entry.key != key)
                entry = { key, sample(Vec3{ origin_.x + x * 20 - 310, origin_.y + y * 20 - 310, origin_.z + z * 20 - 310 }, key) };
            return entry.density;
        };
        const auto row = [&](int y, int z) {
            const float a = corner(base[0], y, z);
            return f[0] == 0 ? a : std::lerp(a, corner(base[0] + 1, y, z), f[0]);
        };
        const auto plane = [&](int z) {
            const float a = row(base[1], z);
            return f[1] == 0 ? a : std::lerp(a, row(base[1] + 1, z), f[1]);
        };
        const float a = plane(base[2]);
        return f[2] == 0 ? a : std::lerp(a, plane(base[2] + 1), f[2]);
    }
};
} // namespace cs2bv::smoke_effects
