#include "Game.h"
#include "GameInternal.h"
#include "UnitDefinition.h"
#include "PerkMechanics.h"
#include "UnitStatsResolver.h"
#include "UnitUpgradeDefinition.h"

#include <algorithm>

using namespace game_internal;

namespace
{
    const std::array<int, perk::Count>& perkLevelsForTeam(const Game& game, int team)
    {
        return team == PLAYER ? game.playerPerkLevels : game.aiPerkLevels;
    }

    const UnitMasteryState& masteryForTeam(const Game& game, int team)
    {
        return team == PLAYER ? game.playerMastery : game.aiMastery;
    }

    TeamStatContext statContextForTeam(const Game& game, int team)
    {
        return TeamStatContext{
            team == PLAYER ? game.playerUpgradeLevel : game.aiUpgradeLevel,
            &masteryForTeam(game, team),
            &perkLevelsForTeam(game, team)
        };
    }

    UnitComputedStats resolvedStatsForTeam(const Game& game, int team, int unitName)
    {
        return resolveUnitStats(unitDefinition(unitName), statContextForTeam(game, team));
    }

    bool baseCounter(int attacker, int defender)
    {
        return (attacker == UName::SHOOTER && defender == UName::INFANTRY)
            || (attacker == UName::INFANTRY && defender == UName::CAVALRY)
            || (attacker == UName::CAVALRY && (defender == UName::SHOOTER || defender == UName::SIEGE));
    }
}

int Game::buildingCap(int team, int type) const
{
    const int tech = team == PLAYER ? playerUpgradeLevel : aiUpgradeLevel;
    const int economy = economyLevelForTeam(team);
    if (type == building::Barracks) {
        return std::min(config::BarracksCap, config::BarracksBaseCap + tech / 4 + economy / 2);
    }
    if (type == building::DefenseTower) {
        return std::min(config::TowerCap,
                        config::TowerBaseCap + tech / 4 + economy / 3 + perkLevel(team, perk::TowerCraft) / 2);
    }
    return 0;
}

float Game::damageMultiplier(int team) const
{
    const int level = team == PLAYER ? playerUpgradeLevel : aiUpgradeLevel;
    return 1.f + static_cast<float>(level) * config::TechDamageBonus;
}

float Game::unitDamageMultiplier(int team, int unitName) const
{
    if (!isTrainableUnit(unitName)) {
        return damageMultiplier(team);
    }
    return resolvedStatsForTeam(*this, team, unitName).damageMultiplier;
}

int Game::unitMaxHealth(int team, int unitName) const
{
    return resolvedStatsForTeam(*this, team, unitName).maxHealth;
}

float Game::unitHealthMultiplier(int team, int unitName) const
{
    if (!isTrainableUnit(unitName)) {
        return 1.f;
    }
    return resolvedStatsForTeam(*this, team, unitName).healthMultiplier;
}

float Game::unitBuildingDamageMultiplier(int team, int unitName) const
{
    if (!isTrainableUnit(unitName)) {
        return 1.f;
    }
    return resolvedStatsForTeam(*this, team, unitName).buildingDamageMultiplier;
}

float Game::unitDamageTakenMultiplier(int team, int unitName) const
{
    if (!isTrainableUnit(unitName)) {
        return 1.f;
    }
    return unitMechanicsFor(unitName, perkLevelsForTeam(*this, team)).damageTakenMultiplier;
}

float Game::cavalryChargeDamageMultiplier(int team) const
{
    return unitMechanicsFor(UName::CAVALRY, perkLevelsForTeam(*this, team)).chargeDamageMultiplier;
}

int Game::unitAttackRange(int team, int unitName) const
{
    if (!isTrainableUnit(unitName)) {
        return 1;
    }
    return resolvedStatsForTeam(*this, team, unitName).attackRange;
}

int Game::unitMasteryLevel(int team, int unitName) const
{
    if (!isTrainableUnit(unitName)) {
        return 0;
    }
    return ::unitMasteryLevel(masteryForTeam(*this, team), unitName);
}

int Game::unitMasteryUpgradeCost(int team, int unitName) const
{
    if (!isTrainableUnit(unitName)) {
        return 0;
    }
    return ::unitMasteryUpgradeCost(unitName, unitMasteryLevel(team, unitName));
}

bool Game::canUpgradeUnitMastery(int team, int unitName) const
{
    const int cost = unitMasteryUpgradeCost(team, unitName);
    return cost > 0 && isUnitUnlocked(team, unitName) && commandForTeam(team) >= cost;
}

bool Game::counterApplies(int attackerTeam, int attackerUnitName, int defenderTeam, int defenderUnitName) const
{
    if (!baseCounter(attackerUnitName, defenderUnitName)) {
        return false;
    }
    if (defenderUnitName == UName::CAVALRY) {
        const UnitMechanics cavalry = unitMechanicsFor(UName::CAVALRY, perkLevelsForTeam(*this, defenderTeam));
        if (cavalry.ignoresInfantryCounter && attackerUnitName == UName::INFANTRY) {
            return false;
        }
    }
    if (defenderUnitName == UName::INFANTRY) {
        const UnitMechanics infantry = unitMechanicsFor(UName::INFANTRY, perkLevelsForTeam(*this, defenderTeam));
        if (infantry.ignoresShooterCounter && attackerUnitName == UName::SHOOTER) {
            return false;
        }
    }
    (void)attackerTeam;
    return true;
}

int Game::additionalAttackTargets(int team, int unitName) const
{
    return unitMechanicsFor(unitName, perkLevelsForTeam(*this, team)).additionalAttackTargets;
}

float Game::additionalTargetDamageMultiplier(int team, int unitName) const
{
    return unitMechanicsFor(unitName, perkLevelsForTeam(*this, team)).additionalTargetDamageMultiplier;
}

bool Game::unitTauntsNearbyEnemies(int team, int unitName) const
{
    return unitMechanicsFor(unitName, perkLevelsForTeam(*this, team)).tauntsNearbyEnemies;
}

float Game::siegeDamageTakenMultiplier(int team, int unitName) const
{
    return unitMechanicsFor(unitName, perkLevelsForTeam(*this, team)).siegeDamageTakenMultiplier;
}

float Game::baseDamageTakenMultiplier(int attackerUnitName, int defenderTeam) const
{
    float shield = 1.f;
    if (gameTimeSeconds < config::BaseProtectionEarlyEnd) {
        shield = config::BaseProtectionEarlyMultiplier;
    }
    else if (gameTimeSeconds < config::BaseProtectionMidEnd) {
        shield = config::BaseProtectionMidMultiplier;
    }
    else if (gameTimeSeconds < config::BaseProtectionLateEnd) {
        shield = config::BaseProtectionLateMultiplier;
    }

    // Siege engines and heavy guards pierce part of the early HQ protection.
    if (attackerUnitName == UName::SIEGE) {
        shield += 0.18f;
    }
    else if (attackerUnitName == UName::GUARDIAN) {
        shield += 0.08f;
    }
    if (baseShieldSecondsForTeam(defenderTeam) > 0.f) {
        shield *= config::EmergencyShieldDamageMultiplier;
    }
    return std::clamp(shield * structureDamageEscalation(), 0.25f, config::EscalationDamageCap);
}

float Game::structureDamageEscalation() const
{
    if (gameTimeSeconds <= escalationStartSeconds()) {
        return 1.f;
    }
    const float overtimeMinutes = (gameTimeSeconds - escalationStartSeconds()) / 60.f;
    return std::min(config::EscalationDamageCap,
                    1.f + overtimeMinutes * config::EscalationDamagePerMinute);
}

bool Game::finalAssaultActive() const
{
    return gameTimeSeconds >= finalAssaultStartSeconds();
}

float Game::escalationStartSeconds() const
{
    return quickMatch ? 180.f : config::EscalationStartSeconds;
}

float Game::finalAssaultStartSeconds() const
{
    return quickMatch ? 300.f : config::FinalAssaultStartSeconds;
}

float Game::finalAssaultMoveStepMultiplier() const
{
    return finalAssaultActive() ? config::FinalAssaultMoveStepMultiplier : 1.f;
}

float Game::finalAssaultAttackCooldownMultiplier() const
{
    return finalAssaultActive() ? config::FinalAssaultAttackCooldownMultiplier : 1.f;
}

float Game::baseShieldSecondsForTeam(int team) const
{
    return team == PLAYER ? playerBaseShieldTimer : aiBaseShieldTimer;
}

float Game::teamTrainTimeMultiplier(int team) const
{
    const float logistics = static_cast<float>(perkLevel(team, perk::Logistics)) * config::LogisticsTrainTimeReduction;
    return std::clamp(1.f - logistics, config::LogisticsTrainTimeFloor, 1.f);
}

float Game::miningIncomeMultiplier(int team) const
{
    return 1.f + static_cast<float>(perkLevel(team, perk::Mining)) * config::MiningIncomeBonus;
}

int Game::defenseTowerRange(int team) const
{
    (void)team;
    return config::DefenseTowerRange;
}

int Game::unitCost(int name) const
{
    if (const UnitDefinition* definition = findUnitDefinition(name)) {
        return definition->commandCost;
    }
    return 0;
}

bool Game::isUnitUnlocked(int team, int name) const
{
    const UnitDefinition* definition = findUnitDefinition(name);
    if (!definition) {
        return false;
    }

    const int economy = economyLevelForTeam(team);
    const int barracks = completedBuildingCount(team, building::Barracks);
    const int upgrade = team == PLAYER ? playerUpgradeLevel : aiUpgradeLevel;
    if (barracks < definition->requiredBarracks) {
        return false;
    }
    if (definition->unlockByEconomyOrTech) {
        return economy >= definition->requiredEconomyLevel || upgrade >= definition->requiredTechLevel;
    }
    return economy >= definition->requiredEconomyLevel && upgrade >= definition->requiredTechLevel;
}

int Game::commandForTeam(int team) const
{
    return team == PLAYER ? playerCommand : aiCommand;
}

bool Game::hasUnitCapacity(int team) const
{
    return team == PLAYER ? playerUnits.size() < config::MaxUnits : enemyUnits.size() < config::MaxUnits;
}
