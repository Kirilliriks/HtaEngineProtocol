// UserInterface.h
//
// The game's interface: its UI manager (TruxxUiManager, app +0x8B4EC) keeps the windows of
// data\if\dialogs\uiwindows.xml (and those added later) by id, shows and hides them. A window
// (Wnd: ModalWnd, ButtonWnd, StringsListBoxWnd, ...) is an engine object made by the engine
// core's class factory and filled from a layout file (LoadDialog); a child sends its commands
// (a click, ...) to its parent through the UI system's message queue.
//
// Two engine functions are patched, each only once an extension listens: the UI manager's
// creation of one uiwindows.xml window (WindowCreatedEvent after it) and the UI system's
// delivery of a message (WindowCommandEvent before a command reaches its window). The rest
// are calls of the engine's own functions for the UI API (GetUiWindow, CreateUiWindow, ...).
// Both hooks also serve the Options' Extensions tab (OptionsWindow) once it is installed.
//
// The interface's screen: the coordinates of its windows, 1024 x 768 in the game's own builds. A
// build whose renderer maps another one (a 16:9 interface of 1920 x 1080, with layouts made for it)
// gets the layouts EngineProtocol and its extensions write for 1024 x 768 mapped onto it as such a
// build's own layouts are made: scaled by its height over 768 (GetLayoutScale), a full-screen window
// filling the screen, the rest kept in the middle or at the side of the screen it is near.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{
    class UserInterface
    {
    public:
        UserInterface() = delete;

        // The UI manager (TruxxUiManager); 0 before the game made it.
        static std::uintptr_t GetManager();

        static bool InstallCreation(std::string& errorMessage);  // WindowCreatedEvent
        static bool InstallCommands(std::string& errorMessage);  // WindowCommandEvent
        static bool InstallShowing(std::string& errorMessage);   // WindowShownEvent
        static bool InstallHiding(std::string& errorMessage);    // WindowHiddenEvent
        static bool InstallToFront(std::string& errorMessage);   // WindowToFrontEvent
        static bool InstallMotherPanelPages(std::string& errorMessage);  // MotherPanelPageEvent
        static bool InstallHudCounter(std::string& errorMessage);        // HudCounterEvent
        static bool InstallHelpShow(std::string& errorMessage);          // HelpShowEvent

        // The UI API (EngineProtocolApi), game thread only.
        static std::uintptr_t GetWindow(int windowId);
        static int GetWindowId(const char* windowName);
        // Where a layout's top window goes on a screen other than 1024 x 768: ByPosition keeps it at
        // the screen's left, middle or right as its centre lies in the left, middle or right third (a
        // popup in the middle, a HUD icon at the side), Centred in the middle (a part placed inside
        // a full-screen window that is itself centred). A full-screen window fills the screen either
        // way; its children are mapped as a centred window, every other child scales with its parent.
        enum class LayoutPlacement
        {
            ByPosition,
            Centred,
        };
        static std::uintptr_t CreateWindowFromLayout(const char* className, const char* layoutFile,
                                                     LayoutPlacement placement = LayoutPlacement::ByPosition);
        // The interface's screen size (1024 x 768 in the game's own builds); false (and 1024 x 768)
        // before the renderer exists.
        static bool GetScreenSize(float& width, float& height);
        // One unit of the interface in screen pixels, across and down, as the renderer maps the interface (its
        // cursor, [game] application-cursor, is in pixels); false before the renderer exists.
        static bool GetUiToScreenScale(float& x, float& y);
        // A layout's 1024 x 768 length on the interface's screen: its height over 768 (1 in the
        // game's own builds).
        static float GetLayoutScale();
        static constexpr float LayoutWidth = 1024.0f;   // the screen the layouts are written for
        static constexpr float LayoutHeight = 768.0f;
        static int AddWindow(std::uintptr_t window);
        static bool SetWindowVisible(int windowId, bool visible);
        static bool AddChildWindow(std::uintptr_t parent, std::uintptr_t child);
        static bool MoveChildWindowToFront(std::uintptr_t parent, std::uintptr_t child);
        // child is one of parent's direct children (the engine's IsDirectChild: it walks parent's
        // list of children and only compares, so a child that is gone is fine; parent must be a live
        // window). The way to check that a window an extension made or found is still where it was:
        // the UI system's table of live windows (IsWindowAlive) holds only the windows that took a
        // message id, the engine asks it about its messages' windows only, and its lookups of child
        // windows that never took one (a bar's npc list, a map's mark) broke in the engine (an access
        // violation in the table's find, reading outside its buckets).
        static bool IsChildWindow(std::uintptr_t parent, std::uintptr_t child);
        static int AddListBoxItem(std::uintptr_t listBox, const char* text);
        static void ClearListBox(std::uintptr_t listBox);
        // size: the width and height text takes in window's font (MeasureUiText). False when it
        // cannot be measured.
        static bool MeasureText(std::uintptr_t window, const char* text, float wrapWidth, float* size);
        // The window still exists (the UI system's check of a message's sender and target): a window
        // kept between frames may be gone (a level's load makes the interface again).
        static bool IsWindowAlive(std::uintptr_t window);
        // An object of the engine class of that name as the engine core makes one by its name (a
        // window class: an empty window); 0 when there is no such class. DeleteObject: its deleting
        // destructor (function table +0), as the engine deletes a window it made so.
        static std::uintptr_t CreateObject(const char* className);
        static void DeleteObject(std::uintptr_t object);
        // The panel of the inventory, journal and town (MotherPanel, IW_DLG_MOTHER_PANEL): its open
        // page while it is shown (-1: hidden, or none); and a page opened as its tab buttons open
        // it (7: the town's own page), the panel shown first when it is hidden.
        static int GetMotherPanelPage();
        static bool ShowMotherPanelPage(int page);
        // ComboBoxWnd: selects the first item with this item data, as a player's choice; its index,
        // -1 when none has it.
        static int SelectComboBoxData(std::uintptr_t comboBox, std::int32_t data);
        // ComboBoxWnd: the item data of its selected item, -1 when none is selected.
        static int GetComboBoxSelectedData(std::uintptr_t comboBox);
        // A model window of className (ItemModelWnd, NpcModelWnd) made from a layout's ModelWnd
        // (pattern) as the game's dialogs make one: in the pattern's parent, in front of it, where the
        // pattern is; 0 when it failed (logged).
        static std::uintptr_t CreateModelWindow(std::uintptr_t pattern, const char* className);
        // A digit window (ElectronicDigitalWnd) made from a layout's window (pattern) as the radar makes its
        // distance lines: in the pattern's parent, in the pattern's place (the pattern deleted), the pattern's
        // ImageWnd siblings named <its name>_0, _1, ... its places, their pictures large or small. 0 when it
        // failed (logged).
        static std::uintptr_t CreateDigitalWindow(std::uintptr_t pattern, bool largeSymbols);
        // A digit window shows number in width places, blank to its left (the radar's distances); a negative
        // number: every place blank. False for another window, or a number longer than width (cut to it).
        static bool SetDigitalWindowNumber(std::uintptr_t window, int number, int width);
        // A digit window's places drawn in that colour (ARGB), as the game colours them ([digital-window]
        // set-color). False for another window.
        static bool SetDigitalWindowColor(std::uintptr_t window, std::uint32_t argb);
        // The window's picture from that file (a path from the game's folder, as a layout's backimage), loaded
        // through the window's own SetBackImage ([window] back-image-function). False for no window, or when the
        // game did not load it.
        static bool SetWindowBackImage(std::uintptr_t window, const char* file);
        // The window's layout animation, the show or the hide one, played as the radar slides a distance line
        // out and back: the window stays in its parent and ends at the animation's end point (at once while it
        // is not on the screen), whatever the layout's animationEnabled says.
        static void PlayWindowAnimation(std::uintptr_t window, bool show);
        // A model window (ItemModelWnd, its NpcModelWnd) shows the character modelName (an id of
        // data\models\animmodels.xml) with skin and cfg, idling: item-set-model, then what
        // NpcModelWnd::SetNpc does after it. False for another window, an unknown model or a game
        // build without them (logged).
        static bool ShowModelCharacter(std::uintptr_t window, const char* modelName, std::int32_t skin, std::int32_t cfg);
        // A model window's skin, as its model limited it; -1 for another window.
        static int GetModelSkin(std::uintptr_t window);
        // How many skins a model window's model has; -1 for another window or none shown.
        static int GetModelSkinCount(std::uintptr_t window);
        static int GetModelTextureSetCount(std::uintptr_t window);
        static void SetButtonPressed(std::uintptr_t button, bool pressed);
        // The model's parts (its skin a digit per part, the first the most significant): their
        // number, and each one's variant count into counts (up to capacity); -1 without a model.
        static int GetModelSkinParts(std::uintptr_t window, std::int32_t* counts, int capacity);
        // Loads the animated models of these ids (data\models\animmodels.xml) that are not loaded, as a
        // servers file's AnimatedModelsServer node does, keeping every loaded one: they come after them
        // (no index changes, no model window's model freed). A level's load keeps only the models its
        // servers files name. How many were loaded; -1 when they cannot be (logged).
        static int LoadAnimatedModels(const char* const* modelNames, int count);
        // The animated model of this id (data\models\animmodels.xml) is loaded (a servers file named it).
        static bool IsModelLoaded(const char* modelName);
        // StringsListBoxWnd: selects the item of that index (its SetSelection); false for none such.
        static bool SelectListBoxItem(std::uintptr_t listBox, int index);
        // ComboBoxWnd: an item added at the end (its index, -1 when it failed), all items removed, the
        // item of that index selected (false: none such), the selected index (-1: none).
        static int AddComboBoxItem(std::uintptr_t comboBox, const char* text);
        static bool ClearComboBox(std::uintptr_t comboBox);
        static bool SelectComboBoxItem(std::uintptr_t comboBox, int index);
        static int GetComboBoxSelection(std::uintptr_t comboBox);
        // The interface sound of this name (uischema2.xml's SoundInfo), as the game's own windows
        // play theirs; false when it did not play (no sound, sounds off, an unknown name).
        static bool PlaySound(const char* soundName);
        // The window the keys go to first (the keyboard focus, or the top modal window when the
        // focus is not inside it); 0 when they go to the game (the root window itself).
        static std::uintptr_t GetKeyboardWindow();

        // For OptionsWindow, game thread only.
        static bool RemoveChildWindow(std::uintptr_t parent, std::uintptr_t child);
        static void SetWindowHideAnimationSkipped(std::uintptr_t window, bool skipped);  // a hide then ends at once
        static void SetWindowPane(std::uintptr_t window, const char* paneName);  // its look, e.g. PaneBtnOptionsSel
        // The game's message box (a modal dialog over everything) and the button the player pressed.
        static constexpr int MessageBoxYesNoCancel = 3;
        static constexpr int MessageBoxYes = 1;
        static constexpr int MessageBoxNo = 2;
        static constexpr int MessageBoxCancel = 3;  // also when it could not be shown
        static int ShowMessageBox(const char* text, int buttons);
        // A line of the fading messages' list (the left side: money, items, "Game saved"): the text of
        // that string id with its %1d, %2d, ... filled from numbers, as Lua AddFadingMsgByStrIdFormatted
        // adds it. False: no UI manager, not in this game build.
        static bool AddFadingMessageById(const char* textId, const std::int32_t* numbers, int count);

    private:
        static void MapLayout(std::uintptr_t window, LayoutPlacement placement);
        // bool __fastcall (UI manager)::LoadWindowResource(WindowResourceInfo*, ui manager)
        static int __fastcall LoadWindowResource(std::uintptr_t resource, std::uintptr_t manager);
        // int __thiscall (UI system)::DispatchMessage(Message*), ret 0x4
        static int __fastcall DispatchUiMessage(std::uintptr_t system, std::uintptr_t unused, std::uintptr_t message);
        // __thiscall (UI manager's base)::Show(int id, int, int, int pause, int* out), ret 0x14
        static int __fastcall ShowWindowHook(std::uintptr_t base, std::uintptr_t unused, std::int32_t windowId,
                                             std::int32_t a3, std::int32_t a4, std::int32_t pause, std::uintptr_t out);

        using LoadWindowResourceFunction = int(__fastcall*)(std::uintptr_t resource, std::uintptr_t manager);
        using DispatchUiMessageFunction = int(__fastcall*)(std::uintptr_t system, std::uintptr_t unused,
                                                           std::uintptr_t message);
        static inline LoadWindowResourceFunction originalLoadWindowResource = nullptr;
        static inline DispatchUiMessageFunction originalDispatchUiMessage = nullptr;
        using ShowWindowFunction = int(__fastcall*)(std::uintptr_t base, std::uintptr_t unused, std::int32_t windowId,
                                                    std::int32_t a3, std::int32_t a4, std::int32_t pause,
                                                    std::uintptr_t out);
        static inline ShowWindowFunction originalShowWindow = nullptr;
        // __thiscall (UI manager's base)::Hide(int id, int, int, int), ret 0x10
        static int __fastcall HideWindowHook(std::uintptr_t base, std::uintptr_t unused, std::int32_t windowId,
                                             std::int32_t a2, std::int32_t a3, std::int32_t a4);
        using HideWindowFunction = int(__fastcall*)(std::uintptr_t base, std::uintptr_t unused, std::int32_t windowId,
                                                    std::int32_t a2, std::int32_t a3, std::int32_t a4);
        static inline HideWindowFunction originalHideWindow = nullptr;
        // the HUD's refresh of its quest countdown (the HUD in esi): HudCounterEvent after it
        static void __stdcall HudRefreshCounterHook(std::uintptr_t hud);
        static inline std::uintptr_t originalHudRefreshCounter = 0;
        // void __stdcall ShowHelp(HelpManager*, const CStr* helpId, bool), ret 0xC: HelpShowEvent before it
        static void __stdcall ShowHelpHook(std::uintptr_t manager, std::uintptr_t helpId, std::int32_t flag);
        using ShowHelpFunction = void(__stdcall*)(std::uintptr_t manager, std::uintptr_t helpId, std::int32_t flag);
        static inline ShowHelpFunction originalShowHelp = nullptr;
        // the mother panel's OpenPage (the panel in ecx, the page in eax, show) and ShowTown (the panel
        // in eax): MotherPanelPageEvent after them
        static void __stdcall OpenPageHook(std::uintptr_t panel, std::int32_t page, std::int32_t show);
        static void __stdcall ShowTownHook(std::uintptr_t panel);
        static inline std::uintptr_t originalOpenPage = 0;
        static inline std::uintptr_t originalShowTown = 0;
        // void __thiscall Obj::MoveChildToFront(Obj* child), ret 0x4
        static void __fastcall MoveChildToFrontHook(std::uintptr_t parent, std::uintptr_t unused, std::uintptr_t child);
        using MoveChildToFrontHookFunction = void(__fastcall*)(std::uintptr_t parent, std::uintptr_t unused,
                                                               std::uintptr_t child);
        static inline MoveChildToFrontHookFunction originalMoveChildToFront = nullptr;
        static inline bool movingOwn = false;  // MoveChildWindowToFront runs: no event for it
    };
}
