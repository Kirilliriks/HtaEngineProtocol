// EngineItemInfo.cpp

#include "objects/EngineItemInfo.h"

#include "EngineProtocol.h"
#include "truxx/game/uiWindows/CharWindows/ItemWnd.h"
#include "truxx/game/uiWindows/MainWindows/ItemInfoWnd.h"

#include <format>

EngineItemSlotWindow* EngineItemSlotWindow::From(EngineWindow* window)
{
    if (window == nullptr || !(window->IsKindOf(EngineClasses::VehiclePartWindow) ||
                               window->IsKindOf(EngineClasses::GadgetWindow) ||
                               window->IsKindOf(EngineClasses::RepositoryItemWindow)))
    {
        return nullptr;
    }
    return static_cast<EngineItemSlotWindow*>(window);
}

bool EngineItemSlotWindow::IsHighlighted() const
{
    return hta::ItemWnd::At(GetAddress())->state == hta::ItemWnd::StateSuitable;
}

int EngineItemSlotWindow::GetObjectId() const
{
    return hta::ItemWnd::At(GetAddress())->objectId;
}

std::string_view EngineItemSlotWindow::GetHighlightPane() const
{
    const char* const name = hta::ItemWnd::At(GetAddress())->highlightPane;
    return name != nullptr ? std::string_view(name) : std::string_view();
}

bool EngineItemSlotWindow::SetHighlightPane(const char* paneName)
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    return api.SetItemSlotHighlightPane != nullptr &&
           api.SetItemSlotHighlightPane(const_cast<EngineItemSlotWindow*>(this), paneName) != 0;
}

int EngineItemInfoWindow::GetGameWindowId()
{
    return static_cast<int>(hta::ItemInfoWnd::WindowId);
}

EngineItemInfoWindow* EngineItemInfoWindow::GetGameWindow()
{
    EngineWindow* const window = EngineUserInterface::GetWindow(GetGameWindowId());
    return window != nullptr ? window->As<EngineItemInfoWindow>() : nullptr;
}

std::uint32_t EngineItemInfoWindow::GetTextColor()
{
    return hta::ItemInfoWnd::TextColor;
}

std::uint32_t EngineItemInfoWindow::GetNameColor()
{
    return hta::ItemInfoWnd::NameColor;
}

std::uint32_t EngineItemInfoWindow::GetWarningColor()
{
    return hta::ItemInfoWnd::WarningColor;
}

// the text renderer's tag: "@" and the colour's 8 hex digits
std::string EngineItemInfoWindow::ColorTag(std::uint32_t argb)
{
    return std::format("@{:08x}", argb);
}

EngineItemSlotWindow* EngineItemInfoWindow::GetSlot() const
{
    const hta::ItemInfoWnd& window = *hta::ItemInfoWnd::At(GetAddress());
    if (window.itemKind != 1)
    {
        return nullptr;
    }
    return EngineItemSlotWindow::From(EngineWindow::At(reinterpret_cast<std::uintptr_t>(window.slotWindow)));
}

int EngineItemInfoWindow::GetLineCount() const
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    return api.GetItemInfoLineCount != nullptr ? api.GetItemInfoLineCount(const_cast<EngineItemInfoWindow*>(this)) : 0;
}

bool EngineItemInfoWindow::GetLine(int index, Line& kind, std::string& text) const
{
    kind = EngineProtocolItemInfoLine_Other;
    text.clear();
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    std::int32_t lineKind = EngineProtocolItemInfoLine_Other;
    const char* lineText = nullptr;
    if (api.GetItemInfoLine == nullptr ||
        api.GetItemInfoLine(const_cast<EngineItemInfoWindow*>(this), index, &lineKind, &lineText) == 0)
    {
        return false;
    }
    kind = static_cast<Line>(lineKind);
    if (lineText != nullptr)
    {
        text = lineText;
    }
    return true;
}

bool EngineItemInfoWindow::SetLineText(int index, const std::string& text)
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    return api.SetItemInfoLineText != nullptr && api.SetItemInfoLineText(this, index, text.c_str()) != 0;
}

bool EngineItemInfoWindow::ShowSlotItem(EngineItemSlotWindow* slot)
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    return slot != nullptr && api.ShowItemInfoOfSlot != nullptr && api.ShowItemInfoOfSlot(this, slot) != 0;
}

void EngineItemInfoWindow::Pair(EngineItemInfoWindow* left, EngineItemInfoWindow* right)
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    if (api.PairItemInfoWindows != nullptr)
    {
        api.PairItemInfoWindows(left, right);
    }
}
