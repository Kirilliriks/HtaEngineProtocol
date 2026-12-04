// TargetInfo.h
//
// The target info (TargetInfoWnd, [target-info]): the name, health and distance of the vehicle
// the player aims at. Its update ([target-info] update) takes the player's vehicle (nothing without one)
// and the target the player's aiming picked (the vehicle's owner, the player, keeps it) and
// shows that object while it is a living Vehicle, StaticAutoGun or Boss. SetObject patches those
// two calls (CodePatcher::InstallCall) to show another object instead, e.g. what a player whose
// truck is destroyed looks at; PickCursorObject finds that object as the vehicle's aiming does.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class TargetInfo
    {
    public:
        TargetInfo() = delete;

        // The id of the vehicle or static gun under the cursor (the ray from the player's camera,
        // a wheel counted as its vehicle), as the player vehicle's aiming picks it; the player's
        // own vehicle too. -1: nothing, or not in the game (a menu's or a cinematic's mode).
        static int PickCursorObject();

        // The target info shows the object with this id (-1: nothing) instead of the player's
        // target, with or without the player's vehicle. False when it cannot be patched (logged).
        static bool SetObject(int objectId);
        // The player's target again.
        static void ClearObject();

    private:
        // Vehicle* __thiscall (player)::GetVehicle()
        static std::uintptr_t __fastcall GetPlayerVehicle(std::uintptr_t player, std::uintptr_t unused);
        // int __thiscall (vehicle)::GetTargetId()
        static std::int32_t __fastcall GetTargetId(std::uintptr_t vehicle, std::uintptr_t unused);
        static bool Install(std::string& errorMessage);

        using GetPlayerVehicleFunction = std::uintptr_t(__fastcall*)(std::uintptr_t player, std::uintptr_t unused);
        static inline GetPlayerVehicleFunction originalGetPlayerVehicle = nullptr;
        using GetTargetIdFunction = std::int32_t(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused);
        static inline GetTargetIdFunction originalGetTargetId = nullptr;
        static inline bool objectSet = false;   // game thread
        static inline int shownObjectId = -1;  // game thread
    };
}
