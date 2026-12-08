// OnScreenCells.cpp

#include "engine/OnScreenCells.h"

#include "objects/EngineMemory.h"
#include "protocol/Protocol.h"
#include "truxx/Server/server.h"

#include <algorithm>
#include <cmath>

namespace Engine
{
    bool OnScreenCells::Set(const EngineProtocolCameraView* views, std::uint32_t count)
    {
        const Protocol::WorldCells& cells = Protocol::Get().worldCells;
        const hta::Server* const server = hta::Server::Instance();
        const auto world = server != nullptr ? reinterpret_cast<std::uintptr_t>(server->world) : 0;
        if (world == 0 || cells.cellScaleVariable == 0 || (views == nullptr && count != 0))
        {
            return false;
        }
        const float scale = EngineMemory::Read<float>(cells.cellScaleVariable);  // cells per metre
        if (!(scale > 0.0f))
        {
            return false;
        }
        const float cellMetres = 1.0f / scale;
        const float cellRadius = cellMetres * std::sqrt(0.5f);  // the circle around a cell
        const int rings = static_cast<int>(cells.maxRings);
        const int perRow = static_cast<int>(cells.cellsPerRow);
        const auto sees = [&](const EngineProtocolCameraView& view, int row, int column)
        {
            // the draw's rings: the view's cell is its place's, its whole parts as the game takes them
            const int rowsAway = row - static_cast<int>(view.z * scale);
            const int columnsAway = column - static_cast<int>(view.x * scale);
            if (rowsAway * rowsAway + columnsAway * columnsAway >= rings * rings)
            {
                return false;
            }
            const float toX = (static_cast<float>(column) + 0.5f) * cellMetres - view.x;
            const float toZ = (static_cast<float>(row) + 0.5f) * cellMetres - view.z;
            const float distance = std::sqrt(toX * toX + toZ * toZ);
            if (distance <= cellRadius)
            {
                return true;
            }
            // the game's camera yaw looks along (-sin yaw, cos yaw) in x and z; the cell's circle is in the view when
            // the angle to its centre, less the angle the circle spans from the view's place, is within the half angle
            const float cosine =
                std::clamp((toZ * std::cos(view.yaw) - toX * std::sin(view.yaw)) / distance, -1.0f, 1.0f);
            return std::acos(cosine) - std::asin(cellRadius / distance) <= view.halfAngle;
        };
        for (int row = 0; row < perRow; ++row)
        {
            for (int column = 0; column < perRow; ++column)
            {
                bool seen = false;
                for (std::uint32_t index = 0; index < count && !seen; ++index)
                {
                    seen = sees(views[index], row, column);
                }
                const auto cell = static_cast<std::uint32_t>(row * perRow + column);
                EngineMemory::Write<std::uint8_t>(world + cells.onScreen + cell * cells.cellSize, seen ? 1 : 0);
            }
        }
        return true;
    }
}
