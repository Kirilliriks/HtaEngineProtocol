// OptionsWindow.h
//
// The "Extensions" tab of the game's Options (OptionsWnd, uiwindows IW_WND_OPTIONS): the
// extensions' settings pages (SettingsRegistry) in the look of the game's own pages.
//
// The options window gets a fifth tab button under the game's four (data\engine-protocol\ui\
// extensionstabbutton.xml). Its tab is shown as the game shows one: the game's page leaves
// (SelectNoTab, which asks the control page about unapplied key bindings), then the Extensions page becomes
// the window's child, in front, while the tab is selected. Its first page lists the extensions;
// Settings (or a double click) opens one extension's page: a row per setting from y 205, 36
// pixels each (a check box, a slider between its step buttons, a combo box), then the keys as
// a list (pick a line, press the key; Apply / Default). A row's change is saved at once; the
// keys on Apply, and leaving the page with changed keys asks first, as the game's key bindings.
//
// Installed with the first settings page: the UI manager's window creation (the options window
// gets its button), the UI messages (the tab's commands and the key a line waits for) and
// OptionsWnd::OnHide (the tab closes with the window). Main thread.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class OptionsWindow
    {
    public:
        OptionsWindow() = delete;

        static bool Install(std::string& errorMessage);
        static bool IsInstalled() { return installed; }

        // From UserInterface's hooks: a window of uiwindows.xml was created; a command for a window
        // (true: it was the tab's own, not delivered); a key went down (true: a key line took it).
        static void OnWindowCreated(std::uintptr_t window);
        static bool OnCommand(std::uintptr_t target, std::uintptr_t sender, std::int32_t commandType);
        static bool OnKeyDown(int keyCode);

        // A value changed elsewhere (SetSettingValue, another profile): the page shows it.
        static void ShowValues();
        // The extension's page goes (the extension is unloaded).
        static void Forget(const void* owner);

    private:
        // void __thiscall OptionsWnd::OnHide()
        static void __fastcall OnHide(std::uintptr_t window, std::uintptr_t unused);

        using OnHideFunction = void(__fastcall*)(std::uintptr_t window, std::uintptr_t unused);
        static inline OnHideFunction originalOnHide = nullptr;
        static inline bool installed = false;
    };
}
