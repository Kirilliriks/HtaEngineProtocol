// PlayerMoney.cpp

#include "engine/PlayerMoney.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Player.h"
#include "truxx/engine/ui/Wnd.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"

namespace Engine
{
    namespace
    {
        // Refresh: the window in eax
        const CodePatcher::RegisterConvention RefreshWindowConvention{{CodePatcher::Register::Eax}, 0};
    }

    bool PlayerMoney::Install(std::string& errorMessage)
    {
        return originalAddMoney != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.playerAddMoney, &AddMoneyHook, originalAddMoney, errorMessage);
    }

    bool PlayerMoney::InstallWindows(std::string& errorMessage)
    {
        return originalRefreshWindow != 0 ||
               CodePatcher::Install(Protocol::Get().hooks.playerMoneyWindowRefresh, RefreshWindowConvention,
                                    reinterpret_cast<const void*>(&RefreshWindowHook), originalRefreshWindow,
                                    errorMessage);
    }

    // A window whose init failed has no value box: it writes nothing, no event.
    void __stdcall PlayerMoney::RefreshWindowHook(std::uintptr_t window)
    {
        reinterpret_cast<RefreshWindowFunction>(originalRefreshWindow)(window);
        const Protocol& gameData = Protocol::Get();
        const auto valueWindow = EngineMemory::Read<std::uintptr_t>(window + gameData.player.moneyWindowValue);
        if (valueWindow == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_MoneyWindowRefreshed))
        {
            return;
        }
        EngineProtocolMoneyWindowRefreshedEvent event{hta::Wnd::At(window)->windowId,
                                                      reinterpret_cast<void*>(valueWindow)};
        EventDispatcher::Dispatch(EngineProtocolEvent_MoneyWindowRefreshed, &event);
    }

    void __fastcall PlayerMoney::AddMoneyHook(std::uintptr_t player, std::uintptr_t unused, std::int32_t amount)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_PlayerMoneyChange))
        {
            originalAddMoney(player, unused, amount);
            return;
        }
        EngineProtocolPlayerMoneyChangeEvent event{EngineProtocolWorkshopServiceStage_Before, amount,
                                                   hta::Player::At(player)->money};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_PlayerMoneyChange, &event) == EngineProtocolEventResult_Block)
        {
            return;
        }
        originalAddMoney(player, unused, amount);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        event.money = hta::Player::At(player)->money;
        EventDispatcher::Dispatch(EngineProtocolEvent_PlayerMoneyChange, &event);
    }
}
