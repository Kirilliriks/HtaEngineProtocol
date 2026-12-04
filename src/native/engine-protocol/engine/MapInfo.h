// MapInfo.h
//
// The level map's knowledge of the levels' objects ([map-info], LevelInfo.cpp): the LevelInfoManager
// keeps a LevelInfo per level, and each LevelInfo an ObjectInfo per object of the map (towns, passages).
// A town's ObjectInfo keeps the town's prices as they were when the player last left it (the UI's
// LeaveTown records them, [hooks] map-info-record-prices; the game saves them): the map's town panel
// shows them away from the town. TownPricesRecordedEvent tells each recording; SetTownPrices puts a
// town's prices there as the recording leaves them (nothing raised); GetTownPrices reads them. Game thread.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Engine
{
    class MapInfo
    {
    public:
        MapInfo() = delete;

        static bool InstallPricesRecorded(std::string& errorMessage);  // TownPricesRecordedEvent

        // The town's prices in its map info as these (the old ones gone). False (logged) when the level or
        // the town has no map info here, or this game build has none.
        static bool SetTownPrices(const char* levelName, const char* townName, const EngineProtocolTownPrice* prices,
                                  std::int32_t count);
        // The index-th town with prices, over the levels of the map's grids ([map-visibility]: the levels
        // this game loaded) in their order and each level's objects in theirs. False past the last one.
        static bool GetTownPrices(std::int32_t index, std::string& levelName, std::string& townName,
                                  std::vector<EngineProtocolTownPrice>& prices);

    private:
        // bool __stdcall RecordTownPrices(ObjectInfo*), ret 0x4
        static std::uint8_t __stdcall RecordPricesHook(std::uintptr_t info);
        static std::uintptr_t FindLevel(const char* levelName);
        static std::uintptr_t FindTown(std::uintptr_t level, const char* townName);
        static std::vector<EngineProtocolTownPrice> ReadPrices(std::uintptr_t info);

        using RecordPricesFunction = std::uint8_t(__stdcall*)(std::uintptr_t info);
        static inline RecordPricesFunction originalRecordPrices = nullptr;
    };
}
