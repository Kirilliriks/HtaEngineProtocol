#include "engine/PhysicsIslands.h"

#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineObject.h"
#include "protocol/Protocol.h"
#include "truxx/engine/ode/sources/body.h"

#include <malloc.h>
#include <windows.h>

#include <string_view>

namespace Engine
{
    bool PhysicsIslands::InstallStackGuard(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.physicsStepIsland, &StepIsland, originalStepIsland,
                                    errorMessage);
    }

    // Holds no object with a destructor: a function with __try may not unwind any.
    bool PhysicsIslands::StepCaught(std::uintptr_t world, std::uintptr_t bodies, std::int32_t bodyCount,
                                    std::uintptr_t joints, std::int32_t jointCount, float step)
    {
        __try
        {
            originalStepIsland(world, bodies, bodyCount, joints, jointCount, step);
            return true;
        }
        __except (GetExceptionCode() == EXCEPTION_STACK_OVERFLOW ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH)
        {
            return false;
        }
    }

    void __fastcall PhysicsIslands::StepIsland(std::uintptr_t world, std::uintptr_t bodies, std::int32_t bodyCount,
                                               std::uintptr_t joints, std::int32_t jointCount, float step)
    {
        if (StepCaught(world, bodies, bodyCount, joints, jointCount, step))
        {
            return;
        }
        // the probe used up the stack's guard page: without it the next overflow ends the process with no exception
        const bool guardRestored = _resetstkoflw() != 0;
        hta::dxBody* const* const islandBodies = reinterpret_cast<hta::dxBody* const*>(bodies);
        const hta::PhysicObj* firstOwner = nullptr;
        for (std::int32_t index = 0; index < bodyCount; ++index)
        {
            if (hta::dxBody* const body = islandBodies[index])
            {
                firstOwner = firstOwner != nullptr ? firstOwner : body->owner;
                body->Disable();
            }
        }
        const EngineObject* const owner =
            firstOwner != nullptr ? EngineObject::At(reinterpret_cast<std::uintptr_t>(firstOwner)) : nullptr;
        Log::Write("physics: an island of {} bodies and {} joints overflowed the stack in its solver: not stepped, its "
                   "bodies disabled (the first one's object {} '{}'){}",
                   bodyCount, jointCount, owner != nullptr ? owner->GetId() : -1,
                   owner != nullptr ? owner->GetName() : std::string_view(),
                   guardRestored ? "" : "; the stack's guard page NOT restored");
    }
}
