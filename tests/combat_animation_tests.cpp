#include "SoldierAnimation.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
    void require(bool ok, const char* message)
    {
        if (!ok) throw std::runtime_error(message);
    }

    void checkStrike(const UnitDefinition& def, int team)
    {
        Game g;
        g.turnBased = false;
        g.matchSeedOverride = 303;
        g.startMatch();
        const int dir = team == PLAYER ? 1 : -1;
        const int distance = def.attackRange;
        const auto source = GridCell{22,15};
        const auto target = GridCell{22+dir*distance,15};
        require(g.createUnit(team,def.unitName,source.x,source.y), "Cannot place attacker");
        require(g.createUnit(1-team,UName::INFANTRY,target.x,target.y), "Cannot place defender");
        auto& a = *(team==PLAYER ? g.playerUnits : g.enemyUnits).front();
        auto& b = *(team==PLAYER ? g.enemyUnits : g.playerUnits).front();
        a.tilesMovedSinceAttack = config::CavalryChargeTiles;
        g.gameTimeSeconds = 5;
        a.autoAttack(&b);
        require(b.Health<b.maxHealth() && g.effects.attacks.size()==1, "Damage must resolve on the simulation tick");
        const auto fx = g.effects.attacks.front();
        require(fx.sourceId==a.entityId && fx.targetId==b.entityId && fx.damage==b.maxHealth()-b.Health,
                "Visual strike must reference the actual combatants and damage");
        require(fx.release>0 && fx.release<fx.impact && fx.impact<fx.duration &&
                fx.duration<a.realtimeAttackCooldownSeconds(), "Invalid animation timeline");
        require(g.effects.labels.back().startTime==fx.hitTime(), "Floating damage preceded contact");
        const auto swing = [&](float t) {
            return ui::poseAt(a.unitName,a.myteam,a.entityId,fx.start,0,fx.startTime+t,&fx,nullptr);
        };
        const auto react = [&](float t) {
            return ui::poseAt(b.unitName,b.myteam,b.entityId,fx.end,0,fx.startTime+t,nullptr,&fx);
        };
        require(swing(fx.release).windup>.98f, "Missing anticipation");
        require(react(fx.impact-.01f).position==fx.end, "Premature knockback");
        require((react(fx.impact+.055f).position.x-fx.end.x)*dir>3, "Knockback must point away from the attacker");
        require(g.effects.shake(fx.hitTime()-.01f)==ui::Vec{}, "Camera moved before contact");
        const bool heavy = fx.charged || def.unitName==UName::GUARDIAN || def.unitName==UName::SIEGE;
        require((g.effects.shake(fx.hitTime()).lengthSquared()>0)==heavy, "Incorrect camera impulse");
        if (def.unitName==UName::SHOOTER || def.unitName==UName::SIEGE)
            require(swing(fx.release+.05f).recoil>.9f, "Missing release recoil");
        else {
            const auto contact = swing(fx.impact+.01f);
            require(contact.swing>.99f && swing(fx.impact+.05f).swing==contact.swing, "Melee contact was not held");
            auto counter = fx;
            std::swap(counter.start,counter.end);
            const auto both = ui::poseAt(a.unitName,team,a.entityId,fx.start,0,fx.hitTime()+.05f,&fx,&counter);
            require(both.hit>.99f && both.swing>.99f, "An incoming hit cancelled the swing");
        }
        require(swing(fx.duration).swing<.001f && react(fx.duration).hit<.001f, "Animation did not recover");
        g.gamePaused=true;
        g.advanceRealtime(.2f);
        require(g.gameTimeSeconds==5 && g.effects.attacks.size()==1, "Pause advanced a strike");
        g.effects.expire(7);
        require(g.effects.attacks.empty() && g.effects.labels.empty(), "Expired attack still visible");
    }

    void checkLethalShot()
    {
        Game g;
        g.turnBased = false;
        g.matchSeedOverride=303;
        g.startMatch();
        require(g.createUnit(PLAYER,UName::SHOOTER,21,15) && g.createUnit(AI,UName::INFANTRY,24,15),
                "Cannot place duel");
        auto& shooter = *g.playerUnits.front();
        auto& victim = *g.enemyUnits.front();
        victim.Health=1;
        shooter.autoAttack(&victim);
        const float contact = g.effects.attacks.at(0).hitTime();
        g.cleanupDestroyedUnits();
        require(g.enemyUnits.empty() && g.effects.casualties.size()==1, "Visual linger must not keep a unit alive");
        require(g.effects.casualties.front().hitTime==contact && g.effects.labels.back().startTime==contact,
                "The target vanished or paid out visually before the arrow arrived");
        g.effects.expire(contact+.1f);
        require(!g.effects.casualties.empty(), "Missing fall animation");
        g.effects.expire(contact+Casualty::fadeSeconds);
        require(g.effects.casualties.empty(), "Expired casualty still visible");
        g.startMatch();
        require(g.effects.labels.empty() && g.effects.attacks.empty(), "Restart retained an old effect");
    }
}

int main() try
{
    for (const auto& def : unitDefinitions())
        for (int team : {PLAYER,AI}) checkStrike(def,team);
    checkLethalShot();
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
