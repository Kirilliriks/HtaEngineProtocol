// EngineGun.cpp

#include "objects/EngineGun.h"

#include "EngineProtocol.h"
#include "truxx/Server/Objects/Guns/Gun.h"

#include <algorithm>

namespace
{
    hta::Gun& Game(const EngineGun& gun)
    {
        return *hta::Gun::At(gun.GetAddress());
    }
}

bool EngineGun::IsFiring() const
{
    return Game(*this).firing != 0;
}

void EngineGun::SetTarget(const Vector3& point, float step)
{
    const float coordinates[3]{point.x, point.y, point.z};
    Game(*this).SetTarget(coordinates, step);
}

float EngineGun::GetSecondsSinceLastShot() const
{
    return Game(*this).timeSinceShot;
}

void EngineGun::SetSecondsSinceLastShot(float seconds)
{
    Game(*this).timeSinceShot = seconds;
}

float EngineGun::GetFiringRate() const
{
    return Game(*this).firingRate;
}

bool EngineGun::SetFiring(bool firing)
{
    return Game(*this).SetFiring(firing);
}

int EngineGun::GetShellsInCharge() const
{
    return Game(*this).shellsInCharge;
}

int EngineGun::GetShellsInPool() const
{
    return Game(*this).shellsInPool;
}

void EngineGun::SetShellsInCharge(int shells)
{
    hta::Gun& gun = Game(*this);
    gun.shellsInCharge = std::clamp(shells, 0, std::max(gun.chargeSize, 0));
}

int EngineGun::GetChargeSize() const
{
    return Game(*this).chargeSize;
}

int EngineGun::GetFullShellsInPool() const
{
    return EngineProtocol::GetApi().GetGunFullShellsInPool(const_cast<EngineGun*>(this));
}

void EngineGun::SetShellsInPool(int shells)
{
    Game(*this).shellsInPool = std::max(shells, 0);
}

bool EngineGun::IsRecharging() const
{
    return Game(*this).chargeState == 1;
}

float EngineGun::GetRechargedSeconds() const
{
    return Game(*this).rechargingTime;
}

void EngineGun::SetRechargedSeconds(float seconds)
{
    Game(*this).rechargingTime = std::max(seconds, 0.0f);
}

bool EngineGun::Reload()
{
    return EngineProtocol::GetApi().ReloadGun(this) != 0;
}

void EngineGun::CancelRecharging()
{
    hta::Gun& gun = Game(*this);
    gun.chargeState = 0;
    gun.rechargingTime = 0.0f;
}

bool EngineGun::FireShot(const Vector3& muzzle, const Vector3& direction, const EngineProtocolShotRewindTarget* targets,
                         int count)
{
    const float from[3] = {muzzle.x, muzzle.y, muzzle.z};
    const float along[3] = {direction.x, direction.y, direction.z};
    return EngineProtocol::GetApi().FireGunShot(GetId(), from, along, targets, count) != 0;
}

bool EngineGun::SetTargetObject(int targetObjectId)
{
    return EngineProtocol::GetApi().SetGunTargetObject(GetId(), targetObjectId) != 0;
}

bool EngineGun::GetMuzzle(Vector3& muzzle, Vector3& direction) const
{
    float from[3]{};
    float along[3]{};
    if (EngineProtocol::GetApi().GetGunMuzzle(GetId(), from, along) == 0)
    {
        return false;
    }
    muzzle = {from[0], from[1], from[2]};
    direction = {along[0], along[1], along[2]};
    return true;
}

EngineGun* EngineGun::GetMember(int index) const
{
    const int memberId = EngineProtocol::GetApi().GetGunMember(GetId(), index);
    return memberId >= 0 ? EngineGun::Find(memberId) : nullptr;
}
