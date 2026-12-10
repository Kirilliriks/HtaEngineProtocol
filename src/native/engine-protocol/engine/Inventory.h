// Inventory.h
//
// The player taking the chests near its truck: the HUD's "take" (TakeAllFromChests, patched to
// raise PlayerTakeChestsEvent first; a listener can block it), any vehicle taking them
// (TakeFromChests: Vehicle::TakeFromGround) and the inventory window that the "take" opens when
// nothing was taken (OpenWindow: the HUD panel's command with the take left out). The inventory
// window's ground opening and closing (GroundWnd Show / Hide, patched to raise InventoryWindowEvent).
// An item dragged between item windows (their message handler's "give", patched to raise
// ItemDraggedEvent around it: in a town that is buying or selling it), and a ware bought from the
// town shop's list of wares (its buying, patched the same).

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{
    class Inventory
    {
    public:
        Inventory() = delete;

        static bool Install(std::string& errorMessage);
        static bool InstallWindow(std::string& errorMessage);
        static bool InstallItemDrag(std::string& errorMessage);

        // How many items the vehicle took (groundCount: how many there were; takenIds: each item object it
        // took); -1: not a vehicle.
        static std::int32_t TakeFromChests(std::uintptr_t vehicle, std::int32_t* groundCount,
                                           std::vector<std::int32_t>* takenIds = nullptr);
        // The fading lines the HUD's take shows ([inventory-ui] fading-message-request): an item of that
        // prototype taken (its shown name), and the trunk full (the inventory key's). False when this game
        // build or its state has none.
        static bool ShowItemPickupMessage(std::int32_t prototypeId);
        static bool ShowItemsLeftMessage();

        // False when the take is not patched (Install) or there is no HUD panel (no level).
        static bool OpenWindow();
        // The object id of the vehicle the open inventory window shows; -1 while it is closed.
        static std::int32_t GetWindowVehicleId();
        // The inventory windows that show the vehicle's slots and trunk (InventoryWnd: the player's, the
        // workshop's) make their cells anew from what it holds now ([inventory-ui] truck-window-set-vehicle), as
        // they do when the player's truck changes: a change made while one is open leaves cells that name objects
        // gone from it. False: not now, an item is being dragged (true when none shows the vehicle).
        static bool RefreshTruckWindows(std::uintptr_t vehicle);
        // Every window of the interface that lists the repository's items (a RepositoryWnd: a shop page's views of
        // a town's storage, the ground's view) makes its cells anew from it (its SetRepository with it and its kind,
        // as the page gives it), after a change of the repository the window did not make. False: not now, an item
        // is being dragged (true when none shows it).
        static bool RefreshRepositoryViews(std::uintptr_t repository);
        // Before the deletion pass deletes the object: every item view ([context-model-window]) that shows it, or an
        // object it is part of, drops its model, as the mouse leaving the item's cell makes it do. The view's model
        // draws the shown object's own scene graph nodes and is not told they are gone: drawn after the deletion, it
        // reads freed nodes.
        static void ForgetItemViews(std::uintptr_t object);
        // The player drags an item between item windows ([inventory-ui] drag-window).
        static bool IsDraggingItem();
        // The open inventory window filled again as its Show fills it (inventory-window-fill: the
        // chests near its vehicle into the vehicle's ground, then the ground's window shows it).
        // Only an empty ground (CloseGround first): filling clears it, and what lay there would
        // belong to no chest. False (logged) when the window is closed, its ground is not empty
        // or a drag is going on (the dragged item's window refers to the ground's).
        static bool FillWindow();

        // An item's health over its maximum (0 .. 1: what the town prices it by when sold; 1 when
        // it cannot be read).
        static float GetItemCondition(std::uintptr_t item);

        // The inventory window's moves, on any vehicle (the shown truck's trunk, gun slots and
        // ground: [vehicle] ground-repository). Game thread; false / -1 (logged) when something is
        // not what it should be, and then nothing moved.
        // The ground opens as the window's Show fills it: each of these chests (near the vehicle:
        // the caller's check) gives its items to the vehicle's ground ([repository] add-chest).
        // How many chests did.
        static std::int32_t OpenGround(std::uintptr_t vehicle, const std::int32_t* chestIds, std::int32_t count);
        // The ground filled as the game's window opening fills it ([vehicle] fill-ground): the chests the game
        // finds near the vehicle (its taking sphere) give their items to it. Only an empty ground (filling clears
        // it: what lay there would belong to no chest), and not while removed objects wait for their deletion (the
        // fill would list them). False when it cannot (logged).
        static bool FillGround(std::uintptr_t vehicle);
        // ... and closes as its Hide does: the chests get back what is left of theirs, and the rest
        // goes into a new chest by the vehicle ([hooks] repository-put-into-chest at its position). While the
        // inventory window shows the vehicle, its ground view then shows the empty ground.
        static bool CloseGround(std::uintptr_t vehicle);
        // Up to amount of that prototype from one repository into another (the trunk and the
        // ground), as the window's repository windows give and take a dragged item (take-amount,
        // then add-item: an object stays itself). How many moved; -1: no repositories.
        static std::int32_t MoveItems(std::uintptr_t from, std::uintptr_t to, std::int32_t prototypeId,
                                      std::int32_t amount);
        // Up to amount of that prototype out of the repository and removed from the game, as the
        // game's RemoveItemsFromRepository removes them ([repository] remove-items). How many went;
        // -1: no repository, or not available.
        static std::int32_t RemoveItems(std::uintptr_t repository, std::int32_t prototypeId, std::int32_t amount);
        // A gun slot's window gives its part to a repository's (SetPart with none, then add-item):
        // the part's object id; -1 when the slot is empty, not a gun or gadget slot or the
        // repository has no room (the part stays on the slot).
        static std::int32_t TakeSlotPart(std::uintptr_t vehicle, const char* slotName, std::uintptr_t repository);
        // ... and the other way: the object (lying in repository) onto the empty slot.
        static bool PutSlotPart(std::uintptr_t vehicle, const char* slotName, std::uintptr_t repository,
                                std::int32_t objectId);
        // A gun slot's window takes the part another truck's slot window gives (the exchange
        // window's two trucks): the gun or gadget on from's fromSlot goes onto to's empty toSlot
        // (SetPart with none, then SetPart with it), the very object. False (logged) when there is
        // none, the slot holds a part or did not take it (then it is back on its slot).
        static bool MoveSlotPart(std::uintptr_t from, const char* fromSlot, std::uintptr_t to, const char* toSlot);
        // A gun slot's window takes a gun or gadget no window gives (one just made, e.g. of its
        // save, lying in no repository): onto vehicle's empty slotName (SetPart with it), the very
        // object. False (logged) when the slot holds a part, the part lies in a repository or the
        // slot did not take it.
        static bool PutLoosePart(std::uintptr_t vehicle, const char* slotName, std::uintptr_t part);
        // The cabin's gadgets ([vehicle] gadgets-head), up to capacity in slot order: each one's slot and object id;
        // how many (-1: not a vehicle).
        static std::int32_t GetGadgets(std::uintptr_t vehicle, std::int32_t* slots, std::int32_t* objectIds,
                                       std::int32_t capacity);
        // The cabin's gadgets' changes of the object partObjectId put on or taken off, as the vehicle's SetPart does
        // for a part entering (on) or leaving (off) one of its slots: each gadget's [gadget] apply-to-part. False: not
        // a vehicle, or no such object.
        static bool ApplyGadgetsToPart(std::uintptr_t vehicle, std::int32_t partObjectId, bool on);
        // A gadget slot's window gives its gadget, as GadgetWnd's GiveItem does (the vehicle's RemoveChild, the
        // gadget's slot -1), to the repository's first free place (0: to none, it lies loose). Its object id; -1
        // (logged) when the slot holds none or the repository has no room (then it is back in its slot).
        static std::int32_t TakeGadget(std::uintptr_t vehicle, std::int32_t slot, std::uintptr_t repository);
        // ... and the other way, as the slot's window takes one (its slot into the gadget, [vehicle] add-gadget):
        // the gadget lying in repository (0: in none) into the empty slot. False (logged) when it is no gadget
        // there, the slot holds one or the cabin's slot does not take it (then it is back where it lay).
        static bool PutGadget(std::uintptr_t vehicle, std::int32_t slot, std::uintptr_t repository, std::int32_t objectId);
        // An object out of the repository it lies in, as a window gives it (take-amount): that
        // repository; 0 when it lies in none or could not be taken.
        static std::uintptr_t TakeOut(std::int32_t objectId);
        // ... and into a repository, as a window takes it (item-desc-of-object, add-item: the
        // first free place). False when there is no room.
        static bool PutIn(std::uintptr_t repository, std::int32_t objectId);
        // Both: the object into another repository; false (logged) when it cannot (then it stays).
        static bool MoveObject(std::int32_t objectId, std::uintptr_t to);
        // An object lying in a repository whose parent is a chest becomes one of no chest, as a chest's release
        // ([repository] release-chest) leaves an item it takes back. The take ([vehicle] take-from-ground) keeps the
        // parent id of what it moves into a trunk, and Repository::PutIntoChest boxes only the ground's items of no
        // chest or of a chest the ground lists: an item put down away from the chest it was taken from stays on the
        // ground, which the next fill-ground clears. False when it lies in no repository or its parent is no chest.
        static bool ForgetChest(std::int32_t objectId);
        // The object out of its repository and the replacement (lying in none) into it in its stead; false (logged)
        // when the object lies in none or the replacement does not fit (then the object is back).
        static bool ReplaceObject(std::int32_t objectId, std::int32_t replacementId);

        // A slot's window's SetObject: [complex-physic-obj] take-off-part-function on slotName
        // (part 0: taken off).
        static void SetSlotPart(std::uintptr_t vehicle, const char* slotName, std::uintptr_t part);
        // A slot whose window takes and gives parts: not the cabin's or basket's (the workshop's
        // exchange: their ItemWnd's Remove refuses them).
        static bool IsTradedSlot(const char* slotName);
        // A part such a slot holds: a VehiclePart but no chassis, cabin or basket (a gun, a gadget).
        static bool IsSlotItem(std::uintptr_t part);

    private:
        // bool __stdcall TakeAllFromChests(MotherPanel*), ret 0x4
        static std::uint8_t __stdcall TakeAllHook(std::uintptr_t panel);

        // bool __thiscall GroundWnd::Show() / Hide()
        static std::uint8_t __fastcall WindowShowHook(std::uintptr_t window, std::uintptr_t unused);
        static std::uint8_t __fastcall WindowHideHook(std::uintptr_t window, std::uintptr_t unused);
        static void RaiseWindowEvent(std::uintptr_t window, EngineProtocolInventoryWindowState state);

        // int __thiscall (Wnd*)(void* data, int message), ret 0x8: the item windows' messages
        static std::int32_t __fastcall ItemWindowMessageHook(std::uintptr_t window, std::uintptr_t unused,
                                                             std::uintptr_t data, std::int32_t message);
        static void RaiseItemDragged(std::uintptr_t data, EngineProtocolWorkshopServiceStage stage);
        static bool IsShopWindow(std::uintptr_t window);
        // bool __stdcall BuyWare(ShopWnd*, int prototypeId), ret 0x8
        static std::uint8_t __stdcall BuyWareHook(std::uintptr_t window, std::int32_t prototypeId);
        using BuyWareFunction = std::uint8_t(__stdcall*)(std::uintptr_t window, std::int32_t prototypeId);
        static inline BuyWareFunction originalBuyWare = nullptr;
        using ItemWindowMessageFunction = std::int32_t(__fastcall*)(std::uintptr_t window, std::uintptr_t unused,
                                                                    std::uintptr_t data, std::int32_t message);
        static inline ItemWindowMessageFunction originalItemWindowMessage = nullptr;

        using WindowFunction = std::uint8_t(__fastcall*)(std::uintptr_t window, std::uintptr_t unused);
        static inline WindowFunction originalWindowShow = nullptr;
        static inline WindowFunction originalWindowHide = nullptr;

        using TakeAllFunction = std::uint8_t(__stdcall*)(std::uintptr_t panel);
        static inline TakeAllFunction originalTakeAll = nullptr;
        // the inventory window's ground (GroundWnd) between its Show and Hide, while the UI manager still has it
        // (0: none)
        static std::uintptr_t GetShownWindow();
        static inline std::uintptr_t shownWindow = 0; // the ground window between its Show and Hide
        static inline bool openingWindow = false;    // OpenWindow: the take is left out
    };
}
