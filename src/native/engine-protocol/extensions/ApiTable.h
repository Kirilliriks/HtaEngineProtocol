// ApiTable.h - the EngineProtocolApi handed to every extension (and bound by engine-protocol.dll
// itself, so the SDK's objects and Lua code work here too).

#pragma once

#include "EngineProtocolApi.h"
#include "protocol/Protocol.h"

#include <filesystem>
#include <string_view>

class ApiTable
{
public:
    ApiTable() = delete;

    // Fills the table from the running build's data; it lives until the process ends.
    static const EngineProtocolApi& Build(const Protocol& gameData, std::string_view engineProtocolVersion,
                                          const std::filesystem::path& gameDirectory);
};
