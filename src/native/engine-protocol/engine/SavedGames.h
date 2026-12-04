// SavedGames.h
//
// The game's saved games: SaveGame writes the level's objects into <save>\maps\currentmap.xml,
// LoadSavedGame loads one. Both are patched, each only once an extension listens:
//  - GameSavingEvent before a save (objects with the not-saved flag are left out of it) and
//    GameSavedEvent after it,
//  - GameLoadingEvent before a saved game is loaded (its LevelLoadedEvent follows).
// The save window's and the load window's own calls (SavesManager's SaveGame and LoadGame) are
// patched too: SaveGameRequestEvent and LoadGameRequestEvent, each blockable (a co-op client's
// save and load go to its server); SaveAs / LoadGame below do the same without them.
// Both take an argument in eax: they are patched with a CodePatcher::RegisterConvention, so the
// replacements below are __stdcall with that argument first.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class SavedGames
    {
    public:
        SavedGames() = delete;

        static bool InstallSaving(std::string& errorMessage);   // GameSavingEvent, GameSavedEvent
        static bool InstallLoading(std::string& errorMessage);  // GameLoadingEvent
        static bool InstallSaveRequests(std::string& errorMessage);  // SaveGameRequestEvent
        static bool InstallLoadRequests(std::string& errorMessage);  // LoadGameRequestEvent

        // Saves the game into the current profile's saves\<saveName> as the save window does
        // (description: what the save list shows; quick: as the quick save); false when it could
        // not. Game thread, at the start of a frame.
        static bool SaveAs(const char* description, const char* saveName, bool quick);
        // Saves the game as SavesManager::AutoSave does - into the folder the game names for a new autosave of the
        // current profile, as a quick save - with this description; false when it could not. As SaveAs.
        static bool AutoSave(const char* description);
        // Saves the game as the save window does into its empty slot - into the folder the game names for a new save of
        // the current profile, not as a quick save - with this description; false when it could not. As SaveAs.
        static bool SaveNew(const char* description);
        // Deletes the current profile's saved game of that folder name as the load window's Delete does, then reads the
        // save list again (RefreshSaveList); false when it was not deleted. Game thread.
        static bool Delete(const char* saveName);
        // Loads the current profile's saved game of that folder name (e.g. "00000003"), as the
        // load window does; false when it could not. Game thread, at the start of a frame.
        static bool LoadGame(const char* saveName);
        // Reads the current profile's saves again into the list the load window shows (the
        // profile's load does it; a save another process wrote is not listed before); false
        // without a saves manager. Game thread.
        static bool RefreshSaveList();

    private:
        // bool SaveGame(const string* mapsFolder in eax, int, int), ret 0x8: as __stdcall(mapsFolder, a, b)
        static int __stdcall SaveGame(std::uintptr_t mapsFolder, int first, int second);
        // LoadSavedGame(const string* mapsFolder), ret 0x4, the application in eax: as __stdcall(application, mapsFolder)
        static int __stdcall LoadSavedGame(std::uintptr_t application, std::uintptr_t mapsFolder);

        using SaveGameFunction = int(__stdcall*)(std::uintptr_t mapsFolder, int first, int second);
        using LoadSavedGameFunction = int(__stdcall*)(std::uintptr_t application, std::uintptr_t mapsFolder);
        static inline std::uintptr_t originalSaveGame = 0;       // a SaveGameFunction
        static inline std::uintptr_t originalLoadSavedGame = 0;  // a LoadSavedGameFunction

        // int __stdcall SavesManager::SaveGame(manager, const string* description, const string* saveName, int quick)
        using SavesManagerSaveGameFunction = int(__stdcall*)(std::uintptr_t manager, std::uintptr_t description,
                                                             std::uintptr_t saveName, int quick);
        static int __stdcall SaveGameRequest(std::uintptr_t manager, std::uintptr_t description, std::uintptr_t saveName,
                                             int quick);
        static inline SavesManagerSaveGameFunction originalSavesManagerSaveGame = nullptr;
        // bool LoadGame(saveName in eax, manager in esi): as __stdcall(saveName, manager)
        static int __stdcall LoadGameRequest(std::uintptr_t saveName, std::uintptr_t manager);
        static inline std::uintptr_t originalSavesManagerLoadGame = 0;  // a LoadGameFunction
    };
}
