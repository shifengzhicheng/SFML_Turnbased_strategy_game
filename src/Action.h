#pragma once
#include <SFML/Graphics/Color.hpp>

class Unit;
class MoveableUnit;
class Game;

// Resolves attacks against a unit or the nearest cell of a headquarters.
class Attacker
{
    Game* mygame;

public:
    int damage = 0;
    Attacker(Game* game, int baseDamage)
        : mygame(game), damage(baseDamage)
    {
    }
    void Attack(MoveableUnit* me, Unit* u);
    bool isInMyAttackRange(MoveableUnit*, Unit*);
};
