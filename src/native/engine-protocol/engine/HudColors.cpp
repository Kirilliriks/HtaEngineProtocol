// HudColors.cpp

#include "engine/HudColors.h"

#include "EngineProtocol.h"
#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Vehicle.h"
#include "truxx/game/uiWindows/LocalMapWnd.h"
#include "engine/PhysicObjHooks.h"
#include "truxx/game/CMiracle3d.h"
#include "truxx/engine/ui/Wnd.h"
#include "engine/GameFiles.h"
#include "engine/ObjContainerHooks.h"
#include "engine/UserInterface.h"
#include "engine/VehicleHooks.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineMemory.h"
#include "objects/EngineObject.h"
#include "objects/EngineString.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <vector>

namespace Engine
{
    namespace
    {
        const CodePatcher::RegisterConvention SetObjectContourConvention{{CodePatcher::Register::Eax}, 2};
        const CodePatcher::RegisterConvention RadarVehicleMarkConvention{{CodePatcher::Register::Eax}, 3};
        const CodePatcher::RegisterConvention UpdateNameColorConvention{{CodePatcher::Register::Edi}, 0};
        using UpdateNameColorFunction = void(__stdcall*)(std::uintptr_t window);
        using NormalizeFunction = void(__fastcall*)(const float* vector, std::uintptr_t unused, float* out);
        using OrientDirectionFunction = void(__fastcall*)(float* direction, const float* axes);

        using LoadTextureFunction = std::int32_t*(__fastcall*)(std::uintptr_t renderer, std::uintptr_t unused,
                                                                std::int32_t* id, const EngineStringArgument* file,
                                                                std::int32_t flags);
        using TextureReferenceFunction = void(__fastcall*)(std::uintptr_t renderer, std::uintptr_t unused,
                                                           std::int32_t* id);
        constexpr std::int32_t InterfacePictureFlags = 4;  // as the icons' loader loads them

        // DDS: the header after "DDS ", the pixel format's flags and masks of a 32-bit A8R8G8B8 picture
        constexpr std::size_t DdsHeaderSize = 128;
        constexpr std::uint32_t DdsRgbFlag = 0x40;
        // a side longer than this is refused: the pixels' size stays far below what size_t holds
        constexpr std::uint32_t MaximumPictureSide = 4096;

        std::uint32_t ReadWord(const std::vector<char>& bytes, std::size_t offset)
        {
            std::uint32_t value = 0;
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        }

        std::uintptr_t GetMethod(std::uintptr_t object, std::uint32_t offset)
        {
            return EngineMemory::Read<std::uintptr_t>(EngineMemory::Read<std::uintptr_t>(object) + offset);
        }
    }

    bool HudColors::SetVehicleColor(int objectId, std::uint32_t argb)
    {
        if (argb == 0)
        {
            colors.erase(objectId);  // its map mark goes at the map's next update (UpdatePlayerMarkHook)
            return true;
        }
        if (!Install())
        {
            return false;
        }
        colors[objectId] = argb;
        return true;
    }

    bool HudColors::UpdateShownMap()
    {
        if (!shownMapTried)
        {
            shownMapTried = true;
            shownMapFollowed = Install() && originalUpdatePlayerMark != nullptr;
            if (!shownMapFollowed)
            {
                Log::Write("hud colours: the level map's marks move only when it is shown");
            }
        }
        if (shownMapFollowed && shownMap != 0)
        {
            UpdatePlayerMarkHook(shownMap);
        }
        return shownMapFollowed;
    }

    // Its marks go with it (its children): forgotten, so a map made later at the same address does not
    // take one of its own children for one of them.
    void __fastcall HudColors::DestroyMapHook(std::uintptr_t map, std::uintptr_t unused)
    {
        if (map == shownMap)
        {
            shownMap = 0;
        }
        std::erase_if(mapMarks, [map](const auto& entry) { return entry.second.map == map; });
        originalDestroyMap(map, unused);
    }

    // Each display on its own: one that cannot be patched is logged, the others work.
    bool HudColors::Install()
    {
        if (installed)
        {
            return true;
        }
        const Protocol& data = Protocol::Get();
        const Protocol::HudColors& hud = data.hudColors;
        if (hud.rendererLoadTexture == 0 || hud.rendererAddTextureReference == 0 || hud.rendererReleaseTexture == 0)
        {
            Log::Write("hud colours: not available in this game build");
            return false;
        }
        installed = true;
        std::string errorMessage;
        if (!CodePatcher::InstallCall(data.hooks.targetContourSetCall, SetObjectContourConvention,
                                      reinterpret_cast<const void*>(&SetObjectContourHook), originalSetObjectContour,
                                      errorMessage))
        {
            Log::Write("hud colours: the target's contour keeps its colours: {}", errorMessage);
        }
        if (!CodePatcher::Install(data.hooks.targetInfoNameColor, UpdateNameColorConvention,
                                  reinterpret_cast<const void*>(&UpdateNameColorHook), originalUpdateNameColor,
                                  errorMessage))
        {
            Log::Write("hud colours: the target's name keeps its colours: {}", errorMessage);
        }
        if (!CodePatcher::Install(data.hooks.radarVehicleMark, RadarVehicleMarkConvention,
                                  reinterpret_cast<const void*>(&RadarVehicleMarkHook), originalRadarVehicleMark,
                                  errorMessage))
        {
            Log::Write("hud colours: the radar keeps its marks: {}", errorMessage);
        }
        // the map's destruction first: the marks are made only while it is followed
        if (hud.normalize == 0 || hud.orientDirection == 0 ||
            !CodePatcher::InstallCall(data.hooks.localMapDestroyCall, &DestroyMapHook, originalDestroyMap, errorMessage) ||
            !CodePatcher::Install(data.hooks.localMapPlayerMark, &UpdatePlayerMarkHook, originalUpdatePlayerMark,
                                  errorMessage))
        {
            Log::Write("hud colours: the level map shows no other vehicle: {}", errorMessage);
        }
        return true;
    }

    void __stdcall HudColors::SetObjectContourHook(std::int32_t objectId, std::uint32_t color, float width)
    {
        if (const auto found = colors.find(objectId); found != colors.end())
        {
            color = found->second;
        }
        reinterpret_cast<SetObjectContourFunction>(originalSetObjectContour)(objectId, color, width);
    }

    // The game colours the name line by the relationship; a coloured vehicle's then in its colour.
    void __stdcall HudColors::UpdateNameColorHook(std::uintptr_t window)
    {
        reinterpret_cast<UpdateNameColorFunction>(originalUpdateNameColor)(window);
        const Protocol& data = Protocol::Get();
        const auto found = colors.find(EngineMemory::Read<std::int32_t>(window + data.hudColors.targetInfoObjectId));
        const auto name = EngineMemory::Read<std::uintptr_t>(window + data.hudColors.targetInfoNameWindow);
        if (found != colors.end() && name != 0)
        {
            hta::Wnd::At(name)->SetTextColor(found->second);
        }
    }

    void __stdcall HudColors::RadarVehicleMarkHook(std::uintptr_t vehicle, std::uintptr_t radar, std::int32_t* image,
                                                   float* size)
    {
        reinterpret_cast<RadarVehicleMarkFunction>(originalRadarVehicleMark)(vehicle, radar, image, size);
        if (vehicle == 0 || image == nullptr || colors.empty())
        {
            return;
        }
        const auto found = colors.find(EngineObject::At(vehicle)->GetId());
        if (found == colors.end())
        {
            return;
        }
        // the small or large ally picture's size stays: only the picture is the vehicle's colour
        if (const std::int32_t texture = GetTexture(Protocol::Get().hudColors.radarAllyVehicleImage, found->second);
            texture >= 0)
        {
            *image = texture;
        }
    }

    // After the map's own update of the player's mark: each coloured vehicle's mark, while the
    // player's is shown (the map on the player's level).
    std::int32_t __stdcall HudColors::UpdatePlayerMarkHook(std::uintptr_t map)
    {
        const std::int32_t result = originalUpdatePlayerMark(map);
        if (shownMapFollowed)
        {
            shownMap = result != 0 ? map : 0;
        }
        if (result == 0 || (colors.empty() && mapMarks.empty()))
        {
            return result;  // the map is not shown
        }
        // the marks of the vehicles that lost their colour
        std::vector<int> uncolored;
        for (const auto& [objectId, mark] : mapMarks)
        {
            if (!colors.contains(objectId))
            {
                uncolored.push_back(objectId);
            }
        }
        for (const int objectId : uncolored)
        {
            RemoveMapMark(objectId, map);
        }
        const Protocol& data = Protocol::Get();
        const bool playerMarkShown = EngineMemory::Read<std::uintptr_t>(map + data.hudColors.mapPlayerMark) != 0;
        for (const auto& [objectId, color] : colors)
        {
            const std::uintptr_t vehicle = ObjContainerHooks::FindObject(objectId);
            if (!playerMarkShown || vehicle == 0 || !EngineObject::At(vehicle)->IsKindOf(EngineClasses::Vehicle))
            {
                RemoveMapMark(objectId, map);
                continue;
            }
            MapMark& mark = mapMarks[objectId];
            if (mark.map != map || !UserInterface::IsChildWindow(map, mark.window))
            {
                mark = {};  // a map made again (a level's load) took its children with it
                if (!MakeMapMark(map, mark))
                {
                    mapMarks.erase(objectId);
                    continue;
                }
            }
            if (mark.color != color)
            {
                // the mark's texture: one reference, as the mark's init sets its own
                const std::int32_t texture = GetTexture(data.hudColors.mapPlayerMarkImage, color);
                const std::uintptr_t renderer = GetRenderer();
                if (texture >= 0 && renderer != 0)
                {
                    auto* field = reinterpret_cast<std::int32_t*>(mark.window + data.hudColors.mapPlayerMarkTexture);
                    reinterpret_cast<TextureReferenceFunction>(GetMethod(renderer, data.hudColors.rendererReleaseTexture))(
                        renderer, 0, field);
                    *field = texture;
                    reinterpret_cast<TextureReferenceFunction>(
                        GetMethod(renderer, data.hudColors.rendererAddTextureReference))(renderer, 0, field);
                }
                mark.color = color;
            }
            PlaceMapMark(map, mark.window, vehicle);
        }
        return result;
    }

    // As the map's update places and turns the player's mark: the vehicle's position on the map, its
    // direction made unit length and turned into the map's axes, the mark's angle atan2(x, -z) of it.
    void HudColors::PlaceMapMark(std::uintptr_t map, std::uintptr_t mark, std::uintptr_t vehicle)
    {
        const Protocol::HudColors& hud = Protocol::Get().hudColors;
        const std::uintptr_t view = map + hud.mapView;
        const Vector3 position = PhysicObjHooks::GetBodyPosition(vehicle);
        const float world[3] = {position.x, position.y, position.z};
        float centre[2] = {};
        hta::LocalMapWnd::SetMarkPosition(hta::Wnd::At(mark), hta::LocalMapWnd::WorldToMap(hta::LocalMapWnd::At(map), reinterpret_cast<void*>(view), centre, world));
        float temp[3] = {};
        float direction[3] = {};
        float axes[3] = {};
        const float* const vehicleDirection = hta::Vehicle::At(vehicle)->GetDirection(temp);
        reinterpret_cast<NormalizeFunction>(hud.normalize)(vehicleDirection, 0, direction);
        reinterpret_cast<OrientDirectionFunction>(hud.orientDirection)(direction, hta::LocalMapWnd::GetOrientation(axes, reinterpret_cast<void*>(view)));
        EngineMemory::Write<float>(mark + hud.mapPlayerMarkRotation, std::atan2(direction[0], -direction[2]));
    }

    // As the map's update makes its player's mark: the class's window, its init, the map's child.
    bool HudColors::MakeMapMark(std::uintptr_t map, MapMark& mark)
    {
        const std::uintptr_t window = UserInterface::CreateObject(Protocol::Get().hudColors.mapPlayerMarkClassName.c_str());
        if (window == 0)
        {
            return false;
        }
        if ((hta::LocalMapWnd::InitPlayerMark(hta::Wnd::At(window)) & 0xFF) == 0 || !UserInterface::AddChildWindow(map, window))
        {
            UserInterface::DeleteObject(window);
            return false;
        }
        mark.map = map;
        mark.window = window;
        mark.color = 0;
        return true;
    }

    // As the map's update removes its player's mark (its deleting destructor).
    void HudColors::RemoveMapMark(int objectId, std::uintptr_t map)
    {
        const auto found = mapMarks.find(objectId);
        if (found == mapMarks.end())
        {
            return;
        }
        if (found->second.map == map && UserInterface::IsChildWindow(map, found->second.window))
        {
            UserInterface::DeleteObject(found->second.window);
        }
        mapMarks.erase(found);
    }

    std::int32_t HudColors::GetTexture(const std::string& image, std::uint32_t argb)
    {
        const auto key = std::make_pair(image, argb);
        if (const auto found = textures.find(key); found != textures.end())
        {
            return found->second;
        }
        std::int32_t& texture = textures[key];
        texture = -1;  // also when it cannot be made: tried once
        const std::filesystem::path& gameDirectory = EngineProtocol::GetGameDirectory();
        std::ifstream input(gameDirectory / image, std::ios::binary);
        std::vector<char> bytes{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
        if (bytes.size() < DdsHeaderSize || std::memcmp(bytes.data(), "DDS ", 4) != 0)
        {
            Log::Write("hud colours: {} not read (no DDS picture there)", image);
            return texture;
        }
        const std::uint32_t height = ReadWord(bytes, 12);
        const std::uint32_t width = ReadWord(bytes, 16);
        const std::uint32_t pixelFlags = ReadWord(bytes, 80);
        const bool argb8888 = (pixelFlags & DdsRgbFlag) != 0 && ReadWord(bytes, 88) == 32 &&
                              ReadWord(bytes, 92) == 0x00FF0000 && ReadWord(bytes, 96) == 0x0000FF00 &&
                              ReadWord(bytes, 100) == 0x000000FF;
        if (!argb8888 || width == 0 || height == 0 || width > MaximumPictureSide || height > MaximumPictureSide ||
            bytes.size() < DdsHeaderSize + std::size_t{width} * height * 4)
        {
            Log::Write("hud colours: {} is not a 32-bit A8R8G8B8 picture of at most {} x {}", image, MaximumPictureSide,
                       MaximumPictureSide);
            return texture;
        }
        // its shading kept: each pixel's brightness over the brightest one's, times the colour
        auto* pixels = reinterpret_cast<std::uint8_t*>(bytes.data() + DdsHeaderSize);
        const std::size_t count = std::size_t{width} * height;
        const auto brightness = [pixels](std::size_t pixel)
        {
            const std::uint8_t* bgra = pixels + pixel * 4;
            return 0.114f * bgra[0] + 0.587f * bgra[1] + 0.299f * bgra[2];
        };
        float brightest = 0.0f;
        for (std::size_t pixel = 0; pixel < count; ++pixel)
        {
            if (pixels[pixel * 4 + 3] != 0)
            {
                brightest = std::max(brightest, brightness(pixel));
            }
        }
        const std::array<float, 3> color{static_cast<float>(argb & 0xFF), static_cast<float>((argb >> 8) & 0xFF),
                                         static_cast<float>((argb >> 16) & 0xFF)};
        for (std::size_t pixel = 0; pixel < count; ++pixel)
        {
            const float share = brightest > 0.0f ? brightness(pixel) / brightest : 1.0f;
            for (std::size_t channel = 0; channel < 3; ++channel)
            {
                pixels[pixel * 4 + channel] = static_cast<std::uint8_t>(std::min(255.0f, color[channel] * share + 0.5f));
            }
        }
        const std::filesystem::path relative = std::filesystem::path("data") / "engine-protocol" / "cache" /
                                               std::format("hud_{:06x}_{}", argb & 0xFFFFFF,
                                                           std::filesystem::path(image).filename().string());
        std::error_code error;
        std::filesystem::create_directories((gameDirectory / relative).parent_path(), error);
        std::ofstream output(gameDirectory / relative, std::ios::binary | std::ios::trunc);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        output.close();
        std::string errorMessage;
        // the engine's file system indexes the game folder at its start: a file written since opens from the disk
        if (!output || !GameFiles::OpenNewFilesFromDisk(errorMessage))
        {
            Log::Write("hud colours: {} not written or not opened: {}", relative.string(), errorMessage);
            return texture;
        }
        const std::uintptr_t renderer = GetRenderer();
        if (renderer == 0)
        {
            return texture;
        }
        const std::string file = relative.string();
        const EngineStringArgument argument{file.c_str()};
        std::int32_t id = -1;
        reinterpret_cast<LoadTextureFunction>(GetMethod(renderer, Protocol::Get().hudColors.rendererLoadTexture))(
            renderer, 0, &id, &argument, InterfacePictureFlags);
        texture = id;  // kept (one reference) for the game's run
        Log::Write("hud colours: {} tinted {:06x}: texture {}", image, argb & 0xFFFFFF, id);
        return texture;
    }

    std::uintptr_t HudColors::GetRenderer()
    {
        const Protocol& data = Protocol::Get();
        const auto application = reinterpret_cast<std::uintptr_t>(hta::CMiracle3d::Instance());
        return application != 0 ? EngineMemory::Read<std::uintptr_t>(application + data.userInterface.renderer) : 0;
    }
}
