#pragma once

struct GridCell
{
    int x = 0;
    int y = 0;

    GridCell() = default;
    GridCell(int _x, int _y) : x(_x), y(_y) {}
};
