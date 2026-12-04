// NavPoints.cpp

#include "engine/NavPoints.h"

#include "stdvector.h"

#include "protocol/Protocol.h"
#include "truxx/game/NavPointManager.h"
#include "engine/UserInterface.h"
#include "truxx/game/TruxxUiManager.h"
#include "truxx/game/CMiracle3d.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"

#include <cstring>
#include <utility>

namespace Engine
{
    namespace
    {
        const CodePatcher::RegisterConvention AddConvention{{CodePatcher::Register::Eax, CodePatcher::Register::Edi}, 0};

    }

    bool NavPoints::Install(std::string& errorMessage)
    {
        const Protocol& data = Protocol::Get();
        if (data.navPoints.userLocationType < 0)
        {
            errorMessage = "the nav points are not in this game build";
            return false;
        }
        return (originalAdd != 0 || CodePatcher::Install(data.hooks.navPointAdd, AddConvention,
                                                         reinterpret_cast<const void*>(&AddHook), originalAdd,
                                                         errorMessage)) &&
               CodePatcher::Install(data.hooks.navPointRemove, &RemoveHook, originalRemove, errorMessage);
    }

    std::int32_t __stdcall NavPoints::AddHook(std::uintptr_t point, std::uintptr_t manager)
    {
        ++adding;
        const std::int32_t id = reinterpret_cast<AddFunction>(originalAdd)(point, manager);
        --adding;
        if (id != -1 && adding == 0 && IsUserLocation(point))
        {
            Raise(point, true);
        }
        return id;
    }

    std::int32_t __stdcall NavPoints::RemoveHook(std::uintptr_t manager, std::int32_t id)
    {
        const std::uintptr_t point = adding == 0 ? FindPoint(manager, id) : 0;
        if (point == 0 || !IsUserLocation(point))
        {
            return originalRemove(manager, id);
        }
        // its level and place, before the point is deleted
        const std::string level = EngineString::GetText(point + Protocol::Get().navPoints.pointLevel);
        const std::int32_t removed = originalRemove(manager, id);
        if (removed != 0)
        {
            EngineProtocolUserNavPointEvent event{level.c_str(), 0, {0.0f, 0.0f, 0.0f}, byApi ? 1 : 0};
            EventDispatcher::Dispatch(EngineProtocolEvent_UserNavPoint, &event);
        }
        return removed;
    }

    void NavPoints::Raise(std::uintptr_t point, bool present)
    {
        const Protocol::NavPoints& data = Protocol::Get().navPoints;
        EngineProtocolUserNavPointEvent event{EngineString::GetText(point + data.pointLevel), present ? 1 : 0,
                                              {0.0f, 0.0f, 0.0f}, byApi ? 1 : 0};
        if (present)
        {
            std::memcpy(event.position, reinterpret_cast<const void*>(point + data.pointPosition), sizeof(event.position));
        }
        EventDispatcher::Dispatch(EngineProtocolEvent_UserNavPoint, &event);
    }

    bool NavPoints::SetUserLocation(const char* levelName, const float* position)
    {
        std::string errorMessage;
        const std::uintptr_t manager = GetManager();
        if (levelName == nullptr || manager == 0 || !Install(errorMessage))
        {
            Log::Write("nav points: the own nav point of '{}' cannot be set here {}", levelName != nullptr ? levelName : "",
                       errorMessage);
            return false;
        }
        byApi = true;
        bool done = false;
        if (position == nullptr)
        {
            // the hooked remove: the event tells it
            const std::int32_t id = FindUserLocation(manager, levelName);
            done = id >= 0 && RemoveHook(manager, id) != 0;
        }
        else
        {
            const EngineStringArgument level{levelName};
            done = hta::NavPointManager::AddLocation(position, hta::NavPointManager::At(manager), reinterpret_cast<const hta::String*>(&level)) != -1;
        }
        byApi = false;
        return done;
    }

    std::uintptr_t NavPoints::GetManager()
    {
        const std::uintptr_t uiManager = UserInterface::GetManager();
        return uiManager != 0 ? reinterpret_cast<std::uintptr_t>(hta::TruxxUiManager::At(uiManager)->GetNavPointManager()) : 0;
    }

    std::uintptr_t NavPoints::FindPoint(std::uintptr_t manager, std::int32_t id)
    {
        const Protocol::NavPoints& data = Protocol::Get().navPoints;
        std::uintptr_t node = 0;
        hta::NavPointManager::FindNode(hta::NavPointManager::At(manager), &node, &id);
        const std::uintptr_t head = hta::NavPointManager::At(manager)->pointsHead;
        return node != 0 && node != head ? EngineMemory::Read<std::uintptr_t>(node + data.nodeValue) : 0;
    }

    std::int32_t NavPoints::FindUserLocation(std::uintptr_t manager, const std::string& levelName)
    {
        const Protocol& gameData = Protocol::Get();
        const Protocol::NavPoints& data = gameData.navPoints;
        alignas(4) std::byte idsBytes[hta::StdVector::Size]{};
        hta::StdVector& ids = *hta::StdVector::At(reinterpret_cast<std::uintptr_t>(idsBytes));
        const EngineStringArgument level{levelName.c_str()};
        hta::NavPointManager::ListOfType(hta::NavPointManager::At(manager), &ids, reinterpret_cast<const hta::String*>(&level), data.userLocationType);
        // one per level; Add removes the last of them
        const auto* const first = reinterpret_cast<const std::int32_t*>(ids.first);
        const auto* const last = reinterpret_cast<const std::int32_t*>(ids.last);
        const std::int32_t id = first != nullptr && last > first ? *(last - 1) : -1;
        ids.FreeInts();
        return id;
    }

    bool NavPoints::IsUserLocation(std::uintptr_t point)
    {
        const Protocol::NavPoints& data = Protocol::Get().navPoints;
        return EngineMemory::Read<std::int32_t>(point + data.pointType) == data.userLocationType;
    }
}
