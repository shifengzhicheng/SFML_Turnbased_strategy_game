#include "FieldUI.h"

#include <SFML/Graphics.hpp>

#include <cstdlib>
#include <iostream>

namespace
{
    void require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << message << '\n';
            std::exit(1);
        }
    }

}

int main()
{
    const auto button = ui::reserve;
    const sf::Vector2i inside(button.getCenter()), outside(20, 20);
    require(ui::hit(button, inside), "the drawn center should hover");
    require(!ui::clicked(button, inside, outside), "dragging out cancels the press");
    require(!ui::clicked(button, outside, inside), "dragging in cannot activate");
    require(ui::clicked(button, inside, inside), "click inside activates");
    for (int i = 0; i < 5; ++i) {
        require(!ui::mastery(i).findIntersection(ui::recruit(i)), "training and mastery must not overlap");
        if (i > 0) require(!ui::recruit(i-1).findIntersection(ui::recruit(i)), "rows must not overlap");
    }
    require(ui::laneAt({int(ui::left)-1, 150}) < 0, "A click outside the strip must not issue an order");
    for (int i = 0; i < 3; ++i) {
        require(ui::laneAt(sf::Vector2i(ui::laneTab(i).getCenter())) == i, "lane hitbox mismatch");
    }
}
