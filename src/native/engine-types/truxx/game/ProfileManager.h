// truxx/game/ProfileManager.h
//
// The game's ProfileManager (its source file not named in hta.exe: placed by its family (?)).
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
    struct String;

#pragma pack(push, 1)
    struct ProfileManager
    {
        std::byte unknown0[0x44];
        const char* currentName;  // 0x44 profiles.current-name (ProfileManager): the profile in use (a string object, its char* first)

        ProfileManager() = delete;
        ProfileManager(const ProfileManager&) = delete;
        ProfileManager& operator=(const ProfileManager&) = delete;

        static ProfileManager* At(std::uintptr_t address) { return reinterpret_cast<ProfileManager*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // profiles.set-current-profile (ProfileManager), at the running build's address, eax the first 1, the rest on the stack: the named profile made the one in use; its result is the old one's save
        static std::int32_t SetCurrentProfile(const String* profileName, ProfileManager* manager) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(const String*, ProfileManager*)>(EngineTypes::Address::ProfileManager_SetCurrentProfile)(profileName, manager); }
        // profiles.find-profile (ProfileManager), at the running build's address, __stdcall: a Profile; null: none (any case)
        static void* FindProfile(ProfileManager* manager, const String* profileName) { return EngineTypes::FunctionAt<void*(__stdcall*)(ProfileManager*, const String*)>(EngineTypes::Address::ProfileManager_FindProfile)(manager, profileName); }
        // profiles.save-profile (ProfileManager), at the running build's address, __stdcall
        static std::int32_t SaveProfile(ProfileManager* manager, void* profile) { return EngineTypes::FunctionAt<std::int32_t(__stdcall*)(ProfileManager*, void*)>(EngineTypes::Address::ProfileManager_SaveProfile)(manager, profile); }
    };
#pragma pack(pop)

    static_assert(offsetof(ProfileManager, currentName) == 0x44);
}
