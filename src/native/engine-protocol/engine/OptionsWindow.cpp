// OptionsWindow.cpp

#include "engine/OptionsWindow.h"

#include "EngineProtocol.h"
#include "protocol/Protocol.h"
#include "truxx/game/uiWindows/OptionsWnd.h"
#include "truxx/engine/ui/ComboBoxWnd.h"
#include "truxx/engine/ui/SliderWnd.h"
#include "truxx/engine/ui/CheckWnd.h"
#include "truxx/engine/ui/Wnd.h"
#include "engine/GameFiles.h"
#include "engine/Texts.h"
#include "engine/UserInterface.h"
#include "extensions/SettingsRegistry.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"
#include "objects/EngineWindow.h"
#include "settings/ExtensionToolsTab.h"

#include <windows.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <memory>
#include <vector>

namespace Engine
{
    namespace
    {
        // As the game's pages: rows every 36 pixels from y 205, the buttons at y 590 (on the layouts'
        // 1024 x 768 screen; UserInterface maps them onto the interface's).
        constexpr float FirstRowTop = 205.0f;
        constexpr float RowHeight = 36.0f;
        constexpr float KeysGap = 4.0f;
        constexpr float KeysHeight = 176.0f;  // extensionkeyframe.xml
        // The key list's frame at its shortest: its borders (16, extensionkeylist.xml) and about four lines.
        constexpr float MinimumKeysHeight = 96.0f;
        constexpr float ButtonsTop = 590.0f;

        constexpr std::int32_t ClickedCommand = 1;
        constexpr std::int32_t ListChosenCommand = 4;    // a double click on a line
        constexpr std::int32_t ValueChangedCommand = 5;  // a slider, a combo box

        constexpr const char* SelectedPane = "PaneBtnOptionsSel";
        constexpr const char* UnselectedPane = "PaneBtnOptionsUnsel";
        constexpr const char* KeysChangedQuestion = "The keys were changed. Apply them?";

        // The tab buttons' panel (wndTabBg of data\if\dialogs\optionswnd.xml) has its dark slots
        // painted in, for the game's four tabs and Exit. The engine opens EngineProtocol's copy with a fifth slot
        // under the fourth (where the Extensions tab is) instead; the game's file stays as it is. A
        // 16:9 interface's layout (data\if\dialogs_16_9) draws the ico_hd picture, a build without
        // one never opens that path.
        struct TabPanel
        {
            const char* picture;
            const char* file;
        };
        constexpr TabPanel TabPanels[] = {{"data\\if\\ico\\OptionsWnd\\panel.dds", "optionspanel.dds"},
                                          {"data\\if\\ico_hd\\OptionsWnd\\panel.dds", "optionspanel_hd.dds"}};

        EngineClassName OptionsClass{"OptionsWnd"};
        EngineClassName OptionTabButtonClass{"OptionTabButton"};


        // A setting's row: its control (CheckWnd, SliderWnd or ComboBoxWnd) and a slider's step buttons.
        struct Row
        {
            std::size_t setting = 0;  // in the SettingsRegistry page
            EngineWindow* control = nullptr;
            EngineWindow* previous = nullptr;
            EngineWindow* next = nullptr;
        };

        // A line of the key list: the key shown, saved by Apply.
        struct KeyLine
        {
            std::size_t setting = 0;
            std::int32_t pending = 0;
        };

        // An extension's page, built when it is first opened and kept.
        struct ExtensionPage
        {
            const void* owner = nullptr;
            std::size_t settingCount = 0;  // the settings it was built for
            EngineWindow* window = nullptr;
            EngineWindow* back = nullptr;
            std::vector<Row> rows;
            EngineListBoxWindow* keyList = nullptr;
            EngineWindow* apply = nullptr;
            EngineWindow* defaults = nullptr;
            std::vector<KeyLine> keys;
            bool keysEdited = false;  // the player changed a line since the page was opened or applied
        };

        EngineWindow* options = nullptr;  // the options window the tab is on
        EngineWindow* tabButton = nullptr;
        EngineWindow* listPage = nullptr;  // built when the tab is first selected
        EngineListBoxWindow* extensionList = nullptr;
        EngineWindow* settingsButton = nullptr;
        std::vector<const void*> listedOwners;  // the list's lines
        std::vector<std::unique_ptr<ExtensionPage>> pages;
        EngineWindow* shownPage = nullptr;  // null: the tab is not selected
        ExtensionPage* shownExtension = nullptr;

        // An extension's text as shown: "^id^" (as a layout's caption writes it) is the game's text of
        // id, in the game's table with the extensions' texts; any other text is shown as it is.
        std::string Shown(const std::string& text)
        {
            if (text.size() > 2 && text.front() == '^' && text.back() == '^')
            {
                if (const char* const found = Texts::Find(text.substr(1, text.size() - 2).c_str()))
                {
                    return found;
                }
            }
            return text;
        }

        // A file of data\engine-protocol\ui as the engine opens it, an ANSI path; empty when the game's
        // folder has a character outside the ANSI code page: the engine cannot open it (and
        // path::string() would throw).
        std::string GetUiFile(const char* fileName)
        {
            const std::wstring path =
                (EngineProtocol::GetGameDirectory() / "data" / "engine-protocol" / "ui" / fileName).wstring();
            BOOL lost = FALSE;
            const int size = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, path.c_str(), static_cast<int>(path.size()),
                                                 nullptr, 0, nullptr, &lost);
            std::string text(size > 0 && !lost ? static_cast<std::size_t>(size) : 0, '\0');
            if (!text.empty())
            {
                WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, path.c_str(), static_cast<int>(path.size()), text.data(),
                                    size, nullptr, nullptr);
            }
            return text;
        }

        // A window from a layout file of data\engine-protocol\ui; null when it cannot be made (logged).
        EngineWindow* Create(const char* className, const char* fileName)
        {
            const std::string path = GetUiFile(fileName);
            if (path.empty())
            {
                Log::Write("options: data\\engine-protocol\\ui\\{} cannot be opened: the game's folder has a character "
                           "outside the ANSI code page",
                           fileName);
                return nullptr;
            }
            // inside the options window, which covers the screen with its contents in the middle
            return EngineWindow::At(UserInterface::CreateWindowFromLayout(
                className, path.c_str(), UserInterface::LayoutPlacement::Centred));
        }

        // The Extensions tab button below the game's last tab button (Game), as far from it as that one
        // is from the one above it (Control), in its size: where the game's own layout has its tabs.
        void PlaceTabButton(EngineWindow* window)
        {
            const EngineWindow* const last = window->FindChild("tabBtnGame");
            const EngineWindow* const above = window->FindChild("tabBtnControl");
            if (tabButton == nullptr || last == nullptr || above == nullptr)
            {
                return;  // the layout's own place
            }
            EngineWindow::Rectangle place = last->GetRectangle();
            place.y += place.y - above->GetRectangle().y;
            tabButton->SetRectangle(place);
        }

        // A page holds a reference of its own: taking it out of the options window never frees it.
        void Keep(EngineWindow* window)
        {
            ++hta::Wnd::At(window->GetAddress())->referenceCount;
        }

        // A part of a row, its layout's y inside the row; the last child is drawn under the others.
        EngineWindow* AddPart(EngineWindow* page, const char* className, const char* fileName, float top)
        {
            EngineWindow* const part = Create(className, fileName);
            if (part == nullptr)
            {
                return nullptr;
            }
            const EngineWindow::Rectangle place = part->GetRectangle();
            part->SetPosition(place.x, place.y + top * UserInterface::GetLayoutScale());
            UserInterface::AddChildWindow(page->GetAddress(), part->GetAddress());
            return part;
        }

        // A part made shorter at its bottom by height (layout pixels).
        void Shorten(EngineWindow* part, float height)
        {
            if (part == nullptr || height <= 0.0f)
            {
                return;
            }
            EngineWindow::Rectangle place = part->GetRectangle();
            place.height -= height * UserInterface::GetLayoutScale();
            part->SetRectangle(place);
        }

        void SetChecked(EngineWindow* check, bool checked)
        {
            hta::CheckWnd::At(check->GetAddress())->SetChecked(checked ? 1 : 0);
        }

        bool IsChecked(const EngineWindow* check)
        {
            return hta::CheckWnd::At(check->GetAddress())->state != 0;
        }

        int GetSliderPosition(const EngineWindow* slider)
        {
            return hta::SliderWnd::At(slider->GetAddress())->position;
        }

        void SetSliderPosition(EngineWindow* slider, int position)
        {
            hta::SliderWnd::At(slider->GetAddress())->SetPosition(position);
        }

        void SetSliderRange(EngineWindow* slider, int minimum, int maximum)
        {
            hta::SliderWnd::At(slider->GetAddress())->SetRange(minimum, maximum);
        }

        void AddChoice(EngineWindow* combo, const std::string& text)
        {
            UserInterface::AddComboBoxItem(combo->GetAddress(), text.c_str());
        }

        int GetChoice(const EngineWindow* combo)
        {
            return UserInterface::GetComboBoxSelection(combo->GetAddress());
        }

        void SelectChoice(EngineWindow* combo, int index)
        {
            hta::ComboBoxWnd::At(combo->GetAddress())->Select(index);
        }

        // The step buttons are off at the slider's ends, as on the game's pages.
        void EnableSteps(const Row& row, const SettingsRegistry::Setting& setting)
        {
            const int position = GetSliderPosition(row.control);
            if (row.previous != nullptr)
            {
                row.previous->SetEnabled(position > setting.minimum);
            }
            if (row.next != nullptr)
            {
                row.next->SetEnabled(position < setting.maximum);
            }
        }

        bool BuildList()
        {
            if (listPage != nullptr)
            {
                return true;
            }
            EngineWindow* const page = Create("Wnd", "extensionlistwnd.xml");
            if (page == nullptr)
            {
                return false;
            }
            extensionList = page->FindChildAs<EngineListBoxWindow>("lstExtensions");
            settingsButton = page->FindChild("btnSettings");
            if (extensionList == nullptr || settingsButton == nullptr)
            {
                Log::Write("options: extensionlistwnd.xml has no lstExtensions list or btnSettings button");
                return false;
            }
            Keep(page);
            listPage = page;
            return true;
        }

        void FillList()
        {
            UserInterface::ClearListBox(extensionList->GetAddress());
            listedOwners.clear();
            for (const std::unique_ptr<SettingsRegistry::Page>& page : SettingsRegistry::GetPages())
            {
                UserInterface::AddListBoxItem(extensionList->GetAddress(), Shown(page->title).c_str());
                listedOwners.push_back(page->owner);
            }
        }

        std::unique_ptr<ExtensionPage> BuildPage(const SettingsRegistry::Page& settings)
        {
            EngineWindow* const window = Create("Wnd", "extensionpagewnd.xml");
            if (window == nullptr)
            {
                return nullptr;
            }
            auto page = std::make_unique<ExtensionPage>();
            page->owner = settings.owner;
            page->settingCount = settings.settings.size();
            page->window = window;
            page->back = window->FindChild("btnBack");
            if (EngineWindow* const title = window->FindChild("wndTitle"))
            {
                title->SetText(Shown(settings.title));
            }

            float top = FirstRowTop;
            for (std::size_t index = 0; index < settings.settings.size(); ++index)
            {
                const SettingsRegistry::Setting& setting = settings.settings[index];
                if (setting.type == EngineProtocolSetting_Key)
                {
                    page->keys.push_back({index, setting.value});
                    continue;
                }
                if (top + RowHeight > ButtonsTop)
                {
                    Log::Write("options: no room on the page of {} for '{}'", settings.extensionName, setting.id);
                    continue;
                }
                Row row{index};
                switch (setting.type)
                {
                case EngineProtocolSetting_Toggle:
                    row.control = AddPart(window, "CheckWnd", "extensionsettingcheck.xml", top);
                    AddPart(window, "Wnd", "extensionsettingcheckemboss.xml", top);
                    break;
                case EngineProtocolSetting_Slider:
                    row.previous = AddPart(window, "ButtonWnd", "extensionsettingsliderprev.xml", top);
                    row.control = AddPart(window, "SliderWnd", "extensionsettingslider.xml", top);
                    row.next = AddPart(window, "ButtonWnd", "extensionsettingslidernext.xml", top);
                    if (row.control != nullptr)
                    {
                        SetSliderRange(row.control, setting.minimum, setting.maximum);
                    }
                    break;
                case EngineProtocolSetting_Choice:
                    row.control = AddPart(window, "ComboBoxWnd", "extensionsettingcombo.xml", top);
                    AddPart(window, "Wnd", "extensionsettingcomboemboss.xml", top);
                    if (row.control != nullptr)
                    {
                        for (const std::string& choice : setting.choices)
                        {
                            AddChoice(row.control, Shown(choice));
                        }
                    }
                    break;
                default:
                    break;
                }
                if (EngineWindow* const label = AddPart(window, "Wnd", "extensionsettinglabel.xml", top))
                {
                    label->SetText(Shown(setting.label));
                }
                if (row.control != nullptr)
                {
                    page->rows.push_back(row);
                }
                top += RowHeight;
            }

            if (!page->keys.empty())
            {
                // The key list takes the room the rows leave above the buttons, at most its layout's height: on a
                // page with more rows it is shorter and scrolls.
                const float keysTop = top + KeysGap;
                const float keysHeight = std::min(KeysHeight, ButtonsTop - keysTop);
                if (keysHeight < MinimumKeysHeight)
                {
                    Log::Write("options: no room on the page of {} for its keys", settings.extensionName);
                    page->keys.clear();
                }
                else if (EngineWindow* const list = AddPart(window, "StringsListBoxWnd", "extensionkeylist.xml", keysTop))
                {
                    page->keyList = list->As<EngineListBoxWindow>();
                    Shorten(list, KeysHeight - keysHeight);
                    Shorten(AddPart(window, "Wnd", "extensionkeyframe.xml", keysTop), KeysHeight - keysHeight);
                    page->apply = AddPart(window, "ButtonWnd", "extensionkeyapply.xml", 0.0f);
                    AddPart(window, "Wnd", "extensionkeyapplyemboss.xml", 0.0f);
                    page->defaults = AddPart(window, "ButtonWnd", "extensionkeydefault.xml", 0.0f);
                    AddPart(window, "Wnd", "extensionkeydefaultemboss.xml", 0.0f);
                }
            }
            Keep(window);
            return page;
        }

        void FillKeys(const ExtensionPage& page, const SettingsRegistry::Page& settings)
        {
            if (page.keyList == nullptr)
            {
                return;
            }
            // the selection goes too: pick a line again to change its key once more
            UserInterface::ClearListBox(page.keyList->GetAddress());
            for (const KeyLine& line : page.keys)
            {
                const std::string text =
                    std::format("{}: {}", Shown(settings.settings[line.setting].label), KeySetting::GetKeyName(line.pending));
                UserInterface::AddListBoxItem(page.keyList->GetAddress(), text.c_str());
            }
        }

        bool KeysChanged(const ExtensionPage& page, const SettingsRegistry::Page& settings)
        {
            return std::ranges::any_of(page.keys, [&settings](const KeyLine& line)
                                       { return line.pending != settings.settings[line.setting].value; });
        }

        void TakeKeyValues(ExtensionPage& page, const SettingsRegistry::Page& settings)
        {
            for (KeyLine& line : page.keys)
            {
                line.pending = settings.settings[line.setting].value;
            }
            page.keysEdited = false;
        }

        void ApplyKeys(ExtensionPage& page, SettingsRegistry::Page& settings)
        {
            for (const KeyLine& line : page.keys)
            {
                SettingsRegistry::SetValue(settings, line.setting, line.pending);
            }
            TakeKeyValues(page, settings);
            FillKeys(page, settings);
        }

        // Before the shown page goes: changed keys are applied or dropped, as the player says.
        // False: the player stays (only when canStay).
        bool MayLeave(bool canStay)
        {
            if (shownExtension == nullptr)
            {
                return true;
            }
            SettingsRegistry::Page* const settings = SettingsRegistry::FindPage(shownExtension->owner);
            if (settings == nullptr || !KeysChanged(*shownExtension, *settings))
            {
                return true;
            }
            const int answer = UserInterface::ShowMessageBox(KeysChangedQuestion, UserInterface::MessageBoxYesNoCancel);
            if (answer == UserInterface::MessageBoxYes)
            {
                ApplyKeys(*shownExtension, *settings);
                return true;
            }
            if (answer != UserInterface::MessageBoxNo && canStay)
            {
                return false;
            }
            TakeKeyValues(*shownExtension, *settings);
            FillKeys(*shownExtension, *settings);
            return true;
        }

        void ShowPage(EngineWindow* page)
        {
            if (shownPage == page)
            {
                return;
            }
            if (shownPage != nullptr)
            {
                UserInterface::RemoveChildWindow(options->GetAddress(), shownPage->GetAddress());
            }
            shownExtension = nullptr;
            // as the game adds a page: the last child, then in front
            UserInterface::AddChildWindow(options->GetAddress(), page->GetAddress());
            UserInterface::MoveChildWindowToFront(options->GetAddress(), page->GetAddress());
            shownPage = page;
        }

        void OpenTab()
        {
            if (shownPage != nullptr || !BuildList())
            {
                return;
            }
            // the game's page leaves as for another tab; the control page may keep its tab (it
            // asks about unapplied key bindings)
            hta::OptionsWnd& game = *hta::OptionsWnd::At(options->GetAddress());
            game.SelectNoTab();
            if (game.currentTab != hta::OptionsWnd::NoTab)
            {
                return;
            }
            UserInterface::SetWindowPane(tabButton->GetAddress(), SelectedPane);
            ShowPage(listPage);
            FillList();
        }

        void CloseTab()
        {
            if (shownPage == nullptr)
            {
                return;
            }
            UserInterface::RemoveChildWindow(options->GetAddress(), shownPage->GetAddress());
            shownPage = nullptr;
            shownExtension = nullptr;
            UserInterface::SetWindowPane(tabButton->GetAddress(), UnselectedPane);
        }

        void OpenExtension(const void* owner)
        {
            SettingsRegistry::Page* const settings = SettingsRegistry::FindPage(owner);
            if (settings == nullptr)
            {
                return;
            }
            auto page = std::ranges::find(pages, owner, &ExtensionPage::owner);
            if (page != pages.end() && (*page)->settingCount != settings->settings.size())
            {
                pages.erase(page);  // settings were added since: built again (the old window is not used)
                page = pages.end();
            }
            if (page == pages.end())
            {
                std::unique_ptr<ExtensionPage> built = BuildPage(*settings);
                if (!built)
                {
                    return;
                }
                pages.push_back(std::move(built));
                page = pages.end() - 1;
            }
            ShowPage((*page)->window);
            shownExtension = page->get();
            TakeKeyValues(*shownExtension, *settings);
            OptionsWindow::ShowValues();
        }

        void OnListCommand(const EngineWindow* sender, std::int32_t commandType)
        {
            if ((sender == extensionList && commandType == ListChosenCommand) ||
                (sender == settingsButton && commandType == ClickedCommand))
            {
                const int line = extensionList->GetSelection();
                if (line >= 0 && static_cast<std::size_t>(line) < listedOwners.size())
                {
                    OpenExtension(listedOwners[static_cast<std::size_t>(line)]);
                }
            }
        }

        void OnPageCommand(ExtensionPage& page, const EngineWindow* sender, std::int32_t commandType)
        {
            SettingsRegistry::Page* const settings = SettingsRegistry::FindPage(page.owner);
            if (settings == nullptr)
            {
                return;
            }
            if (commandType == ClickedCommand && sender == page.back)
            {
                if (MayLeave(true))
                {
                    ShowPage(listPage);
                    FillList();
                }
                return;
            }
            if (commandType == ClickedCommand && sender == page.apply)
            {
                ApplyKeys(page, *settings);
                return;
            }
            if (commandType == ClickedCommand && sender == page.defaults)
            {
                for (KeyLine& line : page.keys)
                {
                    line.pending = settings->settings[line.setting].defaultValue;
                }
                page.keysEdited = true;
                FillKeys(page, *settings);
                return;
            }
            for (const Row& row : page.rows)
            {
                const SettingsRegistry::Setting& setting = settings->settings[row.setting];
                if (sender == row.control)
                {
                    if (setting.type == EngineProtocolSetting_Toggle && commandType == ClickedCommand)
                    {
                        SettingsRegistry::SetValue(*settings, row.setting, IsChecked(row.control) ? 1 : 0);
                    }
                    else if (setting.type == EngineProtocolSetting_Slider && commandType == ValueChangedCommand)
                    {
                        SettingsRegistry::SetValue(*settings, row.setting, GetSliderPosition(row.control));
                        EnableSteps(row, setting);
                    }
                    else if (setting.type == EngineProtocolSetting_Choice && commandType == ValueChangedCommand)
                    {
                        if (const int index = GetChoice(row.control); index >= 0)
                        {
                            SettingsRegistry::SetValue(*settings, row.setting, index);
                        }
                    }
                    return;
                }
                if (commandType == ClickedCommand && sender != nullptr &&
                    (sender == row.previous || sender == row.next))
                {
                    SetSliderPosition(row.control, GetSliderPosition(row.control) + (sender == row.next ? 1 : -1));
                    // as its own command of the change would (it may come too, then changes nothing)
                    SettingsRegistry::SetValue(*settings, row.setting, GetSliderPosition(row.control));
                    EnableSteps(row, setting);
                    return;
                }
            }
        }
    }

    bool OptionsWindow::Install(std::string& errorMessage)
    {
        if (installed)
        {
            return true;
        }
        if (!UserInterface::InstallCreation(errorMessage) || !UserInterface::InstallCommands(errorMessage) ||
            !CodePatcher::Install(Protocol::Get().hooks.optionsOnHide, &OnHide, originalOnHide, errorMessage))
        {
            return false;
        }
        installed = true;
        // before the options window is made: the renderer keeps the picture it loaded first
        for (const TabPanel& panel : TabPanels)
        {
            const std::string file = GetUiFile(panel.file);
            if (std::string redirectError = "the game's folder has a character outside the ANSI code page";
                file.empty() || !GameFiles::RedirectFile(panel.picture, file, redirectError))
            {
                Log::Write("options: {} not redirected, no slot under the Extensions tab: {}", panel.picture, redirectError);
            }
        }
        // the options window may be made already (it is one of the windows made at the game's start)
        const int windowId = UserInterface::GetWindowId("IW_WND_OPTIONS");
        if (windowId >= 0)
        {
            OnWindowCreated(UserInterface::GetWindow(windowId));
        }
        return true;
    }

    void OptionsWindow::OnWindowCreated(std::uintptr_t window)
    {
        if (window == 0 || window == (options != nullptr ? options->GetAddress() : 0) ||
            !EngineClass::OfObject(window).IsKindOf(OptionsClass))
        {
            return;
        }
        // another options window: nothing of the last one is used again
        options = nullptr;
        listPage = nullptr;
        extensionList = nullptr;
        settingsButton = nullptr;
        listedOwners.clear();
        pages.clear();
        shownPage = nullptr;
        shownExtension = nullptr;

        tabButton = Create("ButtonWnd", "extensionstabbutton.xml");
        if (tabButton == nullptr || !UserInterface::AddChildWindow(window, tabButton->GetAddress()))
        {
            Log::Write("options: no Extensions tab (data\\engine-protocol\\ui\\extensionstabbutton.xml)");
            tabButton = nullptr;
            return;
        }
        // in front of the window's background, as its own tab buttons
        UserInterface::MoveChildWindowToFront(window, tabButton->GetAddress());
        PlaceTabButton(EngineWindow::At(window));
        options = EngineWindow::At(window);
        Log::Write("options: Extensions tab added");
    }

    bool OptionsWindow::OnCommand(std::uintptr_t target, std::uintptr_t sender, std::int32_t commandType)
    {
        if (options == nullptr)
        {
            return false;
        }
        const EngineWindow* const from = EngineWindow::At(sender);
        if (from == tabButton)
        {
            if (commandType == ClickedCommand)
            {
                OpenTab();
            }
            return true;
        }
        if (listPage != nullptr && target == listPage->GetAddress())
        {
            if (shownPage == listPage)
            {
                OnListCommand(from, commandType);
            }
            return true;
        }
        for (const std::unique_ptr<ExtensionPage>& page : pages)
        {
            if (target == page->window->GetAddress())
            {
                if (page.get() == shownExtension)
                {
                    OnPageCommand(*page, from, commandType);
                }
                return true;
            }
        }
        // another tab or Exit while the tab is shown: changed keys first
        if (shownPage != nullptr && target == options->GetAddress() && commandType == ClickedCommand)
        {
            if (!MayLeave(true))
            {
                return true;
            }
            if (EngineClass::OfObject(sender).IsKindOf(OptionTabButtonClass))
            {
                CloseTab();  // the game shows its tab from none, as when the window is shown
            }
        }
        return false;
    }

    bool OptionsWindow::OnKeyDown(int keyCode)
    {
        // Esc stays the options window's (it closes it; changed keys are asked about then)
        if (shownExtension == nullptr || shownExtension->keyList == nullptr || keyCode == KeySetting::Escape ||
            keyCode == KeySetting::None)
        {
            return false;
        }
        const int selected = shownExtension->keyList->GetSelection();
        SettingsRegistry::Page* const settings = SettingsRegistry::FindPage(shownExtension->owner);
        if (selected < 0 || static_cast<std::size_t>(selected) >= shownExtension->keys.size() || settings == nullptr)
        {
            return false;
        }
        // one action per key: a line that had it has none now
        for (KeyLine& line : shownExtension->keys)
        {
            if (line.pending == keyCode)
            {
                line.pending = KeySetting::None;
            }
        }
        shownExtension->keys[static_cast<std::size_t>(selected)].pending = keyCode;
        shownExtension->keysEdited = true;
        FillKeys(*shownExtension, *settings);
        return true;
    }

    void OptionsWindow::ShowValues()
    {
        if (shownExtension == nullptr)
        {
            return;
        }
        SettingsRegistry::Page* const settings = SettingsRegistry::FindPage(shownExtension->owner);
        if (settings == nullptr)
        {
            return;
        }
        for (const Row& row : shownExtension->rows)
        {
            const SettingsRegistry::Setting& setting = settings->settings[row.setting];
            switch (setting.type)
            {
            case EngineProtocolSetting_Toggle:
                SetChecked(row.control, setting.value != 0);
                break;
            case EngineProtocolSetting_Slider:
                // its change command comes back with the same value
                SetSliderPosition(row.control, setting.value);
                EnableSteps(row, setting);
                break;
            case EngineProtocolSetting_Choice:
                SelectChoice(row.control, setting.value);
                break;
            default:
                break;
            }
        }
        if (!shownExtension->keysEdited)
        {
            TakeKeyValues(*shownExtension, *settings);
        }
        FillKeys(*shownExtension, *settings);
    }

    void OptionsWindow::Forget(const void* owner)
    {
        const auto page = std::ranges::find(pages, owner, &ExtensionPage::owner);
        const bool listed = std::ranges::find(listedOwners, owner) != listedOwners.end();
        if ((listed || page != pages.end()) && shownPage != nullptr)
        {
            CloseTab();
        }
        if (page != pages.end())
        {
            pages.erase(page);
        }
    }

    void __fastcall OptionsWindow::OnHide(std::uintptr_t window, std::uintptr_t unused)
    {
        if (options != nullptr && window == options->GetAddress() && shownPage != nullptr)
        {
            MayLeave(false);
            CloseTab();  // the game shows its last tab the next time
        }
        originalOnHide(window, unused);
    }
}
