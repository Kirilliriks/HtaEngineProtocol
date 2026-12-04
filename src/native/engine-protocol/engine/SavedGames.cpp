// SavedGames.cpp

#include "engine/SavedGames.h"

#include "protocol/Protocol.h"
#include "engine/UserInterface.h"
#include "truxx/game/TruxxUiManager.h"
#include "engine/GameMemory.h"
#include "truxx/game/CMiracle3d.h"
#include "engine/GameFiles.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"

namespace Engine
{
    namespace
    {
        // SaveGame: the folder in eax, two stack arguments; LoadSavedGame: the application in eax,
        // the folder on the stack
        const CodePatcher::RegisterConvention SaveGameConvention{{CodePatcher::Register::Eax}, 2};
        const CodePatcher::RegisterConvention LoadSavedGameConvention{{CodePatcher::Register::Eax}, 1};
        // the saves manager's LoadGame: the save's name in eax, the manager in esi
        const CodePatcher::RegisterConvention LoadGameConvention{{CodePatcher::Register::Eax, CodePatcher::Register::Esi}, 0};
        using LoadGameFunction = int(__stdcall*)(std::uintptr_t saveName, std::uintptr_t savesManager);

        using NewSaveFolderNameFunction = std::uintptr_t(__stdcall*)(std::uintptr_t savesManager, void* out);
        using DeleteSaveGameFunction = int(__stdcall*)(std::uintptr_t savesManager, std::uintptr_t saveName);
    }

    bool SavedGames::InstallSaving(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.saveGame, SaveGameConvention,
                                    reinterpret_cast<const void*>(&SaveGame), originalSaveGame, errorMessage);
    }

    bool SavedGames::InstallLoading(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.loadSavedGame, LoadSavedGameConvention,
                                    reinterpret_cast<const void*>(&LoadSavedGame), originalLoadSavedGame, errorMessage);
    }

    int __stdcall SavedGames::SaveGame(std::uintptr_t mapsFolder, int first, int second)
    {
        const char* const folder = EngineString::GetText(mapsFolder);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_GameSaving))
        {
            EngineProtocolGameSavingEvent event{folder};
            EventDispatcher::Dispatch(EngineProtocolEvent_GameSaving, &event);
        }
        const int result = reinterpret_cast<SaveGameFunction>(originalSaveGame)(mapsFolder, first, second);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_GameSaved))
        {
            EngineProtocolGameSavedEvent event{folder, (result & 0xFF) != 0 ? 1 : 0};  // a bool in al
            EventDispatcher::Dispatch(EngineProtocolEvent_GameSaved, &event);
        }
        return result;
    }

    int __stdcall SavedGames::LoadSavedGame(std::uintptr_t application, std::uintptr_t mapsFolder)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_GameLoading))
        {
            EngineProtocolGameLoadingEvent event{EngineString::GetText(mapsFolder)};
            EventDispatcher::Dispatch(EngineProtocolEvent_GameLoading, &event);
        }
        return reinterpret_cast<LoadSavedGameFunction>(originalLoadSavedGame)(application, mapsFolder);
    }

    bool SavedGames::InstallSaveRequests(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.savesManagerSaveGame, &SaveGameRequest,
                                    originalSavesManagerSaveGame, errorMessage);
    }

    bool SavedGames::InstallLoadRequests(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.savesManagerLoadGame, LoadGameConvention,
                                    reinterpret_cast<const void*>(&LoadGameRequest), originalSavesManagerLoadGame,
                                    errorMessage);
    }

    int __stdcall SavedGames::SaveGameRequest(std::uintptr_t manager, std::uintptr_t description, std::uintptr_t saveName,
                                              int quick)
    {
        EngineProtocolSaveGameRequestEvent event{EngineString::GetText(description), EngineString::GetText(saveName),
                                                 quick != 0 ? 1 : 0, 0};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_SaveGameRequest, &event) == EngineProtocolEventResult_Block)
        {
            return event.result;
        }
        return originalSavesManagerSaveGame(manager, description, saveName, quick);
    }

    int __stdcall SavedGames::LoadGameRequest(std::uintptr_t saveName, std::uintptr_t manager)
    {
        EngineProtocolLoadGameRequestEvent event{EngineString::GetText(saveName), 0};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_LoadGameRequest, &event) == EngineProtocolEventResult_Block)
        {
            return event.result != 0 ? 1 : 0;  // a bool in al
        }
        return reinterpret_cast<LoadGameFunction>(originalSavesManagerLoadGame)(saveName, manager);
    }

    namespace
    {
        // The UI manager's saves manager (its function table's GetSavesManager); 0: none yet.
        std::uintptr_t GetSavesManager()
        {
            const std::uintptr_t uiManager = UserInterface::GetManager();
            return uiManager != 0 ? reinterpret_cast<std::uintptr_t>(hta::TruxxUiManager::At(uiManager)->GetSavesManager()) : 0;
        }
    }

    bool SavedGames::RefreshSaveList()
    {
        const std::uintptr_t loadInfos = Protocol::Get().profiles.savesManagerLoadInfos;
        const std::uintptr_t manager = GetSavesManager();
        if (loadInfos == 0 || manager == 0)
        {
            return false;
        }
        // the saves another process wrote (a dedicated server's) are not in the file system's
        // index of the start: their files open from the disk
        if (std::string errorMessage; !GameFiles::OpenNewFilesFromDisk(errorMessage))
        {
            Log::Write("saves: new saves' files cannot be read: {}", errorMessage);
        }
        reinterpret_cast<void(__stdcall*)(std::uintptr_t)>(loadInfos)(manager);
        return true;
    }

    bool SavedGames::SaveAs(const char* description, const char* saveName, bool quick)
    {
        const std::uintptr_t address = Protocol::Get().hooks.savesManagerSaveGame.address;
        const auto save = originalSavesManagerSaveGame != nullptr ? originalSavesManagerSaveGame
                                                                  : reinterpret_cast<SavesManagerSaveGameFunction>(address);
        const std::uintptr_t savesManager = GetSavesManager();
        if (save == nullptr || savesManager == 0 || description == nullptr || saveName == nullptr || *saveName == '\0')
        {
            return false;
        }
        const EngineStringArgument descriptionText{description};
        const EngineStringArgument name{saveName};
        return save(savesManager, reinterpret_cast<std::uintptr_t>(&descriptionText), reinterpret_cast<std::uintptr_t>(&name),
                    quick ? 1 : 0) != 0;
    }

    namespace
    {
        // The folder name one of the saves manager's GetNew...FolderName functions gives; empty when it gives none (no
        // profile) or is not in this build.
        std::string GetNewFolderName(std::uintptr_t function)
        {
            const std::uintptr_t savesManager = GetSavesManager();
            if (function == 0 || savesManager == 0)
            {
                return {};
            }
            alignas(16) std::uint8_t folder[64]{};
            reinterpret_cast<NewSaveFolderNameFunction>(function)(savesManager, folder);
            std::string saveName = EngineString::GetText(reinterpret_cast<std::uintptr_t>(folder));
            GameMemory::FreeString(folder);
            return saveName;
        }
    }

    bool SavedGames::AutoSave(const char* description)
    {
        const std::string saveName = GetNewFolderName(Protocol::Get().profiles.newAutoSaveFolderName);
        if (description == nullptr || saveName.empty())
        {
            Log::Write("saves: no folder for a new autosave (no profile?)");
            return false;
        }
        return SaveAs(description, saveName.c_str(), true);
    }

    bool SavedGames::SaveNew(const char* description)
    {
        const std::string saveName = GetNewFolderName(Protocol::Get().profiles.newSaveFolderName);
        if (description == nullptr || saveName.empty())
        {
            Log::Write("saves: no folder for a new save (no profile?)");
            return false;
        }
        return SaveAs(description, saveName.c_str(), false);
    }

    bool SavedGames::Delete(const char* saveName)
    {
        const auto deleteSaveGame = reinterpret_cast<DeleteSaveGameFunction>(Protocol::Get().profiles.deleteSavedGame);
        const std::uintptr_t savesManager = GetSavesManager();
        if (deleteSaveGame == nullptr || savesManager == 0 || saveName == nullptr || *saveName == '\0')
        {
            return false;
        }
        const EngineStringArgument name{saveName};
        const bool deleted = deleteSaveGame(savesManager, reinterpret_cast<std::uintptr_t>(&name)) != 0;
        // the manager still lists it (the load window reads the list again after its Delete too)
        RefreshSaveList();
        return deleted;
    }

    bool SavedGames::LoadGame(const char* saveName)
    {
        // the hook's original when patched (no LoadGameRequestEvent), else the function itself
        static const std::uintptr_t caller =
            Protocol::Get().hooks.savesManagerLoadGame.address != 0
                ? CodePatcher::MakeCaller(Protocol::Get().hooks.savesManagerLoadGame.address, LoadGameConvention)
                : 0;
        const auto load = reinterpret_cast<LoadGameFunction>(originalSavesManagerLoadGame != 0 ? originalSavesManagerLoadGame : caller);
        const std::uintptr_t savesManager = GetSavesManager();
        if (load == nullptr || savesManager == 0 || saveName == nullptr || *saveName == '\0')
        {
            return false;
        }
        const EngineStringArgument name{saveName};
        return (load(reinterpret_cast<std::uintptr_t>(&name), savesManager) & 0xFF) != 0;  // a bool in al
    }
}
