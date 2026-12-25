#include "Game.h"
#include "GameInternal.h"
#include "LaneGeometry.h"

#include <algorithm>
#include <cmath>

using namespace game_internal;

namespace
{
    constexpr int BlockedSiteScore = 1000000;

    int teamDirection(int team)
    {
        return team == PLAYER ? 1 : -1;
    }

    GridCell teamBase(const Game& game, int team)
    {
        return team == PLAYER ? game.Red_baseP : game.Blue_baseP;
    }

    int openNeighborCount(const Game& game, GridCell point)
    {
        int count = 0;
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0) {
                    continue;
                }
                const int x = point.x + dx;
                const int y = point.y + dy;
                if (game.isCellWalkableForUnit(x, y) && !game.isCellReservedForSpawn(x, y)) {
                    ++count;
                }
            }
        }
        return count;
    }

    int buildingSpacingPenalty(const Game& game, int team, int type, GridCell candidate,
                               int minSpacing, int preferredSpacing)
    {
        int penalty = 0;
        for (const auto& existing : game.buildings) {
            if (existing.team != team) {
                continue;
            }
            const int deltaX = std::abs(candidate.x - existing.point.x);
            const int deltaY = std::abs(candidate.y - existing.point.y);
            const int chebyshev = std::max(deltaX, deltaY);
            if (existing.type == type && chebyshev < minSpacing) {
                return BlockedSiteScore;
            }
            if (existing.type == type && chebyshev < preferredSpacing) {
                penalty += 420;
            }
            if (existing.type != type && chebyshev < 2) {
                penalty += 260;
            }
        }
        return penalty;
    }

    int frontDistanceFromBase(const Game& game, int team, GridCell candidate)
    {
        const GridCell base = teamBase(game, team);
        // Bases use a 2x2 footprint; measure from the forward edge so mirrored
        // build pockets score identically for player and AI.
        const int frontEdgeX = team == PLAYER ? base.x + 1 : base.x;
        return (candidate.x - frontEdgeX) * teamDirection(team);
    }

    int scoreBarracksSite(const Game& game, int team, int laneIndex, GridCell anchor, GridCell candidate)
    {
        if (!game.isBuildableCell(candidate.x, candidate.y)
            || !game.isBuildSiteInInfluence(team, candidate)) {
            return BlockedSiteScore;
        }

        int score = distanceSquared(candidate, anchor) * 18;
        const int openNeighbors = openNeighborCount(game, candidate);
        if (openNeighbors < 2) {
            return BlockedSiteScore;
        }
        if (openNeighbors < 4) {
            score += (4 - openNeighbors) * 90;
        }

        const int front = frontDistanceFromBase(game, team, candidate);
        if (front < 1 || front > 7) {
            score += 650 + std::abs(front - 1) * 70;
        }
        score += std::abs(front - 1) * 14;

        const int mapW = config::MapTilesX;
        const int mapH = config::MapTilesY;
        const int laneY = static_cast<int>(std::round(lane_geometry::laneYAtX(mapW, mapH, laneIndex, candidate.x)));
        if (std::abs(candidate.y - laneY) == 0) {
            score += 700;
        }

        const int spacingPenalty = buildingSpacingPenalty(game, team, building::Barracks, candidate, 2, 3);
        if (spacingPenalty >= BlockedSiteScore) {
            return BlockedSiteScore;
        }
        return score + spacingPenalty;
    }

    int towerLaneSidePreference(const Game& game, int team, int laneIndex)
    {
        if (laneIndex == lane::Top) {
            return -1;
        }
        if (laneIndex == lane::Bot) {
            return 1;
        }

        int sameLaneTowers = 0;
        const int mapW = config::MapTilesX;
        const int mapH = config::MapTilesY;
        for (const auto& building : game.buildings) {
            if (building.team != team || building.type != building::DefenseTower) {
                continue;
            }
            const int laneY = static_cast<int>(std::round(lane_geometry::laneYAtX(mapW, mapH, laneIndex, building.point.x)));
            if (std::abs(building.point.y - laneY) <= 3) {
                ++sameLaneTowers;
            }
        }
        return sameLaneTowers % 2 == 0 ? -1 : 1;
    }

    int scoreTowerSite(const Game& game, int team, int laneIndex, GridCell anchor, GridCell candidate)
    {
        if (!game.isBuildableCell(candidate.x, candidate.y)
            || !game.isBuildSiteInInfluence(team, candidate)) {
            return BlockedSiteScore;
        }

        int score = distanceSquared(candidate, anchor) * 14;
        const int openNeighbors = openNeighborCount(game, candidate);
        if (openNeighbors < 2) {
            return BlockedSiteScore;
        }
        if (openNeighbors < 4) {
            score += (4 - openNeighbors) * 70;
        }

        const int mapW = config::MapTilesX;
        const int mapH = config::MapTilesY;
        const int laneY = static_cast<int>(std::round(lane_geometry::laneYAtX(mapW, mapH, laneIndex, candidate.x)));
        const int shoulderGap = std::abs(candidate.y - laneY);
        if (shoulderGap == 0) {
            score += 340;
        }
        score += std::abs(shoulderGap - 1) * 26;

        const int desiredSide = towerLaneSidePreference(game, team, laneIndex);
        const int actualSide = candidate.y == laneY ? 0 : (candidate.y > laneY ? 1 : -1);
        if (actualSide != 0 && actualSide != desiredSide) {
            score += 110;
        }

        const int front = frontDistanceFromBase(game, team, candidate);
        if (front < 3) {
            score += 520 + (3 - front) * 80;
        }
        if (front > 11) {
            score += 360 + (front - 11) * 80;
        }
        score += std::abs(front - 5) * 12;

        const GridCell coverage = game.laneRallyPoint(team, laneIndex, 1);
        const int range = game.defenseTowerRange(team);
        const int rangeSquared = range * range;
        const int coverageDistance = distanceSquared(candidate, coverage);
        if (coverageDistance > rangeSquared) {
            score += 1000 + (coverageDistance - rangeSquared) * 8;
        }
        if (!game.hasLineOfSightForTower(candidate, coverage, team)) {
            score += 900;
        }

        const int spacingPenalty = buildingSpacingPenalty(game, team, building::DefenseTower, candidate,
                                                          config::TowerPlacementMinSpacing,
                                                          config::TowerPlacementPreferredSpacing);
        if (spacingPenalty >= BlockedSiteScore) {
            return BlockedSiteScore;
        }

        int batteryPenalty = 0;
        for (const auto& existing : game.buildings) {
            if (existing.team != team || existing.type != building::DefenseTower) {
                continue;
            }
            const int deltaX = std::abs(candidate.x - existing.point.x);
            const int deltaY = std::abs(candidate.y - existing.point.y);
            if ((deltaX == 0 || deltaY == 0 || deltaX == deltaY)
                && deltaX + deltaY <= config::DefenseTowerRange) {
                batteryPenalty += 160;
            }
        }

        return score + spacingPenalty + batteryPenalty;
    }

    template<class Score>
    GridCell bestScoredSiteNear(GridCell center, int maxRadius, const Score& scoreCandidate)
    {
        GridCell best(-1, -1);
        int bestScore = BlockedSiteScore;
        for (int radius = 0; radius <= maxRadius; ++radius) {
            for (int dy = -radius; dy <= radius; ++dy) {
                for (int dx = -radius; dx <= radius; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dy)) != radius) {
                        continue;
                    }
                    const GridCell candidate(center.x + dx, center.y + dy);
                    const int score = scoreCandidate(candidate);
                    if (score < bestScore) {
                        bestScore = score;
                        best = candidate;
                    }
                }
            }
        }
        return best;
    }
}

bool Game::requestBuilding(int team, int type, GridCell site, bool starting)
{
    const int selected = selectedLaneForTeam(team);
    const auto& spec = buildingDefinition(type);
    const int cost = starting ? 0 : spec.commandCost;
    if (!canRebuildLane(team, selected) || totalBuildingCount(team, type) >= buildingCap(team, type)
        || !isBuildableCell(site.x, site.y) || !isBuildSiteInInfluence(team, site)
        || commandForTeam(team) < cost) return false;

    Building item;
    item.id = nextEntityId++;
    item.team = team;
    item.type = type;
    item.laneIndex = selected;
    item.point = site;
    item.buildSeconds = spec.buildSeconds;
    item.maxHealth = item.health = spec.maxHealth;
    item.complete = starting;
    item.buildProgress = starting ? spec.buildSeconds : 0.f;
    buildings.push_back(item);
    commandPool(*this, team) -= cost;
    setTileID(site.x, site.y, buildingTileId(team, type));
    logEvent(std::string(team == PLAYER ? "player" : "ai") +
             (starting ? " initial " : " queued ") + spec.debugName + " id=" + std::to_string(item.id));
    return true;
}

GridCell Game::findAutoBuildSite(int team, int type, int laneIndex) const
{
    const GridCell base = team == PLAYER ? Red_baseP : Blue_baseP;
    const int safeLane = std::clamp(laneIndex, 0, lane::Count - 1);
    const int mapW = config::MapTilesX;
    const int mapH = config::MapTilesY;
    const auto protectedBarracksAnchor = [this, team, safeLane]() {
        const int laneOffset = safeLane == lane::Top ? -4 : (safeLane == lane::Bot ? 4 : -1);
        const int playerAnchorX = std::clamp(Red_baseP.x + 2, 2, mapW - 3);
        const int anchorX = team == PLAYER ? playerAnchorX : mapW - 1 - playerAnchorX;
        const int anchorY = std::clamp(Red_baseP.y + laneOffset, 2, mapH - 3);
        return GridCell(anchorX, anchorY);
    };
    const GridCell anchor = type == building::DefenseTower
        ? laneDefensePoint(team, safeLane)
        : protectedBarracksAnchor();

    // Barracks are production lifelines, so they stay in the protected base
    // pocket. Towers use lane shoulders and must actually cover the approach.
    const auto score = [&](GridCell candidate) {
        return type == building::DefenseTower
            ? scoreTowerSite(*this, team, safeLane, anchor, candidate)
            : scoreBarracksSite(*this, team, safeLane, anchor, candidate);
    };
    const auto primary = bestScoredSiteNear(anchor, type == building::DefenseTower ? 10 : 7, score);
    if (primary.x >= 0) return primary;
    const auto fallback = bestScoredSiteNear(base, 12, score);
    if (fallback.x >= 0) return fallback;

    for (int radius = 1; radius <= 12; ++radius) {
        for (int y = base.y - radius; y <= base.y + radius; ++y) {
            for (int x = base.x - radius; x <= base.x + radius; ++x) {
                const GridCell candidate(x, y);
                if (isBuildableCell(x, y) && isBuildSiteInInfluence(team, candidate)) {
                    return candidate;
                }
            }
        }
    }
    return GridCell(-1, -1);
}

bool Game::canRebuildLane(int team, int laneIndex) const
{
    const int safeLane = std::clamp(laneIndex, 0, lane::Count - 1);
    const auto& readyTimes = team == PLAYER ? playerLaneRebuildReady : aiLaneRebuildReady;
    return gameTimeSeconds + 0.001f >= readyTimes[static_cast<std::size_t>(safeLane)];
}
