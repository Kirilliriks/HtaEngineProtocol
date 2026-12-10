// Inventory.cpp

#include "engine/Inventory.h"
#include "stringm3d.h"
#include "truxx/Server/Objects/Workshop.h"
#include "truxx/game/uiWindows/CharWindows/ItemDragMessage.h"
#include "truxx/game/uiWindows/CharWindows/RepositoryWnd.h"
#include "truxx/game/uiWindows/CommonWindows/ContextModelWnd.h"

#include "stdvector.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/PhysicBodies/VehiclePart.h"
#include "truxx/Server/Objects/Base/ComplexPhysicObj.h"
#include "truxx/engine/impulses/gameimpulse.h"
#include "truxx/game/uiWindows/CharWindows/GroundWnd.h"
#include "truxx/game/uiWindows/CharWindows/InventoryWnd.h"
#include "truxx/Server/Objects/Base/Health.h"
#include "truxx/Server/Objects/Chest.h"
#include "truxx/Server/ItemDesc.h"
#include "engine/ApplicationHooks.h"
#include "engine/GameMemory.h"
#include "truxx/Server/Objects/Base/PrototypeManager.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/game/CMiracle3d.h"
#include "truxx/Server/GeomRepository.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/Server/Objects/Gadget.h"
#include "truxx/Server/Objects/GadgetNode.h"
#include "engine/ObjContainerHooks.h"
#include "engine/UserInterface.h"
#include "engine/WorkshopService.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "objects/EngineString.h"
#include "objects/EngineWindow.h"

#include <algorithm>
#include <array>
#include <string_view>

namespace
{
    // bool __thiscall MotherPanel::OnCommand(int, int command), ret 0x8
    using PanelCommandFunction = std::uint8_t(__fastcall*)(std::uintptr_t panel, std::uintptr_t unused, std::int32_t,
                                                           std::int32_t command);

    constexpr std::int32_t TakeCommand = 2;  // the HUD's "take": take-all, or the inventory window
    // the UI manager's names of the level's inventory windows, data\if\dialogs\uiwindows.xml: the ground's
    // (GroundWnd, whose Show and Hide are patched) and the truck's (InventoryWnd: the slots and the trunk; the
    // workshop's own in a town). The interface made again at a level's start deletes the ones before, so a window
    // kept from before is checked against these.
    constexpr const char* GroundWindowName = "IW_WND_GROUND";
    constexpr std::array<const char*, 2> TruckWindowNames{"IW_WND_PLAYER_INVENTORY", "IW_WND_WORKSHOP_INVENTORY"};

    std::uintptr_t GetWindowByName(const char* name)
    {
        const int windowId = Engine::UserInterface::GetWindowId(name);
        return windowId >= 0 ? Engine::UserInterface::GetWindow(windowId) : 0;
    }
    constexpr std::int32_t ObjectItemKind = 1;  // ItemDesc: an item object (else a stack of wares)

    // Whether the repository lists an object that Remove ran on and the deletion pass has not deleted yet. The
    // pass runs in the server's update ([objects] delete-removed-objects); a window that shows such an object
    // past it reads a deleted one.
    bool ListsRemovedObject(std::uintptr_t repository)
    {
        const hta::GeomRepository& game = *hta::GeomRepository::At(repository);
        const auto begin = reinterpret_cast<std::uintptr_t>(game.itemsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(game.itemsEnd);
        for (std::uintptr_t item = begin; begin != 0 && item + hta::ItemDesc::Size <= end; item += hta::ItemDesc::Size)
        {
            const hta::ItemDesc& entry = *hta::ItemDesc::At(item);
            const EngineObject* const object = entry.kind == ObjectItemKind ? EngineObject::Find(entry.objectId) : nullptr;
            if (object != nullptr && object->IsRemoved())
            {
                return true;
            }
        }
        return false;
    }

    inline EngineClassName RepositoryWindow{"RepositoryWnd"};
    inline EngineClassName RepositoryItemWindow{"RepositoryItemWnd"};
    inline EngineClassName ContextModelWindow{"ContextModelWnd"};
    inline EngineClassName WareWindow{"WareWnd"};
    inline EngineClassName Cabin{"Cabin"};
    inline EngineClassName Basket{"Basket"};

    // the window's moves ([repository], [complex-physic-obj] take-off-part-function)
    // void __thiscall Repository::PutIntoChest(const Vector3* position), ret 0x4
    using PutIntoChestFunction = void(__fastcall*)(std::uintptr_t repository, std::uintptr_t unused,
                                                   const float* position);

    constexpr std::int32_t MaximumGroundChests = 256;
    constexpr std::size_t MaximumWindows = 20000;  // a walk of the interface's windows stops there
    constexpr std::size_t MaximumAncestors = 8;  // an object, its parent, ... (a vehicle's gun: 2, of a CompoundGun: 3)
    constexpr std::int32_t MaximumMoves = 4096;  // items taken one by one (objects)

    // an item record of the engine's, filled by the engine (ItemDesc has no constructor of its own here)
    struct ItemDescBuffer
    {
        alignas(std::int32_t) std::array<std::byte, hta::ItemDesc::Size> bytes{};
        hta::ItemDesc& Get() { return *hta::ItemDesc::At(reinterpret_cast<std::uintptr_t>(bytes.data())); }
    };

    // an object (in no repository) into the repository, at its first free place
    bool AddObject(std::uintptr_t repository, std::int32_t objectId)
    {
        ItemDescBuffer item;
        item.Get().Construct(objectId);
        return hta::GeomRepository::At(repository)->AddItem(&item.Get(), 0);
    }

    // the gadget in the vehicle's slot (null: none)
    hta::Gadget* FindGadget(std::uintptr_t vehicle, std::int32_t slot)
    {
        hta::GadgetNode* const node = hta::FindNodeIf(hta::Vehicle::At(vehicle)->gadgetsHead, hta::MaximumParts,
                                                      [slot](const hta::GadgetNode& node) { return node.slot == slot; });
        return node != nullptr ? node->object : nullptr;
    }

    // the object out of the repository it lies in (the object stays)
    bool TakeObject(std::uintptr_t repository, std::int32_t objectId)
    {
        hta::GeomRepository& game = *hta::GeomRepository::At(repository);
        const std::int32_t index = game.FindObjectItem(objectId);
        return index >= 0 && game.TakeAmount(index, 1);
    }

    // The index of an item of that prototype in the repository (an object's by its object), and a
    // copy of it; -1 when it has none.
    std::int32_t FindPrototypeItem(std::uintptr_t repository, std::int32_t prototypeId, ItemDescBuffer& copy)
    {
        constexpr std::uint32_t size = hta::ItemDesc::Size;
        const auto begin = reinterpret_cast<std::uintptr_t>(hta::GeomRepository::At(repository)->itemsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(hta::GeomRepository::At(repository)->itemsEnd);
        if (begin == 0 || end < begin || (end - begin) % size != 0 || (end - begin) / size > MaximumMoves)
        {
            return -1;
        }
        for (std::uintptr_t item = begin; item < end; item += size)
        {
            const hta::ItemDesc& entry = *hta::ItemDesc::At(item);
            std::int32_t itemPrototypeId = entry.prototypeId;
            if (entry.kind == ObjectItemKind)
            {
                const EngineObject* const itemObject = EngineObject::Find(entry.objectId);
                itemPrototypeId = itemObject != nullptr ? itemObject->GetPrototypeId() : -1;
            }
            else if (entry.count <= 0)
            {
                continue;
            }
            if (itemPrototypeId == prototypeId)
            {
                std::copy_n(reinterpret_cast<const std::byte*>(item), size, copy.bytes.data());
                return static_cast<std::int32_t>((item - begin) / size);
            }
        }
        return -1;
    }

    // Every window of the interface of that class (the shown ones and their children), collected before the caller
    // changes any: a change may delete windows of the tree.
    std::vector<std::uintptr_t> FindWindows(const EngineClassName& className)
    {
        std::vector<std::uintptr_t> found;
        const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        if (application == nullptr)
        {
            return found;
        }
        std::vector<std::uintptr_t> pending;
        const hta::Wnd& root = *hta::Wnd::At(reinterpret_cast<std::uintptr_t>(&application->rootWindow));
        for (const hta::Wnd* child = root.firstChild; child != nullptr; child = child->nextSibling)
        {
            pending.push_back(child->Address());
        }
        for (std::size_t visited = 0; !pending.empty() && visited < MaximumWindows; ++visited)
        {
            const std::uintptr_t window = pending.back();
            pending.pop_back();
            for (const hta::Wnd* child = hta::Wnd::At(window)->firstChild; child != nullptr; child = child->nextSibling)
            {
                pending.push_back(child->Address());
            }
            if (EngineObject::At(window)->IsKindOf(className))
            {
                found.push_back(window);
            }
        }
        return found;
    }
}

namespace Engine
{
    bool Inventory::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.takeAllFromChests, &TakeAllHook, originalTakeAll,
                                    errorMessage);
    }

    bool Inventory::InstallWindow(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.inventoryWindowShow, &WindowShowHook, originalWindowShow, errorMessage) &&
               CodePatcher::Install(hooks.inventoryWindowHide, &WindowHideHook, originalWindowHide, errorMessage);
    }

    bool Inventory::InstallItemDrag(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.itemWindowMessage, &ItemWindowMessageHook, originalItemWindowMessage,
                                    errorMessage) &&
               CodePatcher::Install(hooks.shopBuyWare, &BuyWareHook, originalBuyWare, errorMessage);
    }

    float Inventory::GetItemCondition(std::uintptr_t item)
    {
        hta::Health* const health = item != 0 ? hta::Obj::At(item)->GetItemHealth() : nullptr;
        return health != nullptr ? std::clamp(health->GetShare(), 0.0f, 1.0f) : 1.0f;
    }

    // a town shop's window: its repository window, or one of its items (the engine's GiveItem of
    // a RepositoryItemWnd always buys)
    bool Inventory::IsShopWindow(std::uintptr_t window)
    {
        if (window == 0)
        {
            return false;
        }
        const Protocol::Inventory& data = Protocol::Get().inventory;
        const EngineObject* const object = EngineObject::At(window);
        if (object->IsKindOf(RepositoryWindow))
        {
            return hta::RepositoryWnd::At(window)->kind == static_cast<std::int32_t>(data.repositoryWindowShopKind);
        }
        return object->IsKindOf(RepositoryItemWindow);
    }

    void Inventory::RaiseItemDragged(std::uintptr_t data, EngineProtocolWorkshopServiceStage stage)
    {
        const Protocol::Inventory& inventory = Protocol::Get().inventory;
        const hta::ItemDesc& item = *hta::ItemDesc::At(data + inventory.dragMessageItem);
        EngineProtocolItemDraggedEvent event{stage, -1, -1, 0, EngineProtocolItemTrade_None, 1.0f};
        if (item.kind == ObjectItemKind)
        {
            event.itemObjectId = item.objectId;
            event.count = 1;
            const std::uintptr_t object =
                event.itemObjectId >= 0 ? ObjContainerHooks::FindObject(event.itemObjectId) : 0;
            if (object != 0)
            {
                event.prototypeId = EngineObject::At(object)->GetPrototypeId();
                event.condition = GetItemCondition(object);
            }
        }
        else
        {
            event.prototypeId = item.prototypeId;
            event.count = item.count;
        }
        const auto source = reinterpret_cast<std::uintptr_t>(hta::ItemDragMessage::At(data)->source);
        const auto destination = reinterpret_cast<std::uintptr_t>(hta::ItemDragMessage::At(data)->destination);
        if (IsShopWindow(source))
        {
            event.trade = EngineProtocolItemTrade_PlayerBuys;
        }
        else if (IsShopWindow(destination) || (destination != 0 && EngineObject::At(destination)->IsKindOf(WareWindow)))
        {
            event.trade = EngineProtocolItemTrade_PlayerSells;
        }
        EventDispatcher::Dispatch(EngineProtocolEvent_ItemDragged, &event);
    }

    // the window an item is dragged out of gives it (and sends it on to the destination) on
    // item-give-message, when the message's source is the window itself ([hooks] item-window-message)
    std::int32_t __fastcall Inventory::ItemWindowMessageHook(std::uintptr_t window, std::uintptr_t unused,
                                                             std::uintptr_t data, std::int32_t message)
    {
        const Protocol::Inventory& inventory = Protocol::Get().inventory;
        const bool giving = message == static_cast<std::int32_t>(inventory.itemGiveMessage) && data != 0 &&
                            reinterpret_cast<std::uintptr_t>(hta::ItemDragMessage::At(data)->source) == window &&
                            EventDispatcher::HasListeners(EngineProtocolEvent_ItemDragged);
        if (giving)
        {
            RaiseItemDragged(data, EngineProtocolWorkshopServiceStage_Before);
        }
        const std::int32_t result = originalItemWindowMessage(window, unused, data, message);
        if (giving)
        {
            RaiseItemDragged(data, EngineProtocolWorkshopServiceStage_After);
        }
        return result;
    }

    // the ware is made into the truck's trunk and paid for (or not: no such ware, out of stock,
    // too little money)
    std::uint8_t __stdcall Inventory::BuyWareHook(std::uintptr_t window, std::int32_t prototypeId)
    {
        const bool raise = prototypeId >= 0 && EventDispatcher::HasListeners(EngineProtocolEvent_ItemDragged);
        EngineProtocolItemDraggedEvent event{EngineProtocolWorkshopServiceStage_Before, -1, prototypeId, 1,
                                             EngineProtocolItemTrade_PlayerBuys, 1.0f};
        if (raise)
        {
            EventDispatcher::Dispatch(EngineProtocolEvent_ItemDragged, &event);
        }
        const std::uint8_t result = originalBuyWare(window, prototypeId);
        if (raise)
        {
            event.stage = EngineProtocolWorkshopServiceStage_After;
            EventDispatcher::Dispatch(EngineProtocolEvent_ItemDragged, &event);
        }
        return result;
    }

    void Inventory::RaiseWindowEvent(std::uintptr_t window, EngineProtocolInventoryWindowState state)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_InventoryWindow))
        {
            return;
        }
        EngineProtocolInventoryWindowEvent event{reinterpret_cast<void*>(window), hta::GroundWnd::At(window)->vehicleId, state};
        EventDispatcher::Dispatch(EngineProtocolEvent_InventoryWindow, &event);
    }

    std::uint8_t __fastcall Inventory::WindowShowHook(std::uintptr_t window, std::uintptr_t unused)
    {
        const std::uint8_t result = originalWindowShow(window, unused);
        shownWindow = window;
        RaiseWindowEvent(window, EngineProtocolInventoryWindowState_Opened);
        return result;
    }

    std::uint8_t __fastcall Inventory::WindowHideHook(std::uintptr_t window, std::uintptr_t unused)
    {
        RaiseWindowEvent(window, EngineProtocolInventoryWindowState_Closing);
        const std::uint8_t result = originalWindowHide(window, unused);
        if (shownWindow == window)
        {
            shownWindow = 0;
        }
        RaiseWindowEvent(window, EngineProtocolInventoryWindowState_Closed);
        return result;
    }

    std::uint8_t __stdcall Inventory::TakeAllHook(std::uintptr_t panel)
    {
        if (openingWindow)
        {
            return 0;  // nothing taken: the panel opens the inventory window
        }
        if (EventDispatcher::HasListeners(EngineProtocolEvent_PlayerTakeChests))
        {
            EngineProtocolPlayerTakeChestsEvent event{reinterpret_cast<void*>(panel)};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_PlayerTakeChests, &event) == EngineProtocolEventResult_Block)
            {
                return 1;  // as if taken: no window
            }
        }
        return originalTakeAll(panel);
    }

    std::int32_t Inventory::TakeFromChests(std::uintptr_t vehicle, std::int32_t* groundCount,
                                           std::vector<std::int32_t>* takenIds)
    {
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            return -1;
        }
        std::int32_t count = 0;
        alignas(4) std::byte takenBytes[hta::StdVector::Size]{};
        hta::StdVector& taken = *hta::StdVector::At(reinterpret_cast<std::uintptr_t>(takenBytes));
        hta::Vehicle::At(vehicle)->TakeFromGround(1, &count, &taken);
        const auto* const ids = reinterpret_cast<const std::int32_t*>(taken.first);
        const auto takenCount =
            ids != nullptr ? static_cast<std::int32_t>(reinterpret_cast<const std::int32_t*>(taken.last) - ids) : 0;
        if (takenIds != nullptr)
        {
            takenIds->assign(ids, ids + takenCount);
        }
        taken.FreeInts();
        if (groundCount != nullptr)
        {
            *groundCount = count;
        }
        return takenCount;
    }

    // As take-all-from-chests shows a taken item: the fading list's message with the item's shown name as its
    // text, here its prototype's (the item's affixes are not in it).
    bool Inventory::ShowItemPickupMessage(std::int32_t prototypeId)
    {
        const Protocol& data = Protocol::Get();
        hta::PrototypeManager* const manager = hta::PrototypeManager::Instance();
        if (hta::CMiracle3d::Instance() == nullptr || manager == nullptr || data.inventory.fadingMessageRequest == 0 ||
            ObjContainerHooks::GetPrototype(prototypeId) == 0)
        {
            return false;
        }
        alignas(16) std::uint8_t name[64]{};
        manager->GetShownName(name, prototypeId);
        ApplicationHooks::Post(data.inventory.fadingMessageRequest,
                               static_cast<std::int32_t>(data.inventory.itemPickupFadingMessage), 0, name);
        GameMemory::FreeString(name);
        return true;
    }

    // As take-all-from-chests shows a full trunk: GameImpulse makes the text and the data (the inventory key).
    bool Inventory::ShowItemsLeftMessage()
    {
        const Protocol& data = Protocol::Get();
        const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        hta::GameImpulse* const impulses = application != nullptr ? application->gameImpulse : nullptr;
        if (impulses == nullptr || data.inventory.fadingMessageRequest == 0)
        {
            return false;
        }
        alignas(16) std::uint8_t text[64]{};
        const void* const keyText = impulses->GetKeyText(text, static_cast<std::int32_t>(data.inventory.itemsLeftImpulse));
        ApplicationHooks::Post(data.inventory.fadingMessageRequest,
                               static_cast<std::int32_t>(data.inventory.itemsLeftFadingMessage), 0,
                               keyText != nullptr ? keyText : text);
        GameMemory::FreeString(text);
        return true;
    }

    // The take's patch leaves the take out (openingWindow): without it the command would take the chests.
    bool Inventory::OpenWindow()
    {
        const Protocol::Inventory& data = Protocol::Get().inventory;
        const std::uintptr_t panel = GetWindowByName(EngineWindows::MotherPanelName);
        if (originalTakeAll == nullptr || panel == 0 || data.motherPanelCommand == 0 ||
            EngineMemory::Read<std::uintptr_t>(panel) != data.motherPanelFunctionTable)
        {
            return false;
        }
        openingWindow = true;
        reinterpret_cast<PanelCommandFunction>(data.motherPanelCommand)(panel, 0, 0, TakeCommand);
        openingWindow = false;
        return true;
    }

    // The kept window is compared, never read, until the UI manager names it.
    std::uintptr_t Inventory::GetShownWindow()
    {
        if (shownWindow != 0 && GetWindowByName(GroundWindowName) != shownWindow)
        {
            shownWindow = 0;
        }
        return shownWindow;
    }

    std::int32_t Inventory::GetWindowVehicleId()
    {
        const std::uintptr_t window = GetShownWindow();
        return window != 0 ? hta::GroundWnd::At(window)->vehicleId : -1;
    }

    bool Inventory::IsDraggingItem()
    {
        return hta::DragDropItemsWnd::DragWindow() != nullptr;
    }

    bool Inventory::FillWindow()
    {
        const EngineObject* const vehicle = EngineObject::Find(GetWindowVehicleId());
        if (vehicle == nullptr || !vehicle->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("inventory window: not open, or it shows no vehicle");
            return false;
        }
        if (IsDraggingItem())
        {
            Log::Write("inventory window: not filled during a drag");
            return false;
        }
        if (ObjContainerHooks::HasRemovedObjects())
        {
            Log::Write("inventory window: not filled while removed objects wait for their deletion");
            return false;
        }
        const auto ground = reinterpret_cast<std::uintptr_t>(hta::Vehicle::At(vehicle->GetAddress())->groundRepository);
        if (ground == 0 || reinterpret_cast<std::uintptr_t>(hta::GeomRepository::At(ground)->itemsBegin) !=
                               reinterpret_cast<std::uintptr_t>(hta::GeomRepository::At(ground)->itemsEnd))
        {
            Log::Write("inventory window: object {} has no ground, or it is not empty", vehicle->GetId());
            return false;
        }
        hta::GroundWnd::Fill(hta::GroundWnd::At(GetShownWindow()));
        return true;
    }

    bool Inventory::RefreshRepositoryViews(std::uintptr_t repository)
    {
        if (repository == 0)
        {
            return true;
        }
        if (IsDraggingItem())
        {
            return false;  // the dragged item's window refers to a cell of them
        }
        // as a shop page gives a view its storage; making a view's cells anew deletes windows of the tree
        for (const std::uintptr_t window : FindWindows(RepositoryWindow))
        {
            hta::RepositoryWnd* const view = hta::RepositoryWnd::At(window);
            if (reinterpret_cast<std::uintptr_t>(view->repository) == repository)
            {
                view->SetRepository(hta::GeomRepository::At(repository), view->kind);
            }
        }
        return true;
    }

    void Inventory::ForgetItemViews(std::uintptr_t object)
    {
        // a view draws nodes only of a Vehicle, a Gun or a CompoundGun ([context-model-window] show), which are
        // made of vehicle parts and wheels: no other object's deletion leaves it a freed node
        if (object == 0 ||
            !(EngineObject::At(object)->IsKindOf(EngineClasses::VehiclePart) ||
              EngineObject::At(object)->IsKindOf(EngineClasses::Wheel) ||
              EngineObject::At(object)->IsKindOf(EngineClasses::Vehicle)))
        {
            return;
        }
        // the object and the objects it is part of (a CompoundGun's gun, a vehicle's part): a view of any of
        // them draws the object's nodes
        std::array<std::int32_t, MaximumAncestors> ids{};
        std::size_t idCount = 0;
        for (std::uintptr_t current = object; current != 0 && idCount < ids.size();
             current = ObjContainerHooks::FindObject(EngineObject::At(current)->GetParentId()))
        {
            ids[idCount++] = EngineObject::At(current)->GetId();
        }
        // Only the model is dropped, not the game's whole hide (hide-object as well): that one removes an object the
        // view made for itself, a removal this deletion pass would have to take in while it runs. Such an object
        // goes with the view's next show or hide.
        for (const std::uintptr_t window : FindWindows(ContextModelWindow))
        {
            hta::ContextModelWnd* const view = hta::ContextModelWnd::At(window);
            if (std::find(ids.begin(), ids.begin() + idCount, view->shownObject) != ids.begin() + idCount)
            {
                Log::Write("inventory: the item view of object {} dropped its model before the object's deletion",
                           view->shownObject);
                hta::ContextModelWnd::RemoveModel(view);
            }
        }
    }

    bool Inventory::RefreshTruckWindows(std::uintptr_t vehicle)
    {
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("inventory window: no vehicle to show again");
            return true;
        }
        if (IsDraggingItem())
        {
            return false;  // the dragged item's window refers to a cell of them
        }
        const std::uintptr_t functionTable = Protocol::Get().inventory.truckWindowFunctionTable;
        const std::int32_t vehicleId = EngineObject::At(vehicle)->GetId();
        for (const char* const name : TruckWindowNames)
        {
            const std::uintptr_t window = GetWindowByName(name);
            if (window == 0 || functionTable == 0 || EngineMemory::Read<std::uintptr_t>(window) != functionTable)
            {
                continue;
            }
            // as the window does when the player's truck changes; nothing while it is closed
            hta::InventoryWnd& game = *hta::InventoryWnd::At(window);
            if (game.vehicleId == vehicleId)
            {
                game.SetVehicle(vehicleId);
            }
        }
        return true;
    }
    bool Inventory::IsTradedSlot(const char* slotName)
    {
        if (slotName == nullptr || slotName[0] == '\0')
        {
            return false;
        }
        for (const hta::String* const name : {&hta::Workshop::CabinSlotName(), &hta::Workshop::BasketSlotName()})
        {
            const char* const text = name->text;
            if (text != nullptr && std::string_view(text) == slotName)
            {
                return false;
            }
        }
        return true;
    }

    bool Inventory::IsSlotItem(std::uintptr_t part)
    {
        if (part == 0)
        {
            return false;
        }
        const EngineObject* const object = EngineObject::At(part);
        return object->IsKindOf(EngineClasses::VehiclePart) && !object->IsKindOf(EngineClasses::Chassis) &&
               !object->IsKindOf(Cabin) && !object->IsKindOf(Basket);
    }

    void Inventory::SetSlotPart(std::uintptr_t vehicle, const char* slotName, std::uintptr_t part)
    {
        const EngineStringArgument name{slotName};
        hta::ComplexPhysicObj::At(vehicle)->SetPart(&name, hta::VehiclePart::At(part), 0);
    }

    std::int32_t Inventory::OpenGround(std::uintptr_t vehicle, const std::int32_t* chestIds, std::int32_t count)
    {
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) || count < 0 ||
            count > MaximumGroundChests || (count > 0 && chestIds == nullptr))
        {
            Log::Write("inventory ground: no vehicle or chests");
            return -1;
        }
        const auto ground = reinterpret_cast<std::uintptr_t>(hta::Vehicle::At(vehicle)->groundRepository);
        if (ground == 0)
        {
            Log::Write("inventory ground: object {} has no ground", EngineObject::At(vehicle)->GetId());
            return -1;
        }
        std::int32_t opened = 0;
        for (std::int32_t index = 0; index < count; ++index)
        {
            EngineObject* const chest = EngineObject::Find(chestIds[index]);
            if (chest != nullptr && chest->IsKindOf(EngineClasses::Chest) &&
                hta::GeomRepository::At(ground)->AddChest(hta::Chest::At(chest->GetAddress())))
            {
                ++opened;
            }
        }
        return opened;
    }

    bool Inventory::FillGround(std::uintptr_t vehicle)
    {
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("inventory ground: no vehicle to fill the ground of");
            return false;
        }
        const auto ground = reinterpret_cast<std::uintptr_t>(hta::Vehicle::At(vehicle)->groundRepository);
        if (ground == 0 || reinterpret_cast<std::uintptr_t>(hta::GeomRepository::At(ground)->itemsBegin) !=
                               reinterpret_cast<std::uintptr_t>(hta::GeomRepository::At(ground)->itemsEnd))
        {
            Log::Write("inventory ground: object {} has no ground, or it is not empty", EngineObject::At(vehicle)->GetId());
            return false;
        }
        hta::Vehicle::At(vehicle)->FillGround();
        // Objects removed elsewhere (a fight's shells, every frame) wait for the deletion pass too: only one in the
        // chests it filled from matters, and the ground goes back to them as it was.
        if (ListsRemovedObject(ground))
        {
            Log::Write("inventory ground: object {}'s chests hold a removed object (not deleted yet): not filled",
                       EngineObject::At(vehicle)->GetId());
            CloseGround(vehicle);
            return false;
        }
        return true;
    }

    bool Inventory::CloseGround(std::uintptr_t vehicle)
    {
        const Protocol& game = Protocol::Get();
        if (game.hooks.repositoryPutIntoChest.address == 0)
        {
            Log::Write("inventory ground: not available in this game build");
            return false;
        }
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            Log::Write("inventory ground: no vehicle");
            return false;
        }
        const auto ground = reinterpret_cast<std::uintptr_t>(hta::Vehicle::At(vehicle)->groundRepository);
        if (ground == 0)
        {
            Log::Write("inventory ground: object {} has no ground", EngineObject::At(vehicle)->GetId());
            return false;
        }
        // as GroundWnd::Hide: at the truck's position (the patched function: RepositoryOverflow)
        alignas(16) float position[4] = {};
        const float* const at = hta::PhysicObj::At(vehicle)->GetPosition(position);
        reinterpret_cast<PutIntoChestFunction>(game.hooks.repositoryPutIntoChest.address)(ground, 0,
                                                                                          at != nullptr ? at : position);
        // The window's Hide does this after its views are gone; here the window may stay open (the ground closed under
        // it, to be filled again). Its ground view is given the ground again, empty now, as Fill gives it the filled
        // one, so no cell of it names an item that went back into a chest: such an item may be removed there, and a
        // cell's draw reads its item's name without checking that the object still exists.
        if (GetWindowVehicleId() == EngineObject::At(vehicle)->GetId())
        {
            hta::RepositoryWnd* const view = hta::GroundWnd::At(GetShownWindow())->groundView;
            if (view != nullptr)
            {
                view->SetRepository(hta::GeomRepository::At(ground), view->kind);
            }
        }
        return true;
    }

    std::int32_t Inventory::RemoveItems(std::uintptr_t repository, std::int32_t prototypeId, std::int32_t amount)
    {
        // the patched function: an object it takes out is removed (RepositoryHooks::InstallItemCleanup)
        const std::uintptr_t removeItems = Protocol::Get().hooks.repositoryRemoveItems.address;
        if (removeItems == 0 || repository == 0 || prototypeId < 0 || amount < 0)
        {
            Log::Write("inventory removal: no repository or prototype, or not available in this game build");
            return -1;
        }
        using RemoveItemsFunction = std::int32_t(__fastcall*)(std::uintptr_t repository, std::uintptr_t unused,
                                                               std::int32_t prototypeId, std::int32_t amount);
        return reinterpret_cast<RemoveItemsFunction>(removeItems)(repository, 0, prototypeId, amount);
    }

    std::int32_t Inventory::MoveItems(std::uintptr_t from, std::uintptr_t to, std::int32_t prototypeId,
                                      std::int32_t amount)
    {
        if (from == 0 || to == 0 || from == to || prototypeId < 0 || amount < 0)
        {
            Log::Write("inventory moves: no repositories or prototype");
            return -1;
        }
        std::int32_t moved = 0;
        for (std::int32_t step = 0; moved < amount && step < MaximumMoves; ++step)
        {
            ItemDescBuffer copy;
            const std::int32_t index = FindPrototypeItem(from, prototypeId, copy);
            if (index < 0)
            {
                break;
            }
            hta::ItemDesc& item = copy.Get();
            if (item.kind == ObjectItemKind)
            {
                // the repository window gives the object, the other one takes it
                const std::int32_t objectId = item.objectId;
                if (!hta::GeomRepository::At(from)->TakeAmount(index, 1))
                {
                    break;
                }
                if (!AddObject(to, objectId))
                {
                    AddObject(from, objectId);  // no room: back where it was
                    break;
                }
                ++moved;
                continue;
            }
            // a stack of wares: as much of it as is still to go
            const std::int32_t count = std::min(amount - moved, item.count);
            item.count = count;
            item.place[0] = -1;
            item.place[1] = -1;
            if (!hta::GeomRepository::At(from)->TakeAmount(index, count))
            {
                break;
            }
            if (!hta::GeomRepository::At(to)->AddItem(&item, 0))
            {
                hta::GeomRepository::At(from)->AddItem(&item, 0);  // back
                break;
            }
            moved += count;
        }
        return moved;
    }

    std::uintptr_t Inventory::TakeOut(std::int32_t objectId)
    {
        EngineObject* const object = EngineObject::Find(objectId);
        const std::uintptr_t repository =
            object != nullptr ? reinterpret_cast<std::uintptr_t>(object->GetParentRepository()) : 0;
        return repository != 0 && TakeObject(repository, objectId) ? repository : 0;
    }

    bool Inventory::PutIn(std::uintptr_t repository, std::int32_t objectId)
    {
        if (repository == 0 || EngineObject::Find(objectId) == nullptr)
        {
            return false;
        }
        return AddObject(repository, objectId);
    }

    bool Inventory::MoveObject(std::int32_t objectId, std::uintptr_t to)
    {
        if (to == 0)
        {
            Log::Write("inventory moves: no repository for object {}", objectId);
            return false;
        }
        const std::uintptr_t from = TakeOut(objectId);
        if (from == 0)
        {
            Log::Write("inventory moves: object {} lies in no repository", objectId);
            return false;
        }
        if (!PutIn(to, objectId))
        {
            Log::Write("inventory moves: no room for object {}", objectId);
            PutIn(from, objectId);  // back where it was
            return false;
        }
        return true;
    }

    bool Inventory::ForgetChest(std::int32_t objectId)
    {
        EngineObject* const object = EngineObject::Find(objectId);
        hta::Obj* const game = object != nullptr ? hta::Obj::At(object->GetAddress()) : nullptr;
        const EngineObject* const parent = game != nullptr ? EngineObject::Find(game->parentId) : nullptr;
        if (parent == nullptr || !parent->IsKindOf(EngineClasses::Chest) || object->GetParentRepository() == nullptr)
        {
            return false;
        }
        game->parentId = -1;  // as release-chest writes it: the item is no child of the chest, only its id named it
        return true;
    }

    bool Inventory::ReplaceObject(std::int32_t objectId, std::int32_t replacementId)
    {
        const std::uintptr_t repository = TakeOut(objectId);
        if (repository == 0)
        {
            Log::Write("inventory moves: object {} lies in no repository", objectId);
            return false;
        }
        if (!PutIn(repository, replacementId))
        {
            Log::Write("inventory moves: no room for object {} in place of object {}", replacementId, objectId);
            PutIn(repository, objectId);  // back where it was
            return false;
        }
        return true;
    }

    std::int32_t Inventory::TakeSlotPart(std::uintptr_t vehicle, const char* slotName, std::uintptr_t repository)
    {
        if (vehicle == 0 || repository == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) ||
            !IsTradedSlot(slotName))
        {
            Log::Write("inventory slot moves: no truck or repository, or not a gun or gadget slot");
            return -1;
        }
        const std::uintptr_t part = WorkshopService::GetPart(vehicle, slotName);
        if (!IsSlotItem(part))
        {
            Log::Write("inventory slot moves: slot '{}' of object {} holds no gun or gadget", slotName,
                       EngineObject::At(vehicle)->GetId());
            return -1;
        }
        const std::int32_t partId = EngineObject::At(part)->GetId();
        SetSlotPart(vehicle, slotName, 0);
        if (WorkshopService::GetPart(vehicle, slotName) != 0)
        {
            Log::Write("inventory slot moves: slot '{}' of object {} kept object {}", slotName,
                       EngineObject::At(vehicle)->GetId(), partId);
            return -1;
        }
        if (!AddObject(repository, partId))
        {
            Log::Write("inventory slot moves: no room for object {}", partId);
            SetSlotPart(vehicle, slotName, part);
            return -1;
        }
        return partId;
    }

    bool Inventory::PutLoosePart(std::uintptr_t vehicle, const char* slotName, std::uintptr_t part)
    {
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) || !IsTradedSlot(slotName) ||
            !IsSlotItem(part))
        {
            Log::Write("inventory slot part: no truck, gun or gadget, or not a slot of one");
            return false;
        }
        const std::int32_t partId = EngineObject::At(part)->GetId();
        if (hta::Obj::At(part)->parentRepository != nullptr)
        {
            Log::Write("inventory slot part: object {} lies in a repository (a window gives it)", partId);
            return false;
        }
        if (WorkshopService::GetPart(vehicle, slotName) != 0)
        {
            Log::Write("inventory slot part: slot '{}' of object {} holds a part already", slotName,
                       EngineObject::At(vehicle)->GetId());
            return false;
        }
        SetSlotPart(vehicle, slotName, part);
        if (WorkshopService::GetPart(vehicle, slotName) != part)
        {
            Log::Write("inventory slot part: slot '{}' of object {} did not take object {}", slotName,
                       EngineObject::At(vehicle)->GetId(), partId);
            return false;
        }
        return true;
    }

    bool Inventory::MoveSlotPart(std::uintptr_t from, const char* fromSlot, std::uintptr_t to, const char* toSlot)
    {
        if (from == 0 || to == 0 || from == to || !EngineObject::At(from)->IsKindOf(EngineClasses::Vehicle) ||
            !EngineObject::At(to)->IsKindOf(EngineClasses::Vehicle) || !IsTradedSlot(fromSlot) || !IsTradedSlot(toSlot))
        {
            Log::Write("inventory slot moves: no two trucks, or not gun or gadget slots");
            return false;
        }
        const std::uintptr_t part = WorkshopService::GetPart(from, fromSlot);
        if (!IsSlotItem(part))
        {
            Log::Write("inventory slot moves: slot '{}' of object {} holds no gun or gadget", fromSlot,
                       EngineObject::At(from)->GetId());
            return false;
        }
        if (WorkshopService::GetPart(to, toSlot) != 0)
        {
            Log::Write("inventory slot moves: slot '{}' of object {} holds a part already", toSlot,
                       EngineObject::At(to)->GetId());
            return false;
        }
        const std::int32_t partId = EngineObject::At(part)->GetId();
        SetSlotPart(from, fromSlot, 0);
        if (WorkshopService::GetPart(from, fromSlot) != 0)
        {
            Log::Write("inventory slot moves: slot '{}' of object {} kept object {}", fromSlot,
                       EngineObject::At(from)->GetId(), partId);
            return false;
        }
        SetSlotPart(to, toSlot, part);
        if (WorkshopService::GetPart(to, toSlot) != part)
        {
            Log::Write("inventory slot moves: slot '{}' of object {} did not take object {}", toSlot,
                       EngineObject::At(to)->GetId(), partId);
            SetSlotPart(from, fromSlot, part);  // back where it was
            return false;
        }
        return true;
    }

    bool Inventory::PutSlotPart(std::uintptr_t vehicle, const char* slotName, std::uintptr_t repository,
                                std::int32_t objectId)
    {
        EngineObject* const object = EngineObject::Find(objectId);
        const std::uintptr_t part = object != nullptr ? object->GetAddress() : 0;
        if (vehicle == 0 || repository == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) ||
            !IsTradedSlot(slotName) || !IsSlotItem(part) ||
            reinterpret_cast<std::uintptr_t>(hta::Obj::At(part)->parentRepository) != repository)
        {
            Log::Write("inventory slot moves: no truck, not a gun or gadget slot, or object {} is no gun or gadget "
                       "of that repository",
                       objectId);
            return false;
        }
        if (WorkshopService::GetPart(vehicle, slotName) != 0)
        {
            Log::Write("inventory slot moves: slot '{}' of object {} holds a part already", slotName,
                       EngineObject::At(vehicle)->GetId());
            return false;
        }
        if (!TakeObject(repository, objectId))
        {
            Log::Write("inventory slot moves: object {} could not be taken", objectId);
            return false;
        }
        SetSlotPart(vehicle, slotName, part);
        if (WorkshopService::GetPart(vehicle, slotName) != part)
        {
            Log::Write("inventory slot moves: slot '{}' of object {} did not take object {}", slotName,
                       EngineObject::At(vehicle)->GetId(), objectId);
            AddObject(repository, objectId);
            return false;
        }
        return true;
    }

    std::int32_t Inventory::GetGadgets(std::uintptr_t vehicle, std::int32_t* slots, std::int32_t* objectIds,
                                       std::int32_t capacity)
    {
        if (vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) || capacity < 0 ||
            (capacity > 0 && (slots == nullptr || objectIds == nullptr)))
        {
            return -1;
        }
        std::int32_t count = 0;
        hta::ForEachNode(hta::Vehicle::At(vehicle)->gadgetsHead, hta::MaximumParts, [&](const hta::GadgetNode& node) {
            if (node.object != nullptr && count < capacity)
            {
                slots[count] = node.slot;
                objectIds[count] = node.object->id;
                ++count;
            }
        });
        return count;
    }

    bool Inventory::ApplyGadgetsToPart(std::uintptr_t vehicle, std::int32_t partObjectId, bool on)
    {
        const std::uintptr_t part = partObjectId >= 0 ? ObjContainerHooks::FindObject(partObjectId) : 0;
        if (vehicle == 0 || part == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
        {
            return false;
        }
        hta::ForEachNode(hta::Vehicle::At(vehicle)->gadgetsHead, hta::MaximumParts, [&](const hta::GadgetNode& node) {
            if (node.object != nullptr)
            {
                node.object->ApplyToPart(hta::Obj::At(part), on ? 1 : 0);
            }
        });
        return true;
    }

    std::int32_t Inventory::TakeGadget(std::uintptr_t vehicle, std::int32_t slot, std::uintptr_t repository)
    {
        hta::Gadget* const gadget =
            vehicle != 0 && EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) ? FindGadget(vehicle, slot) : nullptr;
        if (gadget == nullptr)
        {
            Log::Write("inventory gadgets: no truck, or its gadget slot {} holds none", slot);
            return -1;
        }
        const std::int32_t gadgetId = gadget->id;
        hta::Vehicle::At(vehicle)->RemoveChild(gadget);
        if (FindGadget(vehicle, slot) != nullptr)
        {
            Log::Write("inventory gadgets: gadget slot {} of object {} kept object {}", slot, EngineObject::At(vehicle)->GetId(),
                       gadgetId);
            return -1;
        }
        gadget->slot = -1;
        if (repository != 0 && !AddObject(repository, gadgetId))
        {
            Log::Write("inventory gadgets: no room for object {}", gadgetId);
            gadget->slot = slot;
            hta::Vehicle::At(vehicle)->AddGadget(gadget);
            return -1;
        }
        return gadgetId;
    }

    bool Inventory::PutGadget(std::uintptr_t vehicle, std::int32_t slot, std::uintptr_t repository, std::int32_t objectId)
    {
        EngineObject* const object = EngineObject::Find(objectId);
        if (vehicle == 0 || slot < 0 || object == nullptr || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle) ||
            !object->IsKindOf(EngineClasses::Gadget) ||
            reinterpret_cast<std::uintptr_t>(hta::Obj::At(object->GetAddress())->parentRepository) != repository)
        {
            Log::Write("inventory gadgets: no truck, or object {} is no gadget lying there", objectId);
            return false;
        }
        if (FindGadget(vehicle, slot) != nullptr)
        {
            Log::Write("inventory gadgets: gadget slot {} of object {} holds one already", slot,
                       EngineObject::At(vehicle)->GetId());
            return false;
        }
        if (repository != 0 && !TakeObject(repository, objectId))
        {
            Log::Write("inventory gadgets: object {} could not be taken", objectId);
            return false;
        }
        hta::Gadget* const gadget = hta::Gadget::At(object->GetAddress());
        gadget->slot = slot;
        if (!hta::Vehicle::At(vehicle)->AddGadget(gadget))
        {
            Log::Write("inventory gadgets: the cabin of object {} has no gadget slot {} for object {}",
                       EngineObject::At(vehicle)->GetId(), slot, objectId);
            gadget->slot = -1;
            if (repository != 0)
            {
                AddObject(repository, objectId);
            }
            return false;
        }
        return true;
    }
}
