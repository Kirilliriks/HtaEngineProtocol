// HudColors.h
//
// Chosen vehicles in a colour of their own on the HUD, instead of the colour of the side's
// relationship to the player:
//  - the contour the HUD puts around the cursor's target ([target-contour]: set-target-contour's
//    call of set-object-contour gets the vehicle's colour);
//  - the target info's name line ([target-info] update-name-color: after the game's colour of the
//    relationship, the vehicle's);
//  - the radar's mark ([radar] vehicle-mark: the ally truck's picture tinted to the colour);
//  - the level map in the PDA ([local-map]): a mark like the player's own, the player mark's picture
//    tinted, made as the map makes the player's and placed and turned by the same engine functions
//    the map's update uses for the player's (world-to-map, set-mark-position, the vehicle's direction
//    in the map's axes), with the vehicle's position and direction; shown with the player's mark.
// The tinted pictures are written to data\engine-protocol\cache (16 x 16, 32-bit, as the game's)
// and loaded by the renderer as the game loads its icons. The hooks are installed with the first
// colour. Game thread.

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <utility>

namespace Engine
{
    class HudColors
    {
    public:
        HudColors() = delete;

        // The vehicle of that object id in argb on the HUD; 0: as the game draws it. Object ids are a
        // level's: a colour set stays with the id until set to 0. False when not available (logged).
        static bool SetVehicleColor(int objectId, std::uint32_t argb);
        // The marks of the player's truck and the coloured vehicles placed again on the shown level map, by
        // the game's update of the player's mark; nothing when no map is shown. False when not available
        // (logged once).
        static bool UpdateShownMap();

    private:
        struct MapMark
        {
            std::uintptr_t map = 0;     // the LocalMapWnd it is a child of
            std::uintptr_t window = 0;  // its PlayerMarkWnd
            std::uint32_t color = 0;    // the colour its texture has (0: none set yet)
        };

        static bool Install();
        // set-object-contour (the object in eax, colour and width on the stack)
        static void __stdcall SetObjectContourHook(std::int32_t objectId, std::uint32_t color, float width);
        // [radar] vehicle-mark (the vehicle in eax, then the radar, its image and size)
        static void __stdcall RadarVehicleMarkHook(std::uintptr_t vehicle, std::uintptr_t radar, std::int32_t* image,
                                                   float* size);
        static std::int32_t __stdcall UpdatePlayerMarkHook(std::uintptr_t map);
        // the map's destructor (__thiscall), called by its deleting destructor
        static void __fastcall DestroyMapHook(std::uintptr_t map, std::uintptr_t unused);
        // [target-info] update-name-color (the window in edi)
        static void __stdcall UpdateNameColorHook(std::uintptr_t window);
        static bool MakeMapMark(std::uintptr_t map, MapMark& mark);
        static void PlaceMapMark(std::uintptr_t map, std::uintptr_t mark, std::uintptr_t vehicle);
        // the mark of objectId gone: deleted when it is still map's child (the map shown now, the
        // hook's), else only forgotten (a map made again took its children with it)
        static void RemoveMapMark(int objectId, std::uintptr_t map);
        // The texture of the picture tinted to argb (made once per picture and colour); -1: none.
        static std::int32_t GetTexture(const std::string& image, std::uint32_t argb);
        static std::uintptr_t GetRenderer();

        using SetObjectContourFunction = void(__stdcall*)(std::int32_t objectId, std::uint32_t color, float width);
        using RadarVehicleMarkFunction = void(__stdcall*)(std::uintptr_t vehicle, std::uintptr_t radar,
                                                         std::int32_t* image, float* size);
        using UpdatePlayerMarkFunction = std::int32_t(__stdcall*)(std::uintptr_t map);

        static inline std::uintptr_t originalSetObjectContour = 0;  // a SetObjectContourFunction
        static inline std::uintptr_t originalRadarVehicleMark = 0;  // a RadarVehicleMarkFunction
        static inline std::uintptr_t originalUpdateNameColor = 0;   // __stdcall(window)
        static inline UpdatePlayerMarkFunction originalUpdatePlayerMark = nullptr;
        static inline bool installed = false;
        using DestroyMapFunction = void(__fastcall*)(std::uintptr_t map, std::uintptr_t unused);
        static inline DestroyMapFunction originalDestroyMap = nullptr;
        static inline bool shownMapTried = false;     // UpdateShownMap set up its patches once
        static inline bool shownMapFollowed = false;  // they are in place
        static inline std::uintptr_t shownMap = 0;    // the LocalMapWnd shown now (0: none)
        static inline std::map<int, std::uint32_t> colors;  // object id: its colour
        static inline std::map<int, MapMark> mapMarks;      // object id: its mark on the level map
        static inline std::map<std::pair<std::string, std::uint32_t>, std::int32_t> textures;
    };
}
