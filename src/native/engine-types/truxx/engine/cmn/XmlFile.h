// truxx/engine/cmn/XmlFile.h
//
// The game's XmlFile (its source file not named in hta.exe: placed by its family (?)).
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
    struct XmlNode;

#pragma pack(push, 1)
    struct XmlFile
    {

        XmlFile() = delete;
        XmlFile(const XmlFile&) = delete;
        XmlFile& operator=(const XmlFile&) = delete;

        static XmlFile* At(std::uintptr_t address) { return reinterpret_cast<XmlFile*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // function table +0x4, repository.xml-release-function (XmlFile): one reference less (a new file has none)
        void Release() { EngineTypes::Virtual<void(__thiscall*)(XmlFile*)>(this, 0x4)(this); }
        // function table +0x8, repository.xml-add-reference-function (XmlFile)
        void AddReference() { EngineTypes::Virtual<void(__thiscall*)(XmlFile*)>(this, 0x8)(this); }
        // function table +0x10, repository.xml-file-load-function (XmlFile): the stream's whole text parsed; false: a parse error
        bool Load(void* stream) { return EngineTypes::Virtual<bool(__thiscall*)(XmlFile*, void*)>(this, 0x10)(this, stream); }
        // function table +0x14, repository.xml-file-save-function (XmlFile): the document printed into the stream (a windows-1251 declaration first)
        void Save(void* stream) { EngineTypes::Virtual<void(__thiscall*)(XmlFile*, void*)>(this, 0x14)(this, stream); }
        // function table +0x1C, repository.xml-file-create-node-function (XmlFile): type 2 an element (not in the document yet), 0 a cursor
        XmlNode* CreateNode(std::int32_t type, const char* name) { return EngineTypes::Virtual<XmlNode*(__thiscall*)(XmlFile*, std::int32_t, const char*)>(this, 0x1C)(this, type, name); }
        // function table +0x20, repository.xml-file-first-child-function (XmlFile): the cursor at the document's first top element of the name
        bool FirstChild(XmlNode* cursor, const char* name) { return EngineTypes::Virtual<bool(__thiscall*)(XmlFile*, XmlNode*, const char*)>(this, 0x20)(this, cursor, name); }
        // function table +0x28, repository.xml-file-add-root-function (XmlFile): the node a top element of the document
        bool AddRoot(XmlNode* node) { return EngineTypes::Virtual<bool(__thiscall*)(XmlFile*, XmlNode*)>(this, 0x28)(this, node); }
    };
#pragma pack(pop)

}
