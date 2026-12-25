#include <iostream>
#include "Game.h"
#include "GameInternal.h"
#include "AutoCombat.h"

#include <algorithm>
#include <cmath>

using namespace game_internal;

void Game::advanceBattle(float dt)
{
    if (!battleClockRunning()) return;
    if (!turnBased) { advanceRealtime(dt); return; }
    // Only the current animation and the opponent's queued actions use time.
    // No economy, pathfinding, scoring or AI runs while the player thinks.
    if (battle.interactive() && effects.attacks.empty()) return;
    const int side = battle.side;
    const bool wasBusy = battle.busy();
    gameTimeSeconds += std::clamp(dt,0.f,.08f);
    battle.update(gameTimeSeconds,effects);
    effects.expire(gameTimeSeconds);
    // A press during the opponent's turn must not commit a new order on release.
    if (side != battle.side || (wasBusy && !battle.busy())) pressedAt = {-1,-1};
    if (side != battle.side) cue = Cue::Turn;
    if (battle.winner >= 0) {
        gameWin = battle.winner == PLAYER;
        gameOver = true;
        gameSceneState = SCENE_GAMEOVER;
        cue = Cue::Turn;
    }
}

void Game::updateRealtime(float dt)
{
    if (turnBased) return;
    gameTimeSeconds += dt;
    effects.expire(gameTimeSeconds);
    applyPathResults();
    cleanupDestroyedBuildings();
    updateStrategicSystems(dt);
    updateComebackTimers(dt);
    updateRealtimeEconomy(dt);
    if (!externalAIControl) {
        aiController.update(*this, dt);
    }
    assignWorkers();
    updateWorkers(dt);
    updateProduction(dt);
    updateEmergencyBaseTraining(dt);
    updateDefenseTowers(dt);
    updateBaseDefenses(dt);
    realtime::updateAutoCombat(*this, dt);
    cleanupDestroyedUnits();
    if (!gameOver && Base_red && Base_blue) {
        if (linkOpensIn() <= 0.f) signalLink.advance(heldRelayCount(PLAYER), heldRelayCount(AI), dt);
        if (signalLink.team == PLAYER) bestLinkSeconds = std::max(bestLinkSeconds, signalLink.seconds);
        const bool hqDestroyed = Base_red->Health <= 0 || Base_blue->Health <= 0;
        if (hqDestroyed || signalLink.complete()) {
            wonByLink = !hqDestroyed;
            gameWin = wonByLink ? signalLink.team == PLAYER : Base_red->Health > 0;
            gameOver = true;
            gameSceneState = SCENE_GAMEOVER;
            logEvent(std::string(gameWin ? "player" : "ai") + " won by " + (wonByLink ? "signal link" : "HQ"));
        }
    }
    cleanupDestroyedBuildings();
    updateDebugSummary(dt);
}

void Game::advanceRealtime(float elapsedSeconds, bool continueAfterMatch)
{
    if (turnBased || (!continueAfterMatch && !battleClockRunning())) return;
    const double fixedStep = static_cast<double>(realtime::SimulationStepSeconds);
    realtimeAccumulator += static_cast<double>(std::clamp(elapsedSeconds, 0.f, realtime::MaxFrameAdvanceSeconds));

    int steps = 0;
    while ((!gameOver || continueAfterMatch) && realtimeAccumulator + 1e-9 >= fixedStep && steps < realtime::MaxSimulationStepsPerFrame) {
        updateRealtime(realtime::SimulationStepSeconds);
        realtimeAccumulator -= fixedStep;
        ++steps;
    }

    if (steps == realtime::MaxSimulationStepsPerFrame && realtimeAccumulator >= fixedStep) {
        realtimeAccumulator = std::fmod(realtimeAccumulator, fixedStep);
    }
}

void Game::updateComebackTimers(float dt)
{
    playerBaseShieldTimer = std::max(0.f, playerBaseShieldTimer - dt);
    aiBaseShieldTimer = std::max(0.f, aiBaseShieldTimer - dt);
}

void Game::updateRealtimeEconomy(float dt)
{
    incomeTimer += dt;
    if (incomeTimer < realtime::EconomyTickSeconds) return;
    incomeTimer -= realtime::EconomyTickSeconds;
    for (int team : {PLAYER, AI}) {
        addTurnIncome(team);
        applyCommandZonePressure(team);
    }
}

void Game::logEvent(const std::string& message) const
{
    if (!debugLogging) {
        return;
    }
    std::clog << "[tbs " << static_cast<int>(std::round(gameTimeSeconds)) << "s] " << message << '\n';
}

void Game::logDebugSummary() const
{
    if (!debugLogging) {
        return;
    }
    std::clog << "[tbs " << static_cast<int>(std::round(gameTimeSeconds)) << "s] "
        << "player cmd=" << playerCommand
        << " eco=" << playerEconomyLevel
        << " rax=" << completedBuildingCount(PLAYER, building::Barracks) << "/" << buildingCap(PLAYER, building::Barracks)
        << " tower=" << totalBuildingCount(PLAYER, building::DefenseTower)
        << " level=" << playerUpgradeLevel
        << " base=" << (Base_red ? Base_red->Health : 0)
        << " shield=" << static_cast<int>(std::ceil(playerBaseShieldTimer))
        << " army=" << playerUnits.size()
        << " mix=" << countUnitsNamed(playerUnits, UName::INFANTRY) << "/"
        << countUnitsNamed(playerUnits, UName::SHOOTER) << "/"
        << countUnitsNamed(playerUnits, UName::CAVALRY) << "/"
        << countUnitsNamed(playerUnits, UName::SIEGE) << "/"
        << countUnitsNamed(playerUnits, UName::GUARDIAN)
        << " push=" << unitsNearPoint(PLAYER, Blue_baseP, 13)
        << " | ai cmd=" << aiCommand
        << " eco=" << aiEconomyLevel
        << " rax=" << completedBuildingCount(AI, building::Barracks) << "/" << buildingCap(AI, building::Barracks)
        << " tower=" << totalBuildingCount(AI, building::DefenseTower)
        << " level=" << aiUpgradeLevel
        << " base=" << (Base_blue ? Base_blue->Health : 0)
        << " shield=" << static_cast<int>(std::ceil(aiBaseShieldTimer))
        << " army=" << enemyUnits.size()
        << " mix=" << countUnitsNamed(enemyUnits, UName::INFANTRY) << "/"
        << countUnitsNamed(enemyUnits, UName::SHOOTER) << "/"
        << countUnitsNamed(enemyUnits, UName::CAVALRY) << "/"
        << countUnitsNamed(enemyUnits, UName::SIEGE) << "/"
        << countUnitsNamed(enemyUnits, UName::GUARDIAN)
        << " push=" << unitsNearPoint(AI, Red_baseP, 13)
        << '\n';
}

void Game::updateDebugSummary(float dt)
{
    if (!debugLogging) {
        return;
    }
    debugSummaryTimer += dt;
    if (debugSummaryTimer >= 10.f) {
        debugSummaryTimer -= 10.f;
        logDebugSummary();
    }
}

bool Game::battleClockRunning() const
{
    return gameSceneState == SCENE_GAME && !gameOver && !perkOverlayVisible && !helpVisible
        && !gamePaused && !restartConfirmVisible && !quitConfirmVisible;
}

void Game::cleanupDestroyedUnits()
{
    const auto removeDead = [this](std::list<std::unique_ptr<MoveableUnit>>& units, int bountyReceiver) {
        for (auto it = units.begin(); it != units.end(); ) {
            MoveableUnit& unit = **it;
            if (!unit.isdead()) {
                ++it;
                continue;
            }

            const float delay = effects.fall(gameTimeSeconds, unit);
            awardKillBounty(bountyReceiver, unit.unitName, GridCell(unit.x, unit.y), delay);
            it = units.erase(it);
        }
    };

    // Unit death is simulation state, not rendering state. Keeping cleanup here
    // makes CLI simulations, AI training, and the visible game follow one path.
    removeDead(playerUnits, AI);
    removeDead(enemyUnits, PLAYER);
}
