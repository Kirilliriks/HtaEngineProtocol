// DialogChoices.h
//
// The conversation's choices ([dialogs] hello-reply, npc-answer, player-replies, job-line-reply):
// the line an npc says first, its answer to a player's reply, the replies the player is offered after
// an npc line and the line a town job gets in the job list. The engine picks each by the replies'
// conditions (Lua, with the npc as GetCurNpc(); some ask about the player: its money, its vehicle's
// trunk).
// One game decides them for a talk shown in another (the co-op's server for its players): the Get
// functions run the engine's own pickers here, without a conversation window, with the given
// vehicle and money as the player's for the call (PlayerVehicle::Lend; the Player's money written
// and given back), so the conditions about the player ask about that player.
// The game whose window shows such a talk takes those choices instead of its own (SetSelection):
// while a selection is set for an npc, the pickers patched here return its lines for that npc (its
// first line and its answer: the selection's npc line; the player's replies: its replies, in order;
// a job's line: the selection's line of that job, none for another job, so the job list shows only
// those) and run no condition; the window builds its lines from them as from its own. The
// patches are made with the first selection; until then and without a selection the pickers are
// the engine's.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{
    class DialogChoices
    {
    public:
        DialogChoices() = delete;

        struct Player
        {
            int vehicleId = -1;  // -1: the player's own
            int money = -1;      // -1: the player's own
        };
        struct JobLine
        {
            int questObjectId = -1;
            std::string replyName;
        };

        // Empty (none): no such npc or reply, or the engine picked none. Game thread.
        static std::string GetHello(int npcObjectId, const Player& player);
        static std::string GetAnswer(int npcObjectId, const char* pickName, const Player& player);
        static std::vector<std::string> GetReplies(int npcObjectId, const char* lineName, const Player& player);
        // The job's line (none when the npc offers no town jobs, npc-no-town-jobs).
        static std::string GetJobLine(int npcObjectId, int questObjectId, const Player& player);

        // npcObjectId -1: no selection. False: the pickers cannot be patched (logged). Game thread.
        static bool SetSelection(int npcObjectId, std::string npcLine, std::vector<std::string> replies,
                                 std::vector<JobLine> jobLines);

    private:
        static bool Install(std::string& errorMessage);
        // The pickers' C++ side, as their RegisterConventions take them (__stdcall, registers first)
        static std::uintptr_t __stdcall HelloReply(std::uintptr_t npc, std::uintptr_t manager);
        static std::uintptr_t __stdcall NpcAnswer(std::uintptr_t pick, std::uintptr_t manager, std::uintptr_t npc);
        static std::uintptr_t __stdcall PlayerReplies(std::uintptr_t line, std::uintptr_t npc, std::uintptr_t out,
                                                      std::uintptr_t manager);
        static std::uintptr_t __stdcall JobLineReply(std::uintptr_t job, std::uintptr_t manager, std::uintptr_t npc);
        // The selection is for this npc (and no Get function runs the engine's pickers now).
        static bool IsSelected(std::uintptr_t npc);
        // The engine's pickers (their moved originals once patched)
        static std::uintptr_t CallHello(std::uintptr_t npc, std::uintptr_t manager);
        static std::uintptr_t CallAnswer(std::uintptr_t pick, std::uintptr_t manager, std::uintptr_t npc);
        static std::uintptr_t CallReplies(std::uintptr_t line, std::uintptr_t npc, std::uintptr_t out, std::uintptr_t manager);
        static std::uintptr_t CallJobLine(std::uintptr_t job, std::uintptr_t manager, std::uintptr_t npc);
        static void PushBack(std::uintptr_t vector, std::uintptr_t reply);

        static inline std::uintptr_t originalHello = 0;
        static inline std::uintptr_t originalAnswer = 0;
        static inline std::uintptr_t originalReplies = 0;
        static inline std::uintptr_t originalJobLine = 0;
        // game thread
        static inline int selectedNpcId = -1;
        static inline std::string selectedLine;
        static inline std::vector<std::string> selectedReplies;
        static inline std::vector<JobLine> selectedJobLines;
        static inline int evaluating = 0;  // a Get function runs the engine's pickers
    };
}
