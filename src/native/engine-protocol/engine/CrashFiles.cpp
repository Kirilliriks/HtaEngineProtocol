// CrashFiles.cpp

#include "engine/CrashFiles.h"

#include "logging/Log.h"
#include "protocol/Protocol.h"

#include <windows.h>

#include <cstring>
#include <format>

namespace Engine
{
    namespace
    {
        constexpr std::size_t NumberDigits = 4;  // the handler's %04u
        constexpr unsigned NumberLimit = 10000;
    }

    bool CrashFiles::SetSuffix(std::string_view suffix, std::string& errorMessage)
    {
        const Protocol::Stackwalker& data = Protocol::Get().stackwalker;
        char* const logPath = reinterpret_cast<char*>(data.logPath);
        // <folder>/exceptions/<exe name><nnnn>.log: the part before the number is kept
        const std::string_view log(logPath, strnlen(logPath, data.pathCapacity));
        constexpr std::string_view LogEnding = ".log";
        const std::size_t numberAt = log.size() - LogEnding.size() - NumberDigits;
        if (log.size() < LogEnding.size() + NumberDigits || !log.ends_with(LogEnding) ||
            log.substr(numberAt, NumberDigits).find_first_not_of("0123456789") != std::string_view::npos)
        {
            errorMessage = std::format("the crash handler's log name '{}' is not <name><number>.log", log);
            return false;
        }
        const std::string prefix = std::string(log.substr(0, numberAt)) + std::string(suffix);
        for (unsigned number = 0; number < NumberLimit; ++number)
        {
            const std::string base = std::format("{}{:04}", prefix, number);
            const std::string names[] = {base + ".log", base + ".dmp", base + "_game.log"};
            if (GetFileAttributesA(names[0].c_str()) != INVALID_FILE_ATTRIBUTES)
            {
                continue;
            }
            if (names[2].size() >= data.pathCapacity)
            {
                errorMessage = std::format("'{}' is longer than the crash handler's {} bytes", names[2], data.pathCapacity);
                return false;
            }
            const std::uintptr_t globals[] = {data.logPath, data.dumpPath, data.gameLogPath};
            for (std::size_t index = 0; index < std::size(globals); ++index)
            {
                std::memcpy(reinterpret_cast<char*>(globals[index]), names[index].c_str(), names[index].size() + 1);
            }
            Log::Write("crash files: {}", names[1]);
            return true;
        }
        errorMessage = std::format("every number of '{}' is taken", prefix);
        return false;
    }
}
