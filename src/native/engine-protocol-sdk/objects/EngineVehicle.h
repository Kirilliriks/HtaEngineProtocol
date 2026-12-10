// EngineVehicle.h
//
// The engine's vehicle object (C++ class "Vehicle" in hta.exe), reduced to the fields the
// scripts cannot reach. Used through a pointer, see EngineObject: each getter is one read.
//
// Use the Lua side (LuaVehicle) for everything the game's scripts can do; this class is for
// what they cannot, e.g. keeping a script-controlled throttle (see MoveStatus).

#pragma once

#include "math/MathTypes.h"
#include "objects/EngineGun.h"
#include "objects/EngineObject.h"
#include "objects/EngineRepository.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

class EngineVehicle : public EngineObject
{
public:
    // What the engine's vehicle update does with the vehicle. While Standing, it sets the
    // throttle back to 0 (and brakes) every frame, even under script control. FollowingRoute
    // without a route leaves the throttle of a script-controlled vehicle alone.
    enum class MoveStatus : std::int32_t
    {
        Standing = 0,
        FollowingRoute = 1,
        DrivingToDestination = 2,
    };

    // VehicleDamageEvent's damageType of a contact's damage: two bodies hitting each other (a ram,
    // a truck against a building), as [collisions] collision-damage gives it
    static constexpr std::int32_t CollisionDamageType = 1;

    // How its death ends it: the game's damage type. Every hit sets it to the hit's (a gun's DamageType: PIERCING 0,
    // BLAST 1, ENERGY 2, WATER 3, a name the game does not know 4; a collision or blast wave 1; the water's 3), so a
    // living vehicle has its last hit's; a new vehicle's is Removed, so one killed by its health alone (SetHealth 0)
    // leaves no wreck. Nothing else sets it, and a saved game does not keep it.
    enum class DeathKind : std::int32_t
    {
        Wreck = 0,       // piercing: a wreck, it loses wheels by chance, then its parts
        Removed = 1,     // blast: every part breaks off, and it is removed
        BurntWreck = 2,  // energy: a wreck with every part burnt
        Water = 3,       // water (below the water's height): Vehicle::Die does none of the above, nothing breaks off
        UnknownDamage = 4,  // a gun's damage type name the game does not know (it logs a warning): as Water
    };

    static constexpr const EngineClassName* ClassName = &EngineClasses::Vehicle;

    // The vehicle with this id; null when there is none or it is not a vehicle.
    static EngineVehicle* Find(int objectId) { return FindAs<EngineVehicle>(objectId); }

    MoveStatus GetMoveStatus() const;
    void SetMoveStatus(MoveStatus status);

    float GetThrottle() const;
    float GetBrake() const;              // 0 .. 1
    float GetEffectiveThrottle() const;  // throttle minus brake as the drive uses it
    float GetDriveDirection() const;
    float GetSteer() const;
    // The world point the player's guns aim at (only kept up to date on a player's truck);
    // nothing while it is not a finite point.
    std::optional<Vector3> GetAimPoint() const;
    // Whether it has a physics body: the game takes it away beyond the physics distance from the
    // player's vehicle and the physics anchors, and gives it back nearer. Without one its velocity
    // cannot be set, only its position. True when the engine data has no such field.
    bool HasPhysicsBody() const;
    // The point its guns' fire checks (FireGun: a plain gun shoots once its barrel points at it).
    // The game writes the player's truck's every frame (its aiming); another vehicle keeps this.
    void SetAimPoint(const Vector3& point);
    // The player's fire of the gun on slotName (Vehicle::FireGunByPart): on, it shoots when the
    // game's player's would - ready, at most once a frame, a plain gun once turned to the aim
    // point; off, it stops. Given every frame, as the player's fire gives it. False when the slot
    // holds no part.
    bool FireGun(const std::string& slotName, bool fire)
    {
        return EngineProtocol::GetApi().FireVehicleGun(this, slotName.c_str(), fire ? 1 : 0) != 0;
    }
    // What is under the player's cursor (only kept up to date on a player's truck): a vehicle (a
    // wheel counts as its vehicle) or a static auto gun; null for nothing, or when it is gone.
    EngineObject* GetCursorTarget() const;
    // Its object id; -1 for nothing.
    int GetCursorTargetId() const;
    bool IsParkingBrakeOn() const;
    bool IsThrottleFromScript() const;
    bool IsPlayerControlled() const;
    // God mode: it takes no damage at all (Lua setGodMode, a hidden vehicle). Immortal mode: it
    // takes damage but does not die (Lua setImmortalMode).
    bool IsGodMode() const;
    bool IsImmortal() const;
    // God mode on or off as the vehicle's own setter does it. A town's entry drive turns it on and
    // only the player's truck's arrival turns it off: a vehicle another way driven into a town keeps
    // it until this turns it off. A vehicle hidden by SetHidden gets it when shown again.
    bool SetGodMode(bool on);
    // The game's routine that gets a stuck truck out, run now: the nearest free place, on the ground and
    // on its wheels. False when it has no physics body, which the routine needs.
    bool GetUnstuck();
    // The vehicle of that object id drawn in argb (0xAARRGGBB) on the HUD instead of its side's
    // colour: its contour as the cursor's target, its name in the target info, its radar mark, a mark
    // like the player's on the level map; 0: as the game draws it. The colour stays with the id (a
    // level's) until set to 0.
    static bool SetHudColor(int objectId, std::uint32_t argb);
    bool IsCustomControlEnabled() const;
    bool HasRoute() const;
    // How far above the vehicle the camera looks (its prototype's CameraHeight, inherited from
    // the parent prototypes as the engine does); 0 when its prototype is unknown.
    float GetCameraHeight() const;

    // Its chassis (the part in the "CHASSIS" slot, Vehicle::GetChassis); null when it has none,
    // which happens (after a hard crash, see the engine data). The engine's health getters do
    // not check: the game crashes when a script asks such a vehicle for its health.
    EngineObject* GetChassis() const;
    // Its health (its chassis' health); nothing when it has no chassis.
    std::optional<float> GetHealth() const;
    std::optional<float> GetMaxHealth() const;
    // Its fuel (its chassis' fuel); nothing when it has no chassis. SetFuel keeps it within
    // 0 .. the chassis' maximum and writes it as a workshop's refuel does (the chassis' fuel
    // property); nothing without a chassis. Game thread.
    std::optional<float> GetFuel() const;
    std::optional<float> GetMaxFuel() const;
    void SetFuel(float fuel);
    // Burns the fuel of seconds of driving as the game burns its player's truck's (no other vehicle
    // burns any); false without a cabin or chassis. Game thread.
    bool BurnFuel(float seconds);
    // The speed its engine drives it to, in m/s, as the game reckons it: its cabin's MaxSpeed, at most
    // a limit an AI's path set; a player-controlled truck without fuel the game's MaxSpeedWithNoFuel.
    // Nothing without a chassis or in a game build that does not tell it. Game thread.
    std::optional<float> GetTopSpeed() const;
    // The own health of its part in that slot (a cabin's, a basket's, a gun's; "CHASSIS": the
    // vehicle's health) and its maximum; nothing without that part. SetPartHealth writes it (kept
    // in 0 .. maximum) as a workshop's repair does; false without that part.
    struct PartHealth
    {
        float health = 0.0f;
        float maximum = 0.0f;
    };
    std::optional<PartHealth> GetPartHealth(const std::string& slotName) const;
    bool SetPartHealth(const std::string& slotName, float health);
    // The breakable groups of the model of its part in that slot ("CHASSIS": its chassis), apart
    // from the part's own health: each group's health (maximum: its GroupsHealth value) and the
    // visual state it shows (0 whole .. stateCount - 1; below 2 states it never changes); nothing
    // without that part or its model. SetPartGroups writes the health and states (as many groups
    // as it has; maximum and stateCount are not written) and puts changed states on the model,
    // without the effects of a hit (no fire, no sound); false when it cannot.
    struct PartGroup
    {
        float health = 0.0f;
        float maximum = 0.0f;
        int state = 0;
        int stateCount = 0;
    };
    std::optional<std::vector<PartGroup>> GetPartGroups(const std::string& slotName) const;
    bool SetPartGroups(const std::string& slotName, const std::vector<PartGroup>& groups);
    // Repeats a hit (a VehiclePartHealthChangedEvent's, maybe another game's) on its part in that
    // slot with the game's own hit: the bullet hole, the group's loss and, when the group's visual
    // state changes, its sparks, sound and flying pieces; a group without health left gets its
    // fire (amount 0 too). Raises VehiclePartHealthChangedEvent; false without the part or its model.
    bool ReplayPartHit(const std::string& slotName, const EngineProtocolPartHit& hit);
    // Puts a skin (0 .. GetSkinCount() - 1) on it as a workshop's skin window does, and makes it the
    // paid one of the skin window open for it (a skin bought there is taken back); false when it cannot.
    bool SetWorkshopSkin(int skin);
    // How many skins a vehicle may wear in this game build (the engine data's [workshop] skin-count:
    // 8 in the game's own builds, 16 in the Community Remaster).
    static int GetSkinCount();
    // Its part in that slot ("CHASSIS": its chassis); null without one. GetPartPrototypeId: its
    // prototype (-1 without one).
    EngineObject* GetPart(const std::string& slotName) const;
    int GetPartPrototypeId(const std::string& slotName) const;
    // The game's own rule of a part for a truck, for one slot: the truck has that slot now and the part
    // prototype (a VehiclePart, not abstract) is of the resource type the slot takes.
    bool PartFitsSlot(const std::string& slotName, int partPrototypeId) const
    {
        return EngineProtocol::GetApi().PartFitsVehicleSlot(GetId(), slotName.c_str(), partPrototypeId) != 0;
    }
    // Loses its part in that slot (an empty slotName: its wheel at wheelIndex) as
    // VehiclePartLostEvent tells, raising that event (its After stage names what the loss made):
    // BrokenOff - a wheel flies off, a part breaks into splinters; BlownOff - the part is removed.
    // False when it has no such part or wheel, or it is the CHASSIS of a living vehicle (only its
    // death takes that off; the engine updates a living vehicle through it, unchecked) - a listener
    // blocking it: true, nothing lost.
    bool LosePart(const std::string& slotName, int wheelIndex, EngineProtocolVehiclePartLoss loss, float force);
    // Its shot wheels (they show as broken, the vehicle drives as before): bit N for the wheel at index
    // N. BreakWheel: through the game's own break, no VehicleWheelBrokenEvent; false without that wheel.
    std::uint32_t GetBrokenWheels() const;
    bool BreakWheel(int wheelIndex);
    // A truck for sale: it lies in a workshop's "Vehicles" repository (no other repository holds
    // vehicles), where the town's truck deal and its truck view take it from; not in the world.
    bool IsForSale() const { return IsInRepository(); }
    // A truck the interface made for a window (IsInterfaceObject): the exchange window's
    // "VehicleToSell" (what a cabin / basket swap or a truck deal shows), an object view's
    // "TempObj"; the window deletes it again.
    bool IsForUI() const { return IsInterfaceObject(); }
    // Either: a truck that serves the town's interface, not the world (a co-op client keeps it,
    // the host does not share it).
    bool IsUISupportObject() const { return IsForSale() || IsForUI(); }
    // Named as the engine names a player's truck: a player's truck, or the engine's copy of one
    // (the workshop's try-on trucks: on no player, in no repository, no interface objects).
    bool HasPlayerVehicleName() const;
    // The engine's copy of the player's truck (or of its stand-in): another vehicle with its name,
    // whatever that name is (the workshop's try-on trucks).
    bool IsPlayerVehicleCopy() const;
    // How its death ends (ends) it; SetDeathKind before a death that no hit causes.
    DeathKind GetDeathKind() const;
    void SetDeathKind(DeathKind kind);
    // A dead vehicle's seconds since its death: above EngineGame::GetWreckLifetime the game removes it (not on a
    // frame it is drawn in). Set lower, it stays longer.
    float GetTimeAfterDeath() const;
    void SetTimeAfterDeath(float seconds);
    // The killing hit's part: the death of a wreck takes it off instead of burning it. Forgotten,
    // the death singles out no part (a death no hit of this game caused).
    void ForgetKillingHitPart();

    // The horn sounds; SetHorn as the player's horn button (no VehicleHornEvent): it sounds until
    // it is stopped.
    bool IsHornSounding() const;
    void SetHorn(bool on);
    // Its headlights; SetHeadlights as the player's lights key (no VehicleHeadlightsEvent). The
    // engine sets the lights of a vehicle that is not the player's every frame (on at night):
    // block VehicleHeadlightsEvent for it to keep them.
    bool AreHeadlightsOn() const;
    void SetHeadlights(bool on);
    // Counts like the player's vehicle for the game's physics distance (far from the player's
    // vehicle a vehicle's physics is off and its velocity cannot be set), so its own physics and
    // that of the vehicles near it stay on; false: stops. Ends with the vehicle. False when it
    // cannot be done (logged).
    bool SetPhysicsAnchor(bool anchor);
    // Hidden as the game's Lua SetInvisible does (not drawn, no collisions, silent, its towed
    // vehicle too), its physics off, no damage taken and no AI target while hidden; false: shown
    // again (its god mode as before). False when it cannot be done (logged).
    bool SetHidden(bool hidden);
    // Shown as the game's Lua SetVisible shows it (drawn, its collisions on, its sounds, its towed
    // vehicle too), e.g. one loaded from a hidden one's SaveXml; one hidden by SetHidden too.
    bool Show();
    // A ghost to the other vehicles: they pass through each other (no contacts, no collision
    // damage); it still stands on the ground and touches the rest of the world. False: solid at once.
    bool SetGhost(bool ghost);
    // The AI neither sees it nor takes it as a target, and stops firing at it (as at a hidden one), or
    // does again. False when it cannot be done (logged).
    bool SetAiIgnored(bool ignored);
    // The ghost solid again once it touches no other vehicle (one inside another is not thrown out
    // of it by the physics): at once when it touches none, else VehicleGhostRemovedEvent tells.
    // True: it waits, still a ghost; false: solid (at once, or it was no ghost).
    bool RemoveGhostWhenPossible();

    // Its hits change the sides' tolerances like the player's vehicle's do (the hit object's side
    // toward the player's vehicle's side; the game counts only a player-controlled vehicle's);
    // false: stops. Ends with the vehicle. False when it cannot be done (logged).
    bool SetAngersSides(bool angers);

    // Its rams do the damage the player's vehicle's do (the game multiplies only a
    // player-controlled vehicle's, by ai_enemies_ramming_damage_coeff of data\config.cfg); false: no
    // longer. Ends with the vehicle. False when it cannot be done (logged).
    bool SetRamsAsPlayer(bool rams);

    // Takes the chests near it as the player's "take" does (guns onto free gun slots, the rest
    // into its trunk, what is left into a new chest): how many items it took (groundCount: how
    // many there were; takenIds: the item objects it took, in the game's order); -1 when it cannot.
    int TakeFromChests(int* groundCount = nullptr, std::vector<int>* takenIds = nullptr);

    // The guns mounted on the vehicle (those inside compound guns too).
    std::vector<EngineGun*> GetGuns() const;

    // Its cargo: the items it carries (null while it has none); its ground repository: the items
    // of the chests near it while the player takes them (null while it has none).
    EngineRepository* GetCargoRepository() const;
    EngineRepository* GetGroundRepository() const;
    // An item object lying in no repository (e.g. just made by EngineObject::LoadXml) given to it as the game's Lua
    // AddObjectToRepository gives one: into its cargo at the first free place, else into the game's box by it. False:
    // no such object, or neither took it. Game thread.
    bool AddObject(std::int32_t objectId);

    // Its inventory window's ground, as the window opens it: these chests (near it: the caller
    // checks) give their items to its ground repository. How many chests did; -1: it cannot.
    int OpenGround(const std::vector<std::int32_t>& chestIds);
    // Its ground filled as the game's window opening fills it: the chests the game finds near it (its
    // taking sphere) give their items to it. Only an empty ground, and not while removed objects wait
    // for their deletion. False: it cannot.
    bool FillGround();
    // ... and closes it: the chests get back what is left of theirs, the rest goes into a new
    // chest by it; an open inventory window of it shows the empty ground. False: it cannot.
    bool CloseGround();
    // The inventory windows that show its slots and trunk make their cells anew from what it holds now: after a
    // change of its trunk or parts while one may be open. False: not now, an item is being dragged (again after it).
    bool RefreshInventoryWindows();
    // A gun slot's window gives the slot's gun or gadget to the repository (its cargo or ground):
    // the part's object id; nothing when the slot holds none, it is a cabin's or basket's slot or
    // the repository has no room (then it stays on).
    std::optional<std::int32_t> TakeSlotPart(const std::string& slotName, EngineRepository& repository);
    // ... and the other way: that gun or gadget, lying in the repository, onto the empty slot.
    bool PutSlotPart(const std::string& slotName, EngineRepository& repository, std::int32_t partObjectId);
    // A gun slot's window gives the slot's gun or gadget to another truck's empty slot toSlotName
    // (the workshop exchange window's two trucks; a truck for sale in a town's storage too): the
    // very object. False: none there, the slot holds one or did not take it (then it stays).
    bool MoveSlotPart(const std::string& slotName, EngineVehicle& to, const std::string& toSlotName);
    // Its cabin's gadgets: slot -> object id (the cabin's numbered gadget slots, which no part slot names).
    std::map<std::int32_t, std::int32_t> GetGadgets() const;
    // Its gadgets' changes of part put on (on) or taken off, as the vehicle's SetPart does for a part entering or
    // leaving one of its slots: a part's own fields (a gun's fire rate) carry its truck's gadgets, and so does its
    // SaveXml. False: no such object.
    bool ApplyGadgetsToPart(const EngineObject& part, bool on) const
    {
        return EngineProtocol::GetApi().ApplyVehicleGadgetsToPart(const_cast<EngineVehicle*>(this), part.GetId(),
                                                                  on ? 1 : 0) != 0;
    }
    // A gadget slot's window gives its gadget to the repository (null: to none, it lies loose): its object id; nothing
    // when the slot holds none or the repository has no room (then it stays).
    std::optional<std::int32_t> TakeGadget(std::int32_t slot, EngineRepository* repository);
    // ... and the other way: the gadget lying in the repository (null: in none) into the empty slot, if the cabin's
    // slot takes it.
    bool PutGadget(std::int32_t slot, EngineRepository* repository, std::int32_t gadgetObjectId);
    // A gun or gadget that no window gives (one just made, e.g. by EngineObject::LoadXml of its
    // save, lying in no repository) onto this truck's empty gun or gadget slot, the very object, as
    // the slot's window takes a part. False (logged) when it cannot.
    bool SetSlotPart(const std::string& slotName, const EngineObject& part)
    {
        return EngineProtocol::GetApi().SetVehicleSlotPart(this, slotName.c_str(), part.GetId()) != 0;
    }

    // The workshop exchange window's try-on truck for a cabin or basket of a town's storage (on no
    // vehicle), as the window makes it: a cleared truck of this one's prototype with the part on
    // it; this truck is not changed. Its guns and gadgets are the part's own; MoveSlotPart and
    // the slots' TakeSlotPart / PutSlotPart move this truck's onto it. Null when not made (logged).
    EngineVehicle* MakeTradeVehicle(const EngineObject& part) const;
    // ... given up as the window's cancel does: its part comes off (staying in its storage), then
    // the truck is deleted with whatever else it carries. False: no such try-on truck (logged).
    static bool DeleteTradeVehicle(std::int32_t tradeVehicleObjectId);
    // The game's handler of two touching vehicles for this contact (a ram another game's physics met): the damage of
    // both from the contact's velocities, which are the bodies' for the call alone (no spin meanwhile); false: no such
    // vehicles or parts.
    static bool RunContact(const EngineProtocolVehicleContact& contact)
    {
        return EngineProtocol::GetApi().RunVehicleContact(&contact) != 0;
    }

    // All of the above in one line, for the log.
    std::string Describe() const;
};
