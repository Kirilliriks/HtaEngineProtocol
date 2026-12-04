// CallStack.h - test aid, ENGINE_PROTOCOL_DEBUG builds only.
//
// Who called: the return addresses found on a stack (values just after a call instruction in a
// module's code), innermost first, as "module+0xoffset". Found by scanning the stack, not by
// unwinding it: hta.exe keeps no frame pointers, so a value left over from an earlier call may show
// up as well.

#pragma once

#ifdef ENGINE_PROTOCOL_DEBUG

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace Engine
{
    class CallStack
    {
    public:
        CallStack() = delete;

        // "module+0xoffset" (the module's file name), or the bare address.
        static std::string DescribeAddress(std::uintptr_t address);
        // The return addresses among the stack's words, innermost first, at most maximumCallers:
        // " < module+0x... < module+0x...".
        static std::string DescribeCallers(std::span<const std::uint32_t> stackWords, std::size_t maximumCallers);
        // The same for the calling thread's own stack, from its caller up.
        static std::string DescribeOwnCallers(std::size_t maximumCallers);
    };
}

#endif
