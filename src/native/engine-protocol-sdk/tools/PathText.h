// PathText.h
//
// A file's path as text. std::filesystem::path::string() converts to the ANSI code page and throws
// std::system_error for a character that code page lacks (a game folder named in Cyrillic on a Windows whose
// code page is a Western one), so neither a log line nor a call into the engine uses it for a path that holds
// the game's folder.

#pragma once

#include <filesystem>
#include <string>

#include <windows.h>

// In UTF-8, for a log line or a message.
inline std::string PathText(const std::filesystem::path& path)
{
    const std::u8string text = path.u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

// As the engine takes a file's name (ANSI text); empty when the path holds a character the code page lacks.
inline std::string PathAnsi(const std::filesystem::path& path)
{
    const std::wstring& wide = path.native();
    if (wide.empty())
    {
        return {};
    }
    BOOL lost = FALSE;
    const int size = WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.data(), static_cast<int>(wide.size()), nullptr, 0,
                                         nullptr, &lost);
    if (size <= 0 || lost)
    {
        return {};
    }
    std::string text(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide.data(), static_cast<int>(wide.size()), text.data(), size, nullptr,
                        nullptr);
    return text;
}
