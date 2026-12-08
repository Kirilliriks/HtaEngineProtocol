// EngineGame.cpp

#include "objects/EngineGame.h"

#include "EngineProtocol.h"
#include "objects/EngineApplication.h"
#include "objects/EngineMemory.h"
#include "truxx/engine/Cinematic.h"
#include "truxx/game/CMiracle3d.h"

#include <pugixml.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <system_error>

namespace
{
    constexpr std::string_view MainMenuLevelName = "mainmenu";
}

bool EngineGame::IsMainMenuLevel(std::string_view levelName)
{
    return std::ranges::equal(levelName, MainMenuLevelName, [](char left, char right)
                              { return std::tolower(static_cast<unsigned char>(left)) == right; });
}

namespace
{
    hta::CMiracle3d* Application()
    {
        return EngineApplication::Get();
    }
}

bool EngineGame::IsCinematicPlaying()
{
    const hta::CMiracle3d* const application = Application();
    const hta::Cinematic* const cinematic = application != nullptr ? application->cinematic : nullptr;
    return cinematic != nullptr && cinematic->playing != 0;
}

bool EngineGame::SkipCinematic(bool townCinematicToo)
{
    return EngineProtocol::GetApi().SkipCinematic(townCinematicToo ? 1 : 0) != 0;
}

bool EngineGame::SetCinematicLineSkip(bool enabled)
{
    return EngineProtocol::GetApi().SetCinematicLineSkip(enabled ? 1 : 0) != 0;
}

void EngineGame::SetCinematicEndHeld(bool held)
{
    EngineProtocol::GetApi().SetCinematicEndHeld(held ? 1 : 0);
}

std::optional<EngineGame::CinematicLine> EngineGame::GetCinematicLine(std::int32_t lineId)
{
    CinematicLine line;
    std::array<char, 260> voice{};
    if (EngineProtocol::GetApi().GetCinematicLine(lineId, &line.time, voice.data(), static_cast<std::int32_t>(voice.size())) == 0)
    {
        return std::nullopt;
    }
    line.voice = voice.data();
    return line;
}

bool EngineGame::SetScriptPausing(bool enabled)
{
    return EngineProtocol::GetApi().SetScriptPausing(enabled ? 1 : 0) != 0;
}

bool EngineGame::ResumeScript(std::int32_t script, std::int32_t answer)
{
    return EngineProtocol::GetApi().ResumeScript(script, answer) != 0;
}

bool EngineGame::DropScript(std::int32_t script)
{
    return EngineProtocol::GetApi().DropScript(script) != 0;
}

bool EngineGame::GetViewProjection(std::array<float, 16>& matrix)
{
    return EngineProtocol::GetApi().GetViewProjection(matrix.data()) != 0;
}

bool EngineGame::RefreshSaveList()
{
    return EngineProtocol::GetApi().RefreshSaveList() != 0;
}

bool EngineGame::InjectKey(int keyCode, bool pressed, bool shift)
{
    return EngineProtocol::GetApi().InjectKeyboardInput(keyCode, pressed ? 1 : 0, shift ? 1 : 0) != 0;
}

bool EngineGame::InjectMouse(int deltaX, int deltaY, int wheel, std::uint32_t buttons)
{
    return EngineProtocol::GetApi().InjectMouseInput(deltaX, deltaY, wheel, buttons) != 0;
}

bool EngineGame::GetMouseCursor(int& x, int& y)
{
    const hta::CMiracle3d* const application = Application();
    if (application == nullptr)
    {
        return false;
    }
    x = application->cursor[0];
    y = application->cursor[1];
    return true;
}

bool EngineGame::GetCameraAngles(float& yaw, float& pitch)
{
    const hta::CMiracle3d* const application = Application();
    if (application == nullptr)
    {
        return false;
    }
    yaw = application->cameraYaw;
    pitch = application->cameraPitch;
    return true;
}

bool EngineGame::SetCameraAngles(float yaw, float pitch)
{
    hta::CMiracle3d* const application = Application();
    if (application == nullptr)
    {
        return false;
    }
    application->cameraYaw = yaw;
    application->cameraPitch = pitch;
    return true;
}

bool EngineGame::SetCameraVehicle(int objectId)
{
    return EngineProtocol::GetApi().SetCameraVehicle(objectId) != 0;
}

int EngineGame::GetCursorObjectId()
{
    return EngineProtocol::GetApi().GetCursorObjectId();
}

bool EngineGame::SetTargetInfoObject(int objectId)
{
    return EngineProtocol::GetApi().SetTargetInfoObject(objectId) != 0;
}

void EngineGame::ClearTargetInfoObject()
{
    EngineProtocol::GetApi().ClearTargetInfoObject();
}

bool EngineGame::SetPlayerVehicleStandIn(int objectId)
{
    return EngineProtocol::GetApi().SetPlayerVehicleStandIn(objectId) != 0;
}

int EngineGame::GetPlayerVehicleStandIn()
{
    return EngineProtocol::GetApi().GetPlayerVehicleStandIn();
}

bool EngineGame::OpenInventoryWindow()
{
    return EngineProtocol::GetApi().OpenInventoryWindow() != 0;
}

int EngineGame::GetInventoryWindowVehicleId()
{
    return EngineProtocol::GetApi().GetInventoryWindowVehicleId();
}

bool EngineGame::IsDraggingItem()
{
    return EngineProtocol::GetApi().IsDraggingItem() != 0;
}

bool EngineGame::FillInventoryWindow()
{
    return EngineProtocol::GetApi().FillInventoryWindow() != 0;
}

bool EngineGame::IsRemovingObjects()
{
    return EngineProtocol::GetApi().IsRemovingObjects() != 0;
}

bool EngineGame::DeleteRemovedObjects()
{
    return EngineProtocol::GetApi().DeleteRemovedObjects() != 0;
}

bool EngineGame::SetTownStoragesFilledByGame(bool filled)
{
    return EngineProtocol::GetApi().SetTownStoragesFilledByGame(filled ? 1 : 0) != 0;
}

bool EngineGame::UpdateShownLevelMap()
{
    return EngineProtocol::GetApi().UpdateShownLevelMap() != 0;
}

bool EngineGame::SetPlayerFuelBurn(bool burns)
{
    return EngineProtocol::GetApi().SetPlayerFuelBurn(burns ? 1 : 0) != 0;
}

int EngineGame::GetOwnPlayerVehicleId()
{
    return EngineProtocol::GetApi().GetOwnPlayerVehicleId();
}

bool EngineGame::LoadLevel(const std::string& levelName)
{
    return EngineProtocol::GetApi().LoadLevel(levelName.c_str()) != 0;
}

bool EngineGame::QuitToMainMenu()
{
    return EngineProtocol::GetApi().QuitToMainMenu() != 0;
}

bool EngineGame::QuitGame()
{
    return EngineProtocol::GetApi().QuitGame() != 0;
}

bool EngineGame::SaveGame(const std::string& description, const std::string& saveName, bool quick)
{
    return EngineProtocol::GetApi().SaveGame(description.c_str(), saveName.c_str(), quick ? 1 : 0) != 0;
}

bool EngineGame::AutoSaveGame(const std::string& description)
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    return api.AutoSaveGame != nullptr && api.AutoSaveGame(description.c_str()) != 0;
}

bool EngineGame::SaveNewGame(const std::string& description)
{
    return EngineProtocol::GetApi().SaveNewGame(description.c_str()) != 0;
}

bool EngineGame::DeleteSavedGame(const std::string& saveName)
{
    return EngineProtocol::GetApi().DeleteSavedGame(saveName.c_str()) != 0;
}

std::vector<EngineGame::SavedGame> EngineGame::GetSavedGames()
{
    std::vector<SavedGame> saves;
    const std::string profile = GetProfileName();
    if (profile.empty())
    {
        return saves;
    }
    std::error_code error;
    const std::filesystem::path folder = EngineProtocol::GetGameDirectory() / "data" / "profiles" / profile / "saves";
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(folder, error))
    {
        const std::filesystem::path file = entry.path() / "SaveInfo.xml";
        pugi::xml_document document;
        // read as UTF-8, pugixml's default for an encoding it does not convert: the windows-1251 bytes stay as they are,
        // as the game's texts are
        if (!entry.is_directory(error) || !document.load_file(file.c_str()))
        {
            continue;
        }
        const std::filesystem::file_time_type written = std::filesystem::last_write_time(file, error);
        if (error)
        {
            continue;
        }
        saves.push_back({entry.path().filename().string(), document.child("SaveInfo").attribute("Name").as_string(),
                         written});
    }
    return saves;
}

bool EngineGame::ShowLoadWindow()
{
    return EngineProtocol::GetApi().ShowLoadWindow() != 0;
}

bool EngineGame::SetLevelHeld(bool held)
{
    return EngineProtocol::GetApi().SetLevelHeld(held ? 1 : 0) != 0;
}

bool EngineGame::SetPauseAllowed(bool allowed)
{
    return EngineProtocol::GetApi().SetPauseAllowed(allowed ? 1 : 0) != 0;
}

bool EngineGame::ApplyTestPatch(const char* name)
{
    return EngineProtocol::GetApi().ApplyTestPatch(name) != 0;
}

bool EngineGame::SetRunWhileInactive(bool run)
{
    const EngineProtocolApi& api = EngineProtocol::GetApi();
    return api.SetRunWhileInactive != nullptr && api.SetRunWhileInactive(run ? 1 : 0) != 0;
}

bool EngineGame::ReleaseSingleInstanceMutex()
{
    return EngineProtocol::GetApi().ReleaseSingleInstanceMutex() != 0;
}

bool EngineGame::SetUserNavPoint(const std::string& levelName, const float* position)
{
    return EngineProtocol::GetApi().SetUserNavPoint(levelName.c_str(), position) != 0;
}

bool EngineGame::AddFadingMessageById(const std::string& textId, std::initializer_list<std::int32_t> numbers)
{
    return EngineProtocol::GetApi().AddFadingMessageById(textId.c_str(), numbers.begin(),
                                                         static_cast<std::int32_t>(numbers.size())) != 0;
}

bool EngineGame::OpenMapCell(const std::string& levelName, int cell)
{
    return EngineProtocol::GetApi().OpenMapCell(levelName.c_str(), cell) != 0;
}

bool EngineGame::GetMapCells(int index, std::string& levelName, std::vector<std::uint8_t>& cells)
{
    constexpr int MaximumLevelNameLength = 64;
    char name[MaximumLevelNameLength]{};
    const std::int32_t count = EngineProtocol::GetApi().GetMapCells(index, name, MaximumLevelNameLength, nullptr, 0);
    if (count < 0)
    {
        return false;
    }
    cells.assign(static_cast<std::size_t>(count), 0);
    EngineProtocol::GetApi().GetMapCells(index, nullptr, 0, cells.data(), count);
    levelName = name;
    return true;
}

bool EngineGame::GetTownPrices(int index, std::string& levelName, std::string& townName,
                               std::vector<EngineProtocolTownPrice>& prices)
{
    constexpr int MaximumNameLength = 128;
    char level[MaximumNameLength]{};
    char town[MaximumNameLength]{};
    const std::int32_t count =
        EngineProtocol::GetApi().GetTownPrices(index, level, MaximumNameLength, town, MaximumNameLength, nullptr, 0);
    if (count < 0)
    {
        return false;
    }
    prices.assign(static_cast<std::size_t>(count), EngineProtocolTownPrice{});
    EngineProtocol::GetApi().GetTownPrices(index, nullptr, 0, nullptr, 0, prices.data(), count);
    levelName = level;
    townName = town;
    return true;
}

bool EngineGame::SetTownPrices(const std::string& levelName, const std::string& townName,
                               const std::vector<EngineProtocolTownPrice>& prices)
{
    return EngineProtocol::GetApi().SetTownPrices(levelName.c_str(), townName.c_str(), prices.data(),
                                                  static_cast<std::int32_t>(prices.size())) != 0;
}

bool EngineGame::ShowItemPickupMessage(int prototypeId)
{
    return EngineProtocol::GetApi().ShowItemPickupMessage(prototypeId) != 0;
}

bool EngineGame::ShowItemsLeftMessage()
{
    return EngineProtocol::GetApi().ShowItemsLeftMessage() != 0;
}

float EngineGame::GetWreckLifetime()
{
    const std::uint32_t address = EngineProtocol::GetLayouts().vehicleWreckLifetimeVariable;
    return address != 0 ? EngineMemory::Read<float>(address) : -1.0f;
}

float EngineGame::GetRocketLockTimeout()
{
    return EngineProtocol::GetApi().GetRocketLockTimeout();
}

bool EngineGame::SetMoveOutWatchers(const std::vector<int>& objectIds)
{
    return EngineProtocol::GetApi().SetMoveOutWatchers(objectIds.data(), static_cast<std::int32_t>(objectIds.size())) != 0;
}

bool EngineGame::ReleaseCommunityPatchMemoryLog()
{
    return EngineProtocol::GetApi().ReleaseCommunityPatchMemoryLog() != 0;
}

bool EngineGame::SetSoundVolumeScale(float scale)
{
    return EngineProtocol::GetApi().SetSoundVolumeScale(scale) != 0;
}

bool EngineGame::SetHeadless(bool headless)
{
    return EngineProtocol::GetApi().SetHeadless(headless ? 1 : 0) != 0;
}

bool EngineGame::SetCrashFilesSuffix(const std::string& suffix)
{
    return EngineProtocol::GetApi().SetCrashFilesSuffix(suffix.c_str()) != 0;
}

bool EngineGame::SetCellsOnScreen(std::span<const EngineProtocolCameraView> views)
{
    return EngineProtocol::GetApi().SetCellsOnScreen(views.data(), static_cast<std::uint32_t>(views.size())) != 0;
}

bool EngineGame::LoadSavedGame(const std::string& saveName)
{
    return EngineProtocol::GetApi().LoadSavedGame(saveName.c_str()) != 0;
}

std::int64_t EngineGame::GetGameTime()
{
    return EngineProtocol::GetApi().GetGameTime();
}

bool EngineGame::SetGameTime(std::int64_t milliseconds)
{
    return EngineProtocol::GetApi().SetGameTime(milliseconds) != 0;
}

int EngineGame::GetWeather()
{
    return EngineProtocol::GetApi().GetWeather();
}

int EngineGame::GetWeatherCount()
{
    return EngineProtocol::GetApi().GetWeatherCount();
}

bool EngineGame::SetWeather(int weather)
{
    return EngineProtocol::GetApi().SetWeather(weather) != 0;
}

int EngineGame::GetDayTime()
{
    return EngineProtocol::GetApi().GetDayTime();
}

bool EngineGame::SetDayTime(int dayTime)
{
    return EngineProtocol::GetApi().SetDayTime(dayTime) != 0;
}

EngineGame::Relationship EngineGame::GetRelationship(int belong, int otherBelong)
{
    const std::int32_t relationship = EngineProtocol::GetApi().GetRelationship(belong, otherBelong);
    return relationship >= 1 && relationship <= 4 ? static_cast<Relationship>(relationship) : Relationship::Unknown;
}

bool EngineGame::GetSideRange(int& minimum, int& maximum)
{
    return EngineProtocol::GetApi().GetSideRange(&minimum, &maximum) != 0;
}

bool EngineGame::GetTolerance(int belong, int otherBelong, float& tolerance)
{
    return EngineProtocol::GetApi().GetTolerance(belong, otherBelong, &tolerance) != 0;
}

bool EngineGame::SetTolerance(int belong, int otherBelong, float tolerance)
{
    return EngineProtocol::GetApi().SetTolerance(belong, otherBelong, tolerance) != 0;
}

bool EngineGame::SetProfile(const std::string& name)
{
    return EngineProtocol::GetApi().SetProfile(name.c_str()) != 0;
}

EngineProtocolProfileRename EngineGame::RenameProfile(const std::string& name)
{
    return static_cast<EngineProtocolProfileRename>(EngineProtocol::GetApi().RenameProfile(name.c_str()));
}

std::string EngineGame::GetProfileName()
{
    const char* const name = EngineProtocol::GetApi().GetProfileName();
    return name != nullptr ? name : "";
}

bool EngineGame::ResetTownCameraMode()
{
    return EngineProtocol::GetApi().ResetTownCameraMode() != 0;
}

int EngineGame::LoadAnimatedModels(std::span<const char* const> modelNames)
{
    return EngineProtocol::GetApi().LoadAnimatedModels(modelNames.data(), static_cast<std::int32_t>(modelNames.size()));
}

bool EngineGame::IsAnimatedModelLoaded(const char* modelName)
{
    return modelName != nullptr && EngineProtocol::GetApi().IsAnimatedModelLoaded(modelName) != 0;
}
