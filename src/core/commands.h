#pragma once // NOLINT(portability-avoid-pragma-once)

class IVEngineServer2;
class ISource2GameClients;
class CCommandContext;

namespace cs2bv::commands {

extern IVEngineServer2* g_engine;
extern ISource2GameClients* g_gameClients;

void PrintToCaller(const CCommandContext& context, const char* fmt, ...);

} // namespace cs2bv::commands
