// ExtensionToolsTab.cpp

#include "settings/ExtensionToolsTab.h"

#include "EngineProtocol.h"
#include "logging/Log.h"

#include <array>
#include <format>
#include <string_view>

namespace
{
    // DirectInput key codes -> English names (the keyboard's layout does not change them)
    constexpr std::array<std::pair<int, std::string_view>, 104> KeyNames{{
        {0x01, "Esc"},        {0x02, "1"},           {0x03, "2"},         {0x04, "3"},           {0x05, "4"},
        {0x06, "5"},          {0x07, "6"},           {0x08, "7"},         {0x09, "8"},           {0x0A, "9"},
        {0x0B, "0"},          {0x0C, "-"},           {0x0D, "="},         {0x0E, "Backspace"},   {0x0F, "Tab"},
        {0x10, "Q"},          {0x11, "W"},           {0x12, "E"},         {0x13, "R"},           {0x14, "T"},
        {0x15, "Y"},          {0x16, "U"},           {0x17, "I"},         {0x18, "O"},           {0x19, "P"},
        {0x1A, "["},          {0x1B, "]"},           {0x1C, "Enter"},     {0x1D, "Left Ctrl"},   {0x1E, "A"},
        {0x1F, "S"},          {0x20, "D"},           {0x21, "F"},         {0x22, "G"},           {0x23, "H"},
        {0x24, "J"},          {0x25, "K"},           {0x26, "L"},         {0x27, ";"},           {0x28, "'"},
        {0x29, "`"},          {0x2A, "Left Shift"},  {0x2B, "\\"},        {0x2C, "Z"},           {0x2D, "X"},
        {0x2E, "C"},          {0x2F, "V"},           {0x30, "B"},         {0x31, "N"},           {0x32, "M"},
        {0x33, ","},          {0x34, "."},           {0x35, "/"},         {0x36, "Right Shift"}, {0x37, "Num *"},
        {0x38, "Left Alt"},   {0x39, "Space"},       {0x3A, "Caps Lock"}, {0x3B, "F1"},          {0x3C, "F2"},
        {0x3D, "F3"},         {0x3E, "F4"},          {0x3F, "F5"},        {0x40, "F6"},          {0x41, "F7"},
        {0x42, "F8"},         {0x43, "F9"},          {0x44, "F10"},       {0x45, "Num Lock"},    {0x46, "Scroll Lock"},
        {0x47, "Num 7"},      {0x48, "Num 8"},       {0x49, "Num 9"},     {0x4A, "Num -"},       {0x4B, "Num 4"},
        {0x4C, "Num 5"},      {0x4D, "Num 6"},       {0x4E, "Num +"},     {0x4F, "Num 1"},       {0x50, "Num 2"},
        {0x51, "Num 3"},      {0x52, "Num 0"},       {0x53, "Num ."},     {0x56, "<>"},          {0x57, "F11"},
        {0x58, "F12"},        {0x9C, "Num Enter"},   {0x9D, "Right Ctrl"}, {0xB5, "Num /"},      {0xB7, "Print Screen"},
        {0xB8, "Right Alt"},  {0xC5, "Pause"},       {0xC7, "Home"},      {0xC8, "Up"},          {0xC9, "Page Up"},
        {0xCB, "Left"},       {0xCD, "Right"},       {0xCF, "End"},       {0xD0, "Down"},        {0xD1, "Page Down"},
        {0xD2, "Insert"},     {0xD3, "Delete"},      {0xDB, "Left Win"},  {0xDC, "Right Win"},
    }};
}

std::int32_t Setting::GetValue() const
{
    return EngineProtocol::GetApi().GetSettingValue(EngineProtocol::GetSelf(), id.c_str(), defaultValue);
}

void Setting::SetValue(std::int32_t value)
{
    EngineProtocol::GetApi().SetSettingValue(EngineProtocol::GetSelf(), id.c_str(), value);
}

std::string KeySetting::GetKeyName(int keyCode)
{
    if (keyCode == None)
    {
        return "none";
    }
    for (const auto& [code, name] : KeyNames)
    {
        if (code == keyCode)
        {
            return std::string(name);
        }
    }
    return std::format("Key {:02X}", keyCode);
}

template <typename Kind>
Kind& ExtensionSettings::Add(std::string_view id, std::string_view label, std::int32_t value, std::int32_t minimum,
                             std::int32_t maximum, const std::vector<std::string>* choices)
{
    auto setting = std::make_unique<Kind>(std::string(id));
    setting->defaultValue = value;
    const std::string labelText(label);
    std::vector<const char*> choiceTexts;
    if (choices != nullptr)
    {
        for (const std::string& choice : *choices)
        {
            choiceTexts.push_back(choice.c_str());
        }
    }
    const EngineProtocolSetting description{sizeof(EngineProtocolSetting),
                                            setting->GetType(),
                                            setting->GetId().c_str(),
                                            labelText.c_str(),
                                            value,
                                            minimum,
                                            maximum,
                                            choiceTexts.data(),
                                            static_cast<std::int32_t>(choiceTexts.size())};
    if (EngineProtocol::GetApi().AddSetting(EngineProtocol::GetSelf(), &description) == 0)
    {
        Log::Write("setting '{}' not added to the tools tab (see engine-protocol.log)", id);
    }
    settings.push_back(std::move(setting));
    return static_cast<Kind&>(*settings.back());
}

ToggleSetting& ExtensionSettings::AddToggle(std::string_view id, std::string_view label, bool on)
{
    return Add<ToggleSetting>(id, label, on ? 1 : 0, 0, 1, nullptr);
}

SliderSetting& ExtensionSettings::AddSlider(std::string_view id, std::string_view label, int minimum, int maximum,
                                            int value)
{
    return Add<SliderSetting>(id, label, value, minimum, maximum, nullptr);
}

ChoiceSetting& ExtensionSettings::AddChoice(std::string_view id, std::string_view label,
                                            const std::vector<std::string>& choices, int index)
{
    return Add<ChoiceSetting>(id, label, index, 0, 0, &choices);
}

KeySetting& ExtensionSettings::AddKey(std::string_view id, std::string_view label, int keyCode)
{
    return Add<KeySetting>(id, label, keyCode, 0, 0, nullptr);
}

std::string ExtensionToolsTab::GetTitle() const
{
    return std::string(EngineProtocol::GetExtensionName());
}

bool ExtensionToolsTab::Start()
{
    const std::string title = GetTitle();
    if (EngineProtocol::GetApi().SetSettingsPage(EngineProtocol::GetSelf(), title.c_str(), &Changed, this) == 0)
    {
        return false;
    }
    ExtensionSettings description(settings);
    Describe(description);
    return true;
}

void ExtensionToolsTab::Stop()
{
    // the page stays until the extension is unloaded, without telling this object
    const std::string title = GetTitle();
    EngineProtocol::GetApi().SetSettingsPage(EngineProtocol::GetSelf(), title.c_str(), nullptr, nullptr);
}

void ENGINE_PROTOCOL_CALL ExtensionToolsTab::Changed(void* context, const char* settingId, std::int32_t value)
{
    auto* const tab = static_cast<ExtensionToolsTab*>(context);
    for (const std::unique_ptr<Setting>& setting : tab->settings)
    {
        if (setting->GetId() == settingId)
        {
            setting->Changed(value);
            tab->OnSettingChanged(*setting);
            return;
        }
    }
}
