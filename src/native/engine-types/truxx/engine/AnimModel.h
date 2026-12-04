// truxx/engine/AnimModel.h
//
// The game's AnimModel (its source file not named in hta.exe: placed by its family (?)).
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
    struct AnimModel
    {
        std::byte unknown0[0x130];
        std::byte* textureSetsBegin;  // 0x130 model-window.texture-sets (AnimModel): TextureSetSize bytes each
        std::byte* textureSetsEnd;  // 0x134 model-window.texture-sets-end (AnimModel)
        std::byte unknown138[0x4];
        std::uint8_t allSkins;  // 0x13C animated-models.model-all-skins (AnimModel): all its skins (else a set of them)
        std::byte unknown13D[0xF];
        std::uint8_t resetsSkinTextures;  // 0x14C animated-models.model-resets-skin-textures (AnimModel): the animated models' apply resets its skin textures
        std::byte unknown14D[0x7];
        std::byte* skinPartsBegin;  // 0x154 model-window.skin-parts (AnimModel): SkinPartSize bytes each
        std::byte* skinPartsEnd;  // 0x158 model-window.skin-parts-end (AnimModel)
        std::byte unknown15C[0x4];
        std::uint32_t skinCount;  // 0x160 model-window.skin-count (AnimModel)

        AnimModel() = delete;
        AnimModel(const AnimModel&) = delete;
        AnimModel& operator=(const AnimModel&) = delete;

        static AnimModel* At(std::uintptr_t address) { return reinterpret_cast<AnimModel*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t TextureSetSize = 0x10;  // model-window.texture-set-size (AnimModel)
        static constexpr std::uint32_t SkinPartSize = 0x44;  // model-window.skin-part-size (AnimModel)
        static constexpr std::uint32_t SkinPartVariants = 0x38;  // model-window.skin-part-variants (AnimModel): a skin part -> its first variant
        static constexpr std::uint32_t SkinPartVariantsEnd = 0x3C;  // model-window.skin-part-variants-end (AnimModel)
        static constexpr std::uint32_t SkinPartVariantSize = 0x10;  // model-window.skin-part-variant-size (AnimModel)

        // vehicle-part.apply-states (AnimModel), at the running build's address: an instance's state bytes, one per skin part (a vehicle part's damage group), put on that instance
        void ApplyStates(void* instance) { EngineTypes::FunctionAt<void(__thiscall*)(AnimModel*, void*)>(EngineTypes::Address::AnimModel_ApplyStates)(this, instance); }
        // vehicle-part.apply-state-nodes (AnimModel), at the running build's address: the same for the instance's nodes
        void ApplyStateNodes(void* instance) { EngineTypes::FunctionAt<void(__thiscall*)(AnimModel*, void*)>(EngineTypes::Address::AnimModel_ApplyStateNodes)(this, instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(AnimModel, textureSetsBegin) == 0x130);
    static_assert(offsetof(AnimModel, textureSetsEnd) == 0x134);
    static_assert(offsetof(AnimModel, allSkins) == 0x13C);
    static_assert(offsetof(AnimModel, resetsSkinTextures) == 0x14C);
    static_assert(offsetof(AnimModel, skinPartsBegin) == 0x154);
    static_assert(offsetof(AnimModel, skinPartsEnd) == 0x158);
    static_assert(offsetof(AnimModel, skinCount) == 0x160);
}
