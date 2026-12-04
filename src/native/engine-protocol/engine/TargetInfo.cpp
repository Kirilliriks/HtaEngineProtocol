// TargetInfo.cpp

#include "engine/TargetInfo.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/game/CMiracle3d.h"
#include "engine/ObjContainerHooks.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

namespace Engine
{
    namespace
    {
        // void __thiscall (node)::Query(int type, void** result), ret 0x8
        using QueryFunction = void(__fastcall*)(std::uintptr_t node, std::uintptr_t unused, std::uint32_t type,
                                                std::uintptr_t* result);
    }

    // As the player vehicle's aiming ([hooks] vehicle-update-aim) does it.
    int TargetInfo::PickCursorObject()
    {
        const Protocol::TargetInfo& data = Protocol::Get().targetInfo;
        hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        if (application == nullptr || !application->IsInGame())
        {
            return -1;
        }
        float point[3]{};
        std::uintptr_t node = 0;
        if (!application->Pick(point, &node) || node == 0)
        {
            return -1;
        }
        std::uintptr_t picked = 0;
        EngineTypes::Virtual<QueryFunction>(reinterpret_cast<const void*>(node), data.nodeQueryFunction)(
            node, 0, data.nodeQueryObjectType, &picked);
        const auto pickedObject = picked != 0 ? EngineMemory::Read<std::uintptr_t>(picked + data.pickedObject) : 0;
        if (pickedObject == 0)
        {
            return -1;
        }
        std::uintptr_t object = ObjContainerHooks::FindObject(EngineObject::At(pickedObject)->GetId());
        if (object != 0 && EngineObject::At(object)->IsKindOf(EngineClasses::Wheel))
        {
            object = reinterpret_cast<std::uintptr_t>(hta::Obj::At(object)->GetParent());
        }
        if (object == 0 || !(EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle) ||
                             EngineObject::At(object)->IsKindOf(EngineClasses::StaticAutoGun)))
        {
            return -1;
        }
        return EngineObject::At(object)->GetId();
    }

    bool TargetInfo::SetObject(int objectId)
    {
        if (std::string errorMessage; !Install(errorMessage))
        {
            Log::Write("target info: cannot show another object: {}", errorMessage);
            return false;
        }
        shownObjectId = objectId < 0 ? -1 : objectId;
        objectSet = true;
        return true;
    }

    void TargetInfo::ClearObject()
    {
        objectSet = false;
        shownObjectId = -1;
    }

    bool TargetInfo::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        if (originalGetTargetId != nullptr)
        {
            return true;
        }
        if (originalGetPlayerVehicle == nullptr &&
            !CodePatcher::InstallCall(hooks.targetInfoVehicleCall, &GetPlayerVehicle, originalGetPlayerVehicle,
                                      errorMessage))
        {
            return false;
        }
        return CodePatcher::InstallCall(hooks.targetInfoTargetCall, &GetTargetId, originalGetTargetId, errorMessage);
    }

    // Without the player's vehicle the update shows nothing; the vehicle it gets is only handed to
    // GetTargetId, so the player stands in for it while an object is set.
    std::uintptr_t __fastcall TargetInfo::GetPlayerVehicle(std::uintptr_t player, std::uintptr_t unused)
    {
        const std::uintptr_t vehicle = originalGetPlayerVehicle(player, unused);
        return vehicle == 0 && objectSet ? player : vehicle;
    }

    std::int32_t __fastcall TargetInfo::GetTargetId(std::uintptr_t vehicle, std::uintptr_t unused)
    {
        return objectSet ? shownObjectId : originalGetTargetId(vehicle, unused);
    }
}
