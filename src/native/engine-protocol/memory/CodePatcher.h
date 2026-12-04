// CodePatcher.h
//
// Patches engine functions in memory while the game runs, so EngineProtocol is told when the
// engine does something (e.g. creates an object). The executable on disk is never changed, and
// where to patch comes from the engine data file (Protocol::PatchedFunction), so another game
// build only needs another data file.
//
// A patch replaces the function's first instructions with a jump to EngineProtocol's function.
// The moved instructions go into a "trampoline" followed by a jump back, so the replacement can
// call the original (through the pointer Install returns) and add its own work around it. The
// replacement must have exactly the engine function's signature and calling convention (a
// __thiscall method is replaced by a __fastcall function whose second argument, edx, is unused).
//
// Some engine functions take an argument in a register no C++ calling convention uses that way
// (e.g. SaveGame's folder in eax). For them CodePatcher puts a small adapter between the engine
// and C++ (RegisterConvention): the replacement, the original and a caller of such a function
// are then plain __stdcall functions taking the register arguments first.
//
// InstallCall patches one call instruction instead of the function: only that caller gets the
// replacement (e.g. the driving camera's update), every other caller the engine's function.
// All machine code EngineProtocol writes or runs besides the engine's own is made here.
//
// Threads: patches are installed, replaced and removed from any thread (a listener's registration
// patches its event's functions on the registering thread). Every write over the engine's code
// suspends the game's other threads while it lasts, so none of them runs an instruction half
// written, and a thread suspended inside the instructions a patch moves goes on at their copy in
// the trampoline. The moved instructions are decoded (Zydis) first: a patch whose engine data
// does not end where an instruction ends, or moves a relative jump or call (which would go
// elsewhere from the trampoline), is refused.

#pragma once

#include "protocol/Protocol.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

class CodePatcher
{
public:
    CodePatcher() = delete;

    enum class Register : std::uint8_t  // their x86 encoding
    {
        Eax = 0,
        Ecx = 1,
        Edx = 2,
        Ebx = 3,  // ebx, esi, edi are kept for the C++ side (the adapters save and restore them)
        Esi = 6,
        Edi = 7,
    };

    // An engine function's arguments: these registers, then stackArguments 4-byte values on the
    // stack, which the function removes (ret 4 * stackArguments). The C++ side is
    // __stdcall(registers in this order..., stack arguments...), the result in eax as usual.
    struct RegisterConvention
    {
        std::vector<Register> registers;
        std::size_t stackArguments = 0;
    };

    // Patches function so it calls replacement; original is set to the callable original before
    // the patch is written (another thread may call the replacement at once). Nothing happens when
    // original is set already. False (and why in errorMessage) when the code there is not what
    // the data file says or cannot be moved; original is 0 then.
    static bool Install(const Protocol::PatchedFunction& function, const void* replacement,
                        std::uintptr_t& original, std::string& errorMessage);

    // The same with typed function pointers; nothing happens when original is set already.
    template <typename Function>
    static bool Install(const Protocol::PatchedFunction& function, Function replacement, Function& original,
                        std::string& errorMessage)
    {
        if (original != nullptr)
        {
            return true;
        }
        static_assert(sizeof(Function) == sizeof(std::uintptr_t));
        return Install(function, reinterpret_cast<const void*>(replacement),
                       *reinterpret_cast<std::uintptr_t*>(&original), errorMessage);
    }

    // The same for a function with register arguments: replacement and original are __stdcall
    // as RegisterConvention says. Nothing happens when original is set already.
    static bool Install(const Protocol::PatchedFunction& function, const RegisterConvention& convention,
                        const void* replacement, std::uintptr_t& original, std::string& errorMessage);

    // Points one engine call instruction (call rel32: call.code is its 5 bytes) at replacement
    // instead of the function it calls; original is set to that function. The replacement must
    // have the called function's signature and calling convention. Nothing happens when original
    // is set already.
    static bool InstallCall(const Protocol::PatchedFunction& call, const void* replacement, std::uintptr_t& original,
                            std::string& errorMessage);

    template <typename Function>
    static bool InstallCall(const Protocol::PatchedFunction& call, Function replacement, Function& original,
                            std::string& errorMessage)
    {
        static_assert(sizeof(Function) == sizeof(std::uintptr_t));
        return InstallCall(call, reinterpret_cast<const void*>(replacement),
                           *reinterpret_cast<std::uintptr_t*>(&original), errorMessage);
    }

    // The same for a called function with register arguments: replacement and original are
    // __stdcall as RegisterConvention says.
    static bool InstallCall(const Protocol::PatchedFunction& call, const RegisterConvention& convention,
                            const void* replacement, std::uintptr_t& original, std::string& errorMessage);

    // A __stdcall function (see RegisterConvention) that calls the engine function at address;
    // 0 when there is no memory for it. Made once per call site (keep it).
    static std::uintptr_t MakeCaller(std::uintptr_t address, const RegisterConvention& convention);

    // Writes bytes over engine code (a jump made unconditional, a value of the image): code is
    // what must be there (address and bytes), bytes what it becomes (no longer than code).
    // Nothing happens when bytes are there already. RemoveAll puts the code back.
    static bool Replace(const Protocol::PatchedFunction& code, std::span<const std::byte> bytes,
                        std::string& errorMessage);
    // Puts back what Replace wrote there, for something switched on and off while the game runs.
    // Nothing happens when nothing was replaced.
    static bool Restore(const Protocol::PatchedFunction& code, std::string& errorMessage);

    // Puts every patched function back (EngineProtocol is shutting down).
    static void RemoveAll();

    // Reads code that may not exist (another game build's address): false instead of a crash.
    static bool ReadCode(std::uintptr_t address, std::span<std::byte> destination);
};
