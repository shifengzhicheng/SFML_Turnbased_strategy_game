#include "Game.h"
#include "GameInternal.h"

#include <algorithm>
#include <cmath>

using namespace game_internal;

namespace
{
    int economyIncomeBonusForLevel(int level)
    {
        const int safeLevel = std::max(0, level);
        return safeLevel * config::EconomyIncomeStep
            + (safeLevel * safeLevel) / config::EconomyIncomeQuadraticDivisor;
    }

}

int Game::upgradeCostForNextLevel(int team) const
{
    const int level = team == PLAYER ? playerUpgradeLevel : aiUpgradeLevel;
    if (level >= config::MaxTechLevel) {
        return 0;
    }

    const int costs[config::MaxTechLevel] = {
        65, 85, 110, 140, 175,
        215, 260, 310, 370, 440,
        520, 610, 710, 820, 950
    };
    float overtimeMultiplier = 1.f;
    if (gameTimeSeconds > config::TechOvertimeDiscountStart) {
        const float overtimeMinutes = (gameTimeSeconds - config::TechOvertimeDiscountStart) / 60.f;
        overtimeMultiplier = std::max(config::TechOvertimeDiscountFloor,
            1.f - overtimeMinutes * config::TechOvertimeDiscountPerMinute);
    }
    return std::max(1, static_cast<int>(std::round(static_cast<float>(costs[level]) * overtimeMultiplier)));
}

int Game::resourceIncome(int team) const
{
    const int level = economyLevelForTeam(team);
    const float multiplier = miningIncomeMultiplier(team);
    return config::BaseCommandIncome
        + static_cast<int>(std::round(static_cast<float>(economyIncomeBonusForLevel(level)) * multiplier))
        + heldRelayCount(team) * strategy::RelayIncomePerTick;
}

int Game::economyLevelForTeam(int team) const
{
    return team == PLAYER ? playerEconomyLevel : aiEconomyLevel;
}

int Game::economyUpgradeCost(int team) const
{
    const int level = economyLevelForTeam(team);
    if (level >= config::MaxEconomyLevel) {
        return 0;
    }
    // Keep payback near the length of one or two pushes: late economy should
    // accelerate the army, not feel like a dead sink before the match ends.
    return config::EconomyUpgradeCost
        + level * config::EconomyUpgradeCostStep
        + level * level;
}

bool Game::upgradeTeam(int team)
{
    int& level = team == PLAYER ? playerUpgradeLevel : aiUpgradeLevel;
    const int cost = upgradeCostForNextLevel(team);
    if (level >= config::MaxTechLevel || commandPool(*this, team) < cost) {
        return false;
    }

    commandPool(*this, team) -= cost;
    ++level;
    for (auto& unit : team == PLAYER ? playerUnits : enemyUnits) unit->refreshMaxHealth();
    maybeGrantReward(team, "Tech " + std::to_string(level));
    logEvent(std::string(team == PLAYER ? "player" : "ai") + " upgraded to level " + std::to_string(level));
    return true;
}

void Game::syncWorkersForEconomy(int team)
{
    const int targetWorkers = std::min(realtime::MaxWorkers, realtime::StartingWorkers + economyLevelForTeam(team));
    while (workerCount(team) < targetWorkers) {
        createWorker(team, workerSpawnPoint(team));
    }
}

bool Game::upgradeEconomy(int team)
{
    int& level = team == PLAYER ? playerEconomyLevel : aiEconomyLevel;
    const int cost = economyUpgradeCost(team);
    const int previousIncome = resourceIncome(team);
    if (level >= config::MaxEconomyLevel || commandPool(*this, team) < cost) {
        return false;
    }

    commandPool(*this, team) -= cost;
    ++level;
    syncWorkersForEconomy(team);
    const int incomeGain = resourceIncome(team) - previousIncome;
    const auto* base = team == PLAYER ? Base_red.get() : Base_blue.get();
    if (base != nullptr) {
        addFloatingText(sf::Vector2f(base->x * config::TileSize + config::TileSize, base->y * config::TileSize - 42.f),
                        "经济 " + std::to_string(level) + "  收入 +" + std::to_string(incomeGain),
                        team == PLAYER ? sf::Color(218, 255, 134) : sf::Color(149, 203, 255), 13);
    }
    logEvent(std::string(team == PLAYER ? "player" : "ai") + " economy level " + std::to_string(level));
    return true;
}

void Game::awardKillBounty(int receiverTeam, int defeatedUnitName, GridCell point, float delay)
{
    const int cost = unitCost(defeatedUnitName);
    if (cost <= 0) {
        return;
    }
    const int bounty = std::max(config::KillBountyMin,
        static_cast<int>(std::round(static_cast<float>(cost * config::KillBountyPercent) / 100.f)));
    commandPool(*this, receiverTeam) = std::min(config::MaxCommand, commandPool(*this, receiverTeam) + bounty);
    addFloatingText(sf::Vector2f(point.x * config::TileSize + config::TileSize / 2.f, point.y * config::TileSize - 22.f),
                    "+" + std::to_string(bounty) + " 指挥点",
                    receiverTeam == PLAYER ? sf::Color(255, 226, 112) : sf::Color(145, 196, 255), 12, delay);
    logEvent(std::string(receiverTeam == PLAYER ? "player" : "ai")
        + " bounty +" + std::to_string(bounty) + " unit=" + std::to_string(defeatedUnitName));
}

void Game::applyCommandZonePressure(int attackingTeam)
{
    Headquarters* targetBase = attackingTeam == PLAYER ? Base_blue.get() : Base_red.get();
    if (targetBase == nullptr || targetBase->Health <= 0) {
        return;
    }

    // Measure from the middle of the 2x2 footprint, not the upper-left tile.
    const int pressure = unitsInCommandZone(attackingTeam);
    if (pressure <= 0) {
        return;
    }

    int damage = std::min(config::CommandZoneDamageCap,
        static_cast<int>(std::round(static_cast<float>(pressure * config::CommandZoneDamagePerUnit)
            * structureDamageEscalation())));
    const int defendingTeam = attackingTeam == PLAYER ? AI : PLAYER;
    if (baseShieldSecondsForTeam(defendingTeam) > 0.f) {
        damage = std::max(1, static_cast<int>(std::round(
            static_cast<float>(damage) * config::EmergencyShieldDamageMultiplier)));
    }
    targetBase->Health -= damage;
    addFloatingText(unitCenter(*targetBase) - sf::Vector2f(0, 50), "围攻 -" + std::to_string(damage),
                    sf::Color(255, 212, 119), 15);
}

void Game::addTurnIncome(int team)
{
    const int income = resourceIncome(team);
    int& command = commandPool(*this, team);
    command = std::min(config::MaxCommand, command + income);
}
