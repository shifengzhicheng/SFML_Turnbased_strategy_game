#include "AllUnit.h"
#include "Action.h"
#include "Config.h"
#include "Game.h"
#include "GameGeometry.h"
#include "UnitGeometry.h"
#include "UnitDefinition.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace
{
    struct DamageResult
    {
        int amount = 0;
        bool counter = false;
        bool resisted = false;
    };

    DamageResult calculateDamage(Game& game, MoveableUnit* attacker, Unit* defender, int baseDamage)
    {
        DamageResult result;
        result.amount = baseDamage;
        if (!isTrainableUnit(attacker->unitName) || !isTrainableUnit(defender->unitName)) {
            return result;
        }

        // The readable counter web stays small: core units form a triangle,
        // cavalry dives siege, and guardians remain the late-game tank rather
        // than being invalidated by siege splash.
        if (attacker->unitName == UName::SIEGE && defender->unitName == UName::GUARDIAN) {
            result.amount = static_cast<int>(std::round(static_cast<float>(baseDamage)
                * config::GuardianSiegeDamageMultiplier
                * game.siegeDamageTakenMultiplier(defender->myteam, defender->unitName)));
            result.resisted = true;
        }
        else if (game.counterApplies(attacker->myteam, attacker->unitName, defender->myteam, defender->unitName)) {
            result.amount = static_cast<int>(std::round(static_cast<float>(baseDamage) * config::CounterDamageMultiplier));
            result.counter = true;
        }
        else if (game.counterApplies(defender->myteam, defender->unitName, attacker->myteam, attacker->unitName)) {
            result.amount = static_cast<int>(std::round(static_cast<float>(baseDamage) * config::CounteredDamageMultiplier));
            result.resisted = true;
        }
        result.amount = static_cast<int>(std::round(static_cast<float>(result.amount)
            * game.unitDamageTakenMultiplier(defender->myteam, defender->unitName)));
        result.amount = std::max(1, result.amount);
        return result;
    }

    sf::Color attackEffectColor(int unitName, const DamageResult& damageResult, bool secondary)
    {
        if (secondary) {
            return sf::Color(255, 166, 94, 230);
        }
        if (damageResult.counter) {
            return sf::Color(255, 206, 65, 255);
        }
        if (damageResult.resisted) {
            return sf::Color(113, 176, 255, 255);
        }
        switch (unitName) {
        case UName::SHOOTER:
            return sf::Color(255, 236, 152, 255);
        case UName::CAVALRY:
            return sf::Color(255, 121, 72, 255);
        case UName::SIEGE:
            return sf::Color(255, 138, 48, 255);
        case UName::GUARDIAN:
            return sf::Color(255, 218, 95, 255);
        case UName::INFANTRY:
        default:
            return sf::Color(255, 92, 58, 255);
        }
    }

    void dealDamage(Game& game, MoveableUnit* attacker, Unit* target, int baseDamage,
                   float finalScale, bool secondary, bool charged)
    {
        const DamageResult damageResult = calculateDamage(game, attacker, target, baseDamage);
        int finalDamage = std::max(1, static_cast<int>(std::round(
            static_cast<float>(damageResult.amount) * game.unitDamageMultiplier(attacker->myteam, attacker->unitName)
            * game.surgeDamageMultiplier(attacker->myteam, attacker->laneIndex) * finalScale)));
        if (target->unitName == UName::BASE) {
            finalDamage = std::max(1, static_cast<int>(std::round(
                static_cast<float>(finalDamage) * game.baseDamageTakenMultiplier(attacker->unitName, target->myteam))));
        }

        target->Health -= finalDamage;
        if (auto* defender = dynamic_cast<MoveableUnit*>(target); defender != nullptr && defender->Health > 0) {
            defender->rememberAttacker(*attacker);
        }

        const sf::Vector2f targetCenter = game_internal::unitCenter(*target);
        const sf::Color tint = attackEffectColor(attacker->unitName, damageResult, secondary);
        const float delay = game.effects.strike(game.gameTimeSeconds, *attacker, targetCenter, tint,
                                               finalDamage, target->entityId, secondary, charged);
        if (target->Health > 0) {
            const char* prefix = secondary ? "溅射 -" : charged ? "冲锋 -" :
                damageResult.counter ? "克制 -" : damageResult.resisted ? "抵抗 -" : "-";
            const auto color = charged || damageResult.counter ? sf::Color(255, 222, 90) :
                damageResult.resisted ? sf::Color(156, 205, 255) : sf::Color(255, 134, 103);
            game.addFloatingText(targetCenter - sf::Vector2f(0, 48), prefix + std::to_string(finalDamage),
                                 color, secondary ? 12 : 15, delay);
        }
    }

    std::vector<Unit*> pickAdditionalTargets(Game& game, MoveableUnit* attacker, Unit* primary, int count)
    {
        std::vector<Unit*> picked;
        if (count <= 0) {
            return picked;
        }
        std::vector<MoveableUnit*> candidates;
        auto collect = [&](auto& roster) {
            for (auto& unit : roster) {
                if (unit.get() != primary && unit->Health > 0 && unit->myteam != attacker->myteam && attacker->canAutoAttack(unit.get())) {
                    candidates.push_back(unit.get());
                }
            }
        };
        collect(game.playerUnits);
        collect(game.enemyUnits);
        std::sort(candidates.begin(), candidates.end(), [primary](const MoveableUnit* a, const MoveableUnit* b) {
            const int da = (a->x - primary->x) * (a->x - primary->x) + (a->y - primary->y) * (a->y - primary->y);
            const int db = (b->x - primary->x) * (b->x - primary->x) + (b->y - primary->y) * (b->y - primary->y);
            return da < db;
        });
        for (MoveableUnit* candidate : candidates) {
            picked.push_back(candidate);
            if (static_cast<int>(picked.size()) >= count) {
                break;
            }
        }
        return picked;
    }
}

bool Attacker::isInMyAttackRange(MoveableUnit* me, Unit* u) {
    if (me == nullptr || u == nullptr) {
        return false;
    }
    if (!unit_geometry::isInAttackRange(GridCell(me->x, me->y), *u, me->myAttackRange())) {
        return false;
    }
    return mygame->hasLineOfSight({me->x, me->y}, unit_geometry::closestFootprintCell(GridCell(me->x, me->y), *u));
}

void Attacker::Attack(MoveableUnit* me, Unit* u)
{
    if (me == nullptr || u == nullptr) {
        return;
    }
    if (isInMyAttackRange(me, u)) {
        const bool charged = me->unitName == UName::CAVALRY
            && me->tilesMovedSinceAttack >= config::CavalryChargeTiles;
        const float primaryScale = charged ? mygame->cavalryChargeDamageMultiplier(me->myteam) : 1.f;
        dealDamage(*mygame, me, u, damage, primaryScale, false, charged);
        const int extraTargets = mygame->additionalAttackTargets(me->myteam, me->unitName);
        const float splashScale = mygame->additionalTargetDamageMultiplier(me->myteam, me->unitName);
        if (extraTargets > 0 && splashScale > 0.f) {
            for (Unit* target : pickAdditionalTargets(*mygame, me, u, extraTargets)) {
                if (target->Health > 0) {
                    dealDamage(*mygame, me, target, damage, splashScale, true, false);
                }
            }
        }

        me->tilesMovedSinceAttack = 0;
    }
}
