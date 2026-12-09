// EngineClass.h
//
// The engine's own run-time class information. Every engine object's class has a static
// descriptor (name, parent class) that a virtual function of the object returns; the engine's
// "is kind of" check walks the parents from there. This walks the same chain in memory without
// calling engine code: the functions that return a descriptor are all "mov eax, <descriptor>;
// ret", so the descriptor is read out of their code.
//
// Checks are by EngineClassName, which remembers its class's descriptor at the first match:
// from then on a check compares pointers while walking the chain, no text.
//
//     if (object.IsKindOf(EngineClasses::Vehicle)) ...

#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>

class EngineClassName
{
public:
    explicit constexpr EngineClassName(const char* name) : name(name) {}
    EngineClassName(const EngineClassName&) = delete;
    EngineClassName& operator=(const EngineClassName&) = delete;

    std::string_view GetName() const { return name; }

    // The class descriptor is this class.
    bool Matches(std::uintptr_t descriptor) const;

private:
    const char* name;
    mutable std::atomic<std::uintptr_t> descriptor = 0;  // 0 until the first match
};

// The engine classes the SDK, EngineProtocol and the extensions check for. An extension takes the
// engine's classes only from here (engine-protocol/CONTRIBUTING.md).
namespace EngineClasses
{
    // every object with a physics body (vehicles, chests, splinters, breakable objects, ...)
    inline EngineClassName PhysicObj{"PhysicObj"};
    inline EngineClassName SimplePhysicObj{"SimplePhysicObj"};  // a PhysicObj with a dead timer (pieces, chests, ...)
    inline EngineClassName Vehicle{"Vehicle"};
    inline EngineClassName Wheel{"Wheel"};  // a vehicle's wheel (its parent is the vehicle)
    inline EngineClassName StaticAutoGun{"StaticAutoGun"};  // a turret of the level (EngineStaticAutoGun)
    // a prefab of the level: sandbag walls and a StaticAutoGun as its children (EngineBarricade)
    inline EngineClassName Barricade{"Barricade"};
    // the game's bosses and what belongs to them (its Monsters folder; BossUpdateEvent, BossDamageEvent)
    inline EngineClassName Boss02{"Boss02"};  // r2m1's walking ParisBoss
    inline EngineClassName BossArm{"BossArm"};  // a boss's arm, one of its parts (Boss02Arm): makes, holds and throws loads
    inline EngineClassName Boss03{"Boss03"};
    inline EngineClassName Boss03Part{"Boss03Part"};
    inline EngineClassName Boss04{"Boss04"};  // r2m1's UFO: makes its drones
    inline EngineClassName Boss04Part{"Boss04Part"};
    inline EngineClassName Boss04Drone{"Boss04Drone"};
    inline EngineClassName Boss04Station{"Boss04Station"};
    inline EngineClassName Boss04StationPart{"Boss04StationPart"};
    inline EngineClassName BossMetalArm{"BossMetalArm"};
    inline EngineClassName BossMetalArmLoad{"BossMetalArmLoad"};  // a load a boss's arm made (its blast wave as it explodes)
    inline EngineClassName Chassis{"Chassis"};
    inline EngineClassName VehiclePart{"VehiclePart"};  // a vehicle's part in a slot (chassis, cabin, basket, gun)
    inline EngineClassName Gun{"Gun"};
    inline EngineClassName Gadget{"Gadget"};  // a truck's gadget (data\gamedata\gameobjects\gadgets.xml)
    inline EngineClassName QuestItem{"QuestItem"};  // data\gamedata\gameobjects\questitems.xml
    inline EngineClassName CompoundGun{"CompoundGun"};
    inline EngineClassName BulletLauncher{"BulletLauncher"};  // a gun whose bullet is a ray (machine guns, cannons)
    // guns whose shell flies (their volley launchers derive from the first and the third)
    inline EngineClassName RocketLauncher{"RocketLauncher"};
    inline EngineClassName RocketVolleyLauncher{"RocketVolleyLauncher"};  // its rockets take the targets its fire gathered
    inline EngineClassName PlasmaBunchLauncher{"PlasmaBunchLauncher"};
    inline EngineClassName Mortar{"Mortar"};
    inline EngineClassName PhysicBody{"PhysicBody"};  // a physics object's body (the owner of its geoms)
    inline EngineClassName Team{"Team"};
    inline EngineClassName Trigger{"Trigger"};
    // an area of the level that tells what enters and leaves it (EngineLocation.h)
    inline EngineClassName Location{"Location"};
    // a character to talk to in a town or a location (the level's dynamicscene.xml, EngineNpc.h)
    inline EngineClassName Npc{"Npc"};
    // what the level's scripts create for buildings and effects (EngineSceneObject.h)
    inline EngineClassName DummyObject{"DummyObject"};
    inline EngineClassName SgNodeObject{"SgNodeObj"};
    // the level's trees, fences, barrels, posts, ... (EngineSceneObject.h)
    inline EngineClassName BreakableObject{"BreakableObject"};
    // a broken breakable object's pieces: its members (GeomObj, a PhysicObj each) and the model drawn on them
    inline EngineClassName CompositeObj{"CompositeObj"};
    inline EngineClassName GeomObj{"GeomObj"};
    // an area of the level that sends a gang at the player's truck while it is inside (EngineSceneObject.h)
    inline EngineClassName InfectionZone{"InfectionZone"};
    // a loot box: the items in it lie in its repository (EngineObject::GetChestRepository; a
    // dying vehicle's, VehicleDropChestEvent, or a script's "someChest")
    inline EngineClassName Chest{"Chest"};
    // a ware in a trunk or a chest (scrap, food, ...): what a town's shop keeps a stock of
    inline EngineClassName Ware{"Ware"};
    // a town of the level (Town < Settlement), its gate (EngineTown)
    inline EngineClassName Town{"Town"};
    // a town's shop (Workshop < Building): the wares the town trades (EngineTown::GetArticles)
    inline EngineClassName Workshop{"Workshop"};
    // a town's job (DynamicQuestHunt, ...Peace, ...Convoy, ...Reach, ...Destroy; EngineDynamicQuests)
    inline EngineClassName DynamicQuest{"DynamicQuest"};
    inline EngineClassName DynamicQuestConvoy{"DynamicQuestConvoy"};  // an escorted vehicle kept near
    inline EngineClassName DynamicQuestHunt{"DynamicQuestHunt"};  // kills counted until its time is over
    // the interface's windows (EngineWindow)
    inline EngineClassName Window{"Wnd"};
    inline EngineClassName ModalWindow{"ModalWnd"};
    inline EngineClassName ButtonWindow{"ButtonWnd"};
    inline EngineClassName EditWindow{"EditWnd"};
    inline EngineClassName ListBoxWindow{"StringsListBoxWnd"};
    inline EngineClassName ComboBoxWindow{"ComboBoxWnd"};
    inline EngineClassName RadarWindow{"RadarWnd"};
    // the item tooltip (EngineItemInfoWindow)
    inline EngineClassName ItemInfoWindow{"ItemInfoWnd"};
    // the item slots (EngineItemSlotWindow): a truck's part slots (VehiclePartWnd), its gadget slots (GadgetWnd), a
    // shop's item cells (RepositoryItemWnd)
    inline EngineClassName VehiclePartWindow{"VehiclePartWnd"};
    inline EngineClassName GadgetWindow{"GadgetWnd"};
    inline EngineClassName RepositoryItemWindow{"RepositoryItemWnd"};
    // a model shown in a window (EngineModelWindow): ItemModelWnd, and NpcModelWnd, a town bar's
    // npc portrait, which idles on
    inline EngineClassName ItemModelWindow{"ItemModelWnd"};
    inline EngineClassName NpcModelWindow{"NpcModelWnd"};
    // a number in the game's digit pictures (EngineDigitalWindow): the radar's distances, the speedometer's speed
    inline EngineClassName DigitalWindow{"ElectronicDigitalWnd"};
    // the main menu (data\if\dialogs\mainmenuwnd.xml; EngineWindows::MainMenuName)
    inline EngineClassName MainMenuWindow{"MainMenuUI"};
    // the in-game menu (Esc; data\if\dialogs\gamemenuwnd.xml)
    inline EngineClassName GameMenuWindow{"GameMenuWnd"};
    // the player object (Lua g_Player): its truck, and the trucks a town's deal hands it, are its
    // children
    inline EngineClassName Player{"Player"};
    // guns that are gadgets, not weapons (they derive from Gun): the turbo boost, the mine layer
    inline EngineClassName TurboAccelerationPusher{"TurboAccelerationPusher"};
    inline EngineClassName MinePusher{"MinePusher"};
}

// A class descriptor.
class EngineClass
{
public:
    EngineClass() = default;
    explicit EngineClass(std::uintptr_t descriptor) : descriptor(descriptor) {}

    // The class of an engine object; not valid when it cannot be read.
    static EngineClass OfObject(std::uintptr_t object);

    bool IsValid() const { return descriptor != 0; }
    std::uintptr_t GetDescriptor() const { return descriptor; }

    std::string_view GetName() const;
    EngineClass GetParent() const;  // not valid for the root class

    // This class or one of its parents is className.
    bool IsKindOf(const EngineClassName& className) const;

    // The class names up to the root, e.g. "BulletLauncher < Gun < VehiclePart < ... < Object",
    // for the log.
    std::string DescribeChain() const;

private:
    std::uintptr_t descriptor = 0;
};
