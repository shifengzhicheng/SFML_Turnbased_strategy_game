#pragma once
#include <deque>
#include <vector>
#include "GridCell.h"

class Astar
{
public:
    using Maze = std::vector<std::vector<int>>;
    Astar();
    explicit Astar(const Maze& grid);
    static Maze makeEmptyMaze();
    void setMaze(const Maze& grid);
    std::deque<GridCell> GetPath(GridCell startPoint, GridCell endPoint, bool allowDiagonal);
    const std::vector<GridCell>& getSearchPath() const;

    // Background jobs borrow their immutable map and do not need an expansion trace.
    static std::deque<GridCell> findPath(const Maze& grid, GridCell start, GridCell goal,
                                         bool diagonal, std::vector<GridCell>* trace=nullptr);
private:
    Maze maze;
    std::vector<GridCell> searchPath;
};
