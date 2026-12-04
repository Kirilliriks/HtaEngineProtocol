// Texts.h
//
// The game's texts: one table of id -> text (UiStrings, the application's) for the whole game,
// filled from the string files data\if\strings\*.xml (<string id="..." value="..."/>,
// windows-1251), one language per install. The scripts show a text by its id (AddFadingMsgId),
// the windows' layouts replace a caption's "^id^" by its text.
//
// An extension's own texts go into the same table, from its folder
// data\extensions\<name>\text: en.xml first (every id), then the language's file (e.g. ru.xml),
// whose ids replace en.xml's; an id missing there keeps its English text. The language is the
// game's own (the language of its texts), unless the extension asks for one. The files are read
// by the game's own loader (UiStrings::LoadFile), once the game has its texts (the application
// resets the table while it starts): before the first text is looked up or the first window is
// made from a layout file. The game reads some of its own files later (with the first level), and
// a later file's id replaces an earlier one's text: LoadFile is patched to read the extensions'
// files again after each of the game's, so an extension's text of a game id (an override) stays.

#pragma once

#include <filesystem>
#include <string>

namespace Engine
{
    class Texts
    {
    public:
        Texts() = delete;

        // folder: the extension's text folder relative to the game folder ("data\extensions\
        // <name>\text"); language: "en", "ru", ...; empty: the game's. Read now or, before the game
        // has its texts, at the first text use. False when folder has no en.xml.
        static bool AddExtensionTexts(const std::filesystem::path& gameDirectory, const std::string& folder,
                                      const std::string& language);

        // The text of id; null when the table has no such id. The engine's text: copy it.
        // Game thread.
        static const char* Find(const char* id);

        // "ru" when the game's texts are Russian, else "en".
        static const char* GetGameLanguage();

        // Reads the extensions' texts that wait for the game's texts, when the game has them.
        // Before every text use (Find, a window made from a layout file). Game thread.
        static void LoadWaiting();

    private:
        static const char* FindInTable(const char* id);
    };
}
