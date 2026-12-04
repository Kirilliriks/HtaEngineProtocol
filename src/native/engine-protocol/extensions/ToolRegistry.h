// ToolRegistry.h
//
// Which extension owns which tool (see EngineTool in the SDK): a tool name is owned by one
// extension at a time, so two extensions never both hook the window procedure or both draw an
// ImGui overlay. The first one to claim it gets it; it is free again when that one releases it
// or is unloaded.

#pragma once

#include <string>
#include <string_view>

class ToolRegistry
{
public:
    ToolRegistry() = delete;

    static bool Claim(const void* owner, std::string_view toolName);
    static void Release(const void* owner, std::string_view toolName);
    static void ReleaseAllOf(const void* owner);
};
