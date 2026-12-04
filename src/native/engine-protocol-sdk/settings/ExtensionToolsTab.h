// ExtensionToolsTab.h
//
// An extension's page in the game's Options: EngineProtocol adds an "Extensions" tab under the
// game's Video / Sound / Control / Game tabs, which lists every extension that registered a tab;
// picking one opens its page, built in the look of the game's own pages. Derive from
// ExtensionToolsTab, describe the settings and keys in Describe, and register it in Start:
//
//     class MyToolsTab : public ExtensionToolsTab
//     {
//     public:
//         std::string GetTitle() const override { return "My Extension"; }
//
//         void Describe(ExtensionSettings& settings) override
//         {
//             openKey = &settings.AddKey("open-window", "Open the window", KeySetting::F6);
//             volume = &settings.AddSlider("volume", "Volume", 0, 10, 7);
//             volume->OnChanged([](int value) { Mixer::SetVolume(value / 10.0f); });
//         }
//
//         KeySetting* openKey = nullptr;
//         SliderSetting* volume = nullptr;
//     };
//
//     bool Start() override                                  // MyExtension : EngineExtension
//     {
//         tab = RegisterToolsTab(std::make_unique<MyToolsTab>());
//         ...
//     }
//
//     EventResult OnKeyboardInput(const KeyboardInputEvent& event)   // an EngineListener
//     {
//         return tab != nullptr && tab->openKey->Matches(event) ? (Open(), EventResult::Block)
//                                                                : EventResult::Continue;
//     }
//
// As on the game's pages, a toggle is a check box, a slider a slider between its step buttons and
// a choice a combo box, one row each, and a change counts at once. The keys are a list under
// them, as the game's key bindings: the player picks a line and presses the key (Esc keeps the
// old one), Apply saves the changed keys, Default takes the tab's own keys. Every value is the
// player profile's (data\profiles\<profile>\extensions\<extension>.toml), as the game keeps its
// options and key bindings per profile: Get... reads the current one (no file access), OnChanged
// is told of each change, from the page or because another profile is in use. Main thread.

#pragma once

#include "EngineProtocolApi.h"
#include "listeners/EngineEvents.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

class Setting
{
public:
    Setting(const Setting&) = delete;
    Setting& operator=(const Setting&) = delete;
    virtual ~Setting() = default;

    const std::string& GetId() const { return id; }
    EngineProtocolSettingType GetType() const { return type; }

    // The profile's value (a toggle 0 / 1, a slider's position, a choice's index, a key's code).
    std::int32_t GetValue() const;
    // Sets it as the player would (kept in range, saved, shown on the page); OnChanged follows.
    void SetValue(std::int32_t value);

protected:
    Setting(std::string id, EngineProtocolSettingType type) : id(std::move(id)), type(type) {}

private:
    friend class ExtensionSettings;
    friend class ExtensionToolsTab;
    virtual void Changed(std::int32_t value) = 0;

    std::string id;
    EngineProtocolSettingType type;
    std::int32_t defaultValue = 0;
};

// On / off: a check box.
class ToggleSetting : public Setting
{
public:
    explicit ToggleSetting(std::string id) : Setting(std::move(id), EngineProtocolSetting_Toggle) {}

    bool IsOn() const { return GetValue() != 0; }
    void OnChanged(std::function<void(bool on)> listener) { changed = std::move(listener); }

private:
    void Changed(std::int32_t value) override
    {
        if (changed)
        {
            changed(value != 0);
        }
    }

    std::function<void(bool)> changed;
};

// A whole number from minimum to maximum: a slider (and its step buttons).
class SliderSetting : public Setting
{
public:
    explicit SliderSetting(std::string id) : Setting(std::move(id), EngineProtocolSetting_Slider) {}

    int Get() const { return GetValue(); }
    void OnChanged(std::function<void(int value)> listener) { changed = std::move(listener); }

private:
    void Changed(std::int32_t value) override
    {
        if (changed)
        {
            changed(value);
        }
    }

    std::function<void(int)> changed;
};

// One of a list of texts: a combo box. The value is the index of the chosen text.
class ChoiceSetting : public Setting
{
public:
    explicit ChoiceSetting(std::string id) : Setting(std::move(id), EngineProtocolSetting_Choice) {}

    int GetIndex() const { return GetValue(); }
    void OnChanged(std::function<void(int index)> listener) { changed = std::move(listener); }

private:
    void Changed(std::int32_t value) override
    {
        if (changed)
        {
            changed(value);
        }
    }

    std::function<void(int)> changed;
};

// A key: its DirectInput code (DIK_*, KeyboardInputEvent::keyCode); 0 none. A line of the key
// list.
class KeySetting : public Setting
{
public:
    // A few DirectInput key codes (the rest: dinput.h's DIK_*).
    static constexpr int None = 0x00;
    static constexpr int Escape = 0x01;
    static constexpr int Backspace = 0x0E;
    static constexpr int Tab = 0x0F;
    static constexpr int Enter = 0x1C;
    static constexpr int KeypadEnter = 0x9C;
    static constexpr int Space = 0x39;
    static constexpr int T = 0x14;
    static constexpr int Y = 0x15;
    static constexpr int U = 0x16;
    static constexpr int F5 = 0x3F;
    static constexpr int F6 = 0x40;
    static constexpr int CapsLock = 0x3A;

    explicit KeySetting(std::string id) : Setting(std::move(id), EngineProtocolSetting_Key) {}

    int GetKeyCode() const { return GetValue(); }
    // The event is this key going down.
    bool Matches(const KeyboardInputEvent& event) const { return event.pressed != 0 && Matches(event.keyCode); }
    bool Matches(int keyCode) const { return keyCode != None && keyCode == GetKeyCode(); }

    std::string GetKeyName() const { return GetKeyName(GetKeyCode()); }
    // The English name of a key code ("T", "Enter", "Num 5", ...; "none" for 0).
    static std::string GetKeyName(int keyCode);

    void OnChanged(std::function<void(int keyCode)> listener) { changed = std::move(listener); }

private:
    void Changed(std::int32_t value) override
    {
        if (changed)
        {
            changed(value);
        }
    }

    std::function<void(int)> changed;
};

// What Describe adds the settings with, in the order the page shows them (the keys in the list
// under the other settings). An id is the setting's name in the profile's file: letters, digits,
// '-' and '_', one per tab. A label, a choice and the title written "^id^" show the text of id
// (EngineTexts), in the player's language. A setting that cannot be added (a used id) is still
// returned, with its default as its value (logged).
class ExtensionSettings
{
public:
    ToggleSetting& AddToggle(std::string_view id, std::string_view label, bool on);
    SliderSetting& AddSlider(std::string_view id, std::string_view label, int minimum, int maximum, int value);
    ChoiceSetting& AddChoice(std::string_view id, std::string_view label, const std::vector<std::string>& choices,
                             int index);
    KeySetting& AddKey(std::string_view id, std::string_view label, int keyCode);

private:
    friend class ExtensionToolsTab;
    explicit ExtensionSettings(std::vector<std::unique_ptr<Setting>>& settings) : settings(settings) {}

    template <typename Kind>
    Kind& Add(std::string_view id, std::string_view label, std::int32_t value, std::int32_t minimum,
              std::int32_t maximum, const std::vector<std::string>* choices);

    std::vector<std::unique_ptr<Setting>>& settings;
};

class ExtensionToolsTab
{
public:
    ExtensionToolsTab() = default;
    ExtensionToolsTab(const ExtensionToolsTab&) = delete;
    ExtensionToolsTab& operator=(const ExtensionToolsTab&) = delete;
    virtual ~ExtensionToolsTab() = default;

    // Its line in the list of extensions and the title of its page; the extension's name by default.
    virtual std::string GetTitle() const;
    // Adds its settings (once, when it is registered).
    virtual void Describe(ExtensionSettings& settings) = 0;
    // After each change of a setting (its own OnChanged first).
    virtual void OnSettingChanged(const Setting& setting) { (void)setting; }

    // What EngineExtension::RegisterToolsTab and the extension's stop call.
    bool Start();
    void Stop();

private:
    static void ENGINE_PROTOCOL_CALL Changed(void* context, const char* settingId, std::int32_t value);

    std::vector<std::unique_ptr<Setting>> settings;
};
