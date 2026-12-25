#pragma once

#include "AllUnit.h"
#include "BuildingDefinition.h"
#include "GameTypes.h"
#include "RealtimeConfig.h"
#include "UnitDefinition.h"

namespace game_internal
{
    inline const char* perkTitle(int type)
    {
        constexpr const char* titles[] = {"盾阵操练","钢铁壁垒","箭雨","破阵冲锋","破城弩炮","瞭望哨","快速集训","补给车队","战备金"};
        return titles[type];
    }

    inline std::string perkDescription(int type, int level, int tech)
    {
        if (type == perk::WarChest)
            return "立即获得 " + std::to_string(config::WarChestBaseBonus + tech*config::WarChestTechBonus) + " 指挥点";
        if (type == perk::TowerCraft)
            return level == 0 ? "箭塔优先攻击攻城车，溅射伤害 +2" : "箭塔溅射伤害 +2，每两级增建一座";
        if (type == perk::Logistics)
            return level == 4 ? "训练耗时降至基础值的 48%" : "训练耗时减少基础值的 12%";
        if (type == perk::Mining) return "经济升级的额外收入提高 18%";
        constexpr const char* levels[][5] = {
            {"步兵受到的伤害降低 10%","步兵不再被射手克制","步兵额外攻击一个目标","步兵减伤提升至 18%","步兵的连击伤害提高至 48%"},
            {"重卫吸引火力，受到的伤害降低 7%","重卫减伤提升至 14%，抵抗攻城车","重卫可横扫一个额外目标","重卫的横扫伤害提高至 42%","重卫减伤提升至 24%"},
            {"射手额外攻击一个目标","射手射程提高至 4 格","射手的连射伤害提高至 65%","射手射程提高至 5 格","射手可额外攻击两个目标"},
            {"骑兵冲锋造成 142% 伤害","骑兵不再被步兵克制","冲锋伤害提高至 158%","冲锋伤害提高至 166%","冲锋伤害提高至 175%"},
            {"攻城车溅射两个目标，伤害为 38%","攻城车对外围建筑伤害提高 20%","攻城车溅射伤害提高至 44%","攻城车溅射伤害提高至 50%",""}
        };
        return levels[type][level];
    }

    inline int maxPerkLevel(int type)
    {
        if (type == perk::WarChest) {
            return 99;
        }
        if (type == perk::TowerCraft || type == perk::SiegeCraft) {
            return 4;
        }
        return 5;
    }

    inline const char* laneName(int laneIndex)
    {
        switch (laneIndex) {
        case lane::Top:
            return "Top";
        case lane::Bot:
            return "Bot";
        case lane::Mid:
        default:
            return "Mid";
        }
    }

    inline const char* operationTypeName(int type)
    {
        switch (type) {
        case gameop::UpgradeEconomy:
            return "UpgradeEconomy";
        case gameop::UpgradeTech:
            return "UpgradeTech";
        case gameop::BuildBarracks:
            return "BuildBarracks";
        case gameop::BuildTower:
            return "BuildTower";
        case gameop::QueueUnit:
            return "QueueUnit";
        case gameop::UpgradeUnitMastery:
            return "UpgradeUnitMastery";
        case gameop::DeployReserve: return "reserve";
        case gameop::TransferLane: return "transfer";
        case gameop::GuardRelay: return "guard";
        case gameop::AdvanceLane: return "advance";
        case gameop::TacticalSurge:
            return "TacticalSurge";
        case gameop::SelectLane:
        default:
            return "SelectLane";
        }
    }

    inline const char* unitDebugName(int name)
    {
        if (const UnitDefinition* definition = findUnitDefinition(name)) {
            return definition->debugName;
        }
        return name == UName::BASE ? "Base" : "Unknown";
    }

    inline const char* buildingName(int type)
    {
        if (const BuildingDefinition* definition = findBuildingDefinition(type)) {
            return definition->debugName;
        }
        return "Unknown";
    }
}
