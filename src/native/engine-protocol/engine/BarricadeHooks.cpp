// BarricadeHooks.cpp

#include "engine/BarricadeHooks.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineObject.h"

namespace Engine
{
    bool BarricadeHooks::Install(std::string& errorMessage)
    {
        if (Protocol::Get().objectXml.objectLoadFromXml == 0)
        {
            errorMessage = "no [objects] object-load-from-xml in this game build";
            return false;
        }
        return CodePatcher::Install(Protocol::Get().hooks.barricadeLoadFromXml, &LoadFromXml, originalLoadFromXml,
                                    errorMessage);
    }

    int __fastcall BarricadeHooks::LoadFromXml(std::uintptr_t barricade, std::uintptr_t unused, std::uintptr_t file,
                                           std::uintptr_t node)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_BarricadeRoll))
        {
            EngineProtocolBarricadeRollEvent event{EngineObject::At(barricade)->GetId()};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_BarricadeRoll, &event) == EngineProtocolEventResult_Block)
            {
                // the base load alone: no roll, as while a saved game loads
                return hta::Obj::At(barricade)->ObjLoadFromXml(reinterpret_cast<void*>(file), reinterpret_cast<void*>(node));
            }
        }
        return originalLoadFromXml(barricade, unused, file, node);
    }
}
