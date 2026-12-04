// truxx/game/uiWindows/ModelWnd.h
//
// The game's ModelWnd (its source file not named in hta.exe: placed by its family (?)), a ImageWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/engine/ui/ImageWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct AnimModel;

#pragma pack(push, 1)
    struct ModelWnd : ImageWnd
    {
        std::byte unknown21C[0x1C];
        AnimModel* model;  // 0x238 model-window.model (ModelWnd): the model shown, null: none
        void* animation;  // 0x23C model-window.animation (ModelWnd): the model's animation player, made by set-model
        std::int32_t skin;  // 0x240 model-window.skin (ModelWnd): the file's modelCfg: the body parts (0 after set-model)
        std::byte unknown244[0x24];
        float scale[3];  // 0x268 model-window.scale (ModelWnd): the layout's ModelScale
        float translation[3];  // 0x274 model-window.translation (ModelWnd): the layout's ModelTranslation
        float rotation[4];  // 0x280 model-window.rotation (ModelWnd): the layout's ModelRotation (x y z w)

        ModelWnd() = delete;
        ModelWnd(const ModelWnd&) = delete;
        ModelWnd& operator=(const ModelWnd&) = delete;

        static ModelWnd* At(std::uintptr_t address) { return reinterpret_cast<ModelWnd*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(ModelWnd, model) == 0x238);
    static_assert(offsetof(ModelWnd, animation) == 0x23C);
    static_assert(offsetof(ModelWnd, skin) == 0x240);
    static_assert(offsetof(ModelWnd, scale) == 0x268);
    static_assert(offsetof(ModelWnd, translation) == 0x274);
    static_assert(offsetof(ModelWnd, rotation) == 0x280);
}
