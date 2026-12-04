// GameDataOverrideSystem.cpp

#include "objects/GameDataOverrideSystem.h"
#include "tools/PathText.h"

#include "EngineProtocol.h"
#include "logging/Log.h"
#include "objects/EngineFileSystem.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

namespace
{
    std::string ReadWholeFile(const std::filesystem::path& file)
    {
        std::ifstream in(file, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }

    // The console variable the interface reads its frames from, as config.cfg sets it, else its default.
    std::string GetGameFramesFile()
    {
        constexpr std::string_view Key = "ui_pathToFrames=\"";
        const std::string config = ReadWholeFile(EngineProtocol::GetGameDirectory() / "data" / "config.cfg");
        const std::size_t at = config.find(Key);
        const std::size_t end = at != std::string::npos ? config.find('"', at + Key.size()) : std::string::npos;
        return end != std::string::npos ? config.substr(at + Key.size(), end - at - Key.size())
                                        : std::string("data\\if\\frames\\frames.xml");
    }

    // What additions holds in that section goes to the end of the same section of text.
    bool AddSection(std::string& text, const std::string& additions, const std::string& section)
    {
        const std::string open = "<" + section + ">";
        const std::string close = "</" + section + ">";
        const std::size_t from = additions.find(open);
        const std::size_t to = additions.find(close);
        const std::size_t into = text.rfind(close);
        if (from == std::string::npos || to == std::string::npos)
        {
            return true;  // nothing of that kind
        }
        if (into == std::string::npos)
        {
            return false;
        }
        text.insert(into, additions.substr(from + open.size(), to - from - open.size()));
        return true;
    }
}

bool GameDataOverrideSystem::AddFrames()
{
    const std::filesystem::path folder = EngineProtocol::GetDataDirectory() / FramesFolderName;
    const std::string gameFile = GetGameFramesFile();
    const std::filesystem::path name = std::filesystem::path(gameFile).filename();
    std::error_code error;
    if (!std::filesystem::exists(folder / name, error))
    {
        return false;
    }
    // Onto the file the game reads its frames from: another extension's merged file when one redirected it already
    // (each extension redirects the game's file to its own merged copy, so a copy made of the game's own file would
    // drop the other extension's frames).
    const std::string redirected = EngineFileSystem::GetRedirect(gameFile.c_str());
    std::string text = ReadWholeFile(redirected.empty() ? EngineProtocol::GetGameDirectory() / gameFile
                                                        : std::filesystem::path(redirected));
    const std::string additions = ReadWholeFile(folder / name);
    if (text.empty() || additions.empty() || !AddSection(text, additions, "Backgrounds") ||
        !AddSection(text, additions, "Frames") || !AddSection(text, additions, "Panes"))
    {
        Log::Write("override: the frames of {} NOT added to {}", PathText(folder / name), gameFile);
        return false;
    }
    const std::filesystem::path merged = folder / (L"merged_" + name.native());
    {
        std::ofstream out(merged, std::ios::binary | std::ios::trunc);
        out << text;
        if (!out)
        {
            Log::Write("override: {} not written", PathText(merged));
            return false;
        }
    }
    // By its full path: the engine's index of files by relative name was made before this start's write, so on
    // the first start the file does not open by such a name and the game's own frames are read instead.
    const std::filesystem::path absolute = std::filesystem::absolute(merged, error);
    const std::string replacement = error ? std::string() : PathAnsi(absolute);
    if (replacement.empty() || !EngineFileSystem::Redirect(gameFile.c_str(), replacement.c_str()))
    {
        // (also a game folder with a character outside the ANSI code page: the engine takes no such path)
        Log::Write("override: {} NOT replaced by {}", gameFile, PathText(merged));
        return false;
    }
    replacedNames.push_back(gameFile);
    Log::Write("override: the frames of {} added to {}", PathText(folder / name), gameFile);
    return true;
}

int GameDataOverrideSystem::Apply()
{
    AddFrames();
    std::error_code error;
    if (std::filesystem::is_directory(EngineProtocol::GetDataDirectory() / TextFolderName, error))
    {
        if (EngineProtocol::GetApi().AddExtensionTextFolder(EngineProtocol::GetSelf(), TextFolderName) != 0)
        {
            Log::Write("override: the game's texts of {} replaced", TextFolderName);
        }
        else
        {
            Log::Write("override: the texts of {} NOT added (no en.xml?)", TextFolderName);
        }
    }
    const std::filesystem::path folder = EngineProtocol::GetDataDirectory() / FolderName / DataFolderName;
    if (!std::filesystem::is_directory(folder, error))
    {
        return 0;
    }
    const std::filesystem::path& gameDirectory = EngineProtocol::GetGameDirectory();
    int count = 0;
    for (auto entry = std::filesystem::recursive_directory_iterator(folder, error);
         !error && entry != std::filesystem::recursive_directory_iterator(); entry.increment(error))
    {
        if (!entry->is_regular_file(error))
        {
            continue;
        }
        const std::string name = PathAnsi(std::filesystem::path("data") / entry->path().lexically_relative(folder));
        // the engine opens files by paths from the game folder
        std::filesystem::path replacement = entry->path().lexically_relative(gameDirectory);
        if (replacement.empty())
        {
            replacement = entry->path();
        }
        const std::string replacementName = PathAnsi(replacement);
        if (name.empty() || replacementName.empty() || !EngineFileSystem::Redirect(name.c_str(), replacementName.c_str()))
        {
            Log::Write("override: {} NOT replaced by {}", PathText(entry->path().lexically_relative(folder)),
                       PathText(replacement));
            continue;
        }
        replacedNames.push_back(name);
        Log::Write("override: {} replaced by {}", name, replacementName);
        ++count;
    }
    if (error)
    {
        Log::Write("override: {} not read to its end: {}", PathText(folder), error.message());
    }
    return count;
}

void GameDataOverrideSystem::Remove()
{
    for (const std::string& name : replacedNames)
    {
        EngineFileSystem::RemoveRedirect(name.c_str());
    }
    replacedNames.clear();
}
