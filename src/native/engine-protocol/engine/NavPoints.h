// NavPoints.h
//
// The player's own nav point of a level ([nav-points]: the level map's nav point button; one per
// level). UserNavPointEvent tells when one is set or removed - by the player, by a saved game's
// load, or by SetUserLocation - from the manager's own add and remove ([hooks] nav-point-add,
// nav-point-remove); an add that takes the place of the level's old point tells only the new one.
// SetUserLocation sets or removes one through the game's own functions (the map's add-location,
// the manager's remove). Game thread.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class NavPoints
    {
    public:
        NavPoints() = delete;

        static bool Install(std::string& errorMessage);  // UserNavPointEvent (also for SetUserLocation)

        // The level's own point at position (x, y, z), or removed (position null). False (logged):
        // not added, none to remove, not in this game build.
        static bool SetUserLocation(const char* levelName, const float* position);

    private:
        // int Add(NavPoint* in eax, NavPointManager* in edi): as __stdcall(point, manager)
        using AddFunction = std::int32_t(__stdcall*)(std::uintptr_t point, std::uintptr_t manager);
        using RemoveFunction = std::int32_t(__stdcall*)(std::uintptr_t manager, std::int32_t id);

        static std::int32_t __stdcall AddHook(std::uintptr_t point, std::uintptr_t manager);
        static std::int32_t __stdcall RemoveHook(std::uintptr_t manager, std::int32_t id);
        static std::uintptr_t GetManager();
        // The point of that id (0: none) / the level's own point's id (-1: none), by the manager's
        // own Find and ListOfType.
        static std::uintptr_t FindPoint(std::uintptr_t manager, std::int32_t id);
        static std::int32_t FindUserLocation(std::uintptr_t manager, const std::string& levelName);
        static bool IsUserLocation(std::uintptr_t point);
        static void Raise(std::uintptr_t point, bool present);

        static inline std::uintptr_t originalAdd = 0;       // an AddFunction
        static inline RemoveFunction originalRemove = nullptr;
        static inline int adding = 0;      // inside an add (its remove of the old point tells nothing)
        static inline bool byApi = false;  // inside SetUserLocation
    };
}
