// TownStorages.cpp

#include "engine/TownStorages.h"
#include "truxx/Server/GeomRepository.h"

#include "stdvector.h"

#include "protocol/Protocol.h"
#include "truxx/engine/cmn/XmlNode.h"
#include "truxx/Server/Objects/Base/AffixManager.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/ItemDesc.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "truxx/Server/Objects/Base/FloatProperty.h"
#include "truxx/Server/Objects/Base/PrototypeInfo.h"
#include "truxx/Server/Objects/Workshop.h"
#include "truxx/Server/Objects/Town.h"
#include "truxx/Server/GeomRepository.h"
#include "engine/ObjContainerHooks.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace
{
    // int __fastcall StorageKindOf(int resourceType)
    using StorageKindOfFunction = std::int32_t(__fastcall*)(std::int32_t resourceType);

    constexpr std::size_t MaximumBuildings = 64;
    constexpr std::size_t MaximumAffixes = 64;
    constexpr std::size_t MaximumOriginalObjects = 4096;
}

namespace Engine
{
    std::uintptr_t TownStorages::GetStorage(std::uintptr_t town, EngineProtocolStorageKind kind)
    {
        if (town == 0 || kind < 0 || kind >= EngineProtocolStorageKind_Count ||
            !EngineObject::At(town)->IsKindOf(EngineClasses::Town))
        {
            return 0;
        }
        const hta::Town& game = *hta::Town::At(town);
        void* const* const begin = game.buildingsBegin;
        void* const* const end = game.buildingsEnd;
        if (begin == nullptr || end < begin || static_cast<std::size_t>(end - begin) > MaximumBuildings)
        {
            return 0;
        }
        for (void* const* entry = begin; entry < end; ++entry)
        {
            const auto building = reinterpret_cast<std::uintptr_t>(*entry);
            if (building == 0 || !EngineObject::At(building)->IsKindOf(EngineClasses::Workshop))
            {
                continue;
            }
            if (const hta::GeomRepository* const storage = hta::Workshop::At(building)->GetStorage(kind);
                storage != nullptr)
            {
                return storage->Address();
            }
        }
        return 0;
    }

    bool TownStorages::PutIntoStorage(std::uintptr_t town, std::int32_t objectId, EngineProtocolStorageKind kind,
                                      std::int32_t placeX, std::int32_t placeY)
    {
        const Protocol::Storages& data = Protocol::Get().storages;
        EngineObject* const object = EngineObject::Find(objectId);
        if (object == nullptr || object->GetParentRepository() != nullptr)
        {
            Log::Write("storages: object {} not put into a storage (none, or already in a repository)", objectId);
            return false;
        }
        if (kind < 0)
        {
            const std::uintptr_t prototype = ObjContainerHooks::GetPrototype(object->GetPrototypeId());
            if (prototype == 0)
            {
                return false;
            }
            kind = reinterpret_cast<StorageKindOfFunction>(data.storageKindOf)(hta::PrototypeInfo::At(prototype)->resourceType);
        }
        const std::uintptr_t storage = GetStorage(town, kind);
        if (storage == 0)
        {
            Log::Write("storages: town has no storage of kind {} for object {}", kind, objectId);
            return false;
        }
        alignas(std::int32_t) std::array<std::byte, hta::ItemDesc::Size> buffer{};
        hta::ItemDesc& item = *hta::ItemDesc::At(reinterpret_cast<std::uintptr_t>(buffer.data()));
        item.Construct(objectId);
        hta::GeomRepository& repository = *hta::GeomRepository::At(storage);
        // as Repository::LoadFromXml adds an item: at its place, else the first free one
        bool placed = false;
        if (placeX >= 0 && placeY >= 0)
        {
            item.place[0] = placeX;
            item.place[1] = placeY;
            placed = repository.PlaceItem(&item, item.place);
        }
        if (!placed && !repository.AddItem(&item, 0))
        {
            Log::Write("storages: no room for object {} in the storage of kind {}", objectId, kind);
            return false;
        }
        return true;
    }

    std::int32_t* TownStorages::FindOriginalObject(std::uintptr_t town, std::int32_t objectId)
    {
        if (town == 0 || objectId < 0 || !EngineObject::At(town)->IsKindOf(EngineClasses::Town))
        {
            return nullptr;
        }
        const hta::Town& game = *hta::Town::At(town);
        void* const* const begin = game.buildingsBegin;
        void* const* const end = game.buildingsEnd;
        if (begin == nullptr || end < begin || static_cast<std::size_t>(end - begin) > MaximumBuildings)
        {
            return nullptr;
        }
        for (void* const* entry = begin; entry < end; ++entry)
        {
            const auto building = reinterpret_cast<std::uintptr_t>(*entry);
            if (building == 0 || !EngineObject::At(building)->IsKindOf(EngineClasses::Workshop))
            {
                continue;
            }
            const hta::StdVector& list =
                *hta::StdVector::At(reinterpret_cast<std::uintptr_t>(&hta::Workshop::At(building)->originalObjects));
            auto* const first = reinterpret_cast<std::int32_t*>(list.first);
            auto* const last = reinterpret_cast<std::int32_t*>(list.last);
            if (first == nullptr || last < first || static_cast<std::size_t>(last - first) > MaximumOriginalObjects)
            {
                continue;
            }
            if (std::int32_t* const found = std::find(first, last, objectId); found != last)
            {
                return found;
            }
        }
        return nullptr;
    }

    bool TownStorages::IsOriginalObject(std::uintptr_t town, std::int32_t objectId)
    {
        return FindOriginalObject(town, objectId) != nullptr;
    }

    bool TownStorages::ReplaceOriginalObject(std::uintptr_t town, std::int32_t objectId, std::int32_t replacementId)
    {
        std::int32_t* const entry = replacementId >= 0 ? FindOriginalObject(town, objectId) : nullptr;
        if (entry == nullptr)
        {
            return false;
        }
        // in its place: the list keeps its size, nothing of the engine's allocator needed
        *entry = replacementId;
        return true;
    }

    bool TownStorages::RemoveRepositoryObject(std::int32_t objectId)
    {
        EngineObject* const object = EngineObject::Find(objectId);
        const std::uintptr_t repository =
            object != nullptr ? reinterpret_cast<std::uintptr_t>(object->GetParentRepository()) : 0;
        if (repository == 0)
        {
            return false;
        }
        // as a workshop drops its objects (0x006B62AB)
        hta::GeomRepository& game = *hta::GeomRepository::At(repository);
        const auto begin = reinterpret_cast<std::uintptr_t>(game.itemsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(game.itemsEnd);
        const auto count = begin != 0 && end >= begin ? static_cast<std::int32_t>((end - begin) / hta::ItemDesc::Size) : 0;
        const std::int32_t index = game.FindObjectItem(objectId);
        if (index >= 0 && index < count)
        {
            game.RemoveAmount(index, 1);
        }
        hta::Obj::At(object->GetAddress())->Remove();
        game.RemoveEmptyItems();
        return true;
    }

    bool TownStorages::Install(std::string& errorMessage)
    {
        if (installed)
        {
            return true;
        }
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        installed = CodePatcher::Install(hooks.workshopLoadFromXml, &WorkshopLoadFromXmlHook,
                                         originalWorkshopLoadFromXml, errorMessage) &&
                    CodePatcher::Install(hooks.repositoryLoadFromXml, &RepositoryLoadFromXmlHook,
                                         originalRepositoryLoadFromXml, errorMessage) &&
                    CodePatcher::Install(hooks.workshopGenerateGuns, &GenerateGunsHook, originalGenerateGuns,
                                         errorMessage);
        return installed;
    }

    bool TownStorages::SetFilledByGame(bool filled, std::string& errorMessage)
    {
        if (!filled && !Install(errorMessage))
        {
            return false;
        }
        filledByGame = filled;
        return true;
    }

    void __fastcall TownStorages::WorkshopLoadFromXmlHook(std::uintptr_t workshop, std::uintptr_t unused,
                                                          std::uintptr_t context, std::uintptr_t node)
    {
        ++loadingWorkshops;
        originalWorkshopLoadFromXml(workshop, unused, context, node);
        --loadingWorkshops;
    }

    void __fastcall TownStorages::RepositoryLoadFromXmlHook(std::uintptr_t repository, std::uintptr_t unused,
                                                            std::uintptr_t context, std::uintptr_t node)
    {
        if (filledByGame || loadingWorkshops == 0)
        {
            originalRepositoryLoadFromXml(repository, unused, context, node);
            return;
        }
        // a storage without its items: only its "SortStyle", as the original reads it first
        hta::XmlNode* const xml = hta::XmlNode::At(node);
        if (xml != nullptr && !xml->IsEmpty())
        {
            const char* const sortStyle = xml->GetAttribute("SortStyle");
            if (sortStyle != nullptr)
            {
                hta::GeomRepository::At(repository)->sortStyle = std::atoi(sortStyle);
            }
        }
    }

    void __fastcall TownStorages::GenerateGunsHook(std::uintptr_t workshop, std::uintptr_t unused,
                                                   std::int32_t generatorIndex, std::int32_t count)
    {
        if (filledByGame)
        {
            originalGenerateGuns(workshop, unused, generatorIndex, count);
        }
    }

    std::int32_t TownStorages::GetAffixes(std::int32_t objectId, std::int32_t* affixIds, std::int32_t capacity)
    {
        const Protocol::Storages& data = Protocol::Get().storages;
        EngineObject* const object = EngineObject::Find(objectId);
        if (object == nullptr)
        {
            return -1;
        }
        std::int32_t count = 0;
        for (const std::uint32_t vector : {data.objectPrefixes, data.objectSuffixes})
        {
            const hta::StdVector& affixes = *hta::StdVector::At(object->GetAddress() + vector);
            const auto begin = reinterpret_cast<std::uintptr_t>(affixes.first);
            const auto end = reinterpret_cast<std::uintptr_t>(affixes.last);
            if (begin == 0 || end < begin || (end - begin) / sizeof(std::int32_t) > MaximumAffixes)
            {
                continue;
            }
            for (std::uintptr_t entry = begin; entry < end; entry += sizeof(std::int32_t), ++count)
            {
                if (affixIds != nullptr && count < capacity)
                {
                    affixIds[count] = EngineMemory::Read<std::int32_t>(entry);
                }
            }
        }
        return count;
    }

    bool TownStorages::ApplyAffix(std::int32_t objectId, std::int32_t affixId)
    {
        const Protocol::Storages& data = Protocol::Get().storages;
        EngineObject* const object = EngineObject::Find(objectId);
        const auto owner = EngineMemory::Read<std::uintptr_t>(data.affixManagerVariable);
        const auto manager = owner != 0 ? EngineMemory::Read<std::uintptr_t>(owner + data.affixManagerOffset) : 0;
        if (object == nullptr || manager == 0 || affixId < 0)
        {
            return false;
        }
        const void* const affix = hta::AffixManager::At(manager)->GetAffix(affixId);
        return affix != nullptr && hta::Obj::At(object->GetAddress())->ApplyAffix(affix);
    }

    bool TownStorages::SetItemCondition(std::uintptr_t item, float condition)
    {
        if (item == 0 || !EngineObject::At(item)->IsKindOf(EngineClasses::VehiclePart))
        {
            return false;
        }
        hta::VehiclePart& part = *hta::VehiclePart::At(item);
        const float maximum = std::max(part.partMaxHealth, 0.0f);
        hta::FloatProperty::At(reinterpret_cast<std::uintptr_t>(&part.healthProperty))
            ->Set(std::clamp(condition, 0.0f, 1.0f) * maximum);
        return true;
    }
}
