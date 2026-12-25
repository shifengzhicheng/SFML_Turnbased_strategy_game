#include "Frontend.h"
#include "GameStateAccess.h"
#include <algorithm>

namespace ui
{
    namespace
    {
        using std::to_string;
        std::string condition(const Game& game, const UnitDefinition& d)
        {
            if (game.completedBuildingCount(PLAYER,building::Barracks) < d.requiredBarracks)
                return "需要 " + to_string(d.requiredBarracks) + " 座兵营";
            const bool eco = game.playerEconomyLevel < d.requiredEconomyLevel;
            const bool tech = game.playerUpgradeLevel < d.requiredTechLevel;
            if (!game.isUnitUnlocked(PLAYER,d.unitName)) {
                const std::string a = "经济 " + to_string(d.requiredEconomyLevel);
                const std::string b = "科技 " + to_string(d.requiredTechLevel);
                if (eco && tech) return a + (d.unlockByEconomyOrTech ? " 或 " : " 和 ") + b;
                return "需要" + (eco ? a : b);
            }
            return unitRole(d.unitName);
        }

        std::string price(int amount) { return amount > 0 ? to_string(amount) : "满级"; }
    }

    void Frontend::hud()
    {
        using std::to_string;
        auto& c = canvas;
        c.fill(box(0,0,1128,68),ink);
        c.fill(box(0,788,1128,40),ink);
        for (int team : {PLAYER,AI}) {
            const bool mine = team==PLAYER;
            const float x = mine ? 77 : 811;
            const int health = mine ? g.Base_red->Health : g.Base_blue->Health;
            const auto color = faction(team);
            soldier(UName::BASE,team,mine?41:1087,34,51);
            c.text(mine ? "我方总部" : "敌方总部",x,22,16,color,Bold);
            c.text(to_string(std::max(0,health))+" / "+to_string(config::BaseHealth),x+240,23,17,paper,Digits,Right);
            c.fill(box(x,41,240,8),panel,4);
            c.fill(box(x,41,240.f*std::clamp(health/float(config::BaseHealth),0.f,1.f),8),color,4);
            for (int i=1;i<8;++i) c.fill(box(x+i*30,41,2,8),fade(ink,115));
        }
        c.stroke({344,13},{344,55},line);
        c.stroke({784,13},{784,55},line);
        c.text(clockText(g.gameTimeSeconds),413,24,27,paper,Digits,Center);
        c.text(g.finalAssaultActive()?"全军总攻":g.gameTimeSeconds>=g.escalationStartSeconds()?"加时阶段":"常规阶段",
               413,49,12,g.gameTimeSeconds>=g.escalationStartSeconds()?red:muted,Bold,Center);
        const int team = g.signalLink.team;
        const auto color = faction(team);
        for (int i=0;i<lane::Count;++i) {
            const Vec p{494.f+i*29.f,33};
            const auto owner = g.laneRelays[i].state.owner;
            const auto mark = owner == strategy::Neutral ? line : faction(owner);
            c.poly({p-Vec(12,0),p-Vec(0,15),p+Vec(12,0),p+Vec(0,15)},mark);
            c.text(keys[i],p.x,p.y,12,owner==strategy::Neutral?paper:ink,Latin,Center);
        }
        if (g.linkOpensIn() > 0) {
            c.text("占领中继，增加收入",590,23,16,paper,Bold);
            c.text(clockText(std::ceil(g.linkOpensIn())) + " 后可传输",590,47,14,muted);
        } else if (team == strategy::Neutral) {
            c.text("控制两座中继站",590,23,16,paper,Bold);
            c.text("持续 60 秒即可获胜",590,47,14,muted);
        } else {
            c.text(team==PLAYER?"我方传输中":"阻止敌方传输",588,23,16,color,Bold);
            c.text(seconds(strategy::LinkSeconds-g.signalLink.seconds),757,23,20,paper,Digits,Right);
            c.fill(box(588,42,169,7),panel,4);
            c.fill(box(588,42,169*g.signalLink.seconds/strategy::LinkSeconds,7),color,4);
        }

        c.fill(box(config::PanelX,0,config::PanelWidth,828),deep);
        c.fill(box(config::PanelX,0,config::PanelWidth,68),panel);
        c.fill(box(config::PanelX,0,1,828),line);
        sprite("command_crest",left+21,34,47);
        c.text(to_string(g.playerCommand),left+51,30,32,gold,Digits,Left,91);
        c.text("指挥点",left+146,33,15,paper,Bold);
        c.text("+"+to_string(g.resourceIncome(PLAYER))+" / 3.1 秒",left+width,30,14,mint,Bold,Right);
        c.fill(box(config::PanelX,65,344*g.incomeTimer/realtime::EconomyTickSeconds,3),mint);

        const auto section = [&](float y, const char* title, const std::string& detail) {
            c.text(title,left,y,17,paper,Bold);
            c.text(detail,left+width,y,13,muted,Body,Right,206);
        };
        section(94,"战线指挥",g.finalAssaultActive() ? "总攻期间无法转线" : g.transferCooldown[PLAYER]>0 ? "转线冷却  "+seconds(g.transferCooldown[PLAYER]) : "右键另一路可转线");
        for (int i=0;i<lane::Count;++i) {
            const Box b = laneTab(i);
            const auto [x,y] = b.position;
            const bool selected = g.playerSelectedLane == i;
            surface(b,selected);
            const auto text = selected ? ink : paper;
            c.text(lanesCN[i],x+12,y+18,16,text,Bold);
            c.text(keys[i],x+82,y+18,13,selected ? ink : muted,Latin,Center);
            c.circle({x+16,y+43},4,selected?Color{172,64,36}:red);
            c.text(to_string(g.laneStrength(PLAYER,i)),x+30,y+43,15,text,Digits,Center);
            c.stroke({x+44,y+43},{x+54,y+43},selected?ink:muted);
            c.text(to_string(g.laneStrength(AI,i)),x+68,y+43,15,text,Digits,Center);
            c.circle({x+83,y+43},4,selected?Color{36,92,132}:blue);
        }
        const int lane = g.playerSelectedLane;
        const bool guarding = g.guardRelay[PLAYER][lane];
        surface(guard);
        c.text(g.finalAssaultActive() ? "直取敌方总部" : guarding ? "驻守中继" : "向总部推进",left+14,208,15,mint,Bold);
        if (!g.finalAssaultActive()) c.text(guarding?"Q   切换推进":"Q   切换驻守",left+width-13,208,13,paper,Body,Right);

        const auto skill = [&](Box b, const char* icon, const char* title, std::string desc, float cooldown, float limit, bool available) {
            const auto [x,y]=b.position;
            surface(b,false,available);
            if (available) c.border(b,gold,1.3f,6);
            if (icon) sprite(icon,x+26,y+32,48,available ? 1.f : .65f);
            else soldier(reserveSquads[g.reserveType[PLAYER]].unit,PLAYER,x+26,y+34,51);
            c.text(title,x+52,y+21,16,available ? gold : paper,Bold);
            c.text(cooldown>0 ? seconds(cooldown)+" 后就绪" : desc,x+52,y+44,13,available ? paper : muted,Body,Left,91);
            if (cooldown>0) c.fill(box(x+4,y+61,142*(1-cooldown/limit),2),mint);
        };
        const auto& support = reserveSquads[g.reserveType[PLAYER]];
        skill(reserve,nullptr,"援军   R",support.description(),g.reserveCooldown[PLAYER],strategy::ReserveInterval,!g.reserveCooldown[PLAYER]);
        const bool active = g.isSurgeActive(PLAYER,lane);
        skill(surge,"surge",active?"脉冲生效":"脉冲   F",active ? "剩余 "+seconds(g.surgeRemaining[PLAYER]) : "45 指挥点",
              active ? 0 : g.surgeCooldown[PLAYER],strategy::SurgeCooldownSeconds,active || g.canTriggerSurge(PLAYER,lane));

        section(325,"基地建设","已部署 "+to_string(g.playerUnits.size())+" / "+to_string(config::MaxUnits));
        const auto build = [&](Box b, const std::string& name, std::string details, int cost, bool enabled=true) {
            surface(b,false,enabled&&cost>0&&g.playerCommand>=cost);
            const auto [x,y]=b.position;
            c.text(name,x+12,y+16,15,paper,Bold);
            c.text(details,x+12,y+36,12,muted);
            c.text(price(cost),x+137,y+25,17,enabled&&g.playerCommand>=cost?gold:muted,Bold,Right,54);
        };
        build(economy,"经济   E","等级  "+to_string(g.playerEconomyLevel),g.economyUpgradeCost(PLAYER));
        build(tech,"科技   T","等级  "+to_string(g.playerUpgradeLevel),g.upgradeCostForNextLevel(PLAYER));
        for (int type : {building::Barracks,building::DefenseTower}) {
            const int count = g.totalBuildingCount(PLAYER,type), cap = g.buildingCap(PLAYER,type);
            const bool isTower = type == building::DefenseTower;
            const auto detail = !g.canRebuildLane(PLAYER,lane) ? "重建 "+seconds(g.playerLaneRebuildReady[lane]-g.gameTimeSeconds)
                                : "数量  "+to_string(count)+" / "+to_string(cap);
            build(isTower?tower:barracks,isTower?"箭塔   V":"兵营   B",detail,buildingDefinition(type).commandCost,
                  count<cap && g.canRebuildLane(PLAYER,lane));
        }

        section(480,"招募部队","精通  Shift + 数字");
        int index = 0;
        for (const auto& def : unitDefinitions()) {
            const auto row = recruit(index), plus = mastery(index);
            const auto [x,y] = row.position;
            const int id = def.unitName;
            const bool unlocked = g.isUnitUnlocked(PLAYER,id);
            const bool ready = g.canQueueUnit(PLAYER,id);
            surface(row,false,ready);
            c.text(to_string(index+1),x+12,y+22,13,muted,Latin,Center);
            soldier(id,PLAYER,x+43,y+23,51,unlocked?1.f:.48f);
            c.text(unitTitle(id),x+72,y+14,15,unlocked?paper:muted,Bold);
            c.text(condition(g,def),x+72,y+33,12,muted,Body,Left,140);
            c.text(to_string(def.commandCost),x+211,y+15,17,ready?gold:muted,Digits,Right);
            const bool canTrain = g.canUpgradeUnitMastery(PLAYER,id);
            surface(plus,false,canTrain);
            c.text("精通 "+to_string(g.unitMasteryLevel(PLAYER,id)),plus.getCenter().x,y+13,12,canTrain?paper:muted,Body,Center);
            c.text(to_string(g.unitMasteryUpgradeCost(PLAYER,id)),plus.getCenter().x,y+31,14,canTrain?gold:muted,Latin,Center,67);
            ++index;
        }
        int queued=0;
        float eta=1e6f;
        std::string current;
        for (const auto& b : g.buildings) {
            if (b.team != PLAYER || b.type != building::Barracks) continue;
            const auto& p=b.production;
            queued += p.load();
            if (p.activeUnit<0) continue;
            const float remaining = game_internal::unitTrainSeconds(p.activeUnit)*g.teamTrainTimeMultiplier(PLAYER)-p.progress;
            if (remaining<eta) {
                eta=remaining;
                current=std::string(lanesCN[p.activeLane])+" "+unitTitle(p.activeUnit)+"   "+(remaining>0?seconds(remaining):"出口受阻");
            }
        }
        c.text("训练队列  "+to_string(queued),left,757,14,muted);
        c.text(current.empty()?(queued?"准备中":"空闲"):current,left+width,757,14,current.empty()?muted:mint,Bold,Right);
        button(speed,to_string(g.speed)+" 倍   X",false,14);
        button(help,"手册   H",false,14);
        button(pause,"暂停   Esc",false,14);
    }

    void Frontend::hints()
    {
        auto& c = canvas;
        std::string text;
        Box focus{};
        if (g.tutorialVisible && g.tutorialStep < 6) {
            const char* steps[] = {"按 A / S / D 或点击中继站，选择第一条进攻路线。",
                "按 R 呼叫援军。无需消耗指挥点，部队即刻从总部出发。",
                "按 1 招募步兵，兵营会为选中的路线训练新兵。",
                "用兵力优势占领中继。按 Q 让部队在占领后留下驻守。",
                "选中有友军的路线，按 F 消耗 45 指挥点，治疗并强化部队。",
                "按 T 升级科技，从三张战术卡中选择一张。"};
            const Box targets[] = {lanes,reserve,recruit(0),guard,surge,tech};
            text = steps[g.tutorialStep];
            focus = targets[g.tutorialStep];
            c.border({focus.position-Vec(3,3),focus.size+Vec(6,6)},gold,1.7f,8);
        }
        std::string hoverText;
        if (hot(reserve)) hoverText = std::string("呼叫") + reserveSquads[g.reserveType[PLAYER]].title + "立即出发。每 60 秒恢复一队，最多保留一队。";
        if (hot(surge)) hoverText = "本路友军回血 10%，伤害提高 22%，移动和攻击加快。持续 13 秒，冷却 50 秒。";
        if (hot(guard)) hoverText = g.finalAssaultActive() ? "总攻期间，全军直取敌方总部。" : "驻守会召回已越过中继的部队。推进会在占领后继续进攻总部。";
        if (hot(lanes)) hoverText = g.finalAssaultActive() ? "总攻期间不能转线，选线依然可以指挥新兵出发。" : "红色代表我军，蓝色代表敌军。右键目标路线调动当前路线的已部署部队，冷却 20 秒。";
        if (hot(economy)) hoverText = "提高每次补给的指挥点收入。每升两级，兵营上限增加一座。";
        if (hot(tech)) hoverText = "全军基础伤害提升 6%，生命上限提升 4.5%，并获得一次战术选择。";
        if (hot(barracks)) hoverText = "增加一条训练队列。经济每升两级或科技每升四级，可再建一座兵营。";
        if (hot(tower)) hoverText = "在选中路线建造防御塔。将鼠标移到塔上可以查看射程。";
        int i=0;
        for (const auto& d : unitDefinitions()) {
            if (hot(recruit(i)) || hot(mastery(i))) {
                hoverText = std::string(unitTitle(d.unitName)) + "    " + unitRole(d.unitName);
                if (!g.isUnitUnlocked(PLAYER,d.unitName)) {
                    hoverText += "    |    兵营 " + to_string(d.requiredBarracks) + " 座";
                    if (d.requiredEconomyLevel) hoverText += "，经济 " + to_string(d.requiredEconomyLevel);
                    if (d.requiredTechLevel) hoverText += (d.unlockByEconomyOrTech ? " 或科技 " : " 和科技 ") + to_string(d.requiredTechLevel);
                }
                hoverText += "    |    " + (hot(mastery(i)) ? "精通每级增加 10% 基础伤害和生命" :
                                               "训练 " + seconds(d.trainSeconds * g.teamTrainTimeMultiplier(PLAYER)));
            }
            ++i;
        }
        std::string prefix = "引导  "+to_string(g.tutorialStep+1)+"/6";
        if (!hoverText.empty()) { text = hoverText; prefix = "操作"; }
        if (!g.notice.empty() && g.gameTimeSeconds < g.noticeUntil) { text = g.notice; prefix = "战报"; }
        if (text.empty() && g.signalLink.team == AI) {
            prefix = "警报";
            text = "敌方正在传输。把敌方控制的中继站减少到一座即可打断。";
        }
        if (text.empty()) {
            prefix = "战术";
            text = g.finalAssaultActive() ? "全军直取敌方总部。" :
                "按 Q 切换推进与驻守，Shift + A / S / D 转线。占领中继获得 18 点，此后每次补给额外获得 2 点。";
        }
        c.text(prefix,22,808,14,gold,Bold);
        c.stroke({108,800},{108,816},line);
        c.text(text,126,808,14,paper,Body,Left,855);
        if (g.tutorialStep < 6) c.text(g.tutorialVisible?"收起引导  Tab":"展开引导  Tab",1108,808,13,hot(toggleDrill)?paper:muted,Body,Right);
    }
}
