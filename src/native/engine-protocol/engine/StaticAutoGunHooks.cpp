// StaticAutoGunHooks.cpp

#include "engine/StaticAutoGunHooks.h"

#include "engine/ObjContainerHooks.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/Server/Objects/Base/DamageInfo.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Base/ComplexPhysicObj.h"

#include <cstddef>

namespace Engine
{
    bool StaticAutoGunHooks::InstallThink(std::string& errorMessage)
    {
        if (Protocol::Get().staticAutoGun.baseUpdate == 0)
        {
            errorMessage = "no [physic-obj] update in this game build";
            return false;
        }
        return CodePatcher::Install(Protocol::Get().hooks.staticAutoGunThink, &ThinkHook, originalThink, errorMessage);
    }

    bool StaticAutoGunHooks::InstallDamage(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.staticAutoGunDamage, &DamageHook, originalDamage, errorMessage);
    }

    bool StaticAutoGunHooks::InstallDie(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.staticAutoGunDie, &DieHook, originalDie, errorMessage);
    }

    bool StaticAutoGunHooks::SetControlled(std::uintptr_t turret, bool control)
    {
        if (turret == 0)
        {
            return false;
        }
        // its entry ends with the turret (Forget), which the removal patch tells of
        std::string errorMessage;
        if (!InstallThink(errorMessage) || !ObjContainerHooks::InstallRemoval(errorMessage))
        {
            Log::Write("static auto guns: they cannot be controlled ({})", errorMessage);
            return false;
        }
        const std::int32_t objectId = EngineObject::At(turret)->GetId();
        if (control)
        {
            controlled.insert(objectId);
        }
        else
        {
            controlled.erase(objectId);
        }
        return true;
    }

    void StaticAutoGunHooks::Forget(std::uintptr_t object)
    {
        if (object != 0 && !controlled.empty())
        {
            controlled.erase(EngineObject::At(object)->GetId());
        }
    }

    std::uintptr_t StaticAutoGunHooks::GetGun(std::uintptr_t turret)
    {
        const std::uintptr_t slotName = Protocol::Get().staticAutoGun.gunSlotName;
        if (turret == 0 || slotName == 0)
        {
            return 0;
        }
        return reinterpret_cast<std::uintptr_t>(
            hta::ComplexPhysicObj::At(turret)->FindPart(reinterpret_cast<const void*>(slotName)));
    }

    bool StaticAutoGunHooks::Damage(std::uintptr_t turret, float amount, std::int32_t damageSourceObjectId)
    {
        const std::uintptr_t function = originalDamage != nullptr ? reinterpret_cast<std::uintptr_t>(originalDamage)
                                                                  : Protocol::Get().hooks.staticAutoGunDamage.address;
        if (turret == 0 || function == 0)
        {
            return false;
        }
        // as the engine's callers fill it: the fields Damage reads, the rest zero
        static_assert(sizeof(hta::DamageInfo) <= hta::DamageInfo::Size);
        alignas(4) std::byte buffer[hta::DamageInfo::Size]{};
        hta::DamageInfo& info = *hta::DamageInfo::At(reinterpret_cast<std::uintptr_t>(buffer));
        info.sourceId = damageSourceObjectId;
        info.damagerId = -1;
        info.amount = amount;
        reinterpret_cast<DamageFunction>(function)(turret, 0, info.Address());
        return true;
    }

    // A controlled turret: what its own update does before its thinking, nothing of the thinking.
    void __fastcall StaticAutoGunHooks::ThinkHook(std::uintptr_t turret, std::uintptr_t unused, float step,
                                              std::uintptr_t context)
    {
        if (controlled.contains(EngineObject::At(turret)->GetId()))
        {
            hta::PhysicObj::At(turret)->PhysicObjUpdate(step, context);
            return;
        }
        originalThink(turret, unused, step, context);
    }

    void __fastcall StaticAutoGunHooks::DamageHook(std::uintptr_t turret, std::uintptr_t unused, std::uintptr_t damageInfo)
    {
        if (damageInfo != 0 && EventDispatcher::HasListeners(EngineProtocolEvent_StaticAutoGunDamage))
        {
            const hta::DamageInfo& info = *hta::DamageInfo::At(damageInfo);
            EngineProtocolStaticAutoGunDamageEvent event{EngineObject::At(turret)->GetId(), reinterpret_cast<void*>(turret),
                                                         info.sourceId, info.amount};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_StaticAutoGunDamage, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalDamage(turret, unused, damageInfo);
    }

    void __fastcall StaticAutoGunHooks::DieHook(std::uintptr_t turret, std::uintptr_t unused, std::int32_t argument)
    {
        const bool wasDead = IsDead(turret);
        originalDie(turret, unused, argument);
        if (!wasDead && IsDead(turret) && EventDispatcher::HasListeners(EngineProtocolEvent_StaticAutoGunDestroyed))
        {
            const EngineObject* const object = EngineObject::At(turret);
            EngineProtocolStaticAutoGunDestroyedEvent event{object->GetId(), reinterpret_cast<void*>(turret),
                                                            object->GetLastDamageSource()};
            EventDispatcher::Dispatch(EngineProtocolEvent_StaticAutoGunDestroyed, &event);
        }
    }

    bool StaticAutoGunHooks::IsDead(std::uintptr_t turret)
    {
        return (hta::Obj::At(turret)->flags & hta::Obj::DeadFlag) != 0;
    }
}
