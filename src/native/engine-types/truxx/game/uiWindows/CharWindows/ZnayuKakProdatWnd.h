// truxx/game/uiWindows/CharWindows/ZnayuKakProdatWnd.h
//
// The game's ZnayuKakProdatWnd (hta.exe: truxx\game\uiWindows\CharWindows\ZnayuKakProdatWnd.cpp), a ChildPanel.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/ChildPanel.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct ZnayuKakProdatWnd : ChildPanel
    {
        std::byte unknown21C[0xD0];
        std::int32_t tradedObject;  // 0x2EC workshop.trade-window-traded-object (ZnayuKakProdatWnd): the exchange window's traded object, its id (-1: closed)
        std::int32_t workshop;  // 0x2F0 workshop.trade-window-workshop (ZnayuKakProdatWnd): its workshop's id
        std::int32_t workshopVehicle;  // 0x2F4 workshop.trade-window-workshop-vehicle (ZnayuKakProdatWnd): the try-on truck's id
        std::byte unknown2F8[0x30];
        std::int32_t playerPrice;  // 0x328 workshop.trade-window-player-price (ZnayuKakProdatWnd): the player's chosen items' price
        std::int32_t workshopPrice;  // 0x32C workshop.trade-window-workshop-price (ZnayuKakProdatWnd): the workshop's chosen items' price
        std::int32_t kind;  // 0x330 workshop.trade-window-kind (ZnayuKakProdatWnd): 0 a truck, 1 a cabin, 2 a basket

        ZnayuKakProdatWnd() = delete;
        ZnayuKakProdatWnd(const ZnayuKakProdatWnd&) = delete;
        ZnayuKakProdatWnd& operator=(const ZnayuKakProdatWnd&) = delete;

        static ZnayuKakProdatWnd* At(std::uintptr_t address) { return reinterpret_cast<ZnayuKakProdatWnd*>(address); }
    };
#pragma pack(pop)

    static_assert(offsetof(ZnayuKakProdatWnd, tradedObject) == 0x2EC);
    static_assert(offsetof(ZnayuKakProdatWnd, workshop) == 0x2F0);
    static_assert(offsetof(ZnayuKakProdatWnd, workshopVehicle) == 0x2F4);
    static_assert(offsetof(ZnayuKakProdatWnd, playerPrice) == 0x328);
    static_assert(offsetof(ZnayuKakProdatWnd, workshopPrice) == 0x32C);
    static_assert(offsetof(ZnayuKakProdatWnd, kind) == 0x330);
}
