// truxx/engine/scene/servers/serverAnimatedModel.h
//
// The game's AnimatedModelsServer (hta.exe: truxx\engine\scene\servers\serverAnimatedModel.cpp).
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
    struct AnimatedModelItemList;

#pragma pack(push, 1)
    struct AnimatedModelsServer
    {
        std::byte unknown0[0x8];
        std::uintptr_t progressCallback;  // 0x8 animated-models.progress-callback (AnimatedModelsServer): void (int percent in ecx, context in edx), called by Apply while it reads models; 0: none
        std::byte unknownC[0x4];
        std::byte* entriesBegin;  // 0x10 animated-models.entries (AnimatedModelsServer): the loaded models, AnimatedModelEntry::Size bytes each
        std::byte* entriesEnd;  // 0x14 animated-models.entries-end (AnimatedModelsServer)
        std::byte unknown18[0x10];
        std::byte pendingItems[16];  // 0x28 animated-models.pending-items (AnimatedModelsServer): an AnimatedModelItemList, empty between two servers files' reads (take its address)

        AnimatedModelsServer() = delete;
        AnimatedModelsServer(const AnimatedModelsServer&) = delete;
        AnimatedModelsServer& operator=(const AnimatedModelsServer&) = delete;

        static AnimatedModelsServer* At(std::uintptr_t address) { return reinterpret_cast<AnimatedModelsServer*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::int32_t ModelType = 0x400A;  // vehicle-part.model-description-interface (AnimatedModelsServer): Get's type of a model's AnimModel

        // function table +0x58, animated-models.apply-function (AnimatedModelsServer): the loaded models made exactly the list's
        void Apply(AnimatedModelItemList* items) { EngineTypes::Virtual<void(__thiscall*)(AnimatedModelsServer*, AnimatedModelItemList*)>(this, 0x58)(this, items); }
        // function table +0x10, animated-models.get-function (AnimatedModelsServer): a loaded model's object of a type (ModelType: its AnimModel*)
        std::int32_t Get(std::int32_t index, std::int32_t type, void* out) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(AnimatedModelsServer*, std::int32_t, std::int32_t, void*)>(this, 0x10)(this, index, type, out); }

        // model-window.animated-models-find (AnimatedModelsServer), at the running build's address: the model's index, -1: none; byMap: its lowercase name in the names' map
        std::int32_t Find(const char* modelName, std::int32_t byMap) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(AnimatedModelsServer*, const char*, std::int32_t)>(EngineTypes::Address::AnimatedModelsServer_Find)(this, modelName, byMap); }
        // animated-models.index (AnimatedModelsServer), at the running build's address: the names' map made again
        void Index() { EngineTypes::FunctionAt<void(__thiscall*)(AnimatedModelsServer*)>(EngineTypes::Address::AnimatedModelsServer_Index)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(AnimatedModelsServer, progressCallback) == 0x8);
    static_assert(offsetof(AnimatedModelsServer, entriesBegin) == 0x10);
    static_assert(offsetof(AnimatedModelsServer, entriesEnd) == 0x14);
    static_assert(offsetof(AnimatedModelsServer, pendingItems) == 0x28);
}
