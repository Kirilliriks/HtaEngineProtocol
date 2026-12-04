// VehiclePartDamage.h
//
// The damage a vehicle's parts show: each part (cabin, basket, gun, the chassis) has its own
// health and, apart from it, the breakable groups of its model (vehicleparts.xml GroupsHealth:
// Main, Breakable1..14) - each group its own health and the visual state that health picks (a
// dented door, a torn-off fender). A hit lowers the part's health and the hit group's
// (VehiclePart::DamageGroup, which also adds the bullet hole); a repair raises the part's health
// and every group's by the same (VehiclePart::RepairGroups, which also clears the bullet holes).
// Both are wrapped to raise VehiclePartHealthChangedEvent after them (a hit with what it was and
// what did it: Vehicle::Damage tells the damage source); GetGroups / SetGroups read and write a
// part's groups (SetGroups puts the states on the model as DamageGroup does); ReplayHit repeats a
// hit with DamageGroup itself (another game's hit on this game's copy, with all its effects).

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>
#include <utility>

namespace Engine
{
    class VehiclePartDamage
    {
    public:
        VehiclePartDamage() = delete;

        static bool Install(std::string& errorMessage);

        // The groups of the vehicle's part in slotName ("CHASSIS": its chassis), up to capacity of
        // them; how many it has, -1 without the part or its model.
        static std::int32_t GetGroups(std::uintptr_t vehicle, const char* slotName, EngineProtocolPartGroup* groups,
                                      std::int32_t capacity);
        // Writes them (count: as many as it has): each health kept in 0 .. its maximum, each state
        // in its states; a changed state goes onto the model. False without the part or its model,
        // or for another count.
        static bool SetGroups(std::uintptr_t vehicle, const char* slotName, const EngineProtocolPartGroup* groups,
                              std::int32_t count);

        // void __thiscall VehiclePart::DamageGroup(const GroupDamage* damage), ret 0x4 - the
        // original (the hit marks of a hit without damage, Vehicle::AddHitMarks)
        static void DamageGroup(std::uintptr_t part, const void* damage);
        // The hit again on the vehicle's part in slotName; false without the part or its model.
        static bool ReplayHit(std::uintptr_t vehicle, const char* slotName, const EngineProtocolPartHit& hit);

        // What does the damage that runs now (Vehicle::Damage's source, -1 outside it); returns the
        // one before (put back after it). Game thread.
        static std::int32_t SetDamageSource(std::int32_t objectId) { return std::exchange(damageSource, objectId); }

    private:
        // The part's model: its instance (the states) and description (the groups' states).
        struct Model
        {
            std::uintptr_t instance = 0;
            std::uintptr_t description = 0;
            std::uintptr_t records = 0;  // the part's first group record
            std::int32_t groupCount = 0;
        };
        static bool FindModel(std::uintptr_t part, Model& model);
        static std::int32_t GetStateCount(const Model& model, std::int32_t group);

        static void __fastcall DamageGroupHook(std::uintptr_t part, std::uintptr_t unused, const void* damage);
        // void __thiscall VehiclePart::RepairGroups(float oldHealth), ret 0x4
        static void __fastcall RepairGroupsHook(std::uintptr_t part, std::uintptr_t unused, float oldHealth);
        // damage: the hit's GroupDamage (Hit), null for Health
        static void Raise(std::uintptr_t part, EngineProtocolVehiclePartHealthChange change, const void* damage);

        using DamageGroupFunction = void(__fastcall*)(std::uintptr_t part, std::uintptr_t unused, const void* damage);
        using RepairGroupsFunction = void(__fastcall*)(std::uintptr_t part, std::uintptr_t unused, float oldHealth);
        static inline DamageGroupFunction originalDamageGroup = nullptr;
        static inline RepairGroupsFunction originalRepairGroups = nullptr;
        static inline std::int32_t damageSource = -1;
    };
}
