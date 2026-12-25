#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <list>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include <SFML/Window/Event.hpp>
#include "AllUnit.h"
#include "Tile.h"
#include "Map.h"
#include "Effects.h"
#include "Tactics.h"
#include "Config.h"
#include "GameTypes.h"
#include "RealtimeConfig.h"
#include "AIController.h"
#include "Building.h"
#include "PathfindingService.h"
#include "Worker.h"
#include "UnitUpgradeState.h"
#include "StrategicSystems.h"

class Game
{
public:
    bool turnBased = true;
    tactics::Battle battle;
    bool audioEnabled = true;
    enum class Cue { None, Order, Turn };
    Cue cue = Cue::None;
    bool gameWin = false;
    mapgenerator gm;
    static constexpr int horizontalTiles = config::MapTilesX;
    unsigned terrainVersion = 0;
    sf::Vector2i cursor{-1, -1};
    sf::Vector2i pressedAt{-1, -1};
    std::string notice;
    float noticeUntil = 0.f;
    int speed = 1;
    bool showDrill = true;
    bool quitConfirmVisible = false;

    std::unique_ptr<Headquarters> Base_red;
    std::unique_ptr<Headquarters> Base_blue;

    GridCell Red_baseP;
    GridCell Blue_baseP;

    std::list<std::unique_ptr<MoveableUnit>> playerUnits;
    std::list<std::unique_ptr<MoveableUnit>> enemyUnits;
    std::vector<Worker> workers;
    std::vector<Building> buildings;

    Effects effects;
    std::array<int, 2> reserveType{};
    std::array<float, 2> reserveCooldown{};
    std::array<float, 2> transferCooldown{};
    int playerReserves = 0;
    float bestLinkSeconds = 0.f;
    struct LaneRelay {
        GridCell point{};
        strategy::RelayState state;
    };
    std::array<LaneRelay, lane::Count> laneRelays{};
    std::array<float, 2> surgeCooldown{};
    std::array<float, 2> surgeRemaining{};
    std::array<int, 2> surgeLane{{-1, -1}};
    int playerCommand = config::StartingCommand;
    int aiCommand = config::StartingCommand;
    std::array<std::array<bool, lane::Count>, 2> guardRelay{};
    strategy::SignalLink signalLink;
    bool wonByLink = false;
    float linkOpensIn() const { return quickMatch ? 0.f : std::max(0.f, strategy::StandardLinkStart - gameTimeSeconds); }
    bool helpVisible = false;
    bool tutorialVisible = false;
    int tutorialStep = 0;
    bool gamePaused = false;
    bool restartConfirmVisible = false;
    bool debugLogging = false;
    bool externalAIControl = false;
    bool quickMatch = false;
    bool easyAI = false;
    float incomeTimer = 0.f;
    float playerBaseAttackTimer = 0.f;
    float aiBaseAttackTimer = 0.f;
    float playerBaseShieldTimer = 0.f;
    float aiBaseShieldTimer = 0.f;
    float playerEmergencyTrainTimer = 0.f;
    float aiEmergencyTrainTimer = 0.f;
    int playerReliefCharges = config::ComebackReliefCharges;
    int aiReliefCharges = config::ComebackReliefCharges;
    std::array<float, lane::Count> playerLaneRebuildReady{};
    std::array<float, lane::Count> aiLaneRebuildReady{};
    float gameTimeSeconds = 0.f;
    double realtimeAccumulator = 0.0;
    float debugSummaryTimer = 0.f;
    AIController aiController;
    PathfindingService pathfinding;
    int nextEntityId = 1;
    int nextPathRequestId = 1;
    int pathGeneration = 1;
    int playerUpgradeLevel = 0;
    int aiUpgradeLevel = 0;
    int playerEconomyLevel = 0;
    int aiEconomyLevel = 0;
    bool perkOverlayVisible = false;
    bool autoChooseRewards = false;
    int rewardSequence = 0;
    bool rewardChoicesGenerated = false;
    unsigned int matchSeedOverride = 0;
    unsigned int currentMatchSeed = 0;
    std::mt19937 rewardRng{0xC0FFEEu};
    int playerRewardRerolls = 0;
    int playerSelectedLane = lane::Mid;
    int playerRelayCaptures = 0;
    int playerSurgesUsed = 0;
    int playerUnitsQueued = 0;
    int aiSelectedLane = lane::Mid;
    std::array<int, perk::Count> playerPerkLevels{};
    std::array<int, perk::Count> aiPerkLevels{};
    std::array<PerkChoice, 3> perkChoices{};
    UnitMasteryState playerMastery;
    UnitMasteryState aiMastery;

    Game();
    void startMatch();
    bool deployReserve(int team, int laneIndex);
    bool transferLane(int team, int destination);
    int laneStrength(int team, int laneIndex) const;
    void issueOrder(const GameOperation& order);
    void input(sf::Vector2i mouse, const sf::Event& event);

    std::vector<std::vector<int>> maze;
    std::vector<MapPos> tiles;

    int gameSceneState = SCENE_START;
    bool gameOver = false;

    void advanceBattle(float dt);
    void updateRealtime(float dt);
    void advanceRealtime(float elapsedSeconds, bool continueAfterMatch = false);
    void updateRealtimeEconomy(float dt);
    void updateDebugSummary(float dt);
    void initializeRelays();
    void updateStrategicSystems(float dt);
    int heldRelayCount(int team) const;
    bool isSurgeActive(int team, int laneIndex) const;
    float surgeDamageMultiplier(int team, int laneIndex) const;
    bool canTriggerSurge(int team, int laneIndex) const;
    bool triggerSurge(int team, int laneIndex);

    void startInput(sf::Vector2i mouse, const sf::Event& event);
    void battleInput(sf::Vector2i mouse, const sf::Event& event);
    void paintLanePathTiles();
    void refreshFieldDrill();
    bool battleClockRunning() const;
    void addFloatingText(sf::Vector2f position, const std::string& value, sf::Color color,
                         unsigned int size = 15, float delay = 0.f);
    bool handleLaneInput(sf::Vector2i mouse, const sf::Event& event);
    void syncMazeFromTiles();
    void setTileID(int x, int y, tile::ID id);
    bool isBlockingTile(tile::ID id) const;
    bool isMapCell(int x, int y) const;
    bool isCellWalkableForUnit(int x, int y) const;
    bool isCellReservedForSpawn(int x, int y) const;
    bool isBuildableCell(int x, int y) const;
    bool isBuildSiteInInfluence(int team, GridCell point) const;
    bool hasLineOfSight(GridCell from, GridCell to) const;
    bool hasLineOfSightForTower(GridCell from, GridCell to, int towerTeam) const;
    bool canUnitStepInto(const MoveableUnit& unit, GridCell point) const;

    void clear();

    void setBase();
    void updateWorkers(float dt);
    void updateProduction(float dt);
    void updateDefenseTowers(float dt);
    void updateBaseDefenses(float dt);
    void updateComebackTimers(float dt);
    void updateEmergencyBaseTraining(float dt);
    void cleanupDestroyedBuildings();
    void cleanupDestroyedUnits();
    int resourceIncome(int team) const;
    int economyLevelForTeam(int team) const;
    int economyUpgradeCost(int team) const;
    int completedBuildingCount(int team, int type) const;
    int unitCost(int name) const;
    int totalBuildingCount(int team, int type) const;
    int buildingCap(int team, int type) const;
    int upgradeCostForNextLevel(int team) const;
    int unitsNearPoint(int team, GridCell point, int radius) const;
    int commandForTeam(int team) const;
    float damageMultiplier(int team) const;
    float unitDamageMultiplier(int team, int unitName) const;
    int unitMaxHealth(int team, int unitName) const;
    float unitHealthMultiplier(int team, int unitName) const;
    float unitBuildingDamageMultiplier(int team, int unitName) const;
    float unitDamageTakenMultiplier(int team, int unitName) const;
    float cavalryChargeDamageMultiplier(int team) const;
    int unitAttackRange(int team, int unitName) const;
    int unitMasteryLevel(int team, int unitName) const;
    int unitMasteryUpgradeCost(int team, int unitName) const;
    bool canUpgradeUnitMastery(int team, int unitName) const;
    bool upgradeUnitMastery(int team, int unitName);
    bool counterApplies(int attackerTeam, int attackerUnitName, int defenderTeam, int defenderUnitName) const;
    int additionalAttackTargets(int team, int unitName) const;
    float additionalTargetDamageMultiplier(int team, int unitName) const;
    bool unitTauntsNearbyEnemies(int team, int unitName) const;
    float siegeDamageTakenMultiplier(int team, int unitName) const;
    float baseDamageTakenMultiplier(int attackerUnitName, int defenderTeam) const;
    float structureDamageEscalation() const;
    bool finalAssaultActive() const;
    float escalationStartSeconds() const;
    float finalAssaultStartSeconds() const;
    float finalAssaultMoveStepMultiplier() const;
    float finalAssaultAttackCooldownMultiplier() const;
    float baseShieldSecondsForTeam(int team) const;
    float teamTrainTimeMultiplier(int team) const;
    float miningIncomeMultiplier(int team) const;
    int defenseTowerRange(int team) const;
    int selectedLaneForTeam(int team) const;
    GridCell laneWaypoint(int team, int laneIndex, int stage) const;
    GridCell laneRallyPoint(int team, int laneIndex, int stage) const;
    GridCell laneDefensePoint(int team, int laneIndex) const;
    bool hasUnitCapacity(int team) const;
    bool isUnitUnlocked(int team, int name) const;
    bool canQueueUnit(int team, int name) const;
    bool enqueueUnit(int team, int name);
    bool executeOperation(int team, const GameOperation& operation);
    std::string describeOperation(const GameOperation& operation) const;
    bool upgradeTeam(int team);
    bool upgradeEconomy(int team);
    void syncWorkersForEconomy(int team);
    void awardKillBounty(int receiverTeam, int defeatedUnitName, GridCell point, float delay = 0.f);
    bool canRebuildLane(int team, int laneIndex) const;
    GridCell findAutoBuildSite(int team, int type, int laneIndex) const;
    Building* chooseBuildingTarget(MoveableUnit& unit);
    GridCell chooseStrategicRallyPoint(MoveableUnit& unit);
    bool canAttackBuilding(const MoveableUnit& unit, const Building& building) const;
    void autoAttackBuilding(MoveableUnit& unit, Building& building);
    void applyStructureLossRelief(const Building& destroyed);
    void resetWorkersForBuilding(int buildingId);
    void maybeGrantReward(int team, const std::string& reason);
    void buildRewardChoices();
    void rerollRewardChoices();
    void applyRewardChoice(int index);
    void applyPerk(int team, int type);
    int perkLevel(int team, int type) const;
    void logEvent(const std::string& message) const;
    void logDebugSummary() const;
    void assignWorkers();
    int workerCount(int team) const;
    int assignedWorkerCount(int buildingId) const;
    Worker* findIdleWorker(int team);
    Worker* findWorkerById(int id);
    Building* findBuildingById(int id);
    void assignWorkerToBuilding(Worker& worker, Building& building);
    void updateWorkerTravel(Worker& worker, GridCell target, float dt);
    GridCell workerSpawnPoint(int team) const;
    GridCell findBuildStandPoint(const Building& building) const;
    GridCell findAttackStandPoint(const MoveableUnit& unit, const Building& building) const;
    GridCell findSpawnPointAround(GridCell anchor) const;
    void createStartingWorkers();
    void createWorker(int team, GridCell point);
    bool createUnit(int team, int name, int x, int y, int laneIndex = lane::Mid);
    bool canCreateUnitAt(int team, int name, int x, int y) const;
    void addTurnIncome(int team);
    int unitsInCommandZone(int attackingTeam) const;
    void applyCommandZonePressure(int attackingTeam);
    MoveableUnit* findMoveableUnitById(int id);
    void requestPathForUnit(MoveableUnit& unit, GridCell goal);
    void requestPathForWorker(Worker& worker, GridCell goal);
    void applyPathResults();

    bool spawnUnit(int team, int name, int x, int y);

private:
    std::shared_ptr<const Astar::Maze> pathMap;
    std::shared_ptr<const Astar::Maze> pathSnapshot();
    bool requestBuilding(int team, int type, GridCell site, bool starting = false);
};
