#include "Game.h"
#include "GameInternal.h"
#include "LaneGeometry.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <stdexcept>

using namespace game_internal;

Game::Game() : debugLogging(std::getenv("TBS_LOG") != nullptr) {}

void Game::startMatch()
{
    clear();
    cue = Cue::Turn;
    if (turnBased) {
        battle.start(currentMatchSeed,reserveType[PLAYER],easyAI,quickMatch);
        return;
    }
    // Both teams start with production and one ready support squad.
    for (int team : {PLAYER, AI}) {
        const GridCell site = findAutoBuildSite(team, building::Barracks, lane::Mid);
        if (!requestBuilding(team, building::Barracks, site, true))
            throw std::runtime_error("Could not place starting barracks");
    }
    reserveType[AI] = static_cast<int>(currentMatchSeed % reserveTypes);
}

void Game::clear()
{
    pathfinding.clearPending();
    gameSceneState = SCENE_GAME;
    effects = {};
    reserveCooldown = {};
    transferCooldown = {};
    bestLinkSeconds = 0.f;
    playerReserves = 0;
    speed = 1;
    quitConfirmVisible = false;
    pressedAt = {-1, -1};
    gameWin = false;
    gameOver = false;
    playerCommand = config::StartingCommand;
    aiCommand = config::StartingCommand;
    incomeTimer = 0.f;
    playerBaseAttackTimer = 0.f;
    aiBaseAttackTimer = 0.f;
    playerBaseShieldTimer = 0.f;
    aiBaseShieldTimer = 0.f;
    playerEmergencyTrainTimer = 0.f;
    aiEmergencyTrainTimer = 0.f;
    playerReliefCharges = config::ComebackReliefCharges;
    aiReliefCharges = config::ComebackReliefCharges;
    playerLaneRebuildReady.fill(0.f);
    surgeCooldown.fill(0.f);
    surgeRemaining.fill(0.f);
    surgeLane.fill(-1);
    aiLaneRebuildReady.fill(0.f);
    gameTimeSeconds = 0.f;
    realtimeAccumulator = 0.0;
    debugSummaryTimer = 0.f;
    perkOverlayVisible = false;
    helpVisible = false;
    signalLink = {};
    guardRelay = {};
    wonByLink = false;
    tutorialVisible = showDrill;
    tutorialStep = 0;
    gamePaused = false;
    restartConfirmVisible = false;
    notice.clear();
    noticeUntil = 0.f;
    rewardSequence = 0;
    rewardChoicesGenerated = false;
    currentMatchSeed = matchSeedOverride;
    if (currentMatchSeed == 0) {
        if (const char* seedValue = std::getenv("TBS_MAP_SEED")) {
            char* end = nullptr;
            const unsigned long parsed = std::strtoul(seedValue, &end, 10);
            if (end != seedValue && *end == '\0') {
                currentMatchSeed = static_cast<unsigned int>(parsed);
            }
        }
    }
    if (currentMatchSeed == 0) {
        currentMatchSeed = std::random_device{}();
    }
    rewardRng.seed(currentMatchSeed ^ 0x9E3779B9u);
    playerRewardRerolls = 0;
    playerSelectedLane = lane::Mid;
    playerRelayCaptures = 0;
    playerSurgesUsed = 0;
    playerUnitsQueued = 0;
    aiSelectedLane = lane::Mid;
    playerPerkLevels.fill(0);
    aiPerkLevels.fill(0);
    playerMastery.levels.fill(0);
    aiMastery.levels.fill(0);
    aiController.reset();
    ++pathGeneration;
    nextPathRequestId = 1;
    nextEntityId = 1;
    playerUpgradeLevel = 0;
    aiUpgradeLevel = 0;
    playerEconomyLevel = 0;
    aiEconomyLevel = 0;
    workers.clear();
    buildings.clear();
    Base_red.reset();
    Base_blue.reset();
    playerUnits.clear();
    enemyUnits.clear();
    ++terrainVersion;
    tiles.clear();
    pathMap.reset();
    maze.clear();
    if (turnBased) return;
    maze.assign(config::MapTilesY, std::vector<int>(config::MapTilesX));
    gm.gmap(maze, config::MapTilesX, config::MapTilesY, currentMatchSeed);
    tiles.reserve(config::MapTilesX * config::MapTilesY);
    for (int y = 0; y < config::MapTilesY; ++y) {
        for (int x = 0; x < config::MapTilesX; ++x) {
            const int value = maze[y][x];
            const auto id = value == 1 ? tile::Mount : value == 2 ? tile::River :
                            value == 3 ? tile::Tree : tile::Empty;
            tiles.emplace_back(GridCell{x, y}, id);
        }
    }
    syncMazeFromTiles();
    paintLanePathTiles();
    setBase();
    initializeRelays();
    createStartingWorkers();
}

void Game::paintLanePathTiles()
{
    const int mapW = config::MapTilesX;
    const int mapH = config::MapTilesY;

    const auto stamp = [this](GridCell point, int radius) {
        for (int y = point.y - radius; y <= point.y + radius; ++y) {
            for (int x = point.x - radius; x <= point.x + radius; ++x) {
                if (!isMapCell(x, y)) {
                    continue;
                }
                const int dx = x - point.x;
                const int dy = y - point.y;
                if (dx * dx + dy * dy <= radius * radius) {
                    setTileID(x, y, tile::Path);
                }
            }
        }
    };

    const auto stampSegment = [stamp](GridCell a, GridCell b, int radius) {
        const int steps = std::max(std::abs(b.x - a.x), std::abs(b.y - a.y)) * 2 + 1;
        for (int i = 0; i <= steps; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(steps);
            const int x = static_cast<int>(std::round(static_cast<float>(a.x) + static_cast<float>(b.x - a.x) * t));
            const int y = static_cast<int>(std::round(static_cast<float>(a.y) + static_cast<float>(b.y - a.y) * t));
            stamp(GridCell(x, y), radius);
        }
    };

    for (int laneIndex = 0; laneIndex < lane::Count; ++laneIndex) {
        const auto route = lane_geometry::laneRoute(mapW, mapH, laneIndex);
        const int radius = laneIndex == lane::Mid ? 2 : 1;
        for (std::size_t i = 1; i < route.size(); ++i) {
            stampSegment(route[i - 1], route[i], radius);
        }
    }
}

void Game::setBase()
{
    const int mapW = config::MapTilesX;
    const int mapH = config::MapTilesY;
    Red_baseP = GridCell(5, mapH / 2 - 1);
    Blue_baseP = GridCell(mapW - 7, mapH / 2 - 1);

    const auto clearBaseArea = [this](GridCell base) {
        for (int y = base.y - 4; y <= base.y + 5; ++y) {
            for (int x = base.x - 4; x <= base.x + 5; ++x) {
                if (isMapCell(x, y)) {
                    setTileID(x, y, tile::Empty);
                }
            }
        }
    };
    const auto stampBase = [this](GridCell base, int team) {
        const tile::ID id = team == PLAYER ? tile::Red_Base : tile::Blue_Base;
        setTileID(base.x, base.y, id);
        setTileID(base.x + 1, base.y, id);
        setTileID(base.x, base.y + 1, id);
        setTileID(base.x + 1, base.y + 1, id);
    };
    const auto carveHorizontal = [this](int fromX, int toX, int y, tile::ID id) {
        const int begin = std::min(fromX, toX);
        const int end = std::max(fromX, toX);
        for (int x = begin; x <= end; ++x) {
            if (isMapCell(x, y)) {
                setTileID(x, y, id);
            }
        }
    };
    const auto setTemplateTile = [this](int x, int y, tile::ID id, GridCell base) {
        const bool isBaseFootprint = x >= base.x && x <= base.x + 1 && y >= base.y && y <= base.y + 1;
        if (!isBaseFootprint && isMapCell(x, y)) {
            setTileID(x, y, id);
        }
    };
    const auto applyBaseApproachTemplate = [&](GridCell base, int team) {
        const int dir = team == PLAYER ? 1 : -1;
        // Mirror the left HQ's reference corner across both cells of the footprint.
        const int originX = base.x + (team == AI ? config::BaseFootprintSize - 1 : 0);
        const int frontX = originX + dir * 5;
        const int farFrontX = originX + dir * 8;
        const int midY = base.y + 1;
        const int topY = base.y - 3;
        const int botY = base.y + 4;

        // Fixed base approaches make map strategy readable: the middle road is
        // a short fortified throat, while top/bot roads stay open as side gates.
        carveHorizontal(originX + dir * 2, farFrontX, midY, tile::Path);
        carveHorizontal(originX + dir * 2, farFrontX, topY, tile::Path);
        carveHorizontal(originX + dir * 2, farFrontX, botY, tile::Path);
        carveHorizontal(originX + dir * 1, originX + dir * 3, base.y - 1, tile::Empty);
        carveHorizontal(originX + dir * 1, originX + dir * 3, base.y + 2, tile::Empty);

        const GridCell blockers[] = {
            GridCell(frontX, base.y - 2),
            GridCell(frontX + dir, base.y - 2),
            GridCell(frontX, base.y + 3),
            GridCell(frontX + dir, base.y + 3),
            GridCell(frontX + dir, base.y - 1),
            GridCell(frontX + dir, base.y + 2),
            GridCell(farFrontX, topY - 1),
            GridCell(farFrontX, botY + 1),
        };
        for (std::size_t i = 0; i < sizeof(blockers) / sizeof(blockers[0]); ++i) {
            setTemplateTile(blockers[i].x, blockers[i].y, i < 4 ? tile::Mount : tile::Tree, base);
        }
    };

    clearBaseArea(Red_baseP);
    clearBaseArea(Blue_baseP);
    applyBaseApproachTemplate(Red_baseP, PLAYER);
    applyBaseApproachTemplate(Blue_baseP, AI);
    stampBase(Red_baseP, PLAYER);
    stampBase(Blue_baseP, AI);

    Base_red = std::make_unique<Headquarters>(Red_baseP.x, Red_baseP.y, PLAYER, this);

    Base_blue = std::make_unique<Headquarters>(Blue_baseP.x, Blue_baseP.y, AI, this);
}
