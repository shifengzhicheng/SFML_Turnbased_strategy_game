#include "Game.h"
#include "GameInternal.h"
#include "UnitDefinition.h"

#include <algorithm>
#include <cmath>
#include <utility>

using namespace game_internal;

void Game::updateProduction(float dt)
{
    for (auto& building : buildings) {
        if (!building.complete || building.type != building::Barracks) {
            continue;
        }
        if (building.production.activeUnit < 0 && !building.production.orders.empty()) {
            const auto order = building.production.orders.front();
            building.production.activeUnit = order.unit;
            building.production.activeLane = order.lane;
            building.production.orders.pop_front();
            building.production.progress = 0.f;
        }
        if (building.production.activeUnit < 0) {
            continue;
        }

        building.production.progress += dt;
        const float trainSeconds = unitTrainSeconds(building.production.activeUnit) * teamTrainTimeMultiplier(building.team);
        if (building.production.progress < trainSeconds) {
            continue;
        }

        const GridCell spawn = findSpawnPointAround(building.point);
        if (spawn.x >= 0 && createUnit(building.team, building.production.activeUnit, spawn.x, spawn.y, building.production.activeLane)) {
            building.production.activeUnit = -1;
            building.production.activeLane = lane::Mid;
            building.production.progress = 0.f;
        }
    }
}

void Game::updateEmergencyBaseTraining(float dt)
{
    const auto trainFromBase = [this, dt](int team, float& timer) {
        const bool enabled = gameTimeSeconds > 360.f && completedBuildingCount(team, building::Barracks) == 0;
        if (!enabled) {
            timer = std::min(timer + dt, 4.f);
            return;
        }

        timer += dt;
        const int level = team == PLAYER ? playerUpgradeLevel : aiUpgradeLevel;
        int unitName = UName::INFANTRY;
        if (level >= 8) {
            unitName = UName::GUARDIAN;
        }
        else if (level >= 5) {
            unitName = UName::SIEGE;
        }
        else if (level >= 3) {
            unitName = UName::CAVALRY;
        }
        else if (level >= 1) {
            unitName = UName::SHOOTER;
        }

        const float interval = unitTrainSeconds(unitName) * 1.55f * teamTrainTimeMultiplier(team);
        if (timer < interval || commandForTeam(team) < unitCost(unitName) || !hasUnitCapacity(team)) {
            return;
        }

        const GridCell base = team == PLAYER ? Red_baseP : Blue_baseP;
        const GridCell spawn = findSpawnPointAround(base);
        if (spawn.x < 0) {
            return;
        }

        if (!spawnUnit(team, unitName, spawn.x, spawn.y)) return;
        timer = 0.f;
        logEvent(std::string(team == PLAYER ? "player" : "ai") + " emergency trained unit="
            + std::to_string(unitName));
    };

    trainFromBase(PLAYER, playerEmergencyTrainTimer);
    trainFromBase(AI, aiEmergencyTrainTimer);
}

void Game::cleanupDestroyedBuildings()
{
    for (auto it = buildings.begin(); it != buildings.end(); ) {
        if (it->health > 0) {
            ++it;
            continue;
        }

        const Building destroyed = *it;
        auto& rebuildTimes = destroyed.team == PLAYER ? playerLaneRebuildReady : aiLaneRebuildReady;
        const int destroyedLane = std::clamp(destroyed.laneIndex, 0, lane::Count - 1);
        rebuildTimes[static_cast<std::size_t>(destroyedLane)] = std::max(
            rebuildTimes[static_cast<std::size_t>(destroyedLane)],
            gameTimeSeconds + config::LaneRebuildLockSeconds);
        resetWorkersForBuilding(destroyed.id);
        setTileID(destroyed.point.x, destroyed.point.y, tile::Empty);
        addFloatingText(sf::Vector2f(destroyed.point.x * config::TileSize, destroyed.point.y * config::TileSize - 8.f),
                        destroyed.type == building::DefenseTower ? "箭塔被毁" : "兵营被毁", sf::Color(255, 218, 112), 12);
        applyStructureLossRelief(destroyed);
        const int destroyer = destroyed.team == PLAYER ? AI : PLAYER;
        commandPool(*this, destroyer) = std::min(config::MaxCommand, commandPool(*this, destroyer) + 12);
        if (destroyer == PLAYER) {
            addFloatingText(sf::Vector2f(destroyed.point.x * config::TileSize, destroyed.point.y * config::TileSize - 24.f),
                            "突袭 +12", sf::Color(255, 224, 99), 12);
        }
        logEvent(std::string(destroyed.team == PLAYER ? "player" : "ai") + " "
            + buildingName(destroyed.type) + " destroyed id=" + std::to_string(destroyed.id));
        it = buildings.erase(it);
    }
}

void Game::applyStructureLossRelief(const Building& destroyed)
{
    const int team = destroyed.team;
    const int baseCost = buildingCommandCost(destroyed.type);
    if (baseCost <= 0) {
        return;
    }

    int salvage = std::max(8, baseCost * config::StructureSalvagePercent / 100);
    const bool losingLastBarracks = destroyed.type == building::Barracks
        && totalBuildingCount(team, building::Barracks) <= 1;
    if (losingLastBarracks) {
        salvage += config::LastBarracksReliefBonus;
    }
    commandPool(*this, team) = std::min(config::MaxCommand, commandPool(*this, team) + salvage);

    Headquarters* base = team == PLAYER ? Base_red.get() : Base_blue.get();
    int& reliefCharges = team == PLAYER ? playerReliefCharges : aiReliefCharges;
    const int repair = destroyed.type == building::Barracks
        ? config::EmergencyBarracksRepair
        : config::EmergencyTowerRepair;
    int appliedRepair = 0;
    const bool reliefNeeded = base != nullptr && base->Health > 0
        && (base->Health < config::BaseHealth || losingLastBarracks);
    bool reliefTriggered = false;
    if (reliefNeeded && reliefCharges > 0) {
        const int before = base->Health;
        base->Health = std::min(config::BaseHealth, base->Health + repair);
        appliedRepair = base->Health - before;
        float& shieldTimer = team == PLAYER ? playerBaseShieldTimer : aiBaseShieldTimer;
        shieldTimer = std::max(shieldTimer, config::EmergencyShieldSeconds);
        --reliefCharges;
        reliefTriggered = true;
        base->playFlash(team == PLAYER ? sf::Color(255, 232, 132, 255) : sf::Color(142, 196, 255, 255), 0.35f);
    }

    if (team == PLAYER) {
        const sf::Vector2f textPos(destroyed.point.x * config::TileSize, destroyed.point.y * config::TileSize - 26.f);
        addFloatingText(textPos, "重建 +" + std::to_string(salvage),
                        sf::Color(255, 232, 132), 12);
        if (reliefTriggered) {
            addFloatingText(sf::Vector2f(Red_baseP.x * config::TileSize, Red_baseP.y * config::TileSize - 36.f),
                            appliedRepair > 0 ? "总部维修 +" + std::to_string(appliedRepair) : "总部护盾",
                            sf::Color(255, 244, 178), 13);
        }
    }

    logEvent(std::string(team == PLAYER ? "player" : "ai")
        + " comeback salvage=+" + std::to_string(salvage)
        + " repair=+" + std::to_string(appliedRepair)
        + " shield=" + std::to_string(static_cast<int>(std::ceil(baseShieldSecondsForTeam(team))))
        + " charges=" + std::to_string(reliefCharges)
        + " after " + buildingName(destroyed.type) + " loss");
}

bool Game::spawnUnit(int team, int name, int x, int y)
{
    if (!isKnownTeam(team) || commandForTeam(team) < unitCost(name)) return false;
    if (!createUnit(team, name, x, y, selectedLaneForTeam(team))) return false;
    commandPool(*this, team) -= unitCost(name);
    return true;
}

bool Game::canCreateUnitAt(int team, int name, int x, int y) const
{
    if (!isKnownTeam(team) || unitCost(name) <= 0 || !hasUnitCapacity(team)) {
        return false;
    }
    if (!isCellWalkableForUnit(x, y) || isCellReservedForSpawn(x, y)) {
        return false;
    }
    return true;
}

bool Game::createUnit(int team, int name, int x, int y, int laneIndex)
{
    if (!canCreateUnitAt(team, name, x, y)) {
        return false;
    }

    auto unit = std::make_unique<MoveableUnit>(team, x, y, this, unitDefinition(name));

    unit->entityId = nextEntityId++;
    unit->laneIndex = std::clamp(laneIndex, 0, lane::Count - 1);
    unit->deploymentReadyTime = (std::floor(gameTimeSeconds / config::ArmyWaveIntervalSeconds) + 1.f)
        * config::ArmyWaveIntervalSeconds;
    unit->refreshMaxHealth();
    if (team == PLAYER) {
        playerUnits.push_back(std::move(unit));
    }
    else {
        enemyUnits.push_back(std::move(unit));
    }
    logEvent(std::string(team == PLAYER ? "player" : "ai") + " spawned unit=" + std::to_string(name)
        + " lane=" + laneName(laneIndex) + " at " + std::to_string(x) + "," + std::to_string(y));
    return true;
}
