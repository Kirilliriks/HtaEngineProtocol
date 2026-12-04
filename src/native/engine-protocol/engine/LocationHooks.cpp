// LocationHooks.cpp

#include "engine/LocationHooks.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Location.h"

namespace Engine
{
    float LocationHooks::GetRadius(std::uintptr_t location)
    {
        using GetRadiusFunction = float(__fastcall*)(std::uintptr_t geometry, std::uintptr_t unused);
        const Protocol::Location& data = Protocol::Get().location;
        const auto geometry =
            location != 0 && data.getRadius != 0 ? reinterpret_cast<std::uintptr_t>(hta::Location::At(location)->geometry) : 0;
        return geometry != 0 ? reinterpret_cast<GetRadiusFunction>(data.getRadius)(geometry, 0) : 0.0f;
    }

    bool LocationHooks::ContainsObject(std::uintptr_t location, std::int32_t objectId)
    {
        return location != 0 && hta::Location::At(location)->ContainsObject(objectId);
    }
}
