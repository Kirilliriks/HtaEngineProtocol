// EngineObject.cpp

#include "objects/EngineObject.h"

#include "EngineProtocol.h"
#include "objects/EngineRepository.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Chest.h"

#include <algorithm>

namespace
{
    constexpr std::size_t MaximumNameLength = 63;

    hta::Obj& Game(const EngineObject& object)
    {
        return *hta::Obj::At(object.GetAddress());
    }
}

EngineObject* EngineObject::Find(int objectId)
{
    return objectId < 0 ? nullptr : static_cast<EngineObject*>(EngineProtocol::GetApi().FindObject(objectId));
}

std::vector<int> EngineObject::GetAllIds()
{
    std::vector<int> ids(1024);
    for (;;)
    {
        const int count = EngineProtocol::GetApi().GetObjectIds(ids.data(), static_cast<std::int32_t>(ids.size()));
        if (count <= static_cast<int>(ids.size()))
        {
            ids.resize(count > 0 ? count : 0);
            return ids;
        }
        ids.resize(count);  // more were created meanwhile: asked again
    }
}

int EngineObject::GetId() const
{
    return Game(*this).id;
}

std::string_view EngineObject::GetName() const
{
    return EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(Game(*this).name), MaximumNameLength);
}

int EngineObject::GetPrototypeId() const
{
    return Game(*this).prototypeId;
}

float EngineObject::GetItemCondition() const
{
    return EngineProtocol::GetApi().GetItemCondition(const_cast<EngineObject*>(this));
}

bool EngineObject::SetItemCondition(float condition)
{
    return EngineProtocol::GetApi().SetItemCondition(this, condition) != 0;
}

std::vector<std::int32_t> EngineObject::GetAffixes() const
{
    std::vector<std::int32_t> affixes;
    const std::int32_t count = EngineProtocol::GetApi().GetObjectAffixes(GetId(), nullptr, 0);
    if (count > 0)
    {
        affixes.resize(static_cast<std::size_t>(count));
        const std::int32_t read = EngineProtocol::GetApi().GetObjectAffixes(GetId(), affixes.data(), count);
        affixes.resize(static_cast<std::size_t>(std::clamp(read, 0, count)));
    }
    return affixes;
}

bool EngineObject::ApplyAffix(std::int32_t affixId)
{
    return EngineProtocol::GetApi().ApplyObjectAffix(GetId(), affixId) != 0;
}

bool EngineObject::RestoreAsSold()
{
    return EngineProtocol::GetApi().RestoreObjectAsSold(GetId()) != 0;
}

std::optional<std::string> EngineObject::SaveXml() const
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    std::string text(64 * 1024, '\0');
    std::int32_t length = api.SaveObjectXml(GetId(), text.data(), static_cast<std::int32_t>(text.size()));
    if (length > static_cast<std::int32_t>(text.size()))
    {
        text.resize(static_cast<std::size_t>(length));
        length = api.SaveObjectXml(GetId(), text.data(), length);
    }
    if (length < 0 || length > static_cast<std::int32_t>(text.size()))
    {
        return std::nullopt;
    }
    text.resize(static_cast<std::size_t>(length));
    return text;
}

int EngineObject::LoadXml(std::string_view text, const std::optional<std::string>& name)
{
    return EngineProtocol::GetApi().LoadObjectXml(text.data(), static_cast<std::int32_t>(text.size()),
                                                  name ? name->c_str() : nullptr);
}

int EngineObject::LoadSavedXml(std::string_view text, const std::optional<std::string>& name)
{
    return EngineProtocol::GetApi().LoadSavedObjectXml(text.data(), static_cast<std::int32_t>(text.size()),
                                                       name ? name->c_str() : nullptr);
}

bool EngineObject::RemoveFromRepository()
{
    return EngineProtocol::GetApi().RemoveRepositoryObject(GetId()) != 0;
}

bool EngineObject::ForgetChest()
{
    return EngineProtocol::GetApi().ForgetObjectChest(GetId()) != 0;
}

bool EngineObject::ReplaceInRepository(int replacementId)
{
    return EngineProtocol::GetApi().ReplaceRepositoryObject(GetId(), replacementId) != 0;
}

EngineRepository* EngineObject::GetParentRepository() const
{
    const auto repository = reinterpret_cast<std::uintptr_t>(Game(*this).parentRepository);
    return repository != 0 ? EngineRepository::At(repository) : nullptr;
}

bool EngineObject::IsInterfaceObject() const
{
    return EngineProtocol::GetApi().IsInterfaceObject(GetId()) != 0;
}

int EngineObject::GetParentId() const
{
    return Game(*this).parentId;
}

EngineRepository* EngineObject::GetChestRepository() const
{
    if (!IsKindOf(EngineClasses::Chest))
    {
        return nullptr;
    }
    const auto repository = reinterpret_cast<std::uintptr_t>(hta::Chest::At(GetAddress())->repository);
    return repository != 0 ? EngineRepository::At(repository) : nullptr;
}

int EngineObject::GetChestId() const
{
    const int parentId = GetParentId();
    const EngineObject* const parent = parentId >= 0 ? Find(parentId) : nullptr;
    const EngineRepository* const repository = GetParentRepository();
    const EngineRepository* const chestRepository = parent != nullptr ? parent->GetChestRepository() : nullptr;
    if (repository == nullptr || chestRepository == nullptr)
    {
        return -1;
    }
    if (repository == chestRepository)
    {
        return parentId;
    }
    const std::vector<std::int32_t> groundChests = repository->GetChestIds();
    return std::ranges::find(groundChests, parentId) != groundChests.end() ? parentId : -1;
}

std::string EngineObject::GetShownName() const
{
    char name[128] = {};
    return EngineProtocol::GetApi().GetObjectShownName(GetId(), name, sizeof(name)) > 0 ? std::string(name) : std::string();
}

bool EngineObject::SetFullName(const std::string& fullName) const
{
    const std::string name(GetName());
    return !name.empty() && EngineProtocol::GetApi().SetObjectFullName(name.c_str(), fullName.c_str()) != 0;
}

int EngineObject::GetLastDamageSource() const
{
    return Game(*this).lastDamageSource;
}

void EngineObject::SetLastDamageSource(int objectId)
{
    Game(*this).lastDamageSource = objectId;
}

bool EngineObject::IsLockableTarget() const
{
    return EngineProtocol::GetApi().IsLockableTarget(GetId()) != 0;
}

bool EngineObject::SendDeadNotice() const
{
    return EngineProtocol::GetApi().SendObjectDeadNotice(GetId()) != 0;
}

bool EngineObject::IsDead() const
{
    return (Game(*this).flags & hta::Obj::DeadFlag) != 0;
}

bool EngineObject::SetDead()
{
    return EngineProtocol::GetApi().SetObjectDead(GetId()) != 0;
}

bool EngineObject::IsRemoved() const
{
    return (Game(*this).flags & hta::Obj::RemovedFlag) != 0;
}

bool EngineObject::IsExcludedFromSave() const
{
    return Game(*this).notSaved != 0;
}

void EngineObject::SetExcludedFromSave(bool excluded)
{
    Game(*this).notSaved = excluded ? 1 : 0;
}
