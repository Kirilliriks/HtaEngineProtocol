// MapVisibility.h
//
// The level map's fog of war ([map-visibility]): per level a grid of 128 x 128 m squares, each
// hidden or shown, kept by the LevelInfoManager and saved with the game. The game shows the square
// under the player's vehicle every frame, and the scripts' areas, through its open-cell.
// MapCellOpenedEvent tells each square that open-cell shows ([hooks] map-visibility-open-cell),
// except the ones OpenCell shows; OpenCell shows one through the game's own open-cell (the map
// redraws it as one the player drove to); ReadLevel reads a level's grid. Game thread.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{
    class MapVisibility
    {
    public:
        MapVisibility() = delete;

        static bool Install(std::string& errorMessage);  // MapCellOpenedEvent (also for OpenCell)

        // That square of the level's grid shown (the grid made when the level has none yet, which
        // needs the level's size: known once the level was loaded). True: it was hidden.
        static bool OpenCell(const char* levelName, int cell);
        // The index-th level of the manager's grids (in its order): its name and its cells (1 shown,
        // 0 hidden). False past the last one.
        static bool ReadLevel(int index, std::string& levelName, std::vector<std::uint8_t>& cells);
        // ... its name only (its grid not read).
        static bool ReadLevelName(int index, std::string& levelName);
        // The LevelInfoManager (the level map's grids and its knowledge of the levels' objects); 0 without
        // a UI.
        static std::uintptr_t GetManager();

    private:
        // int OpenCell(VisibilityMap* in esi, int cell), ret 0x4: as __stdcall(map, cell)
        using OpenCellFunction = std::int32_t(__stdcall*)(std::uintptr_t map, std::int32_t cell);

        static std::int32_t __stdcall OpenCellHook(std::uintptr_t map, std::int32_t cell);
        // the cell's value (0 hidden, 1 shown), -1 out of the grid
        static std::int32_t ReadCell(std::uintptr_t map, std::int32_t cell);
        // the index-th node of the manager's grids; 0 past the last one
        static std::uintptr_t FindLevelNode(int index);

        static inline std::uintptr_t originalOpenCell = 0;  // an OpenCellFunction
    };
}
