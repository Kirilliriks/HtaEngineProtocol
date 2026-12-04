// GunHooks.cpp

#include "engine/GunHooks.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Guns/Gun.h"
#include "engine/ObjContainerHooks.h"
#include "engine/WorkshopService.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "objects/EngineString.h"

#include <windows.h>
#include <intrin.h>

namespace
{
    bool IsRecharging(std::uintptr_t gun)
    {
        return hta::Gun::At(gun)->chargeState == hta::Gun::RechargingState;
    }

    std::int32_t GetShellsInCharge(std::uintptr_t gun)
    {
        return hta::Gun::At(gun)->shellsInCharge;
    }

    bool IsChargeFull(std::uintptr_t gun)
    {
        return GetShellsInCharge(gun) >= hta::Gun::At(gun)->chargeSize;
    }
}

namespace Engine
{
    std::int32_t GunHooks::GetFullShellsInPool(std::uintptr_t gun)
    {
        if (gun == 0)
        {
            return -1;
        }
        return hta::Gun::At(gun)->GetFullShellsInPool();
    }

    bool GunHooks::ReloadGun(std::uintptr_t gun)
    {
        if (gun == 0)
        {
            return false;
        }
        if (std::string errorMessage; !InstallReload(errorMessage))
        {
            Log::Write("guns: cannot be reloaded: {}", errorMessage);
            return false;
        }
        originalReload(gun, 0);
        return IsRecharging(gun) || IsChargeFull(gun);
    }

    bool GunHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.gunSetTarget, &SetTarget, originalSetTarget, errorMessage);
    }

    bool GunHooks::InstallFiring(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.gunSetFiring, &SetFiring, originalSetFiring, errorMessage);
    }

    // A gun not firing told to fire: who does it (the return address in hta.exe).
    int __fastcall GunHooks::SetFiring(std::uintptr_t gun, std::uintptr_t unused, int firing)
    {
        if ((firing & 0xFF) != 0 && hta::Gun::At(gun)->firing == 0)
        {
            const auto caller = reinterpret_cast<std::uintptr_t>(_ReturnAddress());
            const auto base = reinterpret_cast<std::uintptr_t>(GetModuleHandleA(nullptr));
            // hta.exe's image: from its PE header
            const auto* const dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
            const auto* const nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
            const bool inGame = caller >= base && caller < base + nt->OptionalHeader.SizeOfImage;
            EngineProtocolGunFiringStartedEvent event{EngineObject::At(gun)->GetId(), reinterpret_cast<void*>(gun),
                                                      inGame ? static_cast<std::uint32_t>(caller - base) : 0};
            EventDispatcher::Dispatch(EngineProtocolEvent_GunFiringStarted, &event);
        }
        return originalSetFiring(gun, unused, firing);
    }

    // with the object table's reset followed: the last orders are kept by gun id (ForgetAll)
    bool GunHooks::InstallFireOrders(std::string& errorMessage)
    {
        return ObjContainerHooks::InstallRemoval(errorMessage) &&
               CodePatcher::Install(Protocol::Get().hooks.vehicleFireGun, &FireGunByPart, originalFireGunByPart,
                                    errorMessage);
    }

    bool GunHooks::FireVehicleGun(std::uintptr_t vehicle, const char* slotName, bool fire)
    {
        const std::uintptr_t function = Protocol::Get().hooks.vehicleFireGun.address;
        if (function == 0 || vehicle == 0 || slotName == nullptr || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            return false;
        }
        const EngineStringArgument name{slotName};
        // its entry: through the patch (GunFireOrderEvent) when it is installed
        return reinterpret_cast<FireGunByPartFunction>(function)(vehicle, 0, reinterpret_cast<std::uintptr_t>(&name),
                                                                fire ? 1 : 0) != 0;
    }

    // The order, then GunFireOrderEvent when it is not the gun's last one.
    int __fastcall GunHooks::FireGunByPart(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t slotName, int fire)
    {
        const int result = originalFireGunByPart(vehicle, unused, slotName, fire);
        const char* const name = slotName != 0 ? EngineMemory::Read<const char*>(slotName) : nullptr;
        const std::uintptr_t gun = name != nullptr ? WorkshopService::GetPart(vehicle, name) : 0;
        if (gun == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_GunFireOrder))
        {
            return result;
        }
        const std::int32_t gunId = EngineObject::At(gun)->GetId();
        const bool on = (fire & 0xFF) != 0;
        const auto last = lastFireOrders.find(gunId);
        if (last != lastFireOrders.end() ? last->second == on : !on)
        {
            return result;  // its order as before (a gun never fired starts off)
        }
        lastFireOrders[gunId] = on;
        EngineProtocolGunFireOrderEvent event{EngineObject::At(vehicle)->GetId(), gunId, on ? 1 : 0};
        EventDispatcher::Dispatch(EngineProtocolEvent_GunFireOrder, &event);
        return result;
    }

    bool GunHooks::InstallReload(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.gunReload, &Reload, originalReload, errorMessage);
    }

    void __fastcall GunHooks::Reload(std::uintptr_t gun, std::uintptr_t unused)
    {
        const bool wasRecharging = IsRecharging(gun);
        const std::int32_t shellsInCharge = GetShellsInCharge(gun);
        originalReload(gun, unused);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_GunReload))
        {
            const bool started = (!wasRecharging && IsRecharging(gun)) || GetShellsInCharge(gun) != shellsInCharge;
            EngineProtocolGunReloadEvent event{EngineObject::At(gun)->GetId(), reinterpret_cast<void*>(gun),
                                               started ? 1 : 0};
            EventDispatcher::Dispatch(EngineProtocolEvent_GunReload, &event);
        }
    }

    void __fastcall GunHooks::SetTarget(std::uintptr_t gun, std::uintptr_t unused, const float* point, std::uintptr_t unknown)
    {
        if (point != nullptr && EventDispatcher::HasListeners(EngineProtocolEvent_GunTarget))
        {
            EngineProtocolGunTargetEvent event{EngineObject::At(gun)->GetId(), reinterpret_cast<void*>(gun), point[0],
                                               point[1], point[2]};
            EventDispatcher::Dispatch(EngineProtocolEvent_GunTarget, &event);
        }
        originalSetTarget(gun, unused, point, unknown);
    }
}
