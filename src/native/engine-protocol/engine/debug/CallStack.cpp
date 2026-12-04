// CallStack.cpp - test aid, ENGINE_PROTOCOL_DEBUG builds only.

#include "engine/debug/CallStack.h"

#ifdef ENGINE_PROTOCOL_DEBUG

#include <windows.h>

#include <intrin.h>

#include <algorithm>
#include <array>
#include <format>
#include <string_view>

namespace Engine
{
    namespace
    {
        constexpr std::size_t OwnStackBytes = 16 * 1024;  // the top of the own stack that is searched

        // Inside a module's code (executable memory of a loaded image).
        bool IsModuleCode(std::uintptr_t address)
        {
            MEMORY_BASIC_INFORMATION memory;
            if (VirtualQuery(reinterpret_cast<const void*>(address), &memory, sizeof(memory)) != sizeof(memory))
            {
                return false;
            }
            constexpr DWORD Executable = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
            return memory.State == MEM_COMMIT && memory.Type == MEM_IMAGE && (memory.Protect & Executable) != 0;
        }

        // The value is where a call returns to: a call instruction ends right before it (call rel32,
        // call [address], call [register + offset], call register).
        bool IsReturnAddress(std::uintptr_t address)
        {
            if (address < 8 || !IsModuleCode(address) || !IsModuleCode(address - 7))
            {
                return false;
            }
            std::array<std::uint8_t, 7> code{};
            SIZE_T read = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address - code.size()), code.data(),
                                   code.size(), &read) ||
                read != code.size())
            {
                return false;
            }
            // code[6] is the byte right before the return address
            const auto isIndirectCall = [](std::uint8_t opcode, std::uint8_t modRm) {
                return opcode == 0xFF && (modRm & 0x38) == 0x10;
            };
            return code[2] == 0xE8 ||                       // call rel32
                   isIndirectCall(code[1], code[2]) ||      // call [disp32], call [reg + disp32]
                   isIndirectCall(code[0], code[1]) ||      // call [reg + index + disp32]
                   isIndirectCall(code[4], code[5]) ||      // call [reg + disp8]
                   isIndirectCall(code[3], code[4]) ||      // call [reg + index + disp8]
                   isIndirectCall(code[5], code[6]);        // call reg, call [reg]
        }
    }

    std::string CallStack::DescribeAddress(std::uintptr_t address)
    {
        HMODULE module = nullptr;
        char path[MAX_PATH] = {};
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCSTR>(address), &module) ||
            GetModuleFileNameA(module, path, MAX_PATH) == 0)
        {
            return std::format("{:#010x}", address);
        }
        std::string_view name = path;
        if (const std::size_t slash = name.find_last_of("\\/"); slash != std::string_view::npos)
        {
            name.remove_prefix(slash + 1);
        }
        return std::format("{}+{:#x}", name, address - reinterpret_cast<std::uintptr_t>(module));
    }

    std::string CallStack::DescribeCallers(std::span<const std::uint32_t> stackWords, std::size_t maximumCallers)
    {
        std::string callers;
        std::size_t callerCount = 0;
        for (std::size_t index = 0; index < stackWords.size() && callerCount < maximumCallers; ++index)
        {
            if (IsReturnAddress(stackWords[index]))
            {
                callers += " < " + DescribeAddress(stackWords[index]);
                ++callerCount;
            }
        }
        return callers;
    }

    std::string CallStack::DescribeOwnCallers(std::size_t maximumCallers)
    {
        ULONG_PTR low = 0;
        ULONG_PTR high = 0;
        GetCurrentThreadStackLimits(&low, &high);
        // from this function's return address up to the stack's end
        const auto top = reinterpret_cast<std::uintptr_t>(_AddressOfReturnAddress());
        if (top < low || top >= high)
        {
            return {};
        }
        const std::size_t bytes = std::min<std::size_t>(high - top, OwnStackBytes);
        return DescribeCallers({reinterpret_cast<const std::uint32_t*>(top), bytes / sizeof(std::uint32_t)},
                               maximumCallers);
    }
}

#endif
