// MapVisibility.cpp

#include "engine/MapVisibility.h"

#include "truxx/game/LevelNode.h"
#include "truxx/game/VisibilityMap.h"

#include "protocol/Protocol.h"
#include "truxx/game/LevelInfoManager.h"
#include "engine/UserInterface.h"
#include "truxx/game/TruxxUiManager.h"
#include "truxx/game/CMiracle3d.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"

namespace Engine
{
    namespace
    {
        const CodePatcher::RegisterConvention OpenCellConvention{{CodePatcher::Register::Esi}, 1};
    }

    bool MapVisibility::Install(std::string& errorMessage)
    {
        const Protocol& data = Protocol::Get();
        return originalOpenCell != 0 ||
               CodePatcher::Install(data.hooks.mapVisibilityOpenCell, OpenCellConvention,
                                    reinterpret_cast<const void*>(&OpenCellHook), originalOpenCell, errorMessage);
    }

    std::int32_t __stdcall MapVisibility::OpenCellHook(std::uintptr_t map, std::int32_t cell)
    {
        const bool hidden = ReadCell(map, cell) == 0;
        const std::int32_t result = reinterpret_cast<OpenCellFunction>(originalOpenCell)(map, cell);
        if (hidden && ReadCell(map, cell) == 1 && EventDispatcher::HasListeners(EngineProtocolEvent_MapCellOpened))
        {
            EngineProtocolMapCellOpenedEvent event{EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::VisibilityMap::At(map)->levelName)), cell};
            EventDispatcher::Dispatch(EngineProtocolEvent_MapCellOpened, &event);
        }
        return result;
    }

    bool MapVisibility::OpenCell(const char* levelName, int cell)
    {
        std::string errorMessage;
        const std::uintptr_t manager = GetManager();
        if (levelName == nullptr || manager == 0 || !Install(errorMessage))
        {
            Log::Write("map visibility: a square of '{}' cannot be shown here {}", levelName != nullptr ? levelName : "",
                       errorMessage);
            return false;
        }
        const EngineStringArgument level{levelName};
        const auto map = reinterpret_cast<std::uintptr_t>(
            hta::LevelInfoManager::FindOrMake(hta::LevelInfoManager::At(manager), reinterpret_cast<const hta::String*>(&level)));
        if (map == 0 || ReadCell(map, cell) != 0)
        {
            return false;  // no grid for the level (its size not known yet), out of it, or shown
        }
        // the game's own, not the hook: no event for a square shown for another game
        reinterpret_cast<OpenCellFunction>(originalOpenCell)(map, cell);
        return ReadCell(map, cell) == 1;
    }

    std::uintptr_t MapVisibility::FindLevelNode(int index)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || index < 0)
        {
            return 0;
        }
        const auto head = reinterpret_cast<std::uintptr_t>(hta::LevelInfoManager::At(manager)->levelsHead);
        if (head == 0)
        {
            return 0;
        }
        std::uintptr_t node = reinterpret_cast<std::uintptr_t>(hta::LevelNode::At(head)->left);  // the first node
        for (int skipped = 0; skipped < index && node != head; ++skipped)
        {
            hta::LevelInfoManager::NextMapNode(&node);
        }
        return node != head ? node : 0;
    }

    bool MapVisibility::ReadLevelName(int index, std::string& levelName)
    {
        const std::uintptr_t node = FindLevelNode(index);
        if (node == 0)
        {
            return false;
        }
        levelName = EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::LevelNode::At(node)->name));
        return true;
    }

    bool MapVisibility::ReadLevel(int index, std::string& levelName, std::vector<std::uint8_t>& cells)
    {
        const std::uintptr_t node = FindLevelNode(index);
        if (node == 0)
        {
            return false;
        }
        const hta::LevelNode& level = *hta::LevelNode::At(node);
        levelName = EngineString::GetText(reinterpret_cast<std::uintptr_t>(&level.name));
        cells.clear();
        const hta::VisibilityMap* const map = level.map;
        const auto begin = map != nullptr ? reinterpret_cast<std::uintptr_t>(map->cells) : 0;
        const auto end = map != nullptr ? reinterpret_cast<std::uintptr_t>(map->cellsEnd) : 0;
        for (std::uintptr_t value = begin; begin != 0 && value + 4 <= end; value += 4)
        {
            cells.push_back(EngineMemory::Read<std::int32_t>(value) == 1 ? 1 : 0);
        }
        return true;
    }

    std::uintptr_t MapVisibility::GetManager()
    {
        const std::uintptr_t uiManager = UserInterface::GetManager();
        return uiManager != 0 ? reinterpret_cast<std::uintptr_t>(hta::TruxxUiManager::At(uiManager)->GetLevelInfoManager()) : 0;
    }

    std::int32_t MapVisibility::ReadCell(std::uintptr_t map, std::int32_t cell)
    {
        const hta::VisibilityMap& visibility = *hta::VisibilityMap::At(map);
        const auto begin = reinterpret_cast<std::uintptr_t>(visibility.cells);
        const auto end = reinterpret_cast<std::uintptr_t>(visibility.cellsEnd);
        if (cell < 0 || begin == 0 || end < begin || static_cast<std::uintptr_t>(cell) >= (end - begin) / 4)
        {
            return -1;
        }
        return EngineMemory::Read<std::int32_t>(begin + static_cast<std::uintptr_t>(cell) * 4);
    }
}
