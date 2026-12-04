// ScopedValue.h
//
// An engine int32 written for a while: the value is written when the object is made and the old
// one is put back when it goes. EngineProtocol uses it to run a routine bound to the game's state
// for another case, e.g. the UI's current town for a town that has no window open.
//
//     const ScopedValue currentTown(reinterpret_cast<std::uintptr_t>(&hta::TruxxUiManager::At(manager)->currentTown), townId);
//     RunTheTownWindowsRoutine();

#pragma once

#include "objects/EngineMemory.h"

#include <cstdint>

class ScopedValue
{
public:
    ScopedValue(std::uintptr_t address, std::int32_t value)
        : address(address), old(EngineMemory::Read<std::int32_t>(address))
    {
        EngineMemory::Write(address, value);
    }
    ~ScopedValue() { EngineMemory::Write(address, old); }
    ScopedValue(const ScopedValue&) = delete;
    ScopedValue& operator=(const ScopedValue&) = delete;

private:
    std::uintptr_t address;
    std::int32_t old;
};
