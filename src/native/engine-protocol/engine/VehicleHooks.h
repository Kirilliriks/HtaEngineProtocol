// VehicleHooks.h
//
// The engine's vehicle. The AI drives a vehicle by giving it a destination: Vehicle::
// SetDestination stores the point and sets the move status "driving to destination", and from
// then on the vehicle steers and accelerates towards it on its own. Teams do that to all their
// members every few frames (move, attack, formation), and so do the tactic roles of a team in
// a fight. It is patched to raise VehicleDestinationEvent; a listener may drop the order.
// Vehicle::SetHeadlights is patched the same way (VehicleHeadlightsEvent): the engine sets the
// lights of every vehicle that is not the player's each frame (night or day), so a listener
// that sets them itself (SetHeadlights) blocks those calls. Vehicle::SetHorn too
// (VehicleHornEvent): the player's controls call it every frame with the horn button's state.
// It also raises the game event GE_PLAYER_VEHICLE_HORN when any vehicle's horn stops (a town
// near the player lets the player in); that call is patched with it, so the event comes only
// from a player-controlled vehicle (not from a co-op puppet's horn).
// Vehicle::UpdateAim (the player's truck, every frame) is wrapped: when the vehicle under the
// cursor changes, VehicleAimStopped / VehicleAimStarted are raised after it.
// Vehicle::Die (health 0: the vehicle explodes and stays as a wreck) runs the player's death for
// the player's vehicle (player-controlled). It is wrapped to raise PlayerVehicleDestroyedEvent
// then; when a listener blocks it, the flag is set to 0 before the call and stays 0 (the wreck is
// no player's vehicle): the vehicle dies, the player not (no PlayerDead cinematic, no death menu).
// Vehicle::Damage (every hit: shells, explosions, rams) is wrapped to raise VehicleDamageEvent
// first; a listener may block the damage (e.g. a co-op client whose health comes from the host),
// or block it and keep only the hit marks (the hit part's bullet hole: VehiclePart::DamageGroup
// with the group damage 0, as Damage calls it). VehicleDamagedEvent follows a hit not blocked, when
// the engine has taken its damage.
// Vehicle::DropChest (Die calls it for every vehicle: the loot chest of the wreck) is wrapped to
// raise VehicleDropChestEvent first; a listener may block the drop.
// The custom control (the vehicle driven by script calls, not by its AI) is switched only by the
// Lua method vehicle:SetCustomControlEnabled (Vehicle::SetCustomControlEnabled is never called:
// the binding writes the field itself). The binding is patched to raise VehicleCustomControlEvent
// when the switch changes it; a listener may block the change.
// Physics level of detail: every frame the game turns a vehicle's physics off while it is farther
// than its "turn off" distance from the player's vehicle, and on again closer than the "turn on"
// one. Without physics the vehicle moves along simply and its velocity cannot be set (a co-op
// puppet far from the player stops following). SetPhysicsAnchor makes a vehicle count like the
// player's for that: the distance is then to the nearest of them (Vehicle::UpdatePhysicsByDistance
// is replaced while there is an anchor), so an anchor keeps its own physics and that of every
// vehicle near it. The anchors count as the player's vehicle for the infection zones and their
// gangs too (InfectionZone).
// SetHidden hides a vehicle as the game's Lua SetInvisible does (Vehicle::Hide: not drawn, no
// collisions, its parts, the vehicle it tows and its sounds too), in god mode (no damage) and with
// its physics off (UpdatePhysicsByDistance is replaced and leaves a hidden vehicle's off, so it
// does not fall without collisions); shown again: as before (Lua SetVisible), its physics on.
// Vehicle::SetPart (every part put on a slot or taken off: the inventory window, the workshops,
// scripts, a new cabin's or basket's own guns) and Vehicle::SetSkin are wrapped to raise
// VehicleAppearanceEvent after the change.
// (The vehicle's fields are read through the SDK's EngineVehicle.)

#pragma once

#include "EngineProtocolApi.h"
#include "math/MathTypes.h"

#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace Engine
{
    class VehicleHooks
    {
    public:
        // The vehicle an object belongs to: itself, or the one up its parents (a part's, a wheel's, a compound gun
        // member's); 0 for none.
        static std::uintptr_t FindOwnerVehicle(std::uintptr_t object);
        VehicleHooks() = delete;

        static bool InstallDestination(std::string& errorMessage);
        static bool InstallAiFire(std::string& errorMessage);  // VehicleAiFireEvent
        static bool InstallHeadlights(std::string& errorMessage);
        static bool InstallGetUnstuckAsked(std::string& errorMessage);  // VehicleGetUnstuckAskedEvent
        static bool InstallHorn(std::string& errorMessage);
        static bool InstallAim(std::string& errorMessage);
        static bool InstallDie(std::string& errorMessage);
        static bool InstallDamage(std::string& errorMessage);
        static bool InstallContacts(std::string& errorMessage);  // VehicleContactEvent
        // The game's handler of two touching vehicles for this contact (EngineProtocolApi's RunVehicleContact).
        static bool RunContact(const EngineProtocolVehicleContact& contact);
        // The vehicle passes through every other vehicle (no contacts, no collision damage) or not
        // (solid at once).
        static bool SetGhost(std::int32_t objectId, bool ghost);
        // Burns the fuel of seconds of driving as Vehicle::Update burns a player-controlled
        // vehicle's (it burns no other's). False when the vehicle has no cabin or chassis.
        static bool BurnFuel(std::uintptr_t vehicle, float seconds);
        // The speed the vehicle's engine drives it to, m/s ([vehicle] get-top-speed); below 0 when this
        // game build does not tell it. The game's function reads a player-controlled vehicle's chassis
        // without checking it is there: the caller makes sure it is.
        static float GetTopSpeed(std::uintptr_t vehicle);
        // Whether Vehicle::Update burns a player-controlled vehicle's fuel: off, its factor is 0, so
        // nothing else that changes the fuel is touched (BurnFuel, which shares it, burns nothing).
        static bool SetPlayerFuelBurn(bool burns, std::string& errorMessage);
        // The vehicle's rams do the damage a player-controlled vehicle's do (see DamageHook).
        static bool SetRamsAsPlayer(std::int32_t objectId, bool rams);
        // The ghost is solid again once it touches no other vehicle (at once when it touched none in
        // the last collision pass; else VehicleGhostRemovedEvent tells); true: it waits, still a ghost.
        static bool RemoveGhostWhenPossible(std::int32_t objectId);
        static bool InstallDropChest(std::string& errorMessage);
        static bool InstallCustomControl(std::string& errorMessage);
        static bool InstallAppearance(std::string& errorMessage);

        // Vehicle::SetHeadlights without VehicleHeadlightsEvent.
        static void SetHeadlights(std::uintptr_t vehicle, bool on);
        // Vehicle::SetHorn without VehicleHornEvent.
        static void SetHorn(std::uintptr_t vehicle, bool on);
        // The vehicle with this id counts like the player's for the physics distance, or stops counting.
        // An anchor ends with its vehicle. False when it is not a vehicle or the patch failed
        // (logged). Game thread.
        static bool SetPhysicsAnchor(int objectId, bool anchor);
        // The physics anchors' vehicles in the world now (IsPlaced). Game thread.
        static std::vector<std::uintptr_t> GetPhysicsAnchorVehicles();
        // In the world: it has physics bodies (one being made or removed has none, and its position
        // reads them) and is not hidden (SetHidden).
        static bool IsPlaced(std::uintptr_t vehicle);
        static bool SetHidden(int objectId, bool hidden);
        // The AI neither sees the vehicle nor takes it as a target, and stops firing at it (as at a hidden one), or
        // does again. False when it is no vehicle or cannot be done (logged). Game thread.
        static bool SetAiIgnored(int objectId, bool ignored);
        // The object leaves the object table (ObjectContainer's removal patch): it is no hidden vehicle, physics
        // anchor, ramming vehicle, vehicle the AI ignores, ghost or object that is not solid any more. Its id and
        // address do not tell a kept entry is stale: a level's load
        // gives the ids out again, and a new vehicle can get a removed one's address too. ForgetAll: the table is
        // reset (a level's unload), every object left it. Game thread.
        static void Forget(std::uintptr_t object);
        static void ForgetAll();
        // Its god mode on or off through the vehicle's own setter ([vehicle] set-town-path-flag, as a
        // town's path drive turns it on and its end off); a vehicle hidden by SetHidden gets it when
        // shown again. False when it is no vehicle or not available (logged). Game thread.
        static bool SetGodMode(int objectId, bool on);
        // A physics object that collides with nothing (solid false): the collision dispatch answers 0 for every
        // pair with it, so no contact is made. False (logged) when it is no physics object or the dispatch
        // cannot be patched.
        static bool SetSolid(std::int32_t objectId, bool solid);
        // The game's routine that gets a stuck truck out, on this vehicle, now. False (logged) when it
        // is no vehicle; false when it has no physics body, which the routine needs.
        static bool GetUnstuck(int objectId);
        // Where a vehicle hidden by SetHidden stood when it was hidden (its physics off, it has no
        // body to read a position from: a truck inside a town). False when it is not hidden.
        static bool GetHiddenPosition(std::uintptr_t vehicle, float* position);
        // The vehicle's Show ([vehicle] show-function, Lua SetVisible): drawn, its collisions on,
        // its sounds, its towed vehicle too; one hidden by SetHidden is shown by it. False when it
        // is no vehicle or not available (logged). Game thread.
        static bool Show(int objectId);
        // The game's rule of a part for a vehicle (part-fits-vehicle) for one slot: the vehicle has
        // the slot now and the part prototype (a VehiclePart, not abstract) is of the resource type the
        // slot takes. False for anything unknown. Game thread.
        static bool PartFitsSlot(std::int32_t objectId, const char* slotName, std::int32_t partPrototypeId);
        // The object is one the player's rocket lock takes and keeps ([vehicle] update-lock), by the object
        // alone: a vehicle or a turret (what cursor-target keeps), without the town's horn-blocking flags, in no
        // repository. The lock's screen test is the player's view and is not made. Game thread.
        static bool IsLockableTarget(std::int32_t objectId);

    private:
        // void __thiscall SetDestination(const CVector& destination), ret 0x4
        static void __fastcall SetDestination(std::uintptr_t vehicle, std::uintptr_t unused, const float* destination);
        // void __thiscall SetHeadlights(bool on), ret 0x4
        static void __fastcall SetHeadlightsHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t on);
        static void __fastcall GetUnstuckAskedHook(std::uintptr_t vehicle, std::uintptr_t unused);
        // void __thiscall SetHorn(bool on), ret 0x4
        static void __fastcall SetHornHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t on);
        static void CallSetHorn(std::uintptr_t vehicle, std::uintptr_t on);
        // two 28-byte values the game event takes by value (empty for the horn's)
        struct GameEventObjects
        {
            std::uint32_t words[7];
        };
        // void __thiscall (Player)::RaiseGameEvent(int event, float, objects, objects), ret 0x40
        static void __fastcall RaiseHornGameEvent(std::uintptr_t player, std::uintptr_t unused, std::int32_t gameEvent,
                                                  float value, GameEventObjects first, GameEventObjects second);
        // void __thiscall UpdateAim(int), ret 0x4
        static void __fastcall UpdateAimHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t argument);
        static void RaiseAimEvent(EngineProtocolEventType eventType, std::uintptr_t vehicle, std::int32_t targetObjectId);
        // void __thiscall Die()
        static void __fastcall DieHook(std::uintptr_t vehicle, std::uintptr_t unused);
        // void __thiscall Damage(const DamageInfo* info), ret 0x4
        static void __fastcall DamageHook(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t damageInfo);
        // int __fastcall Collide(Obj* a, Obj* b, dContact* contacts, int count), ret 0x8: a touching pair
        static int __fastcall CollideHook(std::uintptr_t objectA, std::uintptr_t objectB, std::uintptr_t contacts,
                                          std::int32_t count);
        using CollideFunction = int(__fastcall*)(std::uintptr_t objectA, std::uintptr_t objectB, std::uintptr_t contacts,
                                                 std::int32_t count);
        static inline CollideFunction originalCollide = nullptr;
        // int __fastcall (VehiclePart* a, VehiclePart* b, dContact* contacts, int count, int order), ret 0xC: two
        // vehicles' parts touch ([hooks] vehicle-collision)
        static int __fastcall ContactHook(std::uintptr_t partA, std::uintptr_t partB, std::uintptr_t contacts,
                                          std::int32_t count, std::int32_t order);
        using ContactFunction = int(__fastcall*)(std::uintptr_t partA, std::uintptr_t partB, std::uintptr_t contacts,
                                                 std::int32_t count, std::int32_t order);
        static inline ContactFunction originalContact = nullptr;
        // by object id, each until the object leaves the object table (Forget); all on the game thread
        static inline std::set<std::int32_t> ghosts;     // SetGhost's vehicles
        static inline std::set<std::int32_t> notSolid;   // SetSolid's objects that collide with nothing
        static inline std::set<std::int32_t> releasing;  // RemoveGhostWhenPossible's, still touching another vehicle
        static inline std::set<std::int32_t> touching;   // ghosts that touched another vehicle in this pass
        static inline std::set<std::int32_t> touched;    // ... in the last pass that ran
        static inline bool collided = false;             // this pass dispatched a pair (it ran)
        // void __thiscall Collide(float step), ret 0x4: the physics' collision pass
        static void __fastcall CollisionPassHook(std::uintptr_t scene, std::uintptr_t unused, float step);
        using CollisionPassFunction = void(__fastcall*)(std::uintptr_t scene, std::uintptr_t unused, float step);
        static inline CollisionPassFunction originalCollisionPass = nullptr;
        // the bullet hole of a hit (damage info), no loss
        static void AddHitMarks(std::uintptr_t vehicle, std::uintptr_t damageInfo);
        // void __thiscall DropChest()
        static void __fastcall DropChestHook(std::uintptr_t vehicle, std::uintptr_t unused);
        // int __thiscall (sArgStack& arguments) - Lua vehicle:SetCustomControlEnabled(bool)
        static int __fastcall LuaSetCustomControlHook(std::uintptr_t arguments, std::uintptr_t unused);
        // __thiscall SetPart(const Name& slotName, VehiclePart* part (null: taken off), int), ret 0xC
        static std::uintptr_t __fastcall SetPartHook(std::uintptr_t vehicle, std::uintptr_t unused,
                                                     std::uintptr_t slotName, std::uintptr_t part, std::int32_t flag);
        // void __thiscall SetSkin(int skin), ret 0x4
        static void __fastcall SetSkinHook(std::uintptr_t vehicle, std::uintptr_t unused, std::int32_t skin);

        // void __thiscall UpdatePhysicsByDistance()
        static void __fastcall UpdatePhysicsHook(std::uintptr_t vehicle, std::uintptr_t unused);
        // The distance from vehicle to the nearest physics anchor (0 when it is one); false: none
        // is left (gone ones are dropped; one without physics bodies does not count).
        static bool GetPhysicsAnchorDistance(std::uintptr_t vehicle, const Vector3& position, float& distance);
        static void SetPhysicsEnabled(std::uintptr_t vehicle, bool enabled);
        static bool IsHidden(std::uintptr_t vehicle);

        static bool AreHeadlightsOn(std::uintptr_t vehicle);
        static bool IsHornSounding(std::uintptr_t vehicle);
        static bool IsCustomControlEnabled(std::uintptr_t vehicle);

        using SetDestinationFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused,
                                                         const float* destination);
        // SetHeadlights and SetHorn: void __thiscall (bool on), ret 0x4
        using SetSwitchFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t on);
        static inline SetDestinationFunction originalSetDestination = nullptr;
        static inline SetSwitchFunction originalSetHeadlights = nullptr;
        using GetUnstuckFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused);
        static inline GetUnstuckFunction originalGetUnstuckAsked = nullptr;
        static inline SetSwitchFunction originalSetHorn = nullptr;
        using RaiseGameEventFunction = void(__fastcall*)(std::uintptr_t player, std::uintptr_t unused,
                                                         std::int32_t gameEvent, float value, GameEventObjects first,
                                                         GameEventObjects second);
        static inline RaiseGameEventFunction originalRaiseHornGameEvent = nullptr;
        static inline std::uintptr_t hornVehicle = 0;  // the vehicle SetHorn runs for (main thread)
        using UpdateAimFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t argument);
        static inline UpdateAimFunction originalUpdateAim = nullptr;
        using DieFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused);
        static inline DieFunction originalDie = nullptr;
        using DamageFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused, std::uintptr_t damageInfo);
        static inline DamageFunction originalDamage = nullptr;
        // What VehiclePart::DamageGroup takes ([vehicle-part] damage-group)
        struct GroupDamage
        {
            float hit[9];        // the damage info's hit vectors (its +0x24)
            float amount;        // the group health it takes
            std::int32_t decal;  // the damage info's +0x48
        };
        static_assert(sizeof(GroupDamage) == 0x2C);
        using DropChestFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused);
        static inline DropChestFunction originalDropChest = nullptr;
        using LuaMethodFunction = int(__fastcall*)(std::uintptr_t arguments, std::uintptr_t unused);
        static inline LuaMethodFunction originalLuaSetCustomControl = nullptr;
        using SetPartFunction = std::uintptr_t(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused,
                                                            std::uintptr_t slotName, std::uintptr_t part,
                                                            std::int32_t flag);
        static inline SetPartFunction originalSetPart = nullptr;
        using SetSkinFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused, std::int32_t skin);
        static inline SetSkinFunction originalSetSkin = nullptr;
        using UpdatePhysicsFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused);
        static inline UpdatePhysicsFunction originalUpdatePhysics = nullptr;
        struct PhysicsAnchor
        {
            int objectId = -1;
            std::uintptr_t object = 0;  // the object the id named when it became an anchor
        };
        static inline std::vector<PhysicsAnchor> physicsAnchors;  // game thread
        // the vehicles that ram as the player's (the same kind of entry: the id and its object)
        static inline std::vector<PhysicsAnchor> rammingVehicles;  // game thread
        // What damageInfo's hit on vehicle is multiplied by as a ram of the player's: 1 when it is
        // none (no such vehicle hit, the victim is the player's, or the engine scales it already).
        static float GetRamCoefficient(std::uintptr_t vehicle, std::uintptr_t damageInfo);
        struct HiddenVehicle
        {
            int objectId = -1;
            std::uintptr_t object = 0;  // the vehicle the id named when it was hidden
            std::uint8_t godMode = 0;   // its god mode before
            bool placeKnown = false;    // it had its body when hidden: position and rotation read then
            float position[4] = {};
            float rotation[4] = {};
        };
        static inline std::vector<HiddenVehicle> hiddenVehicles;  // game thread

        // void __thiscall FireAt(bool fire, const CVector* point, Object* target), ret 0xC
        static void __fastcall FireAt(std::uintptr_t vehicle, std::uintptr_t unused, int fire, std::uintptr_t point,
                                      std::uintptr_t target);
        using FireAtFunction = void(__fastcall*)(std::uintptr_t vehicle, std::uintptr_t unused, int fire, std::uintptr_t point,
                                                 std::uintptr_t target);
        static inline FireAtFunction originalFireAt = nullptr;

        // The AI takes no hidden vehicle (SetHidden) and none it ignores (SetAiIgnored) as a target: [hooks]
        // object-is-enemy, the candidates' repository calls of the AI's other picks and vehicle-ai-fire. Installed
        // with the first of them (tried once).
        static void InstallAiTargets();
        static bool IsAiTarget(std::uintptr_t object);
        static inline bool aiTargetsInstalled = false;
        // SetAiIgnored's vehicles (the same kind of entry as a physics anchor: the id and its object)
        static inline std::vector<PhysicsAnchor> aiIgnoredVehicles;  // game thread
        // int __thiscall Obj::IsEnemy(Obj* other), ret 0x4
        static int __fastcall IsEnemyHook(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t other);
        using IsEnemyFunction = int(__fastcall*)(std::uintptr_t object, std::uintptr_t unused, std::uintptr_t other);
        static inline IsEnemyFunction originalIsEnemy = nullptr;
        // Repository* __thiscall Obj::GetParentRepository() at the AI's candidate checks (one original per patched
        // call: each is installed once)
        static std::uintptr_t __fastcall CandidateRepositoryHook(std::uintptr_t object, std::uintptr_t unused);
        using GetRepositoryFunction = std::uintptr_t(__fastcall*)(std::uintptr_t object, std::uintptr_t unused);
        static inline GetRepositoryFunction originalCandidateRepository[4] = {};
    };
}
