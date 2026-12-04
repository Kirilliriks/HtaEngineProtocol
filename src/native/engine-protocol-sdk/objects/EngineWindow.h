// EngineWindow.h
//
// The game's interface (data\if): its windows and its UI manager, for an extension's own
// dialogs and buttons in the game's look.
//
// A window is the engine's (class Wnd and its subclasses: ModalWnd, ButtonWnd, EditWnd,
// StringsListBoxWnd, ...), used through a pointer to it like EngineObject (no data members,
// fields read at offsets of the running build). Its layout - position, look, text, children -
// comes from an XML file in the format of data\if\dialogs\*.xml; a child sends its commands
// (a button's click) to its parent, which is what WindowCommandEvent reports:
//
//     // a dialog: layout in data\extensions\my-extension\ui\mydialog.xml (top Node class="ModalWnd")
//     EngineWindow* dialog = EngineUserInterface::CreateWindowFromLayout("ModalWnd", path);
//     dialogId = EngineUserInterface::AddWindow(dialog);
//     EngineUserInterface::ShowWindow(dialogId);                  // modal, over everything
//
//     // a button on an engine window, when the game creates that window
//     void OnWindowCreated(const WindowCreatedEvent& event)
//     {
//         if (event.windowId == EngineUserInterface::GetWindowId("IW_WND_MAINMENU"))
//             static_cast<EngineWindow*>(event.window)->AddChild(
//                 EngineUserInterface::CreateWindowFromLayout("ButtonWnd", buttonPath));
//     }
//
//     EventResult OnWindowCommand(const WindowCommandEvent& event)  // the button's id
//     {
//         return event.commandId == MyButtonId && event.commandType == 1 ? (Open(), EventResult::Block)
//                                                                       : EventResult::Continue;
//     }
//
// A ModalWnd closes itself on the commands 1..3 (a button with id 1: "Exit" / "Cancel").
// Everything here runs engine code: the game thread only (listeners of the UI events are on it).
// A window pointer stays valid while its dialog exists; an engine window (uiwindows.xml) is
// created again when a level loads - take it from WindowCreatedEvent or GetWindow each time.

#pragma once

#include "objects/EngineCharacters.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

class EngineWindow
{
public:
    EngineWindow() = delete;
    EngineWindow(const EngineWindow&) = delete;
    EngineWindow& operator=(const EngineWindow&) = delete;

    static constexpr const EngineClassName* ClassName = &EngineClasses::Window;

    // The command type of a click (WindowCommandEvent::commandType).
    static constexpr std::int32_t ClickedCommand = 1;

    template <typename View = EngineWindow>
    static View* At(std::uintptr_t address)
    {
        return reinterpret_cast<View*>(address);
    }

    std::uintptr_t GetAddress() const { return reinterpret_cast<std::uintptr_t>(this); }

    std::string_view GetName() const;  // its layout's "name"
    int GetCommandId() const;          // its layout's "id", what its commands carry
    int GetWindowId() const;           // a top window's id in the UI manager
    // Its flags (bit 0: shown by its own Show - a top window on the screen, a page or dialog in its
    // parent; a fixed child of a layout, a menu's button, keeps 0 and shows with its parent).
    std::uint32_t GetFlags() const;
    bool IsShown() const { return (GetFlags() & 1) != 0; }  // shown by its own Show (see GetFlags)

    EngineWindow* GetParent() const;
    EngineWindow* GetFirstChild() const;
    EngineWindow* GetNextSibling() const;

    // The child (at any depth) with this name, null if none; FindChildAs also checks its class.
    EngineWindow* FindChild(std::string_view name) const;
    template <typename View>
    View* FindChildAs(std::string_view name) const
    {
        EngineWindow* const child = FindChild(name);
        return child != nullptr ? child->As<View>() : nullptr;
    }

    // Adds a window (CreateWindowFromLayout) as its last child; it then belongs to this one.
    // The last child is drawn under its siblings, the first one over them:
    bool AddChild(EngineWindow* child);
    // Makes a child of this window its first one, drawn over its siblings (a button added to a
    // window whose background is a child too). False when it is not a direct child.
    bool MoveChildToFront(EngineWindow* child);
    // Takes a child out (not drawn here; AddChild of another window may take it). False
    // when it is not a direct child.
    bool RemoveChild(EngineWindow* child);

    // The text it shows (its caption; what an EditWnd holds), and a new one (shown as given:
    // the "^Key^" of a layout's caption is looked up in the game's strings only when loading).
    std::string_view GetText() const;
    // Its picture's file name (a path from the game's folder, as its layout's backimage gives it; empty: none), and
    // another picture through the game's own SetBackImage (false when the game did not load it).
    std::string_view GetBackImage() const;
    bool SetBackImage(const std::string& file);
    void SetText(const char* text);
    void SetText(const std::string& text) { SetText(text.c_str()); }

    void SetEnabled(bool enabled);
    // The pane it is drawn with, by its name in the frames file (the layout's paneName).
    void SetPane(const char* paneName);
    // True: its next hide ends at once, without its layout's hide animation, until this is cleared.
    void SetHideAnimationSkipped(bool skipped);
    // Plays its layout's show or hide animation as the radar slides a distance line out and back: it stays
    // where it is among its parent's children (no Show, no Hide) and ends at the animation's end point (at once
    // while it is not on the screen), whatever the layout's animationEnabled says.
    void PlayAnimation(bool show);
    // A ButtonWnd drawn pressed or not. The mouse's next press and release on it changes this too.
    void SetPressed(bool pressed);

    // Its text colour (ARGB, the layout's textColor), and a new one (as the game's own windows
    // change it, e.g. a reply line under the mouse).
    std::uint32_t GetTextColor() const;
    void SetTextColor(std::uint32_t argb);

    // Gives this window a command as if one of its children sent it (the window's own
    // OnCommand, e.g. the main menu's New Game: SendCommand(600101)), at once and without a
    // WindowCommandEvent. True when the window handled it.
    bool SendCommand(int commandId, std::int32_t commandType = ClickedCommand);

    // Its place in its parent (the layout's "org": x, y, width, height).
    struct Rectangle
    {
        float x = 0.0f;
        float y = 0.0f;
        float width = 0.0f;
        float height = 0.0f;
    };
    Rectangle GetRectangle() const;
    // Its show and hide animations and the one playing, for a log line: each there or not, skipped or not, its
    // kind; the playing one's start and end; where the window is and its base place. Game thread.
    std::string DescribeAnimations() const;
    // Its show or hide animation as its layout's <AnimationOnShow> / <AnimationOnHide> set it, the whole record (empty:
    // not in this game build), and another put in its place (one of another window: the same slide).
    std::vector<std::uint8_t> GetAnimationRecord(bool show) const;
    void SetAnimationRecord(bool show, const std::vector<std::uint8_t>& record);
    // Its show or hide animation's start and end points moved by (x, y) (a USER animation's: in its parent).
    void ShiftAnimation(bool show, float x, float y);
    // Whether the game's own Show / Hide play it (the layout's animationEnabled).
    void SetAnimationEnabled(bool show, bool enabled);
    // Its show or hide animation's end point (a USER animation's: in its parent); false: not in this game build.
    bool GetAnimationEnd(bool show, float& x, float& y) const;
    void SetPosition(float x, float y);  // what dragging a window does; its animations start there too
    // A new place and size in its parent, through the window's own SetRect (a text box lays its text
    // out again); its animations start there too.
    void SetRectangle(const Rectangle& rectangle);

    // Its layout's wrap is not 0: its caption is broken into lines at its width.
    bool IsWrapping() const;
    struct Size
    {
        float width = 0.0f;
        float height = 0.0f;
    };
    // The size text takes in its font, as the game measures a caption before drawing it: one line,
    // or with wrapWidth > 0 and a wrapping window its lines broken at wrapWidth. 0 x 0 when it
    // cannot be measured.
    Size MeasureText(const std::string& text, float wrapWidth = 0.0f) const;

    EngineClass GetClass() const { return EngineClass::OfObject(GetAddress()); }
    bool IsKindOf(const EngineClassName& className) const { return GetClass().IsKindOf(className); }

    template <typename View>
    View* As()
    {
        return IsKindOf(*View::ClassName) ? reinterpret_cast<View*>(this) : nullptr;
    }
};

// A list of text lines (StringsListBoxWnd). It sends WindowCommandEvent commandType 5 when its
// selection changed.
class EngineListBoxWindow : public EngineWindow
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::ListBoxWindow;
    static constexpr std::int32_t SelectionChangedCommand = 5;
    static constexpr std::int32_t ItemChosenCommand = 4;  // a double click on a line

    int GetItemCount() const;
    std::string_view GetItemText(int index) const;  // empty for an index out of range
    int GetSelection() const;                        // -1: none
    bool Select(int index);                          // false for an index out of range

    int AddItem(const char* text);  // its index, -1 when it failed
    int AddItem(const std::string& text) { return AddItem(text.c_str()); }
    void Clear();
};

// A drop-down list (ComboBoxWnd): each item has a text and an item data.
class EngineComboBoxWindow : public EngineWindow
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::ComboBoxWindow;

    // Selects the first item with this item data, as a player's choice: its index, -1 when none.
    int SelectData(int data);
    // The item data of the selected item, -1 when none is selected.
    int GetSelectedData() const;

    int AddItem(const char* text);  // at the end: its index, -1 when it failed
    int AddItem(const std::string& text) { return AddItem(text.c_str()); }
    void Clear();
    // Selects the item of that index as it shows (false for an index out of range); the selected
    // index, -1 when none.
    bool Select(int index);
    int GetSelection() const;
};

// A number in the game's digit pictures (ElectronicDigitalWnd), as the radar shows its distances. A layout holds
// its pattern, a window with the look and textColor (the digits' colour) and ImageWnd siblings named after it,
// one per place, left to right:
//
//     <Node name="wndDistance" class="Wnd" ... textColor="ffffaa00" />
//     <Node name="wndDistance_0" class="ImageWnd" org="78 38 8 16" ... />   (and _1, _2, ...)
//
//     EngineDigitalWindow* distance = EngineDigitalWindow::CreateFromPattern(dialog->FindChild("wndDistance"));
//     distance->SetNumber(157, 3);   // " 157" in its first three places
class EngineDigitalWindow : public EngineWindow
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::DigitalWindow;

    // Made in the pattern's parent, in the pattern's place (the pattern is deleted), the pattern's ImageWnd
    // siblings named <its name>_0, _1, ... its places; the large digit pictures or the small ones (the radar's).
    // Null when it failed (logged by EngineProtocol).
    static EngineDigitalWindow* CreateFromPattern(EngineWindow* pattern, bool largeSymbols = false);
    // number in its first width places, the places left of it blank; false when it is longer than width
    // (cut to width).
    bool SetNumber(int number, int width);
    void Clear();  // every place blank
    // Its places drawn in that colour (ARGB; the layout's textColor until then), as the game colours them.
    bool SetColor(std::uint32_t argb);
};

// A model in a window with its own camera (ItemModelWnd, NpcModelWnd: a town bar's npc portrait).
// A layout holds its pattern, a Node of class "ModelWnd" whose ModelTranslation, ModelRotation (x y
// z w) and ModelScale place the model; CreateFromPattern makes the window from it, as the game's
// dialogs do:
//
//     EngineModelWindow* portrait = EngineModelWindow::CreateFromPattern(dialog->FindChild("wndPortrait"));
//     portrait->ShowCharacter("r1_man", 0, 0);
class EngineModelWindow : public EngineWindow
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::ItemModelWindow;

    // Made from pattern (a ModelWnd) into the pattern's parent, in front of it, where the pattern
    // is; null when it failed (logged by EngineProtocol).
    static EngineModelWindow* CreateFromPattern(EngineWindow* pattern,
                                                const EngineClassName& className = EngineClasses::NpcModelWindow);

    // Shows a character (see EngineCharacters.h), modelName an id of data\models\animmodels.xml, skin
    // and cfg as an npc's (dynamicscene.xml), idling as a bar's npc (an NpcModelWnd goes on with
    // the next idle animation as one ends). False for an unknown model (logged by EngineProtocol). The
    // model must be loaded (EngineGame::LoadAnimatedModels); an empty name clears the window (it then
    // keeps no model, which a level's load may unload).
    bool ShowCharacter(const char* modelName, int skin, int cfg);
    // The cfg it shows, as the model limited it (a cfg past the model's last one shows the last); -1
    // without a model. The engine's model calls this number its skin.
    int GetSkin() const;
    // How many cfgs its character has (0 .. count - 1); -1 without a model.
    int GetSkinCount() const;
    // How many texture sets its character has (the skins of ShowCharacter, 0 .. count - 1); -1 without
    // a model.
    int GetTextureSetCount() const;
    // Its character's parts, each one's version count (empty without a model). The cfg is a number
    // with a digit per part, the first part's the most significant.
    std::vector<int> GetSkinParts() const;
};

// The UI manager: the windows of data\if\dialogs\uiwindows.xml and the ones added to it.
class EngineUserInterface
{
public:
    EngineUserInterface() = delete;

    // The window with this id, null if none.
    static EngineWindow* GetWindow(int windowId);
    // The id of a uiwindows.xml window by its name (e.g. "IW_WND_MAINMENU"), -1 if unknown.
    static int GetWindowId(const char* windowName);

    // A new window of className from a layout file whose top Node has that class (null on
    // failure, logged in engine-protocol.log). It belongs to the caller until AddWindow or
    // EngineWindow::AddChild takes it.
    static EngineWindow* CreateWindowFromLayout(const char* className, const std::filesystem::path& layoutFile);
    static EngineWindow* CreateWindowFromLayout(const EngineClassName& className, const std::filesystem::path& layoutFile)
    {
        return CreateWindowFromLayout(className.GetName().data(), layoutFile);
    }
    // A new window of className with no layout: as its class's constructor makes it (e.g. the item
    // tooltip, which the game makes so). It belongs to the caller as CreateWindowFromLayout's does.
    static EngineWindow* CreateWindowOfClass(const EngineClassName& className)
    {
        return CreateWindowFromLayout(className.GetName().data(), std::filesystem::path());
    }

    // The interface's screen, its windows' coordinates: 1024 x 768 in the game's own builds, 1920 x
    // 1080 in a 16:9 interface. CreateWindowFromLayout maps a layout written for 1024 x 768 onto it,
    // unless a folder 16_9 beside the file holds one of the same name: on 1920 x 1080 that one is used as
    // it is written (as the game's data\if\dialogs_16_9 beside dialogs).
    static EngineWindow::Size GetScreenSize();

    // A dialog for ShowWindow: its id, -1 on failure.
    static int AddWindow(EngineWindow* window);

    // A ModalWnd: as a modal dialog, and it returns once the dialog is closed, so anything the dialog
    // should open with is set before this call. Its WindowShownEvent also comes only then. A window
    // still sliding out after HideWindow has a parent, and the manager attaches only a window without
    // one: this does not bring it back (EngineWindow::AddChild on its parent does).
    static bool ShowWindow(int windowId);
    static bool HideWindow(int windowId);
    // The window is shown (on the screen's root window), e.g. EngineWindows::TownName: the
    // player is in a town.
    static bool IsWindowShown(int windowId);
    // The panel of the inventory, journal and town (MotherPanel): its open page while shown (-1:
    // hidden; 3 the inventory, 5 a town's bar, 6 its additional building, 7 the town's own page), and
    // a page opened as its tab buttons open it, the panel shown first when hidden.
    static int GetMotherPanelPage();
    static bool ShowMotherPanelPage(int page);
    // The in-game menu (Esc) closed as Esc closes it: its Resume back to its first page, then once
    // more, which hides it and gives the HUD back. A level loaded under the open menu leaves the
    // HUD off. False: it is still shown.
    static bool CloseGameMenu();
    // The in-game menu (Esc) is shown.
    static bool IsGameMenuShown();
    // The game's help window (EngineWindows::HelpNames, a modal) hidden as the game's own help close hides it
    // (the UI manager's hide; the modal ends with the next messages). True: one was shown and is hidden.
    static bool CloseHelpWindow();
    static bool IsHelpWindowShown();

    // Plays the interface sound of this name (data\if\frames\uischema2.xml's SoundInfo, e.g.
    // EngineSounds::PickupItemsFromGround) as the game's own windows play theirs. False when it
    // did not play (no sound system, the sounds off, no such sound).
    static bool PlaySound(const char* soundName);

    // The window the keys go to first, as the game chooses it (the keyboard focus - an edit box
    // being typed into -, or the top modal window); null while they go to the game. The key
    // bindings (KeyboardInputEvent) get every key besides: a hotkey checks this not to fire while
    // the player types, e.g. IsKindOf(EngineClasses::EditWindow).
    static EngineWindow* GetKeyboardWindow();
};

// The game's interface sounds (EngineUserInterface::PlaySound), by their names in
// data\if\frames\uischema2.xml.
namespace EngineSounds
{
    // what the player's "take" by chests plays once it took something
    inline constexpr const char* PickupItemsFromGround = "SOUND_PICKUP_ITEMS_FROM_GROUND";
}

// The game's own messages a level's script shows (Lua SpawnMessageBox; data\if\msgs), by id.
namespace EngineMessages
{
    inline constexpr int SubmarinePrompt = 8800;  // go aboard the submarine to the next location?
    inline constexpr int TravelPrompt = 8801;     // leave for the next location?
    // r1m1's tutorial (tr_Tutotial_Start, a new game's start): turn the help windows on? Yes: EnableAutoHelp(true)
    // and the HUD's help; its script turns auto help off first
    inline constexpr int HelpOffer = 90000;
}

// The game's own windows and what an extension takes from them (data\if\dialogs; the engine
// data's [ui] and [window]).
namespace EngineWindows
{
    // uiwindows.xml names (EngineUserInterface::GetWindowId)
    inline constexpr const char* MainMenuName = "IW_WND_MAINMENU";  // class EngineClasses::MainMenuWindow
    inline constexpr const char* TownName = "IW_DLG_TOWN";          // shown while the player is in a town
    // the HUD (MainGameInterfaceWnd, a full-screen window): its setup makes the radar, the speedometer and the HUD's
    // other windows its children; the game switches it off and on as a whole (a cutscene, the in-game menu)
    inline constexpr const char* HudName = "IW_WND_MAIN_GAME_INTERFACE";
    inline constexpr const char* SpeedometerName = "IW_WND_SPEEDOMETER";  // a child of the HUD
    // the panel of the town's buttons, the inventory, the journal and the talks: the town window's
    // leave hides it after the leave it asked (also a blocked one: TownLeaveAskedEvent; showing it
    // alone gives no town page: EngineTown::ShowWindow opens the town's window)
    inline constexpr const char* MotherPanelName = "IW_DLG_MOTHER_PANEL";
    // the help windows ([help]; modals, shown by the game's ShowHelp, HelpShowEvent): a help id's text, and the
    // HUD's help
    inline constexpr std::array<const char*, 2> HelpNames{"IW_WND_HELP_SIMPLE_MSG", "IW_WND_HELP_MAIN_GAME_INTERFACE"};
    // the countdown of a timed quest (CounterWnd, a top window left of the speedometer, shown while the quest runs):
    // its plate, and its places - two digits, the colon, two digits - in its layout (counterwnd.xml)
    inline constexpr const char* CounterName = "IW_WND_COUNTER";
    inline constexpr const char* CounterPlateName = "wndCounter";
    inline constexpr std::array<const char*, 5> CounterPlaceNames{"wndCounter_0", "wndCounter_1", "wndCounter_2",
                                                                  "wndCounter_3", "wndCounter_4"};
    // a town's bar and its additional building (the market): BarDlg windows, each with its npc list
    inline constexpr const char* BarName = "IW_DLG_BAR";
    inline constexpr const char* AdditionalBuildingName = "IW_DLG_ADDITIONAL_BUILDING";
    // its inventory page (EngineUserInterface::GetMotherPanelPage, [inventory-ui] mother-panel-page);
    // out of towns the panel stays shown on the last town's page while no page is open
    inline constexpr int MotherPanelInventoryPage = 3;
    // its town pages ([inventory-ui] mother-panel-page): the town's bar (IW_DLG_BAR), its additional
    // building (IW_DLG_ADDITIONAL_BUILDING), both with the town's people, and the town's own page
    // (TownDlg, shown as the player enters a town)
    inline constexpr int MotherPanelBarPage = 5;
    inline constexpr int MotherPanelAdditionalBuildingPage = 6;
    inline constexpr int MotherPanelTownPage = 7;
    // a page none of its tabs has: ShowMotherPanelPage closes every page and selects no tab (an
    // extension's own page shows over the panel then); MotherPanelPageEvent tells of every page
    inline constexpr int MotherPanelNoPage = 8;
    // its tab buttons (motherpanel.xml, 96 x 64, from x 218 on): the quest log the leftmost
    inline constexpr std::string_view MotherPanelQuestLogTabName = "tabBtn_Questlog";
    // the player's money under a talk's replies (playermoneywndInNpcDialog.xml, a PlayerMoneyWnd;
    // MoneyWindowRefreshedEvent) and the child of a money window that shows the money
    inline constexpr const char* NpcDialogMoneyName = "IW_WND_PLAYER_MONEY_IN_NPC_DIALOG";
    inline constexpr std::string_view MoneyValueName = "wndValue";

    // The main menu (mainmenuwnd.xml): the ids its OnCommand takes a click of, its buttons'
    // names, and the picture behind them (wndMainBg's backimage: a place for each of its 6
    // buttons, 60 px apart; "Credits" at 506).
    inline constexpr int MainMenuNewGameId = 600101;
    inline constexpr int MainMenuLoadGameId = 600102;
    inline constexpr std::string_view MainMenuLoadGameName = "itemLoad";
    inline constexpr std::string_view MainMenuChangeProfileName = "btnChangeProfile";
    inline constexpr std::string_view MainMenuOptionsName = "itemOptions";
    inline constexpr std::string_view MainMenuIntroName = "itemIntro";
    inline constexpr const char* MainMenuBackgroundPicture = "data\\if\\ico\\MainMenu\\menu_bkg.dds";

    // New Game's difficulty window (requestdifficultywnd.xml): a modal the main menu's New Game
    // shows before it starts the game, the profile's own difficulty selected; its Choose button
    // ends it, that difficulty kept in the profile.
    inline constexpr const char* RequestDifficultyName = "IW_WND_REQUEST_DIFFICULTY_LEVEL";
    inline constexpr int RequestDifficultyChooseId = 1;
    // its EngineComboBoxWindow of the levels: item data = the level's index in
    // data\gamedata\globalproperties.xml <DifficultyLevels> (0 EasyLevel, 1 MediumLevel, 2 HardLevel,
    // 3 ImpossibleLevel)
    inline constexpr std::string_view RequestDifficultyLevelsName = "cbDifficultyLevels";

    // The main menu's Change Profile window (changeprofilewnd.xml): the list of the profiles (an
    // EngineListBoxWindow, a profile's name per line, data\profiles\<name>) and its buttons Choose
    // (the selected profile into use), Create and Delete; the free space below Delete down to Exit.
    inline constexpr const char* ChangeProfileName = "IW_WND_CHANGE_PROFILE";
    inline constexpr std::string_view ChangeProfileListName = "wndProfileList";
    inline constexpr std::string_view ChangeProfileDeleteName = "btnDelete";

    // The load window (the main menu's and the in-game menu's Load Game, EngineGame::ShowLoadWindow):
    // its load raises LoadGameRequestEvent.
    inline constexpr const char* LoadWindowName = "IW_WND_LOAD";

    // The in-game menu (Esc; EngineClasses::GameMenuWindow): its OnCommand takes a click of type
    // EngineWindow::ClickedCommand or GameMenuClickCommand; Quit to Main Menu and Quit to Windows
    // ask their own questions after that.
    inline constexpr int GameMenuResumeId = 102;        // back one page; on the first, closes it (Esc)
    inline constexpr int GameMenuSaveGameId = 103;      // its button opens the save dialog
    inline constexpr int GameMenuLoadGameId = 104;      // ... the load dialog
    inline constexpr int GameMenuLoadLastGameId = 105;  // the death menu's: the last save loaded
    inline constexpr int GameMenuQuitToMainMenuId = 106;
    inline constexpr int GameMenuQuitToWindowsId = 107;
    inline constexpr std::int32_t GameMenuClickCommand = 5;

    // A ModalWnd closes itself on the commands 1..3: an extension's "Cancel" / "Back" button
    // takes this id.
    inline constexpr int ModalCloseId = 3;
}

