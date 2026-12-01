#include "SmokeSources.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

using namespace cs2bv::smoke_effects;

namespace {
void Check(bool ok, const char* message)
{
    if (ok) return;
    std::fprintf(stderr, "%s\n", message);
    std::exit(EXIT_FAILURE);
}

void SourceAdmission()
{
    Vec3 center;
    Check(SourceCenter({ 100, 200, 300 }, { 0x001f00, 0 }, center) && center.x == -210 && center.y == 510 && center.z == -10,
          "packed source XYZ uses half-cell centers");
    Check(!SourceCenter({}, { 0x002000, 0 }, center), "out-of-grid source coordinate");

    SmokeSources sources;
    int calls = 0;
    const auto clear = [&](Vec3, Vec3) {
        ++calls;
        return true;
    };
    Check(!sources.AdmitsHe({}, clear) && calls == 0, "empty smoke has no reachable source");
    sources.Add({ 310, 10, 10 });
    Check(!sources.AdmitsHe({ 566, 10, 10 }, clear) && calls == 0, "256-unit tangent is excluded");
    Check(sources.AdmitsHe({ std::nextafter(566.0f, 310.0f), 10, 10 }, clear) && calls == 1, "just inside the tangent is included");

    // Compare the bounds shortcut with a linear scan, including exactly which physics traces run and in what order.
    const std::array<Vec3, 5> points{ { { 310, 10, 10 }, { -110, -70, -30 }, { 70, 150, -70 }, { -50, 30, 210 }, { 10, -210, 50 } } };
    for (std::size_t i = 1; i < points.size(); ++i)
        sources.Add(points[i]);
    for (int x = -570; x <= 570; x += 38)
        for (int y = -480; y <= 480; y += 48)
            for (int z = -480; z <= 480; z += 48)
            {
                const Vec3 blast{ float(x), float(y), float(z) };
                std::vector<float> expected, actual;
                bool admitted = false;
                for (const auto point : points)
                {
                    const float dx = point.x - blast.x, dy = point.y - blast.y, dz = point.z - blast.z;
                    if (dx * dx + dy * dy + dz * dz >= 256 * 256) continue;
                    expected.push_back(point.x);
                    if (point.x < 0)
                    {
                        admitted = true;
                        break;
                    }
                }
                const bool result = sources.AdmitsHe(blast, [&](Vec3, Vec3 point) {
                    actual.push_back(point.x);
                    return point.x < 0;
                });
                Check(result == admitted && actual == expected, "HE admission or source trace order differs from linear scan");
            }
}

void VolumeRecovery()
{
    constexpr SmokeKey smoke{ 17, 64 }, reused{ 17, 65 }, adjacent{ 18, 64 };
    HoleCache holes;
    holes.AddHe({}, 2, { smoke });
    const auto frame = holes.Prepare(4.75f);
    const auto view = HoleCache::ForSmokeView(frame, smoke, 1, 4.75f);
    Check(view.heCount == 1, "mature affected smoke admitted");
    Check(HoleCache::ForSmokeView(frame, reused, 1, 4.75f).Empty() && HoleCache::ForSmokeView(frame, adjacent, 1, 4.75f).Empty(),
          "unaffected or reused volume inherits a hole");
    // At this event time a smoke born at 1.75 was only a quarter second old.
    Check(HoleCache::ForSmokeView(frame, smoke, 1.75f, 4.75f).Empty(), "too-young smoke admitted");
    const float recovery = HoleCache::HeFactor({ 220, 0, 0 }, view);
    Check(std::abs(recovery - .7914311f) < .00002f, "radial term plus recovery at age 2.75");
    Check(HoleCache::HeFactor({ 250, 0, 0 }, view) == 1 && HoleCache::HeContribution(.25f, 1) == .25f, "outside hole preserves density");
    Check(HoleCache::HeContribution(0, recovery) == 0, "HE cannot create density in an empty voxel");
    Check(holes.Prepare(1).Empty() && holes.Prepare(7).Empty(), "future and expired records excluded");

    const auto sample = [&](float first, float second) {
        holes.Reset();
        holes.AddHe({ first, 0, 0 }, 10, { smoke });
        holes.AddHe({ second, 0, 0 }, 10, { smoke });
        const auto snapshot = holes.Prepare(10.1f);
        const auto local = HoleCache::ForSmokeView(snapshot, smoke, 1, 10.1f);
        return HoleCache::HeFactor({ 130, 0, 0 }, local);
    };
    Check(sample(0, 200) > .7f && std::abs(sample(200, 0) - .02f) < .00002f, "overlapping HEs preserve upload order");
}
} // namespace

int main()
{
    SourceAdmission();
    VolumeRecovery();
}
