#include "Game.h"
#include "GameInternal.h"
#include "LaneGeometry.h"

#include <algorithm>
#include <limits>

using namespace game_internal;

Building* Game::findBuildingById(int id)
{
    const auto it = std::find_if(buildings.begin(), buildings.end(), [id](const Building& building) {
        return building.id == id;
    });
    return it == buildings.end() ? nullptr : &(*it);
}

Worker* Game::findWorkerById(int id)
{
    const auto it = std::find_if(workers.begin(), workers.end(), [id](const Worker& worker) {
        return worker.id == id;
    });
    return it == workers.end() ? nullptr : &(*it);
}

GridCell Game::workerSpawnPoint(int team) const
{
    const GridCell base = team == PLAYER ? Red_baseP : Blue_baseP;
    const auto occupiedByWorker = [this](GridCell point) {
        return std::any_of(workers.begin(), workers.end(), [point](const Worker& worker) {
            return worker.point.x == point.x && worker.point.y == point.y;
        });
    };
    const GridCell candidates[] = {
        GridCell(base.x - 1, base.y),
        GridCell(base.x, base.y - 1),
        GridCell(base.x + 2, base.y + 1),
        GridCell(base.x + 1, base.y + 2),
        GridCell(base.x - 1, base.y + 1),
        GridCell(base.x + 1, base.y - 1)
    };
    for (auto candidate : candidates) {
        if (team == AI) candidate.x = 2 * base.x + 1 - candidate.x;
        if (isCellWalkableForUnit(candidate.x, candidate.y) && !occupiedByWorker(candidate) && !isCellReservedForSpawn(candidate.x, candidate.y)) {
            return candidate;
        }
    }
    for (int radius = 2; radius <= 4; ++radius) {
        for (int y = base.y - radius; y <= base.y + radius; ++y) {
            for (int x = base.x - radius; x <= base.x + radius; ++x) {
                const GridCell candidate(x, y);
                if (isCellWalkableForUnit(x, y) && !occupiedByWorker(candidate) && !isCellReservedForSpawn(x, y)) {
                    return candidate;
                }
            }
        }
    }
    return base;
}

GridCell Game::findBuildStandPoint(const Building& building) const
{
    const GridCell offsets[] = {
        GridCell(-1, 0), GridCell(1, 0), GridCell(0, -1), GridCell(0, 1),
        GridCell(-1, -1), GridCell(1, -1), GridCell(-1, 1), GridCell(1, 1)
    };
    for (const auto& offset : offsets) {
        const GridCell candidate(building.point.x + offset.x, building.point.y + offset.y);
        if (isCellWalkableForUnit(candidate.x, candidate.y)) {
            return candidate;
        }
    }
    return building.point;
}

GridCell Game::findAttackStandPoint(const MoveableUnit& unit, const Building& building) const
{
    const int range = std::max(1, unit.myAttackRange());
    const int rangeSquared = range * range;
    const GridCell current(unit.x, unit.y);
    GridCell best(-1, -1);
    int bestScore = std::numeric_limits<int>::max();

    for (int y = building.point.y - range; y <= building.point.y + range; ++y) {
        for (int x = building.point.x - range; x <= building.point.x + range; ++x) {
            const GridCell candidate(x, y);
            if (!isCellWalkableForUnit(x, y)) {
                continue;
            }
            const int toTarget = distanceSquared(candidate, building.point);
            if (toTarget > rangeSquared) {
                continue;
            }
            if (!hasLineOfSight(candidate, building.point)) {
                continue;
            }

            const int score = distanceSquared(current, candidate);
            if (score < bestScore) {
                bestScore = score;
                best = candidate;
            }
        }
    }

    return best.x >= 0 ? best : findBuildStandPoint(building);
}

GridCell Game::findSpawnPointAround(GridCell anchor) const
{
    for (int r = 1; r <= 3; ++r) {
        for (int y = anchor.y - r; y <= anchor.y + r; ++y) {
            for (int x = anchor.x - r; x <= anchor.x + r; ++x) {
                if (isCellWalkableForUnit(x, y) && !isCellReservedForSpawn(x, y)) {
                    return GridCell(x, y);
                }
            }
        }
    }
    return GridCell(-1, -1);
}

int Game::completedBuildingCount(int team, int type) const
{
    return static_cast<int>(std::count_if(buildings.begin(), buildings.end(), [team, type](const Building& building) {
        return building.team == team && building.type == type && building.complete;
    }));
}

int Game::totalBuildingCount(int team, int type) const
{
    return static_cast<int>(std::count_if(buildings.begin(), buildings.end(), [team, type](const Building& building) {
        return building.team == team && building.type == type;
    }));
}

int Game::selectedLaneForTeam(int team) const
{
    return team == PLAYER ? playerSelectedLane : aiSelectedLane;
}

GridCell Game::laneWaypoint(int team, int laneIndex, int stage) const
{
    const int mapW = config::MapTilesX;
    const int mapH = config::MapTilesY;
    return lane_geometry::laneWaypoint(mapW, mapH, laneIndex, stage, team == AI);
}

GridCell Game::laneRallyPoint(int team, int laneIndex, int stage) const
{
    const int mapW = config::MapTilesX;
    const int mapH = config::MapTilesY;
    return lane_geometry::laneRallyWaypoint(mapW, mapH, laneIndex, stage, team == AI);
}

GridCell Game::laneDefensePoint(int team, int laneIndex) const
{
    const int mapW = config::MapTilesX;
    const int mapH = config::MapTilesY;
    return lane_geometry::laneWaypoint(mapW, mapH, laneIndex, 0, team == AI);
}

int Game::unitsInCommandZone(int attackingTeam) const
{
    const auto* base = attackingTeam == PLAYER ? Base_blue.get() : Base_red.get();
    if (!base) return 0;
    const auto& army = attackingTeam == PLAYER ? playerUnits : enemyUnits;
    return static_cast<int>(std::count_if(army.begin(), army.end(), [base](const auto& unit) {
        // Double coordinates so both HQ centers and troop centers are exact.
        const int dx = 2*(unit->x - base->x) - 1;
        const int dy = 2*(unit->y - base->y) - 1;
        constexpr int diameter = 2 * config::CommandZonePressureRadius;
        return unit->Health > 0 && dx*dx + dy*dy <= diameter*diameter;
    }));
}

int Game::unitsNearPoint(int team, GridCell point, int radius) const
{
    const auto& units = team == PLAYER ? playerUnits : enemyUnits;
    const int radiusSquared = radius * radius;
    return static_cast<int>(std::count_if(units.begin(), units.end(), [point, radiusSquared](const std::unique_ptr<MoveableUnit>& unit) {
        return unit->Health > 0 && distanceSquared(GridCell(unit->x, unit->y), point) <= radiusSquared;
    }));
}
