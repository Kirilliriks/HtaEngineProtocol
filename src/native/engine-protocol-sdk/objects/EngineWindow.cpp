// EngineWindow.cpp

#include "objects/EngineWindow.h"
#include "tools/PathText.h"

#include "EngineProtocol.h"
#include "logging/Log.h"
#include "objects/EngineApplication.h"
#include "objects/EngineString.h"
#include "truxx/engine/ui/StringsListBoxWnd.h"
#include "truxx/engine/ui/Wnd.h"
#include "truxx/game/CMiracle3d.h"

#include <algorithm>
#include <cstring>
#include <format>

namespace
{
    constexpr std::size_t MaximumNameLength = 256;
    constexpr std::size_t MaximumTextLength = 4096;
    constexpr int MaximumDepth = 32;

    hta::Wnd& Game(const EngineWindow& window)
    {
        return *hta::Wnd::At(window.GetAddress());
    }

    EngineWindow* FindIn(const EngineWindow* parent, std::string_view name, int depth)
    {
        if (depth >= MaximumDepth)
        {
            return nullptr;
        }
        for (EngineWindow* child = parent->GetFirstChild(); child != nullptr; child = child->GetNextSibling())
        {
            if (child->GetName() == name)
            {
                return child;
            }
            if (EngineWindow* const found = FindIn(child, name, depth + 1))
            {
                return found;
            }
        }
        return nullptr;
    }
}

std::string_view EngineWindow::GetName() const
{
    return EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(Game(*this).name), MaximumNameLength);
}

int EngineWindow::GetCommandId() const
{
    return Game(*this).commandId;
}

int EngineWindow::GetWindowId() const
{
    return Game(*this).windowId;
}

std::uint32_t EngineWindow::GetFlags() const
{
    return Game(*this).flags;
}

EngineWindow* EngineWindow::GetParent() const
{
    return At(reinterpret_cast<std::uintptr_t>(Game(*this).parent));
}

EngineWindow* EngineWindow::GetFirstChild() const
{
    return At(reinterpret_cast<std::uintptr_t>(Game(*this).firstChild));
}

EngineWindow* EngineWindow::GetNextSibling() const
{
    return At(reinterpret_cast<std::uintptr_t>(Game(*this).nextSibling));
}

EngineWindow* EngineWindow::FindChild(std::string_view name) const
{
    return FindIn(this, name, 0);
}

bool EngineWindow::AddChild(EngineWindow* child)
{
    return child != nullptr && EngineProtocol::GetApi().AddUiChildWindow(this, child) != 0;
}

bool EngineWindow::RemoveChild(EngineWindow* child)
{
    return child != nullptr && EngineProtocol::GetApi().RemoveUiChildWindow(this, child) != 0;
}

EngineWindow* EngineUserInterface::GetKeyboardWindow()
{
    return static_cast<EngineWindow*>(EngineProtocol::GetApi().GetKeyboardWindow());
}

bool EngineUserInterface::PlaySound(const char* soundName)
{
    return EngineProtocol::GetApi().PlayInterfaceSound(soundName) != 0;
}

bool EngineWindow::MoveChildToFront(EngineWindow* child)
{
    return child != nullptr && EngineProtocol::GetApi().MoveUiChildWindowToFront(this, child) != 0;
}

std::string_view EngineWindow::GetBackImage() const
{
    return EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(Game(*this).backImage), MaximumTextLength);
}

bool EngineWindow::SetBackImage(const std::string& file)
{
    return EngineProtocol::GetApi().SetUiWindowBackImage(this, file.c_str()) != 0;
}

std::string_view EngineWindow::GetText() const
{
    return EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(Game(*this).caption), MaximumTextLength);
}

void EngineWindow::SetText(const char* text)
{
    const EngineStringArgument caption{text != nullptr ? text : ""};
    Game(*this).SetCaption(&caption);
}

void EngineWindow::SetPressed(bool pressed)
{
    EngineProtocol::GetApi().SetUiButtonPressed(this, pressed ? 1 : 0);
}

void EngineWindow::SetHideAnimationSkipped(bool skipped)
{
    EngineProtocol::GetApi().SetUiWindowHideAnimationSkipped(this, skipped ? 1 : 0);
}

void EngineWindow::SetPane(const char* paneName)
{
    EngineProtocol::GetApi().SetUiWindowPane(this, paneName);
}

void EngineWindow::SetEnabled(bool enabled)
{
    Game(*this).Enable(enabled);
}

std::uint32_t EngineWindow::GetTextColor() const
{
    return Game(*this).textColor;
}

void EngineWindow::SetTextColor(std::uint32_t argb)
{
    Game(*this).SetTextColor(argb);
}

bool EngineWindow::SendCommand(int commandId, std::int32_t commandType)
{
    return (Game(*this).OnCommand(nullptr, commandId, commandType, nullptr) & 0xFF) != 0;
}

namespace
{
    // the record of its show or hide animation
    std::byte* AnimationRecord(const EngineWindow& window, bool show)
    {
        hta::Wnd& game = Game(window);
        return show ? game.showAnimation : game.hideAnimation;
    }

    // a point of an animation record: 2 floats at its offset
    float* RecordPoint(std::byte* record, std::uint32_t offset)
    {
        return reinterpret_cast<float*>(record + offset);
    }
}

std::vector<std::uint8_t> EngineWindow::GetAnimationRecord(bool show) const
{
    std::vector<std::uint8_t> bytes(hta::Wnd::AnimationSize);
    std::memcpy(bytes.data(), AnimationRecord(*this, show), bytes.size());
    return bytes;
}

void EngineWindow::SetAnimationRecord(bool show, const std::vector<std::uint8_t>& bytes)
{
    if (bytes.size() == hta::Wnd::AnimationSize)
    {
        std::memcpy(AnimationRecord(*this, show), bytes.data(), bytes.size());
    }
}

void EngineWindow::ShiftAnimation(bool show, float x, float y)
{
    std::byte* const record = AnimationRecord(*this, show);
    for (const std::uint32_t offset : {hta::Wnd::AnimationStart, hta::Wnd::AnimationEnd})
    {
        float* const point = RecordPoint(record, offset);
        point[0] += x;
        point[1] += y;
    }
}

bool EngineWindow::GetAnimationEnd(bool show, float& x, float& y) const
{
    const float* const end = RecordPoint(AnimationRecord(*this, show), hta::Wnd::AnimationEnd);
    x = end[0];
    y = end[1];
    return true;
}

void EngineWindow::SetAnimationEnabled(bool show, bool enabled)
{
    AnimationRecord(*this, show)[0] = std::byte{enabled ? std::uint8_t{1} : std::uint8_t{0}};  // its first byte: it has one
}

std::string EngineWindow::DescribeAnimations() const
{
    const auto describe = [](std::byte* record)
    {
        std::int32_t kind = 0;
        std::memcpy(&kind, record + hta::Wnd::AnimationKind, sizeof(kind));
        return std::format("{}{} kind {}", record[0] != std::byte{0} ? "on" : "off",
                           record[hta::Wnd::AnimationSkip] != std::byte{0} ? " skipped" : "", kind);
    };
    hta::Wnd& game = Game(*this);
    const float* const start = RecordPoint(game.runningAnimation, hta::Wnd::AnimationStart);
    const float* const end = RecordPoint(game.runningAnimation, hta::Wnd::AnimationEnd);
    const Rectangle place = GetRectangle();
    return std::format("show {}, hide {}, playing {} from ({:.0f}, {:.0f}) to ({:.0f}, {:.0f}); at ({:.0f}, {:.0f}), "
                       "base ({:.0f}, {:.0f})",
                       describe(game.showAnimation), describe(game.hideAnimation), describe(game.runningAnimation),
                       start[0], start[1], end[0], end[1], place.x, place.y, game.baseOrigin[0], game.baseOrigin[1]);
}

EngineWindow::Rectangle EngineWindow::GetRectangle() const
{
    const float* const origin = Game(*this).origin;
    return {origin[0], origin[1], origin[2], origin[3]};
}

void EngineWindow::SetPosition(float x, float y)
{
    hta::Wnd& game = Game(*this);
    game.origin[0] = x;
    game.origin[1] = y;
    game.baseOrigin[0] = x;
    game.baseOrigin[1] = y;
}

void EngineWindow::SetRectangle(const Rectangle& rectangle)
{
    const float values[4] = {rectangle.x, rectangle.y, rectangle.width, rectangle.height};
    Game(*this).SetRect(values, true);
}

bool EngineWindow::IsWrapping() const
{
    return Game(*this).wrap != 0;
}

EngineWindow::Size EngineWindow::MeasureText(const std::string& text, float wrapWidth) const
{
    float size[2]{};
    if (EngineProtocol::GetApi().MeasureUiText(const_cast<EngineWindow*>(this), text.c_str(), wrapWidth, size) == 0)
    {
        return {};
    }
    return {size[0], size[1]};
}

int EngineListBoxWindow::GetItemCount() const
{
    const hta::StringsListBoxWnd& listBox = *hta::StringsListBoxWnd::At(GetAddress());
    const auto begin = reinterpret_cast<std::uintptr_t>(listBox.itemsBegin);
    const auto end = reinterpret_cast<std::uintptr_t>(listBox.itemsEnd);
    return begin != 0 && end > begin ? static_cast<int>((end - begin) / hta::StringsListBoxWnd::ItemSize) : 0;
}

std::string_view EngineListBoxWindow::GetItemText(int index) const
{
    if (index < 0 || index >= GetItemCount())
    {
        return {};
    }
    const auto item = reinterpret_cast<std::uintptr_t>(hta::StringsListBoxWnd::At(GetAddress())->itemsBegin) +
                      static_cast<std::uintptr_t>(index) * hta::StringsListBoxWnd::ItemSize;
    return EngineMemory::ReadText(EngineMemory::Read<std::uintptr_t>(item), MaximumTextLength);
}

int EngineListBoxWindow::GetSelection() const
{
    return hta::StringsListBoxWnd::At(GetAddress())->selection;
}

int EngineListBoxWindow::AddItem(const char* text)
{
    return EngineProtocol::GetApi().AddUiListBoxItem(this, text != nullptr ? text : "");
}

void EngineListBoxWindow::Clear()
{
    EngineProtocol::GetApi().ClearUiListBox(this);
}

int EngineComboBoxWindow::SelectData(int data)
{
    return EngineProtocol::GetApi().SelectUiComboBoxData(this, data);
}

int EngineComboBoxWindow::GetSelectedData() const
{
    return EngineProtocol::GetApi().GetUiComboBoxSelectedData(const_cast<EngineComboBoxWindow*>(this));
}

EngineDigitalWindow* EngineDigitalWindow::CreateFromPattern(EngineWindow* pattern, bool largeSymbols)
{
    return pattern != nullptr
               ? static_cast<EngineDigitalWindow*>(EngineProtocol::GetApi().CreateUiDigitalWindow(pattern, largeSymbols ? 1 : 0))
               : nullptr;
}

bool EngineDigitalWindow::SetNumber(int number, int width)
{
    return number >= 0 && EngineProtocol::GetApi().SetUiDigitalWindowNumber(this, number, width) != 0;
}

bool EngineDigitalWindow::SetColor(std::uint32_t argb)
{
    return EngineProtocol::GetApi().SetUiDigitalWindowColor(this, argb) != 0;
}

void EngineDigitalWindow::Clear()
{
    EngineProtocol::GetApi().SetUiDigitalWindowNumber(this, -1, 0);
}

void EngineWindow::PlayAnimation(bool show)
{
    EngineProtocol::GetApi().PlayUiWindowAnimation(this, show ? 1 : 0);
}

EngineModelWindow* EngineModelWindow::CreateFromPattern(EngineWindow* pattern, const EngineClassName& className)
{
    return pattern != nullptr ? static_cast<EngineModelWindow*>(EngineProtocol::GetApi().CreateUiModelWindow(
                                    pattern, className.GetName().data()))
                              : nullptr;
}

bool EngineModelWindow::ShowCharacter(const char* modelName, int skin, int cfg)
{
    return EngineProtocol::GetApi().ShowUiModelCharacter(this, modelName != nullptr ? modelName : "", skin, cfg) != 0;
}

int EngineModelWindow::GetSkin() const
{
    return EngineProtocol::GetApi().GetUiModelSkin(const_cast<EngineModelWindow*>(this));
}

int EngineModelWindow::GetTextureSetCount() const
{
    return EngineProtocol::GetApi().GetUiModelTextureSetCount(const_cast<EngineModelWindow*>(this));
}

int EngineModelWindow::GetSkinCount() const
{
    return EngineProtocol::GetApi().GetUiModelSkinCount(const_cast<EngineModelWindow*>(this));
}

std::vector<int> EngineModelWindow::GetSkinParts() const
{
    constexpr int MaximumParts = 32;
    std::int32_t counts[MaximumParts]{};
    const int parts =
        EngineProtocol::GetApi().GetUiModelSkinParts(const_cast<EngineModelWindow*>(this), counts, MaximumParts);
    return parts > 0 ? std::vector<int>(counts, counts + std::min(parts, MaximumParts)) : std::vector<int>();
}

bool EngineListBoxWindow::Select(int index)
{
    return EngineProtocol::GetApi().SelectUiListBoxItem(this, index) != 0;
}

int EngineComboBoxWindow::AddItem(const char* text)
{
    return EngineProtocol::GetApi().AddUiComboBoxItem(this, text != nullptr ? text : "");
}

void EngineComboBoxWindow::Clear()
{
    EngineProtocol::GetApi().ClearUiComboBox(this);
}

bool EngineComboBoxWindow::Select(int index)
{
    return EngineProtocol::GetApi().SelectUiComboBoxItem(this, index) != 0;
}

int EngineComboBoxWindow::GetSelection() const
{
    return EngineProtocol::GetApi().GetUiComboBoxSelection(const_cast<EngineComboBoxWindow*>(this));
}

EngineWindow* EngineUserInterface::GetWindow(int windowId)
{
    return static_cast<EngineWindow*>(EngineProtocol::GetApi().GetUiWindow(windowId));
}

int EngineUserInterface::GetWindowId(const char* windowName)
{
    return EngineProtocol::GetApi().GetUiWindowId(windowName);
}

EngineWindow* EngineUserInterface::CreateWindowFromLayout(const char* className,
                                                          const std::filesystem::path& layoutFile)
{
    // the engine opens files by their ANSI names; an empty path is no layout (CreateWindowOfClass)
    const std::string path = PathAnsi(layoutFile);
    if (path.empty() && !layoutFile.empty())
    {
        Log::Write("ui: the layout {} cannot be opened: its path has a character outside the ANSI code page",
                   PathText(layoutFile));
        return nullptr;
    }
    return static_cast<EngineWindow*>(EngineProtocol::GetApi().CreateUiWindow(className, path.c_str()));
}

EngineWindow::Size EngineUserInterface::GetScreenSize()
{
    EngineWindow::Size size;
    EngineProtocol::GetApi().GetUiScreenSize(&size.width, &size.height);
    return size;
}

int EngineUserInterface::AddWindow(EngineWindow* window)
{
    return window != nullptr ? EngineProtocol::GetApi().AddUiWindow(window) : -1;
}

bool EngineUserInterface::ShowWindow(int windowId)
{
    return EngineProtocol::GetApi().SetUiWindowVisible(windowId, 1) != 0;
}

bool EngineUserInterface::HideWindow(int windowId)
{
    return EngineProtocol::GetApi().SetUiWindowVisible(windowId, 0) != 0;
}

bool EngineUserInterface::CloseHelpWindow()
{
    bool closed = false;
    for (const char* const name : EngineWindows::HelpNames)
    {
        const int windowId = GetWindowId(name);
        if (windowId >= 0 && IsWindowShown(windowId))
        {
            closed = HideWindow(windowId) || closed;
        }
    }
    return closed;
}

bool EngineUserInterface::IsHelpWindowShown()
{
    return std::ranges::any_of(EngineWindows::HelpNames, [](const char* name) {
        const int windowId = GetWindowId(name);
        return windowId >= 0 && IsWindowShown(windowId);
    });
}

bool EngineUserInterface::CloseGameMenu()
{
    const int windowId = static_cast<int>(EngineProtocol::GetLayouts().gameMenuWindowId);
    if (windowId == 0)
    {
        return false;  // the engine data has no game-menu-window-id
    }
    // one Resume per page back to the first, then the one that hides it
    constexpr int MaximumSteps = 8;
    for (int step = 0; step < MaximumSteps && IsWindowShown(windowId); ++step)
    {
        GetWindow(windowId)->SendCommand(EngineWindows::GameMenuResumeId);
    }
    return !IsWindowShown(windowId);
}

bool EngineUserInterface::IsGameMenuShown()
{
    const int windowId = static_cast<int>(EngineProtocol::GetLayouts().gameMenuWindowId);
    return windowId != 0 && IsWindowShown(windowId);
}

bool EngineUserInterface::IsWindowShown(int windowId)
{
    const EngineWindow* const window = GetWindow(windowId);
    if (window == nullptr)
    {
        return false;
    }
    hta::CMiracle3d* const application = EngineApplication::Get();
    return application != nullptr &&
           window->GetParent() == EngineWindow::At(reinterpret_cast<std::uintptr_t>(&application->rootWindow));
}

int EngineUserInterface::GetMotherPanelPage()
{
    return EngineProtocol::GetApi().GetMotherPanelPage();
}

bool EngineUserInterface::ShowMotherPanelPage(int page)
{
    return EngineProtocol::GetApi().ShowMotherPanelPage(page) != 0;
}
