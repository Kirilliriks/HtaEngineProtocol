// MapInfo.cpp

#include "engine/MapInfo.h"
#include "stdmap.h"
#include "truxx/game/LevelInfo.h"
#include "truxx/game/MapObjectNode.h"
#include "truxx/game/PriceNode.h"

#include "engine/MapVisibility.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"
#include "protocol/Protocol.h"
#include "truxx/game/MapObjectInfo.h"
#include "truxx/game/LevelInfoManager.h"

#include <cstring>

namespace Engine
{
    namespace
    {
        // A prices map's value as insert-price takes it.
        struct PriceEntry
        {
            std::int32_t prototypeId;
            float buy;
            float sell;
        };
    }

    bool MapInfo::InstallPricesRecorded(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.mapInfoRecordPrices, &RecordPricesHook, originalRecordPrices,
                                    errorMessage);
    }

    // After the game's own recording: what it recorded, read from the map info as it left it.
    std::uint8_t __stdcall MapInfo::RecordPricesHook(std::uintptr_t info)
    {
        const std::uint8_t recorded = originalRecordPrices(info);
        if (recorded != 0 && info != 0 && EventDispatcher::HasListeners(EngineProtocolEvent_TownPricesRecorded))
        {
            const std::vector<EngineProtocolTownPrice> prices = ReadPrices(info);
            EngineProtocolTownPricesRecordedEvent event{EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::MapObjectInfo::At(info)->levelName)),
                                                        EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::MapObjectInfo::At(info)->name)), prices.data(),
                                                        static_cast<std::int32_t>(prices.size())};
            EventDispatcher::Dispatch(EngineProtocolEvent_TownPricesRecorded, &event);
        }
        return recorded;
    }

    std::uintptr_t MapInfo::FindLevel(const char* levelName)
    {
        const std::uintptr_t manager = MapVisibility::GetManager();
        if (manager == 0 || levelName == nullptr)
        {
            return 0;
        }
        const EngineStringArgument level{levelName};
        return reinterpret_cast<std::uintptr_t>(hta::LevelInfoManager::FindLevel(hta::LevelInfoManager::At(manager), reinterpret_cast<const hta::String*>(&level)));
    }

    // The level's objects in their map, compared by name as the map keys them.
    std::uintptr_t MapInfo::FindTown(std::uintptr_t level, const char* townName)
    {
        const auto next = &hta::LevelInfoManager::NextMapNode;
        const auto head = level != 0 ? reinterpret_cast<std::uintptr_t>(hta::LevelInfo::At(level)->objects) : 0;
        if (head == 0 || townName == nullptr)
        {
            return 0;
        }
        for (std::uintptr_t node = reinterpret_cast<std::uintptr_t>(hta::MapObjectNode::At(head)->left); node != head; next(&node))
        {
            const hta::MapObjectNode& object = *hta::MapObjectNode::At(node);
            if (std::strcmp(EngineString::GetText(reinterpret_cast<std::uintptr_t>(&object.name)), townName) == 0)
            {
                return reinterpret_cast<std::uintptr_t>(object.info);
            }
        }
        return 0;
    }

    std::vector<EngineProtocolTownPrice> MapInfo::ReadPrices(std::uintptr_t info)
    {
        std::vector<EngineProtocolTownPrice> prices;
        const auto next = &hta::MapObjectInfo::NextPriceNode;
        const auto head = reinterpret_cast<std::uintptr_t>(hta::StdMap::At(reinterpret_cast<std::uintptr_t>(&hta::MapObjectInfo::At(info)->priceMap))->head);
        if (head == 0)
        {
            return prices;
        }
        for (std::uintptr_t node = reinterpret_cast<std::uintptr_t>(hta::PriceNode::At(head)->left); node != head; next(&node))
        {
            const hta::PriceNode& price = *hta::PriceNode::At(node);
            prices.push_back({price.prototypeId, price.buy, price.sell});
        }
        return prices;
    }

    bool MapInfo::SetTownPrices(const char* levelName, const char* townName, const EngineProtocolTownPrice* prices,
                                std::int32_t count)
    {
        const std::uintptr_t info = FindTown(FindLevel(levelName), townName);
        if (info == 0 || (count > 0 && prices == nullptr))
        {
            Log::Write("map info: the prices of '{}' in '{}' cannot be kept here (no map info of it)",
                       townName != nullptr ? townName : "", levelName != nullptr ? levelName : "");
            return false;
        }
        // as the game's recording does: emptied, then each prototype's prices inserted
        hta::MapObjectInfo::ClearPrices(hta::MapObjectInfo::At(info));
        for (std::int32_t index = 0; index < count; ++index)
        {
            const PriceEntry entry{prices[index].prototypeId, prices[index].buy, prices[index].sell};
            alignas(4) std::uint8_t result[8]{};
            hta::MapObjectInfo::InsertPrice(&hta::MapObjectInfo::At(info)->priceMap, &entry, result);
        }
        return true;
    }

    bool MapInfo::GetTownPrices(std::int32_t index, std::string& levelName, std::string& townName,
                                std::vector<EngineProtocolTownPrice>& prices)
    {
        const auto next = &hta::LevelInfoManager::NextMapNode;
        if (index < 0)
        {
            return false;
        }
        std::int32_t found = 0;
        std::string level;
        for (int levelIndex = 0; MapVisibility::ReadLevelName(levelIndex, level); ++levelIndex)
        {
            const std::uintptr_t levelInfo = FindLevel(level.c_str());
            const auto head = levelInfo != 0 ? reinterpret_cast<std::uintptr_t>(hta::LevelInfo::At(levelInfo)->objects) : 0;
            for (std::uintptr_t node = head != 0 ? reinterpret_cast<std::uintptr_t>(hta::MapObjectNode::At(head)->left) : 0; node != head;
                 next(&node))
            {
                const auto info = reinterpret_cast<std::uintptr_t>(hta::MapObjectNode::At(node)->info);
                if (info == 0 || hta::StdMap::At(reinterpret_cast<std::uintptr_t>(&hta::MapObjectInfo::At(info)->priceMap))->size == 0)
                {
                    continue;
                }
                if (found++ == index)
                {
                    levelName = level;
                    townName = EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::MapObjectNode::At(node)->name));
                    prices = ReadPrices(info);
                    return true;
                }
            }
        }
        return false;
    }
}
