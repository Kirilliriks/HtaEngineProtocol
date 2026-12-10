// Protocol.cpp

#include "protocol/Protocol.h"
#include "tools/PathText.h"

#include "EngineTypes.h"
#include "memory/CodePatcher.h"
#include "logging/Log.h"

#include <toml++/toml.hpp>

#include <algorithm>
#include <charconv>
#include <format>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <vector>

namespace
{
    // Reads the values of one file; the first missing or wrong value stops it.
    constexpr std::size_t MinimumPatchedCodeSize = 5;  // a relative jump

    class FileReader
    {
    public:
        explicit FileReader(const toml::table& root) : root(root) {}

        const std::string& GetError() const { return error; }
        bool HasSection(std::string_view section) const { return root[section].is_table(); }

        // <key> = n, or { value = n, in = "section.key" } (in: the function whose instructions hold
        // it, for engine-protocol-analyzer)
        template <typename Number>
        void ReadNumber(std::string_view section, std::string_view key, Number& destination)
        {
            if (!error.empty())
            {
                return;
            }
            const toml::node_view node = root[section][key];
            const std::optional<std::int64_t> value =
                node.is_table() ? node["value"].value<std::int64_t>() : node.value<std::int64_t>();
            if (!value || (*value < 0 && !std::is_signed_v<Number>))
            {
                error = std::format("[{}] {} is missing or not a number", section, key);
                return;
            }
            destination = static_cast<Number>(*value);
        }

        // <key> = [n, n, ...]: at least one number
        template <typename Number>
        void ReadNumberList(std::string_view section, std::string_view key, std::vector<Number>& destination)
        {
            if (!error.empty())
            {
                return;
            }
            const toml::array* const values = root[section][key].as_array();
            if (values == nullptr || values->empty())
            {
                error = std::format("[{}] {} is missing or not a list of numbers", section, key);
                return;
            }
            destination.clear();
            for (const toml::node& node : *values)
            {
                const std::optional<std::int64_t> value = node.value<std::int64_t>();
                if (!value || *value < 0)
                {
                    error = std::format("[{}] {} is missing or not a list of numbers", section, key);
                    return;
                }
                destination.push_back(static_cast<Number>(*value));
            }
        }

        void ReadTextList(std::string_view section, std::string_view key, std::vector<std::string>& destination)
        {
            if (!error.empty())
            {
                return;
            }
            const toml::array* const values = root[section][key].as_array();
            if (values == nullptr || values->empty())
            {
                error = std::format("[{}] {} is missing or not a list of texts", section, key);
                return;
            }
            destination.clear();
            for (const toml::node& node : *values)
            {
                const std::optional<std::string> value = node.value<std::string>();
                if (!value || value->empty())
                {
                    error = std::format("[{}] {} is missing or not a list of texts", section, key);
                    return;
                }
                destination.push_back(*value);
            }
        }

        void ReadText(std::string_view section, std::string_view key, std::string& destination)
        {
            if (!error.empty())
            {
                return;
            }
            const std::optional<std::string> value = root[section][key].value<std::string>();
            if (!value || value->empty())
            {
                error = std::format("[{}] {} is missing or not text", section, key);
                return;
            }
            destination = *value;
        }

        // Every number the engine types (engine-types) were compiled with must be this file's too: their layouts
        // and function table offsets are then those of the build the file maps.
        void CheckEngineTypes()
        {
            for (std::size_t index = 0; index < EngineTypes::entryCount && error.empty(); ++index)
            {
                const EngineTypes::Entry& entry = EngineTypes::entries[index];
                std::int64_t value = 0;
                ReadNumber(entry.section, entry.key, value);
                if (error.empty() && value != entry.value)
                {
                    error = std::format("[{}] {} is 0x{:X}; the engine types were compiled with 0x{:X} "
                                        "(src/engine-types/schema.toml)",
                                        entry.section, entry.key, value, entry.value);
                }
            }
        }

        // The engine types' functions (their code checked too) and globals: this build's addresses.
        void ReadEngineTypeAddresses(std::vector<std::uintptr_t>& addresses,
                                     std::vector<Protocol::CodeSignature>& signatures)
        {
            addresses.assign(EngineTypes::addressCount, 0);
            for (std::size_t index = 0; index < EngineTypes::addressCount && error.empty(); ++index)
            {
                const EngineTypes::AddressEntry& entry = EngineTypes::addressEntries[index];
                if (entry.function)
                {
                    ReadFunction(entry.section, entry.key, addresses[index], signatures);
                }
                else
                {
                    ReadNumber(entry.section, entry.key, addresses[index]);
                }
            }
        }

        // <key> = { address = 0x..., code = "8B 41 08 ..." }: the address, plus a code signature.
        void ReadFunction(std::string_view section, std::string_view key, std::uintptr_t& address,
                          std::vector<Protocol::CodeSignature>& signatures)
        {
            if (!error.empty())
            {
                return;
            }
            const toml::node_view function = root[section][key];
            const std::optional<std::int64_t> functionAddress = function["address"].value<std::int64_t>();
            const std::optional<std::string> code = function["code"].value<std::string>();
            if (!functionAddress || !code)
            {
                error = std::format("[{}] {} must be {{ address = 0x..., code = \"..\" }}", section, key);
                return;
            }
            Protocol::CodeSignature signature;
            signature.name = std::format("{}.{}", section, key);
            signature.address = static_cast<std::uintptr_t>(*functionAddress);
            if (!ParseBytes(*code, signature.bytes) || signature.bytes.empty())
            {
                error = std::format("[{}] {}: code must be hexadecimal bytes like \"8B 41 08\"", section, key);
                return;
            }
            address = signature.address;
            signatures.push_back(std::move(signature));
        }

        // Every other { address, code } of the file (the engine functions known but not used):
        // checked like the used ones, so a wrong entry is noticed. Not the renderer's or the input's
        // (other modules).
        void ReadKnownFunctions(std::vector<Protocol::CodeSignature>& signatures)
        {
            for (const auto& [sectionName, section] : root)
            {
                if (!error.empty() || !section.is_table() || sectionName.str() == "renderer" ||
                    sectionName.str() == "input")
                {
                    continue;
                }
                for (const auto& [key, value] : *section.as_table())
                {
                    const bool isFunction = value.is_table() && value.as_table()->contains("address");
                    const std::string name = std::format("{}.{}", sectionName.str(), key.str());
                    const bool known = std::ranges::any_of(signatures, [&](const Protocol::CodeSignature& signature)
                                                           { return signature.name == name; });
                    if (isFunction && !known)
                    {
                        std::uintptr_t address = 0;
                        ReadFunction(sectionName.str(), key.str(), address, signatures);
                    }
                }
            }
        }

        // A value of the image CodePatcher::Replace writes over: no instructions, so any size.
        void ReadPatchedValue(std::string_view section, std::string_view key, Protocol::PatchedFunction& value,
                              std::vector<Protocol::CodeSignature>& signatures)
        {
            ReadFunction(section, key, value.address, signatures);
            if (error.empty())
            {
                value.code = signatures.back().bytes;
            }
        }

        // A function to patch: like ReadFunction; the code bytes are also the instructions the
        // patch moves.
        void ReadPatchedFunction(std::string_view section, std::string_view key,
                                 Protocol::PatchedFunction& function,
                                 std::vector<Protocol::CodeSignature>& signatures)
        {
            ReadFunction(section, key, function.address, signatures);
            if (!error.empty())
            {
                return;
            }
            function.code = signatures.back().bytes;
            if (function.code.size() < MinimumPatchedCodeSize)
            {
                error = std::format("[{}] {}: code must be at least {} bytes (whole instructions)", section, key,
                                    MinimumPatchedCodeSize);
            }
        }

        // <key> = { address, code, patch }: a byte change, patch no longer than code.
        void ReadBytePatch(std::string_view section, std::string_view key, Protocol::BytePatch& patch,
                           std::vector<Protocol::CodeSignature>& signatures)
        {
            ReadFunction(section, key, patch.code.address, signatures);
            if (!error.empty())
            {
                return;
            }
            patch.code.code = signatures.back().bytes;
            const std::optional<std::string> bytes = root[section][key]["patch"].value<std::string>();
            if (!bytes || !ParseBytes(*bytes, patch.patch) || patch.patch.empty() ||
                patch.patch.size() > patch.code.code.size())
            {
                error = std::format("[{}] {}: patch must be hexadecimal bytes, no more than code", section, key);
            }
        }

        // Every key of section: a byte change (ReadBytePatch).
        void ReadTestPatches(std::string_view section, std::vector<Protocol::TestPatch>& patches,
                             std::vector<Protocol::CodeSignature>& signatures)
        {
            const toml::table* table = root[section].as_table();
            if (!error.empty() || table == nullptr)
            {
                return;
            }
            for (const auto& entry : *table)
            {
                Protocol::TestPatch patch;
                patch.name = std::string(entry.first.str());
                ReadBytePatch(section, entry.first.str(), patch, signatures);
                if (!error.empty())
                {
                    return;
                }
                patches.push_back(std::move(patch));
            }
        }

    private:
        static bool ParseBytes(std::string_view text, std::vector<std::byte>& bytes)
        {
            constexpr std::string_view Separators = " \t";
            std::size_t position = text.find_first_not_of(Separators);
            while (position != std::string_view::npos)
            {
                const std::size_t end = std::min(text.find_first_of(Separators, position), text.size());
                unsigned value = 0;
                const auto [last, status] = std::from_chars(text.data() + position, text.data() + end, value, 16);
                if (status != std::errc() || last != text.data() + end || value > 0xFF)
                {
                    return false;
                }
                bytes.push_back(static_cast<std::byte>(value));
                position = text.find_first_not_of(Separators, end);
            }
            return true;
        }

        const toml::table& root;
        std::string error;
    };
}

std::optional<Protocol> Protocol::ReadFile(const std::filesystem::path& filePath, std::string& errorMessage)
{
    toml::parse_result parsed = toml::parse_file(filePath.u8string());
    if (!parsed)
    {
        const toml::parse_error& parseError = parsed.error();
        errorMessage = std::format("line {}: {}", parseError.source().begin.line, parseError.description());
        return std::nullopt;
    }

    Protocol data;
    data.sourceFile = filePath;
    data.name = parsed.table()["name"].value_or(PathText(filePath.filename()));
    data.libraryLog = parsed.table()["memory"]["library-log"].value_or(std::string());
    data.done = parsed.table()["done"].value_or(false);

    FileReader reader(parsed.table());
    LuaApi& lua = data.lua;
    reader.ReadNumber("lua", "state-variable", lua.stateVariable);
    reader.ReadFunction("lua", "gettop", lua.getTop, data.signatures);
    reader.ReadFunction("lua", "settop", lua.setTop, data.signatures);
    reader.ReadFunction("lua", "remove", lua.remove, data.signatures);
    reader.ReadFunction("lua", "insert", lua.insert, data.signatures);
    reader.ReadFunction("lua", "pushvalue", lua.pushValue, data.signatures);
    reader.ReadFunction("lua", "type", lua.type, data.signatures);
    reader.ReadFunction("lua", "isnumber", lua.isNumber, data.signatures);
    reader.ReadFunction("lua", "tonumber", lua.toNumber, data.signatures);
    reader.ReadFunction("lua", "toboolean", lua.toBoolean, data.signatures);
    reader.ReadFunction("lua", "tostring", lua.toString, data.signatures);
    reader.ReadFunction("lua", "touserdata", lua.toUserData, data.signatures);
    reader.ReadFunction("lua", "pushnil", lua.pushNil, data.signatures);
    reader.ReadFunction("lua", "pushnumber", lua.pushNumber, data.signatures);
    reader.ReadFunction("lua", "pushlstring", lua.pushLengthString, data.signatures);
    reader.ReadFunction("lua", "pushcclosure", lua.pushClosure, data.signatures);
    reader.ReadFunction("lua", "pushboolean", lua.pushBoolean, data.signatures);
    reader.ReadFunction("lua", "gettable", lua.getTable, data.signatures);
    reader.ReadFunction("lua", "rawget", lua.rawGet, data.signatures);
    reader.ReadFunction("lua", "rawgeti", lua.rawGetInteger, data.signatures);
    reader.ReadFunction("lua", "newtable", lua.newTable, data.signatures);
    reader.ReadFunction("lua", "settable", lua.setTable, data.signatures);
    reader.ReadFunction("lua", "rawset", lua.rawSet, data.signatures);
    reader.ReadFunction("lua", "rawseti", lua.rawSetInteger, data.signatures);
    reader.ReadFunction("lua", "pcall", lua.protectedCall, data.signatures);
    LuaThreads& luaThreads = data.luaThreads;
    reader.ReadFunction("lua", "newthread", luaThreads.newThread, data.signatures);
    reader.ReadFunction("lua", "xmove", luaThreads.move, data.signatures);
    reader.ReadFunction("lua", "resume", luaThreads.resume, data.signatures);
    reader.ReadFunction("lua", "yield", luaThreads.yield, data.signatures);
    reader.ReadNumber("lua", "state-c-calls", luaThreads.stateCCalls);
    reader.ReadNumber("lua", "state-call-info", luaThreads.stateCallInfo);
    reader.ReadNumber("lua", "call-info-caller-state", luaThreads.callInfoCallerState);
    reader.ReadNumber("lua", "call-info-c", luaThreads.callInfoC);
    reader.ReadFunction("ui", "lua-show-msg-box", luaThreads.showMessageBox, data.signatures);
    reader.ReadNumber("lua", "vehicle-class-name", data.luaArguments.vehicleClassName);
    reader.ReadNumber("lua", "physic-obj-class-name", data.luaArguments.physicObjClassName);

    ObjectTable& objects = data.objects;
    EngineProtocolLayouts& layouts = data.layouts;
    reader.ReadFunction("objects", "full-names-entry", objects.fullNamesEntry, data.signatures);
    reader.ReadFunction("objects", "get-shown-name", objects.getShownName, data.signatures);
    reader.ReadNumber("objects", "object-parent-repository-offset", layouts.objectParentRepository);
    reader.ReadNumber("objects", "interface-vehicle-to-sell-name", objects.vehicleToSellName);
    reader.ReadNumber("objects", "interface-view-object-name", objects.viewObjectName);
    reader.ReadNumber("objects", "object-id-offset", layouts.objectId);
    reader.ReadNumber("objects", "object-name-offset", layouts.objectName);
    reader.ReadNumber("objects", "last-damage-source-offset", layouts.objectLastDamageSource);
    reader.ReadFunction("physic-obj", "update", data.staticAutoGun.baseUpdate, data.signatures);
    reader.ReadNumber("static-auto-gun", "gun-slot-name", data.staticAutoGun.gunSlotName);
    reader.ReadPatchedValue("vehicle", "fuel-burn-scale", data.vehiclePhysics.fuelBurnScale, data.signatures);
    reader.ReadNumber("objects", "object-not-saved-offset", layouts.objectNotSaved);
    reader.ReadNumber("objects", "object-prototype-id-offset", layouts.objectPrototypeId);
    reader.ReadNumber("objects", "object-parent-id-offset", layouts.objectParentId);
    reader.ReadNumber("dummy-object", "model-name", layouts.dummyObjectModelName);
    reader.ReadNumber("sg-node-object", "node-name", layouts.sgNodeObjectNodeName);
    reader.ReadNumber("sg-node-object", "scale", layouts.sgNodeObjectScale);
    reader.ReadNumber("breakable-object", "state", layouts.breakableObjectState);
    reader.ReadNumber("breakable-object", "destroyable", layouts.breakableObjectDestroyable);
    reader.ReadNumber("composite-obj", "members-begin", layouts.compositeObjMembersBegin);
    reader.ReadNumber("composite-obj", "members-end", layouts.compositeObjMembersEnd);
    reader.ReadNumber("composite-obj", "timer-on", layouts.compositeObjTimerOn);
    reader.ReadNumber("composite-obj", "timer", layouts.compositeObjTimer);
    reader.ReadNumber("composite-obj", "timer-unseen", layouts.compositeObjTimerUnseen);
    reader.ReadNumber("infection-zone", "spawn-wait", layouts.infectionZoneSpawnWait);
    reader.ReadNumber("infection-zone", "spawn-timer", layouts.infectionZoneSpawnTimer);
    reader.ReadNumber("item-info", "window-id", layouts.itemInfoWindowId);
    reader.ReadNumber("item-info", "item-kind", layouts.itemInfoItemKind);
    reader.ReadNumber("item-info", "slot-window", layouts.itemInfoSlotWindow);
    reader.ReadNumber("item-info", "text-color", layouts.itemInfoTextColor);
    reader.ReadNumber("item-info", "name-color", layouts.itemInfoNameColor);
    reader.ReadNumber("item-info", "warning-color", layouts.itemInfoWarningColor);
    reader.ReadNumber("item-window", "state", layouts.itemSlotState);
    reader.ReadNumber("item-window", "state-suitable", layouts.itemSlotStateSuitable);
    reader.ReadNumber("item-window", "object-id", layouts.itemSlotObjectId);
    reader.ReadNumber("item-window", "highlight-pane", layouts.itemSlotHighlightPane);
    reader.ReadNumber("objects", "object-flags-offset", layouts.objectFlags);
    reader.ReadNumber("objects", "removed-object-flag", layouts.objectRemovedFlag);
    reader.ReadNumber("objects", "dead-object-flag", layouts.objectDeadFlag);
    reader.ReadNumber("physic-obj", "dead-timer-on", layouts.physicObjDeadTimerOn);
    reader.ReadNumber("physic-obj", "dead-timer", layouts.physicObjDeadTimer);
    reader.ReadNumber("vehicle", "time-after-death", layouts.vehicleTimeAfterDeath);
    reader.ReadNumber("vehicle", "wreck-lifetime-variable", layouts.vehicleWreckLifetimeVariable);
    reader.ReadNumber("radar", "window-id", layouts.radarWindowId);
    reader.ReadNumber("radar", "show-nav-points", layouts.radarShowNavPoints);
    reader.ReadNumber("radar", "show-vehicles", layouts.radarShowVehicles);
    reader.ReadNumber("radar", "show-turrets", layouts.radarShowTurrets);
    reader.ReadNumber("radar", "show-distances", layouts.radarShowDistances);
    reader.ReadNumber("radar", "scan-radius", layouts.radarScanRadius);
    reader.ReadNumber("town", "gate-state", layouts.townGateState);
    reader.ReadNumber("town", "gate-node", layouts.townGateNode);
    reader.ReadNumber("town", "node-world-position", layouts.nodeWorldPosition);
    reader.ReadNumber("town", "gate-time", layouts.townGateTime);
    reader.ReadNumber("town", "lets-player-in", layouts.townLetsPlayerIn);
    reader.ReadNumber("town", "ruined", layouts.townRuined);
    reader.ReadNumber("town-dialog", "window-id", data.townDialog.windowId);
    reader.ReadNumber("physic-obj", "bodies", data.physicObject.bodies);
    reader.ReadNumber("physic-body", "flags", data.physicObject.bodyFlags);
    reader.ReadNumber("physic-body", "disabled-flag", data.physicObject.bodyDisabledFlag);
    reader.ReadFunction("chest", "find-free-place", data.physicObject.findFreePlace, data.signatures);
    reader.ReadNumber("vehicle", "wheel-broken", data.vehicleParts.wheelBroken);
    reader.ReadNumber("complex-physic-obj", "chassis-slot-name", data.vehicleParts.chassisSlotName);
    reader.ReadNumber("dummy-object", "model-holder", data.dummyObject.modelHolder);
    reader.ReadNumber("dummy-object", "model-node-function", data.dummyObject.modelNodeFunction);
    reader.ReadNumber("dummy-object", "model-node-box-min", data.dummyObject.boxMin);
    reader.ReadNumber("dummy-object", "model-node-box-max", data.dummyObject.boxMax);
    reader.ReadNumber("objects", "object-dead-message", data.vehicleParts.objectDeadMessage);
    reader.ReadNumber("complex-physic-obj", "contour-shown", data.vehicleParts.contourShown);
    reader.ReadNumber("chest", "drop-gun-chance", data.inventory.dropGunChance);
    reader.ReadNumber("inventory-ui", "fading-message-request", data.inventory.fadingMessageRequest);
    reader.ReadNumber("inventory-ui", "item-pickup-fading-message", data.inventory.itemPickupFadingMessage);
    reader.ReadNumber("inventory-ui", "items-left-fading-message", data.inventory.itemsLeftFadingMessage);
    reader.ReadNumber("inventory-ui", "items-left-impulse", data.inventory.itemsLeftImpulse);
    reader.ReadFunction("inventory-ui", "mother-panel-command", data.inventory.motherPanelCommand, data.signatures);
    reader.ReadPatchedFunction("hooks", "mother-panel-open-page", data.hooks.motherPanelOpenPage, data.signatures);
    reader.ReadPatchedFunction("hooks", "mother-panel-show-town", data.hooks.motherPanelShowTown, data.signatures);
    reader.ReadNumber("inventory-ui", "mother-panel-function-table", data.inventory.motherPanelFunctionTable);
    reader.ReadNumber("inventory-ui", "truck-window-function-table", data.inventory.truckWindowFunctionTable);
    reader.ReadNumber("inventory-ui", "item-give-message", data.inventory.itemGiveMessage);
    reader.ReadNumber("inventory-ui", "drag-message-item", data.inventory.dragMessageItem);
    reader.ReadNumber("inventory-ui", "repository-window-shop-kind", data.inventory.repositoryWindowShopKind);
    reader.ReadNumber("town", "nearby-town-message", data.town.nearbyTownMessage);
    reader.ReadNumber("workshop", "service-item-units-function", data.workshop.serviceItemUnitsFunction);
    reader.ReadNumber("workshop", "repair-item-function-table", data.workshop.repairItemFunctionTable);
    reader.ReadNumber("workshop", "repair-item-functions", data.workshop.repairItemFunctions);
    reader.ReadNumber("workshop", "refuel-item-function-table", data.workshop.refuelItemFunctionTable);
    reader.ReadNumber("workshop", "recharge-item-function-table", data.workshop.rechargeItemFunctionTable);
    reader.ReadNumber("workshop", "skin-count", data.workshop.skinCount);
    reader.ReadNumber("workshop", "trade-deal-command", data.workshop.tradeDealCommand);
    reader.ReadNumber("workshop", "trade-window-sold-items", data.workshop.tradeWindowSoldItems);
    reader.ReadNumber("workshop", "trade-window-size", data.workshop.tradeWindowSize);
    reader.ReadNumber("workshop", "trade-window-workshop-items-at-open", data.workshop.tradeWindowWorkshopItemsAtOpen);
    reader.ReadNumber("workshop", "trade-window-player-items", data.workshop.tradeWindowPlayerItems);
    reader.ReadNumber("workshop", "trade-window-workshop-items", data.workshop.tradeWindowWorkshopItems);
    reader.ReadNumber("workshop", "vehicles-storage-kind", data.workshop.vehiclesStorageKind);
    reader.ReadNumber("workshop", "item-sell-share-variable", data.workshop.itemSellShareVariable);
    reader.ReadNumber("vehicle", "cargo-repository", layouts.vehicleCargoRepository);
    reader.ReadNumber("vehicle", "ground-repository", layouts.vehicleGroundRepository);
    reader.ReadNumber("repository", "items-begin", layouts.repositoryItemsBegin);
    reader.ReadNumber("repository", "items-end", layouts.repositoryItemsEnd);
    reader.ReadNumber("repository", "chests", layouts.repositoryChests);
    reader.ReadNumber("chest", "repository", layouts.chestRepository);
    reader.ReadNumber("window", "set-text-color-function", layouts.windowSetTextColorFunction);
    reader.ReadNumber("window", "text-color", layouts.windowTextColor);
    reader.ReadNumber("prototypes", "name", layouts.prototypeName);
    reader.ReadNumber("vehicle", "death-kind", layouts.vehicleDeathKind);
    reader.ReadNumber("vehicle", "killing-hit-part", layouts.vehicleKillingHitPart);
    reader.ReadNumber("dialogs", "npc-spoken-count", layouts.npcSpokenCount);

    Quests& quests = data.quests;
    reader.ReadNumber("quests", "quest-states-begin", quests.statesBegin);
    reader.ReadNumber("quests", "quest-states-end", quests.statesEnd);

    DynamicQuests& dynamicQuests = data.dynamicQuests;
    reader.ReadNumber("dynamic-quests", "types", dynamicQuests.types);
    reader.ReadNumber("dynamic-quests", "type-size", dynamicQuests.typeSize);
    reader.ReadNumber("dynamic-quests", "type-count", dynamicQuests.typeCount);
    reader.ReadNumber("dynamic-quests", "convoy-max-distance", dynamicQuests.convoyMaxDistance);
    reader.ReadFunction("dynamic-quests", "count-kill-for-hunts", dynamicQuests.countKillForHunts, data.signatures);

    Story& story = data.story;
    reader.ReadNumber("player", "quest-items-begin", story.questItemsBegin);
    reader.ReadNumber("player", "quest-items-end", story.questItemsEnd);
    reader.ReadNumber("dialogs", "npc-class-name", story.npcClassName);
    reader.ReadNumber("trigger", "class-name", story.triggerClassName);
    reader.ReadText("story", "history-window-name", story.historyWindowName);
    reader.ReadText("story", "books-window-name", story.booksWindowName);

    Storages& storages = data.storages;
    reader.ReadFunction("workshop", "storage-kind-of", storages.storageKindOf, data.signatures);
    reader.ReadNumber("objects", "object-prefixes", storages.objectPrefixes);
    reader.ReadNumber("objects", "object-suffixes", storages.objectSuffixes);
    reader.ReadNumber("objects", "affix-manager-variable", storages.affixManagerVariable);
    reader.ReadNumber("objects", "affix-manager-offset", storages.affixManagerOffset);


    NpcTalk& npcTalk = data.npcTalk;
    reader.ReadNumber("dialogs", "reply-line-function-table", npcTalk.replyLineFunctionTable);
    reader.ReadTextList("dialogs", "reply-result-window-functions", npcTalk.windowFunctions);
    reader.ReadTextList("dialogs", "reply-result-window-tables", npcTalk.windowTables);
    reader.ReadFunction("dialogs", "npc-answer", data.npcTalk.npcAnswer, data.signatures);
    reader.ReadFunction("dialogs", "replies-push-back", data.npcTalk.repliesPushBack, data.signatures);
    Protocol::ItemInfo& itemInfo = data.itemInfo;
    constexpr std::pair<EngineProtocolItemInfoLine, std::string_view> ItemInfoLineKeys[]{
        {EngineProtocolItemInfoLine_Name, "line-id-name"},
        {EngineProtocolItemInfoLine_Amount, "line-id-amount"},
        {EngineProtocolItemInfoLine_Armor, "line-id-armor"},
        {EngineProtocolItemInfoLine_Durability, "line-id-durability"},
        {EngineProtocolItemInfoLine_MaxSpeed, "line-id-max-speed"},
        {EngineProtocolItemInfoLine_Torque, "line-id-torque"},
        {EngineProtocolItemInfoLine_EnginePower, "line-id-engine-power"},
        {EngineProtocolItemInfoLine_Damage, "line-id-damage"},
        {EngineProtocolItemInfoLine_FiringRate, "line-id-firing-rate"},
        {EngineProtocolItemInfoLine_FiringRange, "line-id-firing-range"},
        {EngineProtocolItemInfoLine_Price, "line-id-price"},
        {EngineProtocolItemInfoLine_Resistance, "line-id-resistance"},
        {EngineProtocolItemInfoLine_ShellPool, "line-id-shell-pool"},
        {EngineProtocolItemInfoLine_ChargeSize, "line-id-charge-size"},
        {EngineProtocolItemInfoLine_RechargingTime, "line-id-recharging-time"},
        {EngineProtocolItemInfoLine_BasketCapacity, "line-id-basket-capacity"},
        {EngineProtocolItemInfoLine_Accuracy, "line-id-accuracy"},
    };
    for (const auto& [line, key] : ItemInfoLineKeys)
    {
        reader.ReadNumber("item-info", key, itemInfo.lineIds[line]);
    }
    Protocol::HudColors& hudColors = data.hudColors;
    reader.ReadText("radar", "ally-vehicle-image", hudColors.radarAllyVehicleImage);
    reader.ReadNumber("local-map", "player-mark", hudColors.mapPlayerMark);
    reader.ReadText("local-map", "player-mark-class-name", hudColors.mapPlayerMarkClassName);
    reader.ReadNumber("local-map", "player-mark-texture", hudColors.mapPlayerMarkTexture);
    reader.ReadText("local-map", "player-mark-image", hudColors.mapPlayerMarkImage);
    reader.ReadNumber("local-map", "player-mark-rotation", hudColors.mapPlayerMarkRotation);
    reader.ReadNumber("local-map", "map-view", hudColors.mapView);
    reader.ReadFunction("local-map", "normalize", hudColors.normalize, data.signatures);
    reader.ReadFunction("local-map", "orient-direction", hudColors.orientDirection, data.signatures);
    reader.ReadNumber("target-info", "target-object-id", hudColors.targetInfoObjectId);
    reader.ReadNumber("target-info", "name-window", hudColors.targetInfoNameWindow);
    reader.ReadNumber("ui", "renderer-load-texture-function", hudColors.rendererLoadTexture);
    reader.ReadNumber("ui", "renderer-add-texture-reference-function", hudColors.rendererAddTextureReference);
    reader.ReadNumber("ui", "renderer-release-texture-function", hudColors.rendererReleaseTexture);
    Protocol::NavPoints& navPoints = data.navPoints;
    reader.ReadNumber("nav-points", "node-value", navPoints.nodeValue);
    reader.ReadNumber("nav-points", "point-type", navPoints.pointType);
    reader.ReadNumber("nav-points", "point-level", navPoints.pointLevel);
    reader.ReadNumber("nav-points", "point-position", navPoints.pointPosition);
    reader.ReadNumber("nav-points", "user-location-type", navPoints.userLocationType);
    reader.ReadNumber("caravan-team", "move-out-distance", data.caravanTeam.moveOutDistance);
    Protocol::Shots& shots = data.shots;
    reader.ReadFunction("collisions", "geom-collide", shots.geomCollide, data.signatures);
    reader.ReadNumber("gun", "shoot-function", shots.shootFunction);
    reader.ReadFunction("gun", "rocket-launcher-shoot", shots.rocketLauncherShoot, data.signatures);
    reader.ReadFunction("gun", "plasma-bunch-launcher-shoot", shots.plasmaBunchLauncherShoot, data.signatures);
    reader.ReadFunction("gun", "mortar-shoot", shots.mortarShoot, data.signatures);
    reader.ReadFunction("gun", "mine-pusher-shoot", shots.minePusherShoot, data.signatures);

    reader.ReadNumber("vehicle-prototype", "camera-height", layouts.vehiclePrototypeCameraHeight);


    reader.ReadFunction("profiles", "saves-manager-load-infos", data.profiles.savesManagerLoadInfos, data.signatures);
    reader.ReadFunction("profiles", "new-auto-save-folder-name", data.profiles.newAutoSaveFolderName, data.signatures);
    reader.ReadFunction("profiles", "new-save-folder-name", data.profiles.newSaveFolderName, data.signatures);
    reader.ReadFunction("profiles", "delete-saved-game", data.profiles.deleteSavedGame, data.signatures);
    reader.ReadNumber("profiles", "profile-name", data.profiles.profileName);
    reader.ReadNumber("profiles", "profile-folder", data.profiles.profileFolder);

    Weather& weather = data.weather;
    reader.ReadNumber("weather", "manager-offset", weather.managerOffset);

    reader.ReadNumber("vehicle", "throttle", layouts.vehicleThrottle);
    reader.ReadNumber("vehicle", "brake", layouts.vehicleBrake);
    reader.ReadNumber("vehicle", "effective-throttle", layouts.vehicleEffectiveThrottle);
    reader.ReadNumber("vehicle", "drive-direction", layouts.vehicleDriveDirection);
    reader.ReadNumber("vehicle", "script-throttle", layouts.vehicleScriptThrottle);
    reader.ReadNumber("vehicle", "parking-brake", layouts.vehicleParkingBrake);
    reader.ReadNumber("vehicle", "steer", layouts.vehicleSteer);
    reader.ReadNumber("vehicle", "aim-point", layouts.vehicleAimPoint);
    reader.ReadNumber("vehicle", "physics-body", layouts.vehiclePhysicsBody);
    reader.ReadNumber("vehicle", "god-mode", layouts.vehicleGodMode);
    reader.ReadNumber("vehicle", "immortal-mode", layouts.vehicleImmortalMode);
    reader.ReadNumber("static-auto-gun", "health", layouts.staticAutoGunHealth);
    reader.ReadNumber("static-auto-gun", "health-minimum", layouts.staticAutoGunHealthMinimum);
    reader.ReadNumber("static-auto-gun", "target", layouts.staticAutoGunTarget);
    reader.ReadNumber("gun", "set-target-function", layouts.gunSetTargetFunction);
    reader.ReadNumber("vehicle", "player-controlled", layouts.vehiclePlayerControlled);
    reader.ReadNumber("vehicle", "route", layouts.vehicleRoute);
    reader.ReadNumber("vehicle", "custom-control", layouts.vehicleCustomControl);
    reader.ReadNumber("vehicle", "move-status", layouts.vehicleMoveStatus);
    reader.ReadNumber("vehicle", "parts", layouts.vehicleParts);
    reader.ReadNumber("vehicle", "part-node-object", layouts.vehiclePartNodeObject);
    reader.ReadNumber("vehicle", "part-node-is-nil", layouts.vehiclePartNodeIsNil);
    reader.ReadNumber("chassis", "health", layouts.chassisHealth);
    reader.ReadNumber("chassis", "max-health", layouts.chassisMaxHealth);
    reader.ReadNumber("chassis", "fuel", layouts.chassisFuel);
    reader.ReadNumber("chassis", "max-fuel", layouts.chassisMaxFuel);
    reader.ReadNumber("vehicle", "horn", layouts.vehicleHorn);
    reader.ReadNumber("vehicle", "cursor-target", layouts.vehicleCursorTarget);
    reader.ReadNumber("vehicle", "lights-state", layouts.vehicleLightsState);
    reader.ReadNumber("vehicle", "lights-state-headlights", layouts.lightsStateHeadlights);
    reader.ReadNumber("vehicle", "headlights-on", layouts.headlightsOn);

    reader.ReadNumber("classes", "get-class-function", layouts.classGetClassFunction);
    reader.ReadNumber("classes", "descriptor-name", layouts.classDescriptorName);
    reader.ReadNumber("classes", "descriptor-parent-function", layouts.classDescriptorParentFunction);

    reader.ReadNumber("tree", "node-left", layouts.treeNodeLeft);
    reader.ReadNumber("tree", "node-parent", layouts.treeNodeParent);
    reader.ReadNumber("tree", "node-right", layouts.treeNodeRight);

    reader.ReadNumber("gun", "firing", layouts.gunFiring);
    reader.ReadNumber("gun", "time-since-shot", layouts.gunTimeSinceShot);
    reader.ReadNumber("gun", "firing-rate", layouts.gunFiringRate);
    reader.ReadNumber("ui", "game-menu-window-id", layouts.gameMenuWindowId);
    reader.ReadNumber("gun", "set-firing-function", layouts.gunSetFiringFunction);
    reader.ReadNumber("gun", "compound-guns", layouts.compoundGuns);
    reader.ReadNumber("gun", "compound-gun-node-object", layouts.compoundGunNodeObject);
    reader.ReadNumber("gun", "compound-gun-node-is-nil", layouts.compoundGunNodeIsNil);
    reader.ReadNumber("gun", "shells-in-charge", layouts.gunShellsInCharge);
    reader.ReadNumber("gun", "charge-size", layouts.gunChargeSize);
    reader.ReadNumber("gun", "shells-in-pool", layouts.gunShellsInPool);
    reader.ReadNumber("gun", "charge-state", layouts.gunChargeState);
    reader.ReadNumber("gun", "recharging-time", layouts.gunRechargingTime);

    reader.ReadNumber("trigger", "state", layouts.triggerState);
    reader.ReadNumber("trigger", "has-script", layouts.triggerHasScript);
    reader.ReadNumber("trigger", "updated", layouts.triggerUpdated);
    reader.ReadNumber("trigger", "call-object-name", layouts.triggerCallObjectName);
    reader.ReadNumber("trigger", "events-begin", layouts.triggerEventsBegin);
    reader.ReadNumber("trigger", "events-end", layouts.triggerEventsEnd);
    reader.ReadNumber("trigger", "event-size", layouts.triggerEventSize);
    reader.ReadNumber("trigger", "event-object-name", layouts.triggerEventObjectName);
    reader.ReadNumber("trigger", "time-period", layouts.triggerTimePeriod);
    reader.ReadNumber("location", "passage-address", layouts.locationPassageAddress);
    reader.ReadNumber("location", "exit-location", layouts.locationExitLocation);
    reader.ReadFunction("location", "geometry-get-radius", data.location.getRadius, data.signatures);

    UserInterface& userInterface = data.userInterface;
    reader.ReadNumber("window", "focus", userInterface.windowFocus);
    reader.ReadFunction("window", "keyboard-window", userInterface.keyboardWindow, data.signatures);
    Protocol::ObjectXml& objectXml = data.objectXml;
    reader.ReadNumber("repository", "stream-size-function", objectXml.streamSizeFunction);
    reader.ReadNumber("repository", "stream-read-function", objectXml.streamReadFunction);
    reader.ReadNumber("repository", "stream-write-function", objectXml.streamWriteFunction);
    reader.ReadText("objects", "object-xml-name", objectXml.nameAttribute);
    reader.ReadFunction("objects", "object-load-from-xml", objectXml.objectLoadFromXml, data.signatures);
    reader.ReadNumber("ui", "message-type", userInterface.messageType);
    reader.ReadNumber("ui", "message-sender", userInterface.messageSender);
    reader.ReadNumber("ui", "message-target", userInterface.messageTarget);
    reader.ReadNumber("ui", "message-command-type", userInterface.messageCommandType);
    reader.ReadNumber("ui", "command-message-type", userInterface.commandMessageType);
    reader.ReadNumber("ui", "resource-file", userInterface.resourceFile);
    reader.ReadNumber("ui", "resource-id", userInterface.resourceId);
    reader.ReadNumber("ui", "resource-class", userInterface.resourceClass);
    reader.ReadFunction("ui", "load-layout", userInterface.loadLayout, data.signatures);
    reader.ReadNumber("counter-window", "hud-counter", userInterface.hudCounter);
    reader.ReadNumber("window", "back-image", layouts.windowBackImage);

    UiStrings& uiStrings = data.uiStrings;
    reader.ReadNumber("ui-strings", "ui-strings-variable", uiStrings.variable);
    reader.ReadNumber("ui-strings", "map-offset", uiStrings.mapOffset);
    reader.ReadFunction("ui-strings", "map-lower-bound", uiStrings.mapLowerBound, data.signatures);
    reader.ReadFunction("ui-strings", "map-key-less", uiStrings.mapKeyLess, data.signatures);

    reader.ReadNumber("window", "parent", layouts.windowParent);
    reader.ReadNumber("window", "first-child", layouts.windowFirstChild);
    reader.ReadNumber("window", "next-sibling", layouts.windowNextSibling);
    reader.ReadNumber("window", "caption", layouts.windowCaption);
    reader.ReadNumber("window", "origin", layouts.windowOrigin);
    reader.ReadNumber("window", "base-origin", layouts.windowBaseOrigin);
    reader.ReadNumber("window", "show-animation", layouts.windowShowAnimation);
    reader.ReadNumber("window", "hide-animation", layouts.windowHideAnimation);
    reader.ReadNumber("window", "running-animation", layouts.windowRunningAnimation);
    reader.ReadNumber("window", "animation-skip", layouts.windowAnimationSkip);
    reader.ReadNumber("window", "animation-kind", layouts.windowAnimationKind);
    reader.ReadNumber("window", "animation-start", layouts.windowAnimationStart);
    reader.ReadNumber("window", "animation-end", layouts.windowAnimationEnd);
    reader.ReadNumber("window", "animation-size", layouts.windowAnimationSize);
    reader.ReadNumber("window", "command-id", layouts.windowCommandId);
    reader.ReadNumber("window", "window-id", layouts.windowId);
    reader.ReadNumber("window", "flags", layouts.windowFlags);
    reader.ReadNumber("window", "set-caption-function", layouts.windowSetCaptionFunction);
    reader.ReadNumber("window", "enable-function", layouts.windowEnableFunction);
    reader.ReadNumber("window", "set-rect-function", layouts.windowSetRectFunction);
    reader.ReadNumber("window", "wrap", layouts.windowWrap);
    reader.ReadNumber("ui", "main-menu-version-label", userInterface.mainMenuVersionLabel);
    reader.ReadNumber("ui", "renderer", userInterface.renderer);
    reader.ReadNumber("ui", "renderer-ui-to-screen-function", userInterface.rendererUiToScreenFunction);
    reader.ReadNumber("ui", "renderer-screen-width", userInterface.rendererScreenWidth);
    reader.ReadNumber("ui", "renderer-screen-height", userInterface.rendererScreenHeight);
    reader.ReadText("animated-models", "item-file-prefix", userInterface.animatedModelsItemFilePrefix);
    reader.ReadText("animated-models", "definitions-file", userInterface.animatedModelsDefinitionsFile);
    reader.ReadFunction("model-window", "animation-play", userInterface.modelWindowPlayAnimation, data.signatures);
    reader.ReadNumber("radar", "line-window", userInterface.radarLineWindow);
    reader.ReadNumber("window", "on-command-function", layouts.windowOnCommandFunction);

    reader.ReadNumber("list-box", "items-begin", layouts.listBoxItemsBegin);
    reader.ReadNumber("list-box", "items-end", layouts.listBoxItemsEnd);
    reader.ReadNumber("list-box", "item-size", layouts.listBoxItemSize);
    reader.ReadNumber("list-box", "selection", layouts.listBoxSelection);

    reader.ReadNumber("ui", "application-variable", layouts.applicationVariable);
    reader.ReadNumber("ui", "root-window", layouts.applicationRootWindow);
    reader.ReadNumber("game", "cinematic", layouts.applicationCinematic);
    reader.ReadNumber("game", "camera-yaw", layouts.applicationCameraYaw);
    reader.ReadNumber("game", "camera-pitch", layouts.applicationCameraPitch);
    reader.ReadNumber("cinematic", "playing", layouts.cinematicPlaying);
    reader.ReadNumber("cinematic", "skip-impulse", data.cinematic.skipImpulse);
    reader.ReadNumber("cinematic", "skipped-game-event", data.cinematic.skippedGameEvent);
    reader.ReadNumber("cinematic", "ended-game-event", data.cinematic.endedGameEvent);
    reader.ReadNumber("cinematic", "path", data.cinematic.pathsQueued);
    reader.ReadNumber("cinematic", "ended-state", data.cinematic.endedState);
    reader.ReadPatchedValue("cinematic", "skip-message-impulse", data.cinematic.skipMessageImpulse, data.signatures);
    reader.ReadFunction("cinematic", "fade-time", data.cinematic.fadeTime, data.signatures);
    reader.ReadNumber("cinematic", "wait-when-stop", data.cinematic.waitWhenStop);
    reader.ReadFunction("cinema-lines", "find", data.cinemaLines.find, data.signatures);
    reader.ReadNumber("cinema-lines", "first-map", data.cinemaLines.firstMap);
    reader.ReadNumber("cinema-lines", "second-map", data.cinemaLines.secondMap);
    reader.ReadNumber("cinema-lines", "map-head", data.cinemaLines.mapHead);
    reader.ReadNumber("cinema-lines", "node-value", data.cinemaLines.nodeValue);
    reader.ReadNumber("cinema-lines", "record-voice", data.cinemaLines.recordVoice);
    reader.ReadNumber("cinema-lines", "record-time", data.cinemaLines.recordTime);
    reader.ReadNumber("cinema-lines", "default-time", data.cinemaLines.defaultTime);
    reader.ReadNumber("game", "quit-to-main-menu-message", data.application.quitToMainMenuMessage);
    reader.ReadNumber("game", "quit-game-message", data.application.quitGameMessage);
    reader.ReadNumber("game", "load-window-message", data.application.loadWindowMessage);
    reader.ReadNumber("game", "game-menu-closed-message", data.application.gameMenuClosedMessage);
    reader.ReadNumber("game", "town-window-message", data.application.townWindowMessage);
    reader.ReadNumber("game", "game-mode-cinematic", data.application.cinematicGameMode);
    reader.ReadFunction("game", "camera-view-look-at", data.application.cameraViewLookAt, data.signatures);
    reader.ReadNumber("game", "camera-mode-driving", data.application.cameraModeDriving);
    reader.ReadNumber("game", "camera-mode-town", data.application.cameraModeTown);
    reader.ReadNumber("game", "application-cursor", layouts.applicationCursor);
    reader.ReadNumber("game", "single-instance-mutex", data.application.singleInstanceMutex);

    reader.ReadNumber("target-info", "node-query-function", data.targetInfo.nodeQueryFunction);
    reader.ReadNumber("target-info", "node-query-object-type", data.targetInfo.nodeQueryObjectType);
    reader.ReadNumber("target-info", "picked-object", data.targetInfo.pickedObject);

    reader.ReadNumber("player", "vehicle-name-prefix", data.player.vehicleNamePrefix);
    reader.ReadNumber("player-money-window", "value-window", data.player.moneyWindowValue);

    reader.ReadFunction("infection-zone", "polygon-contains", data.infectionZones.polygonContains, data.signatures);
    reader.ReadNumber("infection-zone", "polygon", data.infectionZones.polygon);
    reader.ReadFunction("cinema-panel", "find", data.cinemaPanel.find, data.signatures);
    reader.ReadFunction("cinema-panel", "draw", data.cinemaPanel.draw, data.signatures);

    reader.ReadNumber("game-impulse", "event-type", data.gameImpulse.eventType);
    reader.ReadNumber("game-impulse", "event-button-state", data.gameImpulse.eventButtonState);
    reader.ReadNumber("game-impulse", "event-character", data.gameImpulse.eventCharacter);
    reader.ReadNumber("game-impulse", "event-key-code", data.gameImpulse.eventKeyCode);
    reader.ReadNumberList("game-impulse", "drive-impulses", data.gameImpulse.driveImpulses);
    reader.ReadNumberList("game-impulse", "fire-impulses", data.gameImpulse.fireImpulses);
    reader.ReadNumberList("game-impulse", "inventory-impulses", data.gameImpulse.inventoryImpulses);
    reader.ReadNumber("game-impulse", "hand-brake-impulse", data.gameImpulse.handBrakeImpulse);

    reader.ReadNumber("files", "read-mode", data.files.readMode);
    reader.ReadFunction("stackwalker", "init", data.stackwalker.init, data.signatures);
    reader.ReadNumber("stackwalker", "log-path", data.stackwalker.logPath);
    reader.ReadNumber("stackwalker", "dump-path", data.stackwalker.dumpPath);
    reader.ReadNumber("stackwalker", "game-log-path", data.stackwalker.gameLogPath);
    reader.ReadNumber("stackwalker", "path-capacity", data.stackwalker.pathCapacity);
    reader.ReadFunction("world-cells", "mark-on-screen", data.worldCells.markOnScreen, data.signatures);
    reader.ReadNumber("world-cells", "max-rings", data.worldCells.maxRings);
    reader.ReadNumber("world-cells", "on-screen", data.worldCells.onScreen);
    reader.ReadNumber("world-cells", "cell-size", data.worldCells.cellSize);
    reader.ReadNumber("world-cells", "cells-per-row", data.worldCells.cellsPerRow);
    reader.ReadNumber("world-cells", "cell-scale-variable", data.worldCells.cellScaleVariable);


    Sound& sound = data.sound;
    reader.ReadNumber("sound", "set-volume-function", sound.setVolumeFunction);
    reader.ReadNumber("sound", "set-music-volume-function", sound.setMusicVolumeFunction);

    Hooks& hooks = data.hooks;
    reader.ReadPatchedFunction("hooks", "server-init", hooks.serverInit, data.signatures);
    reader.ReadPatchedFunction("hooks", "update-objects", hooks.updateObjects, data.signatures);
    reader.ReadPatchedFunction("hooks", "pass-to-map", hooks.passToMap, data.signatures);
    reader.ReadPatchedFunction("hooks", "passage-collect", hooks.passageCollect, data.signatures);
    reader.ReadPatchedFunction("hooks", "set-game-time", hooks.setGameTime, data.signatures);
    reader.ReadPatchedFunction("hooks", "create-object", hooks.createObject, data.signatures);
    reader.ReadPatchedFunction("hooks", "register-object", hooks.registerObject, data.signatures);
    reader.ReadPatchedFunction("hooks", "lua-create-object", hooks.luaCreateObject, data.signatures);
    reader.ReadPatchedFunction("hooks", "free-slot", hooks.freeSlot, data.signatures);
    reader.ReadPatchedFunction("hooks", "reset-slots", hooks.resetSlots, data.signatures);
    reader.ReadPatchedFunction("hooks", "spawn-wanderer", hooks.spawnWanderer, data.signatures);
    reader.ReadPatchedFunction("hooks", "settlement-spawn-vehicle", hooks.settlementSpawnVehicle, data.signatures);
    reader.ReadPatchedFunction("hooks", "infection-zone-update", hooks.infectionZoneUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "barricade-load-from-xml", hooks.barricadeLoadFromXml, data.signatures);
    reader.ReadPatchedFunction("hooks", "static-auto-gun-think", hooks.staticAutoGunThink, data.signatures);
    reader.ReadPatchedFunction("hooks", "static-auto-gun-damage", hooks.staticAutoGunDamage, data.signatures);
    reader.ReadPatchedFunction("hooks", "static-auto-gun-die", hooks.staticAutoGunDie, data.signatures);
    reader.ReadPatchedFunction("hooks", "infection-team-think", hooks.infectionTeamThink, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-hello-reply", hooks.dialogHelloReply, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-npc-answer-call", hooks.dialogNpcAnswerCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-player-replies", hooks.dialogPlayerReplies, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-job-line-reply", hooks.dialogJobLineReply, data.signatures);
    reader.ReadPatchedFunction("hooks", "cinema-panel-base-draw-call", hooks.cinemaPanelBaseDrawCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-set-destination", hooks.vehicleSetDestination, data.signatures);
    reader.ReadPatchedFunction("hooks", "team-decision-step", hooks.teamDecisionStep, data.signatures);
    reader.ReadPatchedFunction("hooks", "trigger-update", hooks.triggerUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "trigger-activate", hooks.triggerActivate, data.signatures);
    reader.ReadPatchedFunction("hooks", "trigger-deactivate", hooks.triggerDeactivate, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss02-update", hooks.boss02Update, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss02-arm-update", hooks.boss02ArmUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss04-update", hooks.boss04Update, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss04-drone-update", hooks.boss04DroneUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "object-damage", hooks.objectDamage, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss04-drone-damage", hooks.boss04DroneDamage, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss04-station-damage", hooks.boss04StationDamage, data.signatures);
    reader.ReadPatchedFunction("hooks", "part-play-action", hooks.partPlayAction, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss-load-explode", hooks.bossLoadExplode, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss-arm-turn", hooks.bossArmTurn, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss02-next-state", hooks.boss02NextState, data.signatures);
    reader.ReadPatchedFunction("hooks", "boss-arm-load-exploded", hooks.bossArmLoadExploded, data.signatures);
    reader.ReadBytePatch("hooks", "animated-node-drawn-check", hooks.animatedNodeDrawnCheck, data.signatures);
    reader.ReadPatchedFunction("hooks", "gun-set-target", hooks.gunSetTarget, data.signatures);
    reader.ReadPatchedFunction("hooks", "gun-reload", hooks.gunReload, data.signatures);
    reader.ReadPatchedFunction("hooks", "pump-messages", hooks.pumpMessages, data.signatures);
    reader.ReadPatchedFunction("hooks", "main-menu-setup", hooks.mainMenuSetup, data.signatures);
    reader.ReadPatchedFunction("hooks", "ui-strings-load-file", hooks.uiStringsLoadFile, data.signatures);
    reader.ReadPatchedFunction("hooks", "init-media", hooks.initMedia, data.signatures);
    reader.ReadPatchedFunction("hooks", "application-render-on", hooks.applicationRenderOn, data.signatures);
    reader.ReadPatchedFunction("hooks", "application-exit", hooks.applicationExit, data.signatures);
    reader.ReadPatchedFunction("hooks", "application-confine-cursor", hooks.applicationConfineCursor, data.signatures);
    reader.ReadPatchedFunction("hooks", "object-method-call", hooks.objectMethodCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "script-pcall-call", hooks.scriptProtectedCallCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "assertion-failed", hooks.assertionFailed, data.signatures);
    reader.ReadPatchedFunction("hooks", "dispatch-ui-message", hooks.dispatchUiMessage, data.signatures);
    reader.ReadPatchedFunction("hooks", "load-window-resource", hooks.loadWindowResource, data.signatures);
    reader.ReadPatchedFunction("hooks", "save-game", hooks.saveGame, data.signatures);
    reader.ReadPatchedFunction("hooks", "load-saved-game", hooks.loadSavedGame, data.signatures);
    reader.ReadPatchedFunction("hooks", "saves-manager-save-game", hooks.savesManagerSaveGame, data.signatures);
    reader.ReadPatchedFunction("hooks", "saves-manager-load-game", hooks.savesManagerLoadGame, data.signatures);
    reader.ReadPatchedFunction("hooks", "gun-set-firing", hooks.gunSetFiring, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-fire-gun", hooks.vehicleFireGun, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-ai-fire", hooks.vehicleAiFire, data.signatures);
    reader.ReadPatchedFunction("hooks", "object-is-enemy", hooks.objectIsEnemy, data.signatures);
    reader.ReadPatchedFunction("hooks", "find-enemies-repository-call", hooks.findEnemiesRepositoryCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "report-seen-enemies-repository-call", hooks.reportSeenEnemiesRepositoryCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "static-auto-gun-target-repository-call",
                               hooks.staticAutoGunTargetRepositoryCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "fire-at-nearest-target-repository-call",
                               hooks.fireAtNearestTargetRepositoryCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "open-file", hooks.openFile, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-set-headlights", hooks.vehicleSetHeadlights, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-get-unstuck-asked", hooks.vehicleGetUnstuckAsked, data.signatures);
    reader.ReadPatchedFunction("hooks", "ui-set-menu-look", hooks.uiSetMenuLook, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-set-horn", hooks.vehicleSetHorn, data.signatures);
    reader.ReadPatchedFunction("hooks", "horn-game-event-call", hooks.hornGameEventCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-update-aim", hooks.vehicleUpdateAim, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-die", hooks.vehicleDie, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-damage", hooks.vehicleDamage, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-collision", hooks.vehicleCollision, data.signatures);
    reader.ReadPatchedFunction("hooks", "wheel-break", hooks.wheelBreak, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-process-modifier", hooks.vehicleProcessModifier, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-drop-chest", hooks.vehicleDropChest, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-lua-set-custom-control", hooks.vehicleLuaSetCustomControl,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "lua-set-position", hooks.luaSetPosition, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-lua-set-position-on-ground", hooks.vehicleLuaSetPositionOnGround,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-set-part", hooks.vehicleSetPart, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-set-skin", hooks.vehicleSetSkin, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-update-physics", hooks.vehicleUpdatePhysics, data.signatures);
    reader.ReadPatchedFunction("hooks", "landscape-cells-update", hooks.landscapeCellsUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "server-physics-step", hooks.serverPhysicsStep, data.signatures);
    reader.ReadPatchedFunction("hooks", "physics-step-island", hooks.physicsStepIsland, data.signatures);
    reader.ReadPatchedFunction("hooks", "repository-put-into-chest", hooks.repositoryPutIntoChest, data.signatures);
    reader.ReadPatchedFunction("hooks", "object-set-parent-repository", hooks.objectSetParentRepository,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "object-set-parent", hooks.objectSetParent, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-article-update-call", hooks.workshopArticleUpdateCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-make-article", hooks.workshopMakeArticle, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-add-items", hooks.vehicleAddItems, data.signatures);
    reader.ReadPatchedFunction("hooks", "repository-remove-items-by-name", hooks.repositoryRemoveItemsByName,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-remove", hooks.vehicleRemove, data.signatures);
    reader.ReadPatchedFunction("hooks", "repository-remove-items", hooks.repositoryRemoveItems, data.signatures);
    reader.ReadPatchedFunction("hooks", "remove-all-objects", hooks.removeAllObjects, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-add-object", hooks.vehicleAddObject, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-load-from-xml", hooks.workshopLoadFromXml, data.signatures);
    reader.ReadPatchedFunction("hooks", "repository-load-from-xml", hooks.repositoryLoadFromXml, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-generate-guns", hooks.workshopGenerateGuns, data.signatures);
    reader.ReadPatchedFunction("hooks", "take-all-from-chests", hooks.takeAllFromChests, data.signatures);
    reader.ReadPatchedFunction("hooks", "map-info-record-prices", hooks.mapInfoRecordPrices, data.signatures);
    reader.ReadPatchedFunction("hooks", "caravan-team-update", hooks.caravanTeamUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "inventory-window-show", hooks.inventoryWindowShow, data.signatures);
    reader.ReadPatchedFunction("hooks", "inventory-window-hide", hooks.inventoryWindowHide, data.signatures);
    reader.ReadPatchedFunction("hooks", "driving-camera-call", hooks.drivingCameraCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "target-info-vehicle-call", hooks.targetInfoVehicleCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "target-info-target-call", hooks.targetInfoTargetCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "player-controls-vehicle-call", hooks.playerControlsVehicleCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "pause", hooks.pause, data.signatures);
    reader.ReadPatchedFunction("hooks", "unpause", hooks.unpause, data.signatures);
    data.application.unpause = hooks.unpause.address;
    reader.ReadPatchedFunction("hooks", "breakable-object-set-state", hooks.breakableObjectSetState, data.signatures);
    reader.ReadPatchedFunction("hooks", "town-open-gate", hooks.townOpenGate, data.signatures);
    reader.ReadPatchedFunction("hooks", "town-close-gate", hooks.townCloseGate, data.signatures);
    reader.ReadPatchedFunction("hooks", "town-open-gate-to-player", hooks.townOpenGateToPlayer, data.signatures);
    reader.ReadPatchedFunction("hooks", "town-cinematic-end", hooks.townCinematicEnd, data.signatures);
    reader.ReadPatchedFunction("hooks", "town-leave-town", hooks.townLeaveTown, data.signatures);
    reader.ReadPatchedFunction("hooks", "town-start-entry-cinematic", hooks.townStartEntryCinematic, data.signatures);
    reader.ReadPatchedFunction("hooks", "ui-leave-town", hooks.uiLeaveTown, data.signatures);
    reader.ReadPatchedFunction("hooks", "mother-panel-after-leave", hooks.motherPanelAfterLeave, data.signatures);
    reader.ReadPatchedFunction("hooks", "collision-dispatch", hooks.collisionDispatch, data.signatures);
    reader.ReadPatchedFunction("hooks", "collision-pass", hooks.collisionPass, data.signatures);
    reader.ReadPatchedFunction("hooks", "cinematic-skip", hooks.cinematicSkip, data.signatures);
    reader.ReadPatchedFunction("hooks", "cinematic-wait", hooks.cinematicWait, data.signatures);
    reader.ReadPatchedFunction("hooks", "server-raise-game-event", hooks.serverRaiseGameEvent, data.signatures);
    reader.ReadPatchedFunction("hooks", "cinematic-play", hooks.cinematicPlay, data.signatures);
    reader.ReadPatchedFunction("hooks", "cinematic-fly-around", hooks.cinematicFlyAround, data.signatures);
    reader.ReadPatchedFunction("hooks", "cinematic-lua-start", hooks.cinematicLuaStart, data.signatures);
    reader.ReadPatchedFunction("hooks", "lua-update-cinematic", hooks.luaUpdateCinematic, data.signatures);
    reader.ReadPatchedFunction("hooks", "lua-change-mode", hooks.luaChangeMode, data.signatures);
    reader.ReadPatchedFunction("hooks", "cinema-panel-add-message", hooks.cinemaPanelAddMessage, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-refuel-all", hooks.workshopRefuelAll, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-repair-all", hooks.workshopRepairAll, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-recharge-all", hooks.workshopRechargeAll, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-repair-item", hooks.workshopRepairItem, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-refuel-item", hooks.workshopRefuelItem, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-recharge-item", hooks.workshopRechargeItem, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-buy-skin", hooks.workshopBuySkin, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-skin-window-hide", hooks.workshopSkinWindowHide, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-trade-window-command", hooks.workshopTradeWindowCommand,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-trade-window-open", hooks.workshopTradeWindowOpen, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-trade-window-refresh", hooks.workshopTradeWindowRefresh,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "ui-window-show", hooks.uiWindowShow, data.signatures);
    reader.ReadPatchedFunction("hooks", "ui-window-hide", hooks.uiWindowHide, data.signatures);
    reader.ReadPatchedFunction("hooks", "hud-refresh-counter", hooks.hudRefreshCounter, data.signatures);
    reader.ReadPatchedFunction("hooks", "help-show", hooks.helpShow, data.signatures);
    reader.ReadPatchedFunction("hooks", "item-info-fill", hooks.itemInfoFill, data.signatures);
    reader.ReadPatchedFunction("hooks", "info-window-draw", hooks.infoWindowDraw, data.signatures);
    reader.ReadPatchedFunction("hooks", "item-window-highlight", hooks.itemWindowHighlight, data.signatures);
    reader.ReadPatchedFunction("hooks", "item-window-unhighlight", hooks.itemWindowUnhighlight, data.signatures);
    reader.ReadPatchedFunction("hooks", "window-move-child-to-front", hooks.windowMoveChildToFront, data.signatures);
    reader.ReadPatchedFunction("hooks", "workshop-trade-window-reset", hooks.workshopTradeWindowReset,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "item-window-message", hooks.itemWindowMessage, data.signatures);
    reader.ReadPatchedFunction("hooks", "shop-buy-ware", hooks.shopBuyWare, data.signatures);
    reader.ReadPatchedFunction("hooks", "radar-allow-nav-points", hooks.radarAllowNavPoints, data.signatures);
    reader.ReadPatchedFunction("hooks", "radio-first-see", hooks.radioFirstSee, data.signatures);
    reader.ReadPatchedFunction("hooks", "radar-allow-vehicles", hooks.radarAllowVehicles, data.signatures);
    reader.ReadPatchedFunction("hooks", "radar-allow-turrets", hooks.radarAllowTurrets, data.signatures);
    reader.ReadPatchedFunction("hooks", "radar-allow-distances", hooks.radarAllowDistances, data.signatures);
    reader.ReadPatchedFunction("hooks", "radar-set-scan-radius", hooks.radarSetScanRadius, data.signatures);
    reader.ReadPatchedFunction("hooks", "game-impulse-input-event", hooks.gameImpulseInputEvent, data.signatures);
    reader.ReadPatchedFunction("hooks", "game-impulse-set-state", hooks.gameImpulseSetState, data.signatures);
    reader.ReadPatchedFunction("hooks", "weather-apply", hooks.weatherApply, data.signatures);
    reader.ReadPatchedFunction("hooks", "weather-load-state", hooks.weatherLoadState, data.signatures);
    reader.ReadPatchedFunction("hooks", "options-on-hide", hooks.optionsOnHide, data.signatures);
    reader.ReadPatchedFunction("hooks", "physic-obj-woke-call", hooks.physicObjectWokeCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "physic-obj-slept-call", hooks.physicObjectSleptCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-break-off-part", hooks.vehicleBreakOffPart, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-blow-off-part", hooks.vehicleBlowOffPart, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-part-damage-group", hooks.vehiclePartDamageGroup, data.signatures);
    reader.ReadPatchedFunction("hooks", "vehicle-part-repair-groups", hooks.vehiclePartRepairGroups, data.signatures);
    reader.ReadPatchedFunction("hooks", "quest-taken", hooks.questTaken, data.signatures);
    reader.ReadPatchedFunction("hooks", "quest-complete-status-changed", hooks.questCompleteStatusChanged,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "quest-can-be-given", hooks.questCanBeGiven, data.signatures);
    reader.ReadPatchedFunction("hooks", "quest-states-load", hooks.questStatesLoad, data.signatures);
    reader.ReadPatchedFunction("hooks", "take-quest-by-name", hooks.takeQuestByName, data.signatures);
    reader.ReadPatchedFunction("hooks", "complete-quest-by-name", hooks.completeQuestByName, data.signatures);
    reader.ReadPatchedFunction("hooks", "complete-quest-if-taken-by-name", hooks.completeQuestIfTakenByName,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "fail-quest-by-name", hooks.failQuestByName, data.signatures);
    reader.ReadPatchedFunction("hooks", "fail-quest-if-taken-by-name", hooks.failQuestIfTakenByName, data.signatures);
    reader.ReadPatchedFunction("hooks", "quest-time-out-call", hooks.questTimeOutCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "run-quest-script", hooks.runQuestScript, data.signatures);
    reader.ReadPatchedFunction("hooks", "add-quest-item", hooks.addQuestItem, data.signatures);
    reader.ReadPatchedFunction("hooks", "remove-quest-item", hooks.removeQuestItem, data.signatures);
    reader.ReadPatchedFunction("hooks", "npc-lua-set-spoken-count", hooks.npcLuaSetSpokenCount, data.signatures);
    reader.ReadPatchedFunction("hooks", "trigger-lua-set-variable", hooks.triggerLuaSetVariable, data.signatures);
    reader.ReadPatchedFunction("hooks", "journal-lua-add-history", hooks.journalLuaAddHistory, data.signatures);
    reader.ReadPatchedFunction("hooks", "journal-lua-add-book", hooks.journalLuaAddBook, data.signatures);
    reader.ReadPatchedFunction("hooks", "map-lua-add-known-level", hooks.mapLuaAddKnownLevel, data.signatures);
    reader.ReadPatchedFunction("hooks", "map-lua-add-visibility-circle", hooks.mapLuaAddVisibilityCircle,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "map-lua-add-visibility-rect", hooks.mapLuaAddVisibilityRect, data.signatures);
    reader.ReadPatchedFunction("hooks", "relationship-set-tolerance", hooks.relationshipSetTolerance, data.signatures);
    reader.ReadPatchedFunction("hooks", "relationship-inc-tolerance", hooks.relationshipIncTolerance, data.signatures);
    reader.ReadPatchedFunction("hooks", "relationship-load", hooks.relationshipLoad, data.signatures);
    reader.ReadPatchedFunction("hooks", "relationship-hurt-check-chassis-call", hooks.relationshipHurtCheckChassisCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "relationship-hurt-check-object-call", hooks.relationshipHurtCheckObjectCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "npc-talk-setup", hooks.npcTalkSetup, data.signatures);
    reader.ReadPatchedFunction("hooks", "npc-talk-close", hooks.npcTalkClose, data.signatures);
    reader.ReadPatchedFunction("hooks", "npc-talk-lua-show", hooks.npcTalkLuaShow, data.signatures);
    reader.ReadPatchedFunction("hooks", "npc-list-fill", hooks.npcListFill, data.signatures);
    reader.ReadPatchedFunction("hooks", "target-contour-set-call", hooks.targetContourSetCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "radar-vehicle-mark", hooks.radarVehicleMark, data.signatures);
    reader.ReadPatchedFunction("hooks", "local-map-player-mark", hooks.localMapPlayerMark, data.signatures);
    reader.ReadPatchedFunction("hooks", "local-map-destroy-call", hooks.localMapDestroyCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "target-info-name-color", hooks.targetInfoNameColor, data.signatures);
    reader.ReadPatchedFunction("hooks", "nav-point-add", hooks.navPointAdd, data.signatures);
    reader.ReadPatchedFunction("hooks", "nav-point-remove", hooks.navPointRemove, data.signatures);
    reader.ReadPatchedFunction("hooks", "map-visibility-open-cell", hooks.mapVisibilityOpenCell, data.signatures);
    reader.ReadPatchedFunction("hooks", "shot-muzzle-call", hooks.shotMuzzleCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "shot-direction-call", hooks.shotDirectionCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "shot-cone-call", hooks.shotConeCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "shot-ray-length-call", hooks.shotRayLengthCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "gun-try-shoot", hooks.gunTryShoot, data.signatures);
    reader.ReadPatchedFunction("hooks", "rocket-shot-muzzle-call", hooks.rocketShotMuzzleCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "rocket-shot-direction-call", hooks.rocketShotDirectionCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "plasma-shot-muzzle-call", hooks.plasmaShotMuzzleCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "plasma-shot-direction-call", hooks.plasmaShotDirectionCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "mortar-shot-muzzle-call", hooks.mortarShotMuzzleCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "mortar-shot-direction-call", hooks.mortarShotDirectionCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "mine-shot-position-call", hooks.mineShotPositionCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "mine-shot-direction-call", hooks.mineShotDirectionCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "collision-pass-space-collide-call", hooks.collisionPassSpaceCollideCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "near-callback-collide-call", hooks.nearCallbackCollideCall, data.signatures);
    reader.ReadPatchedFunction("hooks", "collision-near-callback", hooks.collisionNearCallback, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-run-reply-result", hooks.dialogRunReplyResult, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-player-pick", hooks.dialogPlayerPick, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-npc-line", hooks.dialogNpcLine, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-reply-line-enter", hooks.dialogReplyLineEnter, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-reply-line-leave", hooks.dialogReplyLineLeave, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialog-replies-key", hooks.dialogRepliesKey, data.signatures);
    reader.ReadPatchedFunction("hooks", "dialogs-load-file", hooks.dialogsLoadFile, data.signatures);
    reader.ReadPatchedFunction("hooks", "player-money-window-refresh", hooks.playerMoneyWindowRefresh,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "player-add-money", hooks.playerAddMoney, data.signatures);
    reader.ReadPatchedFunction("hooks", "message-box-show", hooks.messageBoxShow, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-set-status", hooks.dynamicQuestSetStatus, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-convoy-update", hooks.dynamicQuestConvoyUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-reach-update", hooks.dynamicQuestReachUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-destroy-update", hooks.dynamicQuestDestroyUpdate, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-message", hooks.dynamicQuestMessage, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-convoy-message", hooks.dynamicQuestConvoyMessage, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-reach-message", hooks.dynamicQuestReachMessage, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-destroy-message", hooks.dynamicQuestDestroyMessage, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-create", hooks.dynamicQuestCreate, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-hunt-finish", hooks.dynamicQuestHuntFinish, data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-reach-vehicle-call", hooks.dynamicQuestReachVehicleCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-kill-source-call", hooks.dynamicQuestKillSourceCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-hunt-kill-call", hooks.dynamicQuestHuntKillCall,
                               data.signatures);
    reader.ReadPatchedFunction("hooks", "dynamic-quest-convoy-vehicle-call", hooks.dynamicQuestConvoyVehicleCall,
                               data.signatures);
    reader.ReadTestPatches("test-patches", data.testPatches, data.signatures);

    reader.ReadKnownFunctions(data.signatures);
    reader.CheckEngineTypes();
    reader.ReadEngineTypeAddresses(data.engineTypeAddresses, data.signatures);

    if (!reader.GetError().empty())
    {
        errorMessage = reader.GetError();
        return std::nullopt;
    }

    // optional: without it only the render events are missing
    if (!reader.HasSection("renderer"))
    {
        data.rendererProblem = "no [renderer] section in " + PathText(filePath.filename());
    }
    else
    {
        FileReader rendererReader(parsed.table());
        Renderer renderer;
        rendererReader.ReadText("renderer", "module", renderer.moduleName);
        rendererReader.ReadNumber("renderer", "device-owner-variable", renderer.deviceOwnerVariable);
        rendererReader.ReadNumber("renderer", "device-offset", renderer.deviceOffset);
        rendererReader.ReadNumber("renderer", "view-matrices", renderer.viewMatrices);
        rendererReader.ReadNumber("renderer", "view-matrix-index", renderer.viewMatrixIndex);
        rendererReader.ReadNumber("renderer", "projection-matrices", renderer.projectionMatrices);
        rendererReader.ReadNumber("renderer", "projection-matrix-index", renderer.projectionMatrixIndex);
        // not hta.exe's code: checked where the DLL is loaded when patched, not with the signatures
        std::vector<CodeSignature> rendererCode;
        rendererReader.ReadPatchedFunction("renderer", "present", renderer.present, rendererCode);
        rendererReader.ReadPatchedFunction("renderer", "reset", renderer.reset, rendererCode);
        rendererReader.ReadPatchedFunction("renderer", "create-render-texture", renderer.createRenderTexture, rendererCode);
        if (rendererReader.GetError().empty())
        {
            data.renderer = std::move(renderer);
        }
        else
        {
            data.rendererProblem = rendererReader.GetError();
        }
    }

    // optional: without it only the mouse input event is missing
    if (!reader.HasSection("input"))
    {
        data.inputProblem = "no [input] section in " + PathText(filePath.filename());
    }
    else
    {
        FileReader inputReader(parsed.table());
        Input input;
        inputReader.ReadText("input", "module", input.moduleName);
        // not hta.exe's code either
        std::vector<CodeSignature> inputCode;
        inputReader.ReadPatchedFunction("input", "update", input.update, inputCode);
        inputReader.ReadPatchedFunction("input", "get-axis", input.getAxis, inputCode);
        inputReader.ReadPatchedFunction("input", "add-keyboard-event", input.addKeyboardEvent, inputCode);
        inputReader.ReadNumber("input", "keyboard-event-size", input.keyboardEventSize);
        inputReader.ReadNumber("input", "keyboard-event-key", input.keyboardEventKey);
        inputReader.ReadNumber("input", "keyboard-event-shift", input.keyboardEventShift);
        inputReader.ReadNumber("input", "keyboard-event-pressed", input.keyboardEventPressed);
        if (inputReader.GetError().empty())
        {
            data.input = std::move(input);
        }
        else
        {
            data.inputProblem = inputReader.GetError();
        }
    }

    // only in the community builds: without it their library.dll's log is not released
    if (reader.HasSection("library"))
    {
        FileReader libraryReader(parsed.table());
        Library library;
        libraryReader.ReadText("library", "module", library.moduleName);
        libraryReader.ReadNumber("library", "file-table", library.fileTable);
        libraryReader.ReadNumber("library", "file-table-blocks", library.fileTableBlocks);
        libraryReader.ReadNumber("library", "file-block-entries", library.fileBlockEntries);
        libraryReader.ReadNumber("library", "file-entry-size", library.fileEntrySize);
        libraryReader.ReadNumber("library", "file-entry-lock", library.fileEntryLock);
        libraryReader.ReadNumber("library", "file-entry-handle", library.fileEntryHandle);
        if (libraryReader.GetError().empty())
        {
            data.library = std::move(library);
        }
    }
    return data;
}

bool Protocol::MatchesRunningGame(std::string& errorMessage) const
{
    for (const CodeSignature& signature : signatures)
    {
        std::vector<std::byte> actual(signature.bytes.size());
        if (!CodePatcher::ReadCode(signature.address, actual) || actual != signature.bytes)
        {
            errorMessage = std::format("code of {} at {:#010x} differs", signature.name, signature.address);
            return false;
        }
    }
    return true;
}

void Protocol::SetCurrent(const Protocol* data)
{
    current = data;
    for (std::size_t index = 0; index < EngineTypes::addressCount; ++index)
    {
        const std::uintptr_t address =
            data != nullptr && index < data->engineTypeAddresses.size() ? data->engineTypeAddresses[index] : 0;
        const EngineTypes::AddressEntry& entry = EngineTypes::addressEntries[index];
        if (address == 0 || entry.registerCount == 0)
        {
            EngineTypes::addresses[index] = address;
            continue;
        }
        // its arguments in registers: called through a caller of CodePatcher's (made once, as the game starts)
        CodePatcher::RegisterConvention convention;
        for (std::uint8_t at = 0; at < entry.registerCount; ++at)
        {
            convention.registers.push_back(static_cast<CodePatcher::Register>(entry.registers[at]));
        }
        convention.stackArguments = entry.stackArguments;
        EngineTypes::addresses[index] = CodePatcher::MakeCaller(address, convention);
        if (EngineTypes::addresses[index] == 0)
        {
            // no memory for the caller: a call of it would jump to 0
            Log::Write("engine types: no caller for [{}] {} (out of executable memory)", entry.section, entry.key);
        }
    }
}

std::optional<Protocol> Protocol::ReadForRunningGame(const std::filesystem::path& engineDirectory,
                                                     std::string& errorMessage)
{
    std::error_code directoryError;
    std::vector<std::filesystem::path> files;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(engineDirectory, directoryError))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".toml")
        {
            files.push_back(entry.path());
        }
    }
    if (directoryError || files.empty())
    {
        errorMessage = "no engine data files (*.toml) in " + PathText(engineDirectory);
        return std::nullopt;
    }
    std::ranges::sort(files);

    std::string reasons;
    std::optional<Protocol> found;
    for (const std::filesystem::path& file : files)
    {
        std::string reason;
        std::optional<Protocol> data = ReadFile(file, reason);
        if (data && !data->done)
        {
            reason = "not done (done = false in its header): still being filled";
        }
        else if (data && data->MatchesRunningGame(reason))
        {
            if (found)
            {
                found->alsoMatching.push_back(PathText(file.filename()));
            }
            else
            {
                found = std::move(data);
            }
            continue;
        }
        reasons += std::format("\n  {}: {}", PathText(file.filename()), reason);
    }
    if (found)
    {
        return found;
    }
    errorMessage = "no engine data file matches this executable:" + reasons;
    return std::nullopt;
}
