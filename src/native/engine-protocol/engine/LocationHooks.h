// LocationHooks.h
//
// The level's locations (the engine data's [location]).

#pragma once

#include <cstdint>

namespace Engine
{
    class LocationHooks
    {
    public:
        // The radius of its sphere; 0 when it has no geometry.
        static float GetRadius(std::uintptr_t location);
        // Whether the object entered it and has not left ([location] contains-object).
        static bool ContainsObject(std::uintptr_t location, std::int32_t objectId);
    };
}
