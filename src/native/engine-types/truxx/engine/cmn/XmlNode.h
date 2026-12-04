// truxx/engine/cmn/XmlNode.h
//
// The game's XmlNode (its source file not named in hta.exe: placed by its family (?)).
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
#pragma pack(push, 1)
    struct XmlNode
    {

        XmlNode() = delete;
        XmlNode(const XmlNode&) = delete;
        XmlNode& operator=(const XmlNode&) = delete;

        static XmlNode* At(std::uintptr_t address) { return reinterpret_cast<XmlNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x4, repository.xml-release-function (XmlNode): one reference less (a new node has none)
        void Release() { EngineTypes::Virtual<void(__thiscall*)(XmlNode*)>(this, 0x4)(this); }
        // function table +0x8, repository.xml-add-reference-function (XmlNode)
        void AddReference() { EngineTypes::Virtual<void(__thiscall*)(XmlNode*)>(this, 0x8)(this); }
        // function table +0x14, repository.xml-node-is-empty-function (XmlNode)
        bool IsEmpty() { return EngineTypes::Virtual<bool(__thiscall*)(XmlNode*)>(this, 0x14)(this); }
        // function table +0x48, repository.xml-node-get-attribute-function (XmlNode): null: none
        const char* GetAttribute(const char* attribute) { return EngineTypes::Virtual<const char*(__thiscall*)(XmlNode*, const char*)>(this, 0x48)(this, attribute); }
        // function table +0x50, repository.xml-node-set-attribute-function (XmlNode)
        void SetAttribute(const char* attribute, const char* value) { EngineTypes::Virtual<void(__thiscall*)(XmlNode*, const char*, const char*)>(this, 0x50)(this, attribute, value); }
    };
#pragma pack(pop)

}
