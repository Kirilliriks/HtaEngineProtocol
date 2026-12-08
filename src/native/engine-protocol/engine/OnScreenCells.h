// OnScreenCells.h
//
// The world's cells on the screen ([world-cells]): the game spawns no infection zone's gang and no wanderer in a cell
// that was on the screen in the last drawn frame, and only the frame's draw marks those cells, from the game's own
// camera. A game that draws no frame (a dedicated server) or whose camera is not the players' sets them here for the
// views it is told of.

#pragma once

#include "EngineProtocolApi.h"

#include <cstdint>

namespace Engine
{
    class OnScreenCells
    {
    public:
        OnScreenCells() = delete;

        // Every cell's on-screen byte: set where one of the views sees the cell, cleared elsewhere, until the next
        // call or the next drawn frame. A view sees the cells within the draw's max-rings rings of its cell whose
        // circle reaches within its half angle of its direction. False without a world. Game thread.
        static bool Set(const EngineProtocolCameraView* views, std::uint32_t count);
    };
}
