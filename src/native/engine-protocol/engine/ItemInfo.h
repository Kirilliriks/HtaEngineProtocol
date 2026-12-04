// ItemInfo.h
//
// The item tooltip (ItemInfoWnd, [item-info] in the engine data) and the item slots it is shown for
// ([item-window]: VehiclePartWnd, GadgetWnd, RepositoryItemWnd). The game has one tooltip, the UI
// manager's window [item-info] window-id; an extension may make more from a layout (class
// "ItemInfoWnd") and show a slot's item in one (ShowSlot).
//
// Patched, each only once it is needed: the tooltip's Fill (ItemInfoFilledEvent after it), an item
// slot's Highlight and Unhighlight for the item under the mouse (ItemSlotHighlightEvent after them),
// and InfoWnd's draw, which places a tooltip at the game's cursor (Pair: two tooltips side by side).
// The rest calls the engine's own functions (ShowSlot, a line's measure) and writes its strings as
// it does (a line's text, a slot's highlight pane).

#pragma once

#include <cstdint>
#include <string>

namespace Engine
{
    class ItemInfo
    {
    public:
        ItemInfo() = delete;

        static bool InstallFill(std::string& errorMessage);           // ItemInfoFilledEvent
        static bool InstallSlotHighlight(std::string& errorMessage);  // ItemSlotHighlightEvent

        // The API (EngineProtocolApi), game thread only. A window that is no item tooltip (or slot) is refused.
        static int GetLineCount(std::uintptr_t window);
        // kind: an EngineProtocolItemInfoLine; text: the line's own (valid until it changes)
        static bool GetLine(std::uintptr_t window, int index, std::int32_t& kind, const char*& text);
        static bool SetLineText(std::uintptr_t window, int index, const char* text);
        static bool ShowSlot(std::uintptr_t window, std::uintptr_t slot);
        // right drawn at left's right edge, both inside the screen; 0 for either: no pair. The pair holds a
        // reference of each (the draw reads the other one's size), released when the pair changes.
        static void Pair(std::uintptr_t left, std::uintptr_t right);
        static bool SetSlotHighlightPane(std::uintptr_t slot, const char* paneName);

    private:
        static bool IsItemInfo(std::uintptr_t window);
        static bool IsItemSlot(std::uintptr_t window);
        static std::uintptr_t LineAt(std::uintptr_t window, int index);  // 0: none

        static std::uint32_t __stdcall FillHook(std::uintptr_t window, std::int32_t fresh);
        static void __fastcall HighlightHook(std::uintptr_t slot, std::uintptr_t unused, std::uintptr_t item);
        static void __fastcall UnhighlightHook(std::uintptr_t slot, std::uintptr_t unused);
        static std::int32_t __fastcall DrawHook(std::uintptr_t window, std::uintptr_t unused, std::uintptr_t context);
        static void RaiseHighlight(std::uintptr_t slot);
        static void AddPairReference(std::uintptr_t window, int count);  // the window deleted at no reference left

        using HighlightFunction = void(__fastcall*)(std::uintptr_t slot, std::uintptr_t unused, std::uintptr_t item);
        using UnhighlightFunction = void(__fastcall*)(std::uintptr_t slot, std::uintptr_t unused);
        using DrawFunction = std::int32_t(__fastcall*)(std::uintptr_t window, std::uintptr_t unused, std::uintptr_t context);

        static inline std::uintptr_t originalFill = 0;
        static inline HighlightFunction originalHighlight = nullptr;
        static inline UnhighlightFunction originalUnhighlight = nullptr;
        static inline DrawFunction originalDraw = nullptr;
        static inline std::uintptr_t pairLeft = 0;
        static inline std::uintptr_t pairRight = 0;
    };
}
