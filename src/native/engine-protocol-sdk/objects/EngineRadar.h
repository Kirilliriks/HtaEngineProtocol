// EngineRadar.h
//
// The radar in the corner of the screen (RadarWnd, the scripts' global "Radar"): what it shows.
// The level scripts set it (dialoghelpers.lua SetRadarUpgrade: an upgrade of the radar);
// RadarChangedEvent says when they did.
//
//     if (const std::optional<RadarState> state = EngineRadar::GetState()) ...
//     EngineRadar::SetState(state);  // as the scripts do, through the radar's Lua methods

#pragma once

#include <optional>

struct RadarState
{
    bool showNavPoints = true;
    bool showVehicles = false;
    bool showTurrets = false;
    bool showDistances = false;
    float scanRadius = 0.0f;  // metres

    bool operator==(const RadarState&) const = default;
};

class EngineRadar
{
public:
    EngineRadar() = delete;

    // What the radar shows now; none when there is no radar (no level).
    static std::optional<RadarState> GetState();

    // Sets it with the radar's Lua methods (AllowNavPoints, ..., SetScanRadius), which raise
    // RadarChangedEvent as when a script calls them; false when there is no radar or Lua.
    static bool SetState(const RadarState& state);
};
