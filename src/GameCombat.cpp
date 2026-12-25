#include "Game.h"
#include "GameInternal.h"
#include "LaneGeometry.h"
#include "PerkMechanics.h"

#include <algorithm>
#include <cmath>
#include <limits>

using namespace game_internal;

void Game::updateDefenseTowers(float dt)
{
    for (auto& building : buildings) {
        if (!building.complete || building.type != building::DefenseTower) {
            continue;
        }
        const int range = defenseTowerRange(building.team);
        const int rangeSquared = range * range;
        const TowerMechanics towerMechanics = towerMechanicsFor(building.team == PLAYER ? playerPerkLevels : aiPerkLevels);

        building.attackTimer += dt;
        if (building.attackTimer < realtime::DefenseTowerAttackCooldown) {
            continue;
        }

        Unit* target = nullptr;
        int bestScore = std::numeric_limits<int>::max();
        auto considerTarget = [&](Unit* candidate) {
            if (candidate == nullptr || candidate->Health <= 0 || candidate->myteam == building.team) {
                return;
            }
            const int dist = distanceSquared(building.point, GridCell(candidate->x, candidate->y));
            if (dist > rangeSquared) {
                return;
            }
            if (!hasLineOfSightForTower(building.point, GridCell(candidate->x, candidate->y), building.team)) {
                return;
            }
            int score = dist * 10;
            if (candidate->unitName == UName::SIEGE) {
                score -= towerMechanics.prioritizesSiege ? 420 : 260;
            }
            if (candidate->unitName == UName::CAVALRY) {
                score -= 80;
            }
            if (score < bestScore) {
                bestScore = score;
                target = candidate;
            }
        };

        if (building.team == PLAYER) {
            for (auto& enemy : enemyUnits) {
                considerTarget(enemy.get());
            }
        }
        else {
            for (auto& playerUnit : playerUnits) {
                considerTarget(playerUnit.get());
            }
        }

        if (target == nullptr) {
            continue;
        }

        building.attackTimer = 0.f;
        const float towerMultiplier = damageMultiplier(building.team);
        const int flatDamage = std::max(1, static_cast<int>(std::round(static_cast<float>(config::DefenseTowerDamage) * towerMultiplier)));
        const int splashDamage = std::max(0, towerMechanics.splashDamage);
        const int damage = flatDamage + splashDamage;
        target->Health -= damage;

        const sf::Vector2f towerCenter(
            building.point.x * config::TileSize + config::TileSize / 2.f,
            building.point.y * config::TileSize + config::TileSize / 2.f);
        const auto color = building.team == PLAYER ? sf::Color(255, 211, 84) : sf::Color(118, 178, 255);
        const float delay = effects.beam(gameTimeSeconds, towerCenter, *target, color, damage);
        addFloatingText(unitCenter(*target) + sf::Vector2f(0.f, -48.f),
                        "-" + std::to_string(damage), sf::Color(255, 218, 112), 13, delay);

        if (splashDamage > 0 && towerMechanics.splashRadius > 0) {
            const GridCell impact(target->x, target->y);
            const int splashRadiusSquared = towerMechanics.splashRadius * towerMechanics.splashRadius;
            auto applySplash = [&](MoveableUnit& candidate) {
                if (&candidate == target || candidate.Health <= 0 || candidate.myteam == building.team) {
                    return;
                }
                if (distanceSquared(impact, GridCell(candidate.x, candidate.y)) > splashRadiusSquared) {
                    return;
                }
                candidate.Health -= splashDamage;
                effects.beam(gameTimeSeconds, towerCenter, candidate, color, splashDamage, true);
                addFloatingText(unitCenter(candidate) + sf::Vector2f(0.f, -46.f),
                                "-" + std::to_string(splashDamage), sf::Color(255, 195, 110), 11, delay);
            };
            auto& victims = building.team == PLAYER ? enemyUnits : playerUnits;
            for (auto& victim : victims) {
                applySplash(*victim);
            }
        }
    }
}

void Game::updateBaseDefenses(float dt)
{
    const auto fireFromBase = [this, dt](Headquarters* base, int team, float& timer) {
        if (base == nullptr || base->Health <= 0) {
            return;
        }

        timer += dt;
        const float cooldown = realtime::DefenseTowerAttackCooldown * 0.86f;
        if (timer < cooldown) {
            return;
        }

        Unit* target = nullptr;
        int bestScore = std::numeric_limits<int>::max();
        const GridCell basePoint(base->x, base->y);
        const int rangeSquared = config::BaseDefenseRange * config::BaseDefenseRange;
        auto considerTarget = [&](Unit* candidate) {
            if (candidate == nullptr || candidate->Health <= 0 || candidate->myteam == team) {
                return;
            }
            const int score = distanceSquared(basePoint, GridCell(candidate->x, candidate->y));
            if (score <= rangeSquared && score < bestScore) {
                bestScore = score;
                target = candidate;
            }
        };

        if (team == PLAYER) {
            for (auto& enemy : enemyUnits) {
                considerTarget(enemy.get());
            }
        }
        else {
            for (auto& playerUnit : playerUnits) {
                considerTarget(playerUnit.get());
            }
        }
        if (target == nullptr) {
            return;
        }

        // A modest HQ laser prevents early cavalry blobs from deleting the
        // player's whole production line, while siege pushes still break bases.
        timer = 0.f;
        const int damage = std::max(1, static_cast<int>(std::round(
            static_cast<float>(config::BaseDefenseDamage) * damageMultiplier(team))));
        target->Health -= damage;
        const sf::Vector2f origin(base->x * config::TileSize + config::TileSize, base->y * config::TileSize + config::TileSize);
        effects.beam(gameTimeSeconds, origin, *target,
                     team == PLAYER ? sf::Color(255, 231, 142) : sf::Color(126, 184, 255), damage);
    };

    fireFromBase(Base_red.get(), PLAYER, playerBaseAttackTimer);
    fireFromBase(Base_blue.get(), AI, aiBaseAttackTimer);
}

Building* Game::chooseBuildingTarget(MoveableUnit& unit)
{
    if (finalAssaultActive()) {
        return nullptr;
    }

    Building* best = nullptr;
    int bestScore = std::numeric_limits<int>::max();
    const GridCell current(unit.x, unit.y);
    const int safeLane = std::clamp(unit.laneIndex, 0, lane::Count - 1);
    const int mapH = config::MapTilesY;
    const int mapW = config::MapTilesX;
    const int centerY = mapH / 2;
    const bool deepInEnemyTerritory = unit.myteam == PLAYER
        ? current.x >= mapW * 3 / 5
        : current.x <= mapW * 2 / 5;
    const GridCell enemyBase = unit.myteam == PLAYER ? Blue_baseP : Red_baseP;
    if (gameTimeSeconds >= escalationStartSeconds()
        && distanceSquared(current, enemyBase)
            <= config::OvertimeHQAssaultRadius * config::OvertimeHQAssaultRadius) {
        return nullptr;
    }
    const GridCell laneEntry = laneRallyPoint(unit.myteam, safeLane, lane_geometry::RallyStageCount - 1);

    for (auto& building : buildings) {
        if (building.team == unit.myteam || building.health <= 0 || !building.complete) {
            continue;
        }
        if (deepInEnemyTerritory && building.laneIndex != safeLane) {
            // A lane breach must expose the HQ. Chasing surviving structures
            // across the whole map erased the natural value of split pressure.
            continue;
        }

        int priority = 420;
        if (building.type == building::DefenseTower) {
            priority = 0;
        }
        else if (building.type == building::Barracks) {
            priority = 220;
        }

        const bool topSide = building.point.y < centerY - 1;
        const bool botSide = building.point.y > centerY + 1;
        const bool sameSide = (safeLane == lane::Top && topSide) || (safeLane == lane::Bot && botSide);
        const bool wrongSide = (safeLane == lane::Top && botSide) || (safeLane == lane::Bot && topSide);

        if (safeLane != lane::Mid) {
            // Side-lane armies should raid what their path actually exposes:
            // same-side towers and barracks. This makes flanks split defenses
            // through map space instead of artificial multi-lane stat bonuses.
            if (sameSide && building.type == building::Barracks) {
                priority -= 190;
            }
            if (sameSide && building.type == building::DefenseTower) {
                priority -= 50;
            }
            if (!sameSide) {
                priority += 220;
            }
            if (wrongSide) {
                priority += 220;
            }
        }
        else {
            priority += std::abs(building.point.y - centerY) * 14;
        }

        const int lanePenalty = std::abs(building.point.y - laneEntry.y) * (safeLane == lane::Mid ? 8 : 18);
        const GridCell standPoint = findAttackStandPoint(unit, building);
        const bool clearStand = standPoint.x >= 0
            && distanceSquared(standPoint, building.point) <= unit.myAttackRange() * unit.myAttackRange()
            && hasLineOfSight(standPoint, building.point);
        const int standPenalty = clearStand ? distanceSquared(current, standPoint) : distanceSquared(current, building.point) + 260;
        const int score = priority + lanePenalty + standPenalty;
        if (score < bestScore) {
            bestScore = score;
            best = &building;
        }
    }
    return best;
}

GridCell Game::chooseStrategicRallyPoint(MoveableUnit& unit)
{
    const GridCell current(unit.x, unit.y);
    const int mapW = config::MapTilesX;
    const int enemyTeam = unit.myteam == PLAYER ? AI : PLAYER;
    const bool enemyProductionBroken = gameTimeSeconds > 420.f
        && completedBuildingCount(enemyTeam, building::Barracks) == 0
        && completedBuildingCount(enemyTeam, building::DefenseTower) == 0;
    const bool onEnemyHalf = unit.myteam == PLAYER ? current.x > mapW / 2 : current.x < mapW / 2;
    if (!finalAssaultActive() && guardRelay[unit.myteam][unit.laneIndex] && unit.nextRallyStage >= 2) {
        const GridCell relay = laneRelays[unit.laneIndex].point;
        const int radius = strategy::CaptureRadiusTiles;
        return distanceSquared(current, relay) <= radius * radius ? current : relay;
    }
    if (enemyProductionBroken && onEnemyHalf) {
        unit.nextRallyStage = 3;
        return GridCell(-1, -1);
    }

    if (finalAssaultActive()) {
        // Preserve each lane's final approach, but skip home-side waypoints so
        // newly trained heavy units can still reach the HQ before sudden death
        // becomes another prolonged production cycle.
        unit.nextRallyStage = std::max(unit.nextRallyStage, lane_geometry::RallyStageCount - 1);
    }

    // Rally progress is one-way per unit. Early lane gates require both forward
    // progress and lane alignment so fresh units do not skip the Top/Bot exit
    // anchor just because their barracks spawned slightly ahead of it. The
    // final gate stays x-based: once a unit has crossed the enemy-side anchor,
    // it should commit to the base instead of walking backward after a detour.
    while (unit.nextRallyStage < lane_geometry::RallyStageCount) {
        const int stage = unit.nextRallyStage;
        const GridCell laneGoal = laneRallyPoint(unit.myteam, unit.laneIndex, stage);
        if (stage == 2 && !finalAssaultActive() &&
            laneRelays[unit.laneIndex].state.owner != unit.myteam) {
            const int radius = strategy::CaptureRadiusTiles;
            return distanceSquared(current, laneGoal) <= radius * radius ? current : laneGoal;
        }
        const bool finalStage = stage == lane_geometry::RallyStageCount - 1;
        const bool crossedStage = unit.myteam == PLAYER
            ? current.x >= laneGoal.x - 1
            : current.x <= laneGoal.x + 1;
        const bool alignedWithGate = std::abs(current.y - laneGoal.y) <= (stage == 0 ? 4 : 3);
        const bool passedStage = crossedStage && (finalStage || alignedWithGate);
        if (nearPoint(current, laneGoal, finalStage ? 2 : 3) || passedStage) {
            ++unit.nextRallyStage;
            continue;
        }
        if (isCellWalkableForUnit(laneGoal.x, laneGoal.y)) {
            return laneGoal;
        }
        ++unit.nextRallyStage;
    }

    return GridCell(-1, -1);
}

bool Game::canAttackBuilding(const MoveableUnit& unit, const Building& building) const
{
    if (building.team == unit.myteam || building.health <= 0 || !building.complete) {
        return false;
    }
    const int range = std::max(1, unit.myAttackRange());
    const GridCell unitPoint(unit.x, unit.y);
    return distanceSquared(unitPoint, building.point) <= range * range
        && hasLineOfSight(unitPoint, building.point);
}

void Game::autoAttackBuilding(MoveableUnit& unit, Building& building)
{
    if (!canAttackBuilding(unit, building)) {
        return;
    }

    float typeFactor = 1.f;
    if (unit.unitName == UName::CAVALRY) {
        typeFactor = 1.15f;
    }
    else if (unit.unitName == UName::SHOOTER) {
        typeFactor = 0.82f;
    }
    else if (unit.unitName == UName::SIEGE) {
        typeFactor = 2.50f * unitBuildingDamageMultiplier(unit.myteam, unit.unitName);
    }
    else if (unit.unitName == UName::GUARDIAN) {
        typeFactor = 1.24f;
    }
    const int damage = std::max(1, static_cast<int>(std::round(static_cast<float>(unit.myattack())
        * unitDamageMultiplier(unit.myteam, unit.unitName) * surgeDamageMultiplier(unit.myteam, unit.laneIndex)
        * config::BuildingDamageFactor
        * typeFactor * structureDamageEscalation())));
    building.health -= damage;

    const sf::Vector2f origin(building.point.x * config::TileSize + config::TileSize / 2.f, building.point.y * config::TileSize + config::TileSize / 2.f);
    const auto color = unit.myteam == PLAYER ? sf::Color(255, 211, 84) : sf::Color(118, 178, 255);
    const float delay = effects.strike(gameTimeSeconds, unit, origin, color, damage);
    addFloatingText(origin + sf::Vector2f(0.f, -46.f), "-" + std::to_string(damage), sf::Color(255, 218, 112), 12, delay);
}
