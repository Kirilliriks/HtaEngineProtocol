// EngineStaticAutoGun.h
//
// The level's turrets and barricades.
// A StaticAutoGun is a gun of the level standing on its own (data\gamedata\gameobjects\gameobjects.xml,
// folder StaticAutoGuns; e.g. staticAutoGun07, a sandbag pillbox, "Barricade" in the model names): its
// main part (the pillbox, "DOT") carries its gun ("CANNON"). The player's aiming and the target info
// take it as they take a vehicle.
// A Barricade is a prefab of the level's dynamic scene (data\gamedata\gameobjects\prefabs.xml, e.g.
// barricade6_wGw): sandbag walls (BreakableObjects) and a StaticAutoGun as its children. Each game
// that loads the level fresh keeps or removes it by its probability (BarricadeRollEvent).
// Used through a pointer, see EngineObject.

#pragma once

#include "truxx/Server/Objects/StaticAutoGun.h"
#include "EngineProtocol.h"
#include "objects/EngineGun.h"
#include "objects/EngineObject.h"

class EngineStaticAutoGun : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::StaticAutoGun;

    // The turret with this id; null when there is none or it is not one.
    static EngineStaticAutoGun* Find(int objectId) { return FindAs<EngineStaticAutoGun>(objectId); }

    // Its health (the prototype's "Health" when new, kept by a saved game); it dies at the minimum.
    float GetHealth() const { return hta::StaticAutoGun::At(GetAddress())->health; }
    float GetHealthMinimum() const { return hta::StaticAutoGun::At(GetAddress())->healthMinimum; }
    // Dead: its health at the minimum (its death took its gun off and showed its destroyed model).
    bool IsDestroyed() const { return GetHealth() <= GetHealthMinimum(); }

    // The object id it aims at (-1: none), as its own target search found it.
    int GetTarget() const { return hta::StaticAutoGun::At(GetAddress())->target; }

    // Controlled: its update is only a physics object's - no target search, no aiming, no firing of
    // its own; its gun turns and fires only as told (GetGun: EngineGun::SetTarget, SetFiring). Not
    // controlled: the game's own turret again. False when the game build cannot (logged).
    bool SetControlled(bool controlled)
    {
        return EngineProtocol::GetApi().SetStaticAutoGunControlled(this, controlled ? 1 : 0) != 0;
    }

    // Its gun (the part "CANNON"); null once its death took it off.
    EngineGun* GetGun() { return static_cast<EngineGun*>(EngineProtocol::GetApi().GetStaticAutoGunGun(this)); }

    // Its own damage of that amount from that source (-1: none) - health, last damage source and
    // death as a hit does them - without StaticAutoGunDamageEvent.
    bool Damage(float amount, int damageSourceObjectId)
    {
        return EngineProtocol::GetApi().DamageStaticAutoGun(this, amount, damageSourceObjectId) != 0;
    }
};

class EngineBarricade : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::Barricade;

    // The barricade with this id; null when there is none or it is not one.
    static EngineBarricade* Find(int objectId) { return FindAs<EngineBarricade>(objectId); }
};
