// EngineProtocol.cpp

#include "EngineProtocol.h"

#include "EngineTypesLayout.h"
#include "logging/Log.h"
#include "lua/GameLua.h"
#include "lua/LuaScript.h"
#include "objects/GameDataOverrideSystem.h"

#include <string>

namespace
{
    std::unique_ptr<EngineExtension> instance;
}

void EngineProtocol::Bind(const EngineProtocolApi* newApi, EngineProtocolExtension* newSelf)
{
    api = newApi;
    self = newSelf;
    layouts = *api->layouts;
    gameDirectory = api->gameDirectory;
    dataDirectory = self != nullptr ? std::filesystem::path(api->GetExtensionDataDirectory(self))
                                    : std::filesystem::path();
    GameLua::Bind(*api->lua);
}

std::string_view EngineProtocol::GetExtensionName()
{
    return self != nullptr ? std::string_view(api->GetExtensionName(self)) : std::string_view("engine-protocol");
}

std::int32_t EngineExtension::StartInstance(const EngineProtocolApi* api, EngineProtocolExtension* self,
                                            Factory factory, const char* version, const LogPlace& logPlace)
{
    if (api == nullptr || api->versionMajor != ENGINE_PROTOCOL_API_VERSION_MAJOR ||
        api->versionMinor < ENGINE_PROTOCOL_API_VERSION_MINOR || api->size < sizeof(EngineProtocolApi))
    {
        return 0;
    }
    EngineProtocol::Bind(api, self);
    const std::string name(EngineProtocol::GetExtensionName());
    Log::Open(EngineProtocol::GetDataDirectory() / "logs" / logPlace.folder,
              logPlace.baseName.empty() ? name : logPlace.baseName);
    Log::Write("{} {} starting (EngineProtocol {}, engine data '{}')", name, version, api->engineProtocolVersion,
               api->gameDataName);
    if (api->engineTypesHash != EngineTypes::layoutHash)
    {
        Log::Write("{} was built with other engine types (layout {:08X}, EngineProtocol's {:08X}): not started; build it "
                   "with this EngineProtocol's SDK", name, EngineTypes::layoutHash, api->engineTypesHash);
        Log::Close();
        return 0;
    }
    LuaScript::SetReferenceTableName(name);
    LuaScript::Attach();
    GameDataOverrideSystem::Apply();

    instance.reset(factory());
    if (!instance->Start())
    {
        Log::Write("{} did not start", name);
        StopInstance();
        return 0;
    }
    return 1;
}

void EngineExtension::StopInstance()
{
    if (instance)
    {
        instance->Stop();
        instance->StopTools();
        instance.reset();
        Log::Write("{} stopped", EngineProtocol::GetExtensionName());
    }
    GameDataOverrideSystem::Remove();
    Log::Close();
}

EngineTool* EngineExtension::RegisterTool(std::unique_ptr<EngineTool> tool)
{
    const std::string& name = tool->GetName();
    if (EngineProtocol::GetApi().ClaimTool(EngineProtocol::GetSelf(), name.c_str()) == 0)
    {
        Log::Write("tool '{}' NOT started: another extension uses it", name);
        return nullptr;
    }
    std::string errorMessage;
    if (!tool->Start(errorMessage))
    {
        Log::Write("tool '{}' NOT started: {}", name, errorMessage);
        tool->Stop();
        EngineProtocol::GetApi().ReleaseTool(EngineProtocol::GetSelf(), name.c_str());
        return nullptr;
    }
    Log::Write("tool '{}' started", name);
    tools.push_back(std::move(tool));
    return tools.back().get();
}

ExtensionToolsTab* EngineExtension::RegisterTab(std::unique_ptr<ExtensionToolsTab> tab)
{
    if (!tab || toolsTab)
    {
        Log::Write("tools tab NOT added: {}", tab ? "the extension has one already" : "none given");
        return nullptr;
    }
    if (!tab->Start())
    {
        Log::Write("tools tab NOT added (see engine-protocol.log)");
        return nullptr;
    }
    Log::Write("tools tab '{}' added to the game's Options", tab->GetTitle());
    toolsTab = std::move(tab);
    return toolsTab.get();
}

void EngineExtension::StopTools()
{
    if (toolsTab)
    {
        toolsTab->Stop();
        toolsTab.reset();
    }
    for (auto tool = tools.rbegin(); tool != tools.rend(); ++tool)
    {
        (*tool)->Stop();
        EngineProtocol::GetApi().ReleaseTool(EngineProtocol::GetSelf(), (*tool)->GetName().c_str());
    }
    tools.clear();
}
