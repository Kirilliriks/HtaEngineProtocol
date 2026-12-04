// ApplicationHooks.h
//
// The game's application object. Its run loop ([game] run) pumps the window messages at the
// start of every frame, then updates and draws the world. The message pump is patched to raise
// FrameEvent there, before the messages are handled (in menus and while loading too), and to
// load a level an extension asked for (LoadLevel) - nothing of a level runs at that point.
//
// The game stops its world (frame time 0: physics, AI, triggers, game time) behind the Esc menu,
// MotherPanel (inventory, journal, town), talks with NPCs and script message boxes, all through
// the application's Pause, and with F8 through the server's paused byte. SetPauseAllowed(false)
// patches Pause to do nothing and clears the F8 pause at the start of every frame. SetLevelHeld
// keeps the application's pause on at the start of every frame instead. GamePauseEvent follows
// the game's Pause and Unpause (both patched once a listener registers), whether they pause or not.

#pragma once

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>

namespace Engine
{
    class ApplicationHooks
    {
    public:
        ApplicationHooks() = delete;

        // Patches the message pump (FrameEvent). False (and why) when it cannot.
        static bool Install(std::string& errorMessage);

        // Patches the main menu's setup: its top-left build line gets a second line, text
        // ep_ExtendedBy (English in every language) with EngineProtocol's version and the count of running extensions. False
        // (and why) when it cannot.
        static bool InstallVersionLine(std::string_view version, std::size_t extensionCount, std::string& errorMessage);

        // Loads the level at the start of the next frame (the pump is patched for it if it is
        // not yet). False (logged) when it cannot be patched.
        static bool RequestLevelLoad(const char* levelName);

        // Leaves the level for the main menu, as the in-game menu's "Quit to Main Menu" does once
        // the player said yes (it posts the application's messages for it: the menu closed, then
        // the quit; the game does it in its next frames). False when this game build has no such
        // message (logged).
        static bool QuitToMainMenu();
        // The camera in a town's mode with no town to leave: back to driving's. True when it was.
        static bool ResetTownCameraMode();
        // Ends the game as the main menu's Quit does once answered yes (it asks nothing).
        static bool QuitGame();
        // Opens the game's load window as the menus' Load Game does (at the next frame's messages).
        static bool ShowLoadWindow();
        // Holds the level with the application's pause, as the game's pausing windows do (frame time
        // 0: nothing in it moves, no trigger's timer counts, game time stands; its update and
        // LevelTick go on), whatever SetPauseAllowed says, until it is let run again: then a pausing
        // window still open keeps the pause while the game pauses, until it closes (the game's Pause
        // and Unpause, patched with the hold at the latest, tell). False when this game build has no
        // such pause or it cannot be patched (logged).
        static bool SetLevelHeld(bool held);
        // Opens the town window of the town with that object id as an entry's end does (posted:
        // the game opens it in its next frames). False when this game build has no such message.
        static bool PostTownWindow(std::int32_t townId);
        // The HUD's horn icon for that town on (nearby) or off, as the town's location handlers post
        // it ([town] nearby-town-message). False when this game build has no such message.
        static bool PostNearbyTown(std::int32_t townId, bool nearby);
        // Posts an application message as the game's own posts do: its first two numbers, a text (an engine
        // string; null: empty) and empty data. False before the application exists.
        static bool Post(std::uint32_t message, std::int32_t first = 0, std::int32_t second = 0,
                         const void* text = nullptr);
        // The interface's notice of the object's death, sent as Obj::SetDead sends it, for an object
        // flagged dead whose death did not run in this game: one loaded so (its flags as they were
        // saved) stays in the interface's lists its creation filled (the radar's marks). Nothing else
        // of a death (no game event). False: no such object, not flagged dead, not in this game build.
        static bool SendObjectDeadNotice(std::int32_t objectId);

        // The name of the player profile in use (data\profiles\<name>); "" when there is none.
        // The engine's text: valid until the profile changes.
        static const char* GetProfileName();
        // Makes the profile of that name (data\profiles\<name>) the one in use, as the Change
        // Profile dialog's Select does (the one in use saved first); true when it is in use after.
        static bool SetProfile(const char* name);
        static int RenameProfile(const char* name);  // EngineProtocolProfileRename

        // false: the game does not pause (menus, town, talks, message boxes, F8) and a pause
        // that is on ends now; true: it pauses as before (from the next window that pauses).
        // False when the pause cannot be patched (logged).
        static bool SetPauseAllowed(bool allowed);
        // GamePauseEvent: patches Pause and Unpause. False (and why) when it cannot.
        static bool InstallPauseEvents(std::string& errorMessage);

        // Writes the engine data's [test-patches] entry name over the game's code (test aids
        // applied in memory, so the executable on disk stays the original). False (logged) when it cannot.
        static bool ApplyTestPatch(const char* name);
        // The game goes on while its window is not active (pump-never-wait and run-update-inactive, [test-patches]),
        // or stops again as the game does; a patch ApplyTestPatch wrote stays (Headless, test copies). False (logged)
        // when it cannot.
        static bool SetRunWhileInactive(bool run);

        // Closes WinMain's single-instance mutex, so another game can start on this PC (it
        // exits at once while the mutex exists). False when this game build has none (logged).
        static bool ReleaseSingleInstanceMutex();

    private:
        // int __thiscall MainMenuUI::Setup()
        static int __fastcall MainMenuSetup(std::uintptr_t menu, std::uintptr_t unused);
        using MainMenuSetupFunction = int(__fastcall*)(std::uintptr_t menu, std::uintptr_t unused);
        static inline MainMenuSetupFunction originalMainMenuSetup = nullptr;
        static inline std::string versionArgument;         // InstallVersionLine's
        static inline std::string extensionCountArgument;  // InstallVersionLine's

        // int __thiscall PumpMessages(): 0 = WM_QUIT
        static int __fastcall PumpMessages(std::uintptr_t application, std::uintptr_t unused);
        static void LoadRequestedLevel();
        // void __thiscall Pause()
        static void __fastcall Pause(std::uintptr_t application, std::uintptr_t unused);
        // void __thiscall Unpause()
        static void __fastcall Unpause(std::uintptr_t application, std::uintptr_t unused);
        static bool InstallPause(std::string& errorMessage);
        // The in-game menu's look switch: void __stdcall (UI manager (ecx), on (eax)).
        static void __stdcall SetMenuLookHook(std::uintptr_t manager, std::uintptr_t on);
        static void DrawWorldBehindMenu();
        // GamePauseEvent when the game's pausing windows open or are all gone.
        static void SetPauseRequested(bool requested);
        static void EndPause();
        static void HoldLevel();

        using PumpMessagesFunction = int(__fastcall*)(std::uintptr_t application, std::uintptr_t unused);
        static inline PumpMessagesFunction originalPumpMessages = nullptr;
        using PauseFunction = void(__fastcall*)(std::uintptr_t application, std::uintptr_t unused);
        static inline PauseFunction originalPause = nullptr;
        static inline PauseFunction originalUnpause = nullptr;
        static inline std::uintptr_t originalSetMenuLook = 0;
        static inline bool pauseRequested = false;  // game thread: a pausing window is open
        static inline bool pauseAllowed = true;  // game thread
        static inline bool levelHeld = false;    // game thread: SetLevelHeld
        // the game timer passes time (its speed is not 0)
        static bool IsTimerRunning();
        static inline std::set<std::string> appliedTestPatches;  // by ApplyTestPatch: kept for good
        static inline std::uint32_t frameNumber = 0;  // game thread
    };
}
