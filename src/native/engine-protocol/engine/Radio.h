// Radio.h
//
// The radio: the spoken phrases of the vehicles and of the player's character
// (data\sounds\radio\radiosounds.xml), played on the game's events through the radio's messages.
// The first sight of one vehicle by another (its first-see) makes the player's character speak
// when the observer is on the player's side - any vehicle there, not only the player's - and the
// seen one is hostile to it.
//
// Patched for the event: first-see raises RadioFirstSeeEvent before its phrases (a listener may
// block them).

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class Radio
    {
    public:
        Radio() = delete;

        static bool Install(std::string& errorMessage);  // RadioFirstSeeEvent

    private:
        // void __thiscall FirstSee(const Message* message), ret 0x4
        using FirstSeeFunction = void(__fastcall*)(std::uintptr_t radio, std::uintptr_t unused, std::uintptr_t message);
        // int __thiscall (Message)::GetSender()

        static void __fastcall FirstSeeHook(std::uintptr_t radio, std::uintptr_t unused, std::uintptr_t message);

        static inline FirstSeeFunction originalFirstSee = nullptr;
    };
}
