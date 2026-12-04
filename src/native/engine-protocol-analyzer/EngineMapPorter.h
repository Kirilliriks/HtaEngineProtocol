// EngineMapPorter.h
//
// Makes an engine data file for another build of hta.exe from a done one (header done = true):
// the same file, its comments and layout kept, with every address, code signature and verified
// value set to what CodeMatcher found in the other build. The header names the other build
// (game-version, language, distribution, executable-sha256) and done = false: EngineProtocol
// skips the file until a person has checked it.
//  - Modules: hta.exe, and the game's DLL a section names (module = "dxrender9.dll"), whose
//    values are offsets from the DLL's image base; each DLL is taken from the folder of each
//    hta.exe and compared with its other build like hta.exe.
//  - Functions ({ address, code }): moved to their match, code = the bytes there (a hook's and a
//    test patch's: whole instructions).
//  - Addresses (a number inside the module): moved to where the matched code names them.
//  - Values ({ value, in = "section.key" }: a constant or offset some instruction of that
//    function holds): read from the same instructions of the function's match. A plain number
//    that is no address has nothing to be checked against: "not verified".
//  - Comments: an address in one is translated like an address value.
// Each value that is not certain gets "# CHECK: why" at the end of its line.

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

struct EngineMapPortRequest
{
    std::filesystem::path sourceMap;         // a done engine data file
    std::filesystem::path sourceExecutable;  // the hta.exe it maps (its DLLs next to it)
    std::filesystem::path targetExecutable;  // the other build (its DLLs next to it)
    std::string version;                     // the other build's game-version
    std::string language;                    // empty: the source map's
    std::string distribution;                // empty: the source map's
};

struct EngineMapPortResult
{
    std::filesystem::path file;       // hta-<language>-<distribution>-<version>.toml next to the source map
    std::vector<std::string> report;  // what was found, for the console
};

// Nothing (error: why) when the source map is not done or does not belong to its executable and
// DLLs, a module cannot be read, or the new file exists already (it may hold a person's checks).
std::optional<EngineMapPortResult> PortEngineMap(const EngineMapPortRequest& request, std::string& error);
