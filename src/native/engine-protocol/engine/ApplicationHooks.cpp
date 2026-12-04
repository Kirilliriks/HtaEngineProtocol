// ApplicationHooks.cpp

#include "engine/ApplicationHooks.h"
#include "truxx/Server/server.h"

#include "EngineProtocol.h"
#include "protocol/Protocol.h"
#include "truxx/game/ProfileManager.h"
#include "truxx/game/TruxxUiManager.h"
#include "core/Timer.h"
#include "core/MemoryManager.h"
#include "stringm3d.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/game/CMiracle3d.h"
#include "engine/Headless.h"
#include "engine/ObjContainerHooks.h"
#include "engine/UserInterface.h"
#ifdef ENGINE_PROTOCOL_DEBUG
#include "engine/debug/FrameStallSampler.h"
#endif
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"
#include "objects/EngineTexts.h"
#include "objects/EngineWindow.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <fstream>
#include <iterator>
#include <mutex>
#include <filesystem>
#include <string>
#include <system_error>

namespace Engine
{
    namespace
    {
        std::mutex levelRequestMutex;
        std::string requestedLevel;              // under the mutex
        std::atomic<bool> levelRequested{false};  // the frame's only check

        // What a message carries besides its numbers and text (all 0 for the messages EngineProtocol sends).
        struct MessageData
        {
            std::int32_t values[7]{};
        };
    }

    bool ApplicationHooks::SetProfile(const char* name)
    {
        const auto application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        const auto manager =
            application != 0 ? reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::At(application)->profileManager) : 0;
        if (name == nullptr || *name == '\0' || manager == 0)
        {
            return false;
        }
        const EngineStringArgument argument{name};
        hta::ProfileManager::SetCurrentProfile(reinterpret_cast<const hta::String*>(&argument), hta::ProfileManager::At(manager));
        // its result is the old profile's save: whether the named one is in use tells
        return std::strcmp(GetProfileName(), name) == 0;
    }

    // No function of the engine renames a profile. Its name is in the Profile object, in the manager's
    // current name, in the console variable "profile" and in profile.xml, and its folder is named after it.
    // The engine's own functions do what they can: SaveProfile keeps the settings before the move and writes
    // the new name into the file after it, and SetCurProfile sets the current name and the variable. The
    // name's rules are those of the new profile dialog ([profiles] new-profile-create).
    namespace
    {
        // Only folders below it, no file: a profile's folder the game made and never wrote into (its
        // __temp_maps go by the profile's name, not by its folder).
        bool HoldsNoFile(const std::filesystem::path& folder)
        {
            std::error_code error;
            for (std::filesystem::recursive_directory_iterator entry(folder, error), end; !error && entry != end;
                 entry.increment(error))
            {
                if (!entry->is_directory(error))
                {
                    return false;
                }
            }
            return !error;
        }

        // data\\config.cfg's "profile", the one a next start takes: SetCurProfile sets the console variable in
        // memory, and the game writes the file only at its own occasions (a game closed otherwise starts
        // with another profile, or none).
        void WriteConfigProfile(const std::string& name)
        {
            const std::filesystem::path file = std::filesystem::path("data") / "config.cfg";
            std::string text;
            {
                std::ifstream in(file, std::ios::binary);
                text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }
            constexpr std::string_view Key = "profile=\"";
            for (std::size_t at = text.find(Key); at != std::string::npos; at = text.find(Key, at + 1))
            {
                const std::size_t valueEnd = text.find('"', at + Key.size());
                if ((at == 0 || std::isspace(static_cast<unsigned char>(text[at - 1])) != 0) && valueEnd != std::string::npos)
                {
                    text.replace(at + Key.size(), valueEnd - at - Key.size(), name);
                    std::ofstream out(file, std::ios::binary | std::ios::trunc);
                    out << text;
                    if (!out)
                    {
                        Log::Write("profile: config.cfg's profile not written");
                    }
                    return;
                }
            }
            Log::Write("profile: config.cfg has no profile line");
        }
    }

    int ApplicationHooks::RenameProfile(const char* name)
    {
        const Protocol& data = Protocol::Get();
        const Protocol::Profiles& profiles = data.profiles;
        const auto application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        const auto manager =
            application != 0 ? reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::At(application)->profileManager) : 0;
        const std::string oldName = GetProfileName();
        if (manager == 0 || oldName.empty() || name == nullptr || profiles.profileFolder == 0 ||
            profiles.profileName == 0)
        {
            return EngineProtocolProfileRename_Failed;
        }
        const std::string newName = name;
        if (newName.empty())
        {
            return EngineProtocolProfileRename_Empty;
        }
        if (newName.back() == ' ' || newName.find_first_of(".~!@#$%^&*|\\/\"<>?:") != std::string::npos)
        {
            return EngineProtocolProfileRename_Invalid;
        }
        hta::ProfileManager* const profileManager = hta::ProfileManager::At(manager);
        const auto find = [profileManager](const EngineStringArgument* profileName)
        { return reinterpret_cast<std::uintptr_t>(hta::ProfileManager::FindProfile(profileManager, reinterpret_cast<const hta::String*>(profileName))); };
        const EngineStringArgument newArgument{newName.c_str()};
        const EngineStringArgument oldArgument{oldName.c_str()};
        const std::uintptr_t profile = find(&oldArgument);
        const char* const profileFolder =
            profile != 0 ? EngineMemory::Read<const char*>(profile + profiles.profileFolder) : nullptr;
        if (profileFolder == nullptr)
        {
            return EngineProtocolProfileRename_Failed;
        }
        const std::string oldFolderText = profileFolder;
        std::filesystem::path oldFolder(oldFolderText);
        const bool endsWithSeparator = !oldFolder.has_filename();  // the engine's text keeps its form
        if (endsWithSeparator)
        {
            oldFolder = oldFolder.parent_path();
        }
        const std::filesystem::path newFolder = oldFolder.parent_path() / newName;
        std::error_code error;
        // The same name in a folder of that name: nothing to do. In a folder of another name (the file's
        // name and its folder disagree) it goes on and puts that right.
        if (newName == oldName && _stricmp(oldFolder.filename().string().c_str(), newName.c_str()) == 0)
        {
            return EngineProtocolProfileRename_Done;
        }
        // find-profile in any case: Windows' folder names do not tell them apart, a rename of the own in
        // another case may go on
        const std::uintptr_t sameName = find(&newArgument);
        const bool folderTaken =
            std::filesystem::exists(newFolder, error) && !std::filesystem::equivalent(oldFolder, newFolder, error);
        if ((sameName != 0 && sameName != profile) || (folderTaken && !HoldsNoFile(newFolder)))
        {
            return EngineProtocolProfileRename_Exists;
        }
        if (folderTaken)
        {
            std::filesystem::remove_all(newFolder, error);
        }
        error.clear();
        if (oldFolder != newFolder)
        {
            std::filesystem::rename(oldFolder, newFolder, error);
        }
        if (error)
        {
            Log::Write("profile: '{}' not renamed to '{}': {}", oldName, newName, error.message());
            return EngineProtocolProfileRename_Failed;
        }
        // Both before any save: save-profile writes the name into the file, into the folder.
        const std::string newFolderText = newFolder.string() + (endsWithSeparator ? "\\" : "");
        const EngineStringArgument newFolderArgument{newFolderText.c_str()};
        hta::String::At(profile + profiles.profileFolder)->Assign(reinterpret_cast<const hta::String*>(&newFolderArgument));
        hta::String::At(profile + profiles.profileName)->Assign(reinterpret_cast<const hta::String*>(&newArgument));
        const bool inUse = SetProfile(newName.c_str());
        hta::ProfileManager::SaveProfile(profileManager, reinterpret_cast<void*>(profile));
        WriteConfigProfile(newName);
        // what the game made for the old name while its name and folder disagreed
        const std::filesystem::path leftover = oldFolder.parent_path() / oldName;
        if (std::filesystem::exists(leftover, error) && !std::filesystem::equivalent(leftover, newFolder, error) &&
            HoldsNoFile(leftover))
        {
            std::filesystem::remove_all(leftover, error);
        }
        Log::Write("profile: '{}' renamed to '{}'{}", oldName, newName, inUse ? "" : ", but it is not the one in use");
        return inUse ? EngineProtocolProfileRename_Done : EngineProtocolProfileRename_Failed;
    }

    const char* ApplicationHooks::GetProfileName()
    {
        const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        const hta::ProfileManager* const manager = application != nullptr ? application->profileManager : nullptr;
        const char* const name = manager != nullptr ? manager->currentName : nullptr;
        return name != nullptr ? name : "";
    }

    // In the game a level loads only from outside a town. A level's load does not touch the camera's mode, so
    // loaded with a truck inside a town the town's mode stays: the next entry keeps it as what its leave brings
    // back, and no leave ever follows it to the truck.
    bool ApplicationHooks::ResetTownCameraMode()
    {
        const Protocol::Application& data = Protocol::Get().application;
        hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        if (application == nullptr || data.cameraModeTown == 0 || data.cameraModeDriving == 0 ||
            application->cameraMode != static_cast<std::int32_t>(data.cameraModeTown))
        {
            return false;
        }
        application->cameraMode = static_cast<std::int32_t>(data.cameraModeDriving);
        return true;
    }

    bool ApplicationHooks::QuitToMainMenu()
    {
        const Protocol::Application& data = Protocol::Get().application;
        // what the in-game menu posts ([ui] game-menu-on-command): "closed", then the quit itself
        if (data.quitToMainMenuMessage == 0 || !Post(data.gameMenuClosedMessage) || !Post(data.quitToMainMenuMessage))
        {
            Log::Write("quit to the main menu: not available");
            return false;
        }
        Log::Write("quit to the main menu");
        return true;
    }

    bool ApplicationHooks::SendObjectDeadNotice(std::int32_t objectId)
    {
        const Protocol& data = Protocol::Get();
        hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        const std::uintptr_t object = objectId >= 0 ? ObjContainerHooks::FindObject(objectId) : 0;
        if (data.vehicleParts.objectDeadMessage == 0 || application == nullptr ||
            object == 0 ||
            (hta::Obj::At(object)->flags & hta::Obj::DeadFlag) == 0)
        {
            return false;
        }
        // as SetDead sends it: the object as the first number, an empty text, empty data
        const EngineStringArgument text{""};
        const MessageData messageData;
        application->Send(data.vehicleParts.objectDeadMessage, static_cast<std::int32_t>(object), 0, 0, 0, &text,
                          &messageData);
        return true;
    }

    bool ApplicationHooks::QuitGame()
    {
        const Protocol::Application& data = Protocol::Get().application;
        if (data.quitGameMessage == 0 || !Post(data.quitGameMessage))
        {
            Log::Write("quit the game: not available");
            return false;
        }
        Log::Write("quit the game");
        return true;
    }

    bool ApplicationHooks::SetLevelHeld(bool held)
    {
        const Protocol& data = Protocol::Get();
        std::string errorMessage;
        if (data.hooks.pause.address == 0 || data.application.unpause == 0)
        {
            Log::Write("SetLevelHeld: this game build has no application pause ([hooks] pause, [game] unpause)");
            return false;
        }
        // the frame keeps the pause on; Pause and Unpause tell whether a pausing window is open when the hold ends
        if (held && (!Install(errorMessage) || !InstallPauseEvents(errorMessage)))
        {
            Log::Write("SetLevelHeld: {}", errorMessage);
            return false;
        }
        levelHeld = held;
        if (held)
        {
            HoldLevel();
        }
        else if (!pauseAllowed || !pauseRequested)
        {
            EndPause();  // else the window's pause stays, and its close ends it as the game does
        }
        return true;
    }

    // While the level is held: the application's pause, as the game's pausing windows start it
    // (the game ends it when its last pausing window closes or its interface is cleared, and
    // starts none in the main menu's mode, a level's load): again at the start of every frame.
    // A saved game's load sets the game timer running again and its pause byte as the save had it,
    // so a pause that reads on while the timer runs is the game's own Unpause and Pause again.
    void ApplicationHooks::HoldLevel()
    {
        const Protocol& data = Protocol::Get();
        const std::uintptr_t application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        if (application == 0)
        {
            return;
        }
        if (hta::CMiracle3d::At(application)->paused != 0)
        {
            if (!IsTimerRunning())
            {
                return;
            }
            const PauseFunction unpause =
                originalUnpause != nullptr ? originalUnpause : reinterpret_cast<PauseFunction>(data.application.unpause);
            unpause(application, 0);
            Log::Write("level held: the game timer ran under the pause (a saved game's load): paused again");
        }
        // the game's own Pause: the patched one starts none while the pause is not allowed
        const PauseFunction pause =
            originalPause != nullptr ? originalPause : reinterpret_cast<PauseFunction>(data.hooks.pause.address);
        pause(application, 0);
        if (hta::CMiracle3d::At(application)->paused != 0)
        {
            Log::Write("level held: the game's pause is on");
        }
    }

    bool ApplicationHooks::IsTimerRunning()
    {
        hta::MemoryManager* const manager = hta::MemoryManager::Instance();
        const hta::Timer* const timer = manager != nullptr ? manager->GetTimer() : nullptr;
        return timer != nullptr && timer->speed != 0.0f;
    }

    bool ApplicationHooks::ShowLoadWindow()
    {
        const Protocol::Application& data = Protocol::Get().application;
        if (data.loadWindowMessage == 0 || !Post(data.loadWindowMessage))
        {
            Log::Write("load window: not available");
            return false;
        }
        return true;
    }

    bool ApplicationHooks::PostTownWindow(std::int32_t townId)
    {
        const Protocol::Application& data = Protocol::Get().application;
        // as the town's cinematic end posts it ([hooks] town-cinematic-end): the town's id
        if (data.townWindowMessage == 0 || !Post(data.townWindowMessage, townId))
        {
            Log::Write("town window: not available");
            return false;
        }
        return true;
    }

    bool ApplicationHooks::PostNearbyTown(std::int32_t townId, bool nearby)
    {
        // as the town's location handlers post it: the town's id and nearby
        const std::uint32_t message = Protocol::Get().town.nearbyTownMessage;
        return message != 0 && Post(message, townId, nearby ? 1 : 0);
    }

    bool ApplicationHooks::Post(std::uint32_t message, std::int32_t first, std::int32_t second, const void* text)
    {
        hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        if (application == nullptr)
        {
            return false;
        }
        const EngineStringArgument empty{""};
        const MessageData data;
        application->Post(message, first, second, 0, 0, text != nullptr ? text : &empty, &data);
        return true;
    }

    bool ApplicationHooks::ApplyTestPatch(const char* name)
    {
        const std::string_view patchName = name != nullptr ? name : "";
        const std::vector<Protocol::TestPatch>& patches = Protocol::Get().testPatches;
        const auto patch = std::ranges::find_if(patches, [&](const Protocol::TestPatch& entry)
                                                { return entry.name == patchName; });
        if (patch == patches.end())
        {
            Log::Write("test patch '{}': not in the engine data", patchName);
            return false;
        }
        std::string errorMessage;
        if (!CodePatcher::Replace(patch->code, patch->patch, errorMessage))
        {
            Log::Write("test patch '{}': {}", patchName, errorMessage);
            return false;
        }
        appliedTestPatches.emplace(patchName);
        Log::Write("test patch '{}' applied", patchName);
        return true;
    }

    bool ApplicationHooks::SetRunWhileInactive(bool run)
    {
        const std::vector<Protocol::TestPatch>& patches = Protocol::Get().testPatches;
        for (const std::string_view name : {"pump-never-wait", "run-update-inactive"})
        {
            const auto patch = std::ranges::find_if(patches, [&](const Protocol::TestPatch& entry)
                                                    { return entry.name == name; });
            if (patch == patches.end())
            {
                Log::Write("run while inactive: '{}' is not in the engine data", name);
                return false;
            }
            if (appliedTestPatches.contains(std::string(name)))
            {
                continue;  // on for good
            }
            std::string errorMessage;
            if (!(run ? CodePatcher::Replace(patch->code, patch->patch, errorMessage)
                      : CodePatcher::Restore(patch->code, errorMessage)))
            {
                Log::Write("run while inactive: '{}' cannot be {}: {}", name, run ? "applied" : "put back", errorMessage);
                return false;
            }
        }
        Log::Write("the game {} while its window is not active", run ? "goes on" : "stops as the game does");
        return true;
    }

    bool ApplicationHooks::ReleaseSingleInstanceMutex()
    {
        const std::uintptr_t variable = Protocol::Get().application.singleInstanceMutex;
        if (variable == 0)
        {
            Log::Write("single-instance mutex: not available");
            return false;
        }
        const auto mutex = EngineMemory::Read<HANDLE>(variable);
        if (mutex != nullptr)
        {
            CloseHandle(mutex);
            EngineMemory::Write<HANDLE>(variable, nullptr);  // WinMain's ReleaseMutex at the end then fails quietly
            Log::Write("single-instance mutex released: another game can start on this PC");
        }
        return true;
    }

    bool ApplicationHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.pumpMessages, &PumpMessages, originalPumpMessages,
                                    errorMessage);
    }

    bool ApplicationHooks::InstallVersionLine(std::string_view version, std::size_t extensionCount,
                                         std::string& errorMessage)
    {
        versionArgument = version;
        extensionCountArgument = std::to_string(extensionCount);
        return CodePatcher::Install(Protocol::Get().hooks.mainMenuSetup, &MainMenuSetup, originalMainMenuSetup,
                                    errorMessage);
    }

    // EngineProtocol's line is a label of its own (data\engine-protocol\ui\versionline.xml, drawn
    // as the game's), not a second line of the game's label: a word-wrapped caption starts its next
    // line with the space it broke at and spaces its lines by the font's height only.
    int __fastcall ApplicationHooks::MainMenuSetup(std::uintptr_t menu, std::uintptr_t unused)
    {
        const int result = originalMainMenuSetup(menu, unused);
        const Protocol& gameData = Protocol::Get();
        const auto application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        const char* const build =
            application != 0 ? hta::CMiracle3d::At(application)->version : nullptr;
        const auto labelAddress = EngineMemory::Read<std::uintptr_t>(menu + gameData.userInterface.mainMenuVersionLabel);
        if (build == nullptr || labelAddress == 0)
        {
            return result;
        }
        EngineWindow* const label = EngineWindow::At(labelAddress);
        EngineWindow* const menuWindow = label->GetParent();
        if (menuWindow == nullptr)
        {
            return result;
        }
        constexpr const char* LineName = "wndEngineProtocolVersion";  // versionline.xml's
        EngineWindow* line = menuWindow->FindChild(LineName);
        if (line == nullptr)
        {
            // a path from the game folder, as the engine names its own files: a full one would be
            // ANSI text, which a folder of letters outside the code page cannot be
            constexpr const char* layout = "data\\engine-protocol\\ui\\versionline.xml";
            line = EngineWindow::At(UserInterface::CreateWindowFromLayout("Wnd", layout));
            if (line == nullptr || !UserInterface::AddChildWindow(menuWindow->GetAddress(), line->GetAddress()))
            {
                Log::Write("the main menu's EngineProtocol version line cannot be made from {}", layout);
                return result;
            }
            // a window's first child is drawn over its siblings and AddChild puts it last, under the
            // menu's background picture
            if (!UserInterface::MoveChildWindowToFront(menuWindow->GetAddress(), line->GetAddress()))
            {
                Log::Write("the main menu's EngineProtocol version line cannot be put over the menu's other windows");
            }
        }
        // the text by the count (its singular and plural), English in every language: only en.xml has these ids
        const std::string text = EngineTexts::Format(extensionCountArgument == "1" ? "ep_ExtendedByOne" : "ep_ExtendedBy",
                                                     {versionArgument, extensionCountArgument});
        line->SetText(text);
        // under the build text, left-aligned with it, a little more apart than a wrapped line
        const float LineGap = 4.0f * UserInterface::GetLayoutScale();
        const EngineWindow::Rectangle buildPlace = label->GetRectangle();
        EngineWindow::Rectangle place = line->GetRectangle();
        place.x = buildPlace.x;
        place.y = buildPlace.y + std::max(buildPlace.height, label->MeasureText(build).height) + LineGap;
        place.width = std::max(place.width, line->MeasureText(text).width + 2.0f);
        place.height = buildPlace.height;
        line->SetRectangle(place);
        return result;
    }

    bool ApplicationHooks::RequestLevelLoad(const char* levelName)
    {
        if (levelName == nullptr || *levelName == '\0')
        {
            return false;
        }
        std::string errorMessage;
        if (!Install(errorMessage))  // once: the frame hook may be there already
        {
            Log::Write("level '{}' not loaded: {}", levelName, errorMessage);
            return false;
        }
        const std::lock_guard lock(levelRequestMutex);
        requestedLevel = levelName;
        levelRequested = true;
        return true;
    }

    // At the start of a frame: what the console's /map does ([game] map-command: [game] load-map with name,
    // 0, 0, 0).
    void ApplicationHooks::LoadRequestedLevel()
    {
        std::string levelName;
        {
            const std::lock_guard lock(levelRequestMutex);
            levelName.swap(requestedLevel);
            levelRequested = false;
        }
        hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        if (application == nullptr)
        {
            Log::Write("level '{}' not loaded: no application yet", levelName);
            return;
        }
        const EngineStringArgument name{levelName.c_str()};
        const bool loaded = hta::CMiracle3d::LoadMap(application, reinterpret_cast<const hta::String*>(&name), 0, 0, 0) != 0;
        Log::Write("level '{}' {}", levelName, loaded ? "loaded" : "not loaded (\"Map ... not found\" in the console?)");
    }

    bool ApplicationHooks::SetPauseAllowed(bool allowed)
    {
        if (allowed == pauseAllowed)
        {
            return true;
        }
        if (!allowed)
        {
            std::string errorMessage;
            static const CodePatcher::RegisterConvention MenuLookConvention{
                {CodePatcher::Register::Ecx, CodePatcher::Register::Eax}, 0};
            if (!InstallPause(errorMessage) || !Install(errorMessage) ||  // the frame clears the F8 pause
                !CodePatcher::Install(Protocol::Get().hooks.uiSetMenuLook, MenuLookConvention,
                                      reinterpret_cast<const void*>(&SetMenuLookHook), originalSetMenuLook, errorMessage))
            {
                Log::Write("the game still pauses: {}", errorMessage);
                return false;
            }
        }
        pauseAllowed = allowed;
        if (allowed)
        {
            Log::Write("the game pauses again");
        }
        else
        {
            Log::Write("the game no longer pauses (menus, town, talks, F8)");
            EndPause();
            DrawWorldBehindMenu();
        }
        return true;
    }

    // Behind the in-game menu the game shows a picture of the world it saved once, because its pause stops
    // the world there. A world that runs on is drawn as in play: on the picture its vehicles stand still and
    // jump when the menu closes, and without drawing the frames, so the physics' steps, get much shorter.
    void ApplicationHooks::DrawWorldBehindMenu()
    {
        if (hta::CMiracle3d* const application = hta::CMiracle3d::Instance())
        {
            application->menuBackdrop = 0;
            application->menuBackdropSaved = 0;
        }
    }

    void __stdcall ApplicationHooks::SetMenuLookHook(std::uintptr_t manager, std::uintptr_t on)
    {
        using SetMenuLookFunction = void(__stdcall*)(std::uintptr_t manager, std::uintptr_t on);
        reinterpret_cast<SetMenuLookFunction>(originalSetMenuLook)(manager, on);
        if (!pauseAllowed)
        {
            DrawWorldBehindMenu();
        }
    }

    bool ApplicationHooks::InstallPause(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.pause, &Pause, originalPause, errorMessage);
    }

    bool ApplicationHooks::InstallPauseEvents(std::string& errorMessage)
    {
        return InstallPause(errorMessage) &&
               CodePatcher::Install(Protocol::Get().hooks.unpause, &Unpause, originalUnpause, errorMessage);
    }

    void ApplicationHooks::SetPauseRequested(bool requested)
    {
        if (requested == pauseRequested)
        {
            return;
        }
        pauseRequested = requested;
        if (EventDispatcher::HasListeners(EngineProtocolEvent_GamePause))
        {
            EngineProtocolGamePauseEvent event{requested ? 1 : 0};
            EventDispatcher::Dispatch(EngineProtocolEvent_GamePause, &event);
        }
    }

    // A pause that is on: the application's (Unpause, as closing the last pausing window does)
    // and the server's (F8).
    void ApplicationHooks::EndPause()
    {
        if (levelHeld)
        {
            return;
        }
        const Protocol& data = Protocol::Get();
        const std::uintptr_t application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        if (application != 0 && data.application.unpause != 0 && hta::CMiracle3d::At(application)->paused != 0)
        {
            // the game's own Unpause: the patched one would tell that no pausing window is left
            const PauseFunction unpause =
                originalUnpause != nullptr ? originalUnpause : reinterpret_cast<PauseFunction>(data.application.unpause);
            unpause(application, 0);
            Log::Write("the game's pause ended");
        }
        hta::Server* const server = hta::Server::Instance();
        if (server != nullptr && server->paused != 0)
        {
            server->paused = 0;
            Log::Write("F8 pause ended");
        }
    }

    // Every call is a pausing window's (or a talk's, a message box's) show; Unpause follows once
    // none is left.
    void __fastcall ApplicationHooks::Pause(std::uintptr_t application, std::uintptr_t unused)
    {
        if (pauseAllowed)
        {
            originalPause(application, unused);
        }
        SetPauseRequested(true);
    }

    void __fastcall ApplicationHooks::Unpause(std::uintptr_t application, std::uintptr_t unused)
    {
        originalUnpause(application, unused);
        SetPauseRequested(false);
    }

    int __fastcall ApplicationHooks::PumpMessages(std::uintptr_t application, std::uintptr_t unused)
    {
#ifdef ENGINE_PROTOCOL_DEBUG
        FrameStallSampler::OnFrameStart();
#endif
        if (levelRequested)
        {
            LoadRequestedLevel();
        }
        if (levelHeld)
        {
            HoldLevel();
        }
        else if (!pauseAllowed)
        {
            EndPause();  // F8 since the last frame: before the level's update reads it
        }
        if (EventDispatcher::HasListeners(EngineProtocolEvent_Frame))
        {
            EngineProtocolFrameEvent event{frameNumber};
            EventDispatcher::Dispatch(EngineProtocolEvent_Frame, &event);
        }
        ++frameNumber;
        Headless::OnFrame();
        return originalPumpMessages(application, unused);
    }
}
