#include "Frontend.h"
#include "TacticalLayout.h"
#include "ScriptedPlan.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char** argv) try
{
    namespace fs = std::filesystem;
    const fs::path folder = argc > 1 ? argv[1] : "previews";
    fs::create_directories(folder);
    Game game;
    game.pathfinding.setExecutionMode(PathfindingService::ExecutionMode::Synchronous);
    game.easyAI = true;
    ui::Frontend view(game);
    const auto save = [&](const char* name) {
        view.draw(1.4f);
        const auto file = folder / (std::string(name)+".png");
        // Saving after an upload must restore Cairo byte order. Repeated
        // reads must not swap channels a second time.
        const auto first=view.pixels()[0];
        if (first!=view.pixels()[0]) throw std::runtime_error("Reading the frame modified it");
        view.save(file.string());
        const auto* pixels = view.pixels();
        // Catch channel swaps in the native upload path, which a saved PNG would hide.
        if (std::string(name) == "menu") {
            const auto x = static_cast<unsigned>(ui::deploy.position.x) + 12;
            const auto y = static_cast<unsigned>(ui::deploy.position.y) + 12;
            const auto* p = pixels + 4 * (y * config::WindowWidth + x);
            if (sf::Color(p[0], p[1], p[2], p[3]) != ui::gold)
                throw std::runtime_error("Unexpected RGBA value on the deploy button");
        }
        std::cout << file << '\n';
    };
    save("menu");
    game.helpVisible = true;
    save("manual");
    const auto key=[&](sf::Keyboard::Key k) { game.input({},sf::Event::KeyPressed{k}); };
    using Key=sf::Keyboard::Key;
    game.matchSeedOverride = 304;
    game.startMatch();
    save("ridge");
    key(Key::R);
    key(Key::D);
    save("deployment");
    key(Key::D);
    save("lakes");
    game.matchSeedOverride = 303;
    game.startMatch();
    save("tactics");
    key(Key::E);
    save("town");
    key(Key::Num1);
    key(Key::E);
    for (int i=0; i<4; ++i) {
        if (!game.battle.assist(game.gameTimeSeconds)) break;
        while (game.battle.busy()) game.advanceBattle(.025f);
    }
    game.battle.endTurn(game.gameTimeSeconds);
    for (int i=0; game.battle.side==AI && i<1000; ++i) game.advanceBattle(.025f);
    if (game.battle.side!=PLAYER || game.battle.round!=2) throw std::runtime_error("Turn transition failed");
    save("second-round");
    if (game.battle.assist(game.gameTimeSeconds)) {
        for (int i=0; i<80 && game.battle.busy(); ++i) {
            game.advanceBattle(.02f);
            if (!game.effects.attacks.empty() && game.gameTimeSeconds>game.effects.attacks.back().hitTime()+.035f) {
                save("tactics-hit");
                break;
            }
        }
    }
    for (int i=0;i<100 && game.battle.busy();++i) game.advanceBattle(.025f);
    key(Key::E);
    key(Key::Num2);
    key(Key::Enter);
    for (int i=0;i<1000 && game.battle.side==AI;++i) game.advanceBattle(.025f);
    key(Key::E);
    key(Key::Num4);
    if (game.battle.towns[game.battle.focusTown].caravan!=2)
        throw std::runtime_error("Could not develop a trading post using the economy panel");
    save("trade");
    game.turnBased=false;
    game.easyAI=false;
    game.startMatch();
    save("opening");
    // Use actual orders, spawns, combat and objective timers for the match preview.
    game.autoChooseRewards = true;
    game.tutorialVisible = false;
    runScriptedSimulation(game, ScriptedPlan::Balanced, true, false, 250.f, .1f);
    // The standard library can shuffle rewards differently on other platforms.
    // If the first run has ended, show the first engagement on this seed instead.
    if (game.gameOver) {
        game.startMatch();
        game.tutorialVisible = false;
        runScriptedSimulation(game, ScriptedPlan::Balanced, true, false, 24.f, .1f);
    }
    if (!game.battleClockRunning() || game.gameTimeSeconds < 20.f)
        throw std::runtime_error("Expected a live battle in the preview");
    game.executeOperation(PLAYER, {gameop::SelectLane, lane::Mid});
    if (game.canTriggerSurge(PLAYER, lane::Mid)) {
        game.executeOperation(PLAYER, {gameop::TacticalSurge, lane::Mid});
        game.advanceRealtime(.15f);
    }
    save("battle");
    game.gamePaused = true;
    save("pause");
    game.restartConfirmVisible = true;
    save("restart");
    game.gamePaused = game.restartConfirmVisible = false;
    game.buildRewardChoices();
    game.playerRewardRerolls = config::RewardRerollsPerChoice;
    game.perkOverlayVisible = true;
    save("reward");
    game.applyRewardChoice(0);
    // Force both verdicts so a single run covers both result layouts.
    game.gameTimeSeconds = std::max(game.gameTimeSeconds, strategy::StandardLinkStart + strategy::LinkSeconds);
    game.bestLinkSeconds = strategy::LinkSeconds;
    game.gameSceneState = SCENE_GAMEOVER;
    game.gameWin = game.wonByLink = true;
    save("victory");
    game.gameWin = game.wonByLink = false;
    save("defeat");
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
