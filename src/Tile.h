#pragma once
#include "GridCell.h"

namespace tile
{
    enum ID { Red_Base, Blue_Base, Path, Empty, Tree, River, Mount,
              Player_Barracks, Enemy_Barracks, Player_Tower, Enemy_Tower };
}

class MapPos
{
    GridCell cell;
    tile::ID id;
public:
    MapPos(GridCell cell, tile::ID id) : cell(cell), id(id) {}
    GridCell getIndex() const { return cell; }
    void setID(tile::ID value) { id = value; }
    tile::ID getID() const { return id; }
};
