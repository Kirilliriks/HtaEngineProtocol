// truxx/Server/Objects/Base/Obj.h
//
// The game's Obj (hta.exe: truxx\Server\Objects\Base\Obj.cpp).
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
    struct Health;
    struct ObjChildNode;
    struct XmlFile;
    struct XmlNode;

#pragma pack(push, 1)
    struct Obj
    {
        std::byte unknown0[0x8];
        const char* name;  // 0x8 objects.object-name-offset (Obj)
        std::byte unknownC[0x28];
        std::int32_t id;  // 0x34 objects.object-id-offset (Obj): what object:GetId() returns
        std::byte unknown38[0x8];
        std::int32_t flags;  // 0x40 objects.object-flags-offset (Obj): RemovedFlag, DeadFlag, ...; 0x11 as the constructors make it
        std::byte unknown44[0xC];
        std::uint8_t setupPending;  // 0x50 objects.object-setup-pending (Obj): a new object's Setup still to run
        std::uint8_t activationPending;  // 0x51 objects.object-activation-pending (Obj): a new object's Activate still to run
        std::uint8_t notSaved;  // 0x52 objects.object-not-saved-offset (Obj)
        std::byte unknown53[0x1];
        std::int32_t belong;  // 0x54 objects.object-belong-offset (Obj): its side
        std::int32_t parentId;  // 0x58 objects.object-parent-id-offset (Obj): -1: a top object
        void* parentRepository;  // 0x5C objects.object-parent-repository-offset (Obj): the Repository it lies in, null: none
        std::int32_t lastDamageSource;  // 0x60 objects.last-damage-source-offset (Obj): object id, -1: nothing
        std::uint8_t saved;  // 0x64 objects.object-saved-offset (Obj): saved to XML in the save being written
        std::byte unknown65[0x7];
        std::int32_t prototypeId;  // 0x6C objects.object-prototype-id-offset (Obj)
        std::byte unknown70[0x4];
        ObjChildNode* children;  // 0x74 objects.object-children (Obj): head node of its children's map

        Obj() = delete;
        Obj(const Obj&) = delete;
        Obj& operator=(const Obj&) = delete;

        static Obj* At(std::uintptr_t address) { return reinterpret_cast<Obj*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::int32_t RemovedFlag = 0x2;  // objects.removed-object-flag (Obj): in flags: Remove ran
        static constexpr std::int32_t DeadFlag = 0x8;  // objects.dead-object-flag (Obj): in flags: SetDead ran

        // function table +0xFC, objects.object-setup-function (Obj)
        void Setup() { EngineTypes::Virtual<void(__thiscall*)(Obj*)>(this, 0xFC)(this); }
        // function table +0x100, objects.object-activation-function (Obj)
        void Activate() { EngineTypes::Virtual<void(__thiscall*)(Obj*)>(this, 0x100)(this); }
        // function table +0x94, objects.function-add-child (Obj)
        void AddChild(Obj* child) { EngineTypes::Virtual<void(__thiscall*)(Obj*, Obj*)>(this, 0x94)(this, child); }
        // function table +0x9C, objects.function-remove-child (Obj)
        void RemoveChild(Obj* child) { EngineTypes::Virtual<void(__thiscall*)(Obj*, Obj*)>(this, 0x9C)(this, child); }
        // function table +0xC0, objects.function-set-belong (Obj)
        void SetBelong(std::int32_t side) { EngineTypes::Virtual<void(__thiscall*)(Obj*, std::int32_t)>(this, 0xC0)(this, side); }
        // function table +0xC4, objects.get-parent-function (Obj): what holds it (a truck's: its Player or its team)
        Obj* GetParent() { return EngineTypes::Virtual<Obj*(__thiscall*)(Obj*)>(this, 0xC4)(this); }
        // function table +0x54, objects.function-remove (Obj): out of the level: deleted by the next frame's pass
        void Remove() { EngineTypes::Virtual<void(__thiscall*)(Obj*)>(this, 0x54)(this); }
        // function table +0x8C, objects.function-damage (Obj): the class's own damage: health, its parts' damage groups, a death (a DamageInfo)
        void Damage(const void* damageInfo) { EngineTypes::Virtual<void(__thiscall*)(Obj*, const void*)>(this, 0x8C)(this, damageInfo); }
        // function table +0xB4, objects.object-save-to-xml-function (Obj): the object written into node, as the game's save writes it
        void SaveToXml(XmlFile* file, XmlNode* node) { EngineTypes::Virtual<void(__thiscall*)(Obj*, XmlFile*, XmlNode*)>(this, 0xB4)(this, file, node); }

        // inventory-ui.item-health (Obj), at the running build's address: an item's health block: a ware's, a part's, a vehicle's from its chassis; a gadget a full one, anything else an empty one
        Health* GetItemHealth() { return EngineTypes::FunctionAt<Health*(__thiscall*)(Obj*)>(EngineTypes::Address::Obj_GetItemHealth)(this); }
        // objects.set-dead (Obj), at the running build's address: its death: DeadFlag, and the first time the interface's notice and game event 9 (GE_OBJECT_DIE) with its id
        void SetDead() { EngineTypes::FunctionAt<void(__thiscall*)(Obj*)>(EngineTypes::Address::Obj_SetDead)(this); }
        // objects.object-update (Obj), at the running build's address: Obj's own Update (not an override's): what every object's update does
        void ObjUpdate(float deltaTime, std::int32_t flag) { EngineTypes::FunctionAt<void(__thiscall*)(Obj*, float, std::int32_t)>(EngineTypes::Address::Obj_ObjUpdate)(this, deltaTime, flag); }
        // objects.object-message (Obj), at the running build's address: Obj's own message handler
        std::int32_t ObjOnMessage(const void* message) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Obj*, const void*)>(EngineTypes::Address::Obj_ObjOnMessage)(this, message); }
        // objects.object-load-from-xml (Obj), at the running build's address: Obj's own LoadFromXml (its part of an object's load)
        std::int32_t ObjLoadFromXml(void* file, void* node) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Obj*, void*, void*)>(EngineTypes::Address::Obj_ObjLoadFromXml)(this, file, node); }
        // objects.apply-affix (Obj), at the running build's address: the affix's changes applied and its id listed (Lua ApplyAffixByName)
        bool ApplyAffix(const void* affix) { return EngineTypes::FunctionAt<bool(__thiscall*)(Obj*, const void*)>(EngineTypes::Address::Obj_ApplyAffix)(this, affix); }
    };
#pragma pack(pop)

    static_assert(offsetof(Obj, name) == 0x8);
    static_assert(offsetof(Obj, id) == 0x34);
    static_assert(offsetof(Obj, flags) == 0x40);
    static_assert(offsetof(Obj, setupPending) == 0x50);
    static_assert(offsetof(Obj, activationPending) == 0x51);
    static_assert(offsetof(Obj, notSaved) == 0x52);
    static_assert(offsetof(Obj, belong) == 0x54);
    static_assert(offsetof(Obj, parentId) == 0x58);
    static_assert(offsetof(Obj, parentRepository) == 0x5C);
    static_assert(offsetof(Obj, lastDamageSource) == 0x60);
    static_assert(offsetof(Obj, saved) == 0x64);
    static_assert(offsetof(Obj, prototypeId) == 0x6C);
    static_assert(offsetof(Obj, children) == 0x74);
}
