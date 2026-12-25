#include "Game.h"
#include "UnitDefinition.h"
#include <algorithm>
#include <cmath>

Headquarters::Headquarters(int column, int row, int team, Game* game)
    : Unit(team, column, row, game)
{
    Health = config::BaseHealth;
}

MoveableUnit::MoveableUnit(int team, int column, int row, Game* game, const UnitDefinition& definition)
    : Unit(team, column, row, game),
      maximumHealth(definition.maxHealth),
      attackmethod(game, definition.attackDamage),
      previousCell(column, row)
{
    Health = maximumHealth;
    unitName = definition.unitName;
}

void MoveableUnit::move(GridCell p)
{
    if (!mygame->canUnitStepInto(*this, p)) {
        mypath.clear();
        return;
    }
    if (x == p.x && y == p.y) return;
    previousCell = {x, y};
    lastMoveTime = mygame->gameTimeSeconds;
    strideSeconds = realtimeMoveStepSeconds();
    x = p.x;
    y = p.y;
    stationarySeconds = 0.f;
    tilesMovedSinceAttack = std::min(20, tilesMovedSinceAttack + 1);
}

int MoveableUnit::myAttackRange() const
{
    return mygame->unitAttackRange(myteam, unitName);
}

void MoveableUnit::refreshMaxHealth()
{
    // Recompute from the unit definition so rounding cannot compound over upgrades.
    const int before = maximumHealth;
    maximumHealth = mygame->unitMaxHealth(myteam, unitName);
    if (Health > 0)
        Health = std::clamp(static_cast<int>(std::round(Health * float(maximumHealth) / before)), 1, maximumHealth);
}

float MoveableUnit::realtimeMoveStepSeconds() const
{
    return unitDefinition(unitName).moveStepSeconds * mygame->finalAssaultMoveStepMultiplier()
        * (mygame->isSurgeActive(myteam, laneIndex) ? strategy::SurgeMoveSecondsMultiplier : 1.f);
}

float MoveableUnit::realtimeAttackCooldownSeconds() const
{
    return unitDefinition(unitName).attackCooldownSeconds
        * mygame->finalAssaultAttackCooldownMultiplier()
        * (mygame->isSurgeActive(myteam, laneIndex) ? strategy::SurgeAttackSecondsMultiplier : 1.f);
}

void MoveableUnit::rememberAttacker(const MoveableUnit& attacker)
{
    if (attacker.myteam == myteam || attacker.Health <= 0 || attacker.entityId == 0) {
        return;
    }
    aggroTargetId = attacker.entityId;
    aggroSeconds = config::AggroMemorySeconds;
}

void MoveableUnit::clearAggro()
{
    aggroTargetId = 0;
    aggroSeconds = 0.f;
}

bool MoveableUnit::canAutoAttack(Unit* target)
{
    return target != nullptr && attackmethod.isInMyAttackRange(this, target);
}

void MoveableUnit::autoAttack(Unit* target)
{
    if (target != nullptr) {
        attackmethod.Attack(this, target);
    }
}
