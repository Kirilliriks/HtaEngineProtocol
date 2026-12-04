// PlayerVehicle.h
//
// The player's vehicle as the game knows it: the id at the Player object's ([player]
// player-variable) vehicle-id. Lua GetPlayerVehicle() (so every level script), the locations
// (their message and their type 6 check), the target info and the player's controls
// (update-player-controls) take that id.
//
// SetStandIn writes another vehicle's id there, so the game's scripts, cutscenes and story take
// that vehicle as the player's, and patches the controls' call of get-player-vehicle
// (CodePatcher::InstallCall, [hooks] player-controls-vehicle-call): the player's keys still
// drive the player's own vehicle, and the driving camera still follows it (unless
// DrivingCamera follows another). The stand-in ends with SetStandIn(-1), or by itself when the
// game gives the player another vehicle or another Player object (a new level), and right before
// a pass to another map chooses the passing objects ([hooks] passage-collect): the own vehicle
// passes, never a stand-in. SetStandIn(-1)
// gives back the own vehicle's id only while that vehicle still exists, otherwise -1 (none), so
// the game can give the player a new one.

#pragma once

#include <cstdint>

namespace Engine
{
    class PlayerVehicle
    {
    public:
        PlayerVehicle() = delete;

        // The game takes the vehicle with this id as the player's; -1: the player's own again.
        // False when it is not a vehicle, there is no player, or the call cannot be patched
        // (logged).
        static bool SetStandIn(int objectId);
        // The stand-in's id; -1 for none.
        static int GetStandInId();
        // The player's own vehicle (behind a stand-in, else the player's); -1: none.
        static int GetOwnId();
        // The vehicle the game takes as the player's (vehicle-id: the stand-in while one is
        // active); -1: none.
        static int GetId();
        // The object's name begins as a player's truck's ([player] vehicle-name-prefix): a player's
        // truck, or the engine's copy of one (the workshop's try-on trucks).
        static bool HasPlayerVehicleName(int objectId);
        // Another vehicle with the name of the player's own truck or of its stand-in: the engine's
        // copy of it (the workshop's try-on trucks keep the copied truck's name, whatever it is).
        static bool IsPlayerVehicleCopy(int objectId);
        // For the length of one engine call: the game takes the vehicle with this id as the
        // player's (vehicle-id written, nothing patched; the caller passes an existing vehicle).
        // False: nothing to do (no player, or it is the player's already); else EndLend(objectId,
        // previousId) after the call gives the id back. Game thread.
        static bool Lend(int objectId, int& previousId);
        static void EndLend(int objectId, int previousId);

        // Lend for the length of a scope: EndLend as it ends. HasPlayer: false when there is no
        // player, so nothing could be lent. Game thread.
        class Loan
        {
        public:
            explicit Loan(int vehicleId) : lentId(vehicleId), lent(Lend(vehicleId, previousId)), hasPlayer(GetPlayer() != 0) {}
            ~Loan()
            {
                if (lent)
                {
                    EndLend(lentId, previousId);
                }
            }
            Loan(const Loan&) = delete;
            Loan& operator=(const Loan&) = delete;

            bool HasPlayer() const { return hasPlayer; }

        private:
            int lentId;
            int previousId = -1;
            bool lent;
            bool hasPlayer;
        };

    private:
        static std::uintptr_t GetPlayer();
        static bool IsStandInActive(std::uintptr_t player);
        // Vehicle* get-player-vehicle(), thiscall (ecx is not used)
        static std::uintptr_t __fastcall GetControlledVehicle(std::uintptr_t ecx, std::uintptr_t edx);
        // void __thiscall PassageData::Collect()
        static void __fastcall CollectPassage(std::uintptr_t passage, std::uintptr_t unused);

        using GetVehicleFunction = std::uintptr_t(__fastcall*)(std::uintptr_t ecx, std::uintptr_t edx);
        static inline GetVehicleFunction originalGetVehicle = nullptr;
        using CollectPassageFunction = void(__fastcall*)(std::uintptr_t passage, std::uintptr_t unused);
        static inline CollectPassageFunction originalCollectPassage = nullptr;
        // game thread
        static inline std::uintptr_t standInPlayer = 0;  // the Player the stand-in was written to
        static inline int standInId = -1;
        static inline int ownId = -1;
    };
}
