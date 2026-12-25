#pragma once
#include "FieldUI.h"
#include "Tactics.h"

namespace ui::board
{
    constexpr int Size = 60, Left = (config::MapWidth - Size*tactics::Columns)/2, Top = 85;
    inline Box tile(int cell) { return box(Left+Size*tactics::col(cell),Top+Size*tactics::row(cell),Size,Size); }
    inline sf::Vector2f point(int cell) { return tile(cell).getCenter(); }
    inline int cellAt(sf::Vector2i mouse)
    {
        const int x = mouse.x-Left, y = mouse.y-Top;
        if (x<0 || y<0 || x>=Size*tactics::Columns || y>=Size*tactics::Rows) return -1;
        return tactics::at(x/Size,y/Size);
    }
    constexpr auto assist = box(left,283,width,50);
    constexpr auto next = box(left,341,150,41);
    constexpr auto undo = box(left+158,341,150,41);
    constexpr auto shuffle = box(806,770,140,42);
    constexpr auto arrange = box(956,770,146,42);
    constexpr auto army = box(left,429,150,37);
    constexpr auto economy = box(left+158,429,150,37);
    inline Box buy(int i) { return box(left,473+39*i,width,36); }
    inline Box build(int i) { return box(left,512+39*i,width,36); }
    constexpr auto end = box(left,708,width,58);
    constexpr auto sound = box(989,15,114,40);
}
