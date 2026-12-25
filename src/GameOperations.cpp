#include "Game.h"
#include "GameInternal.h"

#include <algorithm>

using namespace game_internal;

bool Game::canQueueUnit(int team, int name) const
{
    return isKnownTeam(team) && unitCost(name) > 0 && hasUnitCapacity(team)
        && isUnitUnlocked(team, name) && commandForTeam(team) >= unitCost(name);
}

bool Game::enqueueUnit(int team, int name)
{
    if (!canQueueUnit(team, name)) return false;
    Building* best = nullptr;
    for (auto& building : buildings) {
        if (building.team != team || building.type != building::Barracks || !building.complete) {
            continue;
        }
        if (best == nullptr || building.production.load() < best->production.load()) {
            best = &building;
        }
    }
    if (best == nullptr) {
        return false;
    }

    commandPool(*this, team) -= unitCost(name);
    const int orderLane = selectedLaneForTeam(team);
    best->production.orders.push_back(ProductionOrder{name, orderLane});
    logEvent(std::string(team == PLAYER ? "player" : "ai") + " queued unit=" + std::to_string(name)
        + " lane=" + laneName(orderLane) + " rax=" + std::to_string(best->id)
        + " load=" + std::to_string(best->production.load()));
    return true;
}

bool Game::executeOperation(int team, const GameOperation& operation)
{
    // Central command dispatcher: UI clicks, scripted playtests, and AI plans
    // all go through this path so command validation stays identical.
    if (!isKnownTeam(team)) return false;
    int& selectedLane = team == PLAYER ? playerSelectedLane : aiSelectedLane;
    const int safeLane = operation.laneIndex;
    if (safeLane < 0 || safeLane >= lane::Count) return false;

    switch (operation.type) {
    case gameop::SelectLane:
        selectedLane = safeLane;
        if (team == PLAYER && tutorialStep == 0) tutorialStep = 1;
        return true;
    case gameop::DeployReserve:
        if (!deployReserve(team, safeLane)) return false;
        break;
    case gameop::TransferLane:
        return transferLane(team, safeLane);
    case gameop::GuardRelay:
    case gameop::AdvanceLane:
        if (finalAssaultActive()) return false;
        guardRelay[team][safeLane] = operation.type == gameop::GuardRelay;
        return true;
    case gameop::UpgradeEconomy:
        return upgradeEconomy(team);
    case gameop::UpgradeTech:
        if (!upgradeTeam(team)) return false;
        break;
    case gameop::BuildBarracks:
    case gameop::BuildTower: {
        const int type = operation.type == gameop::BuildTower ? building::DefenseTower : building::Barracks;
        selectedLane = safeLane;
        return requestBuilding(team, type, findAutoBuildSite(team, type, selectedLane));
    }
    case gameop::QueueUnit:
        selectedLane = safeLane;
        if (!enqueueUnit(team, operation.unitName)) return false;
        if (team == PLAYER) ++playerUnitsQueued;
        break;
    case gameop::UpgradeUnitMastery:
        return upgradeUnitMastery(team, operation.unitName);
    case gameop::TacticalSurge:
        if (!triggerSurge(team, safeLane)) return false;
        break;
    default:
        return false;
    }
    if (team == PLAYER) refreshFieldDrill();
    return true;
}

std::string Game::describeOperation(const GameOperation& operation) const
{
    std::string label(operationTypeName(operation.type));
    const int safeLane = operation.laneIndex;
    if (safeLane < 0 || safeLane >= lane::Count) return label + "[invalid lane]";
    if (operation.type == gameop::BuildBarracks
        || operation.type == gameop::BuildTower
        || operation.type == gameop::QueueUnit
        || operation.type == gameop::SelectLane
        || operation.type == gameop::GuardRelay || operation.type == gameop::AdvanceLane
        || operation.type == gameop::DeployReserve || operation.type == gameop::TransferLane
        || operation.type == gameop::TacticalSurge) {
        label += "[";
        label += laneName(safeLane);
        label += "]";
    }
    if (operation.type == gameop::QueueUnit || operation.type == gameop::UpgradeUnitMastery) {
        label += ":";
        label += unitDebugName(operation.unitName);
    }
    return label;
}
