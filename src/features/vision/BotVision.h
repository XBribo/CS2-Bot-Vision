#pragma once // NOLINT(portability-avoid-pragma-once)

#include <cstddef>
#include <optional>
#include <string>

namespace cs2bv::bot_vision {
bool Install(const std::string& gamedataPath, char* error = nullptr, size_t maxLength = 0);
void Remove();

struct LosResult
{
    float raw, density, threshold;
    bool blocked;
};
std::optional<LosResult> TestLos(const float* from, const float* to, bool heOnly);
} // namespace cs2bv::bot_vision
