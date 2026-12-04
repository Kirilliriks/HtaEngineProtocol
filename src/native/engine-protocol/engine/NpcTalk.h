// NpcTalk.h
//
// The talks with npcs (TalkWithNpcDlg, "truxx\game\uiWindows\TownWindows\TalkWithNpcDlg.cpp"): the
// window of a town's bar or a location's npcs, which turns into the conversation with the npc
// clicked. Every talk starts in its SetupForNpc - a click on an npc's button, the conversation
// going on with another npc, Lua TalkWithNpcDlg:Show(npcId) (dialoghelpers.lua StartConversation:
// the level's scripts, cutscenes) - and ends in its Close (the conversation's end, Lua
// TalkWithNpcDlg:Hide). In the conversation (ConversationWnd) a reply's result script runs as its
// line shows (the npc's, role "NPC") or it is picked (the player's, role "PLAYER": a click on a line
// of the replies' list), with GetCurNpc() the npc.
//
// Patched for the events: SetupForNpc raises NpcTalkStartEvent before (a listener may block it)
// and after, Close NpcTalkEndEvent after it ended a talk that had started; the Lua Show binding
// only marks its talks (origin Script); the conversation's runner of a reply's result raises
// DialogReplyEvent before (a listener may block it) and after, for every line and pick; the pick
// raises DialogPickEvent before (a listener may block the click) and after; the npc's line raises
// DialogMessageChangedEvent once it is shown and its replies listed; a reply line's mouse enter and
// leave raise DialogReplyHoverEvent before the line shows it (a listener may block it); a number
// key of the replies' list raises DialogReplyKeyEvent before it picks a line (a listener may block
// it). TalkWithNpc starts a talk as a click does, RunNpcScript runs a script as a reply's result
// runs, PickReply picks a reply as a click does, HighlightReply colours a reply line as the mouse
// over it does, all without their events. SetupForNpc, Close, the result's runner, the pick and the npc's line take
// their arguments in registers: they are patched with a CodePatcher::RegisterConvention, so the
// replacements below are __stdcall.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>

namespace Engine
{
    class NpcTalk
    {
    public:
        NpcTalk() = delete;

        static bool Install(std::string& errorMessage);         // NpcTalkStartEvent, NpcTalkEndEvent
        static bool InstallReplies(std::string& errorMessage);  // DialogReplyEvent
        static bool InstallPicks(std::string& errorMessage);    // DialogPickEvent
        static bool InstallMessages(std::string& errorMessage); // DialogMessageChangedEvent
        static bool InstallHover(std::string& errorMessage);    // DialogReplyHoverEvent
        static bool InstallKeys(std::string& errorMessage);     // DialogReplyKeyEvent
        // At EngineProtocol's start, before the interface loads its dialogs: the names of the
        // replies of the towns' jobs' dialogs file ([hooks] dialogs-load-file) are kept.
        static bool InstallReplyFiles(std::string& errorMessage);

        // Starts the talk with the npc of this object id as a click on its button does, in the
        // level's talk window (the game has one), without the event. False (logged) when there is
        // no talk window, it is not shown or there is no such npc.
        static bool TalkWithNpc(int npcObjectId);
        // Opens the talk with the npc of this object id as the scripts' StartConversation does (Lua
        // TalkWithNpcDlg:Show: talk-with-npc-show on the level's talk window), anywhere, its start
        // event a script's. False (logged) when there is no talk window or the talk did not start.
        static bool ShowTalk(int npcObjectId);
        // The level's talk window is shown (false: hidden, or none).
        static bool IsWindowShown();
        // The level's talk window, taken from the UI manager each time: the interface made again at
        // a level's start deletes the one before. 0: none.
        static std::uintptr_t GetWindow();

        // Runs script as a conversation runs a reply's result, with GetCurNpc() the npc of this
        // object id (-1: none), without the event. False when it failed (the game logs the
        // error) or there is no such npc (logged).
        static bool RunNpcScript(int npcObjectId, const char* script);
        // The reply of this name as the game loaded it (the RepliesManager's: its text, whether
        // the player picks it, its result script); false when there is no such reply. The texts
        // point into the game's strings.
        static bool GetReply(const char* replyName, EngineProtocolDialogReply& reply);
        // The reply of this name is one of the towns' jobs' dialogs file ([ui]
        // manager-dynamic-dialogs-path), as the game loaded it.
        static bool IsDynamicReply(const char* replyName);
        // Runs that reply's result as a conversation with the npc of this object id runs it, where
        // no talk window is open (another game's talk): the window's own Lua functions and tables
        // ([dialogs] reply-result-window-*) do nothing meanwhile. True when it ran without an
        // error or has no result; false: no such reply or npc, or an error (the game logs it).
        // effects (not null): what the result asked of the talk window meanwhile, the
        // EngineProtocolDialogEffect bits (the job list shown, the job taken, the talk ended).
        static bool RunReplyResult(int npcObjectId, const char* replyName, std::int32_t* effects = nullptr);
        // The Reply of this name in the RepliesManager (0: none), the RepliesManager itself (0: none
        // yet) and a Reply's name (never null).
        static std::uintptr_t FindReply(const char* replyName);
        static std::uintptr_t GetRepliesManager();
        static const char* GetReplyName(std::uintptr_t reply);

        // Picks the player's reply of this name in the open conversation (the last one a line or
        // a pick ran in) as a click on it does, without DialogPickEvent. False (logged) when no
        // conversation is open, there is no such reply or it is the npc's.
        static bool PickReply(const char* replyName);

        // The same as a click on a town job's line of the replies' list: the talk's current job
        // (GetCurrentDynamicQuest, the npc's next line tells its reward and target) becomes the
        // job of this object id first, unless the npc offers no town jobs. False (logged) as
        // PickReply, or when questObjectId is no job (nothing picked then).
        static bool PickJobReply(const char* replyName, int questObjectId);

        // A part of the open conversation (EngineProtocolDialogWindow): its window; 0 when none is
        // open (no line was said since the last talk's end, or it is hidden) or part is unknown.
        static std::uintptr_t GetDialogWindow(int part);

        // The open conversation's reply line of replyName (else, none or no such line, the one at
        // index) in the hover colour or its own, as the mouse entering or leaving it colours it.
        // False when no conversation is open or there is no such line.
        static bool HighlightReply(const char* replyName, int index, bool highlighted);

        // The text colour of a hovered reply line, or of the lines otherwise (ARGB).
        static std::uint32_t GetReplyColor(bool hovered);

        // The npc's button in a town bar's people list greyed, no click on it starts a talk
        // (enabled false), with note after its caption (empty: none), or as the bar made it again;
        // kept for the buttons the bar makes later (its list filled again) until enabled. False when
        // not in this game build (logged).
        static bool SetTalkButtonEnabled(int npcObjectId, bool enabled, std::string_view note);
        static void SetDisabledTalkButtonPane(const char* paneName) { disabledTalkButtonPane = paneName != nullptr ? paneName : ""; }

    private:
        // bool SetupForNpc(TalkWithNpcDlg* in eax, int npcId in edi): as __stdcall(window, npcId)
        using SetupFunction = std::int32_t(__stdcall*)(std::uintptr_t window, std::int32_t npcId);
        // void Close(TalkWithNpcDlg* in eax, bool leaveTown), ret 0x4: as __stdcall(window, leaveTown)
        using CloseFunction = void(__stdcall*)(std::uintptr_t window, std::uint32_t leaveTown);
        // int run-reply-result(ConversationWnd* in edi, const CStr* script in esi): as
        // __stdcall(conversation, script); 1 ran (or empty), 0 a script error
        using ReplyResultFunction = std::int32_t(__stdcall*)(std::uintptr_t conversation, std::uintptr_t script);
        // int OnPlayerPick(ConversationWnd* in eax, Reply* in ebx): as __stdcall(conversation, reply)
        using PickFunction = std::int32_t(__stdcall*)(std::uintptr_t conversation, std::uintptr_t reply);
        // int OnNpcLine(ConversationWnd* in eax, Reply* line), ret 0x4: as __stdcall(conversation, line)
        using NpcLineFunction = std::int32_t(__stdcall*)(std::uintptr_t conversation, std::uintptr_t line);
        // void __thiscall MouseEnter() / MouseLeave() of a reply line
        using ReplyLineMouseFunction = void(__fastcall*)(std::uintptr_t line, std::uintptr_t unused);
        // int __thiscall KeyDown(int character, int scanCode, int flag), ret 0xC - the replies' list's
        using RepliesKeyFunction = std::int32_t(__fastcall*)(std::uintptr_t list, std::uintptr_t unused,
                                                             std::int32_t character, std::int32_t scanCode,
                                                             std::int32_t flag);
        // int __thiscall n_Show(sArgStack& arguments) - the Lua binding
        using BindingFunction = std::int32_t(__fastcall*)(std::uintptr_t arguments, std::uintptr_t unused);

        static std::int32_t __stdcall SetupHook(std::uintptr_t window, std::int32_t npcId);
        static void __stdcall CloseHook(std::uintptr_t window, std::uint32_t leaveTown);
        static std::int32_t __fastcall LuaShowHook(std::uintptr_t arguments, std::uintptr_t unused);
        static std::int32_t __stdcall ReplyResultHook(std::uintptr_t conversation, std::uintptr_t script);
        static std::int32_t __stdcall PickHook(std::uintptr_t conversation, std::uintptr_t reply);
        static std::int32_t __stdcall NpcLineHook(std::uintptr_t conversation, std::uintptr_t line);
        static void __fastcall ReplyLineEnterHook(std::uintptr_t line, std::uintptr_t unused);
        static void __fastcall ReplyLineLeaveHook(std::uintptr_t line, std::uintptr_t unused);
        static std::int32_t __fastcall RepliesKeyHook(std::uintptr_t list, std::uintptr_t unused, std::int32_t character,
                                                      std::int32_t scanCode, std::int32_t flag);
        // DialogReplyHoverEvent for the line; false: a listener blocked it
        static bool DispatchHover(std::uintptr_t line, bool entered);
        static std::int32_t __stdcall LoadRepliesFileHook(std::uintptr_t manager, std::uintptr_t path);
        // int __stdcall NpcList::Fill(NpcList* list), ret 0x4 - the bar's npc buttons made again
        using NpcListFillFunction = std::int32_t(__stdcall*)(std::uintptr_t list);
        static std::int32_t __stdcall NpcListFillHook(std::uintptr_t list);
        // [hooks] npc-list-fill (once): the list of the bar shown is known from its fill on
        static bool InstallListFill(std::string& errorMessage);
        // Each npc button of the list: its npc's object id and its talk button.
        template <typename Visit>
        static void ForEachTalkButton(std::uintptr_t list, Visit visit);
        // list is the npc list of one of the bar windows the UI manager keeps (the bar's, the market's)
        static bool IsBarList(std::uintptr_t list);
        static void EnableTalkButton(std::uintptr_t button, bool enabled, std::string_view note);
        // the names of the replies in that replies manager's map
        static std::set<std::string, std::less<>> ReadReplyNames(std::uintptr_t manager);
        // RunReplyResult's record of the window's calls (EngineProtocolDialogEffect bits).
        static std::int32_t ReadResultEffects();
        // The conversation of the last line or pick while the level's talk window holds it ([dialogs]
        // talk-conversation); 0 otherwise (none since the last talk's end, or the interface was made
        // again since, which deleted it).
        static std::uintptr_t GetConversation();
        // ... and while it is shown with its npc; 0 otherwise.
        static std::uintptr_t GetOpenConversation();

        // The npc's object id of a conversation (-1: none).
        static std::int32_t GetNpcId(std::uintptr_t conversation);
        // The engine's SetupForNpc without the event (its moved original once patched).
        static SetupFunction GetSetup();

        static inline std::uintptr_t originalSetup = 0;  // a SetupFunction
        static inline std::uintptr_t originalClose = 0;  // a CloseFunction
        static inline BindingFunction originalLuaShow = nullptr;
        static inline std::uintptr_t originalReplyResult = 0;  // a ReplyResultFunction
        static inline std::uintptr_t originalPick = 0;         // a PickFunction
        static inline std::uintptr_t originalNpcLine = 0;      // a NpcLineFunction
        static inline ReplyLineMouseFunction originalReplyLineEnter = nullptr;
        static inline ReplyLineMouseFunction originalReplyLineLeave = nullptr;
        static inline RepliesKeyFunction originalRepliesKey = nullptr;
        // int __stdcall LoadRepliesFile(RepliesManager*, const string* path), ret 0x8
        using LoadRepliesFileFunction = std::int32_t(__stdcall*)(std::uintptr_t manager, std::uintptr_t path);
        static inline LoadRepliesFileFunction originalLoadRepliesFile = nullptr;
        static inline std::set<std::string, std::less<>> dynamicReplyNames;  // the towns' jobs' file's
        static inline NpcListFillFunction originalNpcListFill = nullptr;
        // SetTalkButtonEnabled's npcs: their notes (game thread)
        static inline std::map<int, std::string> disabledTalkNpcs;
        static inline std::string disabledTalkButtonPane;
        static inline std::uintptr_t npcList = 0;         // the bar's list filled last
        // game thread
        static inline bool talkOpen = false;          // a talk started and has not ended
        static inline int scriptShows = 0;            // Lua TalkWithNpcDlg:Show runs (its talks are the scripts')
        static inline std::uintptr_t conversationWindow = 0;  // the ConversationWnd of the last line or pick
    };
}
