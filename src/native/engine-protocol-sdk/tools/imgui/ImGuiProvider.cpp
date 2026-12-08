// ImGuiProvider.cpp

#include "tools/imgui/ImGuiProvider.h"
#include "tools/PathText.h"

#include "EngineProtocol.h"
#include "logging/Log.h"

#include <d3d9.h>
#include <float.h>

#include <imgui.h>
#include <imgui_impl_dx9.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <format>
#include <mutex>
#include <vector>

namespace
{
    constexpr std::size_t MaximumLogLines = 500;
    constexpr float ReferenceScreenHeight = 800.0f;  // text is scaled up on taller pictures

    // The game window's procedure is replaced once per process (one overlay at a time: the
    // "imgui" tool has one owner).
    WNDPROC originalWindowProcedure = nullptr;
    std::atomic<int> mouseWheelSteps = 0;  // added by the window procedure, taken by the drawing

    // Written by the log (any thread), read by the drawing.
    std::mutex logMutex;
    std::deque<std::string> logLines;

    void AddLogLine(std::string_view line)
    {
        const std::lock_guard lock(logMutex);
        logLines.emplace_back(line);
        if (logLines.size() > MaximumLogLines)
        {
            logLines.pop_front();
        }
    }

    bool IsKeyDown(int virtualKey)
    {
        return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
    }

    // Written by OnKeyboardInput (main thread) while the window has the keys, taken by the drawing.
    std::mutex keysMutex;
    std::vector<KeyboardInputEvent> keyEvents;

    // ImGui's key for a DirectInput key code (KeyboardInputEvent::keyCode); ImGuiKey_None for others.
    ImGuiKey ToImGuiKey(int keyCode)
    {
        struct KeyName
        {
            int keyCode;
            ImGuiKey key;
        };
        static constexpr KeyName Keys[] = {
            {0x01, ImGuiKey_Escape},     {0x0E, ImGuiKey_Backspace},  {0x0F, ImGuiKey_Tab},
            {0x1C, ImGuiKey_Enter},      {0x9C, ImGuiKey_KeypadEnter}, {0x39, ImGuiKey_Space},
            {0xC7, ImGuiKey_Home},       {0xC8, ImGuiKey_UpArrow},    {0xC9, ImGuiKey_PageUp},
            {0xCB, ImGuiKey_LeftArrow},  {0xCD, ImGuiKey_RightArrow}, {0xCF, ImGuiKey_End},
            {0xD0, ImGuiKey_DownArrow},  {0xD1, ImGuiKey_PageDown},   {0xD2, ImGuiKey_Insert},
            {0xD3, ImGuiKey_Delete},     {0x1D, ImGuiKey_LeftCtrl},   {0x9D, ImGuiKey_RightCtrl},
            {0x2A, ImGuiKey_LeftShift},  {0x36, ImGuiKey_RightShift}, {0x38, ImGuiKey_LeftAlt},
            {0xB8, ImGuiKey_RightAlt},
            // the letters, for the shortcuts (Ctrl+A, C, V, X, Y, Z)
            {0x1E, ImGuiKey_A}, {0x30, ImGuiKey_B}, {0x2E, ImGuiKey_C}, {0x20, ImGuiKey_D}, {0x12, ImGuiKey_E},
            {0x21, ImGuiKey_F}, {0x22, ImGuiKey_G}, {0x23, ImGuiKey_H}, {0x17, ImGuiKey_I}, {0x24, ImGuiKey_J},
            {0x25, ImGuiKey_K}, {0x26, ImGuiKey_L}, {0x32, ImGuiKey_M}, {0x31, ImGuiKey_N}, {0x18, ImGuiKey_O},
            {0x19, ImGuiKey_P}, {0x10, ImGuiKey_Q}, {0x13, ImGuiKey_R}, {0x1F, ImGuiKey_S}, {0x14, ImGuiKey_T},
            {0x16, ImGuiKey_U}, {0x2F, ImGuiKey_V}, {0x11, ImGuiKey_W}, {0x2D, ImGuiKey_X}, {0x15, ImGuiKey_Y},
            {0x2C, ImGuiKey_Z},
        };
        for (const KeyName& name : Keys)
        {
            if (name.keyCode == keyCode)
            {
                return name.key;
            }
        }
        return ImGuiKey_None;
    }

    // The modifier a left or right Ctrl / Shift / Alt key holds; ImGuiKey_None for other keys.
    ImGuiKey ToImGuiModifier(ImGuiKey key)
    {
        switch (key)
        {
        case ImGuiKey_LeftCtrl:
        case ImGuiKey_RightCtrl:
            return ImGuiMod_Ctrl;
        case ImGuiKey_LeftShift:
        case ImGuiKey_RightShift:
            return ImGuiMod_Shift;
        case ImGuiKey_LeftAlt:
        case ImGuiKey_RightAlt:
            return ImGuiMod_Alt;
        default:
            return ImGuiKey_None;
        }
    }
}

bool ImGuiProvider::Start(std::string& errorMessage)
{
    if (!RegisterListener<&ImGuiProvider::OnRenderPresent>() || !RegisterListener<&ImGuiProvider::OnRenderReset>())
    {
        errorMessage = "the renderer cannot be patched in this game build (see engine-protocol.log)";
        return false;
    }
    if (!RegisterListener<&ImGuiProvider::OnMouseInput>())
    {
        Log::Write("ImGui provider: the game keeps the mouse while the window is open (no MouseInputEvent, see "
                   "engine-protocol.log)");
    }
    if (!RegisterListener<&ImGuiProvider::OnKeyboardInput>())
    {
        Log::Write("ImGui provider: the window gets no keys, the game keeps them (no KeyboardInputEvent, see "
                   "engine-protocol.log)");
    }
    iniFilePath = PathText(EngineProtocol::GetDataDirectory() / "imgui.ini");  // ImGui takes file names in UTF-8
    Log::AddLineListener(&AddLogLine);
    return true;
}

void ImGuiProvider::Stop()
{
    EngineTool::Stop();
    Log::RemoveLineListener(&AddLogLine);
    if (gameWindow != nullptr && originalWindowProcedure != nullptr &&
        GetWindowLongPtrW(gameWindow, GWLP_WNDPROC) == reinterpret_cast<LONG_PTR>(&OverlayWindowProcedure))
    {
        SetWindowLongPtrW(gameWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(originalWindowProcedure));
        originalWindowProcedure = nullptr;
    }
    // The ImGui context stays: the game may still be drawing a last frame, and the process ends.
}

// ---- input --------------------------------------------------------------------------------

LRESULT CALLBACK ImGuiProvider::OverlayWindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_MOUSEWHEEL)
    {
        mouseWheelSteps += GET_WHEEL_DELTA_WPARAM(wParam) / WHEEL_DELTA;
    }
    return CallWindowProcW(originalWindowProcedure, window, message, wParam, lParam);
}

bool ImGuiProvider::IsGameWindowInFront() const
{
    return gameWindow != nullptr && GetForegroundWindow() == gameWindow;
}

// A key pressed (not held) while the game's window is in front.
bool ImGuiProvider::IsKeyPressed(int virtualKey, bool& wasDown) const
{
    const bool down = IsGameWindowInFront() && IsKeyDown(virtualKey);
    const bool pressed = down && !wasDown;
    wasDown = down;
    return pressed;
}

// The toggle key shows the window with the mouse and the keys (while MayShow); the cursor key
// moves them between the window and the game while it is shown.
void ImGuiProvider::UpdateKeys()
{
    if (IsKeyPressed(GetToggleKey(), toggleKeyWasDown))
    {
        visible = !visible && MayShow();
        mouseCaptured = visible;
    }
    else if (visible && !MayShow())
    {
        visible = false;
        mouseCaptured = false;
    }
    if (IsKeyPressed(GetCursorKey(), cursorKeyWasDown) && visible)
    {
        mouseCaptured = !mouseCaptured;
    }
    gameInputBlocked = imGuiReady && visible && mouseCaptured;
}

EventResult ImGuiProvider::OnMouseInput(const MouseInputEvent&)
{
    return gameInputBlocked ? EventResult::Block : EventResult::Continue;
}

// While the window has the keys every key goes to it; the game gets no press, but every release
// (a key held when the window took them comes up in the game).
EventResult ImGuiProvider::OnKeyboardInput(const KeyboardInputEvent& event)
{
    if (!gameInputBlocked)
    {
        return EventResult::Continue;
    }
    {
        const std::lock_guard lock(keysMutex);
        keyEvents.push_back(event);
    }
    return event.pressed != 0 ? EventResult::Block : EventResult::Continue;
}

// The keys pressed and released since the last frame, and what they typed.
void ImGuiProvider::FeedKeys(ImGuiIO& io)
{
    std::vector<KeyboardInputEvent> events;
    {
        const std::lock_guard lock(keysMutex);
        events.swap(keyEvents);
    }
    if (!mouseCaptured)
    {
        if (keysFed)
        {
            io.ClearInputKeys();  // nothing stays held in the window while the game has the keys
            keysFed = false;
        }
        return;
    }
    for (const KeyboardInputEvent& event : events)
    {
        const bool down = event.pressed != 0;
        if (const ImGuiKey key = ToImGuiKey(event.keyCode); key != ImGuiKey_None)
        {
            if (const ImGuiKey modifier = ToImGuiModifier(key); modifier != ImGuiKey_None)
            {
                io.AddKeyEvent(modifier, down);
            }
            io.AddKeyEvent(key, down);
            keysFed = true;
        }
        // the character is in the player's ANSI code page (Cyrillic in cp1251)
        const unsigned char character = static_cast<unsigned char>(event.character);
        if (down && character >= 0x20 && character != 0x7F)
        {
            wchar_t typed = 0;
            const char narrow = static_cast<char>(character);
            if (MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, &narrow, 1, &typed, 1) == 1)
            {
                io.AddInputCharacterUTF16(static_cast<ImWchar16>(typed));
            }
        }
    }
}

// The cursor in back buffer pixels (the picture is stretched to the window's client area).
void ImGuiProvider::FeedMouse(ImGuiIO& io, float backBufferWidth, float backBufferHeight)
{
    POINT cursor;
    RECT client;
    if (!mouseCaptured || !IsGameWindowInFront() || !GetCursorPos(&cursor) || !ScreenToClient(gameWindow, &cursor) ||
        !GetClientRect(gameWindow, &client) || client.right <= 0 || client.bottom <= 0)
    {
        io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        io.AddMouseButtonEvent(ImGuiMouseButton_Right, false);
        mouseWheelSteps = 0;
        return;
    }
    io.AddMousePosEvent(static_cast<float>(cursor.x) * backBufferWidth / static_cast<float>(client.right),
                        static_cast<float>(cursor.y) * backBufferHeight / static_cast<float>(client.bottom));
    io.AddMouseButtonEvent(ImGuiMouseButton_Left, IsKeyDown(VK_LBUTTON));
    io.AddMouseButtonEvent(ImGuiMouseButton_Right, IsKeyDown(VK_RBUTTON));
    if (const int wheelSteps = mouseWheelSteps.exchange(0); wheelSteps != 0)
    {
        io.AddMouseWheelEvent(0.0f, static_cast<float>(wheelSteps));
    }
}

// ---- windows ------------------------------------------------------------------------------

void ImGuiProvider::DrawWindows()
{
    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(520.0f, 560.0f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin(GetWindowTitle()))
    {
        DrawContent();
        if (DrawsLogBelowContent())
        {
            DrawWindowControls();
            DrawLog();
        }
    }
    ImGui::End();
    if (showDemoWindow)
    {
        ImGui::ShowDemoWindow(&showDemoWindow);
    }
}

void ImGuiProvider::DrawWindowControls()
{
    ImGui::Checkbox("Dear ImGui demo window", &showDemoWindow);
    const std::string hint = std::format("{} hides this, {} gives the mouse to the {}", GetToggleKeyName(),
                                         GetCursorKeyName(), mouseCaptured ? "game" : "window");
    ImGui::TextUnformatted(hint.data(), hint.data() + hint.size());
}

void ImGuiProvider::DrawLog()
{
    if (ImGui::CollapsingHeader("Log", ImGuiTreeNodeFlags_DefaultOpen))
    {
        DrawLogLines();
    }
}

void ImGuiProvider::DrawLogLines()
{
    if (ImGui::BeginChild("log", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar))
    {
        // follows new lines while scrolled to the end
        const bool atEnd = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();
        {
            const std::lock_guard lock(logMutex);
            for (const std::string& line : logLines)
            {
                ImGui::TextUnformatted(line.data(), line.data() + line.size());
            }
        }
        if (atEnd)
        {
            ImGui::SetScrollHereY(1.0f);
        }
    }
    ImGui::EndChild();
}

// ---- drawing ------------------------------------------------------------------------------

bool ImGuiProvider::InitializeImGui(IDirect3DDevice9* device, float backBufferHeight)
{
    D3DDEVICE_CREATION_PARAMETERS creation;
    if (SUCCEEDED(device->GetCreationParameters(&creation)))
    {
        gameWindow = creation.hFocusWindow;
    }
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = iniFilePath.c_str();
    ImGui::StyleColorsDark();
    ImGui::GetStyle().FontScaleMain = std::max(1.0f, backBufferHeight / ReferenceScreenHeight);
    if (!ImGui_ImplDX9_Init(device))
    {
        ImGui::DestroyContext();
        return false;
    }
    if (gameWindow != nullptr && originalWindowProcedure == nullptr)
    {
        originalWindowProcedure = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(gameWindow, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&OverlayWindowProcedure)));
    }
    lastFrameTime = std::chrono::steady_clock::now();
    return true;
}

// One overlay frame on top of the game's finished picture, before it is shown.
void ImGuiProvider::DrawFrame(IDirect3DDevice9* device)
{
    if (overlayDevice != nullptr && device != overlayDevice)
    {
        return;  // another device (not the game's first)
    }
    IDirect3DSurface9* backBuffer = nullptr;
    if (const HRESULT result = device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer); FAILED(result))
    {
        if (!backBufferFailureLogged)
        {
            backBufferFailureLogged = true;
            Log::Write("ImGui provider: the game's back buffer is not available (error {:#010x})",
                       static_cast<unsigned long>(result));
        }
        return;
    }
    D3DSURFACE_DESC backBufferDescription;
    backBuffer->GetDesc(&backBufferDescription);
    const float width = static_cast<float>(backBufferDescription.Width);
    const float height = static_cast<float>(backBufferDescription.Height);

    if (overlayDevice == nullptr)
    {
        overlayDevice = device;
        imGuiReady = InitializeImGui(device, height);
        Log::Write("ImGui provider {}: {} shows it ({}x{})", imGuiReady ? "ready" : "NOT started (ImGui DX9 setup failed)",
                   GetToggleKeyName(), backBufferDescription.Width, backBufferDescription.Height);
    }
    UpdateKeys();
    if (imGuiReady && !mouseCaptured)
    {
        FeedKeys(ImGui::GetIO());  // drops what came while the game took the keys back
    }
    if (!imGuiReady || !visible || device->TestCooperativeLevel() != D3D_OK)
    {
        backBuffer->Release();
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    const auto now = std::chrono::steady_clock::now();
    io.DeltaTime = std::clamp(std::chrono::duration<float>(now - lastFrameTime).count(), 0.0001f, 0.1f);
    lastFrameTime = now;
    io.DisplaySize = ImVec2(width, height);
    io.MouseDrawCursor = mouseCaptured;  // the game draws its own cursor, which stays where it was
    FeedMouse(io, width, height);
    FeedKeys(io);

    ImGui_ImplDX9_NewFrame();
    ImGui::NewFrame();
    DrawWindows();
    ImGui::Render();

    // the game may have left another render target set (a texture it drew into)
    IDirect3DSurface9* renderTarget = nullptr;
    device->GetRenderTarget(0, &renderTarget);
    if (renderTarget != backBuffer)
    {
        device->SetRenderTarget(0, backBuffer);
    }
    if (SUCCEEDED(device->BeginScene()))
    {
        ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
        device->EndScene();
    }
    if (renderTarget != nullptr)
    {
        if (renderTarget != backBuffer)
        {
            device->SetRenderTarget(0, renderTarget);
        }
        renderTarget->Release();
    }
    backBuffer->Release();
}

void ImGuiProvider::OnRenderPresent(const RenderPresentEvent& event)
{
    if (event.device != nullptr)
    {
        DrawFrame(static_cast<IDirect3DDevice9*>(event.device));
    }
}

// The overlay's buffers and textures live in video memory, which a Reset throws away.
void ImGuiProvider::OnRenderReset(const RenderResetEvent& event)
{
    if (!imGuiReady || event.device != overlayDevice)
    {
        return;
    }
    if (event.phase == EngineProtocolRenderReset_Before)
    {
        ImGui_ImplDX9_InvalidateDeviceObjects();
    }
    else if (event.result != 0)
    {
        ImGui_ImplDX9_CreateDeviceObjects();
    }
}
