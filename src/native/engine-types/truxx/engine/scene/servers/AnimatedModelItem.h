// truxx/engine/scene/servers/AnimatedModelItem.h
//
// The game's AnimatedModelItem (its source file not named in hta.exe: placed by its family (?)).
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
    struct AnimatedModelItem
    {
        std::byte id[12];  // 0x0 animated-models.item-id (AnimatedModelItem): a String: the model's id
        std::byte file[12];  // 0xC animated-models.item-file (AnimatedModelItem): a String: "file:" and the definitions file
        std::byte params[12];  // 0x18 animated-models.item-params (AnimatedModelItem): a String: the <Item>'s params
        std::uint8_t present;  // 0x24 animated-models.item-present (AnimatedModelItem): Apply found it loaded

        AnimatedModelItem() = delete;
        AnimatedModelItem(const AnimatedModelItem&) = delete;
        AnimatedModelItem& operator=(const AnimatedModelItem&) = delete;

        static AnimatedModelItem* At(std::uintptr_t address) { return reinterpret_cast<AnimatedModelItem*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t Size = 0x28;  // animated-models.item-size (AnimatedModelItem)

        // animated-models.destroy-item (AnimatedModelItem), at the running build's address: ~Item(): its strings freed
        void Destroy() { EngineTypes::FunctionAt<void(__thiscall*)(AnimatedModelItem*)>(EngineTypes::Address::AnimatedModelItem_Destroy)(this); }
        // animated-models.destroy-items (AnimatedModelItem), at the running build's address, ecx, edx the first 2, the rest on the stack: each item of [first, last) destroyed
        static void DestroyRange(AnimatedModelItem* first, AnimatedModelItem* last, std::int32_t unknown1, std::int32_t unknown2) { EngineTypes::FunctionAt<void(__stdcall*)(AnimatedModelItem*, AnimatedModelItem*, std::int32_t, std::int32_t)>(EngineTypes::Address::AnimatedModelItem_DestroyRange)(first, last, unknown1, unknown2); }
    };
#pragma pack(pop)

    static_assert(offsetof(AnimatedModelItem, id) == 0x0);
    static_assert(offsetof(AnimatedModelItem, file) == 0xC);
    static_assert(offsetof(AnimatedModelItem, params) == 0x18);
    static_assert(offsetof(AnimatedModelItem, present) == 0x24);
}
