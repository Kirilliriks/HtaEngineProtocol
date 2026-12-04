// ItemInfo.cpp

#include "engine/ItemInfo.h"
#include "truxx/game/uiWindows/MainWindows/InfoLine.h"
#include "truxx/game/uiWindows/MainWindows/InfoWnd.h"

#include "EngineProtocolApi.h"
#include "engine/UserInterface.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"
#include "protocol/Protocol.h"
#include "truxx/game/uiWindows/MainWindows/ItemInfoWnd.h"
#include "stringm3d.h"
#include "truxx/game/uiWindows/CharWindows/ItemWnd.h"
#include "truxx/engine/ui/Wnd.h"
#include "truxx/game/CMiracle3d.h"

#include <algorithm>
#include <cmath>

namespace Engine
{
    namespace
    {
        // the fill hook: the window in eax, fresh on the stack
        const CodePatcher::RegisterConvention FillConvention{{CodePatcher::Register::Eax}, 1};
        using FillFunction = std::uint32_t(__stdcall*)(std::uintptr_t window, std::int32_t fresh);

        EngineClassName ItemInfoClass{"ItemInfoWnd"};
        // the item slots' classes (their base ItemWnd has no class of its own)
        EngineClassName VehiclePartWindowClass{"VehiclePartWnd"};
        EngineClassName GadgetWindowClass{"GadgetWnd"};
        EngineClassName RepositoryItemWindowClass{"RepositoryItemWnd"};

        const Protocol::ItemInfo& Data()
        {
            return Protocol::Get().itemInfo;
        }

        void AssignString(std::uintptr_t string, const char* text)
        {
            const EngineStringArgument argument{text != nullptr ? text : ""};
            hta::String::At(string)->Assign(reinterpret_cast<const hta::String*>(&argument));
        }
    }

    bool ItemInfo::InstallFill(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.itemInfoFill, FillConvention,
                                    reinterpret_cast<const void*>(&FillHook), originalFill, errorMessage);
    }

    bool ItemInfo::InstallSlotHighlight(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.itemWindowHighlight, &HighlightHook, originalHighlight, errorMessage) &&
               CodePatcher::Install(hooks.itemWindowUnhighlight, &UnhighlightHook, originalUnhighlight, errorMessage);
    }

    // After the fill: fresh lines (an item shown) or new texts in the old ones (a refresh).
    std::uint32_t __stdcall ItemInfo::FillHook(std::uintptr_t window, std::int32_t fresh)
    {
        const std::uint32_t result = reinterpret_cast<FillFunction>(originalFill)(window, fresh);
        if (window != 0 && EventDispatcher::HasListeners(EngineProtocolEvent_ItemInfoFilled))
        {
            EngineProtocolItemInfoFilledEvent event{reinterpret_cast<void*>(window)};
            EventDispatcher::Dispatch(EngineProtocolEvent_ItemInfoFilled, &event);
        }
        return result;
    }

    void __fastcall ItemInfo::HighlightHook(std::uintptr_t slot, std::uintptr_t unused, std::uintptr_t item)
    {
        originalHighlight(slot, unused, item);
        RaiseHighlight(slot);
    }

    void __fastcall ItemInfo::UnhighlightHook(std::uintptr_t slot, std::uintptr_t unused)
    {
        originalUnhighlight(slot, unused);
        RaiseHighlight(slot);
    }

    // highlighted: the slot's state the highlight's after its answer
    void ItemInfo::RaiseHighlight(std::uintptr_t slot)
    {
        if (slot == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_ItemSlotHighlight))
        {
            return;
        }
        const bool highlighted = hta::ItemWnd::At(slot)->state == hta::ItemWnd::StateSuitable;
        EngineProtocolItemSlotHighlightEvent event{reinterpret_cast<void*>(slot), highlighted ? 1 : 0};
        EventDispatcher::Dispatch(EngineProtocolEvent_ItemSlotHighlight, &event);
    }

    bool ItemInfo::IsItemInfo(std::uintptr_t window)
    {
        return window != 0 && EngineClass::OfObject(window).IsKindOf(ItemInfoClass);
    }

    bool ItemInfo::IsItemSlot(std::uintptr_t window)
    {
        if (window == 0)
        {
            return false;
        }
        const EngineClass engineClass = EngineClass::OfObject(window);
        return engineClass.IsKindOf(VehiclePartWindowClass) || engineClass.IsKindOf(GadgetWindowClass) ||
               engineClass.IsKindOf(RepositoryItemWindowClass);
    }

    std::uintptr_t ItemInfo::LineAt(std::uintptr_t window, int index)
    {
        if (!IsItemInfo(window) || index < 0)
        {
            return 0;
        }
        const hta::InfoWnd& game = *hta::InfoWnd::At(window);
        const auto begin = reinterpret_cast<std::uintptr_t>(game.linesBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(game.linesEnd);
        if (begin == 0 || end <= begin || static_cast<std::uintptr_t>(index) >= (end - begin) / hta::InfoLine::Size)
        {
            return 0;
        }
        return begin + static_cast<std::uintptr_t>(index) * hta::InfoLine::Size;
    }

    int ItemInfo::GetLineCount(std::uintptr_t window)
    {
        if (!IsItemInfo(window))
        {
            return 0;
        }
        const hta::InfoWnd& game = *hta::InfoWnd::At(window);
        const auto begin = reinterpret_cast<std::uintptr_t>(game.linesBegin);
        const auto end = reinterpret_cast<std::uintptr_t>(game.linesEnd);
        return begin != 0 && end > begin ? static_cast<int>((end - begin) / hta::InfoLine::Size) : 0;
    }

    bool ItemInfo::GetLine(std::uintptr_t window, int index, std::int32_t& kind, const char*& text)
    {
        kind = EngineProtocolItemInfoLine_Other;
        text = "";
        const std::uintptr_t line = LineAt(window, index);
        if (line == 0)
        {
            return false;
        }
        const Protocol::ItemInfo& data = Data();
        const std::uint32_t id = hta::InfoLine::At(line)->id;
        // Other has no engine id: the search starts after it
        for (std::int32_t candidate = EngineProtocolItemInfoLine_Other + 1; candidate < EngineProtocolItemInfoLine_Count;
             ++candidate)
        {
            if (data.lineIds[candidate] == id)
            {
                kind = candidate;
                break;
            }
        }
        if (const char* const lineText = hta::InfoLine::At(line)->text; lineText != nullptr)
        {
            text = lineText;
        }
        return true;
    }

    // As the fill's refresh of a line ([hooks] item-info-fill): the text assigned, then measured.
    bool ItemInfo::SetLineText(std::uintptr_t window, int index, const char* text)
    {
        const std::uintptr_t line = LineAt(window, index);
        if (line == 0)
        {
            return false;
        }
        AssignString(reinterpret_cast<std::uintptr_t>(&hta::InfoLine::At(line)->text), text);
        hta::ItemInfoWnd::MeasureLine(reinterpret_cast<void*>(line));
        return true;
    }

    // As an item slot's own function table +0x180 has the game's tooltip show its item: one reference of the slot
    // for the call, which ShowSlot releases (it keeps one of its own).
    bool ItemInfo::ShowSlot(std::uintptr_t window, std::uintptr_t slot)
    {
        if (!IsItemInfo(window) || !IsItemSlot(slot))
        {
            return false;
        }
        const std::int32_t objectId = hta::ItemWnd::At(slot)->objectId;
        if (objectId < 0)
        {
            return false;
        }
        ++hta::Wnd::At(slot)->referenceCount;
        hta::ItemInfoWnd::ShowSlot(hta::ItemInfoWnd::At(window), objectId, hta::ItemWnd::At(slot));
        return true;
    }

    // The pair holds a reference of each tooltip, as the game's own holders do: the game deletes its tooltip when the
    // mouse leaves the item (its reference released, the window freed at none left), and the other's draw reads it.
    void ItemInfo::AddPairReference(std::uintptr_t window, int count)
    {
        if (window == 0)
        {
            return;
        }
        const std::int32_t references = hta::Wnd::At(window)->referenceCount += count;
        if (references < 1)
        {
            hta::Wnd::At(window)->Delete(1);  // as the game releases one
        }
    }

    void ItemInfo::Pair(std::uintptr_t left, std::uintptr_t right)
    {
        const std::uintptr_t oldLeft = pairLeft;
        const std::uintptr_t oldRight = pairRight;
        pairLeft = 0;
        pairRight = 0;
        if (left != 0 && right != 0 && IsItemInfo(left) && IsItemInfo(right) && left != right)
        {
            if (std::string errorMessage;
                CodePatcher::Install(Protocol::Get().hooks.infoWindowDraw, &DrawHook, originalDraw, errorMessage))
            {
                pairLeft = left;
                pairRight = right;
                AddPairReference(left, 1);
                AddPairReference(right, 1);
            }
            else
            {
                Log::Write("item info: tooltips not paired: {}", errorMessage);
            }
        }
        // after the new pair's references: a tooltip of both pairs stays
        AddPairReference(oldLeft, -1);
        AddPairReference(oldRight, -1);
    }

    // The draw places the tooltip at the game's cursor (in pixels, read there): for the pair's tooltips the cursor
    // is moved for the call. Left keeps the cursor's x unless the pair would cross the screen's right edge; right
    // goes to left's right edge. Their widths are the ones of their last draw (a tooltip sizes itself there).
    std::int32_t __fastcall ItemInfo::DrawHook(std::uintptr_t window, std::uintptr_t unused, std::uintptr_t context)
    {
        const std::uintptr_t application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        float scaleX = 1.0f;
        float scaleY = 1.0f;
        float screenWidth = UserInterface::LayoutWidth;
        float screenHeight = UserInterface::LayoutHeight;
        if (window == 0 || (window != pairLeft && window != pairRight) || application == 0 ||
            !UserInterface::GetUiToScreenScale(scaleX, scaleY) || !UserInterface::GetScreenSize(screenWidth, screenHeight))
        {
            return originalDraw(window, unused, context);
        }
        // [window] origin: x, y, width, height
        const float leftWidth = hta::Wnd::At(pairLeft)->origin[2];
        const float rightWidth = hta::Wnd::At(pairRight)->origin[2];
        std::int32_t* const cursor = hta::CMiracle3d::At(application)->cursor;
        const std::int32_t cursorX = cursor[0];
        float leftX = static_cast<float>(cursorX) / scaleX;
        if (leftX + leftWidth + rightWidth > screenWidth)
        {
            leftX = std::max(0.0f, screenWidth - leftWidth - rightWidth);
        }
        const float x = window == pairLeft ? leftX : leftX + leftWidth;
        cursor[0] = static_cast<std::int32_t>(std::lround(x * scaleX));
        const std::int32_t result = originalDraw(window, unused, context);
        cursor[0] = cursorX;
        return result;
    }

    bool ItemInfo::SetSlotHighlightPane(std::uintptr_t slot, const char* paneName)
    {
        if (!IsItemSlot(slot) || paneName == nullptr)
        {
            return false;
        }
        // the pane's name is a string object: its address, not its text, is what AssignString takes
        AssignString(reinterpret_cast<std::uintptr_t>(&hta::ItemWnd::At(slot)->highlightPane), paneName);
        return true;
    }
}
