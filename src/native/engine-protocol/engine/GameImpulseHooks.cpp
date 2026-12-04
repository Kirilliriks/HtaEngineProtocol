// GameImpulseHooks.cpp

#include "engine/GameImpulseHooks.h"

#include "truxx/engine/impulses/ImpulseEvent.h"
#include "truxx/engine/impulses/ImpulseStateNode.h"
#include "truxx/engine/impulses/gameimpulse.h"

#include "EngineProtocolApi.h"
#include "protocol/Protocol.h"
#include "truxx/game/CMiracle3d.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"

#include <algorithm>
#include <string>
#include <vector>

namespace Engine
{
    namespace
    {
        // InputEvent types ([game-impulse] event-type); the buttons' types run from the left one to the middle one
        constexpr std::int32_t KeyDown = hta::GameImpulse::KeyDownEvent;
        constexpr std::int32_t KeyUp = hta::GameImpulse::KeyUpEvent;
        constexpr std::int32_t LeftButton = hta::GameImpulse::LeftButtonEvent;
        constexpr std::int32_t MiddleButton = hta::GameImpulse::MiddleButtonEvent;
        constexpr std::int32_t Wheel = hta::GameImpulse::WheelEvent;

        // The impulse's node in the states map (null: none, or no impulse manager yet). The states' nodes have no
        // is-nil byte of their own: the leaves point back to the head.
        hta::ImpulseStateNode* FindStateNode(std::int32_t impulse)
        {
            const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
            hta::GameImpulse* const impulses = application != nullptr ? application->gameImpulse : nullptr;
            hta::ImpulseStateNode* const head = impulses != nullptr ? impulses->statesHead : nullptr;
            if (head == nullptr)
            {
                return nullptr;
            }
            hta::ImpulseStateNode* node = head->parent;  // the root
            for (int depth = 0; depth <= hta::MaximumTreeDepth && node != nullptr && node != head; ++depth)
            {
                if (node->impulse == impulse)
                {
                    return node;
                }
                node = impulse < node->impulse ? node->left : node->right;
            }
            return nullptr;
        }

        bool Contains(const std::vector<std::uint32_t>& impulses, std::int32_t impulse)
        {
            return impulse >= 0 && std::ranges::find(impulses, static_cast<std::uint32_t>(impulse)) != impulses.end();
        }
    }

    bool GameImpulseHooks::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.gameImpulseInputEvent, &OnInputEventHook, originalOnInputEvent,
                                    errorMessage);
    }

    bool GameImpulseHooks::SetInputEnabled(std::int32_t device, bool enabled)
    {
        if (device != EngineProtocolGameplayInput_Keyboard && device != EngineProtocolGameplayInput_Mouse)
        {
            return false;
        }
        if (!enabled)
        {
            if (std::string errorMessage; !Install(errorMessage))
            {
                Log::Write("game impulse: the gameplay input cannot be switched off: {}", errorMessage);
                return false;
            }
        }
        (device == EngineProtocolGameplayInput_Keyboard ? keyboardEnabled : mouseEnabled).store(enabled);
        return true;
    }

    bool GameImpulseHooks::IsInputEnabled(std::int32_t device)
    {
        if (device == EngineProtocolGameplayInput_Keyboard)
        {
            return keyboardEnabled.load();
        }
        return device == EngineProtocolGameplayInput_Mouse && mouseEnabled.load();
    }

    bool GameImpulseHooks::SetActionsBlocked(std::int32_t actions)
    {
        if (actions != 0)
        {
            if (std::string errorMessage; !CodePatcher::Install(Protocol::Get().hooks.gameImpulseSetState,
                                                                &SetImpulseStateHook, originalSetImpulseState,
                                                                errorMessage))
            {
                Log::Write("game impulse: the player's actions cannot be blocked: {}", errorMessage);
                return false;
            }
        }
        const std::int32_t newlyBlocked = actions & ~blockedActions.load();
        blockedActions.store(actions);
        ReleaseHeld(newlyBlocked);
        return true;
    }

    bool GameImpulseHooks::SetHandBrakeHeld(bool held)
    {
        const Protocol::GameImpulse& data = Protocol::Get().gameImpulse;
        if (data.handBrakeImpulse == 0)
        {
            Log::Write("game impulse: the hand brake cannot be held in this game build");
            return false;
        }
        if (held)
        {
            // the key's release must not let it go: the state's changes go through the patch
            if (std::string errorMessage; !CodePatcher::Install(Protocol::Get().hooks.gameImpulseSetState,
                                                                &SetImpulseStateHook, originalSetImpulseState,
                                                                errorMessage))
            {
                Log::Write("game impulse: the hand brake cannot be held: {}", errorMessage);
                return false;
            }
        }
        if (!held)
        {
            handBrakeHeld.store(false);  // also without a state: the patch lets the key's release through again
        }
        hta::ImpulseStateNode* const node = FindStateNode(static_cast<std::int32_t>(data.handBrakeImpulse));
        if (node == nullptr)
        {
            Log::Write("game impulse: the hand brake has no state (no impulse manager, or not bound)");
            return false;
        }
        handBrakeHeld.store(held);
        // its state only, as a release of held impulses writes it: the player's controls read it
        node->on = held ? 1 : 0;
        return true;
    }

    void GameImpulseHooks::ReleaseHeld(std::int32_t actions)
    {
        const Protocol::GameImpulse& data = Protocol::Get().gameImpulse;
        const auto release = [&data](const std::vector<std::uint32_t>& impulses)
        {
            for (const std::uint32_t impulse : impulses)
            {
                if (handBrakeHeld.load() && impulse == data.handBrakeImpulse)
                {
                    continue;
                }
                if (hta::ImpulseStateNode* const node = FindStateNode(static_cast<std::int32_t>(impulse));
                    node != nullptr && node->on != 0)
                {
                    node->on = 0;
                }
            }
        };
        if ((actions & EngineProtocolPlayerAction_Drive) != 0)
        {
            release(data.driveImpulses);
        }
        if ((actions & EngineProtocolPlayerAction_Fire) != 0)
        {
            release(data.fireImpulses);
        }
        if ((actions & EngineProtocolPlayerAction_Inventory) != 0)
        {
            release(data.inventoryImpulses);
        }
    }

    bool GameImpulseHooks::IsImpulseBlocked(std::int32_t impulse)
    {
        const std::int32_t actions = blockedActions.load();
        const Protocol::GameImpulse& data = Protocol::Get().gameImpulse;
        return ((actions & EngineProtocolPlayerAction_Drive) != 0 && Contains(data.driveImpulses, impulse)) ||
               ((actions & EngineProtocolPlayerAction_Fire) != 0 && Contains(data.fireImpulses, impulse)) ||
               ((actions & EngineProtocolPlayerAction_Inventory) != 0 && Contains(data.inventoryImpulses, impulse));
    }

    // A blocked impulse turned on, and the held hand brake turned off, answer 0, as the manager does
    // before it is inited.
    int __fastcall GameImpulseHooks::SetImpulseStateHook(std::uintptr_t impulses, std::uintptr_t unused,
                                                    std::uintptr_t event, std::uintptr_t target)
    {
        const hta::ImpulseEvent* const impulseEvent = event != 0 ? hta::ImpulseEvent::At(event) : nullptr;
        if (impulseEvent != nullptr && blockedActions.load() != 0 && impulseEvent->on != 0 &&
            IsImpulseBlocked(impulseEvent->impulse))
        {
            return 0;
        }
        if (impulseEvent != nullptr && handBrakeHeld.load() && impulseEvent->on == 0 &&
            impulseEvent->impulse == static_cast<std::int32_t>(Protocol::Get().gameImpulse.handBrakeImpulse))
        {
            return 0;
        }
        return originalSetImpulseState(impulses, unused, event, target);
    }

    // A dropped press answers 1, as the manager does for a key nothing is bound to.
    int __fastcall GameImpulseHooks::OnInputEventHook(std::uintptr_t impulses, std::uintptr_t unused, std::uintptr_t event,
                                                 std::uintptr_t argument)
    {
        const Protocol& data = Protocol::Get();
        const auto type = EngineMemory::Read<std::int32_t>(event + data.gameImpulse.eventType);
        if ((type == KeyDown || type == KeyUp) && EventDispatcher::HasListeners(EngineProtocolEvent_KeyboardInput))
        {
            EngineProtocolKeyboardInputEvent keyboardEvent{
                EngineMemory::Read<std::uint8_t>(event + data.gameImpulse.eventKeyCode), type == KeyDown ? 1 : 0,
                EngineMemory::Read<std::uint8_t>(event + data.gameImpulse.eventCharacter)};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_KeyboardInput, &keyboardEvent) ==
                    EngineProtocolEventResult_Block &&
                type == KeyDown)
            {
                return 1;
            }
        }
        if (type == KeyDown && !keyboardEnabled.load())
        {
            return 1;
        }
        if (!mouseEnabled.load())
        {
            const bool pressed = type >= LeftButton && type <= MiddleButton &&
                                 EngineMemory::Read<std::uint16_t>(event + data.gameImpulse.eventButtonState) != 0;
            if (pressed || type == Wheel)
            {
                return 1;
            }
        }
        return originalOnInputEvent(impulses, unused, event, argument);
    }
}
