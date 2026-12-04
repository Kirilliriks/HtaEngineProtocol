// truxx/game/MapObjectNode.h
//
// The game's MapObjectNode (its source file not named in hta.exe: placed by its family (?)).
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
    struct MapObjectInfo;

#pragma pack(push, 1)
    struct MapObjectNode
    {
        MapObjectNode* left;  // 0x0 tree.node-left (MapObjectNode): the head's: the first node
        MapObjectNode* parent;  // 0x4 tree.node-parent (MapObjectNode): the head's: the root
        MapObjectNode* right;  // 0x8 tree.node-right (MapObjectNode): the head's: the last node
        const char* name;  // 0xC map-info.object-node-key (MapObjectNode): the object's name, an engine string
        std::byte unknown10[0x8];
        MapObjectInfo* info;  // 0x18 map-info.object-node-info (MapObjectNode)

        MapObjectNode() = delete;
        MapObjectNode(const MapObjectNode&) = delete;
        MapObjectNode& operator=(const MapObjectNode&) = delete;

        static MapObjectNode* At(std::uintptr_t address) { return reinterpret_cast<MapObjectNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(MapObjectNode, left) == 0x0);
    static_assert(offsetof(MapObjectNode, parent) == 0x4);
    static_assert(offsetof(MapObjectNode, right) == 0x8);
    static_assert(offsetof(MapObjectNode, name) == 0xC);
    static_assert(offsetof(MapObjectNode, info) == 0x18);
}
