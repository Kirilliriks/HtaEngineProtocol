// EngineApplication.h
//
// The SDK's way to the game's application object (CMiracle3d). The SDK is compiled into an extension, which has no
// table of the running build's global addresses (only engine-protocol.dll has it: hta::CMiracle3d::Instance()), so it
// reads the object's global through the address engine-protocol.dll hands every extension.

#pragma once

#include "EngineProtocol.h"
#include "objects/EngineMemory.h"
#include "truxx/game/CMiracle3d.h"

#include <cstdint>

namespace EngineApplication
{
    // The application object; null before the game made it.
    inline hta::CMiracle3d* Get()
    {
        const auto application = EngineMemory::Read<std::uintptr_t>(EngineProtocol::GetLayouts().applicationVariable);
        return application != 0 ? hta::CMiracle3d::At(application) : nullptr;
    }
}
