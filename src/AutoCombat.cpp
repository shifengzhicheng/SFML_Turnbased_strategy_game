#include "AutoCombat.h"

#include "AllUnit.h"
#include "CombatBehavior.h"
#include "Game.h"
#include "RealtimeConfig.h"
#include "UnitGeometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace
{
    enum class TargetScope
    {
        Nearby,
        Global
    };

    int distanceSquared(GridCell a, GridCell b)
    {
        const int dx = a.x - b.x;
        const int dy = a.y - b.y;
        return dx * dx + dy * dy;
    }

    bool samePoint(GridCell a, GridCell b)
    {
        return a.x == b.x && a.y == b.y;
    }

    bool isAdjacentCardinalStep(GridCell a, GridCell b)
    {
        return std::abs(a.x - b.x) + std::abs(a.y - b.y) == 1;
    }

    int distanceSquared(const Unit& a, const Unit& b)
    {
        return distanceSquared(GridCell(a.x, a.y), GridCell(b.x, b.y));
    }

    int seekRangeForUnit(const MoveableUnit& unit)
    {
        switch (unit.unitName) {
        case UName::SHOOTER:
            return config::ShooterSeekRange;
        case UName::CAVALRY:
            return config::CavalrySeekRange;
        case UName::SIEGE:
            return config::SiegeSeekRange;
        case UName::GUARDIAN:
            return config::GuardianSeekRange;
        case UName::INFANTRY:
        default:
            return config::InfantrySeekRange;
        }
    }

    bool isWithinSeekRange(MoveableUnit& unit, Unit* candidate)
    {
        if (candidate == nullptr) {
            return false;
        }
        const int seekRange = seekRangeForUnit(unit);
        return distanceSquared(unit, *candidate) <= seekRange * seekRange;
    }

    int targetScore(Game& game, MoveableUnit& unit, Unit* candidate)
    {
        int score = distanceSquared(unit, *candidate) + combatTargetBias(unit.unitName, candidate->unitName);
        if (game.unitTauntsNearbyEnemies(candidate->myteam, candidate->unitName)) {
            // Guardian taunt is a mechanism perk: nearby armies naturally snap
            // to the tank unless an aggro target is already forcing retaliation.
            score -= 80;
        }
        if (combatBehavior(unit.unitName).role == CombatRole::Guardian) {
            const auto& allies = unit.myteam == PLAYER ? game.playerUnits : game.enemyUnits;
            for (const auto& ally : allies) {
                if (ally.get() == &unit || (ally->unitName != UName::SHOOTER && ally->unitName != UName::SIEGE)) {
                    continue;
                }
                if (distanceSquared(GridCell(candidate->x, candidate->y), GridCell(ally->x, ally->y)) <= 9) {
                    score -= 45;
                    break;
                }
            }
        }
        return score;
    }

    Unit* betterTarget(Game& game, MoveableUnit& unit, Unit* current, Unit* candidate, TargetScope scope)
    {
        if (candidate == nullptr || candidate->Health <= 0 || candidate->myteam == unit.myteam) {
            return current;
        }
        if (scope == TargetScope::Nearby && !isWithinSeekRange(unit, candidate)) {
            return current;
        }
        if (current == nullptr) {
            return candidate;
        }

        const bool candidateInRange = unit.canAutoAttack(candidate);
        const bool currentInRange = unit.canAutoAttack(current);
        if (candidateInRange != currentInRange) {
            return candidateInRange ? candidate : current;
        }

        return targetScore(game, unit, candidate) < targetScore(game, unit, current) ? candidate : current;
    }

    Unit* chooseTarget(Game& game, MoveableUnit& unit, TargetScope scope)
    {
        if (unit.aggroSeconds > 0.f && unit.aggroTargetId != 0) {
            MoveableUnit* attacker = game.findMoveableUnitById(unit.aggroTargetId);
            if (attacker != nullptr && attacker->Health > 0 && attacker->myteam != unit.myteam) {
                return attacker;
            }
            unit.clearAggro();
        }

        Unit* best = nullptr;
        if (unit.myteam == PLAYER) {
            for (auto& enemy : game.enemyUnits) {
                best = betterTarget(game, unit, best, enemy.get(), scope);
            }
            best = betterTarget(game, unit, best, game.Base_blue.get(), scope);
        }
        else {
            for (auto& playerUnit : game.playerUnits) {
                best = betterTarget(game, unit, best, playerUnit.get(), scope);
            }
            best = betterTarget(game, unit, best, game.Base_red.get(), scope);
        }
        return best;
    }

    GridCell fallbackEnemyBase(Game& game, MoveableUnit& unit)
    {
        return unit.myteam == PLAYER ? game.Blue_baseP : game.Red_baseP;
    }

    Unit* enemyBaseTarget(Game& game, const MoveableUnit& unit)
    {
        return unit.myteam == PLAYER ? game.Base_blue.get() : game.Base_red.get();
    }

    GridCell chooseApproachPoint(Game& game, MoveableUnit& unit, Unit* target)
    {
        const GridCell targetPoint = target != nullptr ? GridCell(target->x, target->y) : fallbackEnemyBase(game, unit);
        if (target != nullptr && game.isCellWalkableForUnit(targetPoint.x, targetPoint.y)) {
            return targetPoint;
        }

        GridCell best = GridCell(unit.x, unit.y);
        int bestScore = std::numeric_limits<int>::max();
        const int footprintPadding = target != nullptr ? unit_geometry::footprintSize(*target) - 1 : 0;
        const int searchRadius = std::max(2, std::min(unit.myAttackRange() + footprintPadding, 12));
        for (int radius = 1; radius <= searchRadius; ++radius) {
            for (int y = targetPoint.y - radius; y <= targetPoint.y + radius; ++y) {
                for (int x = targetPoint.x - radius; x <= targetPoint.x + radius; ++x) {
                    if (!game.isCellWalkableForUnit(x, y)) {
                        continue;
                    }
                    if (target != nullptr && !unit_geometry::isInAttackRange(GridCell(x, y), *target, unit.myAttackRange())) {
                        continue;
                    }
                    if (target == nullptr && distanceSquared(GridCell(x, y), targetPoint) > unit.myAttackRange() * unit.myAttackRange()) {
                        continue;
                    }
                    const int score = distanceSquared(GridCell(unit.x, unit.y), GridCell(x, y));
                    if (score < bestScore) {
                        bestScore = score;
                        best = GridCell(x, y);
                    }
                }
            }
            if (bestScore != std::numeric_limits<int>::max()) {
                return best;
            }
        }
        return best;
    }

    void refreshPathIfNeeded(Game& game, MoveableUnit& unit, GridCell goal)
    {
        const bool sameGoal = unit.pendingPathGoal.x == goal.x && unit.pendingPathGoal.y == goal.y;
        if (sameGoal && unit.realtimePathTimer < realtime::PathRefreshSeconds && !unit.mypath.empty()) {
            return;
        }
        if (!game.isCellWalkableForUnit(goal.x, goal.y)) {
            return;
        }
        if (unit.pendingPathRequest != 0 && sameGoal) {
            return;
        }

        unit.realtimePathTimer = 0.f;
        // Drop stale steps as soon as the tactical anchor changes; otherwise a
        // unit can keep walking toward an old BOT-lane point and appear to pace.
        if (!sameGoal) {
            unit.mypath.clear();
        }
        game.requestPathForUnit(unit, goal);
    }

    bool tryMove(Game& game, MoveableUnit& unit, GridCell next)
    {
        if (!game.canUnitStepInto(unit, next)) {
            return false;
        }

        unit.UnitState = UState::MOVING;
        unit.move(next);
        return true;
    }

    GridCell chooseAlternateStep(Game& game, MoveableUnit& unit, GridCell goal)
    {
        const GridCell current(unit.x, unit.y);
        const int currentScore = distanceSquared(current, goal);
        const std::array<GridCell, 4> candidates = {{
            GridCell(current.x + 1, current.y),
            GridCell(current.x - 1, current.y),
            GridCell(current.x, current.y + 1),
            GridCell(current.x, current.y - 1),
        }};

        GridCell best(-1, -1);
        int bestScore = std::numeric_limits<int>::max();
        for (const GridCell candidate : candidates) {
            if (!game.canUnitStepInto(unit, candidate)) {
                continue;
            }

            const int score = distanceSquared(candidate, goal);
            if (score > currentScore + 2) {
                continue;
            }
            if (score < bestScore) {
                bestScore = score;
                best = candidate;
            }
        }
        return best;
    }

    GridCell chooseRetreatStep(Game& game, MoveableUnit& unit, const Unit& target)
    {
        const GridCell current(unit.x, unit.y);
        const GridCell threat(target.x, target.y);
        const std::array<GridCell, 4> candidates = {{
            GridCell(current.x + 1, current.y),
            GridCell(current.x - 1, current.y),
            GridCell(current.x, current.y + 1),
            GridCell(current.x, current.y - 1),
        }};

        GridCell best(-1, -1);
        int bestDistance = distanceSquared(current, threat);
        for (const GridCell candidate : candidates) {
            if (!game.canUnitStepInto(unit, candidate)) {
                continue;
            }
            const int candidateDistance = distanceSquared(candidate, threat);
            if (candidateDistance > bestDistance) {
                bestDistance = candidateDistance;
                best = candidate;
            }
        }
        return best;
    }

    void updateUnit(Game& game, MoveableUnit& unit, float dt)
    {
        if (unit.Health <= 0) {
            return;
        }

        unit.realtimeAttackTimer += dt;
        unit.realtimeMoveTimer += dt;
        unit.realtimePathTimer += dt;
        unit.stationarySeconds += dt;
        if (unit.aggroSeconds > 0.f) {
            unit.aggroSeconds = std::max(0.f, unit.aggroSeconds - dt);
            if (unit.aggroSeconds == 0.f) {
                unit.clearAggro();
            }
        }

        const CombatBehaviorDefinition& behavior = combatBehavior(unit.unitName);
        const bool finalAssault = game.finalAssaultActive();
        // Sudden death is a readable HQ race: both armies stop trading in the
        // midfield, while towers and each HQ still defend the final approach.
        Unit* target = finalAssault
            ? enemyBaseTarget(game, unit)
            : chooseTarget(game, unit, TargetScope::Nearby);
        const bool guarding = !finalAssault && game.guardRelay[unit.myteam][unit.laneIndex];
        if (guarding && target && !unit.canAutoAttack(target)) {
            const GridCell relay = game.laneRelays[unit.laneIndex].point;
            if (distanceSquared(relay, GridCell(target->x, target->y)) >
                strategy::CaptureRadiusTiles * strategy::CaptureRadiusTiles) target = nullptr;
        }
        Building* buildingTarget = guarding ? nullptr : game.chooseBuildingTarget(unit);
        if (game.gameTimeSeconds + 0.001f < unit.deploymentReadyTime && target == nullptr) {
            unit.UnitState = UState::UNITNORMAL;
            unit.realtimeMoveTimer = 0.f;
            unit.mypath.clear();
            unit.pendingPathRequest = 0;
            return;
        }
        const bool prioritizesBuilding = behavior.prioritizesStructures
            && buildingTarget != nullptr
            && unit.aggroSeconds <= 0.f;

        if (!prioritizesBuilding && target != nullptr && unit.canAutoAttack(target)) {
            unit.UnitState = UState::UNITNORMAL;
            unit.mypath.clear();
            unit.pendingPathRequest = 0;
            const bool deployed = unit.stationarySeconds >= behavior.deploymentSeconds;
            if (deployed && unit.realtimeAttackTimer >= unit.realtimeAttackCooldownSeconds()) {
                unit.realtimeAttackTimer = 0.f;
                unit.autoAttack(target);
            }

            const int preferredRange = std::max(1, behavior.preferredRange);
            const bool tooClose = distanceSquared(unit, *target) < preferredRange * preferredRange;
            if (behavior.kitesAtCloseRange && tooClose
                && unit.realtimeMoveTimer >= unit.realtimeMoveStepSeconds()) {
                const GridCell retreat = chooseRetreatStep(game, unit, *target);
                if (retreat.x >= 0) {
                    unit.realtimeMoveTimer -= unit.realtimeMoveStepSeconds();
                    tryMove(game, unit, retreat);
                }
                else {
                    unit.realtimeMoveTimer = std::min(unit.realtimeMoveTimer, unit.realtimeMoveStepSeconds());
                }
            }
            else {
                // Melee units should not bank movement while exchanging hits.
                unit.realtimeMoveTimer = 0.f;
            }
            return;
        }

        if (buildingTarget != nullptr && game.canAttackBuilding(unit, *buildingTarget)
            && (prioritizesBuilding || target == nullptr)) {
            unit.UnitState = UState::UNITNORMAL;
            unit.mypath.clear();
            unit.pendingPathRequest = 0;
            unit.realtimeMoveTimer = 0.f;
            const bool deployed = unit.stationarySeconds >= behavior.deploymentSeconds;
            if (deployed && unit.realtimeAttackTimer >= unit.realtimeAttackCooldownSeconds()) {
                unit.realtimeAttackTimer = 0.f;
                game.autoAttackBuilding(unit, *buildingTarget);
            }
            return;
        }

        if (unit.realtimeMoveTimer < unit.realtimeMoveStepSeconds()) {
            return;
        }
        unit.realtimeMoveTimer -= unit.realtimeMoveStepSeconds();

        if (prioritizesBuilding) {
            target = nullptr;
        }
        const GridCell rallyPoint = game.chooseStrategicRallyPoint(unit);
        if (target == nullptr && rallyPoint.x < 0) {
            target = chooseTarget(game, unit, TargetScope::Global);
        }
        const GridCell goal = rallyPoint.x >= 0
            ? (finalAssault ? rallyPoint : (target != nullptr ? chooseApproachPoint(game, unit, target) : rallyPoint))
            : (buildingTarget != nullptr ? game.findAttackStandPoint(unit, *buildingTarget) : chooseApproachPoint(game, unit, target));
        if (samePoint(goal, GridCell(unit.x, unit.y))) {
            unit.mypath.clear();
            unit.pendingPathRequest = 0;
            unit.UnitState = UState::UNITNORMAL;
            return;
        }
        refreshPathIfNeeded(game, unit, goal);
        const GridCell current(unit.x, unit.y);
        while (!unit.mypath.empty() && samePoint(unit.mypath.front(), current)) {
            unit.mypath.pop_front();
        }
        if (unit.mypath.empty()) {
            unit.UnitState = UState::UNITNORMAL;
            return;
        }

        const GridCell next = unit.mypath.front();
        if (!isAdjacentCardinalStep(current, next)) {
            unit.mypath.clear();
            unit.realtimePathTimer = realtime::PathRefreshSeconds;
            unit.UnitState = UState::UNITNORMAL;
            return;
        }
        unit.mypath.pop_front();
        if (tryMove(game, unit, next)) {
            return;
        }

        const GridCell alternate = chooseAlternateStep(game, unit, goal);
        if (alternate.x >= 0 && tryMove(game, unit, alternate)) {
            // The previous path became invalid because terrain/buildings
            // changed. Step aside once, then force a fresh path next tick.
            unit.mypath.clear();
            unit.realtimePathTimer = realtime::PathRefreshSeconds;
        }
        else {
            unit.mypath.clear();
            unit.realtimePathTimer = realtime::PathRefreshSeconds;
        }
    }
}

namespace realtime
{
    void updateAutoCombat(Game& game, float dt)
    {
        for (auto& unit : game.playerUnits) {
            updateUnit(game, *unit, dt);
        }
        for (auto& unit : game.enemyUnits) {
            updateUnit(game, *unit, dt);
        }
    }
}
