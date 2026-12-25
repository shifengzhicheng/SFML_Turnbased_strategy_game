#pragma once
#include <SFML/Graphics/Color.hpp>
#include <SFML/System/Vector2.hpp>
#include <string>
#include <vector>

class MoveableUnit;
class Unit;

enum class AttackEffectStyle { Beam, Slash, Arrow, Charge, Shell, Heavy };

// Timings are relative to startTime, in simulation seconds. IDs survive a
// kill on the same step. Zero denotes a fixed point (tower or headquarters).
struct AttackEffect
{
    sf::Vector2f start, end;
    sf::Color color;
    AttackEffectStyle style;
    float startTime, release, impact, duration;
    int sourceId, targetId, damage;
    bool secondary, charged;
    float hitTime() const { return startTime + impact; }
};

struct Casualty
{
    static constexpr float fadeSeconds = .36f;
    int id, name, team, health, maxHealth;
    sf::Vector2f position;
    float hitTime;
};

struct FloatingText
{
    sf::Vector2f position;
    std::string text;
    sf::Color color;
    unsigned size;
    float startTime;
};

struct Effects
{
    std::vector<AttackEffect> attacks;
    std::vector<FloatingText> labels;
    std::vector<Casualty> casualties;
    // Record a resolved hit and return the delay until its visual contact.
    float strike(float time, const MoveableUnit& source, sf::Vector2f end, sf::Color color,
                 int damage, int targetId = 0, bool secondary = false, bool charged = false);
    float strikeAt(float time, int kind, int sourceId, sf::Vector2f start, sf::Vector2f end,
                   sf::Color color, int damage, int targetId, bool secondary, bool charged);
    float beam(float time, sf::Vector2f start, const Unit& target, sf::Color color,
               int damage, bool secondary = false);
    float fall(float time, const MoveableUnit& casualty);
    sf::Vector2f shake(float time) const;
    void expire(float time);
};
