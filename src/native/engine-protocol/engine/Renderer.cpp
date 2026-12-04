// Renderer.cpp

#include "engine/Renderer.h"

#include "protocol/Protocol.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"

#include <windows.h>
#include <d3d9.h>

#include <format>

namespace Engine
{
    namespace
    {
        // One of the renderer's functions, at its offset from where the DLL is loaded.
        Protocol::PatchedFunction Loaded(std::uintptr_t rendererBase, const Protocol::PatchedFunction& function)
        {
            Protocol::PatchedFunction loaded = function;
            loaded.address = rendererBase + function.address;
            return loaded;
        }
    }

    bool Renderer::Install(std::string& errorMessage)
    {
        if (originalPresent != nullptr)
        {
            return true;
        }
        const Protocol& data = Protocol::Get();
        if (!data.renderer)
        {
            errorMessage = data.rendererProblem;
            return false;
        }
        const Protocol::Renderer& renderer = *data.renderer;
        const HMODULE rendererModule = GetModuleHandleA(renderer.moduleName.c_str());
        if (rendererModule == nullptr)
        {
            errorMessage = std::format("{} is not loaded", renderer.moduleName);
            return false;
        }
        const auto rendererBase = reinterpret_cast<std::uintptr_t>(rendererModule);
        deviceOffset = renderer.deviceOffset;
        viewMatrices = renderer.viewMatrices;
        viewMatrixIndex = renderer.viewMatrixIndex;
        projectionMatrices = renderer.projectionMatrices;
        projectionMatrixIndex = renderer.projectionMatrixIndex;
        if (!CodePatcher::Install(Loaded(rendererBase, renderer.reset), &Reset, originalReset, errorMessage) ||
            !CodePatcher::Install(Loaded(rendererBase, renderer.present), &Present, originalPresent, errorMessage))
        {
            errorMessage = std::format("{}: {}", renderer.moduleName, errorMessage);
            return false;
        }
        deviceOwnerVariable = rendererBase + renderer.deviceOwnerVariable;
        const auto deviceOwner = EngineMemory::Read<std::uintptr_t>(deviceOwnerVariable);
        Log::Write("renderer: {} (loaded at {:#x}) Present / Reset patched; its Direct3D device now {}",
                   renderer.moduleName, rendererBase, deviceOwner == 0 ? nullptr : GetDirect3DDevice(deviceOwner));
        return true;
    }

    bool Renderer::InstallRenderTextureReferences(std::string& errorMessage)
    {
        const Protocol& data = Protocol::Get();
        if (!data.renderer)
        {
            errorMessage = data.rendererProblem;
            return false;
        }
        const HMODULE rendererModule = GetModuleHandleA(data.renderer->moduleName.c_str());
        if (rendererModule == nullptr)
        {
            errorMessage = std::format("{} is not loaded", data.renderer->moduleName);
            return false;
        }
        return data.hudColors.rendererAddTextureReference != 0 &&
               CodePatcher::Install(Loaded(reinterpret_cast<std::uintptr_t>(rendererModule), data.renderer->createRenderTexture),
                                    &CreateRenderTexture, originalCreateRenderTexture, errorMessage);
    }

    // The renderer shares one render texture among the windows of a size and counts no reference when it hands out
    // an existing one, though each caller later releases one: the texture would be freed under the windows still
    // drawing to it, and later windows of that size given its dead id. The reference added here makes every call
    // return one the caller owns. A newly made texture gets one more than it needs, so it stays until the renderer
    // ends: at most one per size, and the renderer's map of them never gives one up anyway.
    std::int32_t* __fastcall Renderer::CreateRenderTexture(std::uintptr_t renderer, std::uintptr_t unused,
                                                           std::int32_t* texture, std::int32_t size)
    {
        using AddReferenceFunction = void(__fastcall*)(std::uintptr_t renderer, std::uintptr_t unused, std::int32_t* texture);
        std::int32_t* const result = originalCreateRenderTexture(renderer, unused, texture, size);
        const auto table = EngineMemory::Read<std::uintptr_t>(renderer);
        reinterpret_cast<AddReferenceFunction>(
            EngineMemory::Read<std::uintptr_t>(table + Protocol::Get().hudColors.rendererAddTextureReference))(renderer, 0, result);
        return result;
    }

    void* Renderer::GetDirect3DDevice(std::uintptr_t rendererDevice)
    {
        return EngineMemory::Read<void*>(rendererDevice + deviceOffset);
    }

    void* Renderer::GetWindow()
    {
        const auto deviceOwner = deviceOwnerVariable != 0 ? EngineMemory::Read<std::uintptr_t>(deviceOwnerVariable) : 0;
        auto* const device = deviceOwner != 0 ? static_cast<IDirect3DDevice9*>(GetDirect3DDevice(deviceOwner)) : nullptr;
        D3DDEVICE_CREATION_PARAMETERS creation{};
        return device != nullptr && SUCCEEDED(device->GetCreationParameters(&creation)) ? creation.hFocusWindow : nullptr;
    }

    bool Renderer::GetViewProjection(float* matrix)
    {
        constexpr std::int32_t StackSize = 64;
        struct Matrix
        {
            float values[16];
        };
        const auto deviceOwner = deviceOwnerVariable != 0 ? EngineMemory::Read<std::uintptr_t>(deviceOwnerVariable) : 0;
        if (deviceOwner == 0 || viewMatrices == 0 || projectionMatrices == 0)
        {
            return false;
        }
        const auto view = EngineMemory::Read<std::int32_t>(deviceOwner + viewMatrixIndex);
        const auto projection = EngineMemory::Read<std::int32_t>(deviceOwner + projectionMatrixIndex);
        if (view < 0 || view >= StackSize || projection < 0 || projection >= StackSize)
        {
            return false;
        }
        const Matrix a = EngineMemory::Read<Matrix>(deviceOwner + viewMatrices + view * sizeof(Matrix));
        const Matrix b = EngineMemory::Read<Matrix>(deviceOwner + projectionMatrices + projection * sizeof(Matrix));
        for (int row = 0; row < 4; ++row)
        {
            for (int column = 0; column < 4; ++column)
            {
                float sum = 0.0f;
                for (int k = 0; k < 4; ++k)
                {
                    sum += a.values[row * 4 + k] * b.values[k * 4 + column];
                }
                matrix[row * 4 + column] = sum;
            }
        }
        return true;
    }

    int __fastcall Renderer::Present(std::uintptr_t rendererDevice, std::uintptr_t unused)
    {
        if (presentSkipped)
        {
            return 1;  // as the renderer's Present after a done Present of the device
        }
        if (EventDispatcher::HasListeners(EngineProtocolEvent_RenderPresent))
        {
            EngineProtocolRenderPresentEvent event{GetDirect3DDevice(rendererDevice)};
            EventDispatcher::Dispatch(EngineProtocolEvent_RenderPresent, &event);
        }
        lastPresentResult = originalPresent(rendererDevice, unused);
        ++presentsShown;
        return lastPresentResult;
    }

    std::string Renderer::DescribeState()
    {
        const auto deviceOwner = deviceOwnerVariable != 0 ? EngineMemory::Read<std::uintptr_t>(deviceOwnerVariable) : 0;
        auto* const device = deviceOwner != 0 ? static_cast<IDirect3DDevice9*>(GetDirect3DDevice(deviceOwner)) : nullptr;
        if (device == nullptr)
        {
            return std::format("{} frame(s) shown, no Direct3D device", presentsShown);
        }
        const HRESULT level = device->TestCooperativeLevel();
        std::string backBuffer = "unknown";
        if (IDirect3DSurface9* surface = nullptr; SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &surface)))
        {
            D3DSURFACE_DESC description{};
            if (SUCCEEDED(surface->GetDesc(&description)))
            {
                backBuffer = std::format("{}x{}", description.Width, description.Height);
            }
            surface->Release();
        }
        return std::format("{} frame(s) shown (the last Present: {}), the device {} ({:#x}), its back buffer {}",
                           presentsShown, lastPresentResult,
                           level == D3D_OK ? "ready" : level == D3DERR_DEVICELOST ? "lost" :
                           level == D3DERR_DEVICENOTRESET ? "lost, waiting for its Reset" : "in another state",
                           static_cast<std::uint32_t>(level), backBuffer);
    }

    int __fastcall Renderer::Reset(std::uintptr_t rendererDevice, std::uintptr_t unused)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_RenderReset))
        {
            return originalReset(rendererDevice, unused);
        }
        EngineProtocolRenderResetEvent event{GetDirect3DDevice(rendererDevice), EngineProtocolRenderReset_Before, 0};
        EventDispatcher::Dispatch(EngineProtocolEvent_RenderReset, &event);
        const int result = originalReset(rendererDevice, unused);
        event.phase = EngineProtocolRenderReset_After;
        event.result = result;
        EventDispatcher::Dispatch(EngineProtocolEvent_RenderReset, &event);
        return result;
    }
}
