// GameMemory.cpp

#include "engine/GameMemory.h"

#include "core/ConsoleVariable.h"
#include "core/MemoryManager.h"
#include "objects/EngineMemory.h"
#include "stringm3d.h"

namespace Engine
{

    void GameMemory::Free(const void* memory)
    {
        hta::MemoryManager* const manager = hta::MemoryManager::Instance();
        if (memory == nullptr || manager == nullptr)
        {
            return;
        }
        // not a method: the memory goes in ecx, as the game calls it (edx 0, one 0 pushed)
        using FreeFunction = void(__fastcall*)(const void* memory, std::uintptr_t unused, std::int32_t zero);
        EngineTypes::Virtual<FreeFunction>(manager, hta::MemoryManager::FreeFunction)(memory, 0, 0);
    }

    void GameMemory::FreeString(const void* engineString)
    {
        const hta::String& string = *static_cast<const hta::String*>(engineString);
        if (string.text != reinterpret_cast<const char*>(string.inlineText))
        {
            Free(string.text);
        }
    }

    std::optional<float> GameMemory::ReadConsoleVariable(std::uint32_t entry)
    {
        hta::MemoryManager* const manager = hta::MemoryManager::Instance();
        std::byte* const variables = manager != nullptr ? manager->GetConsoleVariables() : nullptr;
        if (variables == nullptr)
        {
            return std::nullopt;
        }
        const hta::ConsoleVariable& variable = *reinterpret_cast<const hta::ConsoleVariable*>(variables + entry);
        const auto value = reinterpret_cast<std::uintptr_t>(variable.value);
        switch (variable.type)
        {
        case hta::ConsoleVariable::FloatType:
            return EngineMemory::Read<float>(value);
        case hta::ConsoleVariable::FlagType:  // the value is a byte
            return static_cast<float>(EngineMemory::Read<std::uint8_t>(value));
        default:
            return static_cast<float>(EngineMemory::Read<std::int32_t>(value));
        }
    }
}
