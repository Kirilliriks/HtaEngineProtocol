// BreakableObjectHooks.h
//
// The level's breakable objects: trees, fences, barrels, posts, lampposts, walls (about 4300 in
// r1m1, each with a name). A breakable object is standing (static), knocked loose (its physics
// body falls, is pushed) or destroyed (its broken model, splinters; it is removed some time
// later). Every change goes through BreakableObject::SetState: the collisions of truck parts,
// wheels and shells with it, explosions, and the Lua methods SetEnabled / SetDestroyed. It is
// patched to raise BreakableObjectStateEvent for a change; a listener may keep the object as it
// is (SetState still sets it).

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class BreakableObjectHooks
    {
    public:
        BreakableObjectHooks() = delete;

        static bool Install(std::string& errorMessage);

        // BreakableObject::SetState without BreakableObjectStateEvent; false when the object is
        // not a breakable object.
        static bool SetState(std::uintptr_t object, std::int32_t state);

    private:
        // void __thiscall SetState(int state), ret 0x4
        static void __fastcall SetStateHook(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t state);

        using SetStateFunction = void(__fastcall*)(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t state);
        static inline SetStateFunction originalSetState = nullptr;
    };
}
