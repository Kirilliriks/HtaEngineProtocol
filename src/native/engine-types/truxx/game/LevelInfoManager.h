// truxx/game/LevelInfoManager.h
//
// The game's LevelInfoManager (its source file not named in hta.exe: placed by its family (?)).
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
    struct LevelNode;
    struct String;

#pragma pack(push, 1)
    struct LevelInfoManager
    {
        std::byte unknown0[0x60];
        LevelNode* levelsHead;  // 0x60 map-visibility.levels-head (LevelInfoManager): its std::map by level name: the head node

        LevelInfoManager() = delete;
        LevelInfoManager(const LevelInfoManager&) = delete;
        LevelInfoManager& operator=(const LevelInfoManager&) = delete;

        static LevelInfoManager* At(std::uintptr_t address) { return reinterpret_cast<LevelInfoManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // map-visibility.find-or-make (LevelInfoManager), at the running build's address, eax the first 1, the rest on the stack: the level's VisibilityMap, made when it has none
        static void* FindOrMake(LevelInfoManager* manager, const String* levelName) { return EngineTypes::FunctionAt<void*(__stdcall*)(LevelInfoManager*, const String*)>(EngineTypes::Address::LevelInfoManager_FindOrMake)(manager, levelName); }
        // map-info.find-level (LevelInfoManager), at the running build's address, ebx, edi the first 2, the rest on the stack: the level's LevelInfo, null: none
        static void* FindLevel(LevelInfoManager* manager, const String* levelName) { return EngineTypes::FunctionAt<void*(__stdcall*)(LevelInfoManager*, const String*)>(EngineTypes::Address::LevelInfoManager_FindLevel)(manager, levelName); }
        // map-visibility.tree-next (LevelInfoManager), at the running build's address, edx the first 1, the rest on the stack: a std::map's iterator increment, for the maps of this node layout (the levels', the map info's objects): the next node in key order, the head after the last
        static void NextMapNode(std::uintptr_t* node) { EngineTypes::FunctionAt<void(__stdcall*)(std::uintptr_t*)>(EngineTypes::Address::LevelInfoManager_NextMapNode)(node); }
    };
#pragma pack(pop)

    static_assert(offsetof(LevelInfoManager, levelsHead) == 0x60);
}
