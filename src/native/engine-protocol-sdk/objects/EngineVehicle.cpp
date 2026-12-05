// EngineVehicle.cpp

#include "objects/EngineVehicle.h"

#include "EngineProtocol.h"
#include "truxx/Server/Objects/Guns/CompoundGunNode.h"
#include "truxx/Server/Objects/VehiclePartNode.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/Chassis.h"
#include "truxx/Server/Objects/Base/VehiclePrototypeInfo.h"
#include "truxx/Server/Objects/Guns/CompoundGun.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace
{
    hta::Vehicle& Game(const EngineVehicle& vehicle)
    {
        return *hta::Vehicle::At(vehicle.GetAddress());
    }
}

EngineVehicle::MoveStatus EngineVehicle::GetMoveStatus() const
{
    return static_cast<MoveStatus>(Game(*this).moveStatus);
}

void EngineVehicle::SetMoveStatus(MoveStatus status)
{
    Game(*this).moveStatus = static_cast<std::int32_t>(status);
}

float EngineVehicle::GetThrottle() const
{
    return Game(*this).throttle;
}

float EngineVehicle::GetBrake() const
{
    return Game(*this).brake;
}

float EngineVehicle::GetEffectiveThrottle() const
{
    return Game(*this).effectiveThrottle;
}

float EngineVehicle::GetDriveDirection() const
{
    return Game(*this).driveDirection;
}

float EngineVehicle::GetSteer() const
{
    return Game(*this).steer;
}

std::optional<Vector3> EngineVehicle::GetAimPoint() const
{
    const float* const point = Game(*this).aimPoint;
    if (!std::isfinite(point[0]) || !std::isfinite(point[1]) || !std::isfinite(point[2]))
    {
        return std::nullopt;
    }
    return Vector3(point[0], point[1], point[2]);
}

EngineObject* EngineVehicle::GetCursorTarget() const
{
    const int objectId = GetCursorTargetId();
    return objectId >= 0 ? EngineObject::Find(objectId) : nullptr;
}

void EngineVehicle::SetAimPoint(const Vector3& point)
{
    float* const aimPoint = Game(*this).aimPoint;
    aimPoint[0] = point.x;
    aimPoint[1] = point.y;
    aimPoint[2] = point.z;
}

bool EngineVehicle::HasPhysicsBody() const
{
    return Game(*this).physicsBody != nullptr;
}

int EngineVehicle::GetCursorTargetId() const
{
    return Game(*this).cursorTarget;
}

bool EngineVehicle::AddObject(std::int32_t objectId)
{
    return EngineProtocol::GetApi().AddVehicleObject(this, objectId) != 0;
}

EngineRepository* EngineVehicle::GetCargoRepository() const
{
    const auto repository = reinterpret_cast<std::uintptr_t>(Game(*this).cargoRepository);
    return repository != 0 ? EngineRepository::At(repository) : nullptr;
}

EngineRepository* EngineVehicle::GetGroundRepository() const
{
    const auto repository = reinterpret_cast<std::uintptr_t>(Game(*this).groundRepository);
    return repository != 0 ? EngineRepository::At(repository) : nullptr;
}

bool EngineVehicle::IsParkingBrakeOn() const
{
    return Game(*this).parkingBrake != 0;
}

bool EngineVehicle::IsThrottleFromScript() const
{
    return Game(*this).scriptThrottle != 0;
}

bool EngineVehicle::IsPlayerControlled() const
{
    return Game(*this).playerControlled != 0;
}

bool EngineVehicle::IsGodMode() const
{
    return Game(*this).godMode != 0;
}

bool EngineVehicle::IsImmortal() const
{
    return Game(*this).immortalMode != 0;
}

bool EngineVehicle::IsCustomControlEnabled() const
{
    return Game(*this).customControl != 0;
}

bool EngineVehicle::HasRoute() const
{
    return Game(*this).route != nullptr;
}

float EngineVehicle::GetCameraHeight() const
{
    const auto prototype =
        reinterpret_cast<std::uintptr_t>(EngineProtocol::GetApi().GetPrototype(GetPrototypeId()));
    return prototype != 0 ? hta::VehiclePrototypeInfo::At(prototype)->cameraHeight : 0.0f;
}

EngineObject* EngineVehicle::GetChassis() const
{
    // the engine looks it up in the parts tree by its slot name; a vehicle has one Chassis
    EngineObject* chassis = nullptr;
    hta::ForEachObject(Game(*this).parts, hta::MaximumParts, [&](std::uintptr_t part) {
        if (chassis == nullptr && EngineClass::OfObject(part).IsKindOf(EngineClasses::Chassis))
        {
            chassis = EngineObject::At(part);
        }
    });
    return chassis;
}

std::optional<float> EngineVehicle::GetHealth() const
{
    const EngineObject* const chassis = GetChassis();
    if (chassis == nullptr)
    {
        return std::nullopt;
    }
    return hta::Chassis::At(chassis->GetAddress())->health;
}

std::optional<float> EngineVehicle::GetMaxHealth() const
{
    const EngineObject* const chassis = GetChassis();
    if (chassis == nullptr)
    {
        return std::nullopt;
    }
    return hta::Chassis::At(chassis->GetAddress())->maxHealth;
}

std::optional<float> EngineVehicle::GetFuel() const
{
    const EngineObject* const chassis = GetChassis();
    if (chassis == nullptr)
    {
        return std::nullopt;
    }
    return hta::Chassis::At(chassis->GetAddress())->fuel;
}

std::optional<float> EngineVehicle::GetMaxFuel() const
{
    const EngineObject* const chassis = GetChassis();
    if (chassis == nullptr)
    {
        return std::nullopt;
    }
    return hta::Chassis::At(chassis->GetAddress())->maxFuel;
}

std::optional<float> EngineVehicle::GetTopSpeed() const
{
    if (GetChassis() == nullptr)
    {
        return std::nullopt;  // the game's function would read the chassis of a player-controlled one
    }
    const float speed = EngineProtocol::GetApi().GetVehicleTopSpeed(const_cast<EngineVehicle*>(this));
    return speed >= 0.0f ? std::optional<float>(speed) : std::nullopt;
}

bool EngineVehicle::BurnFuel(float seconds)
{
    return EngineProtocol::GetApi().BurnVehicleFuel(this, seconds) != 0;
}

void EngineVehicle::SetFuel(float fuel)
{
    EngineProtocol::GetApi().SetVehicleFuel(this, fuel);
}

std::optional<EngineVehicle::PartHealth> EngineVehicle::GetPartHealth(const std::string& slotName) const
{
    PartHealth part;
    if (EngineProtocol::GetApi().GetVehiclePartHealth(const_cast<EngineVehicle*>(this), slotName.c_str(), &part.health,
                                                      &part.maximum) == 0)
    {
        return std::nullopt;
    }
    return part;
}

bool EngineVehicle::SetPartHealth(const std::string& slotName, float health)
{
    return EngineProtocol::GetApi().SetVehiclePartHealth(this, slotName.c_str(), health) != 0;
}

std::optional<std::vector<EngineVehicle::PartGroup>> EngineVehicle::GetPartGroups(const std::string& slotName) const
{
    std::array<EngineProtocolPartGroup, 64> read{};  // the engine side reads up to 64 groups
    const int32_t count = EngineProtocol::GetApi().GetVehiclePartGroups(const_cast<EngineVehicle*>(this), slotName.c_str(),
                                                                        read.data(), static_cast<int32_t>(read.size()));
    if (count < 0 || count > static_cast<int32_t>(read.size()))
    {
        return std::nullopt;
    }
    std::vector<PartGroup> groups(static_cast<std::size_t>(count));
    for (std::size_t index = 0; index < groups.size(); ++index)
    {
        groups[index] = PartGroup{read[index].health, read[index].maximum, read[index].state, read[index].stateCount};
    }
    return groups;
}

bool EngineVehicle::SetPartGroups(const std::string& slotName, const std::vector<PartGroup>& groups)
{
    std::vector<EngineProtocolPartGroup> written(groups.size());
    for (std::size_t index = 0; index < groups.size(); ++index)
    {
        written[index] = EngineProtocolPartGroup{groups[index].health, groups[index].maximum, groups[index].state,
                                                 groups[index].stateCount};
    }
    return EngineProtocol::GetApi().SetVehiclePartGroups(this, slotName.c_str(), written.data(),
                                                         static_cast<int32_t>(written.size())) != 0;
}

bool EngineVehicle::ReplayPartHit(const std::string& slotName, const EngineProtocolPartHit& hit)
{
    return EngineProtocol::GetApi().ReplayVehiclePartHit(this, slotName.c_str(), &hit) != 0;
}

int EngineVehicle::GetSkinCount()
{
    return EngineProtocol::GetApi().GetVehicleSkinCount();
}

bool EngineVehicle::SetWorkshopSkin(int skin)
{
    return EngineProtocol::GetApi().SetWorkshopSkin(this, skin) != 0;
}

EngineObject* EngineVehicle::GetPart(const std::string& slotName) const
{
    return static_cast<EngineObject*>(
        EngineProtocol::GetApi().GetVehiclePart(const_cast<EngineVehicle*>(this), slotName.c_str()));
}

int EngineVehicle::GetPartPrototypeId(const std::string& slotName) const
{
    const EngineObject* const part = GetPart(slotName);
    return part != nullptr ? part->GetPrototypeId() : -1;
}

bool EngineVehicle::LosePart(const std::string& slotName, int wheelIndex, EngineProtocolVehiclePartLoss loss,
                             float force)
{
    return EngineProtocol::GetApi().LoseVehiclePart(GetId(), slotName.c_str(), wheelIndex, loss, force) != 0;
}

std::uint32_t EngineVehicle::GetBrokenWheels() const
{
    return EngineProtocol::GetApi().GetVehicleBrokenWheels(GetId());
}

bool EngineVehicle::BreakWheel(int wheelIndex)
{
    return EngineProtocol::GetApi().BreakVehicleWheel(GetId(), wheelIndex) != 0;
}

float EngineVehicle::GetTimeAfterDeath() const
{
    return Game(*this).timeAfterDeath;
}

void EngineVehicle::SetTimeAfterDeath(float seconds)
{
    Game(*this).timeAfterDeath = seconds;
}

EngineVehicle::DeathKind EngineVehicle::GetDeathKind() const
{
    return static_cast<DeathKind>(Game(*this).deathKind);
}

void EngineVehicle::SetDeathKind(DeathKind kind)
{
    Game(*this).deathKind = static_cast<std::int32_t>(kind);
}

void EngineVehicle::ForgetKillingHitPart()
{
    Game(*this).killingHitPart = nullptr;
}

bool EngineVehicle::IsHornSounding() const
{
    return Game(*this).horn != 0;
}

void EngineVehicle::SetHorn(bool on)
{
    EngineProtocol::GetApi().SetVehicleHorn(this, on ? 1 : 0);
}

bool EngineVehicle::AreHeadlightsOn() const
{
    const std::int32_t* const lightsState = Game(*this).lightsState;
    return lightsState != nullptr &&
           lightsState[hta::Vehicle::LightsStateHeadlights / sizeof(std::int32_t)] == hta::Vehicle::HeadlightsOn;
}

void EngineVehicle::SetHeadlights(bool on)
{
    EngineProtocol::GetApi().SetVehicleHeadlights(this, on ? 1 : 0);
}

bool EngineVehicle::SetPhysicsAnchor(bool anchor)
{
    return EngineProtocol::GetApi().SetVehiclePhysicsAnchor(GetId(), anchor ? 1 : 0) != 0;
}

bool EngineVehicle::SetHudColor(int objectId, std::uint32_t argb)
{
    return EngineProtocol::GetApi().SetVehicleHudColor(objectId, argb) != 0;
}

bool EngineVehicle::GetUnstuck()
{
    return EngineProtocol::GetApi().GetVehicleUnstuck(GetId()) != 0;
}

bool EngineVehicle::SetGodMode(bool on)
{
    return EngineProtocol::GetApi().SetVehicleGodMode(GetId(), on ? 1 : 0) != 0;
}

bool EngineVehicle::SetGhost(bool ghost)
{
    return EngineProtocol::GetApi().SetVehicleGhost(GetId(), ghost ? 1 : 0) != 0;
}

bool EngineVehicle::SetAiIgnored(bool ignored)
{
    return EngineProtocol::GetApi().SetVehicleAiIgnored(GetId(), ignored ? 1 : 0) != 0;
}

bool EngineVehicle::RemoveGhostWhenPossible()
{
    return EngineProtocol::GetApi().RemoveVehicleGhostWhenPossible(GetId()) != 0;
}

bool EngineVehicle::Show()
{
    return EngineProtocol::GetApi().ShowVehicle(GetId()) != 0;
}

bool EngineVehicle::SetHidden(bool hidden)
{
    return EngineProtocol::GetApi().SetVehicleHidden(GetId(), hidden ? 1 : 0) != 0;
}

bool EngineVehicle::SetRamsAsPlayer(bool rams)
{
    return EngineProtocol::GetApi().SetVehicleRamsAsPlayer(GetId(), rams ? 1 : 0) != 0;
}

bool EngineVehicle::SetAngersSides(bool angers)
{
    return EngineProtocol::GetApi().SetVehicleAngersSides(GetId(), angers ? 1 : 0) != 0;
}

int EngineVehicle::OpenGround(const std::vector<std::int32_t>& chestIds)
{
    return EngineProtocol::GetApi().OpenVehicleGround(this, chestIds.data(),
                                                      static_cast<std::int32_t>(chestIds.size()));
}

bool EngineVehicle::FillGround()
{
    return EngineProtocol::GetApi().FillVehicleGround(this) != 0;
}

bool EngineVehicle::CloseGround()
{
    return EngineProtocol::GetApi().CloseVehicleGround(this) != 0;
}

bool EngineVehicle::RefreshInventoryWindows()
{
    return EngineProtocol::GetApi().RefreshInventoryTruckWindows(this) != 0;
}

std::optional<std::int32_t> EngineVehicle::TakeSlotPart(const std::string& slotName, EngineRepository& repository)
{
    const std::int32_t partId = EngineProtocol::GetApi().TakeVehicleSlotPart(this, slotName.c_str(), &repository);
    return partId >= 0 ? std::optional<std::int32_t>(partId) : std::nullopt;
}

bool EngineVehicle::PutSlotPart(const std::string& slotName, EngineRepository& repository, std::int32_t partObjectId)
{
    return EngineProtocol::GetApi().PutVehicleSlotPart(this, slotName.c_str(), &repository, partObjectId) != 0;
}

std::map<std::int32_t, std::int32_t> EngineVehicle::GetGadgets() const
{
    constexpr std::int32_t MaximumGadgets = 64;
    std::array<std::int32_t, MaximumGadgets> slots{};
    std::array<std::int32_t, MaximumGadgets> objectIds{};
    const std::int32_t count = EngineProtocol::GetApi().GetVehicleGadgets(const_cast<EngineVehicle*>(this), slots.data(),
                                                                          objectIds.data(), MaximumGadgets);
    std::map<std::int32_t, std::int32_t> gadgets;
    for (std::int32_t index = 0; index < count; ++index)
    {
        gadgets[slots[index]] = objectIds[index];
    }
    return gadgets;
}

std::optional<std::int32_t> EngineVehicle::TakeGadget(std::int32_t slot, EngineRepository* repository)
{
    const std::int32_t gadgetId = EngineProtocol::GetApi().TakeVehicleGadget(this, slot, repository);
    return gadgetId >= 0 ? std::optional<std::int32_t>(gadgetId) : std::nullopt;
}

bool EngineVehicle::PutGadget(std::int32_t slot, EngineRepository* repository, std::int32_t gadgetObjectId)
{
    return EngineProtocol::GetApi().PutVehicleGadget(this, slot, repository, gadgetObjectId) != 0;
}

bool EngineVehicle::MoveSlotPart(const std::string& slotName, EngineVehicle& to, const std::string& toSlotName)
{
    return EngineProtocol::GetApi().MoveVehicleSlotPart(this, slotName.c_str(), &to, toSlotName.c_str()) != 0;
}

EngineVehicle* EngineVehicle::MakeTradeVehicle(const EngineObject& part) const
{
    const std::int32_t id = EngineProtocol::GetApi().MakeTradeVehicle(const_cast<EngineVehicle*>(this), part.GetId());
    return id >= 0 ? Find(id) : nullptr;
}

bool EngineVehicle::DeleteTradeVehicle(std::int32_t tradeVehicleObjectId)
{
    return EngineProtocol::GetApi().DeleteTradeVehicle(tradeVehicleObjectId) != 0;
}

int EngineVehicle::TakeFromChests(int* groundCount, std::vector<int>* takenIds)
{
    // the most the engine's take can have taken: what lay there
    constexpr std::int32_t MaximumTakenIds = 1024;
    std::int32_t count = 0;
    std::vector<std::int32_t> ids(takenIds != nullptr ? MaximumTakenIds : 0);
    const std::int32_t taken =
        takenIds != nullptr
            ? EngineProtocol::GetApi().TakeFromChestsTaken(this, &count, ids.data(), MaximumTakenIds)
            : EngineProtocol::GetApi().TakeFromChests(this, &count);
    if (takenIds != nullptr)
    {
        takenIds->assign(ids.begin(), ids.begin() + std::clamp(taken, 0, MaximumTakenIds));
    }
    if (groundCount != nullptr)
    {
        *groundCount = count;
    }
    return taken;
}

std::vector<EngineGun*> EngineVehicle::GetGuns() const
{
    std::vector<EngineGun*> guns;
    hta::ForEachObject(Game(*this).parts, hta::MaximumParts, [&](std::uintptr_t part) {
        const EngineClass partClass = EngineClass::OfObject(part);
        if (partClass.IsKindOf(EngineClasses::Gun))
        {
            guns.push_back(EngineObject::At<EngineGun>(part));
        }
        else if (partClass.IsKindOf(EngineClasses::CompoundGun))
        {
            hta::ForEachObject(hta::CompoundGun::At(part)->guns, hta::MaximumParts, [&](std::uintptr_t gun) {
                if (EngineClass::OfObject(gun).IsKindOf(EngineClasses::Gun))
                {
                    guns.push_back(EngineObject::At<EngineGun>(gun));
                }
            });
        }
    });
    return guns;
}

std::string EngineVehicle::Describe() const
{
    const auto flag = [](bool value) { return value ? "yes" : "no"; };
    return std::format("vehicle {}: move status {}, route {}, player controlled {}, custom control {}, throttle {:.3f}, "
                       "brake {:.3f}, effective throttle {:.3f}, parking brake {}, steer {:.3f}, drive direction {:.3f}, "
                       "throttle from script {}",
                       GetId(), static_cast<int>(GetMoveStatus()), flag(HasRoute()), flag(IsPlayerControlled()),
                       flag(IsCustomControlEnabled()), GetThrottle(), GetBrake(), GetEffectiveThrottle(),
                       flag(IsParkingBrakeOn()), GetSteer(), GetDriveDirection(), flag(IsThrottleFromScript()));
}

bool EngineVehicle::HasPlayerVehicleName() const
{
    return EngineProtocol::GetApi().HasPlayerVehicleName(GetId()) != 0;
}

bool EngineVehicle::IsPlayerVehicleCopy() const
{
    return EngineProtocol::GetApi().IsPlayerVehicleCopy(GetId()) != 0;
}
