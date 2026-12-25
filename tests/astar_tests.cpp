#include "Astar.h"

#include <cstdlib>
#include <queue>
#include <random>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{
    void require(bool condition, const char* message)
    {
        if (!condition) {
            std::cerr << message << '\n';
            std::exit(1);
        }
    }

    std::vector<std::vector<int>> grid(int width, int height)
    {
        return std::vector<std::vector<int>>(height, std::vector<int>(width, 0));
    }
    // Independent Dijkstra oracle, including corner clearance.
    void shortestPaths()
    {
        constexpr int w=23,h=16,unreachable=100000;
        std::mt19937 random(78);
        for (int seed=0;seed<100;++seed) {
            auto maze=grid(w,h);
            for (auto& row:maze) for (int& cell:row) cell=random()%100<28;
            maze.front().front()=maze.back().back()=0;
            const auto step=[&](int a,int b) {
                int x=a%w,y=a/w,u=b%w,v=b/w;
                if (maze[v][u] || std::abs(x-u)>1 || std::abs(y-v)>1) return unreachable;
                if (x==u || y==v) return 10;
                return maze[y][u] || maze[v][x] ? unreachable : 14;
            };
            for (bool diagonal : {true,false}) {
                using Entry=std::pair<int,int>;
                std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> queue;
                std::vector<int> cost(w*h,unreachable);
                cost[0]=0;
                queue.push({0,0});
                while (!queue.empty()) {
                    auto [dist,id]=queue.top();
                    queue.pop();
                    if (cost[id]!=dist) continue;
                    for (int d : {1,-1,w,-w,w+1,w-1,-w+1,-w-1}) {
                        int n=id+d;
                        if (n<0 || n>=w*h) continue;
                        const int price=step(id,n);
                        if (price==14 && !diagonal) continue;
                        if (dist+price>=cost[n]) continue;
                        cost[n]=dist+price;
                        queue.push({cost[n],n});
                    }
                }
                const auto path=Astar::findPath(maze,{0,0},{w-1,h-1},diagonal);
                require(path.empty()==(cost.back()==unreachable),"A* reachability mismatch");
                if (path.empty()) continue;
                int length=0;
                for (std::size_t i=1;i<path.size();++i) {
                    const auto a=path[i-1],b=path[i];
                    const int edge=step(a.x+w*a.y,b.x+w*b.y);
                    require(edge==10 || (diagonal && edge==14),"A* cut through a blocker");
                    length+=edge;
                }
                require(length==cost.back(),"A* route is not optimal");
            }
        }
    }

}

int main()
{
    shortestPaths();
    require(Astar::findPath({{0,0},{0}}, {0,0},{1,1},false).empty(),"reject malformed grid");
    {
        auto maze = grid(5, 5);
        for (int y = 0; y < 4; ++y) {
            maze[y][1] = 1;
        }

        Astar astar(maze);
        const auto path = astar.GetPath(GridCell(0, 0), GridCell(2, 0), false);

        require(!path.empty(), "straight path should exist");
        require(path.front().x == 0 && path.front().y == 0, "path should include its start");
        require(path.back().x == 2 && path.back().y == 0, "path should reach its goal");
    }

    {
        auto maze = grid(3, 3);
        maze[0][1] = 1;
        maze[1][0] = 1;

        Astar astar(maze);
        const auto path = astar.GetPath(GridCell(0, 0), GridCell(1, 1), true);
        require(path.empty(), "blocked diagonal corner should be unreachable");
    }

    {
        auto maze = grid(2, 2);

        Astar astar(maze);
        const auto path = astar.GetPath(GridCell(0, 0), GridCell(1, 1), true);
        require(path.size() == 2, "open diagonal move should use one step");
    }

    {
        auto maze = grid(3, 3);
        maze[1][1] = 1;

        Astar astar(maze);
        const auto path = astar.GetPath(GridCell(0, 0), GridCell(1, 1), false);
        require(path.empty(), "cardinal mode should reject a diagonal-only route");
    }

    return 0;
}
