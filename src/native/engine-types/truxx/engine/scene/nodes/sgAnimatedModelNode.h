// truxx/engine/scene/nodes/sgAnimatedModelNode.h
//
// The game's SgAnimatedModelNode (its source file not named in hta.exe: placed by its family (?)), a SgNode.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/scene/nodes/sgNode.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct SgAnimatedModelNode : SgNode
    {
        std::byte unknown0[0x174];
        std::int32_t modelIndex;  // 0x174 vehicle-part.node-model-handle (SgAnimatedModelNode): its model's index in the AnimatedModelsServer (GetInterface 0x1108 gives it)

        SgAnimatedModelNode() = delete;
        SgAnimatedModelNode(const SgAnimatedModelNode&) = delete;
        SgAnimatedModelNode& operator=(const SgAnimatedModelNode&) = delete;

        static SgAnimatedModelNode* At(std::uintptr_t address) { return reinterpret_cast<SgAnimatedModelNode*>(address); }

        static constexpr std::int32_t ModelInstanceInterface = 0x2203;  // vehicle-part.model-instance-interface (SgAnimatedModelNode): GetInterface's id of its model instance, a part of the node (its +0x1F0): its first int32 the model state
        static constexpr std::uint32_t InstanceStates = 0x18;  // vehicle-part.instance-states (SgAnimatedModelNode): model instance -> std::uint8_t*: a state per skin part of the model
    };
#pragma pack(pop)

    static_assert(offsetof(SgAnimatedModelNode, modelIndex) == 0x174);
}
