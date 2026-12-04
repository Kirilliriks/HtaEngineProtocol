// truxx/game/NavPointManager.h
//
// The game's NavPointManager (its source file not named in hta.exe: placed by its family (?)).
// Its own known fields at their offsets, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct String;

#pragma pack(push, 1)
    struct NavPointManager
    {
        std::byte unknown0[0x4];
        std::uintptr_t pointsHead;  // 0x4 nav-points.points-head (NavPointManager): its points' std::map by id: the head node

        NavPointManager() = delete;
        NavPointManager(const NavPointManager&) = delete;
        NavPointManager& operator=(const NavPointManager&) = delete;

        static NavPointManager* At(std::uintptr_t address) { return reinterpret_cast<NavPointManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // nav-points.find (NavPointManager), at the running build's address, ecx, eax, ebx the first 3, the rest on the stack: the points map's node of the id (the head: none)
        static void FindNode(NavPointManager* manager, std::uintptr_t* node, const std::int32_t* id) { EngineTypes::FunctionAt<void(__stdcall*)(NavPointManager*, std::uintptr_t*, const std::int32_t*)>(EngineTypes::Address::NavPointManager_FindNode)(manager, node, id); }
        // nav-points.add-location (NavPointManager), at the running build's address, eax the first 1, the rest on the stack: the player's own point there; -1: none
        static std::int32_t AddLocation(const float* position, NavPointManager* manager, const String* levelName) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(const float*, NavPointManager*, const String*)>(EngineTypes::Address::NavPointManager_AddLocation)(position, manager, levelName); }
        // nav-points.list-of-type (NavPointManager), at the running build's address, __stdcall: out: a std::vector<int> of the level's points of the type
        static void* ListOfType(NavPointManager* manager, void* out, const String* levelName, std::int32_t type) { return EngineTypes::FunctionAt<void*(__stdcall*)(NavPointManager*, void*, const String*, std::int32_t)>(EngineTypes::Address::NavPointManager_ListOfType)(manager, out, levelName, type); }
    };
#pragma pack(pop)

    static_assert(offsetof(NavPointManager, pointsHead) == 0x4);
}
