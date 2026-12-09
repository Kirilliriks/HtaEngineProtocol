#ifdef ENGINE_PROTOCOL_DEBUG

#include "engine/debug/LandscapeCellCheck.h"

#include "engine/ObjContainerHooks.h"
#include "engine/PhysicObjHooks.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"
#include "objects/EngineClass.h"
#include "objects/EngineObject.h"
#include "objects/EnginePrototype.h"
#include "protocol/Protocol.h"
#include "truxx/Server/Objects/Base/PhysicObj.h"
#include "truxx/engine/landscape/LandscapeCollision.h"
#include "truxx/engine/landscape/LandscapeCollisionCell.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <map>

namespace Engine
{
    namespace
    {
        inline EngineClassName ParticleSplinter{"ParticleSplinter"};
        constexpr std::int32_t MaximumCellsPerRow = 1024;  // the grid's size is where GetCell gives null
        constexpr std::size_t MaximumCellsReported = 16;   // per update
        constexpr std::size_t MaximumAwakeNamed = 12;      // per cell

        std::int32_t CountCellsPerRow(hta::LandscapeCollision& grid)
        {
            std::int32_t count = 0;
            while (count < MaximumCellsPerRow && grid.GetCell(count, 0) != nullptr)
            {
                ++count;
            }
            return count;
        }

        struct CellReport
        {
            std::int32_t pieces = 0;
            float lowestPiece = 0.0f;
            std::vector<std::string> awake;  // in the cell or next to it: an object links itself into every cell its
                                             // geoms cover, so its centre may lie in a neighbour
        };
    }

    bool LandscapeCellCheck::Install(std::string& errorMessage)
    {
        return CodePatcher::Install(Protocol::Get().hooks.landscapeCellsUpdate, &Update, originalUpdate, errorMessage);
    }

    void __fastcall LandscapeCellCheck::Update(std::uintptr_t grid, std::uintptr_t unused)
    {
        Before(grid);
        originalUpdate(grid, unused);
        After(grid);
    }

    void LandscapeCellCheck::Before(std::uintptr_t gridAddress)
    {
        hta::LandscapeCollision& grid = *hta::LandscapeCollision::At(gridAddress);
        const std::int32_t cellsPerRow = CountCellsPerRow(grid);
        activeBefore.assign(static_cast<std::size_t>(cellsPerRow) * cellsPerRow, 1);
        for (std::int32_t z = 0; z < cellsPerRow; ++z)
        {
            for (std::int32_t x = 0; x < cellsPerRow; ++x)
            {
                if (const hta::LandscapeCollisionCell* const cell = grid.GetCell(x, z))
                {
                    activeBefore[z * cellsPerRow + x] = cell->active;
                }
            }
        }
    }

    void LandscapeCellCheck::After(std::uintptr_t gridAddress)
    {
        hta::LandscapeCollision& grid = *hta::LandscapeCollision::At(gridAddress);
        const std::int32_t cellsPerRow = CountCellsPerRow(grid);
        if (activeBefore.size() != static_cast<std::size_t>(cellsPerRow) * cellsPerRow)
        {
            return;
        }
        std::vector<std::int32_t> activated;
        for (std::int32_t z = 0; z < cellsPerRow; ++z)
        {
            for (std::int32_t x = 0; x < cellsPerRow; ++x)
            {
                const hta::LandscapeCollisionCell* const cell = grid.GetCell(x, z);
                if (cell != nullptr && cell->active != 0 && activeBefore[z * cellsPerRow + x] == 0)
                {
                    activated.push_back(z * cellsPerRow + x);
                }
            }
        }
        if (!activated.empty())
        {
            Report(activated, cellsPerRow);
        }
    }

    void LandscapeCellCheck::Report(const std::vector<std::int32_t>& activated, std::int32_t cellsPerRow)
    {
        // as the game takes a position's cell (0x00609210): its metres times one over the rounded cell size
        const float cellSize = std::round(hta::LandscapeCollision::CellSize());
        if (cellSize < 1.0f)
        {
            return;
        }
        std::map<std::int32_t, CellReport> cells;
        for (const std::int32_t index : activated)
        {
            cells.emplace(index, CellReport{});
        }
        for (const std::int32_t objectId : ObjContainerHooks::GetAllObjectIds())
        {
            const std::uintptr_t object = ObjContainerHooks::FindObject(objectId);
            const EngineObject* const engineObject = object != 0 ? EngineObject::At(object) : nullptr;
            if (engineObject == nullptr || !engineObject->IsKindOf(EngineClasses::PhysicObj) ||
                !PhysicObjHooks::HasBody(object))
            {
                continue;
            }
            const Vector3 position = PhysicObjHooks::GetBodyPosition(object);
            const auto column = static_cast<std::int32_t>(position.x * (1.0f / cellSize));
            const auto row = static_cast<std::int32_t>(position.z * (1.0f / cellSize));
            const bool piece = engineObject->IsKindOf(ParticleSplinter);
            const bool awake = (hta::PhysicObj::At(object)->physicFlags & 1) != 0;
            for (auto& [index, report] : cells)
            {
                const std::int32_t cellColumn = index % cellsPerRow;
                const std::int32_t cellRow = index / cellsPerRow;
                if (piece && column == cellColumn && row == cellRow)
                {
                    report.lowestPiece = report.pieces == 0 ? position.y : std::min(report.lowestPiece, position.y);
                    ++report.pieces;
                }
                if (awake && std::abs(column - cellColumn) <= 1 && std::abs(row - cellRow) <= 1 &&
                    report.awake.size() < MaximumAwakeNamed)
                {
                    report.awake.push_back(std::format("{} '{}' ({}, {}) at ({:.1f}, {:.1f}, {:.1f})", objectId,
                                                       engineObject->GetName(),
                                                       EnginePrototype::GetName(engineObject->GetPrototypeId()),
                                                       engineObject->GetClass().GetName(), position.x, position.y,
                                                       position.z));
                }
            }
        }
        std::size_t written = 0;
        for (const auto& [index, report] : cells)
        {
            if (report.pieces == 0 || written == MaximumCellsReported)
            {
                continue;
            }
            ++written;
            std::string awake;
            for (const std::string& name : report.awake)
            {
                awake += (awake.empty() ? "" : "; ") + name;
            }
            Log::Write("landscape cell ({}, {}) active with {} ParticleSplinter(s), the lowest at height {:.1f}; awake in "
                       "and around it: {}",
                       index % cellsPerRow, index / cellsPerRow, report.pieces, report.lowestPiece,
                       awake.empty() ? std::string("none") : awake);
        }
    }
}

#endif
