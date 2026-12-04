// EngineNpc.h
//
// A character to talk to (the level's dynamicscene.xml "Npc": a town's barman, a location's
// stranger): the dialogs start with its helloReplyNames, and its spoken count says how often it
// was talked to (the dialogs' scripts set it with SetSpokenCount and ask it in their conditions;
// NpcSpokenCountChangedEvent when a script set it). A talk with it starts in the game's talk
// window (NpcTalkStartEvent, NpcTalkEndEvent; TalkWith); its conversation runs the replies'
// results with GetCurNpc() this npc (DialogReplyEvent; RunDialogScript) and takes the player's
// clicks on its replies (DialogPickEvent; PickDialogReply). The conversation's windows - the npc's
// text (DialogMessageChangedEvent), the replies' list and its lines (DialogReplyHoverEvent,
// DialogReplyKeyEvent; HighlightDialogReply) - are engine windows (GetDialogWindow). Used through a pointer, see
// EngineObject.

#pragma once

#include "truxx/Server/Objects/Npc.h"
#include "EngineProtocol.h"
#include "objects/EngineObject.h"
#include "objects/EngineWindow.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class EngineNpc : public EngineObject
{
public:
    static constexpr const EngineClassName* ClassName = &EngineClasses::Npc;

    // The npc with this id; null when there is none or it is not an npc.
    static EngineNpc* Find(int objectId) { return FindAs<EngineNpc>(objectId); }

    int GetSpokenCount() const { return hta::Npc::At(GetAddress())->spokenCount; }
    // As Lua npc:SetSpokenCount does (the field alone), without NpcSpokenCountChangedEvent.
    void SetSpokenCount(int spokenCount)
    {
        hta::Npc::At(GetAddress())->spokenCount = static_cast<std::int32_t>(spokenCount);
    }

    // Starts the talk with it as a click on its button does, without NpcTalkStartEvent (e.g. a
    // start a listener blocked, allowed later). False (logged by EngineProtocol) when the game's
    // talk window is not known yet or not shown.
    bool TalkWith() const { return EngineProtocol::GetApi().TalkWithNpc(GetId()) != 0; }
    // Opens the talk with it as the scripts' StartConversation does, wherever it is (its
    // NpcTalkStartEvent of origin Script). False (logged by EngineProtocol) when it did not start.
    bool ShowTalk() const { return EngineProtocol::GetApi().ShowNpcTalk(GetId()) != 0; }
    // The button of the npc of that object id in a town bar's people list greyed, a click on it
    // starts no talk, with note after its caption (false), or as the bar makes it (true); kept while
    // the bar makes its buttons again, until enabled. Object ids are a level's: an id greyed stays
    // greyed in the next level (another npc may get it) until enabled.
    // The pane a talk button is drawn with once greyed (and after: its other states are to be the
    // same as the game's). None set: the game's own.
    static void SetDisabledTalkButtonPane(const char* paneName)
    {
        EngineProtocol::GetApi().SetNpcTalkButtonDisabledPane(paneName);
    }
    static bool SetTalkButtonEnabled(int npcObjectId, bool enabled, const std::string& note = {})
    {
        return EngineProtocol::GetApi().SetNpcTalkButtonEnabled(npcObjectId, enabled ? 1 : 0, note.c_str()) != 0;
    }
    // The talk window (of the last talk's start or end) is shown.
    static bool IsTalkWindowShown() { return EngineProtocol::GetApi().IsNpcTalkWindowShown() != 0; }
    // The talk window itself (null: none known yet).
    static EngineWindow* GetTalkWindow()
    {
        return EngineWindow::At(reinterpret_cast<std::uintptr_t>(EngineProtocol::GetApi().GetNpcTalkWindow()));
    }

    // Runs the Lua script as a conversation with it runs a reply's result (GetCurNpc() is this
    // npc), without DialogReplyEvent. False when the script failed (the game logs the error).
    bool RunDialogScript(const char* script) const { return EngineProtocol::GetApi().RunNpcScript(GetId(), script) != 0; }
    // Runs the result of the reply of this name as a conversation with it runs it, where no talk
    // window is open (another game's talk): the talk window's own calls (ending the conversation,
    // leaving the town, the fading messages, the music) do nothing meanwhile. True: it ran without
    // an error, or the reply has no result; false: no such reply, or an error (in the game's log).
    bool RunDialogReplyResult(const char* replyName) const
    {
        return EngineProtocol::GetApi().RunDialogReplyResult(GetId(), replyName) != 0;
    }
    // The same, and what the result asked of the talk window meanwhile: EngineProtocolDialogEffect bits.
    bool RunDialogReplyResult(const char* replyName, std::int32_t& effects) const
    {
        return EngineProtocol::GetApi().RunDialogReplyResultEffects(GetId(), replyName, &effects) != 0;
    }

    // The conversation's choices as this game's engine makes them for a talk with this npc shown in
    // another game, with the vehicle and money of player as the player's for the call (-1: the
    // player's own): its first line, its answer to the player's reply pick, the player's replies
    // offered after its line, the line of a town job (a DynamicQuest object) in its job list. Empty:
    // none.
    struct DialogPlayer
    {
        int vehicleObjectId = -1;
        int money = -1;
    };
    static constexpr int DialogNamesSize = 4096;  // the reply names' buffer
    std::string GetDialogHello(const DialogPlayer& player) const
    {
        const EngineProtocolDialogPlayer engine{player.vehicleObjectId, player.money};
        char names[DialogNamesSize] = {};
        return EngineProtocol::GetApi().GetDialogHello(GetId(), &engine, names, DialogNamesSize) > 0 ? names : std::string();
    }
    std::string GetDialogAnswer(const char* pickName, const DialogPlayer& player) const
    {
        const EngineProtocolDialogPlayer engine{player.vehicleObjectId, player.money};
        char names[DialogNamesSize] = {};
        return EngineProtocol::GetApi().GetDialogAnswer(GetId(), pickName, &engine, names, DialogNamesSize) > 0 ? names
                                                                                                                : std::string();
    }
    std::vector<std::string> GetDialogReplies(const char* lineName, const DialogPlayer& player) const
    {
        const EngineProtocolDialogPlayer engine{player.vehicleObjectId, player.money};
        char joined[DialogNamesSize] = {};
        std::vector<std::string> names;
        if (EngineProtocol::GetApi().GetDialogReplies(GetId(), lineName, &engine, joined, DialogNamesSize) <= 0)
        {
            return names;
        }
        for (std::string_view rest = joined; !rest.empty();)
        {
            const std::size_t end = rest.find('\n');
            if (const std::string_view name = rest.substr(0, end); !name.empty())
            {
                names.emplace_back(name);
            }
            rest = end == std::string_view::npos ? std::string_view() : rest.substr(end + 1);
        }
        return names;
    }
    std::string GetDialogJobLine(int questObjectId, const DialogPlayer& player) const
    {
        const EngineProtocolDialogPlayer engine{player.vehicleObjectId, player.money};
        char names[DialogNamesSize] = {};
        return EngineProtocol::GetApi().GetDialogJobLine(GetId(), questObjectId, &engine, names, DialogNamesSize) > 0
                   ? names
                   : std::string();
    }

    // The conversation with the npc of npcObjectId takes these choices instead of its own: its first
    // line and its answers npcLine, the player's replies these (in order), a town job's line its
    // entry of jobLines (no line for another job); no condition runs for that npc meanwhile. Set for
    // each step of the talk; ClearDialogSelection when it ends. False: not available (logged by
    // EngineProtocol).
    struct DialogJobLine
    {
        int questObjectId = -1;
        std::string replyName;
    };
    static bool SetDialogSelection(int npcObjectId, const std::string& npcLine, const std::vector<std::string>& replies,
                                   const std::vector<DialogJobLine>& jobLines)
    {
        std::string names;
        for (const std::string& reply : replies)
        {
            names += (names.empty() ? "" : "\n") + reply;
        }
        std::vector<EngineProtocolDialogJobLine> lines;
        for (const DialogJobLine& line : jobLines)
        {
            EngineProtocolDialogJobLine entry{line.questObjectId, {}};
            line.replyName.copy(entry.replyName, sizeof(entry.replyName) - 1);
            lines.push_back(entry);
        }
        return EngineProtocol::GetApi().SetDialogSelection(npcObjectId, npcLine.c_str(), names.c_str(), lines.data(),
                                                           static_cast<std::int32_t>(lines.size())) != 0;
    }
    static void ClearDialogSelection() { EngineProtocol::GetApi().SetDialogSelection(-1, "", "", nullptr, 0); }

    // The dialog reply of this name as the game loaded it; nothing when there is none.
    struct DialogReply
    {
        std::string text;  // windows-1251
        bool picked = false;  // a reply the player picks (else the npc's line)
        std::string result;   // its result script; empty: none
        bool dynamic = false;  // of the towns' jobs' dialogs file (DynamicDialogsGlobal.xml)
    };
    static std::optional<DialogReply> GetDialogReply(const char* replyName)
    {
        EngineProtocolDialogReply reply{};
        if (EngineProtocol::GetApi().GetDialogReply(replyName, &reply) == 0)
        {
            return std::nullopt;
        }
        return DialogReply{reply.text != nullptr ? reply.text : "", reply.picked != 0,
                           reply.result != nullptr ? reply.result : "",
                           EngineProtocol::GetApi().IsDynamicDialogReply(replyName) != 0};
    }

    // Picks the player's reply of this name in the open conversation (with whichever npc) as a
    // click on it does: its result runs, the npc answers; without DialogPickEvent. False (logged
    // by EngineProtocol) when no conversation is open, there is no such reply or it is the npc's.
    static bool PickDialogReply(const char* replyName) { return EngineProtocol::GetApi().PickDialogReply(replyName) != 0; }
    // ... a town job line, about questObjectId (a job of the npc's town; see EngineDynamicQuests)
    static bool PickDialogJobReply(const char* replyName, int questObjectId)
    {
        return EngineProtocol::GetApi().PickDialogJobReply(replyName, questObjectId) != 0;
    }

    // A part of the open conversation (with whichever npc): null when none is open.
    static EngineWindow* GetDialogWindow(EngineProtocolDialogWindow part)
    {
        return static_cast<EngineWindow*>(EngineProtocol::GetApi().GetDialogWindow(part));
    }
    // The open conversation's reply line of replyName (else the one at index, from 0) in the
    // game's hover colour, or its own again, as the mouse over it colours it; without
    // DialogReplyHoverEvent. False when no conversation is open or there is no such line.
    static bool HighlightDialogReply(const char* replyName, int index, bool highlighted)
    {
        return EngineProtocol::GetApi().HighlightDialogReply(replyName, index, highlighted ? 1 : 0) != 0;
    }
    // The text colour (ARGB) of a reply line under the mouse (hovered), or of the lines otherwise.
    static std::uint32_t GetDialogReplyColor(bool hovered)
    {
        return EngineProtocol::GetApi().GetDialogReplyColor(hovered ? 1 : 0);
    }
};
