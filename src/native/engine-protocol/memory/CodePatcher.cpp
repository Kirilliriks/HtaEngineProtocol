// CodePatcher.cpp

#include "memory/CodePatcher.h"

#include <windows.h>
#include <tlhelp32.h>

#include <Zydis/Zydis.h>

#include <algorithm>
#include <cstring>
#include <format>
#include <mutex>
#include <vector>

namespace
{
    constexpr std::byte JumpOpcode{0xE9};  // jmp rel32
    constexpr std::byte CallOpcode{0xE8};  // call rel32
    constexpr std::byte NopOpcode{0x90};
    constexpr std::size_t JumpSize = 5;

    struct InstalledPatch
    {
        std::uintptr_t address = 0;
        std::vector<std::byte> originalCode;
    };

    std::mutex patchesMutex;  // listeners (and so patches) may be added from any thread
    std::vector<InstalledPatch> installedPatches;

    // "jmp target" placed at address
    void WriteJump(std::byte* destination, std::uintptr_t address, std::uintptr_t target)
    {
        const std::int32_t displacement = static_cast<std::int32_t>(target - (address + JumpSize));
        destination[0] = JumpOpcode;
        std::memcpy(destination + 1, &displacement, sizeof(displacement));
    }

    // ---- register adapters (RegisterConvention) --------------------------------------------

    using Code = std::vector<std::uint8_t>;

    std::mutex executableMutex;  // AllocateExecutable's block (taken inside patchesMutex, never around it)

    // Executable memory of this size for a trampoline or an adapter; null when there is none. Windows hands out
    // address space in steps of 64 KB, so a VirtualAlloc for each few bytes of code would take 64 KB of the game's
    // 2 GB every time: the pieces are cut from blocks of that size. Never freed: another thread may be inside one.
    std::uint8_t* AllocateExecutable(std::size_t size)
    {
        constexpr std::size_t BlockSize = 0x10000;
        constexpr std::size_t Alignment = 16;
        static std::uint8_t* block = nullptr;
        static std::size_t used = BlockSize;  // (no block yet: the first piece makes one)
        const std::lock_guard lock(executableMutex);
        size = (size + Alignment - 1) / Alignment * Alignment;
        if (size > BlockSize)
        {
            return nullptr;
        }
        if (used + size > BlockSize)
        {
            auto* const made = static_cast<std::uint8_t*>(
                VirtualAlloc(nullptr, BlockSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
            if (made == nullptr)
            {
                return nullptr;
            }
            block = made;
            used = 0;
        }
        std::uint8_t* const memory = block + used;
        used += size;
        return memory;
    }

    // Executable memory with this code; null when there is none.
    std::uint8_t* AllocateCode(const Code& code)
    {
        std::uint8_t* const memory = AllocateExecutable(code.size());
        if (memory != nullptr)
        {
            std::memcpy(memory, code.data(), code.size());
            FlushInstructionCache(GetCurrentProcess(), memory, code.size());
        }
        return memory;
    }

    void AppendUnsigned32(Code& code, std::uint32_t value)
    {
        const auto* bytes = reinterpret_cast<const std::uint8_t*>(&value);
        code.insert(code.end(), bytes, bytes + sizeof(value));
    }

    // count times "push [esp+offset]": copies count stack values that start offset bytes up
    // (each push moves the next one to the same offset), the last one first
    void AppendCopyStack(Code& code, std::size_t offset, std::size_t count)
    {
        for (std::size_t index = 0; index < count; ++index)
        {
            code.insert(code.end(), {0xFF, 0x74, 0x24, static_cast<std::uint8_t>(offset)});
        }
    }

    void AppendReturn(Code& code, std::size_t argumentCount)  // ret 4 * argumentCount
    {
        const auto bytes = static_cast<std::uint16_t>(4 * argumentCount);
        code.insert(code.end(), {0xC2, static_cast<std::uint8_t>(bytes & 0xFF), static_cast<std::uint8_t>(bytes >> 8)});
    }

    std::uint8_t RegisterIndex(CodePatcher::Register value)  // its x86 encoding: eax 0, ecx 1, edx 2, ebx 3, esi 6, edi 7
    {
        return static_cast<std::uint8_t>(value);
    }

    // The adapters address the stack with 8-bit offsets (beside the arguments: the return address
    // and up to three saved registers).
    bool FitsAdapter(const CodePatcher::RegisterConvention& convention)
    {
        return 4 * (convention.registers.size() + convention.stackArguments) + 16 <= 0x7C;
    }

    // ebx, esi and edi belong to the caller in C++: a call adapter that loads them saves them first.
    std::vector<CodePatcher::Register> CalleeSavedLoads(const CodePatcher::RegisterConvention& convention)
    {
        std::vector<CodePatcher::Register> saved;
        for (const CodePatcher::Register value : convention.registers)
        {
            if ((value == CodePatcher::Register::Ebx || value == CodePatcher::Register::Esi ||
                 value == CodePatcher::Register::Edi) &&
                std::ranges::find(saved, value) == saved.end())
            {
                saved.push_back(value);
            }
        }
        return saved;
    }

    // The engine's call -> __stdcall replacement(registers..., stack arguments...).
    std::uint8_t* MakeEntryAdapter(const CodePatcher::RegisterConvention& convention, const void* replacement)
    {
        Code code;
        AppendCopyStack(code, 4 * convention.stackArguments, convention.stackArguments);
        for (auto value = convention.registers.rbegin(); value != convention.registers.rend(); ++value)
        {
            code.push_back(static_cast<std::uint8_t>(0x50 + RegisterIndex(*value)));  // push register
        }
        code.push_back(0xB8);  // mov eax, replacement
        AppendUnsigned32(code, static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(replacement)));
        code.insert(code.end(), {0xFF, 0xD0});  // call eax (it removes everything pushed)
        AppendReturn(code, convention.stackArguments);
        return AllocateCode(code);
    }

    // __stdcall(registers..., stack arguments...) -> the function whose address is in the
    // adapter's first 4 bytes (target: where to write it); the code starts behind them.
    std::uint8_t* MakeCallAdapter(const CodePatcher::RegisterConvention& convention, std::uintptr_t*& target)
    {
        Code code(sizeof(std::uint32_t), 0);  // the target, written by the caller of this
        const std::size_t registerCount = convention.registers.size();
        const std::size_t stackArguments = convention.stackArguments;
        const std::vector<CodePatcher::Register> savedRegisters = CalleeSavedLoads(convention);
        const std::size_t saved = 4 * savedRegisters.size();
        for (const CodePatcher::Register value : savedRegisters)
        {
            code.push_back(static_cast<std::uint8_t>(0x50 + RegisterIndex(value)));  // push register
        }
        AppendCopyStack(code, saved + 4 * (registerCount + stackArguments), stackArguments);
        for (std::size_t index = 0; index < registerCount; ++index)
        {
            // mov register, [esp + the copies + the saved registers + the return address + its argument]
            const auto offset = static_cast<std::uint8_t>(4 * stackArguments + saved + 4 + 4 * index);
            const auto modRm = static_cast<std::uint8_t>(0x44 + 8 * RegisterIndex(convention.registers[index]));
            code.insert(code.end(), {0x8B, modRm, 0x24, offset});
        }
        const std::size_t callAt = code.size();
        code.insert(code.end(), {0xFF, 0x15});  // call [target]
        AppendUnsigned32(code, 0);
        for (auto value = savedRegisters.rbegin(); value != savedRegisters.rend(); ++value)
        {
            code.push_back(static_cast<std::uint8_t>(0x58 + RegisterIndex(*value)));  // pop register
        }
        AppendReturn(code, registerCount + stackArguments);
        std::uint8_t* const memory = AllocateCode(code);
        if (memory == nullptr)
        {
            return nullptr;
        }
        target = reinterpret_cast<std::uintptr_t*>(memory);
        const auto targetAddress = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(memory));
        std::memcpy(memory + callAt + 2, &targetAddress, sizeof(targetAddress));
        return memory + sizeof(std::uint32_t);
    }

    // The game's other threads, opened to be suspended.
    std::vector<HANDLE> OpenOtherThreads()
    {
        std::vector<HANDLE> threads;
        const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
        {
            return threads;
        }
        THREADENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        for (BOOL found = Thread32First(snapshot, &entry); found; found = Thread32Next(snapshot, &entry))
        {
            if (entry.th32OwnerProcessID != GetCurrentProcessId() || entry.th32ThreadID == GetCurrentThreadId())
            {
                continue;
            }
            if (const HANDLE thread =
                    OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_SET_CONTEXT, FALSE, entry.th32ThreadID))
            {
                threads.push_back(thread);
            }
        }
        CloseHandle(snapshot);
        return threads;
    }

    // Writes code over the engine's while the game's other threads are suspended, so none of them runs an
    // instruction half written. movedTo (Install's trampoline): a thread suspended inside the instructions the
    // code replaces goes on at their copy there. Between the suspension and the resumption nothing allocates or
    // logs: a suspended thread may hold the heap's lock. GetLastError tells why it failed.
    bool WriteCode(std::uintptr_t address, std::span<const std::byte> code, std::uintptr_t movedTo = 0)
    {
        std::vector<HANDLE> threads = OpenOtherThreads();
        for (HANDLE& thread : threads)
        {
            if (SuspendThread(thread) == static_cast<DWORD>(-1))
            {
                CloseHandle(thread);
                thread = nullptr;
            }
        }
        for (const HANDLE thread : threads)
        {
            CONTEXT context{};
            context.ContextFlags = CONTEXT_CONTROL;
            // (SuspendThread only asks; GetThreadContext returns once the thread has stopped)
            if (thread != nullptr && GetThreadContext(thread, &context) && movedTo != 0 && context.Eip > address &&
                context.Eip < address + code.size())
            {
                context.Eip = static_cast<DWORD>(movedTo + (context.Eip - address));
                SetThreadContext(thread, &context);
            }
        }
        DWORD oldProtection = 0;
        const bool writable =
            VirtualProtect(reinterpret_cast<void*>(address), code.size(), PAGE_EXECUTE_READWRITE, &oldProtection) != 0;
        const DWORD error = GetLastError();
        if (writable)
        {
            std::memcpy(reinterpret_cast<void*>(address), code.data(), code.size());
            DWORD unused = 0;
            VirtualProtect(reinterpret_cast<void*>(address), code.size(), oldProtection, &unused);
            FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(address), code.size());
        }
        for (const HANDLE thread : threads)
        {
            if (thread != nullptr)
            {
                ResumeThread(thread);
                CloseHandle(thread);
            }
        }
        SetLastError(error);
        return writable;
    }

    // What is wrong with the instructions a patch moves into its trampoline (empty: nothing): they must be whole,
    // and none may be relative to its own address - a relative jump or call would go elsewhere from there.
    std::string CheckMovedCode(std::span<const std::byte> code)
    {
        ZydisDecoder decoder{};
        ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LEGACY_32, ZYDIS_STACK_WIDTH_32);
        for (std::size_t offset = 0; offset < code.size();)
        {
            ZydisDecodedInstruction instruction{};
            if (!ZYAN_SUCCESS(ZydisDecoderDecodeInstruction(&decoder, nullptr, code.data() + offset, code.size() - offset,
                                                            &instruction)))
            {
                return std::format("no whole instruction at +{:#x}", offset);
            }
            if ((instruction.attributes & ZYDIS_ATTRIB_IS_RELATIVE) != 0)
            {
                return std::format("a relative jump or call at +{:#x}", offset);
            }
            offset += instruction.length;
        }
        return {};
    }

    // Install and InstallCall with patchesMutex held. original set already: patched already, nothing to do.
    bool InstallLocked(const Protocol::PatchedFunction& function, const void* replacement, std::uintptr_t& original,
                       std::string& errorMessage)
    {
        if (original != 0)
        {
            return true;
        }
        const std::size_t movedSize = function.code.size();
        if (movedSize < JumpSize)
        {
            errorMessage = std::format("{:#010x}: fewer than {} bytes to move", function.address, JumpSize);
            return false;
        }
        if (const std::string problem = CheckMovedCode(function.code); !problem.empty())
        {
            errorMessage = std::format("{:#010x}: the engine data's code cannot be moved: {}", function.address, problem);
            return false;
        }
        std::vector<std::byte> current(movedSize);
        if (!CodePatcher::ReadCode(function.address, current) || current != function.code)
        {
            errorMessage = std::format("{:#010x}: the code there differs from the engine data (already patched?)",
                                       function.address);
            return false;
        }

        // trampoline: the moved instructions, then a jump back behind them
        auto* trampoline = reinterpret_cast<std::byte*>(AllocateExecutable(movedSize + JumpSize));
        if (trampoline == nullptr)
        {
            errorMessage = std::format("{:#010x}: no memory for the trampoline ({})", function.address, GetLastError());
            return false;
        }
        std::ranges::copy(function.code, trampoline);
        const auto trampolineAddress = reinterpret_cast<std::uintptr_t>(trampoline);
        WriteJump(trampoline + movedSize, trampolineAddress + movedSize, function.address + movedSize);
        FlushInstructionCache(GetCurrentProcess(), trampoline, movedSize + JumpSize);

        // the function itself: a jump to the replacement, the rest of the moved bytes as nops
        original = trampolineAddress;
        std::vector<std::byte> patch(movedSize, NopOpcode);
        WriteJump(patch.data(), function.address, reinterpret_cast<std::uintptr_t>(replacement));
        if (!WriteCode(function.address, patch, trampolineAddress))
        {
            original = 0;  // (the trampoline's few bytes of its block stay unused)
            errorMessage = std::format("{:#010x}: cannot write the patch ({})", function.address, GetLastError());
            return false;
        }

        installedPatches.push_back({function.address, function.code});
        return true;
    }

    bool InstallCallLocked(const Protocol::PatchedFunction& call, const void* replacement, std::uintptr_t& original,
                           std::string& errorMessage)
    {
        if (original != 0)
        {
            return true;
        }
        if (call.code.size() != JumpSize || call.code[0] != CallOpcode)
        {
            errorMessage = std::format("{:#010x}: the engine data has no call rel32 there", call.address);
            return false;
        }
        std::vector<std::byte> current(JumpSize);
        if (!CodePatcher::ReadCode(call.address, current) || current != call.code)
        {
            errorMessage = std::format("{:#010x}: the code there differs from the engine data (already patched?)",
                                       call.address);
            return false;
        }
        std::int32_t displacement = 0;
        std::memcpy(&displacement, current.data() + 1, sizeof(displacement));
        original = call.address + JumpSize + static_cast<std::uintptr_t>(displacement);

        std::vector<std::byte> patch(JumpSize);
        WriteJump(patch.data(), call.address, reinterpret_cast<std::uintptr_t>(replacement));
        patch[0] = CallOpcode;
        if (!WriteCode(call.address, patch))
        {
            original = 0;
            errorMessage = std::format("{:#010x}: cannot write the patch ({})", call.address, GetLastError());
            return false;
        }
        installedPatches.push_back({call.address, call.code});
        return true;
    }
}

bool CodePatcher::ReadCode(std::uintptr_t address, std::span<std::byte> destination)
{
    SIZE_T bytesRead = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), destination.data(),
                             destination.size(), &bytesRead) != 0 &&
           bytesRead == destination.size();
}

bool CodePatcher::Install(const Protocol::PatchedFunction& function, const void* replacement,
                          std::uintptr_t& original, std::string& errorMessage)
{
    const std::lock_guard lock(patchesMutex);
    return InstallLocked(function, replacement, original, errorMessage);
}

// The lock is held from the check of original to the patch: a concurrent install of the same
// function waits and then finds original set, and a failure clears only the original this call set.
bool CodePatcher::Install(const Protocol::PatchedFunction& function, const RegisterConvention& convention,
                          const void* replacement, std::uintptr_t& original, std::string& errorMessage)
{
    const std::lock_guard lock(patchesMutex);
    if (original != 0)
    {
        return true;
    }
    if (!FitsAdapter(convention))
    {
        errorMessage = std::format("{:#010x}: too many arguments for a register adapter", function.address);
        return false;
    }
    // The call adapter reads the trampoline from its first 4 bytes at every call: Install writes
    // it there before the patch, so the replacement can call the original at once.
    std::uintptr_t* trampoline = nullptr;
    std::uint8_t* const entry = MakeEntryAdapter(convention, replacement);
    std::uint8_t* const caller = MakeCallAdapter(convention, trampoline);
    if (entry == nullptr || caller == nullptr)
    {
        errorMessage = std::format("{:#010x}: no memory for the register adapters ({})", function.address, GetLastError());
        return false;
    }
    original = reinterpret_cast<std::uintptr_t>(caller);  // before the patch, like the trampoline
    if (!InstallLocked(function, entry, *trampoline, errorMessage))
    {
        original = 0;
        return false;
    }
    return true;
}

bool CodePatcher::InstallCall(const Protocol::PatchedFunction& call, const void* replacement,
                              std::uintptr_t& original, std::string& errorMessage)
{
    const std::lock_guard lock(patchesMutex);
    return InstallCallLocked(call, replacement, original, errorMessage);
}

// Under the lock as the register Install is.
bool CodePatcher::InstallCall(const Protocol::PatchedFunction& call, const RegisterConvention& convention,
                              const void* replacement, std::uintptr_t& original, std::string& errorMessage)
{
    const std::lock_guard lock(patchesMutex);
    if (original != 0)
    {
        return true;
    }
    if (!FitsAdapter(convention))
    {
        errorMessage = std::format("{:#010x}: too many arguments for a register adapter", call.address);
        return false;
    }
    if (call.code.size() != JumpSize || call.code[0] != CallOpcode)
    {
        errorMessage = std::format("{:#010x}: the engine data has no call rel32 there", call.address);
        return false;
    }
    std::uintptr_t* target = nullptr;
    std::uint8_t* const entry = MakeEntryAdapter(convention, replacement);
    std::uint8_t* const caller = MakeCallAdapter(convention, target);
    if (entry == nullptr || caller == nullptr)
    {
        errorMessage = std::format("{:#010x}: no memory for the register adapters ({})", call.address, GetLastError());
        return false;
    }
    // the call adapter's target is the called function, known before the patch goes in
    std::int32_t displacement = 0;
    std::memcpy(&displacement, call.code.data() + 1, sizeof(displacement));
    *target = call.address + JumpSize + static_cast<std::uintptr_t>(displacement);
    original = reinterpret_cast<std::uintptr_t>(caller);
    std::uintptr_t called = 0;
    if (!InstallCallLocked(call, entry, called, errorMessage))
    {
        original = 0;
        return false;
    }
    return true;
}

std::uintptr_t CodePatcher::MakeCaller(std::uintptr_t address, const RegisterConvention& convention)
{
    std::uintptr_t* target = nullptr;
    std::uint8_t* const caller = FitsAdapter(convention) ? MakeCallAdapter(convention, target) : nullptr;
    if (caller == nullptr)
    {
        return 0;
    }
    *target = address;
    return reinterpret_cast<std::uintptr_t>(caller);
}

bool CodePatcher::Replace(const Protocol::PatchedFunction& code, std::span<const std::byte> bytes,
                          std::string& errorMessage)
{
    const std::lock_guard lock(patchesMutex);
    if (bytes.empty() || bytes.size() > code.code.size())
    {
        errorMessage = std::format("{:#010x}: {} bytes to write over {}", code.address, bytes.size(), code.code.size());
        return false;
    }
    std::vector<std::byte> current(bytes.size());
    if (!ReadCode(code.address, current))
    {
        errorMessage = std::format("{:#010x}: cannot read the code there", code.address);
        return false;
    }
    if (std::ranges::equal(current, bytes))
    {
        return true;
    }
    const std::vector<std::byte> original(code.code.begin(), code.code.begin() + bytes.size());
    if (current != original)
    {
        errorMessage = std::format("{:#010x}: the code there differs from the engine data (already patched?)",
                                   code.address);
        return false;
    }
    if (!WriteCode(code.address, bytes))
    {
        errorMessage = std::format("{:#010x}: cannot write there ({})", code.address, GetLastError());
        return false;
    }
    installedPatches.push_back({code.address, original});
    return true;
}

bool CodePatcher::Restore(const Protocol::PatchedFunction& code, std::string& errorMessage)
{
    const std::lock_guard lock(patchesMutex);
    const auto patch = std::ranges::find(installedPatches, code.address, &InstalledPatch::address);
    if (patch == installedPatches.end())
    {
        return true;
    }
    if (!WriteCode(patch->address, patch->originalCode))
    {
        errorMessage = std::format("{:#010x}: cannot write there ({})", code.address, GetLastError());
        return false;
    }
    installedPatches.erase(patch);
    return true;
}

void CodePatcher::RemoveAll()
{
    // The trampolines stay allocated: another thread may still be inside one.
    const std::lock_guard lock(patchesMutex);
    for (const InstalledPatch& patch : installedPatches)
    {
        WriteCode(patch.address, patch.originalCode);
    }
    installedPatches.clear();
}
