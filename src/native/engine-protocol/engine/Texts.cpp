// Texts.cpp

#include "engine/Texts.h"

#include "truxx/engine/ui/UiStringNode.h"

#include "protocol/Protocol.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"

#include <algorithm>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace Engine
{
    namespace
    {
        using LoadFileFunction = int(__fastcall*)(std::uintptr_t uiStrings, std::uintptr_t unused,
                                                  const EngineStringArgument* path);
        using LowerBoundFunction = std::uintptr_t(__fastcall*)(std::uintptr_t map, std::uintptr_t unused,
                                                               const EngineStringArgument* key);
        using KeyLessFunction = bool(__fastcall*)(const EngineStringArgument* a, std::uintptr_t b);

        // An id of data\if\strings\uiEditStrings.xml, which the application loads while it starts:
        // there once the game has its texts, and its text tells their language.
        constexpr const char* GameTextsId = "New Game";

        constexpr const char* DefaultLanguage = "en";

        struct WaitingTexts
        {
            std::string folder;    // relative to the game folder
            std::string language;  // empty: the game's
            std::vector<std::string> languageFiles;  // the languages it has a file of
        };

        std::vector<WaitingTexts> waiting;

        const Protocol::UiStrings& Layout()
        {
            return Protocol::Get().uiStrings;
        }

        std::uintptr_t GetTable()
        {
            return EngineMemory::Read<std::uintptr_t>(Layout().variable);
        }

        // Russian in windows-1251: 0xC0..0xFF, 0xA8 / 0xB8 (Yo).
        bool HasCyrillic(const char* text)
        {
            for (const char* character = text; *character != '\0'; ++character)
            {
                const auto byte = static_cast<unsigned char>(*character);
                if (byte >= 0xC0 || byte == 0xA8 || byte == 0xB8)
                {
                    return true;
                }
            }
            return false;
        }

        std::vector<std::string> loadedFiles;         // the extensions' files read into the table, in order
        LoadFileFunction originalLoadFile = nullptr;  // LoadFile as the game has it (set once patched)

        bool LoadFile(std::uintptr_t table, const std::string& file)
        {
            const EngineStringArgument path{file.c_str()};
            const LoadFileFunction load = originalLoadFile != nullptr
                                              ? originalLoadFile
                                              : reinterpret_cast<LoadFileFunction>(Protocol::Get().hooks.uiStringsLoadFile.address);
            return load(table, 0, &path) != 0;
        }

        // The game reads string files later too (those of loadType AT_FIRST_LEVEL_START only with the
        // first level, ClansDiz.xml among them), and a later file's id replaces an earlier one's text:
        // after each of the game's own files, the extensions' files are read again, theirs on top.
        // The extensions' own reads go to the original, not through here.
        int __fastcall LoadFileHook(std::uintptr_t table, std::uintptr_t unused, const EngineStringArgument* path)
        {
            const int result = originalLoadFile(table, unused, path);
            if (table == GetTable())
            {
                for (const std::string& file : loadedFiles)
                {
                    LoadFile(table, file);
                }
                Texts::LoadWaiting();
            }
            return result;
        }
    }

    bool Texts::AddExtensionTexts(const std::filesystem::path& gameDirectory, const std::string& folder,
                                  const std::string& language)
    {
        std::error_code error;
        if (!std::filesystem::exists(gameDirectory / folder / (std::string(DefaultLanguage) + ".xml"), error))
        {
            Log::Write("texts: no {}\\{}.xml", folder, DefaultLanguage);
            return false;
        }
        WaitingTexts texts{folder, language, {}};
        for (const std::filesystem::directory_entry& entry :
             std::filesystem::directory_iterator(gameDirectory / folder, error))
        {
            if (entry.path().extension() == ".xml")
            {
                // UTF-8: path::string() throws for a character outside the ANSI code page; a language's
                // name is ASCII, so another name never matches one
                const std::u8string stem = entry.path().stem().u8string();
                texts.languageFiles.emplace_back(stem.begin(), stem.end());
            }
        }
        waiting.push_back(std::move(texts));
        if (originalLoadFile == nullptr)
        {
            std::string errorMessage;
            if (!CodePatcher::Install(Protocol::Get().hooks.uiStringsLoadFile, &LoadFileHook, originalLoadFile,
                                      errorMessage))
            {
                Log::Write("texts: a game text file read later may replace the extensions' texts of its ids: {}",
                           errorMessage);
            }
        }
        LoadWaiting();
        return true;
    }

    void Texts::LoadWaiting()
    {
        if (waiting.empty())
        {
            return;
        }
        const std::uintptr_t table = GetTable();
        if (table == 0 || FindInTable(GameTextsId) == nullptr)
        {
            return;  // the game has no texts yet (the application resets the table while it starts)
        }
        const std::string gameLanguage = GetGameLanguage();
        for (const WaitingTexts& texts : waiting)
        {
            const std::string language = texts.language.empty() ? gameLanguage : texts.language;
            const std::string defaultFile = texts.folder + "\\" + DefaultLanguage + ".xml";
            bool loaded = LoadFile(table, defaultFile);
            loadedFiles.push_back(defaultFile);
            if (language != DefaultLanguage)
            {
                if (std::find(texts.languageFiles.begin(), texts.languageFiles.end(), language) ==
                    texts.languageFiles.end())
                {
                    Log::Write("texts: {} has no {}.xml, its texts stay English", texts.folder, language);
                }
                else
                {
                    const std::string languageFile = texts.folder + "\\" + language + ".xml";
                    loaded = LoadFile(table, languageFile) && loaded;
                    loadedFiles.push_back(languageFile);
                }
            }
            Log::Write("texts: {} read ({}){}", texts.folder, language, loaded ? "" : ", not every file");
        }
        waiting.clear();
    }

    const char* Texts::Find(const char* id)
    {
        if (id == nullptr)
        {
            return nullptr;
        }
        LoadWaiting();
        return FindInTable(id);
    }

    const char* Texts::FindInTable(const char* id)
    {
        const std::uintptr_t table = GetTable();
        if (table == 0)
        {
            return nullptr;
        }
        const Protocol::UiStrings& layout = Layout();
        const std::uintptr_t map = table + layout.mapOffset;
        const EngineStringArgument key{id};
        const hta::UiStringNode* const node = hta::UiStringNode::At(
            reinterpret_cast<LowerBoundFunction>(layout.mapLowerBound)(map, 0, &key));
        if (hta::IsNil(node) ||
            reinterpret_cast<KeyLessFunction>(layout.mapKeyLess)(&key, reinterpret_cast<std::uintptr_t>(&node->id)))
        {
            return nullptr;
        }
        return node->text != nullptr ? node->text : "";
    }

    const char* Texts::GetGameLanguage()
    {
        const char* const text = FindInTable(GameTextsId);
        return text != nullptr && HasCyrillic(text) ? "ru" : DefaultLanguage;
    }
}
