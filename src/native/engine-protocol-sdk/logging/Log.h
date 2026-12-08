// Log.h - the module's own log, a new file for every run of the game:
// data\extensions\<name>\logs\<name>_<date>_<time>.log for an extension (its folder and name are the extension's
// to choose: EngineExtension::GetLogPlace), data\engine-protocol\logs\engine-protocol_<date>_<time>.log for
// engine-protocol.dll. Each DLL has its own. Old files are kept.
//
//     Log::Write("player {} joined from {}", playerId, address.ToString());
//
// Every line can also go to a listener (the ImGui overlay shows the latest ones).

#pragma once

#include <filesystem>
#include <format>
#include <string_view>
#include <utility>

class Log
{
public:
    Log() = delete;

    // Starts a new file, <logDirectory>\<baseName>_YYYY-MM-DD_HH-MM-SS.log (a second run in the
    // same second gets _2, _3, ...), so no run writes over another's; creates the folders. Its first
    // line says when the run started and the process id.
    static void Open(const std::filesystem::path& logDirectory, std::string_view baseName);
    static void Close();

    // The open file; empty when none.
    static std::filesystem::path GetFilePath();

    // Called with each line as written to the file (with its time), from any thread that logs. Up to
    // MaximumLineListeners at once (the ImGui window's log, a dedicated server's console); false when that many are in.
    using LineListener = void (*)(std::string_view line);
    static constexpr std::size_t MaximumLineListeners = 4;
    static bool AddLineListener(LineListener listener);
    static void RemoveLineListener(LineListener listener);

    template <typename... Arguments>
    static void Write(std::format_string<Arguments...> format, Arguments&&... arguments)
    {
        WriteLine(std::format(format, std::forward<Arguments>(arguments)...));
    }

    static void WriteLine(std::string_view text);
};
