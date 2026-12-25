#include "Frontend.h"
#include "GameNames.h"

namespace ui
{
    void Frontend::dialog(Box area)
    {
        canvas.fill(box(0,0,1472,828),{3,16,20,181});
        canvas.fill(box(area.position.x,area.position.y+10,area.size.x,area.size.y),fade(ink,100),14);
        canvas.fill(area,ink,14);
        canvas.border(area,line,1.5f,14);
        canvas.fill(box(area.position.x+40,area.position.y,52,4),gold);
    }

    void Frontend::handbook()
    {
        auto& c=canvas;
        dialog(box(225,96,1022,636));
        c.text("作战手册",268,147,35,paper,Display);
        c.text("FIELD MANUAL",444,150,15,gold,Latin);
        button(close,"关闭   H",false,15);
        c.stroke({268,190},{1202,190},line);
        const auto section = [&](int col,int row,const char* title,const char* a,const char* b,const char* d) {
            const float x=268+col*486, y=230+row*166;
            c.text("0"+std::to_string(row*2+col+1),x,y,18,gold,Digits);
            c.text(title,x+40,y,20,paper,Bold);
            int i=0;
            for (const char* text : {a,b,d}) c.text(text,x,y+40+27*i++,16,muted,Body,Left,445);
        };
        if (g.turnBased) {
            section(0,0,"看地形，排兵布阵","首次行动或花费前，R 换地图，D 自由布阵。",
                    "选红方士兵，点左侧亮格调整站位，按 D 确认。",
                    "开战后每人可走一次、攻一次。攻击后本轮待命。");
            section(1,0,"争夺中继，打通商路","站上中继即可占领，每轮每站 1 分。商队送达得 2 分。",
                    g.quickMatch ? "双方行动后结算。达到 6 分并领先即胜，平分继续。" :
                    "双方行动后结算。达到 15 分并领先即胜，平分继续。",
                    "空站或空镇紧邻敌兵时停产停分。攻破总部直接获胜。");
            section(0,1,"行军与射界","沿路和桥走半点，平地一点，进林地或高地两点。",
                    "射手和攻城车登高射程 +1。水域可隔岸射击。",
                    "山峰挡路也挡射击。林地或原地待命减伤 25%，不叠加。");
            section(1,1,"发展村镇    E","总部每轮供 2 粮 1 料。停在村镇即可占领并接收建筑。",
                    "经营页点地图选镇，每轮可建造、改建或派商队一次。",
                    "沃土建农庄、矿区建工坊产量翻倍。改建替换旧建筑。");
            section(0,2,"前哨或商队","每轮可用粮征一人，下轮出动。前哨附近优先出兵。",
                    "已开发的边镇可派商队，需守过两次结算。",
                    "被围会暂停，失守则损失商队。每方同时限一支。");
            section(1,2,"下达命令","点亮格走，点红框自动进攻。F 按建议行动，Tab 换人。",
                    "Z 撤回上次单独移动和占领，花费资源后不能撤回。",
                    "Enter 交接回合，X 倍速，L 音效，Esc 暂停。");
            return;
        }
        section(0,0,"守住信号，或直取总部","红色是我军，蓝色是敌军。摧毁敌方总部即可获胜。",
                "传输开放后，连续控制至少两座中继站 60 秒也能获胜。",
                g.quickMatch ? "闪击从开局即可传输，丢掉多数时进度清零。" : "标准局 04:00 开放传输，丢掉多数时进度清零。");
        section(1,0,"选线与增援","按 A / S / D，或点击上、中、下路的中继站。",
                "按 R 免费呼叫所选援军，冷却 60 秒，最多储备一队。",
                "按 1–5 招募，训练完成后随每 8 秒一波的部队出发。");
        section(0,1,"驻守与转线","按 Q 切换推进或驻守。驻守会召回已越过中继的部队。",
                "右键另一路或按 Shift + A / S / D 调动当前路线全军。",
                "转线冷却 20 秒。进入总攻后，全部部队向总部推进。");
        section(1,1,"兵种克制与脉冲","步兵克骑兵，骑兵克射手与攻城车，射手克步兵。",
                "按 F 消耗 45 指挥点，本路友军立即恢复 10% 生命。",
                "伤害提高 22%，移动和攻击加快，持续 13 秒。");
        section(0,2,"经济与科技","占领中继获得 18 指挥点，每座每次补给再加 2 点。",
                "E 升经济，T 升科技并选战术，B 建兵营，V 建箭塔。",
                "Shift + 1–5 提升精通，每级增加 10% 基础伤害和生命。");
        section(1,2,"战局控制","空格或 Esc 暂停。暂停后可重开或返回整备界面。",
                "X 切换倍速，L 开关音效，Tab 切换新手引导。",
                "悬停总部查看防区。攻入敌方防区，每次补给都会对总部造成伤害。");
    }

    void Frontend::rewards()
    {
        auto& c = canvas;
        dialog(box(212,165,1048,480));
        c.text("选择战术",252,222,36,paper,Display);
        c.text("科技 "+std::to_string(g.playerUpgradeLevel)+" 级     /     选择一项强化，继续作战",253,261,16,muted);
        if (g.playerRewardRerolls) button(reroll,"重新抽取   R");
        else c.text("已使用重抽",reroll.getCenter().x,228,16,muted,Body,Center);
        for (int i=0; i<3; ++i) {
            const auto& card = g.perkChoices[i];
            const Box area = reward(i);
            const auto [x,y] = area.position;
            const auto center = area.getCenter().x;
            surface(area);
            const Color accent = hot(area)?gold:mint;
            if (hot(area)) c.border(area,gold,2,6);
            c.text(std::to_string(i+1),x+23,y+23,18,accent,Latin,Center);
            c.circle({center,y+81},48,deep,fade(accent,80));
            if (card.type <= perk::SiegeCraft) {
                constexpr int units[] = {UName::INFANTRY,UName::GUARDIAN,UName::SHOOTER,UName::CAVALRY,UName::SIEGE};
                soldier(units[card.type],PLAYER,center,y+80,106);
            } else {
                const char* name = card.type == perk::TowerCraft ? "tower_player" :
                    card.type == perk::Logistics ? "barracks_player" :
                    card.type == perk::Mining ? "base_player" : "command_crest";
                sprite(name,center,y+81,80);
            }
            c.text(card.title,center,y+162,26,paper,Bold,Center);
            c.text(card.description,center,y+206,16,paper,Body,Center,282);
            c.stroke({x+25,y+236},{x+287,y+236},line);
            const int level = g.perkLevel(PLAYER,card.type);
            c.text(card.type==perk::WarChest?"即时补给":"等级  "+std::to_string(level)+"   升至   "+std::to_string(level+1),
                   center,y+265,16,accent,Bold,Center);
        }
        c.text("点击卡片或按数字键 1 / 2 / 3",736,616,15,muted,Body,Center);
    }

    void Frontend::overlay()
    {
        auto& c=canvas;
        if (g.helpVisible) { handbook(); return; }
        if (g.gameSceneState!=SCENE_GAME) return;
        if (g.perkOverlayVisible) { rewards(); return; }
        if (g.restartConfirmVisible || g.quitConfirmVisible) {
            dialog(box(456,273,560,284));
            c.text(g.quitConfirmVisible?"返回整备界面？":"重新开始作战？",498,337,35,paper,Display);
            c.text("本局进度将丢失。",498,400,18,muted);
            button(cancel,"取消   N");
            button(confirm,g.quitConfirmVisible?"返回整备   Y":"重新开始   Y",true);
        } else if (g.gamePaused) {
            dialog(box(456,273,560,284));
            c.text("作战暂停",498,337,36,paper,Display);
            if (g.turnBased) c.text("第 "+std::to_string(g.battle.round)+" 轮",973,337,24,gold,Bold,Right);
            else c.text(clockText(g.gameTimeSeconds),973,337,32,gold,Digits,Right);
            c.text(std::string(g.turnBased?"回合制":g.quickMatch?"闪击":"标准")+"模式     /     "+(g.easyAI?"简单":"标准")+"对手     /     "+reserveSquads[g.reserveType[PLAYER]].title,498,401,17,muted);
            button(resume,"继续   Esc",true);
            button(restart,"重开   C");
            button(leave,"整备   M");
        }
    }
}
