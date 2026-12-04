// UserInterface.cpp

#include "engine/UserInterface.h"
#include "tools/PathText.h"
#include "truxx/game/uiWindows/MotherPanel.h"

#include "protocol/Protocol.h"
#include "truxx/engine/core/AIParamVector.h"
#include "truxx/engine/core/AIParam.h"
#include "truxx/engine/scene/servers/AnimatedModelBlock.h"
#include "truxx/engine/scene/servers/AnimatedModelEntry.h"
#include "truxx/engine/scene/servers/AnimatedModelItem.h"
#include "truxx/engine/scene/servers/AnimatedModelItemList.h"
#include "truxx/engine/scene/servers/serverAnimatedModel.h"
#include "truxx/game/uiWindows/MainWindows/RadarWnd.h"
#include "truxx/game/uiWindows/MotherPanel.h"
#include "truxx/game/uiWindows/NpcModelWnd.h"
#include "truxx/game/uiWindows/ItemModelWnd.h"
#include "truxx/game/uiWindows/ElectronicDigitalWnd.h"
#include "truxx/engine/ui/ComboBoxWnd.h"
#include "truxx/engine/AnimModel.h"
#include "truxx/game/uiWindows/ModelWnd.h"
#include "core/MemoryManager.h"
#include "truxx/engine/ui/UiSystem.h"
#include "truxx/engine/ui/GameUiManager.h"
#include "truxx/game/TruxxUiManager.h"
#include "engine/GameMemory.h"
#include "stringm3d.h"
#include "truxx/engine/ui/Wnd.h"
#include "truxx/game/CMiracle3d.h"
#include "truxx/engine/ui/StringsListBoxWnd.h"
#include "engine/OptionsWindow.h"
#include "engine/Texts.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"
#include "objects/EngineWindow.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <system_error>

namespace Engine
{
    namespace
    {

        using LoadLayoutFunction = int(__fastcall*)(std::uintptr_t window, const EngineStringArgument* file);
        // void __thiscall (renderer)::UiToScreen(float* x, float* y), ret 0x8
        using UiToScreenFunction = void(__fastcall*)(std::uintptr_t renderer, std::uintptr_t unused, float* x, float* y);

        constexpr std::uint32_t KeyDownMessageType = 7;  // [game-impulse] event-type: 7 a key went down

        // the HUD's refresh of its quest countdown: the HUD in esi
        const CodePatcher::RegisterConvention HudCounterConvention{{CodePatcher::Register::Esi}, 0};
        using HudRefreshCounterFunction = void(__stdcall*)(std::uintptr_t hud);
        using PlayAnimationFunction = int(__fastcall*)(std::uintptr_t player, std::uintptr_t unused, int animationId);

        EngineClassName WindowClass{"Wnd"};
        EngineClassName ListBoxClass{"StringsListBoxWnd"};
        EngineClassName ComboBoxClass{"ComboBoxWnd"};
        EngineClassName ModelWindowClass{"ItemModelWnd"};  // and its NpcModelWnd
        constexpr const char* DigitalWindowClassName = "ElectronicDigitalWnd";
        EngineClassName DigitalWindowClass{DigitalWindowClassName};

        const Protocol::UserInterface& Layout()
        {
            return Protocol::Get().userInterface;
        }

        std::uintptr_t ReadPointer(std::uintptr_t address)
        {
            return EngineMemory::Read<std::uintptr_t>(address);
        }

        void AddReference(std::uintptr_t window, int count)
        {
            hta::Wnd::At(window)->referenceCount += count;
        }

        // The window a UI manager base (GameUiManager) has under windowId, 0 for none.
        std::uintptr_t GetWindowOf(std::uintptr_t managerBase, int windowId)
        {
            hta::Wnd* window = nullptr;  // a counted reference: given back below, the manager keeps its own
            hta::GameUiManager::At(managerBase)->GetWindow(&window, windowId);
            if (window != nullptr)
            {
                AddReference(window->Address(), -1);
            }
            return window != nullptr ? window->Address() : 0;
        }
    }

    bool UserInterface::InstallCreation(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.loadWindowResource, &LoadWindowResource,
                                    originalLoadWindowResource, errorMessage);
    }

    bool UserInterface::InstallCommands(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.dispatchUiMessage, &DispatchUiMessage,
                                    originalDispatchUiMessage, errorMessage);
    }

    bool UserInterface::InstallShowing(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.uiWindowShow, &ShowWindowHook, originalShowWindow,
                                    errorMessage);
    }

    // Every top window shown (the manager's set-visible, a cutscene's panel): the listeners run
    // once it is a child of the root window.
    int __fastcall UserInterface::ShowWindowHook(std::uintptr_t base, std::uintptr_t unused, std::int32_t windowId,
                                                 std::int32_t a3, std::int32_t a4, std::int32_t pause,
                                                 std::uintptr_t out)
    {
        const int result = originalShowWindow(base, unused, windowId, a3, a4, pause, out);
        EngineProtocolWindowShownEvent event{windowId};
        EventDispatcher::Dispatch(EngineProtocolEvent_WindowShown, &event);
        return result;
    }

    bool UserInterface::InstallHiding(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.uiWindowHide, &HideWindowHook, originalHideWindow,
                                    errorMessage);
    }

    // Every top window hidden (the manager's set-visible, a window closing itself, the game's mode
    // changing): the listeners run once it is hidden.
    int __fastcall UserInterface::HideWindowHook(std::uintptr_t base, std::uintptr_t unused, std::int32_t windowId,
                                                 std::int32_t a2, std::int32_t a3, std::int32_t a4)
    {
        const int result = originalHideWindow(base, unused, windowId, a2, a3, a4);
        EngineProtocolWindowHiddenEvent event{windowId};
        EventDispatcher::Dispatch(EngineProtocolEvent_WindowHidden, &event);
        return result;
    }

    // looped null: the sound's own (its SoundInfo's Looped).
    bool UserInterface::PlaySound(const char* soundName)
    {
        hta::UiSystem* const system = hta::UiSystem::Instance();
        if (system == nullptr || soundName == nullptr)
        {
            return false;
        }
        const EngineStringArgument name{soundName};  // looked up by its text
        return system->PlaySound(reinterpret_cast<const hta::String*>(&name), nullptr) != -1;
    }

    // The engine's own choice (its key dispatch asks the same function).
    std::uintptr_t UserInterface::GetKeyboardWindow()
    {
        const Protocol& gameData = Protocol::Get();
        const Protocol::UserInterface& data = gameData.userInterface;
        // the root window is a part of the application object (not a pointer in it)
        const auto application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        const std::uintptr_t root =
            application != 0 ? reinterpret_cast<std::uintptr_t>(&hta::CMiracle3d::At(application)->rootWindow) : 0;
        if (root == 0 || data.keyboardWindow == 0)
        {
            return 0;
        }
        using KeyboardWindowFunction = std::uintptr_t(__fastcall*)(std::uintptr_t root, std::uintptr_t unused,
                                                                   std::uintptr_t focus);
        const auto focus = EngineMemory::Read<std::uintptr_t>(root + data.windowFocus);
        const std::uintptr_t window = reinterpret_cast<KeyboardWindowFunction>(data.keyboardWindow)(root, 0, focus);
        return window == root ? 0 : window;
    }

    std::uintptr_t UserInterface::GetManager()
    {
        const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        return application != nullptr ? reinterpret_cast<std::uintptr_t>(application->uiManager) : 0;
    }

    std::uintptr_t UserInterface::GetWindow(int windowId)
    {
        const std::uintptr_t manager = GetManager();
        return manager != 0
                   ? GetWindowOf(reinterpret_cast<std::uintptr_t>(&hta::TruxxUiManager::At(manager)->gameUiManager), windowId)
                   : 0;
    }

    int UserInterface::GetWindowId(const char* windowName)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || windowName == nullptr)
        {
            return -1;
        }
        const EngineStringArgument name{windowName};
        return hta::TruxxUiManager::At(manager)->GetWindowId(reinterpret_cast<const hta::String*>(&name));
    }

    std::uintptr_t UserInterface::CreateWindowFromLayout(const char* className, const char* layoutFile,
                                                        LayoutPlacement placement)
    {
        if (className == nullptr || layoutFile == nullptr)
        {
            return 0;
        }
        Texts::LoadWaiting();  // the layout's "^id^" captions may be an extension's texts
        const std::uintptr_t window = CreateObject(className);
        if (window == 0)
        {
            Log::Write("ui: no window class '{}'", className);
            return 0;
        }
        if (!EngineClass::OfObject(window).IsKindOf(WindowClass))
        {
            Log::Write("ui: '{}' is not a window class ({})", className, EngineClass::OfObject(window).DescribeChain());
            hta::Wnd::At(window)->Delete(1);
            return 0;
        }
        if (*layoutFile == '\0')
        {
            return window;  // as its constructor made it
        }
        // A layout may have a version for the 16:9 interface in a folder 16_9 beside it, as the game's
        // data\if\dialogs_16_9 is beside dialogs: it is written for that screen and is not mapped onto it.
        float screenWidth = LayoutWidth;
        float screenHeight = LayoutHeight;
        std::filesystem::path wideFile;
        if (GetScreenSize(screenWidth, screenHeight) && screenWidth == 1920.0f && screenHeight == 1080.0f)
        {
            const std::filesystem::path layoutPath(layoutFile);
            wideFile = layoutPath.parent_path() / "16_9" / layoutPath.filename();
            std::error_code ignored;
            if (!std::filesystem::exists(wideFile, ignored))
            {
                wideFile.clear();
            }
        }
        // (a path the ANSI code page cannot hold: the layout as it was asked for)
        const std::string wideFileText = PathAnsi(wideFile);
        const EngineStringArgument file{wideFileText.empty() ? layoutFile : wideFileText.c_str()};
        if (reinterpret_cast<LoadLayoutFunction>(Layout().loadLayout)(window, &file) == 0)
        {
            Log::Write("ui: window '{}' not loaded from '{}' (missing, or its top Node is not of that class; see "
                       "exmachina.log)",
                       className, layoutFile);
            hta::Wnd::At(window)->Delete(1);
            return 0;
        }
        if (wideFile.empty())
        {
            MapLayout(window, placement);
        }
        return window;
    }

    // As BarDlg makes an npc button's portrait from its layout's ModelWnd (0x0049C830): the window
    // by its class name, create-from-pattern (it joins the pattern's parent, in front), the pattern's
    // scale, translation and rotation, the translation as where the model rests
    // (item-set-base-translation; without it the window moves the model to 0 0 0, the camera
    // inside it), then flag bit 0, which NpcModelWnd's message handler (its idling on) needs.
    std::uintptr_t UserInterface::CreateModelWindow(std::uintptr_t pattern, const char* className)
    {
        if (pattern == 0 || className == nullptr)
        {
            return 0;
        }
        const std::uintptr_t window = CreateObject(className);
        if (window == 0)
        {
            Log::Write("ui: no window class '{}'", className);
            return 0;
        }
        if (!EngineClass::OfObject(window).IsKindOf(ModelWindowClass))
        {
            Log::Write("ui: '{}' is not a model window class ({})", className, EngineClass::OfObject(window).DescribeChain());
            hta::Wnd::At(window)->Delete(1);
            return 0;
        }
        if (hta::ItemModelWnd::At(window)->CreateFromPattern(hta::Wnd::At(pattern), 1) == 0)
        {
            Log::Write("ui: model window '{}' not made from its pattern (not a ModelWnd, or it has no parent; see "
                       "exmachina.log)",
                       className);
            hta::Wnd::At(window)->Delete(1);
            return 0;
        }
        hta::ModelWnd& model = *hta::ModelWnd::At(window);
        const hta::ModelWnd& source = *hta::ModelWnd::At(pattern);
        std::copy_n(source.translation, 3, model.translation);
        std::copy_n(source.rotation, 4, model.rotation);
        std::copy_n(source.scale, 3, model.scale);
        hta::ItemModelWnd::SetBaseTranslation(hta::ItemModelWnd::At(window), model.translation);
        hta::Wnd::At(window)->flags |= 1;
        return window;
    }

    bool UserInterface::GetScreenSize(float& width, float& height)
    {
        width = LayoutWidth;
        height = LayoutHeight;
        const Protocol::UserInterface& data = Layout();
        const std::uintptr_t application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        const std::uintptr_t renderer = application != 0 ? ReadPointer(application + data.renderer) : 0;
        float x = 1.0f;
        float y = 1.0f;
        if (renderer == 0 || !GetUiToScreenScale(x, y))
        {
            return false;
        }
        const auto screenWidth = EngineMemory::Read<std::int32_t>(renderer + data.rendererScreenWidth);
        const auto screenHeight = EngineMemory::Read<std::int32_t>(renderer + data.rendererScreenHeight);
        if (screenWidth <= 0 || screenHeight <= 0)
        {
            return false;
        }
        width = std::round(static_cast<float>(screenWidth) / x);
        height = std::round(static_cast<float>(screenHeight) / y);
        return true;
    }

    // the screen's size over the interface's
    bool UserInterface::GetUiToScreenScale(float& x, float& y)
    {
        x = 1.0f;
        y = 1.0f;
        const Protocol::UserInterface& data = Layout();
        const std::uintptr_t application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        const std::uintptr_t renderer = application != 0 ? ReadPointer(application + data.renderer) : 0;
        if (renderer == 0)
        {
            return false;
        }
        // the renderer has no engine type: its function table by the data's offset
        EngineTypes::Virtual<UiToScreenFunction>(reinterpret_cast<const void*>(renderer), data.rendererUiToScreenFunction)(
            renderer, 0, &x, &y);
        return x > 0.0f && y > 0.0f;
    }

    float UserInterface::GetLayoutScale()
    {
        float width = LayoutWidth;
        float height = LayoutHeight;
        GetScreenSize(width, height);
        return std::min(width / LayoutWidth, height / LayoutHeight);
    }

    // The window and its children from 1024 x 768 onto the interface's screen (see
    // LayoutPlacement); nothing on a 1024 x 768 screen.
    void UserInterface::MapLayout(std::uintptr_t window, LayoutPlacement placement)
    {
        float width = LayoutWidth;
        float height = LayoutHeight;
        if (!GetScreenSize(width, height) || (width == LayoutWidth && height == LayoutHeight))
        {
            return;
        }
        const float scale = std::min(width / LayoutWidth, height / LayoutHeight);
        // where a coordinate's side of the layout screen lies on the screen: its left or top edge
        // (0), its middle (1) or its right or bottom edge (2)
        const auto map = [scale](float value, float layoutLength, float length, int side)
        {
            return side == 0 ? value * scale
                 : side == 2 ? length - (layoutLength - value) * scale
                             : value * scale + (length - layoutLength * scale) * 0.5f;
        };
        const auto sideOf = [](float centre, float layoutLength)
        { return centre < layoutLength / 3.0f ? 0 : centre > layoutLength * 2.0f / 3.0f ? 2 : 1; };
        const auto isFullScreen = [](const EngineWindow::Rectangle& rectangle)
        { return rectangle.x == 0.0f && rectangle.y == 0.0f && rectangle.width == LayoutWidth && rectangle.height == LayoutHeight; };

        // onScreen: the window lies on the screen (the top one, a child of a full-screen window)
        // at the sides given; otherwise it scales inside its parent
        const auto mapWindow = [&](auto& self, EngineWindow* target, bool onScreen, int sideX, int sideY, int depth) -> void
        {
            const EngineWindow::Rectangle rectangle = target->GetRectangle();
            const bool fullScreen = onScreen && isFullScreen(rectangle);
            EngineWindow::Rectangle mapped{rectangle.x * scale, rectangle.y * scale, rectangle.width * scale,
                                           rectangle.height * scale};
            if (fullScreen)
            {
                mapped = {0.0f, 0.0f, width, height};
            }
            else if (onScreen)
            {
                mapped.x = map(rectangle.x, LayoutWidth, width, sideX);
                mapped.y = map(rectangle.y, LayoutHeight, height, sideY);
            }
            target->SetRectangle(mapped);
            if (depth < 32)
            {
                for (EngineWindow* child = target->GetFirstChild(); child != nullptr; child = child->GetNextSibling())
                {
                    self(self, child, fullScreen, 1, 1, depth + 1);
                }
            }
        };
        EngineWindow* const top = EngineWindow::At(window);
        const EngineWindow::Rectangle rectangle = top->GetRectangle();
        const bool byPosition = placement == LayoutPlacement::ByPosition;
        mapWindow(mapWindow, top, true, byPosition ? sideOf(rectangle.x + rectangle.width * 0.5f, LayoutWidth) : 1,
                  byPosition ? sideOf(rectangle.y + rectangle.height * 0.5f, LayoutHeight) : 1, 0);
    }

    int UserInterface::AddWindow(std::uintptr_t window)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || window == 0)
        {
            return -1;
        }
        // the window goes as a counted reference by value, which the function gives back
        AddReference(window, 1);
        int windowId = -1;
        const int added = hta::TruxxUiManager::At(manager)->AddWindow(hta::Wnd::At(window), &windowId, 0, 0);
        return added != 0 ? windowId : -1;
    }

    bool UserInterface::SetWindowVisible(int windowId, bool visible)
    {
        const std::uintptr_t manager = GetManager();
        // shown as the main menu shows its dialogs (0x004C17D0: 1, 1, 1, 0): the two after "show"
        // go to a modal window's DoModal (function table +0x70)
        const int modalArgument = visible ? 1 : 0;
        return manager != 0 &&
               hta::TruxxUiManager::At(manager)->SetVisible(windowId, visible ? 1 : 0, modalArgument, modalArgument, 0,
                                                            nullptr) != 0;
    }

    bool UserInterface::AddChildWindow(std::uintptr_t parent, std::uintptr_t child)
    {
        return parent != 0 && child != 0 &&
               hta::Wnd::At(parent)->AddChild(hta::Wnd::At(child)) != 0;
    }

    bool UserInterface::InstallToFront(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.windowMoveChildToFront, &MoveChildToFrontHook,
                                    originalMoveChildToFront, errorMessage);
    }

    // Every window the engine brings to the front of its parent (a window shown, a cutscene's
    // panel, the HUD switched on): the listeners run once it is the first child.
    void __fastcall UserInterface::MoveChildToFrontHook(std::uintptr_t parent, std::uintptr_t unused,
                                                        std::uintptr_t child)
    {
        originalMoveChildToFront(parent, unused, child);
        if (!movingOwn)
        {
            EngineProtocolWindowToFrontEvent event{reinterpret_cast<void*>(parent), reinterpret_cast<void*>(child)};
            EventDispatcher::Dispatch(EngineProtocolEvent_WindowToFront, &event);
        }
    }

    bool UserInterface::IsChildWindow(std::uintptr_t parent, std::uintptr_t child)
    {
        return parent != 0 && child != 0 && hta::Wnd::At(parent)->IsDirectChild(hta::Wnd::At(child));
    }

    bool UserInterface::MoveChildWindowToFront(std::uintptr_t parent, std::uintptr_t child)
    {
        // the engine asserts that it is a direct child: its parent, and in its parent's list of
        // children - a modal window shown again names the root its parent but is in none
        if (parent == 0 || child == 0 || reinterpret_cast<std::uintptr_t>(hta::Wnd::At(child)->parent) != parent ||
            !hta::Wnd::At(parent)->IsDirectChild(hta::Wnd::At(child)))
        {
            return false;
        }
        movingOwn = true;  // an extension's own move raises no WindowToFrontEvent
        hta::Wnd::At(parent)->MoveChildToFront(hta::Wnd::At(child));  // through the patch: MoveChildToFrontHook
        movingOwn = false;
        return true;
    }

    int UserInterface::AddListBoxItem(std::uintptr_t listBox, const char* text)
    {
        if (listBox == 0 || text == nullptr || !EngineClass::OfObject(listBox).IsKindOf(ListBoxClass))
        {
            return -1;
        }
        const EngineStringArgument item{text};
        return hta::StringsListBoxWnd::At(listBox)->AddItem(reinterpret_cast<const hta::String*>(&item));
    }

    void UserInterface::ClearListBox(std::uintptr_t listBox)
    {
        if (listBox != 0 && EngineClass::OfObject(listBox).IsKindOf(ListBoxClass))
        {
            hta::StringsListBoxWnd::At(listBox)->Clear();
        }
    }

    std::uintptr_t UserInterface::CreateObject(const char* className)
    {
        hta::MemoryManager* const core = hta::MemoryManager::Instance();
        return core != nullptr && className != nullptr ? reinterpret_cast<std::uintptr_t>(core->CreateObject(className)) : 0;
    }

    void UserInterface::DeleteObject(std::uintptr_t object)
    {
        if (object != 0)
        {
            hta::Wnd::At(object)->Delete(1);
        }
    }

    // As the radar's setup makes a distance line (0x0052CFAA): the window by its class name, create-from-pattern
    // with the pattern deleted, then the size of its pictures.
    std::uintptr_t UserInterface::CreateDigitalWindow(std::uintptr_t pattern, bool largeSymbols)
    {
        if (pattern == 0)
        {
            return 0;
        }
        const std::uintptr_t window = CreateObject(DigitalWindowClassName);
        if (window == 0)
        {
            Log::Write("ui: no digit window (no such class)");
            return 0;
        }
        if (hta::ElectronicDigitalWnd::CreateFromPattern(hta::ElectronicDigitalWnd::At(window), hta::Wnd::At(pattern), 1) == 0)
        {
            Log::Write("ui: digit window not made from its pattern (it has no parent; see exmachina.log)");
            hta::Wnd::At(window)->Delete(1);
            return 0;
        }
        hta::ElectronicDigitalWnd::SetSymbolSize(largeSymbols ? 1 : 0, hta::ElectronicDigitalWnd::At(window));
        return window;
    }

    bool UserInterface::SetDigitalWindowNumber(std::uintptr_t window, int number, int width)
    {
        if (window == 0 || !EngineClass::OfObject(window).IsKindOf(DigitalWindowClass))
        {
            return false;
        }
        if (number < 0)
        {
            hta::ElectronicDigitalWnd::Clear(hta::ElectronicDigitalWnd::At(window));
            return true;
        }
        return (hta::ElectronicDigitalWnd::SetNumber(number, hta::ElectronicDigitalWnd::At(window), 0, width, 0) & 0xFF) != 0;  // bool in al
    }

    bool UserInterface::SetWindowBackImage(std::uintptr_t window, const char* file)
    {
        if (window == 0 || file == nullptr || !EngineClass::OfObject(window).IsKindOf(WindowClass))
        {
            return false;
        }
        const EngineStringArgument argument{file};
        return hta::Wnd::At(window)->SetBackImage(reinterpret_cast<const hta::String*>(&argument));
    }

    bool UserInterface::SetDigitalWindowColor(std::uintptr_t window, std::uint32_t argb)
    {
        if (window == 0 || !EngineClass::OfObject(window).IsKindOf(DigitalWindowClass))
        {
            return false;
        }
        hta::ElectronicDigitalWnd::SetColor(argb, hta::ElectronicDigitalWnd::At(window));
        return true;
    }

    // The radar's own slide of a distance line, given a line record that holds only the window (its kind 0, a
    // line that is not "none").
    void UserInterface::PlayWindowAnimation(std::uintptr_t window, bool show)
    {
        const Protocol::UserInterface& data = Layout();
        std::array<std::uint32_t, 4> line{};
        if (window == 0 || !EngineClass::OfObject(window).IsKindOf(WindowClass) ||
            data.radarLineWindow + sizeof(std::uint32_t) > sizeof(line))
        {
            return;
        }
        line[data.radarLineWindow / sizeof(std::uint32_t)] = static_cast<std::uint32_t>(window);
        hta::RadarWnd::SlideLine(line.data(), show ? 1 : 0);
    }

    bool UserInterface::IsWindowAlive(std::uintptr_t window)
    {
        hta::UiSystem* const system = hta::UiSystem::Instance();
        return window != 0 && system != nullptr && system->IsWindowAlive(hta::Wnd::At(window), -1);
    }

    bool UserInterface::MeasureText(std::uintptr_t window, const char* text, float wrapWidth, float* size)
    {
        hta::UiSystem* const system = hta::UiSystem::Instance();
        if (window == 0 || text == nullptr || size == nullptr || system == nullptr)
        {
            return false;
        }
        const std::int32_t font = hta::Wnd::At(window)->font;
        const std::int32_t wrap =
            wrapWidth > 0.0f ? hta::Wnd::At(window)->wrap : 0;
        const EngineStringArgument measured{text};
        float result[2]{};
        system->MeasureText(result, reinterpret_cast<const hta::String*>(&measured), font, wrap, wrapWidth);
        size[0] = result[0];
        size[1] = result[1];
        return true;
    }

    namespace
    {
        constexpr const char* MotherPanelName = "IW_DLG_MOTHER_PANEL";  // data\if\dialogs\uiwindows.xml
        constexpr int TownPage = 7;  // the town's own page: ShowTown, not OpenPage

        // the hooks of OpenPage (the page in eax, the panel in ecx, show on the stack) and ShowTown (the panel in eax)
        const CodePatcher::RegisterConvention OpenPageConvention{{CodePatcher::Register::Ecx, CodePatcher::Register::Eax}, 1};
        const CodePatcher::RegisterConvention ShowTownConvention{{CodePatcher::Register::Eax}, 0};
        using OpenPageFunction = void(__stdcall*)(std::uintptr_t panel, std::int32_t page, std::int32_t show);
        using ShowTownFunction = void(__stdcall*)(std::uintptr_t panel);

    }

    bool UserInterface::InstallHudCounter(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.hudRefreshCounter, HudCounterConvention,
                                    reinterpret_cast<const void*>(&HudRefreshCounterHook), originalHudRefreshCounter,
                                    errorMessage);
    }

    // After the refresh: whether the countdown is the HUD's child now (it adds or takes it out only while it is up).
    void __stdcall UserInterface::HudRefreshCounterHook(std::uintptr_t hud)
    {
        reinterpret_cast<HudRefreshCounterFunction>(originalHudRefreshCounter)(hud);
        const std::uint32_t offset = Layout().hudCounter;
        const auto counter = hud != 0 && offset != 0 ? EngineMemory::Read<std::uintptr_t>(hud + offset) : 0;
        if (counter != 0 && EventDispatcher::HasListeners(EngineProtocolEvent_HudCounter))
        {
            EngineProtocolHudCounterEvent event{IsChildWindow(hud, counter) ? 1 : 0, reinterpret_cast<void*>(counter)};
            EventDispatcher::Dispatch(EngineProtocolEvent_HudCounter, &event);
        }
    }

    bool UserInterface::InstallHelpShow(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.helpShow, &ShowHelpHook, originalShowHelp, errorMessage);
    }

    // The help id's name is an engine string (its char* first).
    void __stdcall UserInterface::ShowHelpHook(std::uintptr_t manager, std::uintptr_t helpId, std::int32_t flag)
    {
        if (EventDispatcher::HasListeners(EngineProtocolEvent_HelpShow))
        {
            const char* const name = helpId != 0 ? EngineMemory::Read<const char*>(helpId) : nullptr;
            EngineProtocolHelpShowEvent event{name != nullptr ? name : ""};
            if (EventDispatcher::Dispatch(EngineProtocolEvent_HelpShow, &event) == EngineProtocolEventResult_Block)
            {
                return;
            }
        }
        originalShowHelp(manager, helpId, flag);
    }

    bool UserInterface::InstallMotherPanelPages(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.motherPanelOpenPage, OpenPageConvention, reinterpret_cast<const void*>(&OpenPageHook),
                                    originalOpenPage, errorMessage) &&
               CodePatcher::Install(hooks.motherPanelShowTown, ShowTownConvention, reinterpret_cast<const void*>(&ShowTownHook),
                                    originalShowTown, errorMessage);
    }

    // show is a bool the caller pushes as a word: its low byte
    void __stdcall UserInterface::OpenPageHook(std::uintptr_t panel, std::int32_t page, std::int32_t show)
    {
        reinterpret_cast<OpenPageFunction>(originalOpenPage)(panel, page, show);
        EngineProtocolMotherPanelPageEvent event{page, (show & 0xFF) != 0 ? 1 : 0};
        EventDispatcher::Dispatch(EngineProtocolEvent_MotherPanelPage, &event);
    }

    void __stdcall UserInterface::ShowTownHook(std::uintptr_t panel)
    {
        reinterpret_cast<ShowTownFunction>(originalShowTown)(panel);
        EngineProtocolMotherPanelPageEvent event{
            hta::MotherPanel::At(panel)->selectedPage, 1};
        EventDispatcher::Dispatch(EngineProtocolEvent_MotherPanelPage, &event);
    }

    namespace
    {
        std::uintptr_t GetMotherPanel()
        {
            return UserInterface::GetWindow(UserInterface::GetWindowId(MotherPanelName));
        }

        bool IsShown(std::uintptr_t window)
        {
            return (hta::Wnd::At(window)->flags & 1) != 0;
        }
    }

    int UserInterface::GetMotherPanelPage()
    {
        const std::uintptr_t panel = GetMotherPanel();
        if (panel == 0 || !IsShown(panel))
        {
            return -1;
        }
        return hta::MotherPanel::At(panel)->selectedPage;
    }

    bool UserInterface::ShowMotherPanelPage(int page)
    {
        const std::uintptr_t panel = GetMotherPanel();
        if (panel == 0 || page < 0)
        {
            Log::Write("panel: page {} not opened (no panel, or not in this game build)", page);
            return false;
        }
        if (!IsShown(panel))
        {
            hta::MotherPanel::At(panel)->Show();
        }
        if (page == TownPage)
        {
            hta::MotherPanel::ShowTown(hta::MotherPanel::At(panel));
        }
        else
        {
            hta::MotherPanel::OpenPage(hta::MotherPanel::At(panel), page, 1);
        }
        return true;
    }

    int UserInterface::SelectComboBoxData(std::uintptr_t comboBox, std::int32_t data)
    {
        if (comboBox == 0 || !EngineClass::OfObject(comboBox).IsKindOf(ComboBoxClass))
        {
            return -1;
        }
        hta::ComboBoxWnd& combo = *hta::ComboBoxWnd::At(comboBox);
        const int count = combo.GetCount();
        for (int index = 0; index < count; ++index)
        {
            if (combo.GetItemData(index) == data)
            {
                combo.Select(index);
                return index;
            }
        }
        return -1;
    }

    int UserInterface::GetComboBoxSelectedData(std::uintptr_t comboBox)
    {
        if (comboBox == 0 || !EngineClass::OfObject(comboBox).IsKindOf(ComboBoxClass))
        {
            return -1;
        }
        hta::ComboBoxWnd& combo = *hta::ComboBoxWnd::At(comboBox);
        const int index = combo.GetSelected();
        return index < 0 ? -1 : combo.GetItemData(index);
    }

    bool UserInterface::ShowModelCharacter(std::uintptr_t window, const char* modelName, std::int32_t skin,
                                           std::int32_t cfg)
    {
        const Protocol::UserInterface& data = Layout();
        if (window == 0 || modelName == nullptr || data.modelWindowPlayAnimation == 0 ||
            !EngineClass::OfObject(window).IsKindOf(ModelWindowClass))
        {
            Log::Write("ui: character '{}' not shown (not a model window, or not in this game build)",
                       modelName != nullptr ? modelName : "");
            return false;
        }
        hta::ItemModelWnd* const model = hta::ItemModelWnd::At(window);
        const EngineStringArgument name{modelName};
        if (*modelName == '\0')
        {
            hta::ItemModelWnd::SetModel(model, reinterpret_cast<const hta::String*>(&name), skin, cfg);  // an empty name clears the window
            return true;
        }
        if (hta::ItemModelWnd::SetModel(model, reinterpret_cast<const hta::String*>(&name), skin, cfg) == 0)
        {
            Log::Write("ui: no character model '{}' (data\\models\\animmodels.xml)", modelName);
            return false;
        }
        // Animation 0, from a random point of it, not NpcModelWnd::SetNpc's random idle one: that one may
        // be animation 1, which has no next animation and stops on its last frame until the UI manager's
        // message to a portrait the game subscribed starts another. Animation 0 plays again by itself.
        const hta::ModelWnd& shown = *hta::ModelWnd::At(window);
        const auto player = reinterpret_cast<std::uintptr_t>(shown.animation);
        if (shown.model != nullptr && player != 0)
        {
            reinterpret_cast<PlayAnimationFunction>(data.modelWindowPlayAnimation)(player, 0, 0);
        }
        hta::NpcModelWnd::RandomStart(hta::NpcModelWnd::At(window));
        return true;
    }

    int UserInterface::GetModelSkin(std::uintptr_t window)
    {
        if (window == 0 || !EngineClass::OfObject(window).IsKindOf(ModelWindowClass))
        {
            return -1;
        }
        return hta::ModelWnd::At(window)->skin;
    }

    // As a servers file's AnimatedModelsServer node is read ([animated-models] read-items), with every
    // model loaded now listed too: apply makes the loaded models exactly its list, so it keeps each
    // listed one (its entry and index) and appends the new ones at the end - none is unloaded, a
    // model window's model stays valid, a level's objects' indices stay. The list is the server's
    // own pending one, empty between two reads; it is filled, applied, indexed and emptied as
    // read-items does it. A kept model must come out as it was, but apply changes it: to the item's
    // params (none here: all skins, where a level's list gave only some) and it resets its skin
    // textures, which empties what a level's model windows show. For the call each kept model
    // says all skins and no reset, so neither runs, then has its own values back.
    int UserInterface::LoadAnimatedModels(const char* const* modelNames, int count)
    {
        const Protocol::UserInterface& data = Layout();
        const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        hta::AnimatedModelsServer* const server = application != nullptr ? application->animatedModels : nullptr;
        if (server == nullptr || modelNames == nullptr)
        {
            Log::Write("ui: the animated models are not loaded (no server)");
            return -1;
        }
        std::vector<std::string> added;
        for (int index = 0; index < count; ++index)
        {
            const char* const name = modelNames[index];
            if (name != nullptr && *name != '\0' && !IsModelLoaded(name) &&
                std::ranges::none_of(added, [name](const std::string& other) { return _stricmp(other.c_str(), name) == 0; }))
            {
                added.emplace_back(name);
            }
        }
        if (added.empty())
        {
            return 0;
        }
        hta::AnimatedModelItemList& items =
            *hta::AnimatedModelItemList::At(reinterpret_cast<std::uintptr_t>(server->pendingItems));
        if (items.begin != items.end)
        {
            Log::Write("ui: the animated models are not loaded (the server is reading a servers file)");
            return -1;
        }
        // an item as read-items makes it: its strings built, pushed (a copy), the original destroyed
        const auto push = [&items](const char* name, const char* file)
        {
            static_assert(sizeof(hta::AnimatedModelItem) <= hta::AnimatedModelItem::Size);
            alignas(4) std::byte buffer[hta::AnimatedModelItem::Size]{};
            hta::AnimatedModelItem& item = *hta::AnimatedModelItem::At(reinterpret_cast<std::uintptr_t>(buffer));
            hta::String::At(reinterpret_cast<std::uintptr_t>(item.id))->Construct(name);
            hta::String::At(reinterpret_cast<std::uintptr_t>(item.file))->Construct(file);
            hta::String::At(reinterpret_cast<std::uintptr_t>(item.params))->Construct("");
            item.present = 0;
            items.PushBack(&item);
            item.Destroy();
        };
        // apply reads the definitions from the first item's file only: every item names it, as in a
        // servers file; the loaded ones are matched by id and kept, not read again
        const std::string file = data.animatedModelsItemFilePrefix + data.animatedModelsDefinitionsFile;
        struct KeptModel
        {
            hta::AnimModel* model;
            std::uint8_t allSkins;
            std::uint8_t resetsSkinTextures;
        };
        std::vector<KeptModel> keptModels;
        for (std::byte* at = server->entriesBegin; at != nullptr && at < server->entriesEnd; at += hta::AnimatedModelEntry::Size)
        {
            const hta::AnimatedModelEntry& entry = *hta::AnimatedModelEntry::At(reinterpret_cast<std::uintptr_t>(at));
            push(entry.name != nullptr ? entry.name : "", file.c_str());
            hta::AnimModel* const model = entry.block != nullptr ? entry.block->model : nullptr;
            if (model != nullptr)
            {
                keptModels.push_back({model, model->allSkins, model->resetsSkinTextures});
                model->allSkins = 1;
                model->resetsSkinTextures = 0;
            }
        }
        for (const std::string& name : added)
        {
            push(name.c_str(), file.c_str());
        }
        // without a progress callback (apply skips a null one): the one load-servers left gets that
        // call's own stack frame as its context, which outside it holds whatever the stack holds now
        const std::uintptr_t progressCallback = server->progressCallback;
        server->progressCallback = 0;
        server->Apply(&items);
        server->progressCallback = progressCallback;
        for (const KeptModel& kept : keptModels)
        {
            kept.model->allSkins = kept.allSkins;
            kept.model->resetsSkinTextures = kept.resetsSkinTextures;
        }
        server->Index();
        if (items.begin != nullptr)
        {
            hta::AnimatedModelItem::DestroyRange(reinterpret_cast<hta::AnimatedModelItem*>(items.begin),
                                                 reinterpret_cast<hta::AnimatedModelItem*>(items.end), 0, 0);
            GameMemory::Free(items.begin);
        }
        items.begin = nullptr;
        items.end = nullptr;
        items.capacity = nullptr;
        int loaded = 0;
        std::string missing;
        for (const std::string& name : added)
        {
            if (IsModelLoaded(name.c_str()))
            {
                ++loaded;
            }
            else
            {
                missing += (missing.empty() ? "" : ", ") + name;
            }
        }
        Log::Write("ui: {} animated model(s) loaded{}", loaded, missing.empty() ? std::string() : " (not: " + missing + ")");
        return loaded;
    }

    bool UserInterface::IsModelLoaded(const char* modelName)
    {
        const hta::CMiracle3d* const application = hta::CMiracle3d::Instance();
        hta::AnimatedModelsServer* const models = application != nullptr ? application->animatedModels : nullptr;
        // by its lowercase name in the server's map, as item-set-model finds it
        return models != nullptr && modelName != nullptr && models->Find(modelName, 1) >= 0;
    }

    int UserInterface::GetModelSkinParts(std::uintptr_t window, std::int32_t* counts, int capacity)
    {
        if (window == 0 || !EngineClass::OfObject(window).IsKindOf(ModelWindowClass))
        {
            return -1;
        }
        const hta::AnimModel* const model = hta::ModelWnd::At(window)->model;
        if (model == nullptr)
        {
            return -1;
        }
        const auto begin = reinterpret_cast<std::uintptr_t>(model->skinPartsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(model->skinPartsEnd);
        const int parts = begin != 0 && end > begin ? static_cast<int>((end - begin) / hta::AnimModel::SkinPartSize) : 0;
        for (int part = 0; part < parts && part < capacity && counts != nullptr; ++part)
        {
            const std::uintptr_t at = begin + static_cast<std::uintptr_t>(part) * hta::AnimModel::SkinPartSize;
            const auto variants = EngineMemory::Read<std::uintptr_t>(at + hta::AnimModel::SkinPartVariants);
            const auto variantsEnd = EngineMemory::Read<std::uintptr_t>(at + hta::AnimModel::SkinPartVariantsEnd);
            counts[part] = variants != 0 && variantsEnd > variants
                               ? static_cast<std::int32_t>((variantsEnd - variants) / hta::AnimModel::SkinPartVariantSize)
                               : 0;
        }
        return parts;
    }

    bool UserInterface::SelectListBoxItem(std::uintptr_t listBox, int index)
    {
        if (listBox == 0 || !EngineClass::OfObject(listBox).IsKindOf(ListBoxClass))
        {
            return false;
        }
        const auto begin = reinterpret_cast<std::uintptr_t>(hta::StringsListBoxWnd::At(listBox)->itemsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(hta::StringsListBoxWnd::At(listBox)->itemsEnd);
        const int count =
            begin != 0 && end > begin ? static_cast<int>((end - begin) / hta::StringsListBoxWnd::ItemSize) : 0;
        if (index < 0 || index >= count)
        {
            return false;
        }
        hta::StringsListBoxWnd::At(listBox)->SetSelection(index);
        return true;
    }

    int UserInterface::GetModelSkinCount(std::uintptr_t window)
    {
        if (window == 0 || !EngineClass::OfObject(window).IsKindOf(ModelWindowClass))
        {
            return -1;
        }
        const hta::AnimModel* const model = hta::ModelWnd::At(window)->model;
        return model != nullptr ? static_cast<int>(model->skinCount) : -1;
    }

    void UserInterface::SetButtonPressed(std::uintptr_t button, bool pressed)
    {
        if (button != 0 && EngineClass::OfObject(button).IsKindOf(EngineClasses::ButtonWindow))
        {
            std::uint8_t& state = hta::Wnd::At(button)->buttonState;
            state = static_cast<std::uint8_t>(pressed ? state | 1 : state & ~1);
        }
    }

    int UserInterface::GetModelTextureSetCount(std::uintptr_t window)
    {
        if (window == 0 || !EngineClass::OfObject(window).IsKindOf(ModelWindowClass))
        {
            return -1;
        }
        const hta::AnimModel* const model = hta::ModelWnd::At(window)->model;
        if (model == nullptr)
        {
            return -1;
        }
        const auto begin = reinterpret_cast<std::uintptr_t>(model->textureSetsBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(model->textureSetsEnd);
        return begin != 0 && end > begin ? static_cast<int>((end - begin) / hta::AnimModel::TextureSetSize) : 0;
    }

    int UserInterface::AddComboBoxItem(std::uintptr_t comboBox, const char* text)
    {
        if (comboBox == 0 || text == nullptr || !EngineClass::OfObject(comboBox).IsKindOf(ComboBoxClass))
        {
            return -1;
        }
        const EngineStringArgument item{text};
        return hta::ComboBoxWnd::At(comboBox)->AddItem(reinterpret_cast<const hta::String*>(&item));
    }

    bool UserInterface::ClearComboBox(std::uintptr_t comboBox)
    {
        if (comboBox == 0 || !EngineClass::OfObject(comboBox).IsKindOf(ComboBoxClass))
        {
            return false;
        }
        hta::ComboBoxWnd::At(comboBox)->Clear();
        return true;
    }

    bool UserInterface::SelectComboBoxItem(std::uintptr_t comboBox, int index)
    {
        if (comboBox == 0 || !EngineClass::OfObject(comboBox).IsKindOf(ComboBoxClass) || index < 0 ||
            index >= hta::ComboBoxWnd::At(comboBox)->GetCount())
        {
            return false;
        }
        hta::ComboBoxWnd::At(comboBox)->Select(index);
        return true;
    }

    int UserInterface::GetComboBoxSelection(std::uintptr_t comboBox)
    {
        if (comboBox == 0 || !EngineClass::OfObject(comboBox).IsKindOf(ComboBoxClass))
        {
            return -1;
        }
        return hta::ComboBoxWnd::At(comboBox)->GetSelected();
    }

    bool UserInterface::RemoveChildWindow(std::uintptr_t parent, std::uintptr_t child)
    {
        if (parent == 0 || child == 0 || reinterpret_cast<std::uintptr_t>(hta::Wnd::At(child)->parent) != parent)
        {
            return false;
        }
        hta::Wnd::At(parent)->RemoveChild(hta::Wnd::At(child));
        return true;
    }

    void UserInterface::SetWindowHideAnimationSkipped(std::uintptr_t window, bool skipped)
    {
        if (window != 0)
        {
            hta::Wnd::At(window)->SkipHideAnimation(skipped);
        }
    }

    void UserInterface::SetWindowPane(std::uintptr_t window, const char* paneName)
    {
        if (window != 0 && paneName != nullptr)
        {
            const EngineStringArgument pane{paneName};
            hta::Wnd::At(window)->SetPane(reinterpret_cast<const hta::String*>(&pane));
        }
    }

    int UserInterface::ShowMessageBox(const char* text, int buttons)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || text == nullptr)
        {
            return MessageBoxCancel;
        }
        // as the key bindings ask ([options] bind-keys-may-leave): no caption, the text, the buttons, 0
        const EngineStringArgument caption{""};
        const EngineStringArgument message{text};
        return hta::TruxxUiManager::At(manager)->MessageBox(reinterpret_cast<const hta::String*>(&caption), reinterpret_cast<const hta::String*>(&message), buttons, 0);
    }

    // The parameters are made as the Lua binding makes them (each set on a zeroed AIParam, then
    // appended) and freed by the game's own vector, which allocated them.
    bool UserInterface::AddFadingMessageById(const char* textId, const std::int32_t* numbers, int count)
    {
        const std::uintptr_t manager = GetManager();
        if (manager == 0 || textId == nullptr)
        {
            return false;
        }
        alignas(4) std::byte parametersBytes[hta::StdVector::Size]{};
        hta::AIParamVector& vector = *hta::AIParamVector::At(reinterpret_cast<std::uintptr_t>(parametersBytes));
        for (int index = 0; numbers != nullptr && index < count; ++index)
        {
            static_assert(sizeof(hta::AIParam) <= hta::AIParam::Size);
            alignas(4) std::byte buffer[hta::AIParam::Size]{};
            hta::AIParam& parameter = *hta::AIParam::At(reinterpret_cast<std::uintptr_t>(buffer));
            parameter.SetInt(&numbers[index]);
            vector.PushBack(&parameter);
            parameter.Clear();
        }
        const EngineStringArgument id{textId};
        hta::TruxxUiManager::At(manager)->AddFadingMessageById(reinterpret_cast<const hta::String*>(&id), &vector);
        vector.Tidy();
        return true;
    }

    // Every window of uiwindows.xml, when the game starts and when a level loads.
    int __fastcall UserInterface::LoadWindowResource(std::uintptr_t resource, std::uintptr_t manager)
    {
        const int loaded = originalLoadWindowResource(resource, manager);
        const bool listened = EventDispatcher::HasListeners(EngineProtocolEvent_WindowCreated);
        if (loaded == 0 || resource == 0 || (!listened && !OptionsWindow::IsInstalled()))
        {
            return loaded;
        }
        const int windowId = EngineMemory::Read<std::int32_t>(resource + Layout().resourceId);
        // manager: the UI manager's base, also while the game still sets the UI manager up
        EngineProtocolWindowCreatedEvent event{reinterpret_cast<void*>(GetWindowOf(manager, windowId)), windowId,
                                               EngineString::GetText(resource + Layout().resourceClass),
                                               EngineString::GetText(resource + Layout().resourceFile)};
        if (event.window == nullptr)
        {
            return loaded;
        }
        if (OptionsWindow::IsInstalled())
        {
            OptionsWindow::OnWindowCreated(reinterpret_cast<std::uintptr_t>(event.window));
        }
        if (listened)
        {
            EventDispatcher::Dispatch(EngineProtocolEvent_WindowCreated, &event);
        }
        return loaded;
    }

    // Every message of the interface (mouse, keys, commands): one read unless it is a command.
    int __fastcall UserInterface::DispatchUiMessage(std::uintptr_t system, std::uintptr_t unused, std::uintptr_t message)
    {
        const Protocol::UserInterface& layout = Layout();
        if (message == 0)
        {
            return originalDispatchUiMessage(system, unused, message);
        }
        const std::uint32_t type = EngineMemory::Read<std::uint32_t>(message + layout.messageType);
        const bool options = OptionsWindow::IsInstalled();
        // a key event's message is the input event: a key line of the Extensions tab may wait for it
        if (options && type == KeyDownMessageType &&
            OptionsWindow::OnKeyDown(EngineMemory::Read<std::uint8_t>(message + Protocol::Get().gameImpulse.eventKeyCode)))
        {
            return 1;
        }
        const bool listened = EventDispatcher::HasListeners(EngineProtocolEvent_WindowCommand);
        if (type != layout.commandMessageType || (!listened && !options))
        {
            return originalDispatchUiMessage(system, unused, message);
        }
        const std::uintptr_t sender = ReadPointer(message + layout.messageSender);
        const std::uintptr_t target = ReadPointer(message + layout.messageTarget);
        // as the engine checks them before it delivers: a window may be gone since it was sent
        hta::UiSystem& ui = *hta::UiSystem::At(system);
        if (sender == 0 || target == 0 || !ui.IsWindowAlive(hta::Wnd::At(sender), -1) ||
            !ui.IsWindowAlive(hta::Wnd::At(target), -1))
        {
            return originalDispatchUiMessage(system, unused, message);
        }
        EngineProtocolWindowCommandEvent event{
            reinterpret_cast<void*>(target), reinterpret_cast<void*>(sender),
            hta::Wnd::At(sender)->commandId,
            EngineMemory::Read<std::int32_t>(message + layout.messageCommandType)};
        if (options && OptionsWindow::OnCommand(target, sender, event.commandType))
        {
            return 1;
        }
        if (listened &&
            EventDispatcher::Dispatch(EngineProtocolEvent_WindowCommand, &event) == EngineProtocolEventResult_Block)
        {
            return 1;  // what the engine returns for a delivered command
        }
        return originalDispatchUiMessage(system, unused, message);
    }
}
