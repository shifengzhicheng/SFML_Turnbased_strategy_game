#include "Astar.h"
#include "Config.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

namespace
{
    struct Node
    {
        int cost=std::numeric_limits<int>::max(), parent=-1;
    };

    struct Visit
    {
        int index, f, h;
        bool operator<(const Visit& other) const
        {
            return f==other.f ? h>other.h : f>other.f;
        }
    };

    int estimate(GridCell p,GridCell goal,bool diagonal)
    {
        const int dx=std::abs(p.x-goal.x), dy=std::abs(p.y-goal.y);
        // Exact distance on an unobstructed grid. Euclidean distance times
        // ten can overestimate a long diagonal when a diagonal costs 14.
        const int d=diagonal ? std::min(dx,dy) : 0;
        return (dx+dy-2*d)*config::PathStraightCost+d*config::PathDiagonalCost;
    }
}

Astar::Astar() : maze(makeEmptyMaze()) {}
Astar::Astar(const Maze& grid) : maze(grid) {}

Astar::Maze Astar::makeEmptyMaze()
{
    return Maze(config::MapTilesY,std::vector<int>(config::MapTilesX,0));
}

void Astar::setMaze(const Maze& grid) { maze=grid; }
const std::vector<GridCell>& Astar::getSearchPath() const { return searchPath; }

std::deque<GridCell> Astar::GetPath(GridCell start, GridCell goal, bool diagonal)
{
    return findPath(maze,start,goal,diagonal,&searchPath);
}

std::deque<GridCell> Astar::findPath(const Maze& grid,GridCell start,GridCell goal,
                                     bool diagonal,std::vector<GridCell>* trace)
{
    if (trace) trace->clear();
    if (grid.empty() || grid.front().empty()) return {};
    const int w=static_cast<int>(grid.front().size()), h=static_cast<int>(grid.size());
    for (const auto& row : grid) if (row.size()!=grid.front().size()) return {};
    const auto inside=[&](GridCell p) { return p.x>=0 && p.x<w && p.y>=0 && p.y<h; };
    if (!inside(start) || !inside(goal) || grid[goal.y][goal.x]==1) return {};

    std::vector<Node> nodes(static_cast<std::size_t>(w)*h);
    std::priority_queue<Visit> open;
    const int first=start.y*w+start.x, last=goal.y*w+goal.x;
    nodes[first].cost=0;
    const int initial=estimate(start,goal,diagonal);
    open.push({first,initial,initial});
    static constexpr int offsets[][2]={{0,-1},{-1,0},{1,0},{0,1},{-1,-1},{1,-1},{-1,1},{1,1}};

    while (!open.empty()) {
        const auto [i,f,remaining]=open.top();
        open.pop();
        const int cost=nodes[i].cost;
        if (f-remaining!=cost) continue; // An improved route superseded this entry.
        const GridCell p{i%w,i/w};
        if (trace) trace->push_back(p);
        if (i==last) {
            std::deque<GridCell> path;
            for (int j=i;j>=0;j=nodes[j].parent) path.push_front({j%w,j/w});
            return path;
        }
        for (int d=0;d<(diagonal?8:4);++d) {
            const GridCell q{p.x+offsets[d][0],p.y+offsets[d][1]};
            if (!inside(q) || grid[q.y][q.x]==1) continue;
            if (d>=4 && (grid[p.y][q.x]==1 || grid[q.y][p.x]==1)) continue;
            const int next=q.y*w+q.x;
            const int total=cost+(d<4 ? config::PathStraightCost : config::PathDiagonalCost);
            if (total>=nodes[next].cost) continue;
            nodes[next]={total,i};
            const int left=estimate(q,goal,diagonal);
            open.push({next,total+left,left});
        }
    }
    return {};
}
