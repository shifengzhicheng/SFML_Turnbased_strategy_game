#include "Game.h"
#include "GameInternal.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <iterator>
#include <utility>

using namespace game_internal;

namespace
{
    bool samePoint(GridCell a, GridCell b)
    {
        return a.x == b.x && a.y == b.y;
    }

    bool isAdjacentCardinalStep(GridCell a, GridCell b)
    {
        return std::abs(a.x - b.x) + std::abs(a.y - b.y) == 1;
    }

    bool trimPathToCurrent(std::deque<GridCell>& path, GridCell requestStart, GridCell current)
    {
        while (!path.empty() && samePoint(path.front(), current)) {
            path.pop_front();
        }
        if (samePoint(requestStart, current) || path.empty()) {
            return true;
        }

        const auto currentInPath = std::find_if(path.begin(), path.end(), [current](GridCell point) {
            return samePoint(point, current);
        });
        if (currentInPath != path.end()) {
            path.erase(path.begin(), std::next(currentInPath));
            return true;
        }

        // The unit moved while the worker thread was solving. If the returned
        // path no longer connects to the current tile, discard it instead of
        // letting the unit snap backward or teleport to an old step.
        return isAdjacentCardinalStep(current, path.front());
    }
}

MoveableUnit* Game::findMoveableUnitById(int id)
{
    for (auto& unit : playerUnits) {
        if (unit->entityId == id) {
            return unit.get();
        }
    }
    for (auto& unit : enemyUnits) {
        if (unit->entityId == id) {
            return unit.get();
        }
    }
    return nullptr;
}

std::shared_ptr<const Astar::Maze> Game::pathSnapshot()
{
    // Buildings invalidate this snapshot. Moving units do not. Jobs already
    // in flight retain their own view until the worker finishes.
    if (!pathMap) pathMap=std::make_shared<const Astar::Maze>(maze);
    return pathMap;
}

void Game::requestPathForUnit(MoveableUnit& unit, GridCell goal)
{
    if (!isMapCell(unit.x, unit.y) || !isCellWalkableForUnit(goal.x, goal.y)) {
        return;
    }
    if (unit.pendingPathRequest != 0
        && unit.pendingPathGoal.x == goal.x
        && unit.pendingPathGoal.y == goal.y) {
        return;
    }

    PathRequest request;
    request.requestId = nextPathRequestId++;
    request.generation = pathGeneration;
    request.ownerId = unit.entityId;
    request.start = GridCell(unit.x, unit.y);
    request.goal = goal;
    request.allowDiagonal = false;
    request.maze=pathSnapshot();
    unit.pendingPathRequest = request.requestId;
    unit.pendingPathGoal = goal;
    pathfinding.submit(std::move(request));
}

void Game::requestPathForWorker(Worker& worker, GridCell goal)
{
    if (!isMapCell(worker.point.x, worker.point.y) || !isCellWalkableForUnit(goal.x, goal.y)) {
        return;
    }
    if (worker.pendingPathRequest != 0) {
        return;
    }

    PathRequest request;
    request.requestId = nextPathRequestId++;
    request.generation = pathGeneration;
    request.ownerId = worker.id;
    request.start = worker.point;
    request.goal = goal;
    request.allowDiagonal = false;
    request.maze=pathSnapshot();
    worker.pendingPathRequest = request.requestId;
    pathfinding.submit(std::move(request));
}

void Game::applyPathResults()
{
    for (auto& result : pathfinding.collectResults()) {
        if (result.generation != pathGeneration) {
            continue;
        }

        if (MoveableUnit* unit = findMoveableUnitById(result.ownerId)) {
            if (unit->pendingPathRequest == result.requestId) {
                unit->pendingPathRequest = 0;
                unit->pendingPathGoal = result.goal;
                GridCell current(unit->x, unit->y);
                if (trimPathToCurrent(result.path, result.start, current)) {
                    unit->mypath = std::move(result.path);
                }
                else {
                    unit->mypath.clear();
                    unit->realtimePathTimer = realtime::PathRefreshSeconds;
                }
            }
            continue;
        }

        if (Worker* worker = findWorkerById(result.ownerId)) {
            if (worker->pendingPathRequest == result.requestId) {
                worker->pendingPathRequest = 0;
                if (trimPathToCurrent(result.path, result.start, worker->point)) {
                    worker->path = std::move(result.path);
                }
                else {
                    worker->path.clear();
                    worker->pathTimer = realtime::WorkerPathRefreshSeconds;
                }
            }
        }
    }
}
