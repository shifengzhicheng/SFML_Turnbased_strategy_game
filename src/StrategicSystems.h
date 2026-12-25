#pragma once

// Deterministic, graphics-independent rules for the three neutral relays.
// Player is team 0, AI is team 1; -1 denotes a neutral relay.
#include <algorithm>
#include <cmath>

namespace strategy
{
    inline constexpr int RelayCount = 3;
    inline constexpr int Neutral = -1;
    inline constexpr float CaptureThreshold = 100.f;
    inline constexpr float CaptureRatePerUnit = 11.f;
    inline constexpr int MaxCaptureAdvantage = 3;
    inline constexpr int CaptureRadiusTiles = 4;
    inline constexpr int RelayIncomePerTick = 2;
    inline constexpr int CaptureReward = 18;

    inline constexpr float ReserveInterval = 60.f;
    inline constexpr float TransferInterval = 20.f;
    inline constexpr int SurgeCost = 45;
    inline constexpr float SurgeCooldownSeconds = 50.f;
    inline constexpr float SurgeDurationSeconds = 13.f;
    inline constexpr float SurgeDamageMultiplier = 1.22f;
    inline constexpr float SurgeMoveSecondsMultiplier = 0.78f;
    inline constexpr float SurgeAttackSecondsMultiplier = 0.78f;
    inline constexpr float SurgeHealFraction = 0.10f;

    struct RelayState
    {
        // Positive means player control, negative means AI control.
        float progress = 0.f;
        int owner = Neutral;
    };

    inline constexpr int RelaysForLink = 2;
    inline constexpr float StandardLinkStart = 240.f;
    inline constexpr float LinkSeconds = 60.f;

    struct SignalLink
    {
        int team = Neutral;
        float seconds = 0.f;

        void advance(int playerRelays, int enemyRelays, float dt)
        {
            if (dt <= 0.f) return;
            const int majority = playerRelays >= RelaysForLink ? 0 :
                                 enemyRelays >= RelaysForLink ? 1 : Neutral;
            if (team != majority) {
                team = majority;
                seconds = 0.f;
            }
            if (team != Neutral) seconds = std::min(LinkSeconds, seconds + dt);
        }

        bool complete() const { return seconds >= LinkSeconds; }
    };

    struct RelayResult
    {
        int previousOwner = Neutral;
        int owner = Neutral;
        bool ownershipChanged = false;
        bool captured = false; // True only when a team captures, not when it goes neutral.
    };

    inline RelayResult advanceRelay(RelayState& state, int playerUnits, int aiUnits, float seconds)
    {
        const int oldOwner = state.owner;
        const int advantage = std::clamp(playerUnits - aiUnits, -MaxCaptureAdvantage, MaxCaptureAdvantage);
        if (seconds > 0.f && advantage != 0) {
            state.progress = std::clamp(state.progress
                + static_cast<float>(advantage) * CaptureRatePerUnit * seconds,
                -CaptureThreshold, CaptureThreshold);
        }
        // Preserve existing ownership until defenders have actually lost their
        // half of the relay. Crossing zero neutralizes it; filling the other
        // half captures it. Unoccupied relays do not decay or flip by themselves.
        if (state.progress >= CaptureThreshold - 0.0001f) {
            state.owner = 0;
        }
        else if (state.progress <= -CaptureThreshold + 0.0001f) {
            state.owner = 1;
        }
        else if ((state.owner == 0 && state.progress <= 0.f)
            || (state.owner == 1 && state.progress >= 0.f)) {
            state.owner = Neutral;
        }
        return {oldOwner, state.owner, oldOwner != state.owner,
                oldOwner != state.owner && state.owner != Neutral};
    }

    inline float tickDown(float secondsRemaining, float dt)
    {
        return std::max(0.f, secondsRemaining - std::max(0.f, dt));
    }
}
