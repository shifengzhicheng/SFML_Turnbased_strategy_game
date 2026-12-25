#pragma once
#include <SFML/Audio.hpp>
#include <array>
#include <optional>
class Game;

// Exists only in the native window. Headless simulations need no audio device.
class SoundPlayer
{
public:
    SoundPlayer();
    void sync(Game& game);
private:
    enum Clip { Order, Turn, Bow, Metal, Heavy, Blast, Count };
    std::array<sf::SoundBuffer, Count> clips;
    std::array<std::optional<sf::Sound>,10> voices;
    std::array<float,Count> last{};
    sf::Clock clock;
    float previous = 0;
    int generation = -1;
    void play(Clip clip, float volume, float pitch = 1.f);
};
