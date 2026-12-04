// truxx/game/CMiracle3d.h
//
// The game's CMiracle3d (its source file not named in hta.exe: placed by its family (?)).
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
    struct AnimatedModelsServer;
    struct Cinematic;
    struct GameImpulse;
    struct ProfileManager;
    struct String;
    struct TruxxUiManager;

#pragma pack(push, 1)
    struct CMiracle3d
    {
        std::byte unknown0[0xC];
        std::byte rootWindow;  // 0xC ui.root-window (CMiracle3d): its root window lies here, inside it: the parent of every shown top window (take its address)
        std::byte unknownD[0x2F3];
        void* soundSystem;  // 0x300 sound.system-offset (CMiracle3d): the sound system (its function table +0x2C: whether a sound plays)
        void* input;  // 0x304 game.application-input (CMiracle3d): the input plugin's object ([input])
        std::byte unknown308[0x44];
        const char* version;  // 0x34C game.application-version (CMiracle3d): the build's text (GetVersion)
        std::byte unknown350[0x57E84];
        std::int32_t cursor[2];  // 0x581D4 game.application-cursor (CMiracle3d): the game's cursor, screen pixels
        std::byte unknown581DC[0x32D10];
        AnimatedModelsServer* animatedModels;  // 0x8AEEC model-window.animated-models (CMiracle3d): the animated models' server
        std::byte unknown8AEF0[0x333];
        std::uint8_t renderEnabled;  // 0x8B223 game.application-render-enabled (CMiracle3d): the frames are rendered
        std::byte unknown8B224[0x1C];
        GameImpulse* gameImpulse;  // 0x8B240 game-impulse.application-offset (CMiracle3d): the impulse manager: the keys' bindings and states
        std::byte unknown8B244[0x20];
        Cinematic* cinematic;  // 0x8B264 game.cinematic (CMiracle3d): the cinematic camera
        std::byte cameraView;  // 0x8B268 game.camera-view (CMiracle3d): the camera's view, an object from here (camera-view-look-at runs on it)
        std::byte unknown8B269[0x3];
        float cameraPosition[3];  // 0x8B26C game.camera-position (CMiracle3d): the player's camera
        float cameraYaw;  // 0x8B278 game.camera-yaw (CMiracle3d): radians, -pi..pi
        float cameraPitch;  // 0x8B27C game.camera-pitch (CMiracle3d): radians
        std::byte unknown8B280[0x10];
        std::int32_t cameraMode;  // 0x8B290 game.camera-mode (CMiracle3d): 2 driving
        std::byte unknown8B294[0x3C];
        float cameraLookAt[3];  // 0x8B2D0 game.camera-look-at (CMiracle3d)
        std::byte unknown8B2DC[0x32];
        std::uint8_t paused;  // 0x8B30E game.application-paused (CMiracle3d): paused by the pause hook's function
        std::byte unknown8B30F[0x1DD];
        TruxxUiManager* uiManager;  // 0x8B4EC ui.manager-offset (CMiracle3d): null before the game made it
        std::byte unknown8B4F0[0x3C];
        ProfileManager* profileManager;  // 0x8B52C profiles.manager-offset (CMiracle3d): the player profiles' manager
        std::int32_t gameMode;  // 0x8B530 game.application-game-mode (CMiracle3d)
        std::uint8_t menuBackdropSaved;  // 0x8B534 game.application-menu-backdrop-saved (CMiracle3d): that picture was saved
        std::uint8_t menuBackdrop;  // 0x8B535 game.application-menu-backdrop (CMiracle3d): the frame shows a saved picture of the world

        CMiracle3d() = delete;
        CMiracle3d(const CMiracle3d&) = delete;
        CMiracle3d& operator=(const CMiracle3d&) = delete;

        static CMiracle3d* At(std::uintptr_t address) { return reinterpret_cast<CMiracle3d*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x68, target-info.is-in-game-function (CMiracle3d): the game mode is GS_GAME
        bool IsInGame() { return EngineTypes::Virtual<bool(__thiscall*)(CMiracle3d*)>(this, 0x68)(this); }
        // function table +0x6C, target-info.pick-function (CMiracle3d): the ray from the camera: the hit point and the physics node hit (null: nothing)
        bool Pick(float* point, std::uintptr_t* node) { return EngineTypes::Virtual<bool(__thiscall*)(CMiracle3d*, float*, std::uintptr_t*)>(this, 0x6C)(this, point, node); }

        // game.post-message (CMiracle3d), at the running build's address: PostMessage: handled at a later frame; text an engine string, data 7 int32 the message copies
        void Post(std::uint32_t message, std::int32_t first, std::int32_t second, std::int32_t third, std::int32_t fourth, const void* text, const void* data) { EngineTypes::FunctionAt<void(__thiscall*)(CMiracle3d*, std::uint32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, const void*, const void*)>(EngineTypes::Address::CMiracle3d_Post)(this, message, first, second, third, fourth, text, data); }
        // game.send-message (CMiracle3d), at the running build's address: SendMessage: Post's arguments, handled at once
        std::int32_t Send(std::uint32_t message, std::int32_t first, std::int32_t second, std::int32_t third, std::int32_t fourth, const void* text, const void* data) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(CMiracle3d*, std::uint32_t, std::int32_t, std::int32_t, std::int32_t, std::int32_t, const void*, const void*)>(EngineTypes::Address::CMiracle3d_Send)(this, message, first, second, third, fourth, text, data); }
        // game.load-map (CMiracle3d), at the running build's address, ecx, eax the first 2, the rest on the stack: a level loaded by its name
        static std::uint8_t LoadMap(CMiracle3d* application, const String* mapName, std::int32_t first, std::int32_t second, std::int32_t third) { return EngineTypes::FunctionAt<std::uint8_t(__stdcall*)(CMiracle3d*, const String*, std::int32_t, std::int32_t, std::int32_t)>(EngineTypes::Address::CMiracle3d_LoadMap)(application, mapName, first, second, third); }
        // ui.application-variable, the global at the running build's address: the application object (null before the game made it)
        static CMiracle3d*& Instance() { return EngineTypes::GlobalAt<CMiracle3d*>(EngineTypes::Address::CMiracle3d_Instance); }
    };
#pragma pack(pop)

    static_assert(offsetof(CMiracle3d, rootWindow) == 0xC);
    static_assert(offsetof(CMiracle3d, soundSystem) == 0x300);
    static_assert(offsetof(CMiracle3d, input) == 0x304);
    static_assert(offsetof(CMiracle3d, version) == 0x34C);
    static_assert(offsetof(CMiracle3d, cursor) == 0x581D4);
    static_assert(offsetof(CMiracle3d, animatedModels) == 0x8AEEC);
    static_assert(offsetof(CMiracle3d, renderEnabled) == 0x8B223);
    static_assert(offsetof(CMiracle3d, gameImpulse) == 0x8B240);
    static_assert(offsetof(CMiracle3d, cinematic) == 0x8B264);
    static_assert(offsetof(CMiracle3d, cameraView) == 0x8B268);
    static_assert(offsetof(CMiracle3d, cameraPosition) == 0x8B26C);
    static_assert(offsetof(CMiracle3d, cameraYaw) == 0x8B278);
    static_assert(offsetof(CMiracle3d, cameraPitch) == 0x8B27C);
    static_assert(offsetof(CMiracle3d, cameraMode) == 0x8B290);
    static_assert(offsetof(CMiracle3d, cameraLookAt) == 0x8B2D0);
    static_assert(offsetof(CMiracle3d, paused) == 0x8B30E);
    static_assert(offsetof(CMiracle3d, uiManager) == 0x8B4EC);
    static_assert(offsetof(CMiracle3d, profileManager) == 0x8B52C);
    static_assert(offsetof(CMiracle3d, gameMode) == 0x8B530);
    static_assert(offsetof(CMiracle3d, menuBackdropSaved) == 0x8B534);
    static_assert(offsetof(CMiracle3d, menuBackdrop) == 0x8B535);
}
