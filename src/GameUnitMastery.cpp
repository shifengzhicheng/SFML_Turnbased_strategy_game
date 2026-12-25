#include "Game.h"
#include "GameInternal.h"
#include "UnitUpgradeDefinition.h"

#include <algorithm>
#include <cmath>
#include <string>

using namespace game_internal;

bool Game::upgradeUnitMastery(int team, int unitName)
{
    if (!isTrainableUnit(unitName)) {
        return false;
    }

    const int cost = unitMasteryUpgradeCost(team, unitName);
    if (!isUnitUnlocked(team, unitName) || commandForTeam(team) < cost) {
        return false;
    }

    commandPool(*this, team) -= cost;
    auto& state = team == PLAYER ? playerMastery : aiMastery;
    const int nextLevel = ::unitMasteryLevel(state, unitName) + 1;
    setUnitMasteryLevel(state, unitName, nextLevel);
    for (auto& unit : team == PLAYER ? playerUnits : enemyUnits)
        if (unit->unitName == unitName) unit->refreshMaxHealth();

    const auto* base = team == PLAYER ? Base_red.get() : Base_blue.get();
    if (base != nullptr) {
        addFloatingText(sf::Vector2f(base->x * config::TileSize + config::TileSize, base->y * config::TileSize - 54.f),
                        std::string(unitTitle(unitName)) + " 精通 " + std::to_string(nextLevel) + " +"
                            + std::to_string(static_cast<int>(std::round(nextLevel * config::MasteryStatBonusPerLevel * 100.f))) + "%",
                        team == PLAYER ? sf::Color(255, 226, 112) : sf::Color(145, 196, 255), 13);
    }
    logEvent(std::string(team == PLAYER ? "player" : "ai")
        + " mastery unit=" + std::to_string(unitName)
        + " level=" + std::to_string(nextLevel)
        + " cost=" + std::to_string(cost));
    return true;
}
