// ToolRegistry.cpp

#include "extensions/ToolRegistry.h"

#include "logging/Log.h"

#include <map>
#include <mutex>

namespace
{
    std::mutex toolsMutex;
    std::map<std::string, const void*, std::less<>> owners;  // tool name -> extension
}

bool ToolRegistry::Claim(const void* owner, std::string_view toolName)
{
    const std::lock_guard lock(toolsMutex);
    const auto [tool, inserted] = owners.emplace(std::string(toolName), owner);
    if (!inserted && tool->second != owner)
    {
        Log::Write("tool '{}' refused: another extension owns it", toolName);
        return false;
    }
    return true;
}

void ToolRegistry::Release(const void* owner, std::string_view toolName)
{
    const std::lock_guard lock(toolsMutex);
    if (const auto tool = owners.find(toolName); tool != owners.end() && tool->second == owner)
    {
        owners.erase(tool);
    }
}

void ToolRegistry::ReleaseAllOf(const void* owner)
{
    const std::lock_guard lock(toolsMutex);
    std::erase_if(owners, [owner](const auto& tool) { return tool.second == owner; });
}
