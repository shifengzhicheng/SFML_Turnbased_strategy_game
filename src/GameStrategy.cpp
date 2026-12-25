#include "Game.h"
#include "GameInternal.h"
#include "LaneGeometry.h"
#include "StrategicSystems.h"

#include <algorithm>
#include <cmath>
#include <string>

using namespace game_internal;

void Game::initializeRelays()
{
    const int mapW = config::MapTilesX;
    const int mapH = config::MapTilesY;
    for (int laneIndex = 0; laneIndex < lane::Count; ++laneIndex) {
        LaneRelay& relay = laneRelays[static_cast<std::size_t>(laneIndex)];
        relay.state = strategy::RelayState{};
        relay.point = lane_geometry::laneRallyWaypoint(mapW, mapH, laneIndex, 2, false);
        // The objective has a guaranteed unobstructed plaza. It is kept on
        // the lane route so neither team has a pathfinding/geography advantage.
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                const int x = relay.point.x + dx;
                const int y = relay.point.y + dy;
                if (isMapCell(x, y)) {
                    setTileID(x, y, tile::Path);
                }
            }
        }
    }
}

int Game::heldRelayCount(int team) const
{
    return static_cast<int>(std::count_if(laneRelays.begin(), laneRelays.end(), [team](const LaneRelay& relay) {
        return relay.state.owner == team;
    }));
}

void Game::updateStrategicSystems(float dt)
{
    for (int team = PLAYER; team <= AI; ++team) {
        reserveCooldown[team] = strategy::tickDown(reserveCooldown[team], dt);
        transferCooldown[team] = strategy::tickDown(transferCooldown[team], dt);
        surgeCooldown[team] = strategy::tickDown(surgeCooldown[team], dt);
        surgeRemaining[team] = strategy::tickDown(surgeRemaining[team], dt);
        if (surgeRemaining[team] <= 0.f) {
            surgeLane[team] = -1;
        }
    }
    for (int laneIndex = 0; laneIndex < lane::Count; ++laneIndex) {
        LaneRelay& relay = laneRelays[static_cast<std::size_t>(laneIndex)];
        const int players = unitsNearPoint(PLAYER, relay.point, strategy::CaptureRadiusTiles);
        const int enemies = unitsNearPoint(AI, relay.point, strategy::CaptureRadiusTiles);
        const strategy::RelayResult result = strategy::advanceRelay(relay.state, players, enemies, dt);
        if (!result.ownershipChanged) {
            continue;
        }
        const sf::Vector2f fx((relay.point.x + 0.5f) * config::TileSize, (relay.point.y - 0.5f) * config::TileSize);
        if (result.captured) {
            if (result.owner == PLAYER) ++playerRelayCaptures;
            int& command = commandPool(*this, result.owner);
            command = std::min(config::MaxCommand, command + strategy::CaptureReward);
            const sf::Color color = result.owner == PLAYER ? sf::Color(255, 175, 103) : sf::Color(120, 205, 255);
            addFloatingText(fx, std::string("占领 +") + std::to_string(strategy::CaptureReward), color, 14);
        }
        else {
            addFloatingText(fx, "中继失守", sf::Color(255, 225, 155), 12);
        }
        logEvent(std::string("relay ") + laneName(laneIndex) + " owner=" + std::to_string(result.owner));
    }
    if (tutorialStep == 3 && playerRelayCaptures > 0) refreshFieldDrill();
}

void Game::refreshFieldDrill()
{
    if (playerReserves > 0 && tutorialStep < 2) tutorialStep = 2;
    if (tutorialStep == 2 && playerUnitsQueued > 0) tutorialStep = 3;
    if (tutorialStep == 3 && playerRelayCaptures > 0) tutorialStep = 4;
    if (tutorialStep == 4 && playerSurgesUsed > 0) tutorialStep = 5;
    if (tutorialStep == 5 && playerUpgradeLevel > 0) {
        tutorialStep = 6;
        tutorialVisible = false;
    }
}

int Game::laneStrength(int team, int laneIndex) const
{
    const auto& army = team == PLAYER ? playerUnits : enemyUnits;
    return static_cast<int>(std::count_if(army.begin(), army.end(), [laneIndex](const auto& unit) {
        return unit->Health > 0 && unit->laneIndex == laneIndex;
    }));
}

bool Game::deployReserve(int team, int laneIndex)
{
    if (!isKnownTeam(team) || laneIndex < 0 || laneIndex >= lane::Count ||
        reserveCooldown[team] > 0 || reserveType[team] < 0 || reserveType[team] >= reserveTypes) return false;
    const auto& squad = reserveSquads[reserveType[team]];
    auto& army = team == PLAYER ? playerUnits : enemyUnits;
    const auto* base = team == PLAYER ? Base_red.get() : Base_blue.get();
    if (!base || base->Health <= 0 || army.size() + squad.count > config::MaxUnits) return false;

    // Reserve the whole formation first. A blocked spawn must never spend half a squad.
    std::vector<GridCell> sites;
    const int direction = team == PLAYER ? 1 : -1;
    const int front = base->x + (team == PLAYER ? 2 : -1);
    const int row = base->y + 1 + (laneIndex - lane::Mid) * 2;
    for (int dx = 0; dx <= 3; ++dx) {
        for (int dy : {0, -1, 1, -2, 2}) {
            GridCell site(front + direction * dx, row + dy);
            if (canCreateUnitAt(team, squad.unit, site.x, site.y)) sites.push_back(site);
        }
    }
    if (static_cast<int>(sites.size()) < squad.count) return false;
    for (int i = 0; i < squad.count; ++i) {
        createUnit(team, squad.unit, sites[i].x, sites[i].y, laneIndex);
        army.back()->deploymentReadyTime = gameTimeSeconds;
    }
    reserveCooldown[team] = strategy::ReserveInterval;
    if (team == PLAYER) ++playerReserves;
    logEvent(std::string(team == PLAYER ? "player" : "ai") + " reserve " + laneName(laneIndex));
    return true;
}

bool Game::transferLane(int team, int destination)
{
    if (!isKnownTeam(team) || destination < 0 || destination >= lane::Count ||
        finalAssaultActive() || transferCooldown[team] > 0) return false;
    const int source = selectedLaneForTeam(team);
    if (source == destination) return false;
    auto& army = team == PLAYER ? playerUnits : enemyUnits;
    int moved = 0;
    for (auto& unit : army) {
        if (unit->laneIndex != source || unit->Health <= 0) continue;
        unit->laneIndex = destination;
        // Use the new midfield gate. Invalidate late path results, keeping
        // movement, combat and deployment timers intact.
        unit->nextRallyStage = 2;
        unit->mypath.clear();
        unit->pendingPathRequest = 0;
        unit->realtimePathTimer = realtime::PathRefreshSeconds;
        unit->clearAggro();
        ++moved;
    }
    if (!moved) return false;
    transferCooldown[team] = strategy::TransferInterval;
    (team == PLAYER ? playerSelectedLane : aiSelectedLane) = destination;
    logEvent(std::string(team == PLAYER ? "player" : "ai") + " transfer " +
             laneName(source) + " -> " + laneName(destination));
    return true;
}

bool Game::isSurgeActive(int team, int laneIndex) const
{
    if (team != PLAYER && team != AI) {
        return false;
    }
    return surgeRemaining[team] > 0.f && surgeLane[team] == laneIndex;
}

float Game::surgeDamageMultiplier(int team, int laneIndex) const
{
    return isSurgeActive(team, laneIndex) ? strategy::SurgeDamageMultiplier : 1.f;
}

bool Game::canTriggerSurge(int team, int laneIndex) const
{
    if ((team != PLAYER && team != AI) || laneIndex < 0 || laneIndex >= lane::Count) {
        return false;
    }
    if (surgeCooldown[team] > 0.f
        || surgeRemaining[team] > 0.f
        || commandForTeam(team) < strategy::SurgeCost) {
        return false;
    }
    const auto& units = team == PLAYER ? playerUnits : enemyUnits;
    return std::any_of(units.begin(), units.end(), [laneIndex](const std::unique_ptr<MoveableUnit>& unit) {
        return unit->Health > 0 && unit->laneIndex == laneIndex;
    });
}

bool Game::triggerSurge(int team, int laneIndex)
{
    if (!canTriggerSurge(team, laneIndex)) {
        return false;
    }
    commandPool(*this, team) -= strategy::SurgeCost;
    surgeLane[team] = laneIndex;
    surgeCooldown[team] = strategy::SurgeCooldownSeconds;
    surgeRemaining[team] = strategy::SurgeDurationSeconds;
    if (team == PLAYER) ++playerSurgesUsed;
    auto& units = team == PLAYER ? playerUnits : enemyUnits;
    int healed = 0;
    for (auto& unit : units) {
        if (unit->Health <= 0 || unit->laneIndex != laneIndex) {
            continue;
        }
        const int amount = std::max(1, static_cast<int>(std::round(
            static_cast<float>(unit->maxHealth()) * strategy::SurgeHealFraction)));
        const int original = unit->Health;
        unit->Health = std::min(unit->maxHealth(), unit->Health + amount);
        healed += unit->Health - original;
        unit->playFlash(team == PLAYER ? sf::Color(255, 210, 132) : sf::Color(140, 208, 255), 0.27f);
    }
    const GridCell target = laneRelays[static_cast<std::size_t>(laneIndex)].point;
    addFloatingText(sf::Vector2f(target.x * config::TileSize, (target.y - 1) * config::TileSize),
                    "战术脉冲",
                    team == PLAYER ? sf::Color(255, 210, 120) : sf::Color(130, 210, 255), 18);
    logEvent(std::string(team == PLAYER ? "player" : "ai") + " surge lane="
        + laneName(laneIndex) + " healed=" + std::to_string(healed));
    return true;
}
