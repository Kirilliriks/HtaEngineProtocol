// LandscapeCellCheck.h - test aid, ENGINE_PROTOCOL_DEBUG builds only.
//
// The landscape collision grid ([landscape-collision]) keeps a cell's collisions on only while an awake physics object
// with a body is in it: an asleep object in an inactive cell touches nothing, the ground included. A level's file may
// place objects under the ground (r2m1: 144 ParticleSplinter objects within 7 m of the point (0, 0, 0)). They lie still
// until something awake comes into their cell; then the ground pushes them up, and a pile of them can ask the physics
// solver for more stack than the game has (its matrix grows with the square of the contacts).
//
// The grid's update is patched ([hooks] landscape-cells-update): after it, each cell that
// turned active with a ParticleSplinter in it is written to engine-protocol.log with the awake objects in and around
// it, which made it active, and the pieces' count and lowest height.

#pragma once

#ifdef ENGINE_PROTOCOL_DEBUG

#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{
    class LandscapeCellCheck
    {
    public:
        LandscapeCellCheck() = delete;

        // Patches the grid's update. False (and why) when it cannot.
        static bool Install(std::string& errorMessage);

    private:
        // void __thiscall (landscape collision grid)::Update()
        static void __fastcall Update(std::uintptr_t grid, std::uintptr_t unused);
        // Before and after the original: each cell's active state, then the cells it turned active.
        static void Before(std::uintptr_t grid);
        static void After(std::uintptr_t grid);
        // Writes the cells (indices row * cellsPerRow + column) that turned active and hold a ParticleSplinter.
        static void Report(const std::vector<std::int32_t>& activated, std::int32_t cellsPerRow);

        using UpdateFunction = void(__fastcall*)(std::uintptr_t grid, std::uintptr_t unused);
        static inline UpdateFunction originalUpdate = nullptr;
        static inline std::vector<std::uint8_t> activeBefore;  // each cell's active byte before the update
    };
}

#endif
