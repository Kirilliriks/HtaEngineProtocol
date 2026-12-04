// SettingsRegistry.h
//
// The extensions' settings pages (EngineProtocolApi SetSettingsPage / AddSetting): what each page
// holds and its values. Values are kept per player profile, as the game keeps its own options
// and key bindings, in data\profiles\<profile>\extensions\<extension>.toml (one "id = value" line
// each); another profile's values are loaded the next time one is read once the game uses it.
// Engine::OptionsWindow shows the pages in the game's Options ("Extensions" tab). Main thread.

#pragma once

#include "EngineProtocolApi.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

class SettingsRegistry
{
public:
    SettingsRegistry() = delete;

    struct Setting
    {
        EngineProtocolSettingType type = EngineProtocolSetting_Toggle;
        std::string id;
        std::string label;
        std::int32_t defaultValue = 0;
        std::int32_t minimum = 0;
        std::int32_t maximum = 0;
        std::vector<std::string> choices;
        std::int32_t value = 0;
    };

    struct Page
    {
        const void* owner = nullptr;  // the extension
        std::string extensionName;
        std::string title;
        EngineProtocolSettingChangedFunction function = nullptr;
        void* context = nullptr;
        std::vector<Setting> settings;
    };

    static bool SetPage(const void* owner, std::string_view extensionName, std::string_view title,
                        EngineProtocolSettingChangedFunction function, void* context);
    static bool AddSetting(const void* owner, const EngineProtocolSetting& setting);
    static std::int32_t GetValue(const void* owner, std::string_view id, std::int32_t defaultValue);
    static bool SetValue(const void* owner, std::string_view id, std::int32_t value);
    // The same for a setting of a page (the Options window): kept in range, saved, and the
    // extension is told when it changed.
    static void SetValue(Page& page, std::size_t index, std::int32_t value);
    static void RemoveAllOf(const void* owner);

    // The pages in the order the extensions made them, with the values of the profile in use.
    static const std::vector<std::unique_ptr<Page>>& GetPages();
    static Page* FindPage(const void* owner);

    // A setting's value in its range (a slider's minimum .. maximum, a choice's index, ...).
    static std::int32_t Clamp(const Setting& setting, std::int32_t value);

private:
    // Loads every page's values again when the game uses another profile than they are of.
    static void FollowProfile();
    static void Load(Page& page);
    static void Save(const Page& page);
};
