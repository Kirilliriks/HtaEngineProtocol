// CrashFiles.h
//
// The game's crash handler ([stackwalker]) picks the names of a crash's files once, at start-up:
// exceptions\<exe name><n>.log, <n>.dmp and <n>_game.log, n the first number free then. A second process of the same
// game folder (a dedicated server started by a player's game) picks the same n while neither has crashed, and the
// second crash's files replace the first's. SetSuffix gives this process names of its own.

#pragma once

#include <string>
#include <string_view>

namespace Engine
{
    class CrashFiles
    {
    public:
        CrashFiles() = delete;

        // Renames this process's crash files to <exe name><suffix><n>.log, .dmp, _game.log, n the first number whose
        // .log does not exist yet (each suffix numbers its own). False (errorMessage) when the handler's names are not
        // of that form or the new ones do not fit. Before a crash; any thread.
        static bool SetSuffix(std::string_view suffix, std::string& errorMessage);
    };
}
