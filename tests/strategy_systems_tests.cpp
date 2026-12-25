#include "StrategicSystems.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
    void require(bool condition, const char* message)
    {
        // Do not use assert(): Release builds set NDEBUG and disable asserts.
        if (!condition) {
            std::cerr << "strategy_systems_tests: " << message << '\n';
            std::exit(EXIT_FAILURE);
        }
    }
}

int main()
{
    strategy::RelayState relay;
    require(relay.owner == strategy::Neutral && relay.progress == 0.f,
            "a relay starts neutral");
    for (int i = 0; i < 20; ++i) {
        const auto result = strategy::advanceRelay(relay, 2, 0, 0.25f);
        require(!result.captured || result.owner == 0, "first capture should be the player");
    }
    require(relay.owner == 0, "player should capture an uncontested relay");
    require(std::abs(relay.progress - 100.f) < 0.01f,
            "positive progress should cap at 100");

    for (int i = 0; i < 100; ++i) {
        strategy::advanceRelay(relay, 2, 2, 1.f);
    }
    require(relay.owner == 0 && relay.progress == 100.f,
            "equal armies must not change capture progress");

    strategy::advanceRelay(relay, 0, 2, 5.f);
    require(relay.owner == strategy::Neutral && relay.progress < 0.f,
            "an owned relay should become neutral before switching owners");
    const auto flip = strategy::advanceRelay(relay, 0, 3, 5.f);
    require(flip.captured && relay.owner == 1 && relay.progress == -100.f,
            "opponents can reverse capture and earn a new claim");

    strategy::advanceRelay(relay, 0, 0, 900.f);
    require(relay.owner == 1 && relay.progress == -100.f,
            "unoccupied relays should not drift toward neutral");

    strategy::RelayState symmetricA, symmetricB;
    strategy::advanceRelay(symmetricA, 3, 1, 1.25f);
    strategy::advanceRelay(symmetricB, 1, 3, 1.25f);
    require(symmetricA.progress == -symmetricB.progress,
            "control rate should be symmetric between teams");

    strategy::RelayState cappedA, cappedB;
    strategy::advanceRelay(cappedA, 50, 0, 2.f);
    strategy::advanceRelay(cappedB, strategy::MaxCaptureAdvantage, 0, 2.f);
    require(cappedA.progress == cappedB.progress,
            "large armies must not exceed max capture rate");

    const float beforeInvalidTick = cappedA.progress;
    strategy::advanceRelay(cappedA, 4, 0, -1.f);
    require(cappedA.progress == beforeInvalidTick,
            "invalid negative dt must not advance a relay");
    require(strategy::tickDown(2.f, 4.f) == 0.f,
            "cooldown should clamp at zero");
    require(strategy::tickDown(2.f, -1.f) == 2.f,
            "negative dt should not refresh cooldowns");

    strategy::SignalLink link;
    link.advance(1, 1, 70);
    require(link.team == strategy::Neutral && !link.complete(), "split map cannot transmit");
    link.advance(2, 1, 59);
    require(link.team == 0 && !link.complete(), "victory needs an uninterrupted minute");
    link.advance(1, 1, 1);
    require(link.team == strategy::Neutral && link.seconds == 0, "neutralizing a second relay breaks the link");
    link.advance(2, 1, 58);
    link.advance(1, 2, 1);
    require(link.team == 1 && link.seconds == 1, "a rival cannot inherit transmission time");
    link.advance(0, 3, 59);
    require(link.complete(), "three relays still transmit at the same rate");

    std::cout << "strategy rules verified\n";
    return EXIT_SUCCESS;
}
