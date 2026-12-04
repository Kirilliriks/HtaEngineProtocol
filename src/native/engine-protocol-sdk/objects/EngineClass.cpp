// EngineClass.cpp

#include "objects/EngineClass.h"

#include "EngineProtocol.h"
#include "objects/EngineMemory.h"
#include "truxx/engine/core/ClassDescriptor.h"

#include <cstring>

namespace
{
    constexpr int MaximumClassDepth = 16;
    constexpr std::size_t MaximumClassNameLength = 64;

    // x86 "mov eax, imm32" followed by "ret"
    constexpr std::uint8_t MoveToEaxOpcode = 0xB8;
    constexpr std::uint8_t ReturnOpcode = 0xC3;

    // The value a "mov eax, value; ret" function returns; 0 for any other code (the root
    // class's parent function is "xor eax, eax; ret").
    std::uintptr_t ReadReturnedConstant(std::uintptr_t function)
    {
        if (function == 0 || EngineMemory::Read<std::uint8_t>(function) != MoveToEaxOpcode ||
            EngineMemory::Read<std::uint8_t>(function + 5) != ReturnOpcode)
        {
            return 0;
        }
        return EngineMemory::Read<std::uint32_t>(function + 1);
    }
}

bool EngineClassName::Matches(std::uintptr_t candidate) const
{
    const std::uintptr_t known = descriptor.load(std::memory_order_relaxed);
    if (known != 0)
    {
        return candidate == known;
    }
    if (EngineClass(candidate).GetName() != name)
    {
        return false;
    }
    descriptor.store(candidate, std::memory_order_relaxed);
    return true;
}

EngineClass EngineClass::OfObject(std::uintptr_t object)
{
    if (object == 0)
    {
        return EngineClass();
    }
    const auto functionTable = EngineMemory::Read<std::uintptr_t>(object);
    const auto getClass = EngineMemory::Read<std::uintptr_t>(functionTable + hta::ClassDescriptor::GetClassFunction);
    return EngineClass(ReadReturnedConstant(getClass));
}

std::string_view EngineClass::GetName() const
{
    if (descriptor == 0)
    {
        return {};
    }
    return EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(hta::ClassDescriptor::At(descriptor)->name),
                                  MaximumClassNameLength);
}

EngineClass EngineClass::GetParent() const
{
    if (descriptor == 0)
    {
        return EngineClass();
    }
    return EngineClass(
        ReadReturnedConstant(reinterpret_cast<std::uintptr_t>(hta::ClassDescriptor::At(descriptor)->parentFunction)));
}

bool EngineClass::IsKindOf(const EngineClassName& className) const
{
    EngineClass current = *this;
    for (int depth = 0; current.IsValid() && depth < MaximumClassDepth; ++depth)
    {
        if (className.Matches(current.descriptor))
        {
            return true;
        }
        current = current.GetParent();
    }
    return false;
}

std::string EngineClass::DescribeChain() const
{
    std::string chain;
    EngineClass current = *this;
    for (int depth = 0; current.IsValid() && depth < MaximumClassDepth; ++depth)
    {
        if (!chain.empty())
        {
            chain += " < ";
        }
        chain += current.GetName();
        current = current.GetParent();
    }
    return chain;
}
