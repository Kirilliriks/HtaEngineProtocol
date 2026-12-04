// ExtensionLoader.h
//
// The extensions: every DLL in data\extensions, loaded in alphabetical order of its file name
// (so an extension's listeners run after those of the extensions before it). A DLL is an
// extension when it exports EngineProtocolExtensionGetInfo / Start / Stop (the SDK's
// ENGINE_PROTOCOL_EXTENSION macro writes them) and was built for this API's major version and
// at most its minor version. Each one gets its folder data\extensions\<name> for its log and
// files. One that is refused or does not start is written to engine-protocol.log; the others
// run without it.

#pragma once

#include "EngineProtocolApi.h"

#include <windows.h>

#include <filesystem>
#include <string>

// What EngineProtocol keeps of a running extension (opaque to the extension itself).
struct EngineProtocolExtension
{
    std::string name;
    std::string version;
    std::wstring dataDirectory;
    HMODULE module = nullptr;
    EngineProtocolExtensionStopFunction stop = nullptr;
};

class ExtensionLoader
{
public:
    ExtensionLoader() = delete;

    // Game's main thread, once.
    static void LoadAll(const std::filesystem::path& extensionsDirectory, const EngineProtocolApi& api);

    // How many extensions started (LoadAll).
    static std::size_t GetCount();

    // Stops them in the reverse order and removes their listeners and tools.
    static void StopAll();
};
