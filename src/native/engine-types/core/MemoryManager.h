// core/MemoryManager.h
//
// The game's MemoryManager (its source file not named in hta.exe: placed by its family (?)).
// Its own known fields at their offsets, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
    struct Timer;
    struct XmlFile;

#pragma pack(push, 1)
    struct MemoryManager
    {

        MemoryManager() = delete;
        MemoryManager(const MemoryManager&) = delete;
        MemoryManager& operator=(const MemoryManager&) = delete;

        static MemoryManager* At(std::uintptr_t address) { return reinterpret_cast<MemoryManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t FreeFunction = 0x20;  // memory.free-function (MemoryManager): function table offset: void __fastcall Free(void* memory, int, int) - not a method, ecx is the memory

        // function table +0x50, memory.timer-function (MemoryManager): the game timer
        Timer* GetTimer() { return EngineTypes::Virtual<Timer*(__thiscall*)(MemoryManager*)>(this, 0x50)(this); }
        // function table +0x5C, memory.console-variables-function (MemoryManager): the console variables' table
        std::byte* GetConsoleVariables() { return EngineTypes::Virtual<std::byte*(__thiscall*)(MemoryManager*)>(this, 0x5C)(this); }
        // function table +0x18, ui.core-create-object-function (MemoryManager): a new object of the class (reference count 0); null: no such class
        void* CreateObject(const char* className) { return EngineTypes::Virtual<void*(__thiscall*)(MemoryManager*, const char*)>(this, 0x18)(this, className); }
        // function table +0x4C, ui.core-create-xml-file-function (MemoryManager): a new, empty XmlFile
        XmlFile* CreateXmlFile() { return EngineTypes::Virtual<XmlFile*(__thiscall*)(MemoryManager*)>(this, 0x4C)(this); }

        // memory.manager-variable, the global at the running build's address
        static MemoryManager*& Instance() { return EngineTypes::GlobalAt<MemoryManager*>(EngineTypes::Address::MemoryManager_Instance); }
    };
#pragma pack(pop)

}
