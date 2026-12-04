// EngineSceneObject.h
//
// The objects the level's scripts create for buildings and effects (data\scripts\server.lua):
// CreateNewDummyObject gives a DummyObject a model (e.g. r1m1's first town: its houses, and their
// ruins once it is destroyed), CreateNewSgNodeObject gives an SgNodeObj a scene-graph node (e.g.
// the fires of a burning town). Their Lua methods can set the model or node (LuaGameObject::
// SetModelName / SetSgNode) but not read it; these read it. The level file's trees, fences,
// barrels, posts, lampposts and walls are BreakableObjects (EngineBreakableObject): standing,
// knocked loose or destroyed (BreakableObjectStateEvent); a destroyable one is replaced by its broken model
// (EngineCompositeObject). Used through a pointer, see EngineObject.

#pragma once

#include "EngineProtocol.h"
#include "objects/EngineObject.h"
#include "truxx/Server/Objects/Base/CompositeObj.h"
#include "truxx/Server/Objects/BreakableObject.h"
#include "truxx/Server/Objects/DummyObject.h"
#include "truxx/Server/Objects/InfectionZone.h"
#include "truxx/Server/Objects/SgNodeObj.h"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

class EngineDummyObject : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::DummyObject;

    // The dummy object with this id; null when there is none or it is not one.
    static EngineDummyObject* Find(int objectId) { return FindAs<EngineDummyObject>(objectId); }

    // The model it shows (Lua SetModelName), e.g. "house1"; empty when it has none of its own.
    std::string_view GetModelName() const
    {
        return EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(hta::DummyObject::At(GetAddress())->modelName),
                                      MaximumModelNameLength);
    }

    static constexpr std::size_t MaximumModelNameLength = 127;
};

class EngineSgNodeObject : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::SgNodeObject;

    // The scene-graph node object with this id; null when there is none or it is not one.
    static EngineSgNodeObject* Find(int objectId) { return FindAs<EngineSgNodeObject>(objectId); }

    // The node it shows (Lua SetSgNode), e.g. "ET_PS_HOUSE_MED_FIRE"; empty when it has none.
    std::string_view GetNodeName() const
    {
        return EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(hta::SgNodeObj::At(GetAddress())->nodeName),
                                      MaximumNodeNameLength);
    }

    // Its size (Lua GetScale / SetScale), 1: the node's own.
    float GetScale() const { return hta::SgNodeObj::At(GetAddress())->scale; }

    static constexpr std::size_t MaximumNodeNameLength = 127;
};

class EngineBreakableObject : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::BreakableObject;

    enum class State : std::int32_t
    {
        Standing = EngineProtocolBreakableState_Standing,    // static, as the level placed it
        Loose = EngineProtocolBreakableState_Loose,          // knocked loose: its physics body falls, is pushed
        Destroyed = EngineProtocolBreakableState_Destroyed,  // its broken model; removed some time later
    };

    // The breakable object with this id; null when there is none or it is not one.
    static EngineBreakableObject* Find(int objectId) { return FindAs<EngineBreakableObject>(objectId); }

    State GetState() const
    {
        return static_cast<State>(hta::BreakableObject::At(GetAddress())->state);
    }

    // As a hit or a script sets it (Loose starts its physics body, Destroyed shows its broken
    // model), without a BreakableObjectStateEvent.
    void SetState(State state)
    {
        EngineProtocol::GetApi().SetBreakableObjectState(this, static_cast<std::int32_t>(state));
    }

    // Its prototype's Destroyable: knocked loose or destroyed, it is removed and its broken model
    // (EngineCompositeObject) takes its place. Not destroyable: knocked loose, it falls itself; destroyed, it is gone.
    bool IsDestroyable() const
    {
        return hta::BreakableObject::At(GetAddress())->destroyable != 0;
    }
};

// A destroyable breakable object's broken model (class CompositeObj, made as the object breaks): its members are
// one GeomObj (a PhysicObj) per collision part of the model, in the model's order, so every game makes the same
// ones; it draws the model where they are. Its timer removes it with its members (60 s, only while unseen, as the
// game sets it).
class EngineCompositeObject : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::CompositeObj;

    // The broken model with this id; null when there is none or it is not one.
    static EngineCompositeObject* Find(int objectId) { return FindAs<EngineCompositeObject>(objectId); }

    // Its members' object ids, in their order.
    std::vector<int> GetMemberIds() const
    {
        std::vector<int> ids;
        const hta::CompositeObj& model = *hta::CompositeObj::At(GetAddress());
        for (hta::Obj** member = model.membersBegin; member != nullptr && member < model.membersEnd; ++member)
        {
            if (const hta::Obj* const object = *member)
            {
                ids.push_back(object->id);
            }
        }
        return ids;
    }

    // The seconds its timer has left; none while it does not run.
    std::optional<float> GetLifetime() const
    {
        const hta::CompositeObj& model = *hta::CompositeObj::At(GetAddress());
        if (model.timerOn == 0)
        {
            return std::nullopt;
        }
        return model.timer;
    }
    // The seconds left of its running timer.
    void SetLifetime(float seconds)
    {
        hta::CompositeObj::At(GetAddress())->timer = seconds;
    }
    // Its timer stops: the game never removes it by itself.
    void StopLifetime()
    {
        hta::CompositeObj::At(GetAddress())->timerOn = 0;
    }
};

// An infection zone ([infection-zone]): while the player's truck is inside its polygon its timer counts up to its wait,
// then it sends its gang ahead of that truck - when the gang has no vehicles left and the hostile strength near the
// truck is below half of the truck's. The truck's entering sets a new wait (its period less a random share) and the
// timer to 0.
class EngineInfectionZone : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::InfectionZone;

    // The zone with this id; null when there is none or it is not one.
    static EngineInfectionZone* Find(int objectId) { return FindAs<EngineInfectionZone>(objectId); }

    // Its wait before the next gang and its timer counted up to it (seconds); none without the engine data.
    std::optional<float> GetSpawnWait() const
    {
        return hta::InfectionZone::At(GetAddress())->spawnWait;
    }
    std::optional<float> GetSpawnTimer() const
    {
        return hta::InfectionZone::At(GetAddress())->spawnTimer;
    }
    // False without the engine data.
    bool SetSpawnTimer(float seconds)
    {
        hta::InfectionZone::At(GetAddress())->spawnTimer = seconds;
        return true;
    }
};
