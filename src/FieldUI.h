#pragma once
#include "Config.h"
#include <SFML/Graphics/Rect.hpp>
#include <cmath>

// Single source for drawing and hit testing on the 1472 x 828 canvas.
namespace ui
{
    using Box = sf::FloatRect;
    inline constexpr Box box(float x, float y, float w, float h) { return {{x,y},{w,h}}; }
    inline bool hit(Box area, sf::Vector2i mouse) { return area.contains(sf::Vector2f(mouse)); }
    inline bool clicked(Box area, sf::Vector2i down, sf::Vector2i up)
    {
        return hit(area, down) && hit(area, up);
    }

    inline constexpr auto mode = box(80, 493, 237, 65);
    inline constexpr auto pace = box(270, 697, 151, 35);
    inline constexpr auto audio = box(430, 697, 136, 35);
    inline constexpr auto opponent = box(329, 493, 237, 65);
    inline constexpr auto deploy = box(80, 606, 306, 72);
    inline constexpr auto manual = box(398, 606, 168, 72);
    inline constexpr auto drill = box(80, 697, 185, 35);
    inline Box squad(int i) { return box(80 + i * 166, 375, 154, 90); }

    inline constexpr float left = config::PanelX + 18;
    inline constexpr float width = config::PanelWidth - 36;
    inline constexpr auto lanes = box(left, 118, width, 61);
    inline Box laneTab(int i) { return box(left + 105 * i, lanes.position.y, 98, lanes.size.y); }
    inline int laneAt(sf::Vector2i mouse)
    {
        // The full strip is clickable. Split each gap at the closest tab.
        return hit(lanes, mouse) ? static_cast<int>((mouse.x - left + 3.5f) / 105.f) : -1;
    }
    inline constexpr auto guard = box(left, 189, width, 39);
    inline constexpr auto reserve = box(left, 238, 150, 64);
    inline constexpr auto surge = box(left + 158, 238, 150, 64);
    inline constexpr auto economy = box(left, 346, 150, 51);
    inline constexpr auto tech = box(left + 158, 346, 150, 51);
    inline constexpr auto barracks = box(left, 404, 150, 51);
    inline constexpr auto tower = box(left + 158, 404, 150, 51);
    inline Box recruit(int i) { return box(left, 501 + i * 49, 226, 45); }
    inline Box mastery(int i) { return box(left + 232, 501 + i * 49, 76, 45); }
    inline constexpr auto speed = box(left, 778, 82, 36);
    inline constexpr auto help = box(left + 90, 778, 103, 36);
    inline constexpr auto pause = box(left + 201, 778, 107, 36);
    inline constexpr auto toggleDrill = box(996, 790, 124, 36);

    inline constexpr auto close = box(1097, 125, 105, 40);
    inline constexpr auto resume = box(498, 462, 154, 52);
    inline constexpr auto restart = box(664, 462, 144, 52);
    inline constexpr auto leave = box(820, 462, 154, 52);
    inline constexpr auto cancel = box(498, 462, 230, 52);
    inline constexpr auto confirm = box(744, 462, 230, 52);
    inline constexpr auto reroll = box(1018, 205, 166, 44);
    inline Box reward(int i) { return box(252 + i * 328, 290, 312, 296); }
}
