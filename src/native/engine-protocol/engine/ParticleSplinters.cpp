#include "engine/ParticleSplinters.h"

#include "engine/ObjContainerHooks.h"
#include "engine/PhysicObjHooks.h"
#include "logging/Log.h"
#include "objects/EngineClass.h"
#include "objects/EngineObject.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/Server/Objects/ParticleSplinter.h"
#include "truxx/Server/server.h"
#include "truxx/engine/landscape/LandscapeCollision.h"

namespace Engine
{
    namespace
    {
        inline EngineClassName ParticleSplinter{"ParticleSplinter"};

        bool IsStill(const float* velocity)
        {
            return velocity[0] == 0.0f && velocity[1] == 0.0f && velocity[2] == 0.0f;
        }
    }

    void ParticleSplinters::Settle()
    {
        const hta::Server* const server = hta::Server::Instance();
        if (server == nullptr || server->world == nullptr)
        {
            return;
        }
        hta::LandscapeCollision& grid = *hta::LandscapeCollision::At(reinterpret_cast<std::uintptr_t>(server->world) +
                                                                      hta::LandscapeCollision::InWorld);
        const float groundScale = hta::ParticleSplinter::GroundScale();
        const float buriedDepth = hta::ParticleSplinter::BuriedDepth();
        int removed = 0;
        int asleep = 0;
        for (const std::int32_t objectId : ObjContainerHooks::GetAllObjectIds())
        {
            const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
            if (object == 0 || !EngineObject::At(object)->IsKindOf(ParticleSplinter) ||
                EngineObject::At(object)->IsRemoved() || !PhysicObjHooks::HasBody(object))
            {
                continue;
            }
            // the piece's own update's test: its position against the ground at its x and z, cut to the heightmap's
            // whole column and row
            const Vector3 position = PhysicObjHooks::GetBodyPosition(object);
            const float ground = grid.GroundHeight(static_cast<std::int32_t>(position.x * groundScale),
                                                   static_cast<std::int32_t>(position.z * groundScale));
            if (position.y < ground - buriedDepth)
            {
                hta::Obj::At(object)->Remove();
                ++removed;
                continue;
            }
            hta::PhysicObj& piece = *hta::PhysicObj::At(object);
            alignas(16) float linear[4] = {};
            alignas(16) float angular[4] = {};
            piece.GetLinearVelocity(linear);
            piece.GetAngularVelocity(angular);
            if (IsStill(linear) && IsStill(angular))
            {
                piece.Freeze();
                ++asleep;
            }
        }
        // deleted now: a removed piece keeps its body until the deletion pass, and the step would move it before it
        const bool deleted = removed == 0 || ObjContainerHooks::DeleteRemovedObjects();
        if (removed != 0 || asleep != 0)
        {
            Log::Write("level load: {} ParticleSplinter(s) more than {:.1f} m under the ground removed{}, {} lying still put "
                       "asleep", removed, buriedDepth, deleted ? "" : " (the deletion pass refused: they go with the frame's)",
                       asleep);
        }
    }
}
