// truxx/Server/DynamicScene.h
//
// The game's DynamicScene (its source file not named in hta.exe: placed by its family (?)).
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
    struct XmlFile;
    struct XmlNode;

#pragma pack(push, 1)
    struct DynamicScene
    {

        DynamicScene() = delete;
        DynamicScene(const DynamicScene&) = delete;
        DynamicScene& operator=(const DynamicScene&) = delete;

        static DynamicScene* At(std::uintptr_t address) { return reinterpret_cast<DynamicScene*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // objects.dynamic-scene-load-object (DynamicScene), at the running build's address: a new object of the node: its id, -1: none; classes a std::vector<int> (empty: any class)
        std::int32_t LoadObject(XmlFile* file, const XmlNode* node, const void* classes) { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(DynamicScene*, XmlFile*, const XmlNode*, const void*)>(EngineTypes::Address::DynamicScene_LoadObject)(this, file, node, classes); }
        // objects.dynamic-scene-variable, the global at the running build's address: null: no level
        static DynamicScene*& Instance() { return EngineTypes::GlobalAt<DynamicScene*>(EngineTypes::Address::DynamicScene_Instance); }
    };
#pragma pack(pop)

}
