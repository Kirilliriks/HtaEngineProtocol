// EngineTexts.cpp

#include "objects/EngineTexts.h"

#include "EngineProtocol.h"

bool EngineTexts::Add(std::string_view language)
{
    const std::string languageText(language);
    return EngineProtocol::GetApi().AddExtensionTexts(EngineProtocol::GetSelf(), languageText.c_str()) != 0;
}

std::string EngineTexts::Get(std::string_view id)
{
    const std::string idText(id);
    const char* const text = EngineProtocol::GetApi().GetText(idText.c_str());
    return text != nullptr ? std::string(text) : idText;
}

std::string EngineTexts::Format(std::string_view id, std::initializer_list<std::string_view> arguments)
{
    const std::string pattern = Get(id);
    std::string text;
    text.reserve(pattern.size());
    for (std::size_t index = 0; index < pattern.size(); ++index)
    {
        // "%<n>s": argument n (1..9)
        if (pattern[index] == '%' && index + 2 < pattern.size() && pattern[index + 1] >= '1' &&
            pattern[index + 1] <= '9' && pattern[index + 2] == 's')
        {
            const std::size_t argument = static_cast<std::size_t>(pattern[index + 1] - '1');
            if (argument < arguments.size())
            {
                text.append(*(arguments.begin() + argument));
            }
            index += 2;
            continue;
        }
        text.push_back(pattern[index]);
    }
    return text;
}

bool EngineTexts::Has(std::string_view id)
{
    const std::string idText(id);
    return EngineProtocol::GetApi().GetText(idText.c_str()) != nullptr;
}

std::string EngineTexts::GetGameLanguage()
{
    const char* const language = EngineProtocol::GetApi().GetGameLanguage();
    return language != nullptr ? std::string(language) : std::string("en");
}
