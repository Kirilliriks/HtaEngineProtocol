// truxx/Server/Objects/Base/ObjContainer.h
//
// The game's ObjContainer (hta.exe: truxx\Server\Objects\Base\ObjContainer.cpp).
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
    struct ObjContainer
    {
        std::byte unknown0[0x34];
        std::byte objectTable;  // 0x34 objects.table-offset (ObjContainer): its objects by id: a SlotTable (take its address)
        std::byte unknown35[0x63];
        std::int32_t saveMode;  // 0x98 objects.save-mode-offset (ObjContainer): 1 while a game is saved or loaded: a loaded object keeps its saved id, a part its own gadgets' changes
        std::byte fullNames;  // 0x9C objects.full-names-offset (ObjContainer): std::map<string, string>: an object's name -> its FullName (take its address)
        std::byte unknown9D[0x13];
        std::int64_t gameTime;  // 0xB0 objects.game-time-offset (ObjContainer): milliseconds, advanced by its update
        std::byte unknownB8[0x58];
        std::int32_t* removedObjects[2];  // 0x110 objects.removed-objects-offset (ObjContainer): the first and behind the last of the slot indices of the objects removed, not deleted yet
        std::byte unknown118[0x5];
        std::uint8_t updating;  // 0x11D objects.updating-offset (ObjContainer): set while its update updates the objects

        ObjContainer() = delete;
        ObjContainer(const ObjContainer&) = delete;
        ObjContainer& operator=(const ObjContainer&) = delete;

        static ObjContainer* At(std::uintptr_t address) { return reinterpret_cast<ObjContainer*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // objects.delete-removed-objects (ObjContainer), at the running build's address: the deletion pass: deletes the removed objects (the server's update runs it every frame, a level's load too)
        void DeleteRemovedObjects() { EngineTypes::FunctionAt<void(__thiscall*)(ObjContainer*)>(EngineTypes::Address::ObjContainer_DeleteRemovedObjects)(this); }
        // objects.begin-saved-objects-load (ObjContainer), at the running build's address: a save's load calls it before its objects' load
        void BeginSavedObjectsLoad() { EngineTypes::FunctionAt<void(__thiscall*)(ObjContainer*)>(EngineTypes::Address::ObjContainer_BeginSavedObjectsLoad)(this); }
        // objects.end-saved-objects-load (ObjContainer), at the running build's address: ... and this after it
        void EndSavedObjectsLoad() { EngineTypes::FunctionAt<void(__thiscall*)(ObjContainer*)>(EngineTypes::Address::ObjContainer_EndSavedObjectsLoad)(this); }
        // objects.manager-variable, the global at the running build's address
        static ObjContainer*& Instance() { return EngineTypes::GlobalAt<ObjContainer*>(EngineTypes::Address::ObjContainer_Instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(ObjContainer, objectTable) == 0x34);
    static_assert(offsetof(ObjContainer, saveMode) == 0x98);
    static_assert(offsetof(ObjContainer, fullNames) == 0x9C);
    static_assert(offsetof(ObjContainer, gameTime) == 0xB0);
    static_assert(offsetof(ObjContainer, removedObjects) == 0x110);
    static_assert(offsetof(ObjContainer, updating) == 0x11D);
}
