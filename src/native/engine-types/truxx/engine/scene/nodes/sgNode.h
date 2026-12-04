// truxx/engine/scene/nodes/sgNode.h
//
// The game's SgNode (hta.exe: truxx\engine\scene\nodes\sgNode.cpp).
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
#pragma pack(push, 1)
    struct SgNode
    {

        SgNode() = delete;
        SgNode(const SgNode&) = delete;
        SgNode& operator=(const SgNode&) = delete;

        static SgNode* At(std::uintptr_t address) { return reinterpret_cast<SgNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x18, vehicle-part.node-get-interface (SgNode): a value or object of the node by its id into out (SgAnimatedModelNode: 0x2203 its model instance); 0: no such id
        std::int32_t GetInterface(std::int32_t id, void* out) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(SgNode*, std::int32_t, void*)>(this, 0x18)(this, id, out); }
        // function table +0x3C, vehicle-part.node-get-resources (SgNode): the server of its resources (SgAnimatedModelNode: the application's AnimatedModelsServer)
        void* GetResources() { return EngineTypes::Virtual<void*(__thiscall*)(SgNode*)>(this, 0x3C)(this); }
    };
#pragma pack(pop)

}
