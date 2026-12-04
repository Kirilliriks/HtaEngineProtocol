// EngineItemInfo.h
//
// The item tooltip (EngineItemInfoWindow, ItemInfoWnd) and the item slots it is shown for
// (EngineItemSlotWindow). The game has one tooltip (GetGameWindow): it shows the item under the mouse,
// a trunk's, the ground's or a shop's cell or a slot's, while the game tells every item slot of that
// item (ItemSlotHighlightEvent: the slots that take it are highlighted). More tooltips are made from a
// layout whose top Node has the class "ItemInfoWnd" (EngineUserInterface::CreateWindowFromLayout); a
// tooltip places itself at the game's cursor and sizes itself to its lines while it is drawn.
//
//     EngineItemInfoWindow* const tooltip = EngineItemInfoWindow::GetGameWindow();
//     for (int index = 0; index < tooltip->GetLineCount(); ++index)
//     {
//         EngineItemInfoWindow::Line kind{};
//         std::string text;
//         if (tooltip->GetLine(index, kind, text) && kind == EngineProtocolItemInfoLine_Damage)
//             tooltip->SetLineText(index, EngineItemInfoWindow::ColorTag(0xFFFF0000) + text);  // red
//     }

#pragma once

#include "EngineProtocolApi.h"
#include "objects/EngineWindow.h"

#include <cstdint>
#include <string>
#include <string_view>

// An item slot: a truck's part slot (VehiclePartWnd), gadget slot (GadgetWnd) or a shop's item cell
// (RepositoryItemWnd).
class EngineItemSlotWindow : public EngineWindow
{
public:
    // The window as an item slot; null when it is none.
    static EngineItemSlotWindow* From(EngineWindow* window);

    // It takes the item under the mouse and is drawn highlighted (ItemSlotHighlightEvent).
    bool IsHighlighted() const;
    // The id of the object in it; -1: empty.
    int GetObjectId() const;
    // The frames file's pane its highlight is framed with (its frameDown; e.g. the truck's part slots' "PaneGun"),
    // also while an item is dragged over it, and another one (the game keeps it until it is set again).
    std::string_view GetHighlightPane() const;
    bool SetHighlightPane(const char* paneName);
};

// The item tooltip (ItemInfoWnd).
class EngineItemInfoWindow : public EngineWindow
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::ItemInfoWindow;
    using Line = EngineProtocolItemInfoLine;

    // The game's own tooltip (the UI manager's window); null before the game made it.
    static EngineItemInfoWindow* GetGameWindow();
    // The game's tooltip's window id (its windows' events name it).
    static int GetGameWindowId();
    // The colours of its lines' texts (ARGB): every line's, the item's name's, a warning's ("Broken", ...).
    static std::uint32_t GetTextColor();
    static std::uint32_t GetNameColor();
    static std::uint32_t GetWarningColor();
    // A colour tag: in a line's text it draws the text after it in that colour.
    static std::string ColorTag(std::uint32_t argb);

    // The slot whose item it shows; null: an item of a repository (a trunk, the ground, a shop).
    EngineItemSlotWindow* GetSlot() const;

    // Its lines, top to bottom: what each tells and its text.
    int GetLineCount() const;
    bool GetLine(int index, Line& kind, std::string& text) const;
    // A new text for a line, measured again (the tooltip sizes itself to it). The game writes the texts anew when it
    // fills the tooltip (ItemInfoFilledEvent).
    bool SetLineText(int index, const std::string& text);

    // Shows the item of a slot, as the slot's own mouse-over has the game's tooltip show it. False: an empty slot.
    bool ShowSlotItem(EngineItemSlotWindow* slot);

    // Two tooltips side by side: right at left's right edge, both moved left near the screen's right edge so they
    // fit; left placed at the cursor as the game places its tooltip. Null: no pair. The pair keeps both alive (the
    // game deletes its own tooltip when the mouse leaves the item): unpair once one is gone.
    static void Pair(EngineItemInfoWindow* left, EngineItemInfoWindow* right);
};
