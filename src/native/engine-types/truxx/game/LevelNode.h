// truxx/game/LevelNode.h
//
// The game's LevelNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct VisibilityMap;

#pragma pack(push, 1)
    struct LevelNode
    {
        LevelNode* left;  // 0x0 tree.node-left (LevelNode): the head's: the first node
        LevelNode* parent;  // 0x4 tree.node-parent (LevelNode): the head's: the root
        LevelNode* right;  // 0x8 tree.node-right (LevelNode): the head's: the last node
        const char* name;  // 0xC map-visibility.node-key (LevelNode): the level's name, an engine string
        std::byte unknown10[0x8];
        VisibilityMap* map;  // 0x18 map-visibility.node-map (LevelNode)

        LevelNode() = delete;
        LevelNode(const LevelNode&) = delete;
        LevelNode& operator=(const LevelNode&) = delete;

        static LevelNode* At(std::uintptr_t address) { return reinterpret_cast<LevelNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(LevelNode, left) == 0x0);
    static_assert(offsetof(LevelNode, parent) == 0x4);
    static_assert(offsetof(LevelNode, right) == 0x8);
    static_assert(offsetof(LevelNode, name) == 0xC);
    static_assert(offsetof(LevelNode, map) == 0x18);
}
