// VehiclePartLoss.h
//
// A vehicle losing its parts: Vehicle::BreakOffPart (a wheel flies off and stays a physics object
// of its own for a minute; a part - cabin, basket, gun - breaks into "vehicleSplinter" objects
// that fly, and is removed) and Vehicle::BlowOffPart (the part is removed: a wreck's chassis).
// Vehicle::Die loses them by chance (rand), so two games never lose the same; both functions are
// wrapped to raise VehiclePartLostEvent before (a listener may block the loss) and after, and
// Lose does a loss itself through them (a co-op client mirrors the host's: the After event tells
// which objects it made).
// Wheel::Break (a wheel shot: it shows as broken, it stays on) is wrapped to raise
// VehicleWheelBrokenEvent the first time; a listener may block it.
// Vehicle::ProcessModifier is wrapped to raise VehicleHealthLostEvent when it lowers the health, and to drop the
// modifiers that read the CHASSIS part of a vehicle that has none, which the game would crash on: logged, with
// VehicleModifierDroppedEvent.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>

namespace Engine
{
    class VehiclePartLoss
    {
    public:
        VehiclePartLoss() = delete;

        static bool Install(std::string& errorMessage);

        // The vehicle with this id loses its part in slotName, or its wheel at wheelIndex when
        // slotName is null or empty, raising VehiclePartLostEvent as the game's own losses do (a
        // listener that blocks it blocks this one too), after hiding the vehicle's HUD contour as
        // Vehicle::Die does. False (logged) when it is no vehicle, has no
        // such part or wheel, the part is the CHASSIS of a living vehicle ([objects] dead-object-flag
        // clear: in the game only Vehicle::Die takes it off, and Vehicle::Update reads a living
        // vehicle's chassis without checking it), or the engine could not be patched. Game thread.
        static bool Lose(int vehicleObjectId, const char* slotName, int wheelIndex, EngineProtocolVehiclePartLoss loss,
                         float force);

        static bool InstallWheelBreak(std::string& errorMessage);
        // Vehicle::ProcessModifier's patch: VehicleHealthLostEvent, VehicleModifierDroppedEvent and the CHASSIS guard,
        // made at EngineProtocol's start (every game, with or without an extension).
        static bool InstallProcessModifier(std::string& errorMessage);
        // Its shot wheels, bit N for the wheel at index N; 0: none, or no such vehicle.
        static std::uint32_t GetBrokenWheels(int vehicleObjectId);
        // Its wheel breaks through the game's own Wheel::Break, no event raised. False (logged): no
        // such vehicle or wheel, or the engine could not be patched.
        static bool BreakWheel(int vehicleObjectId, int wheelIndex);

    private:
        // bool __thiscall Vehicle::ProcessModifier(Modifier* modifier), ret 0x4
        static std::uint8_t __fastcall ProcessModifierHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t modifier);
        static std::uintptr_t GetChassis(std::uintptr_t vehicle);
        // Logs (once for a burst on one vehicle) and raises VehicleModifierDroppedEvent.
        static void ReportDroppedModifier(std::uintptr_t vehicle, const char* modifierName);
        // void __thiscall Wheel::Break()
        static void __fastcall WheelBreakHook(std::uintptr_t wheel, std::uintptr_t unused);
        // void __thiscall BreakOffPart(VehiclePart* part, float force), ret 0x8
        static void __fastcall BreakOffPartHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t part,
                                                float force);
        // void __thiscall BlowOffPart(VehiclePart* part), ret 0x4
        static void __fastcall BlowOffPartHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t part);

        // The event of stage Before.
        static EngineProtocolVehiclePartLostEvent MakeEvent(EngineProtocolVehiclePartLoss loss, std::uintptr_t vehicle,
                                                            std::uintptr_t part, float force);
        // The part's slot name ("" when it is no VehiclePart) and its index among the vehicle's
        // wheels (-1: none).
        static const char* GetSlotName(std::uintptr_t part);
        static int FindWheelIndex(std::uintptr_t vehicle, std::uintptr_t part);
        static std::uintptr_t GetWheel(std::uintptr_t vehicle, int wheelIndex);

        using BreakOffPartFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused,
                                                       std::uintptr_t part, float force);
        using BlowOffPartFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused,
                                                      std::uintptr_t part);
        using WheelBreakFunction = void(__fastcall*)(std::uintptr_t wheel, std::uintptr_t unused);
        static inline WheelBreakFunction originalWheelBreak = nullptr;
        using ProcessModifierFunction = std::uint8_t(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t modifier);
        static inline ProcessModifierFunction originalProcessModifier = nullptr;
        static inline int lastDroppedVehicleId = -1;  // the vehicle of the last logged drop
        static inline BreakOffPartFunction originalBreakOffPart = nullptr;
        static inline BlowOffPartFunction originalBlowOffPart = nullptr;
    };
}
