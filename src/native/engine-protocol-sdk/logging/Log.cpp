// Log.cpp

#include "logging/Log.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <fstream>
#include <mutex>
#include <string>

namespace
{
    std::mutex fileMutex;  // hooks may log from another thread
    std::ofstream logFile;
    std::filesystem::path logFilePath;
    std::array<std::atomic<Log::LineListener>, Log::MaximumLineListeners> lineListeners{};

    // Creates the file only if it does not exist yet, so two games started in the same second
    // (the test clients) never get the same one.
    bool CreateNewFile(const std::filesystem::path& filePath)
    {
        const HANDLE file = CreateFileW(filePath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                                        FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            return false;
        }
        CloseHandle(file);
        return true;
    }
}

void Log::Open(const std::filesystem::path& logDirectory, std::string_view baseName)
{
    const std::lock_guard lock(fileMutex);
    if (logFile.is_open())
    {
        return;
    }
    std::error_code ignoredError;
    std::filesystem::create_directories(logDirectory, ignoredError);

    SYSTEMTIME localTime;
    GetLocalTime(&localTime);
    const std::string fileStem =
        std::format("{}_{:04}-{:02}-{:02}_{:02}-{:02}-{:02}", baseName, localTime.wYear, localTime.wMonth,
                    localTime.wDay, localTime.wHour, localTime.wMinute, localTime.wSecond);
    constexpr int MaximumFileNumber = 100;
    for (int fileNumber = 1; fileNumber <= MaximumFileNumber; ++fileNumber)
    {
        const std::string fileName =
            fileNumber == 1 ? fileStem + ".log" : std::format("{}_{}.log", fileStem, fileNumber);
        if (CreateNewFile(logDirectory / fileName))
        {
            logFilePath = logDirectory / fileName;
            break;
        }
    }
    if (logFilePath.empty())
    {
        return;
    }
    logFile.open(logFilePath, std::ios::out | std::ios::app);
    logFile << std::format("{} log started {:04}-{:02}-{:02} {:02}:{:02}:{:02}, process {}", baseName,
                           localTime.wYear, localTime.wMonth, localTime.wDay, localTime.wHour, localTime.wMinute,
                           localTime.wSecond, GetCurrentProcessId())
            << std::endl;
}

std::filesystem::path Log::GetFilePath()
{
    const std::lock_guard lock(fileMutex);
    return logFilePath;
}

void Log::WriteLine(std::string_view text)
{
    SYSTEMTIME localTime;
    GetLocalTime(&localTime);
    const std::string line = std::format("{:02}:{:02}:{:02}.{:03} {}", localTime.wHour, localTime.wMinute,
                                         localTime.wSecond, localTime.wMilliseconds, text);
    for (const std::atomic<LineListener>& slot : lineListeners)
    {
        if (const LineListener listener = slot.load(); listener != nullptr)
        {
            listener(line);
        }
    }
    const std::lock_guard lock(fileMutex);
    if (logFile.is_open())
    {
        logFile << line << std::endl;
    }
}

bool Log::AddLineListener(LineListener listener)
{
    for (std::atomic<LineListener>& slot : lineListeners)
    {
        LineListener empty = nullptr;
        if (slot.compare_exchange_strong(empty, listener))
        {
            return true;
        }
    }
    return false;
}

void Log::RemoveLineListener(LineListener listener)
{
    for (std::atomic<LineListener>& slot : lineListeners)
    {
        LineListener present = listener;
        slot.compare_exchange_strong(present, nullptr);
    }
}

void Log::Close()
{
    const std::lock_guard lock(fileMutex);
    logFile.close();
    logFilePath.clear();
}
