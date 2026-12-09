// BossHooks.cpp

#include "engine/BossHooks.h"

#include "engine/ObjContainerHooks.h"
#include "engine/PlayerVehicle.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineObject.h"
#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Base/DamageInfo.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/Server/Objects/Monsters/Boss02.h"
#include "truxx/Server/Objects/Monsters/BossArm.h"
#include "truxx/Server/Objects/Base/ComplexPhysicObj.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "truxx/Server/Objects/VehiclePartNode.h"

#include <algorithm>
#include <cstddef>
#include <iterator>

namespace Engine
{
    bool BossHooks::InstallUpdates(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.boss02Update, &Boss02Update, originalBoss02Update, errorMessage) &&
               InstallHolds(errorMessage) &&
               CodePatcher::Install(hooks.boss04Update, &Boss04Update, originalBoss04Update, errorMessage) &&
               CodePatcher::Install(hooks.boss04DroneUpdate, &Boss04DroneUpdate, originalBoss04DroneUpdate, errorMessage);
    }

    bool BossHooks::InstallDamage(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.objectDamage, &ObjectDamage, originalObjectDamage, errorMessage) &&
               CodePatcher::Install(hooks.boss04DroneDamage, &Boss04DroneDamage, originalBoss04DroneDamage, errorMessage) &&
               CodePatcher::Install(hooks.boss04StationDamage, &Boss04StationDamage, originalBoss04StationDamage,
                                    errorMessage);
    }

    bool BossHooks::InstallActions(std::string& errorMessage)
    {
        return originalPartPlayAction != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.partPlayAction, &PartPlayAction, originalPartPlayAction,
                                    errorMessage);
    }

    bool BossHooks::InstallExplosions(std::string& errorMessage)
    {
        return originalLoadExplode != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.bossLoadExplode, &LoadExplode, originalLoadExplode, errorMessage);
    }

    bool BossHooks::InstallArmTurns(std::string& errorMessage)
    {
        return originalArmTurn != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.bossArmTurn, &ArmTurn, originalArmTurn, errorMessage);
    }

    std::uintptr_t BossHooks::FindBossOf(std::uintptr_t part)
    {
        std::uintptr_t owner = part;
        for (int depth = 0; depth < 8 && owner != 0 && hta::Obj::At(owner)->parentId >= 0; ++depth)
        {
            owner = ObjContainerHooks::FindObject(hta::Obj::At(owner)->parentId);
        }
        return owner != 0 && owner != part && IsBossObject(owner) ? owner : 0;
    }

    bool BossHooks::TurnArm(std::uintptr_t object, const float* direction)
    {
        const auto function = originalArmTurn != nullptr
                                  ? originalArmTurn
                                  : reinterpret_cast<TurnFunction>(Protocol::Get().hooks.bossArmTurn.address);
        if (direction == nullptr || function == nullptr || !IsBossObject(object))
        {
            return false;
        }
        const std::uintptr_t arm = FindArm(object);
        if (arm == 0)
        {
            return false;
        }
        // the turn goes at most its turning speed times the step: a step this long turns it all the way at once
        constexpr float WholeTurnStep = 1000.0f;
        function(arm, 0, direction, WholeTurnStep);
        return true;
    }

    std::uintptr_t BossHooks::FindArm(std::uintptr_t object)
    {
        // Boss02 finds its own arm by FindPart on itself: the arm is in the boss's own parts tree
        const hta::VehiclePartNode* const arm =
            hta::FindNodeIf(hta::ComplexPhysicObj::At(object)->parts, hta::MaximumParts, [](const hta::VehiclePartNode& part) {
                return part.object != nullptr &&
                       EngineObject::At(reinterpret_cast<std::uintptr_t>(part.object))->IsKindOf(EngineClasses::BossArm);
            });
        return arm != nullptr ? reinterpret_cast<std::uintptr_t>(arm->object) : 0;
    }

    bool BossHooks::InstallHolds(std::string& errorMessage)
    {
        return originalBoss02ArmUpdate != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.boss02ArmUpdate, &Boss02ArmUpdate, originalBoss02ArmUpdate,
                                    errorMessage);
    }

    bool BossHooks::HoldLoad(std::uintptr_t object, std::int32_t loadId, float step)
    {
        const std::uintptr_t arm = object != 0 ? FindArm(object) : 0;
        if (arm == 0)
        {
            return false;
        }
        hta::BossArm* const bossArm = hta::BossArm::At(arm);
        bossArm->heldLoad = loadId;
        if (loadId < 0)
        {
            return true;
        }
        bossArm->HoldLoad(step);  // its own check: a load that is gone leaves heldLoad -1
        return bossArm->heldLoad == loadId;
    }

    void BossHooks::RaiseHold(std::uintptr_t arm)
    {
        if (const std::uintptr_t boss = FindBossOf(arm))
        {
            EngineProtocolBossArmHoldEvent event{hta::Obj::At(boss)->id, reinterpret_cast<void*>(boss),
                                                 hta::BossArm::At(arm)->heldLoad};
            EventDispatcher::Dispatch(EngineProtocolEvent_BossArmHold, &event);
        }
    }

    bool BossHooks::InstallProgress(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return (originalBoss02NextState != nullptr ||
                CodePatcher::Install(hooks.boss02NextState, &Boss02NextState, originalBoss02NextState, errorMessage)) &&
               (originalArmLoadExploded != nullptr ||
                CodePatcher::Install(hooks.bossArmLoadExploded, &ArmLoadExploded, originalArmLoadExploded, errorMessage));
    }

    bool BossHooks::GetProgress(std::uintptr_t object, std::int32_t& state, std::int32_t& explodedLoads)
    {
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::Boss02))
        {
            return false;
        }
        const std::uintptr_t arm = FindArm(object);
        if (arm == 0)
        {
            return false;
        }
        state = hta::Boss02::At(object)->state;
        explodedLoads = hta::BossArm::At(arm)->explodedLoads;
        return true;
    }

    bool BossHooks::SetProgress(std::uintptr_t object, std::int32_t state, std::int32_t explodedLoads)
    {
        if (object == 0 || !EngineObject::At(object)->IsKindOf(EngineClasses::Boss02))
        {
            return false;
        }
        const std::uintptr_t arm = FindArm(object);
        if (arm == 0)
        {
            return false;
        }
        // the two counts only: what reaching a state does (its loads, its place, the end) comes from the game whose
        // logic runs the boss
        hta::Boss02::At(object)->state = state;
        hta::BossArm::At(arm)->explodedLoads = explodedLoads;
        return true;
    }

    void BossHooks::RaiseProgress(std::uintptr_t boss)
    {
        EngineProtocolBossProgressEvent event{hta::Obj::At(boss)->id, reinterpret_cast<void*>(boss), 0, 0};
        if (GetProgress(boss, event.state, event.explodedLoads))
        {
            EventDispatcher::Dispatch(EngineProtocolEvent_BossProgress, &event);
        }
    }

    void __fastcall BossHooks::Boss02NextState(std::uintptr_t boss, std::uintptr_t unused)
    {
        originalBoss02NextState(boss, unused);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_BossProgress))
        {
            RaiseProgress(boss);
        }
    }

    void __fastcall BossHooks::ArmLoadExploded(std::uintptr_t arm, std::uintptr_t unused, std::uintptr_t message)
    {
        originalArmLoadExploded(arm, unused, message);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_BossProgress))
        {
            if (const std::uintptr_t boss = FindBossOf(arm))
            {
                RaiseProgress(boss);
            }
        }
    }

    void __fastcall BossHooks::ArmTurn(std::uintptr_t arm, std::uintptr_t unused, const float* direction, float step)
    {
        originalArmTurn(arm, unused, direction, step);
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_BossArmTurn))
        {
            return;
        }
        if (const std::uintptr_t boss = FindBossOf(arm))
        {
            EngineProtocolBossArmTurnEvent event{hta::Obj::At(boss)->id, reinterpret_cast<void*>(boss), {}};
            hta::VehiclePart::At(arm)->GetDirection(event.direction);
            EventDispatcher::Dispatch(EngineProtocolEvent_BossArmTurn, &event);
        }
    }

    bool BossHooks::PlayAction(std::uintptr_t object, const char* partName, std::int32_t action, bool force)
    {
        if (!IsBossObject(object) || partName == nullptr)
        {
            return false;
        }
        // FindPart takes a name object, its char* first
        const char* name = partName;
        const auto part = reinterpret_cast<std::uintptr_t>(hta::ComplexPhysicObj::At(object)->FindPart(&name));
        const auto function = originalPartPlayAction != nullptr
                                  ? originalPartPlayAction
                                  : reinterpret_cast<PlayActionFunction>(Protocol::Get().hooks.partPlayAction.address);
        if (part == 0 || function == nullptr)
        {
            return false;
        }
        function(part, 0, action, force ? 1 : 0);
        return true;
    }

    bool BossHooks::ExplodeLoad(std::uintptr_t load)
    {
        const auto function = originalLoadExplode != nullptr
                                  ? originalLoadExplode
                                  : reinterpret_cast<ExplodeFunction>(Protocol::Get().hooks.bossLoadExplode.address);
        if (load == 0 || function == nullptr || !EngineObject::At(load)->IsKindOf(EngineClasses::BossMetalArmLoad))
        {
            return false;
        }
        function(load, 0);
        return true;
    }

    void __fastcall BossHooks::PartPlayAction(std::uintptr_t part, std::uintptr_t unused, std::int32_t action,
                                              std::int32_t force)
    {
        // every part's actions (a truck's too) come here: the parent walk only for a part of some object
        if (EventDispatcher::HasListeners(EngineProtocolEvent_BossAction) && hta::Obj::At(part)->parentId >= 0)
        {
            const std::uintptr_t owner = FindBossOf(part);
            if (owner != 0 && EngineObject::At(part)->IsKindOf(EngineClasses::VehiclePart))
            {
                const char* const slotName = hta::VehiclePart::At(part)->slotName;
                EngineProtocolBossActionEvent event{hta::Obj::At(owner)->id, reinterpret_cast<void*>(owner),
                                                    slotName != nullptr ? slotName : "", action, (force & 0xFF) != 0 ? 1 : 0};
                EventDispatcher::Dispatch(EngineProtocolEvent_BossAction, &event);
            }
        }
        originalPartPlayAction(part, unused, action, force);
    }

    void __fastcall BossHooks::LoadExplode(std::uintptr_t load, std::uintptr_t unused)
    {
        // a removed load does not explode (Explode's own check)
        if (EventDispatcher::HasListeners(EngineProtocolEvent_BossExplosion) &&
            (hta::Obj::At(load)->flags & hta::Obj::RemovedFlag) == 0)
        {
            EngineProtocolBossExplosionEvent event{hta::Obj::At(load)->id, reinterpret_cast<void*>(load)};
            EventDispatcher::Dispatch(EngineProtocolEvent_BossExplosion, &event);
        }
        originalLoadExplode(load, unused);
    }

    bool BossHooks::IsBossObject(std::uintptr_t object)
    {
        if (object == 0)
        {
            return false;
        }
        const EngineObject& engineObject = *EngineObject::At(object);
        for (const EngineClassName* className :
             {&EngineClasses::Boss02, &EngineClasses::BossArm, &EngineClasses::Boss03, &EngineClasses::Boss03Part,
              &EngineClasses::Boss04, &EngineClasses::Boss04Part, &EngineClasses::Boss04Drone, &EngineClasses::Boss04Station,
              &EngineClasses::Boss04StationPart, &EngineClasses::BossMetalArm, &EngineClasses::BossMetalArmLoad})
        {
            if (engineObject.IsKindOf(*className))
            {
                return true;
            }
        }
        return false;
    }

    bool BossHooks::ReplayDamage(std::uintptr_t object, const EngineProtocolBossDamage& damage)
    {
        if (!IsBossObject(object))
        {
            return false;
        }
        // as the engine's callers fill it; the part name an engine string that only points at the caller's text
        // (capacity 0): the Damage functions only read it to find the part
        static_assert(sizeof(hta::DamageInfo) <= hta::DamageInfo::Size);
        alignas(4) std::byte buffer[hta::DamageInfo::Size]{};
        hta::DamageInfo& info = *hta::DamageInfo::At(reinterpret_cast<std::uintptr_t>(buffer));
        info.sourceId = damage.sourceId;
        info.damagerId = damage.damagerId;
        info.amount = damage.amount;
        info.type = damage.type;
        info.partName = damage.partName != nullptr ? damage.partName : "";
        std::copy(std::begin(damage.hit), std::end(damage.hit), info.hit);
        info.decal = damage.decal;
        // only this object's own damage goes without the event: what its damage does to others (a death's blast)
        // raises theirs
        const std::uintptr_t outer = replayedObject;
        replayedObject = object;
        hta::Obj::At(object)->Damage(&info);
        replayedObject = outer;
        return true;
    }

    void BossHooks::RunUpdate(UpdateFunction original, bool part, std::uintptr_t object, std::uintptr_t unused, float step,
                              std::uintptr_t context)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_BossUpdate))
        {
            original(object, unused, step, context);
            return;
        }
        EngineProtocolBossUpdateEvent event{hta::Obj::At(object)->id, reinterpret_cast<void*>(object), -1};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_BossUpdate, &event) == EngineProtocolEventResult_Block)
        {
            if (part)
            {
                hta::VehiclePart::At(object)->VehiclePartUpdate(step, context);
            }
            else
            {
                hta::PhysicObj::At(object)->PhysicObjUpdate(step, context);
            }
            return;
        }
        const std::uintptr_t target = event.targetVehicleId >= 0 ? ObjContainerHooks::FindObject(event.targetVehicleId) : 0;
        if (target != 0 && ObjContainerHooks::IsVehicle(target))
        {
            const PlayerVehicle::Loan loan(event.targetVehicleId);
            original(object, unused, step, context);
            return;
        }
        original(object, unused, step, context);
    }

    void __fastcall BossHooks::Boss02Update(std::uintptr_t object, std::uintptr_t unused, float step, std::uintptr_t context)
    {
        RunUpdate(originalBoss02Update, false, object, unused, step, context);
    }

    void __fastcall BossHooks::Boss02ArmUpdate(std::uintptr_t object, std::uintptr_t unused, float step,
                                               std::uintptr_t context)
    {
        // the arm takes and lets go of its load in its update, at its action's frames
        const std::int32_t heldBefore = hta::BossArm::At(object)->heldLoad;
        RunUpdate(originalBoss02ArmUpdate, true, object, unused, step, context);
        if (hta::BossArm::At(object)->heldLoad != heldBefore && EventDispatcher::HasListeners(EngineProtocolEvent_BossArmHold))
        {
            RaiseHold(object);
        }
    }

    void __fastcall BossHooks::Boss04Update(std::uintptr_t object, std::uintptr_t unused, float step, std::uintptr_t context)
    {
        RunUpdate(originalBoss04Update, false, object, unused, step, context);
    }

    void __fastcall BossHooks::Boss04DroneUpdate(std::uintptr_t object, std::uintptr_t unused, float step,
                                                 std::uintptr_t context)
    {
        RunUpdate(originalBoss04DroneUpdate, false, object, unused, step, context);
    }

    bool BossHooks::RaiseDamage(std::uintptr_t object, std::uintptr_t info)
    {
        // Obj::Damage is every object's that has no own: the class check only while someone listens
        if (info == 0 || object == replayedObject || !EventDispatcher::HasListeners(EngineProtocolEvent_BossDamage) ||
            !IsBossObject(object))
        {
            return true;
        }
        const hta::DamageInfo& damageInfo = *hta::DamageInfo::At(info);
        EngineProtocolBossDamageEvent event{hta::Obj::At(object)->id, reinterpret_cast<void*>(object), {}};
        event.damage.sourceId = damageInfo.sourceId;
        event.damage.damagerId = damageInfo.damagerId;
        event.damage.amount = damageInfo.amount;
        event.damage.type = damageInfo.type;
        event.damage.partName = damageInfo.partName != nullptr ? damageInfo.partName : "";
        std::copy(std::begin(damageInfo.hit), std::end(damageInfo.hit), event.damage.hit);
        event.damage.decal = damageInfo.decal;
        return EventDispatcher::Dispatch(EngineProtocolEvent_BossDamage, &event) != EngineProtocolEventResult_Block;
    }

    void __fastcall BossHooks::ObjectDamage(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t info)
    {
        if (RaiseDamage(object, info))
        {
            originalObjectDamage(object, unused, info);
        }
    }

    void __fastcall BossHooks::Boss04DroneDamage(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t info)
    {
        if (RaiseDamage(object, info))
        {
            originalBoss04DroneDamage(object, unused, info);
        }
    }

    void __fastcall BossHooks::Boss04StationDamage(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t info)
    {
        if (RaiseDamage(object, info))
        {
            originalBoss04StationDamage(object, unused, info);
        }
    }
}
