// Radar.cpp

#include "engine/Radar.h"

#include "EngineProtocolApi.h"
#include "protocol/Protocol.h"
#include "truxx/game/uiWindows/MainWindows/RadarWnd.h"
#include "engine/UserInterface.h"
#include "extensions/EventDispatcher.h"
#include "memory/CodePatcher.h"

namespace Engine
{
    bool Radar::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.radarAllowNavPoints, &MethodHook<0>, originalMethods[0], errorMessage) &&
               CodePatcher::Install(hooks.radarAllowVehicles, &MethodHook<1>, originalMethods[1], errorMessage) &&
               CodePatcher::Install(hooks.radarAllowTurrets, &MethodHook<2>, originalMethods[2], errorMessage) &&
               CodePatcher::Install(hooks.radarAllowDistances, &MethodHook<3>, originalMethods[3], errorMessage) &&
               CodePatcher::Install(hooks.radarSetScanRadius, &MethodHook<4>, originalMethods[4], errorMessage);
    }

    template <std::size_t Method>
    int __fastcall Radar::MethodHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        const int result = originalMethods[Method](arguments, unused);
        if (EventDispatcher::HasListeners(EngineProtocolEvent_RadarChanged))
        {
            EngineProtocolRadarChangedEvent event{
                reinterpret_cast<void*>(UserInterface::GetWindow(hta::RadarWnd::WindowId))};
            EventDispatcher::Dispatch(EngineProtocolEvent_RadarChanged, &event);
        }
        return result;
    }
}
