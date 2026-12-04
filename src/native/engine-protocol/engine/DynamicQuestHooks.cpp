// DynamicQuestHooks.cpp

#include "engine/DynamicQuestHooks.h"
#include "truxx/Server/Objects/DynamicQuestConvoy.h"
#include "truxx/Server/Objects/DynamicQuestHunt.h"
#include "truxx/Server/Objects/Team.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/DynamicQuest.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "engine/ObjContainerHooks.h"
#include "engine/PhysicObjHooks.h"
#include "engine/VehicleHooks.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "math/MathTypes.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <algorithm>
#include <cctype>
#include <limits>
#include <string_view>

namespace Engine
{
    namespace
    {
        // a type's name longer than this is not read (the game's are a word)
        constexpr std::size_t MaximumTypeNameLength = 64;
        constexpr std::string_view ClassPrefix = "DynamicQuest";

        // CreateDynamicQuest: the type in ecx, the target id in edx, the hirer id on the stack
        const CodePatcher::RegisterConvention CreateConvention{{CodePatcher::Register::Ecx, CodePatcher::Register::Edx},
                                                               1};
        // the reach's call of Player::GetVehicle: the player in ecx, the quest in esi, what entered in edi
        const CodePatcher::RegisterConvention ReachVehicleConvention{
            {CodePatcher::Register::Ecx, CodePatcher::Register::Esi, CodePatcher::Register::Edi}, 0};
        // the vehicle death's call of the last damage source: the victim in ecx, the player's vehicle id in edi
        const CodePatcher::RegisterConvention KillSourceConvention{{CodePatcher::Register::Ecx, CodePatcher::Register::Edi},
                                                                   0};
        // the convoy's call of the player's vehicle: ecx, the quest in esi, the escorted object in edi
        const CodePatcher::RegisterConvention ConvoyVehicleConvention{
            {CodePatcher::Register::Ecx, CodePatcher::Register::Esi, CodePatcher::Register::Edi}, 0};

        bool EqualsIgnoringCase(std::string_view left, std::string_view right)
        {
            return left.size() == right.size() &&
                   std::ranges::equal(left, right, [](char a, char b) {
                       return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
                   });
        }

        Vector3 GetPosition(std::uintptr_t object)
        {
            return PhysicObjHooks::GetBodyPosition(object);
        }
    }

    // Each install that keeps something by a job's id also follows the object table's reset (ForgetAll).
    bool DynamicQuestHooks::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return ObjContainerHooks::InstallRemoval(errorMessage) &&
               CodePatcher::Install(hooks.dynamicQuestSetStatus, &SetStatusHook, originalSetStatus, errorMessage) &&
               (originalCreate != 0 ||
                CodePatcher::Install(hooks.dynamicQuestCreate, CreateConvention, reinterpret_cast<const void*>(&CreateHook),
                                     originalCreate, errorMessage)) &&
               CodePatcher::Install(hooks.dynamicQuestHuntFinish, &FinishHook, originalFinish, errorMessage);
    }

    bool DynamicQuestHooks::InstallLogicDisabling(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return ObjContainerHooks::InstallRemoval(errorMessage) &&
               (originalUpdates[0] != nullptr ||
                CodePatcher::Install(hooks.dynamicQuestConvoyUpdate, &UpdateHook<0>, originalUpdates[0], errorMessage)) &&
               (originalUpdates[1] != nullptr ||
                CodePatcher::Install(hooks.dynamicQuestReachUpdate, &UpdateHook<1>, originalUpdates[1], errorMessage)) &&
               (originalUpdates[2] != nullptr ||
                CodePatcher::Install(hooks.dynamicQuestDestroyUpdate, &UpdateHook<2>, originalUpdates[2], errorMessage)) &&
               (originalMessages[0] != nullptr ||
                CodePatcher::Install(hooks.dynamicQuestMessage, &MessageHook<0>, originalMessages[0], errorMessage)) &&
               (originalMessages[1] != nullptr ||
                CodePatcher::Install(hooks.dynamicQuestConvoyMessage, &MessageHook<1>, originalMessages[1], errorMessage)) &&
               (originalMessages[2] != nullptr ||
                CodePatcher::Install(hooks.dynamicQuestReachMessage, &MessageHook<2>, originalMessages[2], errorMessage)) &&
               (originalMessages[3] != nullptr ||
                CodePatcher::Install(hooks.dynamicQuestDestroyMessage, &MessageHook<3>, originalMessages[3], errorMessage));
    }

    bool DynamicQuestHooks::IsLogicDisabled(std::uintptr_t quest)
    {
        return !logicDisabledQuestIds.empty() && quest != 0 && logicDisabledQuestIds.contains(EngineObject::At(quest)->GetId());
    }

    // With its logic disabled a job gets only what every object gets: its kind's update decides nothing.
    template <int Kind>
    void __fastcall DynamicQuestHooks::UpdateHook(std::uintptr_t quest, std::uintptr_t unused, float deltaTime, std::int32_t flag)
    {
        if (IsLogicDisabled(quest))
        {
            hta::Obj::At(quest)->ObjUpdate(deltaTime, flag);
            return;
        }
        originalUpdates[Kind](quest, unused, deltaTime, flag);
    }

    // The same for its messages: the hirer turned enemy, a town reached, the target or the escorted vehicle lost.
    template <int Kind>
    std::int32_t __fastcall DynamicQuestHooks::MessageHook(std::uintptr_t quest, std::uintptr_t unused, std::uintptr_t message)
    {
        if (IsLogicDisabled(quest))
        {
            return hta::Obj::At(quest)->ObjOnMessage(reinterpret_cast<const void*>(message));
        }
        return originalMessages[Kind](quest, unused, message);
    }

    bool DynamicQuestHooks::InstallVehicles(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return ObjContainerHooks::InstallRemoval(errorMessage) &&
               (originalReachVehicle != 0 ||
                CodePatcher::InstallCall(hooks.dynamicQuestReachVehicleCall, ReachVehicleConvention,
                                         reinterpret_cast<const void*>(&ReachVehicleHook), originalReachVehicle,
                                         errorMessage)) &&
               (originalKillSource != 0 ||
                CodePatcher::InstallCall(hooks.dynamicQuestKillSourceCall, KillSourceConvention,
                                         reinterpret_cast<const void*>(&KillSourceHook), originalKillSource,
                                         errorMessage)) &&
               (originalCountKill != nullptr ||
                CodePatcher::InstallCall(hooks.dynamicQuestHuntKillCall, &CountKillHook, originalCountKill, errorMessage)) &&
               (originalConvoyVehicle != 0 ||
                CodePatcher::InstallCall(hooks.dynamicQuestConvoyVehicleCall, ConvoyVehicleConvention,
                                         reinterpret_cast<const void*>(&ConvoyVehicleHook), originalConvoyVehicle,
                                         errorMessage));
    }

    void __fastcall DynamicQuestHooks::SetStatusHook(std::uintptr_t quest, std::uintptr_t unused, std::int32_t status)
    {
        const auto oldStatus = hta::DynamicQuest::At(quest)->status;
        // the game changes only a job that is not taken or taken, to another status
        const bool changes = oldStatus != status && (oldStatus == EngineProtocolDynamicQuestStatus_NotTaken ||
                                                     oldStatus == EngineProtocolDynamicQuestStatus_Taken);
        const int questId = EngineObject::At(quest)->GetId();
        if (!changes || !EventDispatcher::HasListeners(EngineProtocolEvent_DynamicQuestStatus))
        {
            originalSetStatus(quest, unused, status);
            if (changes && status == EngineProtocolDynamicQuestStatus_Removed)
            {
                createdTypes.erase(questId);
                vehiclesByQuest.erase(questId);
                logicDisabledQuestIds.erase(questId);
            }
            return;
        }
        EngineProtocolDynamicQuestStatusEvent event{EngineProtocolWorkshopServiceStage_Before, questId, oldStatus, status};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_DynamicQuestStatus, &event) == EngineProtocolEventResult_Block)
        {
            return;
        }
        originalSetStatus(quest, unused, status);
        if (status == EngineProtocolDynamicQuestStatus_Removed)
        {
            // it is leaving the game: not read again
            createdTypes.erase(questId);
            vehiclesByQuest.erase(questId);
            logicDisabledQuestIds.erase(questId);
        }
        else
        {
            event.newStatus = hta::DynamicQuest::At(quest)->status;
        }
        event.stage = EngineProtocolWorkshopServiceStage_After;
        EventDispatcher::Dispatch(EngineProtocolEvent_DynamicQuestStatus, &event);
    }

    std::uintptr_t __stdcall DynamicQuestHooks::CreateHook(std::int32_t type, std::int32_t targetId, std::int32_t hirerId)
    {
        const auto create = reinterpret_cast<CreateFunction>(originalCreate);
        const bool listened = EventDispatcher::HasListeners(EngineProtocolEvent_DynamicQuestCreate);
        EngineProtocolDynamicQuestCreateEvent event{EngineProtocolWorkshopServiceStage_Before, type, targetId, hirerId, -1};
        if (listened &&
            EventDispatcher::Dispatch(EngineProtocolEvent_DynamicQuestCreate, &event) == EngineProtocolEventResult_Block)
        {
            return 0;
        }
        const std::uintptr_t quest = create(type, targetId, hirerId);
        if (quest != 0)
        {
            event.questId = EngineObject::At(quest)->GetId();
            createdTypes[event.questId] = type;
        }
        if (listened)
        {
            event.stage = EngineProtocolWorkshopServiceStage_After;
            EventDispatcher::Dispatch(EngineProtocolEvent_DynamicQuestCreate, &event);
        }
        return quest;
    }

    void __fastcall DynamicQuestHooks::FinishHook(std::uintptr_t quest, std::uintptr_t unused)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_DynamicQuestFinish))
        {
            originalFinish(quest, unused);
            return;
        }
        EngineProtocolDynamicQuestFinishEvent event{EngineProtocolWorkshopServiceStage_Before,
                                                    EngineObject::At(quest)->GetId()};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_DynamicQuestFinish, &event) == EngineProtocolEventResult_Block)
        {
            return;
        }
        originalFinish(quest, unused);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        EventDispatcher::Dispatch(EngineProtocolEvent_DynamicQuestFinish, &event);
    }

    // The reach compares what entered with the vehicle this returns: what entered itself when it
    // counts for the job, otherwise nothing.
    std::uintptr_t __stdcall DynamicQuestHooks::ReachVehicleHook(std::uintptr_t player, std::uintptr_t quest,
                                                             std::uintptr_t entered)
    {
        const std::vector<std::int32_t>* const vehicles = FindVehicles(quest);
        if (vehicles == nullptr)
        {
            return reinterpret_cast<ReachVehicleFunction>(originalReachVehicle)(player, quest, entered);
        }
        return entered != 0 && std::ranges::find(*vehicles, EngineObject::At(entered)->GetId()) != vehicles->end()
                   ? entered
                   : 0;
    }

    // The death counts for the hunts (and the player's kill statistic) when this returns the player's
    // vehicle id. A killer that counts for some job instead has the hunts count it here (each hunt
    // asks, CountKillHook), not the statistic.
    std::int32_t __stdcall DynamicQuestHooks::KillSourceHook(std::uintptr_t victim, std::int32_t playerVehicleId)
    {
        killerId = reinterpret_cast<KillSourceFunction>(originalKillSource)(victim, playerVehicleId);
        killerIsPlayer = killerId >= 0 && killerId == playerVehicleId;
        if (killerIsPlayer || killerId < 0 || victim == 0)
        {
            return killerId;
        }
        const bool counts = std::ranges::any_of(vehiclesByQuest, [](const auto& entry) {
            return std::ranges::find(entry.second, killerId) != entry.second.end();
        });
        if (counts)
        {
            // void __fastcall CountKillForHunts(int belong)
            using CountKillForHuntsFunction = void(__fastcall*)(std::int32_t belong);
            const Protocol& data = Protocol::Get();
            reinterpret_cast<CountKillForHuntsFunction>(data.dynamicQuests.countKillForHunts)(
                hta::Obj::At(victim)->belong);
        }
        return killerId;
    }

    void __fastcall DynamicQuestHooks::CountKillHook(std::uintptr_t quest, std::uintptr_t unused, std::int32_t belong)
    {
        const std::vector<std::int32_t>* const vehicles = FindVehicles(quest);
        const bool counts = vehicles == nullptr ? killerIsPlayer
                                                : std::ranges::find(*vehicles, killerId) != vehicles->end();
        if (counts)
        {
            originalCountKill(quest, unused, belong);
        }
    }

    // The convoy's update measures the escorted object's distance to the vehicle this returns
    // against its prototype's convoy-max-distance (none returned: nothing is measured, nothing
    // changes): the nearest of the vehicles that count. The game's GetPosition reads the main body
    // without a check, so a vehicle without one is never returned. A truck inside a town (hidden:
    // its physics off took its body) counts at the place it was hidden at: the nearest, and within
    // the distance, nothing is returned, so the job goes on as with a truck near.
    std::uintptr_t __stdcall DynamicQuestHooks::ConvoyVehicleHook(std::uintptr_t ecx, std::uintptr_t quest,
                                                              std::uintptr_t escorted)
    {
        const std::vector<std::int32_t>* const vehicles = FindVehicles(quest);
        if (vehicles == nullptr)
        {
            return reinterpret_cast<ConvoyVehicleFunction>(originalConvoyVehicle)(ecx, quest, escorted);
        }
        if (escorted == 0 || !PhysicObjHooks::HasBody(escorted))
        {
            return 0;
        }
        const Vector3 escortedPosition = GetPosition(escorted);
        std::uintptr_t nearest = 0;
        float nearestDistance = std::numeric_limits<float>::max();
        float nearestInTownDistance = std::numeric_limits<float>::max();
        for (const std::int32_t vehicleId : *vehicles)
        {
            const std::uintptr_t vehicle = ObjContainerHooks::FindObject(vehicleId);
            if (!ObjContainerHooks::IsVehicle(vehicle))
            {
                continue;
            }
            if (PhysicObjHooks::HasBody(vehicle))
            {
                const float distance = (GetPosition(vehicle) - escortedPosition).Length();
                if (distance < nearestDistance)
                {
                    nearest = vehicle;
                    nearestDistance = distance;
                }
            }
            else if (float hidden[3] = {}; VehicleHooks::GetHiddenPosition(vehicle, hidden))
            {
                const Vector3 hiddenPosition{hidden[0], hidden[1], hidden[2]};
                nearestInTownDistance = std::min(nearestInTownDistance, (hiddenPosition - escortedPosition).Length());
            }
        }
        if (nearestInTownDistance < nearestDistance && nearestInTownDistance <= GetConvoyMaxDistance(quest))
        {
            return 0;
        }
        return nearest;
    }

    float DynamicQuestHooks::GetConvoyMaxDistance(std::uintptr_t quest)
    {
        const Protocol& data = Protocol::Get();
        const std::uintptr_t prototype =
            ObjContainerHooks::GetPrototype(hta::Obj::At(quest)->prototypeId);
        return prototype != 0 && data.dynamicQuests.convoyMaxDistance != 0
                   ? EngineMemory::Read<float>(prototype + data.dynamicQuests.convoyMaxDistance)
                   : std::numeric_limits<float>::max();
    }

    int DynamicQuestHooks::GetAll(EngineProtocolDynamicQuest* quests, int capacity)
    {
        int count = 0;
        for (const std::int32_t id : ObjContainerHooks::GetAllObjectIds())
        {
            const std::uintptr_t quest = FindQuest(id);
            if (quest == 0)
            {
                continue;
            }
            if (quests != nullptr && count < capacity)
            {
                quests[count] = Read(quest);
            }
            ++count;
        }
        return count;
    }

    bool DynamicQuestHooks::Get(int questId, EngineProtocolDynamicQuest& quest)
    {
        const std::uintptr_t object = FindQuest(questId);
        if (object == 0)
        {
            return false;
        }
        quest = Read(object);
        return true;
    }

    int DynamicQuestHooks::Create(int type, int targetId, int hirerId, int reward)
    {
        const Protocol::DynamicQuests& data = Protocol::Get().dynamicQuests;
        // through the patched entry when the events are installed: the events come as for the game's own
        if (type < 0 || static_cast<std::uint32_t>(type) >= data.typeCount)
        {
            Log::Write("dynamic quests: no job of type {} made", type);
            return -1;
        }
        const auto quest = reinterpret_cast<std::uintptr_t>(hta::DynamicQuest::Create(type, targetId, hirerId));
        if (quest == 0)
        {
            Log::Write("dynamic quests: the job of type {} (target {}, hirer {}) was not made", type, targetId, hirerId);
            return -1;
        }
        if (reward >= 0)
        {
            hta::DynamicQuest::At(quest)->reward = reward;
        }
        return EngineObject::At(quest)->GetId();
    }

    bool DynamicQuestHooks::SetStatus(int questId, std::int32_t status)
    {
        const std::uintptr_t quest = FindQuest(questId);
        if (quest == 0 || status < EngineProtocolDynamicQuestStatus_NotTaken ||
            status > EngineProtocolDynamicQuestStatus_Removed)
        {
            return false;
        }
        const auto oldStatus = hta::DynamicQuest::At(quest)->status;
        if (oldStatus == status)
        {
            return true;
        }
        // the patched entry: the events come as for the game's own changes
        reinterpret_cast<SetStatusFunction>(Protocol::Get().hooks.dynamicQuestSetStatus.address)(quest, 0, status);
        if (status == EngineProtocolDynamicQuestStatus_Removed)
        {
            return oldStatus == EngineProtocolDynamicQuestStatus_NotTaken ||
                   oldStatus == EngineProtocolDynamicQuestStatus_Taken;
        }
        return hta::DynamicQuest::At(quest)->status == status;
    }

    bool DynamicQuestHooks::SetVehicles(int questId, const std::int32_t* vehicleIds, int count)
    {
        if (FindQuest(questId) == 0)
        {
            return false;
        }
        if (count <= 0 || vehicleIds == nullptr)
        {
            vehiclesByQuest.erase(questId);
            return true;
        }
        if (std::string errorMessage; !InstallVehicles(errorMessage))
        {
            Log::Write("dynamic quests: only the player's vehicle counts for the jobs: {}", errorMessage);
            return false;
        }
        vehiclesByQuest[questId].assign(vehicleIds, vehicleIds + count);
        return true;
    }

    // A status change's block does not stop what the kinds' code does around it: a convoy's update posts its
    // failure message whatever became of the change, so none of it runs. SetStatus shows the money line
    // on its own, apart from the money.
    bool DynamicQuestHooks::SetLogicDisabled(int questId, bool disabled)
    {
        const std::uintptr_t quest = FindQuest(questId);
        if (!disabled)
        {
            const auto found = logicDisabledQuestIds.find(questId);
            if (found != logicDisabledQuestIds.end())
            {
                if (quest != 0)
                {
                    hta::DynamicQuest::At(quest)->rewardLine = found->second;
                }
                logicDisabledQuestIds.erase(found);
            }
            return true;
        }
        if (quest == 0)
        {
            return false;
        }
        if (std::string errorMessage; !InstallLogicDisabling(errorMessage))
        {
            Log::Write("dynamic quests: job {} keeps its own logic: {}", questId, errorMessage);
            return false;
        }
        // a job disabled again keeps the line saved the first time
        logicDisabledQuestIds.emplace(questId, hta::DynamicQuest::At(quest)->rewardLine);
        hta::DynamicQuest::At(quest)->rewardLine = 0;
        return true;
    }

    void DynamicQuestHooks::ForgetAll()
    {
        createdTypes.clear();
        vehiclesByQuest.clear();
        logicDisabledQuestIds.clear();
    }

    bool DynamicQuestHooks::Fail(int questId)
    {
        const std::uintptr_t quest = FindQuest(questId);
        if (quest == 0)
        {
            return false;
        }
        hta::DynamicQuest::At(quest)->Fail();
        return hta::DynamicQuest::At(quest)->status == EngineProtocolDynamicQuestStatus_Failed;
    }

    bool DynamicQuestHooks::SetConvoyTeamKept(int questId, bool kept)
    {
        const std::uintptr_t quest = FindQuest(questId);
        if (quest == 0 ||
            !EngineObject::At(quest)->IsKindOf(EngineClasses::DynamicQuestConvoy))
        {
            return false;
        }
        const std::int32_t teamId = hta::DynamicQuestConvoy::At(quest)->escortedId;
        const std::uintptr_t team = teamId >= 0 ? ObjContainerHooks::FindObject(teamId) : 0;
        if (team == 0 || !EngineObject::At(team)->IsKindOf(EngineClasses::Team))
        {
            return false;
        }
        // A convoy's team is always of the prototype "caravanTeam", which removes itself when empty.
        hta::Team::At(team)->removeWhenEmpty = kept ? 0 : 1;
        return true;
    }

    bool DynamicQuestHooks::GetHuntTime(int questId, float& seconds)
    {
        const std::uintptr_t quest = FindQuest(questId);
        if (quest == 0 || !EngineObject::At(quest)->IsKindOf(EngineClasses::DynamicQuestHunt))
        {
            return false;
        }
        seconds = hta::DynamicQuestHunt::At(quest)->huntTime;
        return true;
    }

    bool DynamicQuestHooks::SetHuntTime(int questId, float seconds)
    {
        const std::uintptr_t quest = FindQuest(questId);
        if (quest == 0 || !EngineObject::At(quest)->IsKindOf(EngineClasses::DynamicQuestHunt))
        {
            return false;
        }
        hta::DynamicQuestHunt::At(quest)->huntTime = std::max(seconds, 0.0f);
        return true;
    }

    std::uintptr_t DynamicQuestHooks::FindQuest(int questId)
    {
        const std::uintptr_t object = questId >= 0 ? ObjContainerHooks::FindObject(questId) : 0;
        return object != 0 && EngineObject::At(object)->IsKindOf(EngineClasses::DynamicQuest) ? object : 0;
    }

    EngineProtocolDynamicQuest DynamicQuestHooks::Read(std::uintptr_t quest)
    {
        EngineProtocolDynamicQuest result{};
        result.questId = EngineObject::At(quest)->GetId();
        result.type = TypeOf(quest, result.questId);
        // the class names are static texts of the game
        const std::string_view className = EngineClass::OfObject(quest).GetName();
        result.className = className.empty() ? "" : className.data();
        result.status = hta::DynamicQuest::At(quest)->status;
        result.hirerId = hta::DynamicQuest::At(quest)->hirer;
        result.targetId = hta::DynamicQuest::At(quest)->target;
        result.reward = hta::DynamicQuest::At(quest)->reward;
        return result;
    }

    // As it was made (seen by CreateHook), otherwise the type whose name its class has
    // ("DynamicQuest" + the type's name).
    std::int32_t DynamicQuestHooks::TypeOf(std::uintptr_t quest, int questId)
    {
        if (const auto created = createdTypes.find(questId); created != createdTypes.end())
        {
            return created->second;
        }
        const Protocol::DynamicQuests& data = Protocol::Get().dynamicQuests;
        std::string_view className = EngineClass::OfObject(quest).GetName();
        if (className.size() > ClassPrefix.size() && EqualsIgnoringCase(className.substr(0, ClassPrefix.size()), ClassPrefix))
        {
            className.remove_prefix(ClassPrefix.size());
        }
        for (std::uint32_t type = 0; type < data.typeCount; ++type)
        {
            const auto text = EngineMemory::Read<std::uintptr_t>(data.types + type * data.typeSize);
            const std::string_view name = text != 0 ? EngineMemory::ReadText(text, MaximumTypeNameLength) : "";
            // the type's name alone, or as a prototype's ("dynamicQuest" + it)
            if (!name.empty() && !className.empty() && name.size() >= className.size() &&
                EqualsIgnoringCase(name.substr(name.size() - className.size()), className))
            {
                return static_cast<std::int32_t>(type);
            }
        }
        return -1;
    }

    const std::vector<std::int32_t>* DynamicQuestHooks::FindVehicles(std::uintptr_t quest)
    {
        if (vehiclesByQuest.empty() || quest == 0)
        {
            return nullptr;
        }
        const auto vehicles = vehiclesByQuest.find(EngineObject::At(quest)->GetId());
        return vehicles != vehiclesByQuest.end() ? &vehicles->second : nullptr;
    }
}
