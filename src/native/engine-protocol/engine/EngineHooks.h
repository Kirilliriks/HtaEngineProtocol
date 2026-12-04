// EngineHooks.h - which engine class raises which event, and patching it on demand.

#pragma once

#include "EngineProtocolApi.h"

#include <string>

namespace Engine
{
    // Makes sure the engine functions behind eventType are patched (once). False (and why) when
    // they cannot be in this game build.
    bool InstallHooks(EngineProtocolEventType eventType, std::string& errorMessage);
}
