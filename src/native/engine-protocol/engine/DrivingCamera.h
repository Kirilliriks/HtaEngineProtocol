// DrivingCamera.h
//
// The player's driving camera (fields of the application, [game] camera-*). Every frame the
// player's controls (UpdatePlayerVehicleControls) hand the player's vehicle to the camera's
// update (the application in eax, the vehicle in ebx), which follows it in mode 2 (driving).
// SetVehicle patches that one call (CodePatcher::InstallCall) to hand another vehicle instead:
// the camera follows it while the player's controls still drive the player's own.

#pragma once

#include <cstdint>

namespace Engine
{
    class DrivingCamera
    {
    public:
        DrivingCamera() = delete;

        // The camera follows the vehicle with this id; -1: the player's again (also when the
        // vehicle is gone). False when it is not a vehicle or the call cannot be patched (logged).
        static bool SetVehicle(int objectId);

    private:
        // void (application in eax, vehicle in ebx), __stdcall through the register adapter
        static void __stdcall UpdateCamera(std::uintptr_t application, std::uintptr_t vehicle);

        using UpdateCameraFunction = void(__stdcall*)(std::uintptr_t application, std::uintptr_t vehicle);
        static inline std::uintptr_t originalUpdateCamera = 0;  // an UpdateCameraFunction
        static inline int followedObjectId = -1;  // game thread
    };
}
