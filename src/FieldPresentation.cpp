#include "Frontend.h"
#include <cmath>

namespace ui
{
    void Frontend::landscape()
    {
        auto& c = canvas;
        c.fill(box(0,0,1472,828),ink);
        c.blit(assets.at("background").get(),box(-148,0,1656,828));
        c.gradient(box(0,0,935,828),{7,29,32,249},{7,29,32,0});
        c.gradient(box(0,660,1472,168),fade(ink,0),fade(ink,125),true);
        // Light from the transmitter travels out across the valley.
        const Vec source{1252,273};
        for (int i=0; i<3; ++i) {
            const float phase = std::fmod(time * .22f + i/3.f,1.f);
            c.arc(source,100 + 210*phase,3.05f,3.91f,fade(paper,78*std::sin(phase*config::Pi)),1.6f);
        }
        c.poly({{80,94},{104,52},{116,73},{125,61},{145,94}},gold);
        c.poly({{91,94},{105,72},{115,88},{125,77},{137,94}},ink);
        c.circle({133,54},6,red);
        c.text("S I G N A L   F R O N T",163,78,17,paper,Latin);
        c.stroke({80,770},{331,770},fade(paper,95));
        c.text("北境战区    /    雾岭谷",353,770,14,paper,Bold);
        c.text("47.30° N     /     11.43° E",1389,770,14,paper,Latin,Right);
    }

    void Frontend::briefing()
    {
        auto& c = canvas;
        c.text("烽火前线",72,197,119,paper,Display);
        c.fill(box(82,285,31,3),red);
        c.text(g.turnBased ? "回合制战棋    /    择地布阵，经营村镇，争夺中继" :
               "即时战略    /    摧毁敌军总部，或控制两座中继站 60 秒",128,286,18,paper,Bold,Left,495);
        c.text(g.turnBased ? "选择第四名队员" : "选择援军",81,350,17,paper,Bold);
        c.text(g.turnBased ? "已编入步兵、射手和骑兵各一名" : "每 60 秒可调遣一次",565,350,14,muted,Body,Right);
        for (int i=0; i<reserveTypes; ++i) {
            const auto area = squad(i);
            const auto [x,y] = area.position;
            const auto& army = reserveSquads[i];
            const bool active = g.reserveType[PLAYER] == i;
            c.fill(area,active ? Color{52,65,54,245} : hot(area) ? hover : fade(deep,226),7);
            c.border(area,active ? gold : hot(area) ? paper : line,active ? 2.f : 1.f,7);
            soldier(army.unit,PLAYER,x+34,y+46,66);
            c.text(army.title,x+69,y+33,18,active ? gold : paper,Bold);
            c.text(g.turnBased ? std::string(unitTitle(army.unit))+"  1 名" : army.description(),x+70,y+60,14,active ? paper : muted);
            if (active) {
                c.poly({{x+127,y+1},{x+153,y+1},{x+153,y+27}},gold);
                c.stroke({x+140,y+9},{x+143,y+12},ink,1.8f);
                c.stroke({x+143,y+12},{x+149,y+6},ink,1.8f);
            }
        }

        const auto option = [&](Box b,const char* name,const char* value,const char* info) {
            const auto [x,y] = b.position;
            c.fill(b,hot(b) ? hover : fade(deep,225),6);
            c.border(b,hot(b) ? gold : line,1,6);
            c.text(name,x+15,y+19,13,muted);
            c.text(value,x+15,y+44,18,paper,Bold);
            c.text(info,x+83,y+45,13,muted,Body,Left,114);
            for (int sign : {-1,1}) {
                const float cy = y+32+sign*6;
                c.stroke({x+206,cy},{x+211,cy+sign*5},gold,1.6f);
                c.stroke({x+211,cy+sign*5},{x+216,cy},gold,1.6f);
            }
        };
        option(mode,"作战模式   G",g.turnBased ? "回合制" : "即时",g.turnBased ? "走格 · 无倒计时" : "三线自动推进");
        option(opponent,"对手强度   O",g.easyAI ? "简单" : "标准",g.easyAI ? "适合初次指挥" : "主动争夺中继");

        surface(deploy,true);
        c.text("开始作战",109,642,24,ink,Bold);
        c.text("ENTER",299,642,13,ink,Latin,Right);
        const float arrow = hot(deploy) ? 361 : 355;
        c.stroke({arrow-27,642},{arrow,642},ink,2);
        c.stroke({arrow-9,633},{arrow,642},ink,2);
        c.stroke({arrow,642},{arrow-9,651},ink,2);
        button(manual,"作战手册   H",false,18);
        c.border(box(82,706,17,17),hot(drill) ? paper : gold,1.4f,3);
        if (g.showDrill) {
            c.stroke({86,714},{90,718},gold,2);
            c.stroke({90,718},{96,710},gold,2);
        }
        c.text("显示新手引导",111,715,15,hot(drill) ? paper : muted);
        button(pace,g.turnBased ? (g.quickMatch ? "短局  6 分    P" : "标准  15 分    P") :
               (g.quickMatch ? "闪击    P" : "标准    P"),false,14);
        button(audio,g.audioEnabled ? "音效 开    L" : "音效 关    L",false,14);
    }

    void Frontend::debrief()
    {
        auto& c = canvas;
        const auto accent = g.gameWin ? gold : red;
        c.text(g.gameWin ? "战役胜利" : "战役失利",78,193,95,paper,Display);
        const char* reason = g.wonByLink ? (g.gameWin ? "成功守住中继，信号已送达。" : "敌方连续控制中继，完成了传输。")
                                       : (g.gameWin ? "部队攻破了敌军总部。" : "敌军突破防线，摧毁了我方总部。");
        if (g.turnBased) reason=g.battle.byPoints ? (g.gameWin ? "积分领先，信号已送达。" : "敌军率先完成了传输。") :
            (g.gameWin ? "部队攻破了敌军总部。" : "敌军突破防线，摧毁了我方总部。");
        c.text(reason,82,282,22,accent,Bold);
        c.fill(box(80,333,486,220),fade(deep,236),9);
        const auto stat = [&](int column,int row,const char* label,const std::string& value) {
            const float x = 106+column*156, y = 366+row*103;
            c.text(label,x,y,14,muted);
            c.text(value,x,y+38,33,paper,Digits);
        };
        if (g.turnBased) {
            const auto& t=g.battle;
            stat(0,0,"作战轮数",std::to_string(t.round));
            stat(1,0,"我方积分",std::to_string(t.score[PLAYER]));
            stat(2,0,"敌方积分",std::to_string(t.score[AI]));
            c.stroke({105,442},{541,442},line);
            stat(0,1,"击退敌军",std::to_string(t.kills[PLAYER]));
            stat(1,1,"中继夺取",std::to_string(t.captures));
            stat(2,1,"商队得分",std::to_string(t.tradePoints[PLAYER]));
        } else {
            stat(0,0,"作战时长",clockText(g.gameTimeSeconds));
            stat(1,0,"中继夺取",std::to_string(g.playerRelayCaptures));
            stat(2,0,"最长传输",clockText(g.bestLinkSeconds));
            c.stroke({105,442},{541,442},line);
            stat(0,1,"招募人数",std::to_string(g.playerUnitsQueued));
            stat(1,1,"援军批次",std::to_string(g.playerReserves));
            stat(2,1,"脉冲次数",std::to_string(g.playerSurgesUsed));
        }
        button(deploy,"再战一局     ENTER",true,21);
        button(manual,"返回整备   Esc",false,17);
        c.text("地图种子    " + std::to_string(g.currentMatchSeed),82,716,14,muted);
    }
}
