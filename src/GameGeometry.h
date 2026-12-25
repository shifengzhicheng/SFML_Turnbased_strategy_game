#pragma once

#include "AllUnit.h"
#include "Config.h"
#include "GridCell.h"

#include <SFML/System/Vector2.hpp>

namespace game_internal
{
    inline int distanceSquared(GridCell a, GridCell b)
    {
        const int dx = a.x - b.x;
        const int dy = a.y - b.y;
        return dx * dx + dy * dy;
    }

    inline bool nearPoint(GridCell a, GridCell b, int radius)
    {
        return distanceSquared(a,b) <= radius * radius;
    }

    inline sf::Vector2f unitCenter(const Unit& unit)
    {
        const float baseOffset = unit.unitName == UName::BASE ? config::TileSize : config::TileSize / 2.f;
        return sf::Vector2f(unit.x * config::TileSize + baseOffset, unit.y * config::TileSize + baseOffset);
    }
}
