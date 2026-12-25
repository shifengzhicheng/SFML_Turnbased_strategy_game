#include "Game.h"
#include "FieldUI.h"
#include "TacticalLayout.h"
#include "GameNames.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
    using Key = sf::Keyboard::Key;

    struct Input
    {
        const sf::Event::KeyPressed* key;
        const sf::Event::MouseButtonReleased* release;
        const Game& game;
        sf::Vector2i mouse;

        Input(const Game& game, sf::Vector2i pos, const sf::Event& e)
            : key(e.getIf<sf::Event::KeyPressed>()), release(e.getIf<sf::Event::MouseButtonReleased>()),
              game(game), mouse(pos) {}

        bool pressed(Key code) const { return key && key->code == code; }
        bool clicked(ui::Box area) const
        {
            return release && release->button == sf::Mouse::Button::Left &&
                   ui::clicked(area, game.pressedAt, mouse);
        }
        bool action(ui::Box area, Key code) const { return pressed(code) || clicked(area); }
    };

    constexpr std::array numbers{Key::Num1, Key::Num2, Key::Num3, Key::Num4, Key::Num5};
    constexpr std::array laneKeys{Key::A, Key::S, Key::D};
}

void Game::input(sf::Vector2i mouse, const sf::Event& event)
{
    cursor = mouse;
    if (event.is<sf::Event::FocusLost>()) {
        pressedAt = {-1, -1};
        if (battleClockRunning()) gamePaused = true;
        return;
    }
    if (const auto* down = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (down->button == sf::Mouse::Button::Left) pressedAt = mouse;
    }
    if (event.is<sf::Event::KeyPressed>()) pressedAt = {-1, -1};
    const Input in(*this, mouse, event);
    if (in.pressed(Key::L)) {
        audioEnabled = !audioEnabled;
        cue = Cue::Order;
        return;
    }
    if (gameSceneState == SCENE_START) startInput(mouse, event);
    else if (gameSceneState == SCENE_GAME) battleInput(mouse, event);
    else {
        if (in.action(ui::deploy, Key::Enter) || in.pressed(Key::C)) startMatch();
        else if (in.action(ui::manual, Key::Escape)) gameSceneState = SCENE_START;
    }
    if (event.is<sf::Event::MouseButtonReleased>()) pressedAt = {-1, -1};
}

void Game::startInput(sf::Vector2i mouse, const sf::Event& event)
{
    const Input in(*this, mouse, event);
    if (helpVisible) {
        if (in.action(ui::close, Key::H) || in.pressed(Key::Escape)) helpVisible = false;
        return;
    }
    if (in.action(ui::mode,Key::G)) turnBased = !turnBased;
    if (in.clicked(ui::audio)) audioEnabled = !audioEnabled;
    if (in.action(ui::mode,Key::G) || in.clicked(ui::audio) || in.action(ui::pace,Key::P) ||
        in.action(ui::opponent,Key::O) || in.action(ui::drill,Key::Tab) || in.action(ui::manual,Key::H))
        cue=Cue::Order;
    for (int i = 0; i < reserveTypes; ++i)
        if (in.action(ui::squad(i), numbers[i])) { reserveType[PLAYER] = i; cue=Cue::Order; }
    if (in.action(ui::pace, Key::P)) quickMatch = !quickMatch;
    if (in.action(ui::opponent, Key::O)) easyAI = !easyAI;
    if (in.action(ui::drill, Key::Tab)) showDrill = !showDrill;
    if (in.action(ui::manual, Key::H)) helpVisible = true;
    if (in.action(ui::deploy, Key::Enter)) startMatch();
}

void Game::battleInput(sf::Vector2i mouse, const sf::Event& event)
{
    const Input in(*this, mouse, event);
    if (perkOverlayVisible) {
        for (int i = 0; i < static_cast<int>(perkChoices.size()); ++i) {
            if (in.action(ui::reward(i), numbers[i]) || (i == 0 && in.pressed(Key::Enter))) {
                applyRewardChoice(i);
                return;
            }
        }
        if (in.action(ui::reroll, Key::R)) rerollRewardChoices();
        return;
    }
    if (quitConfirmVisible || restartConfirmVisible) {
        if (in.action(ui::confirm, Key::Y)) {
            if (quitConfirmVisible) {
                gameSceneState = SCENE_START;
                quitConfirmVisible = gamePaused = false;
            } else startMatch();
        } else if (in.action(ui::cancel, Key::N) || in.pressed(Key::Escape)) {
            quitConfirmVisible = restartConfirmVisible = false;
        }
        return;
    }
    if (helpVisible) {
        if (in.action(ui::close, Key::H) || in.pressed(Key::Escape)) helpVisible = false;
        return;
    }
    if (gamePaused) {
        if (in.action(ui::resume, Key::Escape) || in.pressed(Key::Space)) gamePaused = false;
        else if (in.action(ui::restart, Key::C)) restartConfirmVisible = true;
        else if (in.action(ui::leave, Key::M)) quitConfirmVisible = true;
        return;
    }
    if (in.action(ui::pause, Key::Escape) || in.pressed(Key::Space)) { gamePaused = true; return; }
    if (in.action(ui::help, Key::H)) { helpVisible = true; return; }
    if (in.pressed(Key::C)) { restartConfirmVisible = true; return; }
    if (in.action(ui::speed, Key::X)) { speed = 3 - speed; return; }
    if (turnBased) {
        namespace board = ui::board;
        if (in.clicked(board::sound)) { audioEnabled = !audioEnabled; cue = Cue::Order; return; }
        if (!battle.interactive()) return;
        if (battle.opening && in.action(board::shuffle,Key::R)) {
            if (++currentMatchSeed==0) currentMatchSeed=1;
            ++terrainVersion;
            battle.start(currentMatchSeed,reserveType[PLAYER],easyAI,quickMatch);
            cue=Cue::Order;
            return;
        }
        bool ok=false;
        if ((battle.deploying || battle.managing) && in.clicked(board::assist)) {
            battle.deploying=battle.managing=false;
            ok=true;
        } else if (battle.opening && in.action(board::arrange,Key::D)) {
            battle.deploying=!battle.deploying;
            battle.managing=false;
            ok=true;
        } else if (in.action(board::end, Key::Enter)) {
            if (battle.deploying) { battle.deploying=false; cue=Cue::Order; }
            else if (battle.endTurn(gameTimeSeconds)) cue=Cue::Turn;
            return;
        } else if (in.action(board::next, Key::Tab)) {
            if (battle.managing) battle.focusTown=(battle.focusTown+1)%tactics::TownCount;
            else battle.next();
            ok=battle.managing || battle.selected>=0;
        } else if (battle.deploying) {
            const int cell=board::cellAt(mouse);
            if (cell>=0 && in.clicked(board::tile(cell))) ok=battle.deploy(cell);
        } else if (in.action(board::economy,Key::E) || in.clicked(board::army)) {
            battle.managing=!in.clicked(board::army) && (!battle.managing || in.clicked(board::economy));
            if (battle.managing) battle.chooseTown();
            ok=true;
        } else if (in.action(board::undo, Key::Z)) {
            ok=battle.undo();
            if (ok) battle.managing=false;
        } else if (!battle.managing && in.action(board::assist, Key::F)) ok=battle.assist(gameTimeSeconds);
        else {
            const int cell=board::cellAt(mouse);
            if (cell>=0 && in.clicked(board::tile(cell))) {
                if (battle.managing) {
                    const int i=battle.townAt(cell);
                    if (i>=0) { battle.focusTown=i; ok=true; }
                    else if (battle.select(battle.occupant(cell))) { battle.managing=false; ok=true; }
                } else {
                    ok=battle.order(cell,gameTimeSeconds);
                    if (!ok) battle.message="请选择亮格、红框目标或尚未行动的友军。";
                }
            }
            if (battle.managing) {
                for (int i=0;i<4;++i) if (in.action(board::build(i),numbers[i]))
                    ok=battle.invest(battle.focusTown,static_cast<tactics::Project>(i));
            } else for (int i=0; i<5; ++i) if (in.action(board::buy(i),numbers[i])) {
                ok=battle.recruit(tactics::Roster[i]);
                if (!ok) battle.message=battle.recruited ? "每回合只能增援一次。" :
                    battle.living(PLAYER)>=tactics::ArmyLimit ? "部队已满。" :
                    battle.funds[PLAYER]<tactics::stats(tactics::Roster[i]).cost ? "粮食不足，可建设农庄。" : "没有空位。";
            }
        }
        if (ok) cue=Cue::Order;
        return;
    }
    if (in.action(ui::toggleDrill, Key::Tab)) {
        tutorialVisible = !tutorialVisible && tutorialStep < 6;
        return;
    }
    if (handleLaneInput(mouse, event)) return;
    const int line = playerSelectedLane;
    if (in.action(ui::guard, Key::Q))
        issueOrder({guardRelay[PLAYER][line] ? gameop::AdvanceLane : gameop::GuardRelay, line});
    else if (in.action(ui::reserve, Key::R)) issueOrder({gameop::DeployReserve, line});
    else if (in.action(ui::surge, Key::F)) issueOrder({gameop::TacticalSurge, line});
    else if (in.action(ui::economy, Key::E)) issueOrder({gameop::UpgradeEconomy});
    else if (in.action(ui::tech, Key::T)) issueOrder({gameop::UpgradeTech});
    else if (in.action(ui::barracks, Key::B)) issueOrder({gameop::BuildBarracks, line});
    else if (in.action(ui::tower, Key::V)) issueOrder({gameop::BuildTower, line});
    else for (int i = 0; i < static_cast<int>(numbers.size()); ++i) {
        const bool training = in.clicked(ui::mastery(i)) || (in.pressed(numbers[i]) && in.key->shift);
        if (training || in.action(ui::recruit(i), numbers[i])) {
            issueOrder({training ? gameop::UpgradeUnitMastery : gameop::QueueUnit, line, unitDefinitions()[i].unitName});
            return;
        }
    }
}

bool Game::handleLaneInput(sf::Vector2i mouse, const sf::Event& event)
{
    int line = -1;
    bool transfer = false;
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        for (int i = 0; i < lane::Count; ++i) if (key->code == laneKeys[i]) line = i;
        transfer = key->shift;
    } else if (const auto* down = event.getIf<sf::Event::MouseButtonPressed>()) {
        transfer = down->button == sf::Mouse::Button::Right;
        if (!transfer && down->button != sf::Mouse::Button::Left) return false;
        line = ui::laneAt(mouse);
        for (int i = 0; i < lane::Count; ++i) {
            const auto relay = laneRelays[i].point;
            const sf::Vector2f center((relay.x + .5f) * config::TileSize,
                                      config::MapTop + (relay.y + .5f) * config::TileSize);
            const auto delta = sf::Vector2f(mouse) - center;
            if (delta.lengthSquared() <= 45.f * 45.f || (std::abs(delta.x) <= 50 && delta.y >= -81 && delta.y < 0))
                line = i;
        }
    }
    if (line < 0) return false;
    issueOrder({transfer ? gameop::TransferLane : gameop::SelectLane, line});
    return true;
}

void Game::issueOrder(const GameOperation& order)
{
    if (!battleClockRunning()) return;
    const int line = playerSelectedLane;
    const bool ok = executeOperation(PLAYER, order);
    notice.clear();
    if (ok) {
        cue = Cue::Order;
        if (order.type == gameop::TransferLane) notice = "转线命令已下达，部队将行军至目标中继。";
        if (order.type == gameop::QueueUnit) notice = "已加入训练队列，出发路线已锁定。";
        if (order.type == gameop::UpgradeUnitMastery) notice = "精通提升，现役与新兵同步强化。";
    } else {
        notice = "指挥点不足，等待下一次补给。";
        switch (order.type) {
        case gameop::TransferLane:
            notice = finalAssaultActive() ? "总攻阶段无法转线。" :
                order.laneIndex == line ? "请右键选择另一条路线。" :
                transferCooldown[PLAYER] > 0 ? "转线指令冷却中。" : "当前路线没有可调动的部队。";
            break;
        case gameop::DeployReserve:
            notice = reserveCooldown[PLAYER] > 0 ? "援军尚未集结。" : "总部出口拥堵或兵力已满。";
            break;
        case gameop::TacticalSurge:
            if (surgeCooldown[PLAYER] > 0) notice = "脉冲正在充能。";
            else if (!laneStrength(PLAYER, line)) notice = "先选择有友军的路线。";
            break;
        case gameop::GuardRelay:
        case gameop::AdvanceLane: notice = "总攻阶段全军直取总部。"; break;
        case gameop::BuildBarracks:
        case gameop::BuildTower: {
            const int type = order.type == gameop::BuildTower ? building::DefenseTower : building::Barracks;
            if (!canRebuildLane(PLAYER, line)) notice = "本路建筑刚被摧毁，请换路或稍后重建。";
            else if (totalBuildingCount(PLAYER, type) >= buildingCap(PLAYER, type)) notice = "建筑已达上限，请升级经济或科技。";
            else if (playerCommand >= buildingDefinition(type).commandCost) notice = "此处没有可用地块。";
            break;
        }
        case gameop::QueueUnit:
        case gameop::UpgradeUnitMastery:
            if (!isUnitUnlocked(PLAYER, order.unitName)) notice = "兵种尚未解锁，悬停查看所需条件。";
            else if (!hasUnitCapacity(PLAYER)) notice = "兵力已满。";
            break;
        case gameop::UpgradeTech: if (!upgradeCostForNextLevel(PLAYER)) notice = "科技已满级。"; break;
        case gameop::UpgradeEconomy: if (!economyUpgradeCost(PLAYER)) notice = "经济已满级。"; break;
        }
    }
    noticeUntil = gameTimeSeconds + (ok ? 1.5f : 2.6f);
}
