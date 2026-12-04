// SettingsRegistry.cpp

#include "extensions/SettingsRegistry.h"

#include "EngineProtocol.h"
#include "engine/ApplicationHooks.h"
#include "logging/Log.h"

#include <toml++/toml.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace
{
    std::vector<std::unique_ptr<SettingsRegistry::Page>> pages;
    std::string loadedProfile;  // the profile the values are of

    bool IsValidId(std::string_view id)
    {
        return !id.empty() && std::ranges::all_of(id, [](char character)
                                                  {
                                                      return (character >= 'a' && character <= 'z') ||
                                                             (character >= 'A' && character <= 'Z') ||
                                                             (character >= '0' && character <= '9') ||
                                                             character == '-' || character == '_';
                                                  });
    }

    // data\profiles\<profile>\extensions\<extension>.toml; empty without a profile
    std::filesystem::path GetFile(const SettingsRegistry::Page& page)
    {
        if (loadedProfile.empty())
        {
            return {};
        }
        // the engine's names are ANSI, as the game names the profile's folder
        return EngineProtocol::GetGameDirectory() / "data" / "profiles" / std::filesystem::path(loadedProfile) /
               "extensions" / (page.extensionName + ".toml");
    }

    // For the log: path::string() throws for a character outside the ANSI code page.
    std::string ToUtf8(const std::filesystem::path& path)
    {
        const std::u8string text = path.u8string();
        return {text.begin(), text.end()};
    }

    void Notify(const SettingsRegistry::Page& page, const SettingsRegistry::Setting& setting)
    {
        if (page.function != nullptr)
        {
            page.function(page.context, setting.id.c_str(), setting.value);
        }
    }

    SettingsRegistry::Setting* Find(SettingsRegistry::Page& page, std::string_view id)
    {
        const auto setting = std::ranges::find(page.settings, id, &SettingsRegistry::Setting::id);
        return setting != page.settings.end() ? &*setting : nullptr;
    }
}

bool SettingsRegistry::SetPage(const void* owner, std::string_view extensionName, std::string_view title,
                                EngineProtocolSettingChangedFunction function, void* context)
{
    FollowProfile();
    Page* page = FindPage(owner);
    if (page == nullptr)
    {
        pages.push_back(std::make_unique<Page>());
        page = pages.back().get();
        page->owner = owner;
        page->extensionName = std::string(extensionName);
    }
    page->title = title.empty() ? page->extensionName : std::string(title);
    page->function = function;
    page->context = context;
    return true;
}

bool SettingsRegistry::AddSetting(const void* owner, const EngineProtocolSetting& source)
{
    FollowProfile();
    Page* const page = FindPage(owner);
    const std::string_view id = source.id != nullptr ? source.id : "";
    const char* problem = nullptr;
    if (page == nullptr)
    {
        problem = "no settings page (SetSettingsPage first)";
    }
    else if (!IsValidId(id))
    {
        problem = "the id must be letters, digits, '-' or '_'";
    }
    else if (Find(*page, id) != nullptr)
    {
        problem = "a setting with that id exists";
    }
    else if (source.type < EngineProtocolSetting_Toggle || source.type > EngineProtocolSetting_Key)
    {
        problem = "unknown type";
    }
    else if (source.type == EngineProtocolSetting_Slider && source.maximum <= source.minimum)
    {
        problem = "a slider needs minimum < maximum";
    }
    else if (source.type == EngineProtocolSetting_Choice && (source.choices == nullptr || source.choiceCount <= 0))
    {
        problem = "a choice needs choices";
    }
    if (problem != nullptr)
    {
        Log::Write("settings: '{}' not added: {}", id, problem);
        return false;
    }

    Setting setting;
    setting.type = source.type;
    setting.id = std::string(id);
    setting.label = source.label != nullptr && source.label[0] != '\0' ? source.label : setting.id;
    setting.minimum = source.minimum;
    setting.maximum = source.maximum;
    if (setting.type == EngineProtocolSetting_Choice)
    {
        for (std::int32_t index = 0; index < source.choiceCount; ++index)
        {
            setting.choices.emplace_back(source.choices[index] != nullptr ? source.choices[index] : "");
        }
    }
    setting.defaultValue = Clamp(setting, source.defaultValue);
    setting.value = setting.defaultValue;
    page->settings.push_back(std::move(setting));
    Load(*page);  // its value in the profile's file
    return true;
}

std::int32_t SettingsRegistry::GetValue(const void* owner, std::string_view id, std::int32_t defaultValue)
{
    FollowProfile();
    Page* const page = FindPage(owner);
    const Setting* const setting = page != nullptr ? Find(*page, id) : nullptr;
    return setting != nullptr ? setting->value : defaultValue;
}

bool SettingsRegistry::SetValue(const void* owner, std::string_view id, std::int32_t value)
{
    FollowProfile();
    Page* const page = FindPage(owner);
    Setting* const setting = page != nullptr ? Find(*page, id) : nullptr;
    if (setting == nullptr)
    {
        return false;
    }
    SetValue(*page, static_cast<std::size_t>(setting - page->settings.data()), value);
    return true;
}

void SettingsRegistry::SetValue(Page& page, std::size_t index, std::int32_t value)
{
    if (index >= page.settings.size())
    {
        return;
    }
    Setting& setting = page.settings[index];
    value = Clamp(setting, value);
    if (value == setting.value)
    {
        return;
    }
    setting.value = value;
    Save(page);
    Notify(page, setting);
}

void SettingsRegistry::RemoveAllOf(const void* owner)
{
    std::erase_if(pages, [owner](const std::unique_ptr<Page>& page) { return page->owner == owner; });
}

const std::vector<std::unique_ptr<SettingsRegistry::Page>>& SettingsRegistry::GetPages()
{
    FollowProfile();
    return pages;
}

SettingsRegistry::Page* SettingsRegistry::FindPage(const void* owner)
{
    const auto page = std::ranges::find(pages, owner, &Page::owner);
    return page != pages.end() ? page->get() : nullptr;
}

std::int32_t SettingsRegistry::Clamp(const Setting& setting, std::int32_t value)
{
    switch (setting.type)
    {
    case EngineProtocolSetting_Toggle:
        return value != 0 ? 1 : 0;
    case EngineProtocolSetting_Slider:
        return std::clamp(value, setting.minimum, setting.maximum);
    case EngineProtocolSetting_Choice:
        return std::clamp(value, 0, static_cast<std::int32_t>(setting.choices.size()) - 1);
    case EngineProtocolSetting_Key:
        return value >= 0 && value <= 0xFF ? value : 0;
    default:
        return value;
    }
}

void SettingsRegistry::FollowProfile()
{
    const std::string profile = Engine::ApplicationHooks::GetProfileName();
    if (profile == loadedProfile)
    {
        return;
    }
    loadedProfile = profile;
    Log::Write("settings: profile '{}'", profile);
    for (const std::unique_ptr<Page>& page : pages)
    {
        std::vector<std::int32_t> before;
        for (Setting& setting : page->settings)
        {
            before.push_back(setting.value);
            setting.value = setting.defaultValue;  // what the profile's file does not have
        }
        Load(*page);
        for (std::size_t index = 0; index < page->settings.size(); ++index)
        {
            if (page->settings[index].value != before[index])
            {
                Notify(*page, page->settings[index]);
            }
        }
    }
}

void SettingsRegistry::Load(Page& page)
{
    const std::filesystem::path file = GetFile(page);
    std::error_code error;
    if (file.empty() || !std::filesystem::exists(file, error))
    {
        return;
    }
    toml::parse_result parsed = toml::parse_file(file.u8string());
    if (!parsed)
    {
        Log::Write("settings: {} not read: {}", ToUtf8(file), parsed.error().description());
        return;
    }
    for (Setting& setting : page.settings)
    {
        if (const std::optional<std::int64_t> value = parsed.table()[setting.id].value<std::int64_t>())
        {
            setting.value =
                Clamp(setting, static_cast<std::int32_t>(std::clamp<std::int64_t>(*value, INT32_MIN, INT32_MAX)));
        }
    }
}

void SettingsRegistry::Save(const Page& page)
{
    const std::filesystem::path file = GetFile(page);
    if (file.empty())
    {
        return;  // no profile: the values last until the game ends
    }
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::ofstream stream(file, std::ios::binary | std::ios::trunc);
    if (!stream)
    {
        Log::Write("settings: {} not written", ToUtf8(file));
        return;
    }
    stream << "# " << page.title << ": the settings of " << page.extensionName
           << " for this profile (the Options' Extensions tab writes them)\n";
    for (const Setting& setting : page.settings)
    {
        stream << setting.id << " = " << setting.value << '\n';
    }
}
