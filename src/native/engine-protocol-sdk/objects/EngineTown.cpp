// EngineTown.cpp

#include "objects/EngineTown.h"

EngineTown* EngineTown::FindByName(std::string_view name)
{
    for (EngineTown* const town : GetAll())
    {
        if (town->GetName() == name)
        {
            return town;
        }
    }
    return nullptr;
}

std::vector<EngineTown*> EngineTown::GetAll()
{
    std::vector<EngineTown*> towns;
    for (const int id : GetAllIds())
    {
        if (EngineTown* const town = Find(id))
        {
            towns.push_back(town);
        }
    }
    return towns;
}

std::vector<EngineProtocolArticle> EngineTown::GetArticles() const
{
    void* const town = const_cast<EngineTown*>(this);
    std::vector<EngineProtocolArticle> articles;
    // counted first, then read
    const std::int32_t count = EngineProtocol::GetApi().GetTownArticles(town, nullptr, 0);
    if (count > 0)
    {
        articles.resize(static_cast<std::size_t>(count));
        const std::int32_t read = EngineProtocol::GetApi().GetTownArticles(town, articles.data(), count);
        articles.resize(static_cast<std::size_t>(read < 0 ? 0 : (read < count ? read : count)));
    }
    return articles;
}

std::optional<bool> EngineTown::IsLeaveAsked(const std::string& townName, const std::string& levelName)
{
    const std::int32_t asked = EngineProtocol::GetApi().IsTownLeaveAsked(townName.c_str(), levelName.c_str());
    return asked < 0 ? std::nullopt : std::optional<bool>(asked != 0);
}

bool EngineTown::SetLeaveAsked(const std::string& townName, const std::string& levelName, bool asked)
{
    return EngineProtocol::GetApi().SetTownLeaveAsked(townName.c_str(), levelName.c_str(), asked ? 1 : 0) != 0;
}
