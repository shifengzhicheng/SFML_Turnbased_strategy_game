#include "PathfindingService.h"

#include <cstdlib>
#include <chrono>
#include <thread>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    void require(bool condition, const std::string& message)
    {
        if (!condition) {
            std::cerr << "pathfinding_service_tests: " << message << '\n';
            std::exit(1);
        }
    }

    PathRequest openGridRequest(int requestId, GridCell start, GridCell goal)
    {
        PathRequest request;
        request.requestId = requestId;
        request.generation = 7;
        request.ownerId = 42;
        request.start = start;
        request.goal = goal;
        request.maze=std::make_shared<const Astar::Maze>(5,std::vector<int>(7,0));
        return request;
    }
}

int main()
{
    PathfindingService service;
    service.setExecutionMode(PathfindingService::ExecutionMode::Synchronous);

    service.submit(openGridRequest(1, GridCell(1, 2), GridCell(5, 2)));
    auto results = service.collectResults();
    require(results.size() == 1, "synchronous mode should finish before submit returns");
    require(results.front().requestId == 1 && results.front().ownerId == 42,
            "result identity should match the request");
    require(results.front().start.x == 1 && results.front().start.y == 2,
            "result should preserve the request start for stale-path trimming");
    require(results.front().path.size() == 4,
            "returned path should omit the occupied starting tile");
    require(results.front().path.front().x == 2 && results.front().path.back().x == 5,
            "path should connect the first legal step to the goal");

    service.submit(openGridRequest(2, GridCell(1, 1), GridCell(5, 1)));
    service.clearPending();
    require(service.collectResults().empty(), "clearPending should discard completed and queued stale work");

    service.setExecutionMode(PathfindingService::ExecutionMode::Asynchronous);
    service.submit(openGridRequest(3, GridCell(1, 3), GridCell(5, 3)));
    service.clearPending();
    service.submit(openGridRequest(4, GridCell(1, 4), GridCell(5, 4)));
    const auto stop=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    bool finished=false;
    while (!finished && std::chrono::steady_clock::now()<stop) {
        for (const auto& route:service.collectResults()) {
            require(route.requestId==4,"a stale job survived cancellation");
            require(route.path.size()==4,"unexpected async result");
            finished=true;
        }
        if (!finished) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    require(finished,"no result from the background worker");

    return 0;
}
