// PhysicsIslands.h
//
// The physics world's step ([collisions] physics-process-islands) splits the awake bodies into islands, the bodies
// connected by joints and contacts, and solves each ([hooks] physics-step-island, ODE's dInternalStepIsland). The solver
// keeps its constraint matrix on the stack: (rows x rows) floats, 3 rows per friction contact, so a pile of bodies
// touching each other asks for megabytes (1349 contacts: 65.5 MB). The thread's stack is what hta.exe reserves (the
// Community Remaster and Community Patch: 4 MB; RU 1.02, EN 1.03: 50 MB); beyond it the stack probe raises a stack
// overflow and the game ends. The probe runs before the solve writes any body (their velocities and places are written
// after it).
//
// InstallStackGuard patches the island's solver: a stack overflow in it is caught, the stack's guard page put back,
// the island is not stepped and its bodies are disabled ([physic-body] disable: asleep, out of the steps until
// something awake touches them). They stay where they lay; a pile woken piece by piece goes through the solver again.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class PhysicsIslands
    {
    public:
        PhysicsIslands() = delete;

        // Patches the island's solver. False (and why) when it cannot.
        static bool InstallStackGuard(std::string& errorMessage);

    private:
        // void __fastcall StepIsland(dxWorld* world, dxBody* const* bodies, int bodyCount, dxJoint* const* joints,
        // int jointCount, float step), ret 0x10
        static void __fastcall StepIsland(std::uintptr_t world, std::uintptr_t bodies, std::int32_t bodyCount,
                                          std::uintptr_t joints, std::int32_t jointCount, float step);
        // The original inside a structured exception handler; false when it overflowed the stack.
        static bool StepCaught(std::uintptr_t world, std::uintptr_t bodies, std::int32_t bodyCount, std::uintptr_t joints,
                               std::int32_t jointCount, float step);

        using StepIslandFunction = void(__fastcall*)(std::uintptr_t world, std::uintptr_t bodies, std::int32_t bodyCount,
                                                     std::uintptr_t joints, std::int32_t jointCount, float step);
        static inline StepIslandFunction originalStepIsland = nullptr;
    };
}
