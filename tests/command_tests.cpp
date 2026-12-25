#include "Game.h"
#include "FieldUI.h"
#include "UnitDefinition.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
    using Key = sf::Keyboard::Key;

    void require(bool condition, const char* reason)
    {
        if (!condition) {
            std::cerr << reason << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    void key(Game& game, Key code, bool shift = false)
    {
        sf::Event::KeyPressed event{code};
        event.shift = shift;
        game.input({}, event);
    }

    void openings(Game& game)
    {
        for (unsigned seed = 1; seed <= 48; ++seed) {
            game.matchSeedOverride = seed;
            game.reserveType[PLAYER] = seed % reserveTypes;
            game.startMatch();
            for (int team : {PLAYER, AI}) {
                const auto& squad = reserveSquads[game.reserveType[team]];
                const int line = (seed / reserveTypes) % lane::Count;
                require(game.completedBuildingCount(team, building::Barracks) == 1, "Missing opening barracks");
                require(game.executeOperation(team, {gameop::DeployReserve, line}), "Blocked opening");
                require(!game.executeOperation(team, {gameop::DeployReserve, (line+1)%lane::Count}),
                        "Changing lanes must not bypass the shared cooldown");
                require(game.laneStrength(team, line) == squad.count && game.commandForTeam(team) == config::StartingCommand,
                        "A free reserve must deploy the entire selected formation");
                for (const auto& unit : team == PLAYER ? game.playerUnits : game.enemyUnits)
                    require(unit->unitName == squad.unit && unit->deploymentReadyTime == 0.f, "Unexpected reserve unit or delay");
            }
        }

        game.startMatch();
        const int front = game.Base_red->x + 2;
        const int row = game.Base_red->y + 1;
        for (int x = front; x <= front+3; ++x)
            for (int y = row-2; y <= row+2; ++y) game.setTileID(x, y, tile::Mount);
        game.setTileID(front, row, tile::Path);
        require(!game.deployReserve(PLAYER, lane::Mid) && game.playerUnits.empty() && !game.reserveCooldown[PLAYER],
                "One free tile must not deploy or charge half a squad");
        game.setTileID(front+1, row, tile::Path);
        require(game.deployReserve(PLAYER, lane::Mid), "A failed deployment must be retryable");
        game.updateStrategicSystems(strategy::ReserveInterval);
        require(game.reserveCooldown[PLAYER] == 0, "Reserve cooldown must expire");
    }

    void transfer(Game& game)
    {
        game.startMatch();
        require(!game.executeOperation(PLAYER, {gameop::TransferLane, lane::Top}), "Cannot transfer an empty lane");
        key(game, Key::R);
        key(game, Key::Num1);
        auto& unit = *game.playerUnits.front();
        unit.realtimeAttackTimer = .25f;
        unit.deploymentReadyTime = 5.f;
        const GridCell from(unit.x,unit.y);
        game.requestPathForUnit(unit, game.laneRelays[lane::Mid].point);
        require(unit.pendingPathRequest != 0, "Test must have an outstanding path");
        require(!game.executeOperation(PLAYER, {gameop::TransferLane, -1}), "Invalid lane must be rejected");
        key(game, Key::A, true);
        game.applyPathResults();
        require(game.playerSelectedLane == lane::Top && game.laneStrength(PLAYER, lane::Top) == 2,
                "Shift+A transfers the whole active group");
        require(unit.mypath.empty() && !unit.pendingPathRequest && unit.nextRallyStage == 2,
                "The old path must be discarded even if it finishes after a transfer");
        require(unit.x == from.x && unit.y == from.y && unit.realtimeAttackTimer == .25f && unit.deploymentReadyTime == 5.f,
                "Changing orders must not teleport, skip cooldowns or release a mustering soldier");
        game.updateProduction(.05f);
        require(game.buildings.front().production.activeLane == lane::Mid, "A training order keeps its original lane");
        key(game, Key::D, true);
        require(game.playerSelectedLane == lane::Top, "Cooldown must block a second transfer");
        game.updateStrategicSystems(strategy::TransferInterval);
        const auto p = game.laneRelays[lane::Bot].point;
        const sf::Vector2i click(p.x*config::TileSize+12, config::MapTop+p.y*config::TileSize+12);
        game.input(click, sf::Event::MouseButtonPressed{sf::Mouse::Button::Right, click});
        require(game.playerSelectedLane == lane::Bot && game.laneStrength(PLAYER, lane::Bot) == 2,
                "Right-clicking a relay uses the same transfer rules");
        game.updateStrategicSystems(strategy::TransferInterval);
        game.gameTimeSeconds = game.finalAssaultStartSeconds();
        require(!game.transferLane(PLAYER,lane::Mid) && !game.executeOperation(PLAYER,{gameop::GuardRelay,lane::Bot}),
                "Final assault overrides guard and transfer");
    }

    void overlays(Game& game)
    {
        game.startMatch();
        key(game, Key::X);
        key(game, Key::Tab);
        require(!game.tutorialVisible && game.speed == 2, "Speed and coach toggles");
        game.input({},sf::Event::FocusLost{});
        key(game, Key::R);
        game.advanceRealtime(.2f);
        require(game.gamePaused && game.gameTimeSeconds == 0.f && !game.playerReserves, "Focus loss freezes time and orders");
        key(game, Key::Space);
        key(game, Key::R);
        key(game, Key::C);
        key(game, Key::T);
        require(!game.battleClockRunning() && game.playerUpgradeLevel == 0, "Restart prompt must consume commands");
        key(game, Key::N);
        require(game.battleClockRunning() && game.playerReserves == 1, "Cancel keeps the match");
        key(game, Key::T);
        require(game.perkOverlayVisible && game.playerRewardRerolls == 1, "Tech opens the card draw");
        key(game, Key::R);
        key(game, Key::R);
        require(game.playerRewardRerolls == 0 && game.rewardSequence == 2 && game.playerReserves == 1, "One reroll per draw");
        key(game, Key::Num1);
        require(!game.perkOverlayVisible && game.playerUnitsQueued == 0, "Reward key cannot also buy a unit");
        key(game, Key::C);
        key(game, Key::Y);
        require(game.battleClockRunning() && game.playerReserves == 0 && game.reserveCooldown[PLAYER] == 0 &&
                game.playerUnits.empty() && game.speed == 1 && game.playerUpgradeLevel == 0, "Restart clears battle state");
        key(game, Key::Escape);
        key(game, Key::M);
        key(game, Key::Y);
        require(game.gameSceneState == SCENE_START && !game.battleClockRunning(), "Leave returns to briefing");
    }

    void objectives(Game& game)
    {
        game.startMatch();
        for (int i : {lane::Top, lane::Bot}) game.laneRelays[i].state = {100.f, PLAYER};
        game.gameTimeSeconds = strategy::StandardLinkStart - 1.f;
        game.advanceRealtime(.25f);
        require(game.signalLink.seconds == 0 && game.heldRelayCount(PLAYER) == 2, "Early control earns income only");
        game.gameTimeSeconds = strategy::StandardLinkStart;
        game.advanceRealtime(.25f);
        require(game.signalLink.team == PLAYER && game.signalLink.seconds > 0, "Standard link window must open");
        game.laneRelays[lane::Top].state = {};
        game.advanceRealtime(.1f);
        require(game.signalLink.seconds == 0, "Loss of majority resets progress");
        game.quickMatch = true;
        game.startMatch();
        for (int i : {lane::Mid,lane::Bot}) game.laneRelays[i].state = {-100.f, AI};
        game.advanceRealtime(.1f);
        require(game.signalLink.team == AI, "Blitz opens transmission immediately");
        game.quickMatch = false;

        game.startMatch();
        for (int team : {PLAYER, AI}) {
            const auto target = team == PLAYER ? game.Blue_baseP : game.Red_baseP;
            const int x = team == PLAYER ? target.x-3 : target.x+4;
            game.setTileID(x, target.y, tile::Path);
            require(game.createUnit(team, UName::INFANTRY, x, target.y), "Siege test unit");
            require(game.unitsInCommandZone(team) == 1, "Both HQ zones must use the same footprint");
            game.applyCommandZonePressure(team);
        }
        require(game.Base_red->Health == config::BaseHealth - config::CommandZoneDamagePerUnit &&
                game.Base_red->Health == game.Base_blue->Health, "Symmetric siege damage");
        game.Base_blue->Health = 1;
        game.incomeTimer = realtime::EconomyTickSeconds;
        game.advanceRealtime(.1f);
        require(game.gameOver && game.gameWin && !game.wonByLink, "A siege can win on the supply tick");
    }

    void upgrades(Game& game)
    {
        game.startMatch();
        game.autoChooseRewards = true;
        game.playerCommand = config::MaxCommand;
        game.deployReserve(PLAYER,lane::Mid);
        const auto& veteran = *game.playerUnits.front();
        for (int i = 0; i < 8; ++i) {
            require(game.upgradeTeam(PLAYER) && game.upgradeUnitMastery(PLAYER,UName::INFANTRY), "Affordable upgrades");
            require(veteran.maxHealth() == game.unitMaxHealth(PLAYER,UName::INFANTRY) && veteran.Health == veteran.maxHealth(),
                    "Repeated upgrades must not accumulate rounding error");
        }
    }
}

int main()
{
    Game game;
    game.turnBased = false;
    game.debugLogging = false;
    game.externalAIControl = true;
    game.pathfinding.setExecutionMode(PathfindingService::ExecutionMode::Synchronous);
    openings(game);
    transfer(game);
    overlays(game);
    objectives(game);
    upgrades(game);
}
