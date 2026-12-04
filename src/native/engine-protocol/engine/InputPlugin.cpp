// InputPlugin.cpp

#include "engine/InputPlugin.h"

#include "protocol/Protocol.h"
#include "truxx/game/CMiracle3d.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"

#include <windows.h>

#include <cstring>
#include <format>
#include <utility>
#include <vector>

namespace Engine
{
    namespace
    {
        // One of the plugin's functions, at its offset from where the DLL is loaded.
        Protocol::PatchedFunction Loaded(std::uintptr_t inputBase, const Protocol::PatchedFunction& function)
        {
            Protocol::PatchedFunction loaded = function;
            loaded.address = inputBase + function.address;
            return loaded;
        }
    }

    bool InputPlugin::Install(std::string& errorMessage)
    {
        if (originalUpdate != nullptr)
        {
            return true;
        }
        const Protocol& data = Protocol::Get();
        if (!data.input)
        {
            errorMessage = data.inputProblem;
            return false;
        }
        const Protocol::Input& input = *data.input;
        const HMODULE inputModule = GetModuleHandleA(input.moduleName.c_str());
        if (inputModule == nullptr)
        {
            errorMessage = std::format("{} is not loaded", input.moduleName);
            return false;
        }
        const auto inputBase = reinterpret_cast<std::uintptr_t>(inputModule);
        // GetAxis first: Update's replacement relies on it
        if (!CodePatcher::Install(Loaded(inputBase, input.getAxis), &GetAxis, originalGetAxis, errorMessage) ||
            !CodePatcher::Install(Loaded(inputBase, input.update), &Update, originalUpdate, errorMessage))
        {
            errorMessage = std::format("{}: {}", input.moduleName, errorMessage);
            return false;
        }
        Log::Write("input: {} (loaded at {:#x}) Update / GetAxis patched", input.moduleName, inputBase);
        return true;
    }

    void __fastcall InputPlugin::Update(std::uintptr_t input, std::uintptr_t unused)
    {
        if (updateSkipped)
        {
            return;
        }
        originalUpdate(input, unused);
        frameMovement = std::exchange(pendingMovement, {});
        mouseBlocked = false;
        if (EventDispatcher::HasListeners(EngineProtocolEvent_MouseInput))
        {
            EngineProtocolMouseInputEvent event{ReadAxis(input, MouseDeltaXAxis), ReadAxis(input, MouseDeltaYAxis),
                                                ReadAxis(input, MouseWheelAxis),
                                                static_cast<std::uint32_t>(ReadAxis(input, MouseButtonsAxis))};
            mouseBlocked = EventDispatcher::Dispatch(EngineProtocolEvent_MouseInput, &event) == EngineProtocolEventResult_Block;
        }
    }

    // The buttons axis is written by the plugin's own thread at any time, so a block answers every
    // read instead of clearing the axes once.
    int __fastcall InputPlugin::GetAxis(std::uintptr_t input, std::uintptr_t, int index)
    {
        if (mouseBlocked && index >= MouseDeltaXAxis && index <= MouseButtonsAxis)
        {
            return 0;
        }
        return ReadAxis(input, index);
    }

    int InputPlugin::ReadAxis(std::uintptr_t input, int index)
    {
        const int value = originalGetAxis(input, 0, index);
        if (index >= MouseDeltaXAxis && index <= MouseWheelAxis)
        {
            return value + frameMovement[static_cast<std::size_t>(index - MouseDeltaXAxis)];
        }
        return index == MouseButtonsAxis ? value | static_cast<int>(injectedButtons) : value;
    }

    bool InputPlugin::InjectMouse(int deltaX, int deltaY, int wheel, std::uint32_t buttons)
    {
        if (std::string errorMessage; !Install(errorMessage))
        {
            Log::Write("input: no mouse input given: {}", errorMessage);
            return false;
        }
        pendingMovement[0] += deltaX;
        pendingMovement[1] += deltaY;
        pendingMovement[2] += wheel;
        injectedButtons = buttons;
        return true;
    }

    bool InputPlugin::InjectKey(int keyCode, bool pressed, bool shift)
    {
        const Protocol& data = Protocol::Get();
        if (!data.input || keyCode <= 0 || keyCode > 0xFF)
        {
            return false;
        }
        const Protocol::Input& layout = *data.input;
        const auto application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        const auto input = application != 0 ? reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::At(application)->input) : 0;
        const HMODULE inputModule = GetModuleHandleA(layout.moduleName.c_str());
        if (input == 0 || inputModule == nullptr || layout.keyboardEventSize == 0 ||
            layout.keyboardEventPressed + sizeof(std::int32_t) > layout.keyboardEventSize)
        {
            return false;
        }
        if (addKeyboardEvent == nullptr)
        {
            // called, not patched: its code is checked here once
            const Protocol::PatchedFunction add = Loaded(reinterpret_cast<std::uintptr_t>(inputModule), layout.addKeyboardEvent);
            std::vector<std::byte> code(add.code.size());
            if (add.code.empty() || !CodePatcher::ReadCode(add.address, code) || code != add.code)
            {
                Log::Write("input: {}'s add-keyboard-event does not match the engine data: no keys given", layout.moduleName);
                return false;
            }
            addKeyboardEvent = reinterpret_cast<AddKeyboardEventFunction>(add.address);
        }
        // the event as the plugin's thread makes it; its time stays 0 (the game does not read it)
        std::vector<std::byte> event(layout.keyboardEventSize);
        const auto key = static_cast<std::uint16_t>(keyCode | (shift ? layout.keyboardEventShift : 0));
        const std::int32_t down = pressed ? 1 : 0;
        std::memcpy(event.data() + layout.keyboardEventKey, &key, sizeof(key));
        std::memcpy(event.data() + layout.keyboardEventPressed, &down, sizeof(down));
        addKeyboardEvent(input, 0, event.data());
        return true;
    }
}
