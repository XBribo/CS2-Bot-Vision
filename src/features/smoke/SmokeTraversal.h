#pragma once
#include "SmokeEffects.h"
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cs2bv::smoke_effects {
using Traversal = void (*)(void*, const Vec3*, const Vec3*, void*);
using CellInvoke = bool (*)(void*, const Vec3*, const std::uint32_t*);
struct CellContext
{
    bool* found;
    float* sum;
    Vec3** closest;
    void* volume;
};
static_assert(sizeof(void*) == 8 && sizeof(CellContext) == 0x20);
static_assert(offsetof(CellContext, sum) == 8 && offsetof(CellContext, volume) == 0x18);

// The capture is borrowed only for a synchronous density-only query.
class NativeDensityVisitor
{
  public:
    bool Bind(void* container, const void* identity, void* volume)
    {
#ifdef _WIN32
        std::memcpy(&self_, static_cast<char*>(container) + 0x38, sizeof(self_));
        if (!self_) return false;
        const void* table;
        std::memcpy(&table, self_, sizeof(table));
        if (table != identity) return false;
        context_ = reinterpret_cast<CellContext*>(static_cast<char*>(self_) + 8);
        std::memcpy(&invoke_, static_cast<const char*>(table) + 0x10, sizeof(invoke_));
#else
        self_ = container;
        std::memcpy(&invoke_, static_cast<char*>(container) + 0x18, sizeof(invoke_));
        if (reinterpret_cast<const void*>(invoke_) != identity) return false;
        std::memcpy(&context_, container, sizeof(context_));
#endif
        return context_ && context_->volume == volume && context_->sum && context_->closest && !*context_->closest && invoke_;
    }
    float& Sum() const { return *context_->sum; }
    bool AccumulateHe(const Vec3& center, std::uint32_t cell, float factor) const
    {
        if (factor == 1) return invoke_(self_, &center, &cell);
        const float before = Sum();
        Sum() = 0;
        const bool keepGoing = invoke_(self_, &center, &cell);
        Sum() = before + HoleCache::HeContribution(Sum(), factor);
        return keepGoing;
    }
    float Sample(Vec3 center, std::uint32_t cell) const
    {
        Sum() = 0;
        invoke_(self_, &center, &cell);
        return Sum();
    }

  private:
    void* self_ = nullptr;
    CellContext* context_ = nullptr;
    CellInvoke invoke_ = nullptr;
};
} // namespace cs2bv::smoke_effects
