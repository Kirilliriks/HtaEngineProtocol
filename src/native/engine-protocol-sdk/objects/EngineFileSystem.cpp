// EngineFileSystem.cpp

#include "objects/EngineFileSystem.h"

#include "EngineProtocol.h"

bool EngineFileSystem::Redirect(const char* name, const char* replacement)
{
    return EngineProtocol::GetApi().RedirectGameFile(name, replacement) != 0;
}

std::string EngineFileSystem::GetRedirect(const char* name)
{
    char path[1024];  // (the engine opens files by ANSI paths, which are shorter)
    const int length = EngineProtocol::GetApi().GetGameFileRedirect(name, path, static_cast<int>(sizeof(path)));
    return length > 0 && length < static_cast<int>(sizeof(path)) ? std::string(path, static_cast<std::size_t>(length))
                                                                  : std::string();
}
