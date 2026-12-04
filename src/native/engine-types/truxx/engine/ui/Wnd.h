// truxx/engine/ui/Wnd.h
//
// The game's Wnd (its source file not named in hta.exe: placed by its family (?)).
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
    struct XmlFile;
    struct XmlNode;

#pragma pack(push, 1)
    struct Wnd
    {
        std::byte unknown0[0x4];
        std::int32_t referenceCount;  // 0x4 window.reference-count (Wnd): its counted references
        const char* name;  // 0x8 objects.object-name-offset (Wnd): its layout's name (where an Obj keeps its name)
        std::byte unknownC[0xC];
        Wnd* parent;  // 0x18 window.parent (Wnd)
        Wnd* firstChild;  // 0x1C window.first-child (Wnd)
        std::byte unknown20[0x4];
        Wnd* nextSibling;  // 0x24 window.next-sibling (Wnd)
        std::byte unknown28[0x54];
        const char* caption;  // 0x7C window.caption (Wnd): the text shown (a string object, its char* first)
        std::byte unknown80[0xC];
        float origin[4];  // 0x8C window.origin (Wnd): x, y (where it is drawn, relative to its parent), width, height
        std::byte unknown9C[0x14];
        std::uint32_t textColor;  // 0xB0 window.text-color (Wnd): ARGB
        std::byte unknownB4[0x20];
        std::int32_t commandId;  // 0xD4 window.command-id (Wnd): its layout's id (what its OnCommand gets)
        const char* backImage;  // 0xD8 window.back-image (Wnd): its picture's file name (a string object, its char* first)
        std::byte unknownDC[0x20];
        std::uint8_t buttonState;  // 0xFC window.button-pressed (Wnd): a ButtonWnd's draw and mouse handler: bit 0 drawn pressed (a Wnd member: ButtonWnd's own lie behind Wnd's)
        std::byte unknownFD[0xB];
        std::int32_t wrap;  // 0x108 window.wrap (Wnd): its layout's wrap (0: its caption one line)
        std::byte unknown10C[0x4];
        std::int32_t font;  // 0x110 window.font (Wnd): its layout's font
        std::uint32_t flags;  // 0x114 window.flags (Wnd): bit 0: shown
        std::byte unknown118[0xC];
        std::int32_t windowId;  // 0x124 window.window-id (Wnd): the UI manager's id of the window
        std::byte unknown128[0x4];
        std::byte showAnimation[76];  // 0x12C window.show-animation (Wnd): an animation record
        std::byte hideAnimation[76];  // 0x178 window.hide-animation (Wnd)
        std::byte runningAnimation[76];  // 0x1C4 window.running-animation (Wnd)
        std::byte unknown210[0x4];
        float baseOrigin[2];  // 0x214 window.base-origin (Wnd): x, y: its layout's position

        Wnd() = delete;
        Wnd(const Wnd&) = delete;
        Wnd& operator=(const Wnd&) = delete;

        static Wnd* At(std::uintptr_t address) { return reinterpret_cast<Wnd*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        static constexpr std::uint32_t AnimationSize = 0x4C;  // window.animation-size (Wnd)
        static constexpr std::uint32_t AnimationSkip = 0x1;  // window.animation-skip (Wnd): in a record: byte, it ends at once
        static constexpr std::uint32_t AnimationStart = 0x4;  // window.animation-start (Wnd): in a record: 2 floats
        static constexpr std::uint32_t AnimationEnd = 0xC;  // window.animation-end (Wnd): in a record: 2 floats
        static constexpr std::uint32_t AnimationKind = 0x14;  // window.animation-kind (Wnd): in a record: int32

        // function table +0xE0, window.enable-function (Wnd)
        void Enable(bool enabled) { EngineTypes::Virtual<void(__thiscall*)(Wnd*, bool)>(this, 0xE0)(this, enabled); }
        // function table +0xF0, window.set-text-color-function (Wnd)
        void SetTextColor(std::uint32_t argb) { EngineTypes::Virtual<void(__thiscall*)(Wnd*, std::uint32_t)>(this, 0xF0)(this, argb); }
        // function table +0x48, window.set-caption-function (Wnd): text: a string argument (its char* first)
        void SetCaption(const void* text) { EngineTypes::Virtual<void(__thiscall*)(Wnd*, const void*)>(this, 0x48)(this, text); }
        // function table +0x58, window.set-rect-function (Wnd): x, y, width, height; alsoBase: baseOrigin too
        void SetRect(const float* rectangle, bool alsoBase) { EngineTypes::Virtual<void(__thiscall*)(Wnd*, const float*, bool)>(this, 0x58)(this, rectangle, alsoBase); }
        // function table +0xC8, window.on-command-function (Wnd): what it does with a command of its children; the low byte: handled
        std::int32_t OnCommand(Wnd* sender, std::int32_t id, std::int32_t commandType, void* data) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(Wnd*, Wnd*, std::int32_t, std::int32_t, void*)>(this, 0xC8)(this, sender, id, commandType, data); }
        // function table +0x7C, window.back-image-function (Wnd)
        bool SetBackImage(const String* image) { return EngineTypes::Virtual<bool(__thiscall*)(Wnd*, const String*)>(this, 0x7C)(this, image); }
        // function table +0x24, window.remove-child-function (Wnd)
        std::int32_t RemoveChild(Wnd* child) { return EngineTypes::Virtual<std::int32_t(__thiscall*)(Wnd*, Wnd*)>(this, 0x24)(this, child); }
        // function table +0x3C, window.set-pane-function (Wnd)
        void SetPane(const String* pane) { EngineTypes::Virtual<void(__thiscall*)(Wnd*, const String*)>(this, 0x3C)(this, pane); }
        // function table +0x0, window.deleting-destructor-function (Wnd): the deleting destructor, every registry object's first entry; 1: its memory freed
        void Delete(std::int32_t freeMemory) { EngineTypes::Virtual<void(__thiscall*)(Wnd*, std::int32_t)>(this, 0x0)(this, freeMemory); }
        // function table +0x110, story.window-game-data-save-function (Wnd): its game data as a node appended to node (Wnd's own: none; the journal's lists)
        bool GameDataSave(XmlFile* file, XmlNode* node) { return EngineTypes::Virtual<bool(__thiscall*)(Wnd*, XmlFile*, XmlNode*)>(this, 0x110)(this, file, node); }
        // function table +0x114, story.window-game-data-load-function (Wnd): what it holds replaced by its node under node
        bool GameDataLoad(XmlFile* file, const XmlNode* node) { return EngineTypes::Virtual<bool(__thiscall*)(Wnd*, XmlFile*, const XmlNode*)>(this, 0x114)(this, file, node); }

        // window.add-child (Wnd), at the running build's address: 0: refused
        std::int32_t AddChild(Wnd* child) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Wnd*, Wnd*)>(EngineTypes::Address::Wnd_AddChild)(this, child); }
        // window.set-hide-animation-skipped (Wnd), at the running build's address
        void SkipHideAnimation(bool skip) { EngineTypes::FunctionAt<void(__thiscall*)(Wnd*, bool)>(EngineTypes::Address::Wnd_SkipHideAnimation)(this, skip); }
        // window.is-direct-child (Wnd), at the running build's address
        bool IsDirectChild(Wnd* child) { return EngineTypes::FunctionAt<bool(__thiscall*)(Wnd*, Wnd*)>(EngineTypes::Address::Wnd_IsDirectChild)(this, child); }
        // hooks.window-move-child-to-front (Wnd), at the running build's address: through EngineProtocol's patch, which tells of the move; the child must be a direct one
        void MoveChildToFront(Wnd* child) { EngineTypes::FunctionAt<void(__thiscall*)(Wnd*, Wnd*)>(EngineTypes::Address::Wnd_MoveChildToFront)(this, child); }
    };
#pragma pack(pop)

    static_assert(offsetof(Wnd, referenceCount) == 0x4);
    static_assert(offsetof(Wnd, name) == 0x8);
    static_assert(offsetof(Wnd, parent) == 0x18);
    static_assert(offsetof(Wnd, firstChild) == 0x1C);
    static_assert(offsetof(Wnd, nextSibling) == 0x24);
    static_assert(offsetof(Wnd, caption) == 0x7C);
    static_assert(offsetof(Wnd, origin) == 0x8C);
    static_assert(offsetof(Wnd, textColor) == 0xB0);
    static_assert(offsetof(Wnd, commandId) == 0xD4);
    static_assert(offsetof(Wnd, backImage) == 0xD8);
    static_assert(offsetof(Wnd, buttonState) == 0xFC);
    static_assert(offsetof(Wnd, wrap) == 0x108);
    static_assert(offsetof(Wnd, font) == 0x110);
    static_assert(offsetof(Wnd, flags) == 0x114);
    static_assert(offsetof(Wnd, windowId) == 0x124);
    static_assert(offsetof(Wnd, showAnimation) == 0x12C);
    static_assert(offsetof(Wnd, hideAnimation) == 0x178);
    static_assert(offsetof(Wnd, runningAnimation) == 0x1C4);
    static_assert(offsetof(Wnd, baseOrigin) == 0x214);
}
