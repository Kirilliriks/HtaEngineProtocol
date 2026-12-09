// EngineTypesLayout.h
//
// A checksum of the engine types' layout (generate_engine_types.py: layout_hash). An extension compiles the
// layout in through the SDK and engine-protocol.dll has its own: the SDK refuses to start an extension whose
// checksum is not the running engine-protocol.dll's (EngineProtocolApi::engineTypesHash), as its fields would
// be read at other offsets.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include <cstdint>

namespace EngineTypes
{
    inline constexpr std::uint32_t layoutHash = 0x87634F89;
}
