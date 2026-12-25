#pragma once

#include "Action.h"
#include "GridCell.h"
#include <SFML/System/Vector2.hpp>
#include <deque>
#include <memory>

class Game;
struct UnitDefinition;

namespace UState { enum UnitState { UNITNORMAL, MOVING }; }
namespace UName { enum UnitName { SHOOTER, INFANTRY, CAVALRY, SIEGE, GUARDIAN, BASE }; }

// A unit has no GPU resources. The renderer samples its animation at simulation time.
class Unit
{
protected:
    Game* mygame;

public:
    Unit(int team, int column, int row, Game* game)
        : mygame(game), x(column), y(row), myteam(team) {}
    virtual ~Unit() = default;
    int UnitState = UState::UNITNORMAL;
    int x, y, myteam;
    int Health = 0;
    int entityId = 0;
    int unitName = UName::BASE;
    sf::Color flashColor = sf::Color::White;
    float flashEnd = 0.f;
    void playFlash(sf::Color color, float seconds);
};

class MoveableUnit : public Unit
{
    int maximumHealth;
    Attacker attackmethod;

public:
    MoveableUnit(int team, int column, int row, Game* game, const UnitDefinition& definition);
    int laneIndex = 1;
    float realtimeMoveTimer = 0.f;
    float realtimeAttackTimer = 0.f;
    float realtimePathTimer = 0.f;
    int pendingPathRequest = 0;
    GridCell pendingPathGoal;
    int nextRallyStage = 0;
    int aggroTargetId = 0;
    float aggroSeconds = 0.f;
    float stationarySeconds = 0.f;
    int tilesMovedSinceAttack = 0;
    float deploymentReadyTime = 0.f;
    GridCell previousCell;
    float lastMoveTime = -1.f;
    float strideSeconds = 0.f;
    std::deque<GridCell> mypath;

    bool isdead() const { return Health <= 0; }
    void move(GridCell p);
    int myattack() const { return attackmethod.damage; }
    int maxHealth() const { return maximumHealth; }
    int myAttackRange() const;
    void refreshMaxHealth();
    float realtimeMoveStepSeconds() const;
    float realtimeAttackCooldownSeconds() const;
    void rememberAttacker(const MoveableUnit& attacker);
    void clearAggro();
    bool canAutoAttack(Unit* target);
    void autoAttack(Unit* target);
};

class Headquarters : public Unit
{
public:
    Headquarters(int column, int row, int team, Game* game);
};
