#include <iostream>
#include "Frontend.h"
#include "SoundPlayer.h"
#include "Viewport.h"
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#ifdef __APPLE__
#include <CoreGraphics/CoreGraphics.h>
#endif

int runWindow(Game& game)
{
#ifdef __APPLE__
    if (!CGMainDisplayID()) {
        std::cerr << "No active display. Run from the desktop, or use --simulate-plan balanced 360.\n";
        return 1;
    }
#endif
    const sf::Vector2f logical(config::WindowWidth,config::WindowHeight);
    const auto desktop = sf::VideoMode::getDesktopMode().size;
    const float scale = std::min({1.f, .94f * desktop.x / logical.x, .86f * desktop.y / logical.y});
    sf::RenderWindow window(sf::VideoMode(sf::Vector2u(logical * scale)), "Signal Front");
    window.setKeyRepeatEnabled(false);
    window.setFramerateLimit(60);
    sf::Texture frame{sf::Vector2u(logical)};
    frame.setSmooth(true);
    const sf::Sprite sprite(frame);
    ui::Frontend frontend(game);
    std::unique_ptr<SoundPlayer> audio;
    try { audio=std::make_unique<SoundPlayer>(); }
    catch (const std::exception& e) { std::cerr<<"Audio unavailable: "<<e.what()<<'\n'; game.audioEnabled=false; }
    sf::Clock clock, animation, sinceDraw;
    bool refresh=true;
    const auto mouse = [&](sf::Vector2i pixel) {
        const auto p = viewport::mapPixelToLogical(pixel, window.getSize(), logical);
        return sf::Vector2i(static_cast<int>(std::floor(p.x)),static_cast<int>(std::floor(p.y)));
    };
    while (window.isOpen()) {
        const float dt = clock.restart().asSeconds();
        const bool wasRunning = game.battleClockRunning();
        const int generation = game.pathGeneration;
        // Render the last frame of an action immediately, even if the
        // simulation switches back to waiting for an order on this tick.
        const bool animating=wasRunning && (!game.turnBased || !game.battle.interactive() || !game.effects.attacks.empty());
        while (const auto event = window.pollEvent()) {
            refresh=true;
            if (event->is<sf::Event::Closed>()) { window.close(); return 0; }
            auto pos = game.cursor;
            if (const auto* down = event->getIf<sf::Event::MouseButtonPressed>()) pos = mouse(down->position);
            if (const auto* up = event->getIf<sf::Event::MouseButtonReleased>()) pos = mouse(up->position);
            if (const auto* move = event->getIf<sf::Event::MouseMoved>()) pos = mouse(move->position);
            if (event->is<sf::Event::MouseLeft>()) pos = {-1,-1};
            game.input(pos,*event);
        }
        if (wasRunning && game.battleClockRunning() && generation == game.pathGeneration)
            for (int i=0; i<game.speed && game.battleClockRunning(); ++i) game.advanceBattle(dt);
        if (audio) audio->sync(game);
        // Input, attacks and movement retain the full refresh rate. Only
        // breathing and menu decoration move while waiting for a decision.
        const bool staticScreen=!window.hasFocus() || game.helpVisible ||
            (game.gameSceneState==SCENE_GAME && !game.battleClockRunning());
        if (!refresh && !animating && sinceDraw.getElapsedTime()<sf::milliseconds(staticScreen?1000:48)) {
            sf::sleep(sf::milliseconds(window.hasFocus()?6:35));
            continue;
        }
        refresh=false;
        sinceDraw.restart();
        frontend.draw(animation.getElapsedTime().asSeconds());
        frame.update(frontend.pixels());
        window.clear(sf::Color::Black);
        window.setView(viewport::makeView(window.getSize(),logical));
        window.draw(sprite);
        window.display();
    }
    return 0;
}
