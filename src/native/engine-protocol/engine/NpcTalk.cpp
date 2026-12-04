// NpcTalk.cpp

#include "engine/NpcTalk.h"
#include "truxx/engine/ui/Wnd.h"

#include "truxx/Server/Objects/DynamicQuest.h"
#include "truxx/Server/Objects/Npc.h"
#include "truxx/game/TruxxUiManager.h"
#include "truxx/game/UiMisc/RepliesManager.h"
#include "truxx/game/UiMisc/Reply.h"
#include "truxx/game/uiWindows/TalkWithNpcDlg.h"
#include "truxx/game/uiWindows/TownWindows/ConversationWnd.h"
#include "truxx/game/uiWindows/TownWindows/NpcButton.h"
#include "truxx/game/uiWindows/TownWindows/NpcList.h"
#include "truxx/game/uiWindows/TownWindows/RepliesList.h"
#include "truxx/game/uiWindows/TownWindows/ReplyLine.h"
#include "truxx/game/dialogs/ReplyNode.h"

#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Npc.h"
#include "truxx/game/uiWindows/TalkWithNpcDlg.h"
#include "truxx/game/TruxxUiManager.h"
#include "truxx/game/CMiracle3d.h"
#include "truxx/engine/ui/Wnd.h"
#include "truxx/Server/Objects/Base/Obj.h"
#include "engine/DynamicQuestHooks.h"
#include "engine/ObjContainerHooks.h"
#include "engine/UserInterface.h"
#include "extensions/EventDispatcher.h"
#include "logging/Log.h"
#include "lua/GameLua.h"
#include "memory/CodePatcher.h"
#include "objects/EngineMemory.h"
#include "objects/EngineString.h"
#include "objects/EngineWindow.h"

#include <cstring>
#include <format>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace Engine
{
    namespace
    {
        // SetupForNpc: the window in eax, the npc in edi; Close: the window in eax, one stack argument
        const CodePatcher::RegisterConvention SetupConvention{{CodePatcher::Register::Eax, CodePatcher::Register::Edi},
                                                              0};
        const CodePatcher::RegisterConvention CloseConvention{{CodePatcher::Register::Eax}, 1};
        // the UI manager's name of the level's talk window (data\if\dialogs\uiwindows.xml)
        constexpr const char* TalkWindowName = "IW_DLG_TALK_WITH_NPC";
        // run-reply-result: the conversation in edi, the script in esi
        const CodePatcher::RegisterConvention ReplyResultConvention{
            {CodePatcher::Register::Edi, CodePatcher::Register::Esi}, 0};
        // OnPlayerPick: the conversation in eax, the reply in ebx
        const CodePatcher::RegisterConvention PickConvention{{CodePatcher::Register::Eax, CodePatcher::Register::Ebx},
                                                             0};
        // OnNpcLine: the conversation in eax, the line on the stack
        const CodePatcher::RegisterConvention NpcLineConvention{{CodePatcher::Register::Eax}, 1};
        constexpr std::size_t MaximumReplies = 100000;  // a map read past this is no replies' map

        // The engine's string comparison of the replies' names (unsigned bytes).
        int CompareNames(const char* left, const char* right)
        {
            const auto* a = reinterpret_cast<const unsigned char*>(left);
            const auto* b = reinterpret_cast<const unsigned char*>(right);
            for (; *a != 0 && *a == *b; ++a, ++b)
            {
            }
            return *a < *b ? -1 : (*a > *b ? 1 : 0);
        }
    }

    bool NpcTalk::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        // with the talks' hooks, before a town is entered: SetTalkButtonEnabled finds a bar's list
        // only through its fill, and a list filled before the hook stays unknown while shown
        if (std::string listError; !InstallListFill(listError))
        {
            Log::Write("npc talk: a bar's talk buttons cannot be greyed: {}", listError);
        }
        return CodePatcher::Install(hooks.npcTalkLuaShow, &LuaShowHook, originalLuaShow, errorMessage) &&
               (originalSetup != 0 ||
                CodePatcher::Install(hooks.npcTalkSetup, SetupConvention, reinterpret_cast<const void*>(&SetupHook),
                                     originalSetup, errorMessage)) &&
               (originalClose != 0 ||
                CodePatcher::Install(hooks.npcTalkClose, CloseConvention, reinterpret_cast<const void*>(&CloseHook),
                                     originalClose, errorMessage));
    }

    bool NpcTalk::InstallReplies(std::string& errorMessage)
    {
        return originalReplyResult != 0 ||
               CodePatcher::Install(Protocol::Get().hooks.dialogRunReplyResult, ReplyResultConvention,
                                    reinterpret_cast<const void*>(&ReplyResultHook), originalReplyResult, errorMessage);
    }

    bool NpcTalk::InstallPicks(std::string& errorMessage)
    {
        return originalPick != 0 ||
               CodePatcher::Install(Protocol::Get().hooks.dialogPlayerPick, PickConvention,
                                    reinterpret_cast<const void*>(&PickHook), originalPick, errorMessage);
    }

    bool NpcTalk::InstallMessages(std::string& errorMessage)
    {
        return originalNpcLine != 0 ||
               CodePatcher::Install(Protocol::Get().hooks.dialogNpcLine, NpcLineConvention,
                                    reinterpret_cast<const void*>(&NpcLineHook), originalNpcLine, errorMessage);
    }

    bool NpcTalk::InstallHover(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return (originalReplyLineEnter != nullptr ||
                CodePatcher::Install(hooks.dialogReplyLineEnter, &ReplyLineEnterHook, originalReplyLineEnter,
                                     errorMessage)) &&
               (originalReplyLineLeave != nullptr ||
                CodePatcher::Install(hooks.dialogReplyLineLeave, &ReplyLineLeaveHook, originalReplyLineLeave,
                                     errorMessage));
    }

    bool NpcTalk::InstallKeys(std::string& errorMessage)
    {
        return originalRepliesKey != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.dialogRepliesKey, &RepliesKeyHook, originalRepliesKey,
                                    errorMessage);
    }

    std::uint32_t NpcTalk::GetReplyColor(bool hovered)
    {
        return hovered ? hta::ReplyLine::HoverColor() : hta::ReplyLine::Color();
    }

    bool NpcTalk::SetTalkButtonEnabled(int npcObjectId, bool enabled, std::string_view note)
    {
        if (std::string errorMessage; !enabled && !InstallListFill(errorMessage))
        {
            Log::Write("npc talk: a bar's talk buttons cannot be greyed: {}", errorMessage);
            return false;
        }
        std::string buttonNote(note);
        if (enabled)
        {
            const auto found = disabledTalkNpcs.find(npcObjectId);
            if (found == disabledTalkNpcs.end())
            {
                return true;
            }
            buttonNote = std::move(found->second);  // the one its caption has
            disabledTalkNpcs.erase(found);
        }
        else if (!disabledTalkNpcs.emplace(npcObjectId, buttonNote).second)
        {
            return true;
        }
        // the bar's list only while it is shown: the engine fills a shown list only (npc-list-fill) and
        // fills it again whenever the bar's page opens - its buttons made anew, the hook greys the
        // disabled ones - so a hidden list (the player on another page) needs nothing; a list of an
        // interface made again since is gone
        if (npcList != 0 && IsBarList(npcList) && (hta::Wnd::At(npcList)->flags & 1) != 0)
        {
            ForEachTalkButton(npcList, [npcObjectId, enabled, &buttonNote](int npcId, std::uintptr_t button) {
                if (npcId == npcObjectId)
                {
                    EnableTalkButton(button, enabled, buttonNote);
                }
            });
        }
        return true;
    }

    bool NpcTalk::InstallListFill(std::string& errorMessage)
    {
        return originalNpcListFill != nullptr ||
               CodePatcher::Install(Protocol::Get().hooks.npcListFill, &NpcListFillHook, originalNpcListFill, errorMessage);
    }

    std::int32_t __stdcall NpcTalk::NpcListFillHook(std::uintptr_t list)
    {
        const std::int32_t result = originalNpcListFill(list);
        npcList = list;
        ForEachTalkButton(list, [](int npcId, std::uintptr_t button) {
            if (const auto found = disabledTalkNpcs.find(npcId); found != disabledTalkNpcs.end())
            {
                EnableTalkButton(button, false, found->second);
            }
        });
        return result;
    }

    // a direct child of a bar window (its wndNpcList), the windows taken from the UI manager: alive
    bool NpcTalk::IsBarList(std::uintptr_t list)
    {
        for (const char* const name : {EngineWindows::BarName, EngineWindows::AdditionalBuildingName})
        {
            const int windowId = UserInterface::GetWindowId(name);
            if (windowId >= 0 && UserInterface::IsChildWindow(UserInterface::GetWindow(windowId), list))
            {
                return true;
            }
        }
        return false;
    }

    template <typename Visit>
    void NpcTalk::ForEachTalkButton(std::uintptr_t list, Visit visit)
    {
        const hta::NpcList& npcs = *hta::NpcList::At(list);
        const auto begin = reinterpret_cast<std::uintptr_t>(npcs.items);
        const auto end = reinterpret_cast<std::uintptr_t>(npcs.itemsEnd);
        if (begin == 0 || end < begin)
        {
            return;
        }
        for (std::uintptr_t item = begin; item + hta::NpcList::ItemSize <= end; item += hta::NpcList::ItemSize)
        {
            const hta::NpcButton* const npcButton = EngineMemory::Read<hta::NpcButton*>(item);
            const auto button = npcButton != nullptr ? reinterpret_cast<std::uintptr_t>(npcButton->nameButton) : 0;
            if (button != 0)
            {
                visit(npcButton->npcId, button);
            }
        }
    }

    // [window] enable-function: a disabled button is drawn greyed and sends no click. The note goes
    // after its caption (the npc's name) while disabled, and off again when enabled.
    void NpcTalk::EnableTalkButton(std::uintptr_t button, bool enabled, std::string_view note)
    {
        constexpr std::size_t MaximumCaptionLength = 1024;
        hta::Wnd& window = *hta::Wnd::At(button);
        if (!enabled && !disabledTalkButtonPane.empty())
        {
            UserInterface::SetWindowPane(button, disabledTalkButtonPane.c_str());
        }
        window.Enable(enabled);
        if (note.empty())
        {
            return;
        }
        const std::string suffix = " " + std::string(note);
        std::string caption(EngineMemory::ReadText(reinterpret_cast<std::uintptr_t>(window.caption), MaximumCaptionLength));
        if (caption.ends_with(suffix) == !enabled)
        {
            return;  // as it should be already
        }
        caption = enabled ? caption.substr(0, caption.size() - suffix.size()) : caption + suffix;
        const EngineStringArgument argument{caption.c_str()};
        window.SetCaption(&argument);
    }

    std::uintptr_t NpcTalk::GetWindow()
    {
        const int windowId = UserInterface::GetWindowId(TalkWindowName);
        return windowId >= 0 ? UserInterface::GetWindow(windowId) : 0;
    }

    // The kept window is compared, never read, until the live talk window names it.
    std::uintptr_t NpcTalk::GetConversation()
    {
        const std::uintptr_t window = conversationWindow != 0 ? GetWindow() : 0;
        if (window == 0 ||
            reinterpret_cast<std::uintptr_t>(hta::TalkWithNpcDlg::At(window)->conversation) != conversationWindow)
        {
            conversationWindow = 0;
        }
        return conversationWindow;
    }

    std::uintptr_t NpcTalk::GetOpenConversation()
    {
        const std::uintptr_t conversation = GetConversation();
        if (conversation == 0 || (hta::Wnd::At(conversation)->flags & 1) == 0 ||
            hta::ConversationWnd::At(conversation)->npc == nullptr)
        {
            return 0;
        }
        return conversation;
    }

    std::uintptr_t NpcTalk::GetDialogWindow(int part)
    {
        const std::uintptr_t conversation = GetOpenConversation();
        if (conversation == 0)
        {
            return 0;
        }
        switch (part)
        {
        case EngineProtocolDialogWindow_Conversation:
            return conversation;
        case EngineProtocolDialogWindow_NpcText:
            return reinterpret_cast<std::uintptr_t>(hta::ConversationWnd::At(conversation)->npcText);
        case EngineProtocolDialogWindow_Replies:
            return reinterpret_cast<std::uintptr_t>(hta::ConversationWnd::At(conversation)->replies);
        default:
            return 0;
        }
    }

    // The colour part of the line's mouse enter / leave only: its hovered state stays the mouse's
    // (ButtonWnd's own enter / leave also track the mouse over the button).
    bool NpcTalk::HighlightReply(const char* replyName, int index, bool highlighted)
    {
        const Protocol& gameData = Protocol::Get();
        const Protocol::NpcTalk& data = gameData.npcTalk;
        const std::uintptr_t replies = GetDialogWindow(EngineProtocolDialogWindow_Replies);
        if (replies == 0)
        {
            return false;
        }
        const std::string_view name = replyName != nullptr ? replyName : "";
        std::uintptr_t found = 0;
        std::uintptr_t atIndex = 0;
        for (std::uintptr_t line = reinterpret_cast<std::uintptr_t>(hta::Wnd::At(replies)->firstChild); line != 0;
             line = reinterpret_cast<std::uintptr_t>(hta::Wnd::At(line)->nextSibling))
        {
            if (EngineMemory::Read<std::uintptr_t>(line) != data.replyLineFunctionTable)
            {
                continue;  // not a reply line
            }
            const hta::ReplyLine& replyLine = *hta::ReplyLine::At(line);
            if (!name.empty() && replyLine.reply != nullptr &&
                name == EngineString::GetText(reinterpret_cast<std::uintptr_t>(&replyLine.reply->name)))
            {
                found = line;
                break;
            }
            if (replyLine.index == index)
            {
                atIndex = line;
            }
        }
        const std::uintptr_t line = found != 0 ? found : atIndex;
        if (line == 0)
        {
            return false;
        }
        const std::uint32_t color = highlighted ? hta::ReplyLine::HoverColor() : hta::ReplyLine::Color();
        hta::Wnd::At(line)->SetTextColor(color);
        return true;
    }

    bool NpcTalk::PickReply(const char* replyName)
    {
        const std::uintptr_t reply = FindReply(replyName != nullptr ? replyName : "");
        if (reply == 0 || hta::Reply::At(reply)->role != hta::Reply::PlayerRole)
        {
            Log::Write("npc talk: '{}' is no player's reply", replyName != nullptr ? replyName : "");
            return false;
        }
        // OnPlayerPick does nothing for a hidden conversation or one without its npc (the window's
        // shown flag is where the talk window's is)
        const std::uintptr_t conversation = GetOpenConversation();
        if (conversation == 0)
        {
            Log::Write("npc talk: no conversation is open for the reply '{}'", replyName);
            return false;
        }
        static const auto caller =
            reinterpret_cast<PickFunction>(CodePatcher::MakeCaller(Protocol::Get().hooks.dialogPlayerPick.address, PickConvention));
        const auto pick = originalPick != 0 ? reinterpret_cast<PickFunction>(originalPick) : caller;
        if (pick == nullptr)
        {
            Log::Write("npc talk: OnPlayerPick cannot be called");
            return false;
        }
        pick(conversation, reply);
        return true;
    }

    bool NpcTalk::PickJobReply(const char* replyName, int questObjectId)
    {
        EngineProtocolDynamicQuest job{};
        if (!DynamicQuestHooks::Get(questObjectId, job))
        {
            Log::Write("npc talk: no town job {} for the reply '{}'", questObjectId, replyName != nullptr ? replyName : "");
            return false;
        }
        const std::uintptr_t conversation = GetOpenConversation();
        const hta::Npc* const npc = conversation != 0 ? hta::ConversationWnd::At(conversation)->npc : nullptr;
        // the click's own step ([dialogs] npc-no-town-jobs): the line's job is the talk's, unless the npc
        // offers none
        if (npc != nullptr && npc->noTownJobs == 0)
        {
            hta::ConversationWnd::At(conversation)->dynamicQuest =
                hta::DynamicQuest::At(ObjContainerHooks::FindObject(questObjectId));
        }
        return PickReply(replyName);
    }

    bool NpcTalk::RunNpcScript(int npcObjectId, const char* script)
    {
        const std::uintptr_t npc = npcObjectId >= 0 ? ObjContainerHooks::FindObject(npcObjectId) : 0;
        if (npcObjectId >= 0 && npc == 0)
        {
            Log::Write("npc talk: no npc {} for a script", npcObjectId);
            return false;
        }
        const EngineStringArgument text{script != nullptr ? script : ""};
        return hta::TalkWithNpcDlg::RunReplyScript(reinterpret_cast<const hta::String*>(&text), hta::Npc::At(npc)) != 0;
    }

    bool NpcTalk::IsWindowShown()
    {
        const std::uintptr_t window = GetWindow();
        return window != 0 && (hta::Wnd::At(window)->flags & 1) != 0;
    }

    bool NpcTalk::TalkWithNpc(int npcObjectId)
    {
        const std::uintptr_t window = GetWindow();
        if (window == 0 || (hta::Wnd::At(window)->flags & 1) == 0)
        {
            Log::Write("npc talk: no talk window is shown for npc {}", npcObjectId);
            return false;
        }
        const SetupFunction setup = GetSetup();
        if (setup == nullptr)
        {
            Log::Write("npc talk: SetupForNpc cannot be called");
            return false;
        }
        hta::TalkWithNpcDlg::At(window)->talkState = hta::TalkWithNpcDlg::ClickedState;  // as the npc's button does
        const bool started = (setup(window, npcObjectId) & 0xFF) != 0;
        if (!started)
        {
            Log::Write("npc talk: the talk with npc {} did not start", npcObjectId);
            return false;
        }
        talkOpen = true;
        return true;
    }

    bool NpcTalk::ShowTalk(int npcObjectId)
    {
        const std::uintptr_t window = GetWindow();
        if (window == 0)
        {
            Log::Write("npc talk: no talk window for npc {}", npcObjectId);
            return false;
        }
        ++scriptShows;  // its start is the scripts' kind, as Lua TalkWithNpcDlg:Show's
        const bool started = (hta::TalkWithNpcDlg::Show(hta::TalkWithNpcDlg::At(window), npcObjectId) & 0xFF) != 0;
        --scriptShows;
        if (!started)
        {
            Log::Write("npc talk: the talk with npc {} did not start", npcObjectId);
            return false;
        }
        return true;
    }

    // Only a talk that started can end (a blocked or failed start leaves the window as it was).
    std::int32_t __stdcall NpcTalk::SetupHook(std::uintptr_t window, std::int32_t npcId)
    {
        const auto original = reinterpret_cast<SetupFunction>(originalSetup);
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_NpcTalkStart))
        {
            const std::int32_t result = original(window, npcId);
            talkOpen = talkOpen || (result & 0xFF) != 0;
            return result;
        }
        const std::int32_t state = hta::TalkWithNpcDlg::At(window)->talkState;
        const EngineProtocolNpcTalkOrigin origin =
            scriptShows > 0                                ? EngineProtocolNpcTalkOrigin_Script
            : state == hta::TalkWithNpcDlg::ContinuedState ? EngineProtocolNpcTalkOrigin_Continue
                                                           : EngineProtocolNpcTalkOrigin_Click;
        EngineProtocolNpcTalkStartEvent event{EngineProtocolWorkshopServiceStage_Before, origin, npcId, 0};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_NpcTalkStart, &event) == EngineProtocolEventResult_Block)
        {
            return 0;
        }
        const std::int32_t result = original(window, npcId);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        event.started = (result & 0xFF) != 0 ? 1 : 0;  // a bool in al
        talkOpen = talkOpen || event.started != 0;
        EventDispatcher::Dispatch(EngineProtocolEvent_NpcTalkStart, &event);
        return result;
    }

    // Close does nothing for a window that is not shown or not the active one: a talk ended when
    // it set the closed state.
    void __stdcall NpcTalk::CloseHook(std::uintptr_t window, std::uint32_t leaveTown)
    {
        reinterpret_cast<CloseFunction>(originalClose)(window, leaveTown);
        if (!talkOpen || hta::TalkWithNpcDlg::At(window)->talkState != hta::TalkWithNpcDlg::ClosedState)
        {
            return;
        }
        talkOpen = false;
        conversationWindow = 0;  // a new talk's first line names it again
        if (EventDispatcher::HasListeners(EngineProtocolEvent_NpcTalkEnd))
        {
            EngineProtocolNpcTalkEndEvent event{hta::TalkWithNpcDlg::At(window)->talkNpcId,
                                                (leaveTown & 0xFF) != 0 ? 1 : 0};  // a bool pushed as a byte
            EventDispatcher::Dispatch(EngineProtocolEvent_NpcTalkEnd, &event);
        }
    }

    std::int32_t __fastcall NpcTalk::LuaShowHook(std::uintptr_t arguments, std::uintptr_t unused)
    {
        ++scriptShows;
        const std::int32_t result = originalLuaShow(arguments, unused);
        --scriptShows;
        return result;
    }

    // Only a reply with a script is an event (the runner does nothing for an empty one).
    std::int32_t __stdcall NpcTalk::ReplyResultHook(std::uintptr_t conversation, std::uintptr_t script)
    {
        const auto original = reinterpret_cast<ReplyResultFunction>(originalReplyResult);
        conversationWindow = conversation;
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_DialogReply))
        {
            return original(conversation, script);
        }
        // the callers pass the reply's script result
        const hta::Reply& reply = *hta::Reply::At(script - offsetof(hta::Reply, result));
        const bool playerReply = reply.role == hta::Reply::PlayerRole;
        EngineProtocolDialogReplyEvent event{EngineProtocolWorkshopServiceStage_Before,
                                             GetNpcId(conversation),
                                             EngineString::GetText(reinterpret_cast<std::uintptr_t>(&reply.name)),
                                             EngineString::GetText(script),
                                             playerReply ? 1 : 0,
                                             0};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_DialogReply, &event) == EngineProtocolEventResult_Block)
        {
            hta::ConversationWnd::At(conversation)->conversationFlags = 0;  // as the runner starts
            return 1;  // as an empty script (no error shown)
        }
        const std::int32_t result = original(conversation, script);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        event.succeeded = result != 0 ? 1 : 0;
        EventDispatcher::Dispatch(EngineProtocolEvent_DialogReply, &event);
        return result;
    }

    std::int32_t __stdcall NpcTalk::PickHook(std::uintptr_t conversation, std::uintptr_t reply)
    {
        const auto original = reinterpret_cast<PickFunction>(originalPick);
        conversationWindow = conversation;
        if (reply == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_DialogPick))
        {
            return original(conversation, reply);
        }
        EngineProtocolDialogPickEvent event{EngineProtocolWorkshopServiceStage_Before, GetNpcId(conversation),
                                            EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::Reply::At(reply)->name))};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_DialogPick, &event) == EngineProtocolEventResult_Block)
        {
            return 0;  // as for a hidden conversation (the click's handler ignores it)
        }
        const std::int32_t result = original(conversation, reply);
        event.stage = EngineProtocolWorkshopServiceStage_After;
        EventDispatcher::Dispatch(EngineProtocolEvent_DialogPick, &event);
        return result;
    }

    // The event once the line is the npc text and its replies are listed (OnNpcLine sets the text
    // first, then runs the line's result, which may end the conversation, then lists the replies).
    std::int32_t __stdcall NpcTalk::NpcLineHook(std::uintptr_t conversation, std::uintptr_t line)
    {
        conversationWindow = conversation;
        const std::int32_t result = reinterpret_cast<NpcLineFunction>(originalNpcLine)(conversation, line);
        if (line == 0 || (result & 0xFF) == 0 || !EventDispatcher::HasListeners(EngineProtocolEvent_DialogMessageChanged))
        {
            return result;
        }
        const std::uintptr_t textWindow = GetDialogWindow(EngineProtocolDialogWindow_NpcText);
        if (textWindow == 0 ||
            (hta::ConversationWnd::At(conversation)->conversationFlags & hta::ConversationWnd::EndedFlags) != 0)
        {
            return result;
        }
        EngineProtocolDialogMessageChangedEvent event{GetNpcId(conversation), EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::Reply::At(line)->name)),
                                                      reinterpret_cast<void*>(textWindow)};
        EventDispatcher::Dispatch(EngineProtocolEvent_DialogMessageChanged, &event);
        return result;
    }

    bool NpcTalk::DispatchHover(std::uintptr_t line, bool entered)
    {
        if (!EventDispatcher::HasListeners(EngineProtocolEvent_DialogReplyHover))
        {
            return true;
        }
        const hta::ReplyLine& replyLine = *hta::ReplyLine::At(line);
        const hta::Reply* const reply = replyLine.reply;
        const std::uintptr_t conversation = GetConversation();
        EngineProtocolDialogReplyHoverEvent event{conversation != 0 ? GetNpcId(conversation) : -1,
                                                  reply != nullptr ? EngineString::GetText(reinterpret_cast<std::uintptr_t>(&reply->name)) : "",
                                                  replyLine.index,
                                                  entered ? 1 : 0};
        return EventDispatcher::Dispatch(EngineProtocolEvent_DialogReplyHover, &event) != EngineProtocolEventResult_Block;
    }

    void __fastcall NpcTalk::ReplyLineEnterHook(std::uintptr_t line, std::uintptr_t unused)
    {
        if (DispatchHover(line, true))
        {
            originalReplyLineEnter(line, unused);
        }
    }

    void __fastcall NpcTalk::ReplyLineLeaveHook(std::uintptr_t line, std::uintptr_t unused)
    {
        if (DispatchHover(line, false))
        {
            originalReplyLineLeave(line, unused);
        }
    }

    // Only a key that picks a line is an event: the list's own condition (flag 0, a key 1 .. 0, a
    // line at that index).
    std::int32_t __fastcall NpcTalk::RepliesKeyHook(std::uintptr_t list, std::uintptr_t unused, std::int32_t character,
                                                    std::int32_t scanCode, std::int32_t flag)
    {
        const std::int32_t code = scanCode & 0xFF;  // a byte (the handler compares al)
        if (flag != 0 || code < hta::RepliesList::FirstReplyKey || code > hta::RepliesList::LastReplyKey ||
            !EventDispatcher::HasListeners(EngineProtocolEvent_DialogReplyKey))
        {
            return originalRepliesKey(list, unused, character, scanCode, flag);
        }
        const std::int32_t index = code - hta::RepliesList::FirstReplyKey;
        const hta::RepliesList& lines = *hta::RepliesList::At(list);
        const auto begin = reinterpret_cast<std::uintptr_t>(lines.items);
        const auto end = reinterpret_cast<std::uintptr_t>(lines.itemsEnd);
        if (begin == 0 || end < begin || index >= static_cast<std::int32_t>((end - begin) / hta::RepliesList::ItemSize))
        {
            return originalRepliesKey(list, unused, character, scanCode, flag);
        }
        const hta::ReplyLine* const line = EngineMemory::Read<hta::ReplyLine*>(begin + index * hta::RepliesList::ItemSize);
        const hta::Reply* const reply = line != nullptr ? line->reply : nullptr;
        const std::uintptr_t conversation = GetConversation();
        EngineProtocolDialogReplyKeyEvent event{conversation != 0 ? GetNpcId(conversation) : -1,
                                                reply != nullptr ? EngineString::GetText(reinterpret_cast<std::uintptr_t>(&reply->name)) : "", index};
        if (EventDispatcher::Dispatch(EngineProtocolEvent_DialogReplyKey, &event) == EngineProtocolEventResult_Block)
        {
            return 1;  // handled, as the list does with a key it takes
        }
        return originalRepliesKey(list, unused, character, scanCode, flag);
    }

    std::int32_t NpcTalk::GetNpcId(std::uintptr_t conversation)
    {
        const hta::Npc* const npc = hta::ConversationWnd::At(conversation)->npc;
        return npc != nullptr ? npc->id : -1;
    }

    bool NpcTalk::InstallReplyFiles(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.dialogsLoadFile, &LoadRepliesFileHook, originalLoadRepliesFile,
                                    errorMessage);
    }

    // The towns' jobs' file: the replies it adds are those not in the map before it.
    std::int32_t __stdcall NpcTalk::LoadRepliesFileHook(std::uintptr_t manager, std::uintptr_t path)
    {
        const std::uintptr_t uiManager = UserInterface::GetManager();
        // (the paths as config.cfg and the game write them; Windows' file names ignore case)
        const char* const dynamicPath =
            uiManager != 0 ? EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::TruxxUiManager::At(uiManager)->dynamicDialogsPath)) : "";
        const char* const filePath = EngineString::GetText(path);
        if (*dynamicPath == '\0' || _stricmp(filePath, dynamicPath) != 0)
        {
            return originalLoadRepliesFile(manager, path);
        }
        const std::set<std::string, std::less<>> before = ReadReplyNames(manager);
        const std::int32_t loaded = originalLoadRepliesFile(manager, path);
        std::set<std::string, std::less<>> added;
        for (const std::string& name : ReadReplyNames(manager))
        {
            if (!before.contains(name))
            {
                added.insert(name);
            }
        }
        // a load into a map that still holds this file's replies adds none: the names stay
        if (!added.empty() || before.empty())
        {
            dynamicReplyNames = std::move(added);
        }
        Log::Write("npc talk: {} replies of the towns' jobs' dialogs ({})", dynamicReplyNames.size(), filePath);
        return loaded;
    }

    std::set<std::string, std::less<>> NpcTalk::ReadReplyNames(std::uintptr_t manager)
    {
        std::set<std::string, std::less<>> names;
        hta::ReplyNode* const head = manager != 0 ? hta::RepliesManager::At(manager)->replies : nullptr;
        hta::ForEachNode(head, MaximumReplies + 1, [&](const hta::ReplyNode& node) {
            names.emplace(EngineString::GetText(reinterpret_cast<std::uintptr_t>(&node.name)));
        });
        return names;
    }

    bool NpcTalk::IsDynamicReply(const char* replyName)
    {
        return replyName != nullptr && dynamicReplyNames.contains(std::string_view(replyName));
    }

    bool NpcTalk::GetReply(const char* replyName, EngineProtocolDialogReply& reply)
    {
        const std::uintptr_t found = replyName != nullptr ? FindReply(replyName) : 0;
        if (found == 0)
        {
            return false;
        }
        const hta::Reply& game = *hta::Reply::At(found);
        reply.text = EngineString::GetText(reinterpret_cast<std::uintptr_t>(&game.text));
        reply.picked = game.role == hta::Reply::PlayerRole ? 1 : 0;
        reply.result = EngineString::GetText(reinterpret_cast<std::uintptr_t>(&game.result));
        return true;
    }

    bool NpcTalk::RunReplyResult(int npcObjectId, const char* replyName, std::int32_t* effects)
    {
        if (effects != nullptr)
        {
            *effects = 0;
        }
        EngineProtocolDialogReply reply{};
        if (!GetReply(replyName, reply))
        {
            Log::Write("npc talk: no reply '{}' to run", replyName != nullptr ? replyName : "");
            return false;
        }
        if (reply.result == nullptr || *reply.result == '\0')
        {
            return true;
        }
        // the window's functions and tables switched off around the result, and back after it
        // (also after an error: the result runs in a protected call)
        const Protocol::NpcTalk& data = Protocol::Get().npcTalk;
        std::string names;
        for (const std::string& name : data.windowFunctions)
        {
            names += std::format("'{}', ", name);
        }
        std::string tables;
        for (const std::string& name : data.windowTables)
        {
            tables += std::format("'{}', ", name);
        }
        // with effects, the stand-ins note in the global table ep_dialog_effects what the result
        // asked of the window: ConversationWnd's job list and job take, the conversation's end
        const std::string recording =
            effects == nullptr
                ? std::string()
                : "ep_dialog_effects = {}\n"
                  "local ep_end = function() ep_dialog_effects.ended = 1 end\n"
                  "local ep_recorded = {\n"
                  "  EndConversation = ep_end, EndCoversation = ep_end, LeaveTown = ep_end,\n"
                  "  ConversationWnd = {ShowDynamicQuestsMenu = function() ep_dialog_effects.jobs = 1 end,\n"
                  "    GetCurrentDynamicQuest = function() return {Take = function() ep_dialog_effects.take = 1 end} end,\n"
                  "    EndConversation = ep_end},\n"
                  "  TalkWithNpcDlg = {Hide = ep_end}}\n";
        const std::string script = std::format(
            "local ep_functions = {{{}}}\n"
            "local ep_tables = {{{}}}\n"
            "local ep_saved = {{}}\n"
            "local ep_none = function() end\n"
            "local ep_recorded = {{}}\n"
            "{}"
            "for ep_index, ep_name in ipairs(ep_functions) do ep_saved[ep_name] = _G[ep_name]; "
            "_G[ep_name] = ep_recorded[ep_name] or ep_none end\n"
            "for ep_index, ep_name in ipairs(ep_tables) do ep_saved[ep_name] = _G[ep_name]; "
            "_G[ep_name] = setmetatable(ep_recorded[ep_name] or {{}}, {{__index = function() return ep_none end}}) end\n"
            "local ep_ok, ep_error = pcall(function()\n{}\nend)\n"
            "for ep_index, ep_name in ipairs(ep_functions) do _G[ep_name] = ep_saved[ep_name] end\n"
            "for ep_index, ep_name in ipairs(ep_tables) do _G[ep_name] = ep_saved[ep_name] end\n"
            "if not ep_ok then error(ep_error, 0) end\n",
            names, tables, recording, reply.result);
        const bool succeeded = RunNpcScript(npcObjectId, script.c_str());
        if (effects != nullptr)
        {
            *effects = ReadResultEffects();
        }
        return succeeded;
    }

    // The fields RunReplyResult's stand-ins set in the global table ep_dialog_effects, as bits; the
    // table is left for the next run to replace.
    std::int32_t NpcTalk::ReadResultEffects()
    {
        lua_State* const state = GameLua::GetGameState();
        if (state == nullptr || GameLua::GetTop == nullptr || GameLua::SetTop == nullptr ||
            GameLua::PushLengthString == nullptr || GameLua::GetTable == nullptr || GameLua::Type == nullptr ||
            GameLua::ToBoolean == nullptr)
        {
            return 0;
        }
        const int top = GameLua::GetTop(state);
        constexpr std::string_view TableName = "ep_dialog_effects";
        GameLua::PushLengthString(state, TableName.data(), TableName.size());
        GameLua::GetTable(state, GameLua::GlobalsIndex);
        std::int32_t effects = 0;
        if (GameLua::Type(state, -1) == static_cast<int>(GameLua::ValueType::Table))
        {
            constexpr std::pair<std::string_view, std::int32_t> Fields[] = {
                {"jobs", EngineProtocolDialogEffect_JobsShown},
                {"take", EngineProtocolDialogEffect_JobTaken},
                {"ended", EngineProtocolDialogEffect_Ended},
            };
            for (const auto& [field, bit] : Fields)
            {
                GameLua::PushLengthString(state, field.data(), field.size());
                GameLua::GetTable(state, -2);
                if (GameLua::ToBoolean(state, -1) != 0)
                {
                    effects |= bit;
                }
                GameLua::SetTop(state, -2);
            }
        }
        GameLua::SetTop(state, top);
        return effects;
    }

    std::uintptr_t NpcTalk::GetRepliesManager()
    {
        const std::uintptr_t manager = UserInterface::GetManager();
        return manager != 0 ? reinterpret_cast<std::uintptr_t>(hta::TruxxUiManager::At(manager)->repliesManager) : 0;
    }

    const char* NpcTalk::GetReplyName(std::uintptr_t reply)
    {
        return reply != 0 ? EngineString::GetText(reinterpret_cast<std::uintptr_t>(&hta::Reply::At(reply)->name)) : "";
    }

    // The map is ordered by name: down from its root as the engine's find of a name goes ([dialogs]
    // replies-map-head).
    std::uintptr_t NpcTalk::FindReply(const char* replyName)
    {
        const std::uintptr_t replies = GetRepliesManager();
        if (replies == 0)
        {
            return 0;
        }
        const hta::ReplyNode* const node = hta::FindNode(
            hta::RepliesManager::At(replies)->replies, [replyName](const hta::ReplyNode& candidate) {
                return -CompareNames(EngineString::GetText(reinterpret_cast<std::uintptr_t>(&candidate.name)), replyName);
            });
        return node != nullptr ? reinterpret_cast<std::uintptr_t>(node->reply) : 0;
    }

    NpcTalk::SetupFunction NpcTalk::GetSetup()
    {
        if (originalSetup != 0)
        {
            return reinterpret_cast<SetupFunction>(originalSetup);
        }
        static const auto caller =
            reinterpret_cast<SetupFunction>(CodePatcher::MakeCaller(Protocol::Get().hooks.npcTalkSetup.address, SetupConvention));
        return caller;
    }
}
