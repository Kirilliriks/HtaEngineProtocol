// TownStorages.h
//
// A town's storages: what its workshops sell besides the wares (Workshop's std::map of a
// GeomRepository per kind: the shop's Goods and GunsAndGadgets, the vehicle shop's CabinsAndBaskets
// and Vehicles). The level's file fills them (Workshop::LoadFromXml, its items by
// Repository::LoadFromXml) and the town makes guns for them once (Workshop::GenerateGuns); both are
// patched so that a co-op client's storages stay empty until it fills them itself from the host's.
// Also an item's affixes and condition, which a copy of one needs.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>

namespace Engine
{
    class TownStorages
    {
    public:
        TownStorages() = delete;

        // The town's storage of that kind: the first of its workshops that has one; 0 when none.
        static std::uintptr_t GetStorage(std::uintptr_t town, EngineProtocolStorageKind kind);
        // Puts the object (in no repository) into the town's storage of that kind (-1: by its
        // prototype's resource type) at that place (-1: the first free one, also when it is taken).
        static bool PutIntoStorage(std::uintptr_t town, std::int32_t objectId, EngineProtocolStorageKind kind,
                                   std::int32_t placeX, std::int32_t placeY);
        // Takes the object out of its repository and removes it, as a workshop drops one.
        static bool RemoveRepositoryObject(std::int32_t objectId);
        // The town's own offer: the objects its workshops list as their storages' original ones ([workshop]
        // original-objects: what the level's file put there, kept by the saves); a part a player sold is none.
        static bool IsOriginalObject(std::uintptr_t town, std::int32_t objectId);
        // ... the replacement listed in the object's place (a new one of the offer in place of one bought).
        static bool ReplaceOriginalObject(std::uintptr_t town, std::int32_t objectId, std::int32_t replacementId);
        // False: the level's file loads no storage items and the towns make no guns (patched once).
        static bool SetFilledByGame(bool filled, std::string& errorMessage);

        // The object's affix ids (prefixes, then suffixes); -1 for no object.
        static std::int32_t GetAffixes(std::int32_t objectId, std::int32_t* affixIds, std::int32_t capacity);
        static bool ApplyAffix(std::int32_t objectId, std::int32_t affixId);
        // A vehicle part's health as that share of its maximum.
        static bool SetItemCondition(std::uintptr_t item, float condition);

    private:
        static bool Install(std::string& errorMessage);
        // the list entry of the object in one of the town's workshops; null when none lists it
        static std::int32_t* FindOriginalObject(std::uintptr_t town, std::int32_t objectId);

        // void __thiscall Workshop::LoadFromXml(context, XmlNode*), ret 0x8
        static void __fastcall WorkshopLoadFromXmlHook(std::uintptr_t workshop, std::uintptr_t unused,
                                                       std::uintptr_t context, std::uintptr_t node);
        // void __thiscall Repository::LoadFromXml(context, XmlNode*), ret 0x8
        static void __fastcall RepositoryLoadFromXmlHook(std::uintptr_t repository, std::uintptr_t unused,
                                                         std::uintptr_t context, std::uintptr_t node);
        // void __thiscall Workshop::GenerateGuns(int generatorIndex, int count), ret 0x8
        static void __fastcall GenerateGunsHook(std::uintptr_t workshop, std::uintptr_t unused,
                                                std::int32_t generatorIndex, std::int32_t count);

        using LoadFromXmlFunction = void(__fastcall*)(std::uintptr_t self, std::uintptr_t unused,
                                                      std::uintptr_t context, std::uintptr_t node);
        using GenerateGunsFunction = void(__fastcall*)(std::uintptr_t workshop, std::uintptr_t unused,
                                                       std::int32_t generatorIndex, std::int32_t count);
        static inline LoadFromXmlFunction originalWorkshopLoadFromXml = nullptr;
        static inline LoadFromXmlFunction originalRepositoryLoadFromXml = nullptr;
        static inline GenerateGunsFunction originalGenerateGuns = nullptr;

        static inline bool installed = false;
        static inline bool filledByGame = true;
        static inline int loadingWorkshops = 0;  // Workshop::LoadFromXml calls running (game thread)
    };
}
