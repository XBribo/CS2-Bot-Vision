#pragma once // NOLINT(portability-avoid-pragma-once)

#include <cs2_sdk/memory_module.h>

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>

namespace cs2bv::smoke_vision {
inline constexpr int kMaxBots = 64;

bool Install(const nlohmann::json& gamedata, const cs2_sdk::modules::ModuleInfo& serverModule, char* error, size_t maxLength);
void Remove();
bool IsVolumeMode();

int64_t GetHitCount();

int64_t GetBlockedCount();
void SetMode(int mode);
int GetMode();
void SetDensityThreshold(float value);
float GetDensityThreshold();
void ResetSlots();
bool SetBotDensityThreshold(int slot, float value);

// An unset override returns -1.
float GetBotDensityThreshold(int slot);
int GetLastBotSlot();
bool IsVisiblePosHooked();

int64_t GetIsVisiblePosCalls();
unsigned int GetLastControllerHandle();

uint64_t GetLastPawnPointer();
bool AddRevealSlot(int slot);
void RemoveRevealSlot(int slot);
void ClearReveals();

uint64_t GetRevealMask();
unsigned int GetRevealHandle(int slot);
bool IsVisiblePlayerHooked();

} // namespace cs2bv::smoke_vision
