#pragma once

#include "Astar.h"
#include <memory>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

struct PathRequest
{
    int requestId = 0;
    int generation = 0;
    int ownerId = 0;
    GridCell start;
    GridCell goal;
    bool allowDiagonal = false;
    std::shared_ptr<const Astar::Maze> maze;
};

struct PathResult
{
    int requestId = 0;
    int generation = 0;
    int ownerId = 0;
    GridCell start;
    GridCell goal;
    std::deque<GridCell> path;
};

class PathfindingService
{
public:
    enum class ExecutionMode
    {
        Asynchronous,
        Synchronous
    };

    PathfindingService();
    ~PathfindingService();

    PathfindingService(const PathfindingService&) = delete;
    PathfindingService& operator=(const PathfindingService&) = delete;

    void setExecutionMode(ExecutionMode mode);
    void clearPending();
    void submit(PathRequest request);
    std::vector<PathResult> collectResults();

private:
    void workerLoop();

    static PathResult solve(PathRequest request);

    mutable std::mutex mutex;
    std::condition_variable cv;
    bool stopping = false;
    std::size_t epoch = 0;
    ExecutionMode executionMode = ExecutionMode::Asynchronous;
    std::deque<PathRequest> requests;
    std::vector<PathResult> results;
    std::thread worker;
};
