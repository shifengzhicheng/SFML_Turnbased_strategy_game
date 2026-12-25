#include "Game.h"
#include "GameInternal.h"

#include <algorithm>
#include <cmath>

using namespace game_internal;

namespace
{
    bool isFriendlyTowerTile(tile::ID id, int towerTeam)
    {
        return (towerTeam == PLAYER && id == tile::Player_Tower)
            || (towerTeam == AI && id == tile::Enemy_Tower);
    }

    bool hasLineOfSightImpl(const Game& game, GridCell from, GridCell to, int transparentTowerTeam)
    {
        int currentX = from.x;
        int currentY = from.y;
        const int dx = std::abs(to.x - from.x);
        const int dy = std::abs(to.y - from.y);
        const int stepX = from.x < to.x ? 1 : -1;
        const int stepY = from.y < to.y ? 1 : -1;
        int error = dx - dy;

        while (currentX != to.x || currentY != to.y) {
            const int doubledError = error * 2;
            if (doubledError > -dy) {
                error -= dy;
                currentX += stepX;
            }
            if (doubledError < dx) {
                error += dx;
                currentY += stepY;
            }

            if (currentX == to.x && currentY == to.y) {
                break;
            }
            if (!game.isMapCell(currentX, currentY)) {
                return false;
            }
            const tile::ID id = game.tiles[currentY * game.horizontalTiles + currentX].getID();
            if (transparentTowerTeam >= 0 && isFriendlyTowerTile(id, transparentTowerTeam)) {
                continue;
            }
            if (game.isBlockingTile(id)) {
                return false;
            }
        }
        return true;
    }
}

bool Game::isBlockingTile(tile::ID id) const
{
    return id == tile::Mount
        || id == tile::River
        || id == tile::Tree
        || id == tile::Red_Base
        || id == tile::Blue_Base
        || id == tile::Player_Barracks
        || id == tile::Enemy_Barracks
        || id == tile::Player_Tower
        || id == tile::Enemy_Tower;
}

bool Game::isMapCell(int x, int y) const
{
    return y >= 0
        && y < static_cast<int>(maze.size())
        && x >= 0
        && x < static_cast<int>(maze[y].size());
}

bool Game::isCellWalkableForUnit(int x, int y) const
{
    if (!isMapCell(x, y)) {
        return false;
    }
    const tile::ID id = tiles[y * horizontalTiles + x].getID();
    return id == tile::Empty || id == tile::Path;
}

bool Game::isCellReservedForSpawn(int x, int y) const
{
    const auto matchesCell = [x, y](const std::unique_ptr<MoveableUnit>& unit) {
        return unit->x == x && unit->y == y;
    };
    return std::any_of(playerUnits.begin(), playerUnits.end(), matchesCell)
        || std::any_of(enemyUnits.begin(), enemyUnits.end(), matchesCell);
}

bool Game::canUnitStepInto(const MoveableUnit& unit, GridCell point) const
{
    (void)unit;
    // Combat units intentionally ignore each other's footprint. This keeps
    // concurrent path results from turning short-lived crowds into deadlocks.
    return isCellWalkableForUnit(point.x, point.y);
}

bool Game::hasLineOfSight(GridCell from, GridCell to) const
{
    return hasLineOfSightImpl(*this, from, to, -1);
}

bool Game::hasLineOfSightForTower(GridCell from, GridCell to, int towerTeam) const
{
    // Friendly towers are transparent for defensive fire: stacked fort lines
    // should not make the rear tower useless, while terrain/enemy structures
    // still create real sight blockers.
    return hasLineOfSightImpl(*this, from, to, towerTeam);
}

bool Game::isBuildableCell(int x, int y) const
{
    if (!isMapCell(x, y)) {
        return false;
    }
    const bool workerOnCell = std::any_of(workers.begin(), workers.end(), [x, y](const Worker& worker) {
        return worker.point.x == x && worker.point.y == y;
    });
    return tiles[y * horizontalTiles + x].getID() == tile::Empty && !isCellReservedForSpawn(x, y) && !workerOnCell;
}

bool Game::isBuildSiteInInfluence(int team, GridCell point) const
{
    const GridCell base = team == PLAYER ? Red_baseP : Blue_baseP;
    const int radiusSquared = config::BuildInfluenceRadius * config::BuildInfluenceRadius;
    if (distanceSquared(point, base) <= radiusSquared) {
        return true;
    }

    for (const auto& building : buildings) {
        if (building.team != team || !building.complete) {
            continue;
        }
        if (distanceSquared(point, building.point) <= radiusSquared) {
            return true;
        }
    }
    return false;
}

void Game::setTileID(int x, int y, tile::ID id)
{
    const auto index = y * horizontalTiles + x;
    if (!isMapCell(x, y) || index < 0 || index >= static_cast<int>(tiles.size())) {
        return;
    }
    // Tiles are the render source and maze is the pathfinding source; update
    // them together to avoid one-frame desyncs.
    // Structures draw above the grass. Construction should not rebuild the terrain texture.
    const auto background = [](tile::ID value) {
        return value == tile::Tree || value == tile::Mount || value == tile::River || value == tile::Path ? value : tile::Empty;
    };
    if (background(tiles[index].getID()) != background(id)) ++terrainVersion;
    tiles[index].setID(id);
    const int blocked=isBlockingTile(id) ? 1 : 0;
    if (maze[y][x]!=blocked) pathMap.reset();
    maze[y][x]=blocked;
}

void Game::syncMazeFromTiles()
{
    pathMap.reset();
    // Rebuild pathing from visible map state before input/AI mutates gameplay.
    for (const auto& tile : tiles) {
        const auto p = tile.getIndex();
        if (isMapCell(p.x, p.y)) {
            maze[p.y][p.x] = isBlockingTile(tile.getID()) ? 1 : 0;
        }
    }
}
