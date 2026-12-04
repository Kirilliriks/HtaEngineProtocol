// BarricadeHooks.h
//
// The level's barricades ([barricade]): a prefab of the level's dynamic scene whose children are
// sandbag walls and a turret (a StaticAutoGun). Barricade::LoadFromXml rolls the barricade's
// probability after its base load and removes it when the roll fails, unless a saved game loads:
// each game that loads the level fresh rolls on its own. Patched ([hooks] barricade-load-from-xml)
// for BarricadeRollEvent: blocked, only the base load runs ([objects] object-load-from-xml) and the
// barricade is kept with its children, as a saved game's load keeps it.
// Installed when an extension listens to BarricadeRollEvent.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class BarricadeHooks
    {
    public:
        BarricadeHooks() = delete;

        static bool Install(std::string& errorMessage);  // BarricadeRollEvent

    private:
        // int __thiscall Barricade::LoadFromXml(XmlFile* file, const XmlNode* node), ret 0x8
        static int __fastcall LoadFromXml(std::uintptr_t barricade, std::uintptr_t unused, std::uintptr_t file,
                                          std::uintptr_t node);

        using LoadFromXmlFunction = int(__fastcall*)(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t file,
                                                     std::uintptr_t node);
        static inline LoadFromXmlFunction originalLoadFromXml = nullptr;
    };
}
