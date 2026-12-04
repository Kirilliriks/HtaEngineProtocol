// ImGuiProvider.h - optional tool "imgui": a Dear ImGui window drawn on the game's picture
// (library engine-protocol-sdk-imgui, so only an extension that uses it links ImGui).
//
// The toggle key (~, the consoles' key) shows and hides it while the game's window is in front.
// It opens with the mouse and the keyboard: the game then gets no movement, wheel or button (its
// camera and cursor stay, its guns do not fire; MouseInputEvent blocked) and no key press (the
// window types them; KeyboardInputEvent blocked, releases still reach the game). The cursor key
// (Insert) gives the mouse and the keys back to the game and takes them again while the window
// stays open. By default it shows one window
// with what DrawContent draws and the latest lines of the extension's log. Override DrawContent
// (or DrawWindows for windows of your own, GetToggleKey, GetCursorKey, GetWindowTitle, MayShow)
// in a subclass and Register that:
//
//     class MyOverlay : public ImGuiProvider
//     {
//     protected:
//         const char* GetWindowTitle() const override { return "My extension"; }
//         void DrawContent() override { ImGui::TextUnformatted("hello"); }
//     };
//     Register(std::make_unique<MyOverlay>());
//
// It draws inside the renderer's Present (RenderPresentEvent), on the game's Direct3D 9 device,
// and rebuilds its video memory resources around a device reset (RenderResetEvent). Window
// positions are kept in data\extensions\<name>\imgui.ini. The mouse is read with GetCursorPos /
// GetAsyncKeyState (the game uses DirectInput), the wheel from the game window's messages, the
// keys and what they type from KeyboardInputEvent (the game's input plugin, as its edit boxes).
// Without MouseInputEvent (no [input] in the engine data) the game keeps the mouse, without
// KeyboardInputEvent the window gets no keys.
//
// DrawContent runs on the thread that draws, not in the tick: copy what it shows under a lock.

#pragma once

#include "tools/EngineTool.h"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <string>
#include <string_view>

struct IDirect3DDevice9;
struct ImGuiIO;

class ImGuiProvider : public EngineTool
{
public:
    ImGuiProvider() : EngineTool("imgui") {}

    bool Start(std::string& errorMessage) override;
    void Stop() override;

protected:
    virtual const char* GetWindowTitle() const { return "EngineProtocol"; }
    virtual int GetToggleKey() const { return VK_OEM_3; }  // the key left of 1 (` ~, Russian Ё)
    virtual std::string_view GetToggleKeyName() const { return "~"; }
    virtual int GetCursorKey() const { return VK_INSERT; }
    // Whether the window may show (asked on the thread that draws, every frame while it is shown and
    // at the toggle key): false keeps the toggle key from showing it and hides it when shown.
    virtual bool MayShow() const { return true; }
    virtual std::string_view GetCursorKeyName() const { return "Insert"; }

    // Everything drawn in a frame; by default the main window and the demo window.
    virtual void DrawWindows();

    // The main window's own part, above the log.
    virtual void DrawContent() {}

    // true (by default): the main window has the demo window checkbox, the toggle key's hint and
    // the log (a "Log" header) below DrawContent. false: DrawContent draws the whole window, with
    // DrawWindowControls and DrawLogLines where it wants them (e.g. in tabs of its own).
    virtual bool DrawsLogBelowContent() const { return true; }

    // The latest log lines, in a child area that fills the rest of the window.
    void DrawLog();
    // The same without the "Log" header.
    void DrawLogLines();
    // The "Dear ImGui demo window" checkbox and the keys' hint.
    void DrawWindowControls();

private:
    void OnRenderPresent(const RenderPresentEvent& event);
    void OnRenderReset(const RenderResetEvent& event);
    EventResult OnMouseInput(const MouseInputEvent& event);
    EventResult OnKeyboardInput(const KeyboardInputEvent& event);
    bool InitializeImGui(IDirect3DDevice9* device, float backBufferHeight);
    void DrawFrame(IDirect3DDevice9* device);
    void UpdateKeys();
    bool IsKeyPressed(int virtualKey, bool& wasDown) const;
    void FeedMouse(ImGuiIO& io, float backBufferWidth, float backBufferHeight);
    void FeedKeys(ImGuiIO& io);
    bool IsGameWindowInFront() const;
    static LRESULT CALLBACK OverlayWindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

    // Everything below is used by the thread that draws (inside Present).
    std::string iniFilePath;
    IDirect3DDevice9* overlayDevice = nullptr;  // the game's device, once its first Present came
    HWND gameWindow = nullptr;
    bool imGuiReady = false;
    bool visible = false;
    bool mouseCaptured = false;  // the window has the mouse and the keys (the game does not)
    bool keysFed = false;        // ImGui got keys since the window last took them
    bool toggleKeyWasDown = false;
    bool cursorKeyWasDown = false;
    bool backBufferFailureLogged = false;
    bool showDemoWindow = false;
    std::chrono::steady_clock::time_point lastFrameTime;

    // set by the drawing, read by OnMouseInput and OnKeyboardInput (main thread)
    std::atomic<bool> gameInputBlocked = false;
};
