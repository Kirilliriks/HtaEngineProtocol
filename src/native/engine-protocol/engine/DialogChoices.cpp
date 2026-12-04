// DialogChoices.cpp

#include "engine/DialogChoices.h"

#include "stdvector.h"
#include "truxx/Server/Objects/Npc.h"

#include "protocol/Protocol.h"
#include "engine/GameMemory.h"
#include "truxx/Server/Objects/Player.h"
#include "engine/NpcTalk.h"
#include "engine/ObjContainerHooks.h"
#include "engine/PlayerVehicle.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"

namespace Engine
{
    namespace
    {
        using Register = CodePatcher::Register;
        // Reply* hello-reply(Npc* in eax, RepliesManager* in edi)
        const CodePatcher::RegisterConvention HelloConvention{{Register::Eax, Register::Edi}, 0};
        // Reply* npc-answer(Reply* in eax, RepliesManager* in edx, Npc* in ecx)
        const CodePatcher::RegisterConvention AnswerConvention{{Register::Eax, Register::Edx, Register::Ecx}, 0};
        // vector* player-replies(Reply* in eax, Npc* in edx, vector* out in esi, RepliesManager*), ret 0x4
        const CodePatcher::RegisterConvention RepliesConvention{{Register::Eax, Register::Edx, Register::Esi}, 1};
        // Reply* job-line-reply(DynamicQuest* in eax, RepliesManager*, Npc*), ret 0x8
        const CodePatcher::RegisterConvention JobLineConvention{{Register::Eax}, 2};
        // void replies-push-back(vector* in eax, Reply* const* in edi)
        const CodePatcher::RegisterConvention PushBackConvention{{Register::Eax, Register::Edi}, 0};

        using TwoArguments = std::uintptr_t(__stdcall*)(std::uintptr_t, std::uintptr_t);
        using ThreeArguments = std::uintptr_t(__stdcall*)(std::uintptr_t, std::uintptr_t, std::uintptr_t);
        using FourArguments = std::uintptr_t(__stdcall*)(std::uintptr_t, std::uintptr_t, std::uintptr_t, std::uintptr_t);


        // The npc of this id (0: none).
        std::uintptr_t FindNpc(int npcObjectId)
        {
            const std::uintptr_t npc = npcObjectId >= 0 ? ObjContainerHooks::FindObject(npcObjectId) : 0;
            return npc != 0 && EngineObject::At(npc)->IsKindOf(EngineClasses::Npc) ? npc : 0;
        }

        // For the length of a Get function: the player's vehicle and money as given, the engine's
        // pickers unselected (DialogChoices::evaluating).
        class PlayerForChoice
        {
        public:
            // the vehicle lent only when it exists (Lend's precondition)
            PlayerForChoice(const DialogChoices::Player& player, int& evaluating)
                : evaluating(evaluating),
                  vehicle(player.vehicleId >= 0 &&
                                  ObjContainerHooks::IsVehicle(ObjContainerHooks::FindObject(player.vehicleId))
                              ? player.vehicleId
                              : -1)
            {
                ++evaluating;
                playerObject = reinterpret_cast<std::uintptr_t>(hta::Player::Instance());
                if (player.money >= 0 && playerObject != 0)
                {
                    previousMoney = hta::Player::At(playerObject)->money;
                    hta::Player::At(playerObject)->money = player.money;
                    moneyLent = true;
                }
            }
            ~PlayerForChoice()
            {
                if (moneyLent)
                {
                    hta::Player::At(playerObject)->money = previousMoney;
                }
                --evaluating;
            }
            PlayerForChoice(const PlayerForChoice&) = delete;
            PlayerForChoice& operator=(const PlayerForChoice&) = delete;

        private:
            int& evaluating;
            const PlayerVehicle::Loan vehicle;
            std::uintptr_t playerObject = 0;
            std::int32_t previousMoney = 0;
            bool moneyLent = false;
        };

        // The caller of an engine function with register arguments: its moved original once
        // patched, else the function itself.
        template <typename Function>
        Function GetCaller(std::uintptr_t original, std::uintptr_t address, const CodePatcher::RegisterConvention& convention,
                           std::uintptr_t& cache)
        {
            if (original != 0)
            {
                return reinterpret_cast<Function>(original);
            }
            if (cache == 0 && address != 0)
            {
                cache = CodePatcher::MakeCaller(address, convention);
            }
            return reinterpret_cast<Function>(cache);
        }
    }

    bool DialogChoices::Install(std::string& errorMessage)
    {
        const Protocol::Hooks& hooks = Protocol::Get().hooks;
        return CodePatcher::Install(hooks.dialogHelloReply, HelloConvention, reinterpret_cast<const void*>(&HelloReply),
                                    originalHello, errorMessage) &&
               CodePatcher::InstallCall(hooks.dialogNpcAnswerCall, AnswerConvention,
                                        reinterpret_cast<const void*>(&NpcAnswer), originalAnswer, errorMessage) &&
               CodePatcher::Install(hooks.dialogPlayerReplies, RepliesConvention,
                                    reinterpret_cast<const void*>(&PlayerReplies), originalReplies, errorMessage) &&
               CodePatcher::Install(hooks.dialogJobLineReply, JobLineConvention,
                                    reinterpret_cast<const void*>(&JobLineReply), originalJobLine, errorMessage);
    }

    std::uintptr_t DialogChoices::CallHello(std::uintptr_t npc, std::uintptr_t manager)
    {
        static std::uintptr_t cache = 0;
        const auto call = GetCaller<TwoArguments>(originalHello, Protocol::Get().hooks.dialogHelloReply.address,
                                                  HelloConvention, cache);
        return call != nullptr ? call(npc, manager) : 0;
    }

    std::uintptr_t DialogChoices::CallAnswer(std::uintptr_t pick, std::uintptr_t manager, std::uintptr_t npc)
    {
        static std::uintptr_t cache = 0;
        const auto call = GetCaller<ThreeArguments>(originalAnswer, Protocol::Get().npcTalk.npcAnswer, AnswerConvention, cache);
        return call != nullptr ? call(pick, manager, npc) : 0;
    }

    std::uintptr_t DialogChoices::CallReplies(std::uintptr_t line, std::uintptr_t npc, std::uintptr_t out,
                                              std::uintptr_t manager)
    {
        static std::uintptr_t cache = 0;
        const auto call = GetCaller<FourArguments>(originalReplies, Protocol::Get().hooks.dialogPlayerReplies.address,
                                                   RepliesConvention, cache);
        return call != nullptr ? call(line, npc, out, manager) : 0;
    }

    std::uintptr_t DialogChoices::CallJobLine(std::uintptr_t job, std::uintptr_t manager, std::uintptr_t npc)
    {
        static std::uintptr_t cache = 0;
        const auto call = GetCaller<ThreeArguments>(originalJobLine, Protocol::Get().hooks.dialogJobLineReply.address,
                                                    JobLineConvention, cache);
        return call != nullptr ? call(job, manager, npc) : 0;
    }

    void DialogChoices::PushBack(std::uintptr_t vector, std::uintptr_t reply)
    {
        static const auto call = reinterpret_cast<TwoArguments>(
            CodePatcher::MakeCaller(Protocol::Get().npcTalk.repliesPushBack, PushBackConvention));
        if (call != nullptr)
        {
            call(vector, reinterpret_cast<std::uintptr_t>(&reply));
        }
    }

    std::string DialogChoices::GetHello(int npcObjectId, const Player& player)
    {
        const std::uintptr_t npc = FindNpc(npcObjectId);
        const std::uintptr_t manager = NpcTalk::GetRepliesManager();
        if (npc == 0 || manager == 0)
        {
            return {};
        }
        const PlayerForChoice forChoice(player, evaluating);
        return NpcTalk::GetReplyName(CallHello(npc, manager));
    }

    std::string DialogChoices::GetAnswer(int npcObjectId, const char* pickName, const Player& player)
    {
        const std::uintptr_t npc = FindNpc(npcObjectId);
        const std::uintptr_t manager = NpcTalk::GetRepliesManager();
        const std::uintptr_t pick = pickName != nullptr ? NpcTalk::FindReply(pickName) : 0;
        if (npc == 0 || manager == 0 || pick == 0)
        {
            return {};
        }
        const PlayerForChoice forChoice(player, evaluating);
        return NpcTalk::GetReplyName(CallAnswer(pick, manager, npc));
    }

    std::vector<std::string> DialogChoices::GetReplies(int npcObjectId, const char* lineName, const Player& player)
    {
        const std::uintptr_t npc = FindNpc(npcObjectId);
        const std::uintptr_t manager = NpcTalk::GetRepliesManager();
        const std::uintptr_t line = lineName != nullptr ? NpcTalk::FindReply(lineName) : 0;
        if (npc == 0 || manager == 0 || line == 0)
        {
            return {};
        }
        // the engine's std::vector of Reply*, filled by the engine
        alignas(4) std::byte repliesBytes[hta::StdVector::Size]{};
        hta::StdVector& replies = *hta::StdVector::At(reinterpret_cast<std::uintptr_t>(repliesBytes));
        {
            const PlayerForChoice forChoice(player, evaluating);
            CallReplies(line, npc, replies.Address(), manager);
        }
        std::vector<std::string> names;
        const auto first = reinterpret_cast<std::uintptr_t>(replies.first);
        const auto last = reinterpret_cast<std::uintptr_t>(replies.last);
        for (std::uintptr_t entry = first; entry != 0 && entry < last; entry += sizeof(std::uintptr_t))
        {
            names.emplace_back(NpcTalk::GetReplyName(EngineMemory::Read<std::uintptr_t>(entry)));
        }
        // its memory is the engine's allocator's, as the replies' list frees it
        GameMemory::Free(reinterpret_cast<const void*>(replies.first));
        return names;
    }

    std::string DialogChoices::GetJobLine(int npcObjectId, int questObjectId, const Player& player)
    {
        const std::uintptr_t npc = FindNpc(npcObjectId);
        const std::uintptr_t manager = NpcTalk::GetRepliesManager();
        const std::uintptr_t job = questObjectId >= 0 ? ObjContainerHooks::FindObject(questObjectId) : 0;
        if (npc == 0 || manager == 0 || job == 0 ||
            hta::Npc::At(npc)->noTownJobs != 0)
        {
            return {};
        }
        const PlayerForChoice forChoice(player, evaluating);
        return NpcTalk::GetReplyName(CallJobLine(job, manager, npc));
    }

    bool DialogChoices::SetSelection(int npcObjectId, std::string npcLine, std::vector<std::string> replies,
                                     std::vector<JobLine> jobLines)
    {
        if (npcObjectId >= 0)
        {
            if (std::string errorMessage; !Install(errorMessage))
            {
                Log::Write("dialog choices: the conversation's pickers cannot be patched: {}", errorMessage);
                return false;
            }
        }
        selectedNpcId = npcObjectId;
        selectedLine = std::move(npcLine);
        selectedReplies = std::move(replies);
        selectedJobLines = std::move(jobLines);
        return true;
    }

    bool DialogChoices::IsSelected(std::uintptr_t npc)
    {
        return evaluating == 0 && selectedNpcId >= 0 && npc != 0 && EngineObject::At(npc)->GetId() == selectedNpcId;
    }

    std::uintptr_t __stdcall DialogChoices::HelloReply(std::uintptr_t npc, std::uintptr_t manager)
    {
        if (!IsSelected(npc))
        {
            return CallHello(npc, manager);
        }
        return selectedLine.empty() ? 0 : NpcTalk::FindReply(selectedLine.c_str());
    }

    std::uintptr_t __stdcall DialogChoices::NpcAnswer(std::uintptr_t pick, std::uintptr_t manager, std::uintptr_t npc)
    {
        if (!IsSelected(npc))
        {
            return CallAnswer(pick, manager, npc);
        }
        return selectedLine.empty() ? 0 : NpcTalk::FindReply(selectedLine.c_str());
    }

    std::uintptr_t __stdcall DialogChoices::PlayerReplies(std::uintptr_t line, std::uintptr_t npc, std::uintptr_t out,
                                                          std::uintptr_t manager)
    {
        if (!IsSelected(npc))
        {
            return CallReplies(line, npc, out, manager);
        }
        // out is the caller's memory for the vector: made empty here, filled by the engine's push_back
        hta::StdVector& vector = *hta::StdVector::At(out);
        vector.first = vector.last = vector.end = nullptr;
        for (const std::string& name : selectedReplies)
        {
            if (const std::uintptr_t reply = NpcTalk::FindReply(name.c_str()); reply != 0)
            {
                PushBack(out, reply);
            }
        }
        return out;
    }

    std::uintptr_t __stdcall DialogChoices::JobLineReply(std::uintptr_t job, std::uintptr_t manager, std::uintptr_t npc)
    {
        if (!IsSelected(npc))
        {
            return CallJobLine(job, manager, npc);
        }
        const int jobId = job != 0 ? EngineObject::At(job)->GetId() : -1;
        for (const JobLine& line : selectedJobLines)
        {
            if (line.questObjectId == jobId)
            {
                return NpcTalk::FindReply(line.replyName.c_str());
            }
        }
        return 0;  // the job list leaves it out
    }
}
