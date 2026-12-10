// EngineObject.h
//
// An engine object (any "Obj": vehicle, gun, team, trigger, ...), used through a pointer to the
// object itself, as the engine does:
//
//     EngineVehicle* vehicle = static_cast<EngineVehicle*>(event.vehicle);  // a pointer the engine gave
//     EngineVehicle* vehicle = EngineVehicle::Find(objectId);               // checked: null if none
//     float throttle = vehicle->GetThrottle();
//
// These classes have no data members and are never constructed: `this` is the engine object's
// address, and every getter is one read at an offset from it. The getters read the engine's
// classes through the engine types (hta::Vehicle, ... in engine-types), whose layout is compiled
// in and checked against engine-protocol.dll's when the extension starts (engineTypesHash); what
// differs between game builds (function and global addresses) is reached through the C API.
// Never call a method through a null pointer.
//
// A pointer is valid until the game can delete objects. Take it inside one callback (a listener,
// a tick) and do not keep it after calling something that may delete objects (a Lua function
// such as Remove); keep an EngineObjectReference (the id) across those instead. Inside a hook,
// the object the engine passes is always valid.
//
// Typed classes (EngineVehicle, EngineGun, EngineTrigger) add the fields of their engine class.
// As<View>() is the checked cast between them (the engine's own "is kind of").

#pragma once

#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class EngineRepository;

class EngineObject
{
public:
    EngineObject() = delete;
    EngineObject(const EngineObject&) = delete;
    EngineObject& operator=(const EngineObject&) = delete;

    static constexpr const EngineClassName* ClassName = nullptr;  // any object

    // The object with this id, checked like the engine's GetEntityByID; null when there is none.
    static EngineObject* Find(int objectId);

    // The ids of every object of the level (the object table: children too), e.g. to find the
    // objects of a class. Game thread; the objects may be deleted after the caller's callback.
    static std::vector<int> GetAllIds();

    // The object at an address the engine handed out (unchecked, like reinterpret_cast).
    template <typename View = EngineObject>
    static View* At(std::uintptr_t address)
    {
        return reinterpret_cast<View*>(address);
    }

    std::uintptr_t GetAddress() const { return reinterpret_cast<std::uintptr_t>(this); }

    int GetId() const;
    std::string_view GetName() const;  // what object:GetName() returns in Lua
    int GetPrototypeId() const;        // the prototype it was created from (CreateNewObject's prototypeId)
    int GetParentId() const;           // the object it is a part of (CreateNewObject's parentId), -1: a top object

    // The name the game shows for it (the target info under the cursor: "<name> (<side>)"), as
    // object_names.xml's FullName does it - for every object of its name, in this level. Empty:
    // the game's own (its prototype's name).
    bool SetFullName(const std::string& fullName) const;
    // What the game shows as its name (the target info's), in the game's language; empty: none.
    std::string GetShownName() const;

    // The repository it lies in (a trunk's item, a workshop's goods: its trucks for sale lie in
    // its "Vehicles" repository); null outside one.
    EngineRepository* GetParentRepository() const;
    bool IsInRepository() const { return GetParentRepository() != nullptr; }

    // A chest's (class Chest) own repository: the items in it; null for another object.
    EngineRepository* GetChestRepository() const;
    // The chest this item is in (object id; -1: none): it lies in the chest's repository, or out
    // on an inventory window's ground that shows the chest (the window gives it back when it
    // closes). Not GetParentId alone: an item taken out of a chest (the "take", the window moving
    // it into a trunk) keeps the chest as its parent id.
    int GetChestId() const;

    // The interface made it for a window, not for the world (a workshop's "VehicleToSell", an
    // object view's "TempObj"); the window deletes it again. Known from when object creation is
    // patched (the first creation listener, or the first call of this).
    bool IsInterfaceObject() const;

    // An item's condition (a ware, a gun, a gadget, a vehicle part): its health over its maximum,
    // 0 .. 1, what a town prices a sold one by; 1 when it cannot be read.
    float GetItemCondition() const;
    // Sets a vehicle part's (a gun's, cabin's, basket's) condition as a repair does; false when it
    // is no vehicle part.
    bool SetItemCondition(float condition);

    // The affixes applied to it (an item's random prefixes, then suffixes: a town's guns get
    // them); the ids are the game's data, the same in every game.
    std::vector<std::int32_t> GetAffixes() const;
    // Applies the affix with this id, as Lua obj:ApplyAffixByName does; false when its prototype
    // takes no such affix (or there is none).
    bool ApplyAffix(std::int32_t affixId);
    // As a town's shop restores an item it takes: a vehicle repaired (its health, then each part),
    // a vehicle part's health to its maximum, a gun loaded full; any other object stays as it is.
    // False when it cannot be done.
    bool RestoreAsSold();
    // As the game's save writes it (its own SaveToXml: prototype, name, affixes, its class's values
    // and every child it keeps - a truck's parts, guns and trunk): windows-1251 XML text; nothing
    // when it cannot be written.
    std::optional<std::string> SaveXml() const;
    // A new object from such text, as the save's load makes one (a new id, where the text puts it),
    // named name (nothing: as the text names it); -1 when none was made.
    static int LoadXml(std::string_view text, const std::optional<std::string>& name = std::nullopt);
    // ... as a save's load makes it again: what the text holds and nothing more (a part keeps the gadgets' changes its
    // own fields carry, which LoadXml puts on again, a slot the text leaves empty stays empty). For an object made
    // again as it was written, e.g. a truck with its guns.
    static int LoadSavedXml(std::string_view text, const std::optional<std::string>& name = std::nullopt);

    // Takes it out of the repository it lies in and removes it from the game, as a workshop
    // drops its objects; false when it lies in none.
    bool RemoveFromRepository();
    // Takes it out of the repository it lies in (kept, lying in none) and puts the replacement,
    // lying in none, there in its stead: a swap without room for both. False when it lies in none
    // or the replacement does not fit (then it is back).
    bool ReplaceInRepository(int replacementId);
    // Lying in a repository, of the chest it was taken from (its parent: the take keeps it): of no chest, as a chest's
    // release leaves an item it takes back, so a ground's put-back boxes it where it lies. False when it lies in no
    // repository or its parent is no chest.
    bool ForgetChest();

    EngineClass GetClass() const { return EngineClass::OfObject(GetAddress()); }
    bool IsKindOf(const EngineClassName& className) const { return GetClass().IsKindOf(className); }

    // This object as a View when its class is View's engine class (or a subclass); null otherwise.
    template <typename View>
    View* As()
    {
        return View::ClassName == nullptr || IsKindOf(*View::ClassName) ? reinterpret_cast<View*>(this) : nullptr;
    }

    template <typename View>
    const View* As() const
    {
        return View::ClassName == nullptr || IsKindOf(*View::ClassName) ? reinterpret_cast<const View*>(this) : nullptr;
    }

    // The object (id) that damaged it last, -1 for nothing. The game's death handling hands it
    // to scripts as an object: a vehicle that dies with none fails an assertion there.
    int GetLastDamageSource() const;
    void SetLastDamageSource(int objectId);

    // Flagged dead without its death having run in this game (made from a serialized or saved copy):
    // the interface's notice of its death, as the game's death sends it, so the radar drops its mark.
    // False: not flagged dead, or not in this game build.
    bool SendDeadNotice() const;
    // One the player's rocket lock takes and keeps, by the object alone (a vehicle or a turret, not one a
    // town's horn ignores, in no repository); the lock's own screen test is the player's view.
    bool IsLockableTarget() const;

    // Left out when the game is saved (with its children): e.g. set in GameSavingEvent and
    // cleared again in GameSavedEvent for objects that must not be in the save.
    bool IsExcludedFromSave() const;
    void SetExcludedFromSave(bool excluded);

    // Its Remove was called (Lua obj:Remove, the game's own removals): it is out of the game and only
    // waits for the frame's deletion pass, which raises ObjectRemovedEvent.
    bool IsRemoved() const;
    // Its death came (Obj::SetDead, at the end of a vehicle's or a turret's death); it stays set while the object exists.
    bool IsDead() const;
    // Its death as the game's own (Obj::SetDead: the dead flag, the interface's notice, GE_OBJECT_DIE), for an object
    // whose death another game decided; false when it is gone.
    bool SetDead();

protected:
    // Find for a typed class: the object, if it is one of View.
    template <typename View>
    static View* FindAs(int objectId)
    {
        EngineObject* const object = Find(objectId);
        return object != nullptr ? object->As<View>() : nullptr;
    }
};

// An object kept by its id (safe across ticks and object deletion): Get() finds it again, null
// once the engine deleted it.
template <typename View = EngineObject>
class EngineObjectReference
{
public:
    EngineObjectReference() = default;
    explicit EngineObjectReference(int objectId) : objectId(objectId) {}

    int GetId() const { return objectId; }
    View* Get() const { return View::Find(objectId); }
    bool Exists() const { return EngineObject::Find(objectId) != nullptr; }

private:
    int objectId = -1;
};
