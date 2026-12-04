// truxx/Server/Objects/Base/VehiclePrototypeInfo.h
//
// The game's VehiclePrototypeInfo (its source file not named in hta.exe: placed by its family (?)), a PrototypeInfo.
// Its own known fields at their offsets, after its base's, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"
#include "truxx/Server/Objects/Base/PrototypeInfo.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct VehiclePrototypeInfo : PrototypeInfo
    {
        std::byte unknown40[0x3C];
        std::byte slotNames;  // 0x7C vehicle-prototype.slot-names (VehiclePrototypeInfo): a vector of its part slot names, engine strings (take its address; SlotNamesBegin / End inside it)
        std::byte unknown7D[0x53];
        float cameraHeight;  // 0xD0 vehicle-prototype.camera-height (VehiclePrototypeInfo): CameraHeight: how far above the vehicle the camera looks

        VehiclePrototypeInfo() = delete;
        VehiclePrototypeInfo(const VehiclePrototypeInfo&) = delete;
        VehiclePrototypeInfo& operator=(const VehiclePrototypeInfo&) = delete;

        static VehiclePrototypeInfo* At(std::uintptr_t address) { return reinterpret_cast<VehiclePrototypeInfo*>(address); }

        static constexpr std::uint32_t SlotNamesBegin = 0x4;  // vehicle-prototype.slot-names-begin (VehiclePrototypeInfo): slotNames -> its first entry
        static constexpr std::uint32_t SlotNamesEnd = 0x8;  // vehicle-prototype.slot-names-end (VehiclePrototypeInfo): slotNames -> behind its last
        static constexpr std::uint32_t SlotNameSize = 0xC;  // vehicle-prototype.slot-name-size (VehiclePrototypeInfo): an entry: an engine string
        static constexpr std::uint32_t SlotResource = 0x34;  // vehicle-prototype.slot-resource (VehiclePrototypeInfo): a slot description -> int32 the resource type of the parts it takes

        // vehicle-prototype.slot-description (VehiclePrototypeInfo), at the running build's address: the slot's description in its slot tree; null: none
        std::byte* GetSlotDescription(const void* slotName) { return EngineTypes::FunctionAt<std::byte*(__thiscall*)(VehiclePrototypeInfo*, const void*)>(EngineTypes::Address::VehiclePrototypeInfo_GetSlotDescription)(this, slotName); }
    };
#pragma pack(pop)

    static_assert(offsetof(VehiclePrototypeInfo, slotNames) == 0x7C);
    static_assert(offsetof(VehiclePrototypeInfo, cameraHeight) == 0xD0);
}
