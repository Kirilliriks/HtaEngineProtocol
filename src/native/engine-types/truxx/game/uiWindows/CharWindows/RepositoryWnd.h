// truxx/game/uiWindows/CharWindows/RepositoryWnd.h
//
// The game's RepositoryWnd (its source file not named in hta.exe: placed by its family (?)), a DragDropItemsWnd.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/game/uiWindows/CharWindows/DragDropItemsWnd.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct GeomRepository;

#pragma pack(push, 1)
    struct RepositoryWnd : DragDropItemsWnd
    {
        std::byte unknown21C[0x50];
        GeomRepository* repository;  // 0x26C inventory-ui.repository-window-repository (RepositoryWnd): what it shows
        std::byte unknown270[0x1C];
        std::int32_t kind;  // 0x28C inventory-ui.repository-window-kind (RepositoryWnd): 0 the player's, 2 a shop's, ...

        RepositoryWnd() = delete;
        RepositoryWnd(const RepositoryWnd&) = delete;
        RepositoryWnd& operator=(const RepositoryWnd&) = delete;

        static RepositoryWnd* At(std::uintptr_t address) { return reinterpret_cast<RepositoryWnd*>(address); }

        // function table +0x174, inventory-ui.repository-window-set-repository (RepositoryWnd): keeps them and makes its cells anew from the repository
        std::int32_t SetRepository(GeomRepository* shown, std::int32_t repositoryKind) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(RepositoryWnd*, GeomRepository*, std::int32_t)>(this, 0x174)(this, shown, repositoryKind); }
    };
#pragma pack(pop)

    static_assert(offsetof(RepositoryWnd, repository) == 0x26C);
    static_assert(offsetof(RepositoryWnd, kind) == 0x28C);
}
