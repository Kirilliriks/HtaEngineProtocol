// engine-protocol-analyzer: makes an engine data file for another build of hta.exe from a done
// one (EngineMapPorter, CodeMatcher).
//
//   engine-protocol-analyzer <done map.toml> <its hta.exe> <other hta.exe> <other version>
//                            [<language> [<distribution>]]
//
// The new file, hta-<language>-<distribution>-<version>.toml (language and distribution: the done
// map's unless given), is written next to the done map with done = false in its header.

#include "EngineMapPorter.h"

#include <iostream>

int main(int argc, char* argv[])
{
    if (argc < 5 || argc > 7)
    {
        std::cerr << "Makes an engine data file for another build of hta.exe from a done one.\n"
                     "Usage: engine-protocol-analyzer <done map.toml> <its hta.exe> <other hta.exe> <other version>\n"
                     "                                [<language> [<distribution>]]\n"
                     "Example: engine-protocol-analyzer hta-en-steam-1.03.toml game\\hta.exe old\\hta.exe 1.02\n";
        return 2;
    }
    EngineMapPortRequest request;
    request.sourceMap = argv[1];
    request.sourceExecutable = argv[2];
    request.targetExecutable = argv[3];
    request.version = argv[4];
    request.language = argc > 5 ? argv[5] : "";
    request.distribution = argc > 6 ? argv[6] : "";

    std::string error;
    const std::optional<EngineMapPortResult> result = PortEngineMap(request, error);
    if (!result)
    {
        std::cerr << "engine-protocol-analyzer: " << error << '\n';
        return 1;
    }
    for (const std::string& line : result->report)
    {
        std::cout << line << '\n';
    }
    return 0;
}
