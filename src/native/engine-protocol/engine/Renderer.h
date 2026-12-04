// Renderer.h
//
// The game's renderer plugin (dxrender9.dll, loaded by hta.exe before the input plugin, so its
// Direct3D 9 device exists when EngineProtocol starts). Its own Present (once per frame, after
// the game's picture is complete) and Reset (video memory resources released) are patched -
// [renderer] in the engine data file - to raise RenderPresentEvent and RenderResetEvent with
// the Direct3D device the renderer keeps. Patching the renderer's functions, not the device's
// function table: d3d9.dll keeps that table in the device object and rewrites it.

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class Renderer
    {
    public:
        Renderer() = delete;

        static bool Install(std::string& errorMessage);
        // Every window of a render texture's size holds a reference to it. Before the interface's windows exist.
        static bool InstallRenderTextureReferences(std::string& errorMessage);

        // Headless: Present returns as a done one without showing the frame.
        static void SetPresentSkipped(bool skipped) { presentSkipped = skipped; }
        // The window the renderer's Direct3D device draws into (HWND); null without a device.
        static void* GetWindow();
        // The top of the renderer's view stack times the top of its projection stack (16 floats,
        // row-major: clip = position * matrix), what the game's shaders get as mViewProj. False
        // without a device or with a stack index out of its range.
        static bool GetViewProjection(float* matrix);
        // A line for the log: the frames shown (Present) since CountPresents, the last Present's
        // result, the device's state (TestCooperativeLevel) and its back buffer's size.
        static std::string DescribeState();
        static void CountPresents() { presentsShown = 0; lastPresentResult = 0; }

    private:
        // int __thiscall CDevice::Present() / CDevice::Reset()
        static int __fastcall Present(std::uintptr_t rendererDevice, std::uintptr_t unused);
        static int __fastcall Reset(std::uintptr_t rendererDevice, std::uintptr_t unused);
        static std::int32_t* __fastcall CreateRenderTexture(std::uintptr_t renderer, std::uintptr_t unused,
                                                            std::int32_t* texture, std::int32_t size);
        static void* GetDirect3DDevice(std::uintptr_t rendererDevice);

        using DeviceFunction = int(__fastcall*)(std::uintptr_t rendererDevice, std::uintptr_t unused);
        static inline DeviceFunction originalPresent = nullptr;
        static inline DeviceFunction originalReset = nullptr;
        using CreateRenderTextureFunction = std::int32_t*(__fastcall*)(std::uintptr_t renderer, std::uintptr_t unused,
                                                                       std::int32_t* texture, std::int32_t size);
        static inline CreateRenderTextureFunction originalCreateRenderTexture = nullptr;
        static inline std::uint32_t deviceOffset = 0;
        static inline std::uint32_t viewMatrices = 0;
        static inline std::uint32_t viewMatrixIndex = 0;
        static inline std::uint32_t projectionMatrices = 0;
        static inline std::uint32_t projectionMatrixIndex = 0;
        static inline std::uintptr_t deviceOwnerVariable = 0;  // where the renderer keeps its CDevice*
        static inline bool presentSkipped = false;
        static inline std::uint32_t presentsShown = 0;  // since CountPresents
        static inline int lastPresentResult = 0;
    };
}
