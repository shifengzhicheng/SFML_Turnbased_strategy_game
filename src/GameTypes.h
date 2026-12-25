#pragma once

#include "AllUnit.h"
#include "Config.h"

#include <iterator>
#include <string>

enum GameScene
{
    SCENE_START,
    SCENE_GAME,
    SCENE_GAMEOVER
};

enum gamePlayer
{
    PLAYER,
    AI
};

namespace perk
{
    enum Type
    {
        Drill,
        Fortitude,
        Volley,
        Charge,
        SiegeCraft,
        TowerCraft,
        Logistics,
        Mining,
        WarChest,
        Count
    };
}

namespace gameop
{
    enum Type
    {
        SelectLane,
        UpgradeEconomy,
        UpgradeTech,
        BuildBarracks,
        BuildTower,
        QueueUnit,
        UpgradeUnitMastery,
        TacticalSurge,
        GuardRelay,
        AdvanceLane,
        DeployReserve,
        TransferLane
    };
}

inline const char* unitTitle(int unit)
{
    constexpr const char* names[] = {"射手", "步兵", "骑兵", "攻城车", "重卫", "总部"};
    return names[unit];
}

struct ReserveSquad
{
    int unit;
    int count;
    const char* title;
    std::string description() const { return std::string(unitTitle(unit)) + " " + std::to_string(count) + " 名"; }
};
inline constexpr ReserveSquad reserveSquads[] = {
    {UName::INFANTRY, 2, "先锋队"},
    {UName::SHOOTER, 2, "长弓队"},
    {UName::CAVALRY, 1, "游骑队"}
};
inline constexpr int reserveTypes = std::size(reserveSquads);

struct GameOperation
{
    int type = gameop::SelectLane;
    int laneIndex = lane::Mid;
    int unitName = UName::INFANTRY;

    GameOperation(int operationType = gameop::SelectLane, int lane = lane::Mid, int unit = UName::INFANTRY)
        : type(operationType), laneIndex(lane), unitName(unit)
    {
    }
};

struct PerkChoice
{
    int type = perk::Drill;
    std::string title;
    std::string description;
};
