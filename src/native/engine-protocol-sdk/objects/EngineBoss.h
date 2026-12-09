// EngineBoss.h
//
// The game's bosses and what belongs to them (its Monsters folder, EngineClasses::Boss02 ... BossMetalArmLoad): r2m1's
// Boss02 (the walking ParisBoss) with its arm, which makes and throws loads (BossMetalArmLoad), and Boss04 (the UFO)
// with its drones and stations. A boss takes the game's player vehicle as its target (BossUpdateEvent names another
// one, or keeps the boss from its own logic); its objects' damage raises BossDamageEvent.
// Used through a pointer, see EngineObject.

#pragma once

#include "EngineProtocol.h"
#include "math/MathTypes.h"
#include "objects/EngineObject.h"

#include <string>

class EngineBoss : public EngineObject
{
public:
    // This boss object takes the damage through its own Damage - health, its parts' damage groups, a death and
    // what the death does - as a hit gives it, without BossDamageEvent (what its damage does to other objects raises
    // theirs). False when it is no boss object.
    bool ReplayDamage(const EngineProtocolBossDamage& damage)
    {
        return EngineProtocol::GetApi().ReplayBossDamage(this, &damage) != 0;
    }
    // Its part in that slot plays that action of its model (BossActionEvent's), without the event. False when it is
    // no boss object or has no such part.
    bool PlayAction(const std::string& partName, int action, bool force)
    {
        return EngineProtocol::GetApi().PlayBossAction(this, partName.c_str(), action, force ? 1 : 0) != 0;
    }
    // This load (BossMetalArmLoad) explodes as it does on its own - its explosion effect, its blast wave, its removal -
    // without BossExplosionEvent. False when it is no such load.
    bool ExplodeLoad() { return EngineProtocol::GetApi().ExplodeBossLoad(this) != 0; }
    // Its arm (its BossArm part) faces that way at once (BossArmTurnEvent's direction), through its own turn, without
    // the event. False when it is no boss object or has no arm.
    bool TurnArm(const Vector3& direction)
    {
        const float values[3] = {direction.x, direction.y, direction.z};
        return EngineProtocol::GetApi().TurnBossArm(this, values) != 0;
    }
    // Boss02's progress (BossProgressEvent's): its state and the loads exploded in its arm; false when it is no Boss02
    // or has no arm. SetProgress puts them to another game's values, without the event and without what reaching a
    // state does.
    bool GetProgress(int& state, int& explodedLoads) const
    {
        std::int32_t readState = 0;
        std::int32_t readLoads = 0;
        if (EngineProtocol::GetApi().GetBossProgress(const_cast<EngineBoss*>(this), &readState, &readLoads) == 0)
        {
            return false;
        }
        state = readState;
        explodedLoads = readLoads;
        return true;
    }
    bool SetProgress(int state, int explodedLoads)
    {
        return EngineProtocol::GetApi().SetBossProgress(this, state, explodedLoads) != 0;
    }
    // Its arm holds the load (-1: none) and puts a held one at its hand, at its animation's frame (BossArm's own hold,
    // once an update while it holds one); false without an arm or when the load is gone.
    bool HoldLoad(int loadId, float step)
    {
        return EngineProtocol::GetApi().HoldBossLoad(this, loadId, step) != 0;
    }
};
