#include "Game.h"
#include "GameGeometry.h"
#include <algorithm>
#include <cmath>

using game_internal::unitCenter;

void Effects::expire(float time)
{
    attacks.erase(std::remove_if(attacks.begin(), attacks.end(), [time](const auto& fx) {
        return time >= fx.startTime + fx.duration;
    }), attacks.end());
    casualties.erase(std::remove_if(casualties.begin(), casualties.end(), [time](const auto& fx) {
        return time >= fx.hitTime + Casualty::fadeSeconds;
    }), casualties.end());
    labels.erase(std::remove_if(labels.begin(), labels.end(), [time](const auto& fx) {
        return time >= fx.startTime + 1.f;
    }), labels.end());
}

float Effects::strike(float time, const MoveableUnit& source, sf::Vector2f end, sf::Color color,
                      int damage, int targetId, bool secondary, bool charged)
{
    return strikeAt(time, source.unitName, source.entityId, unitCenter(source), end,
                    color, damage, targetId, secondary, charged);
}

float Effects::strikeAt(float time, int kind, int sourceId, sf::Vector2f start, sf::Vector2f end,
                        sf::Color color, int damage, int targetId, bool secondary, bool charged)
{
    using Style = AttackEffectStyle;
    // Release marks the start of the fast swing or projectile flight.
    const auto record = [&](Style style, float release, float flight, float recovery) {
        const float impact = release + flight;
        attacks.push_back({start, end, color, style, time, release, impact, impact + recovery,
                           sourceId, targetId, damage, secondary, charged});
        return impact;
    };
    switch (kind) {
    case UName::SHOOTER:
        return record(Style::Arrow, .21f, std::clamp((end-start).length()/535.f, .09f, .23f), .32f);
    case UName::SIEGE:
        return record(Style::Shell, .23f, std::clamp((end-start).length()/400.f, .17f, .34f), .45f);
    case UName::CAVALRY: return record(Style::Charge, .12f, .10f, .38f);
    case UName::GUARDIAN: return record(Style::Heavy, .25f, .12f, .48f);
    default: return record(Style::Slash, .14f, .085f, .34f);
    }
}

float Effects::beam(float time, sf::Vector2f start, const Unit& target, sf::Color color,
                    int damage, bool secondary)
{
    attacks.push_back({start, unitCenter(target), color, AttackEffectStyle::Beam, time,
                       0.f, .065f, .38f, 0, target.entityId, damage, secondary, false});
    return attacks.back().impact;
}

float Effects::fall(float time, const MoveableUnit& unit)
{
    // Keep only presentation data. Movement, rewards and targeting still see
    // the death immediately, even if several arrows are still in flight.
    float hitTime = time;
    for (const auto& fx : attacks)
        if (fx.targetId == unit.entityId) hitTime = std::max(hitTime, fx.hitTime());
    casualties.push_back({unit.entityId, unit.unitName, unit.myteam, unit.Health, unit.maxHealth(), unitCenter(unit), hitTime});
    return hitTime - time;
}

sf::Vector2f Effects::shake(float time) const
{
    // One short impulse on the strongest heavy contact. Ordinary volleys
    // only jolt their victims, leaving the map and controls steady.
    float strength = 0.f;
    sf::Vector2f offset{};
    for (const auto& fx : attacks) {
        const float t = (time - fx.hitTime()) / .155f;
        if (t < 0 || t >= 1 || fx.secondary) continue;
        const float amplitude = fx.style == AttackEffectStyle::Shell ? 2.9f :
            fx.style == AttackEffectStyle::Heavy ? 2.2f : fx.charged ? 1.7f : 0.f;
        const float kick = amplitude * (1-t) * (1-t);
        if (kick <= strength) continue;
        strength = kick;
        offset = sf::Vector2f(std::sin(13*t), std::cos(10*t)) * strength;
    }
    return offset;
}

void Game::addFloatingText(sf::Vector2f position, const std::string& text, sf::Color color, unsigned size, float delay)
{
    effects.labels.push_back({position, text, color, size, gameTimeSeconds + delay});
}

void Unit::playFlash(sf::Color color, float seconds)
{
    flashColor = color;
    flashEnd = mygame->gameTimeSeconds + seconds;
}
