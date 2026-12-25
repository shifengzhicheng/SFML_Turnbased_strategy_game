#include "SoldierAnimation.h"
#include "TacticalLayout.h"

namespace ui
{
    namespace
    {
        using namespace tactics;
        using std::to_string;
        constexpr float scale=board::Size/82.f;
        Vec local(Vec p) { return (p-Vec{board::Left,board::Top})/scale; }
        Vec pos(int cell) { return local(board::point(cell)); }

        std::string name(const Town& t)
        {
            return std::string(t.fertile?"沃土":"矿区")+(t.frontier?"边镇":"主镇");
        }

        void settlement(Canvas& c, const Battle& battle, int index, bool hover)
        {
            const auto& town=battle.towns[index];
            const auto p=pos(town.cell);
            const bool active=battle.managing && battle.focusTown==index;
            const bool occupied=battle.occupant(town.cell)>=0;
            const bool blocked=battle.blocked(town);
            const auto tone=faction(town.owner);
            const auto area=box(p.x-37,p.y-37,74,74);
            if (active || (battle.managing && hover)) c.fill(area,fade(gold,86),8);
            c.border(area,active?paper:tone,active?5:battle.managing?3:2,8);
            if (!occupied) {
                const float x=p.x, y=p.y-7;
                c.circle({x,y},26,fade(ink,155),tone,1.5);
                if (town.fertile) {
                    for (int k=0;k<5;++k) {
                        const float u=x-21+k*7;
                        c.stroke({u,y+13},{u+10,y+4},k%2 ? Color{211,145,51}:gold,5);
                    }
                } else {
                    for (int k=0;k<3;++k) {
                        const float u=x-16+12*k,v=y+8+k%2*3;
                        c.poly({{u-6,v},{u+1,v-9},{u+9,v-2},{u+4,v+5},{u-5,v+5}},Color{123,143,146});
                        c.poly({{u-6,v},{u+1,v-9},{u+3,v-1}},paper);
                    }
                }
                c.fill(box(x-12,y-10,24,16),{242,212,158},1);
                c.fill(box(x+4,y-10,8,16),{173,130,81});
                c.fill(box(x-6,y-4,6,10),deep);
                if (town.building==Workshop) c.fill(box(x+7,y-21,5,14),muted);
                if (town.building==Outpost) {
                    for (int i=-1;i<=1;++i) c.fill(box(x+9*i-3,y-15,6,6),paper);
                } else {
                    c.poly({{x-17,y-8},{x-6,y-19},{x+8,y-19},{x+17,y-8}},tone);
                    c.poly({{x-6,y-19},{x+8,y-19},{x+17,y-8},{x+4,y-8}},fade(ink,85));
                }
                if (town.building==Farm) {
                    c.stroke({x-16,y-7},{x-16,y+8},paper,3);
                    c.stroke({x-23,y-14},{x-9,y},paper,3);
                    c.stroke({x-23,y},{x-9,y-14},paper,3);
                }
            }
            const std::string title=blocked?"受围":town.caravan?"商 "+to_string(town.caravan):
                town.building!=Vacant ? projects[town.building] : town.fertile?"沃土":"矿区";
            c.fill(box(p.x-25,p.y+19,50,20),ink,5);
            c.text(title,p.x,p.y+29,15,blocked?paper:tone,Bold,Center);
        }


        std::string describe(const Battle& b, const Plan& p)
        {
            if (!p.valid()) return {};
            if (p.target>=0) {
                const auto& enemy=b.pieces[p.target];
                return std::string(p.route.empty()?"攻击":"移动并攻击")+unitTitle(enemy.kind)+
                    "    -"+to_string(p.damage)+(p.damage>=enemy.hp?"   击破":"   剩余 "+to_string(enemy.hp-p.damage));
            }
            const int dest=p.route.back(), r=b.relay(dest);
            if (r>=0) return std::string(b.owner[r]!=b.side?"夺取":b.contested(r)?"解围":"驻守")+lanesCN[r]+"中继站";
            const int town=b.townAt(dest);
            if (town>=0) return (b.towns[town].owner==b.side?"驻守":"夺取")+name(b.towns[town]);
            return "移动 "+to_string(p.route.size())+" 格"+(b.terrain[dest]==Woods ? "    林地减伤 25%" :
                b.terrain[dest]==Hill ? "    高地 · 远程射程 +1" : paved(b.terrain[dest]) ? "    沿路半点" : "");
        }

        Vec walk(const Action& a, float now, float& stride, float& facing)
        {
            const auto& route=a.plan.route;
            const float progress=std::clamp((now-a.start)/(a.arrive-a.start),0.f,1.f)*route.size();
            const int step=std::min(static_cast<int>(progress),static_cast<int>(route.size())-1);
            const auto from=pos(step==0 ? a.origin : route[step-1]), to=pos(route[step]);
            stride=progress;
            if (to.x!=from.x) facing=to.x<from.x ? -1 : 1;
            return from+(to-from)*(progress-step);
        }
    }

    void Frontend::tacticsView()
    {
        auto& c=canvas;
        const auto& t=g.battle;
        const float now=g.gameTimeSeconds;
        const int hovered=board::cellAt(g.cursor);
        const bool orders=!t.deploying && !t.managing;
        const auto options=t.options(orders && t.interactive()?t.selected:-1);
        const auto hint=t.suggestion(options);
        const Plan preview=hovered>=0 && options[hovered].valid() ? options[hovered] :
            (hot(board::assist) || (g.showDrill && t.round==1 && hovered<0)) ? hint : Plan{};
        if (cachedTerrain!=g.terrainVersion) buildTerrain();
        c.fill(box(0,0,config::MapWidth,828),ink);
        cairo_save(c.cr());
        cairo_rectangle(c.cr(),0,76,config::MapWidth,678);
        cairo_clip(c.cr());
        const auto shake=g.effects.shake(now);
        cairo_translate(c.cr(),shake.x,shake.y);
        c.blit(terrain.image.get(),box(0,68,1128,720));
        cairo_translate(c.cr(),board::Left,board::Top);
        cairo_scale(c.cr(),scale,scale);
        for (int cell=0; cell<Count; ++cell) {
            const Vec center=pos(cell);
            const Box square=box(center.x-41,center.y-41,82,82);
            const auto inner=box(center.x-38,center.y-38,76,76);
            const auto& p=options[cell];
            const bool focus=cell==hovered && t.interactive();
            if (t.managing || (t.deploying && col(cell)>=4)) c.fill(square,fade(ink,75));
            if ((p.valid() && p.target<0) || (t.deploying && t.deploymentCell(cell))) {
                c.fill(square,fade({83,238,193},focus?160:95));
                c.border(inner,fade({203,255,213},175),1.4f,5);
                c.circle(center,4,fade(ink,125),mint,1.6f);
            }
            if (p.target>=0) {
                c.fill(inner,fade({255,86,51},85),5);
                c.border(inner,{255,105,70},3,5);
                for (int d : {-1,1}) c.poly({center+Vec{d*36.f,-7},center+Vec{d*27.f,0},center+Vec{d*36.f,7}},red);
            }
            if (focus) c.border(inner,paper,2.5f,5);
        }

        for (int i=0;i<TownCount;++i) settlement(c,t,i,t.towns[i].cell==hovered);
        for (int i=0;i<3;++i) {
            const int cell=t.relays[i], team=t.owner[i];
            const Vec p=pos(cell);
            const bool contested=t.contested(i);
            const auto tone=contested?paper:faction(team);
            const bool occupied=t.occupant(cell)>=0;
            c.circle(p,33,fade(ink,100),tone,3);
            c.circle(p,28,fade(tone,55),fade(paper,136),1);
            if (!occupied) sprite(team<0?"relay_neutral":team==PLAYER?"relay_player":"relay_enemy",p.x,p.y-5,62);
            const auto tag=box(p.x-24,p.y+19,48,20);
            c.fill(tag,ink,5);
            c.text(contested?"争夺":team==PLAYER?"我方":team==AI?"敌方":"中继",p.x,p.y+29,15,tone,Bold,Center);
        }
        if (preview.valid()) {
            Vec a=pos(t.pieces[preview.actor].cell);
            for (int cell : preview.route) {
                const Vec b=pos(cell);
                c.stroke(a,b,fade(ink,140),6);
                c.stroke(a,b,paper,3);
                c.circle(b,4,paper);
                a=b;
            }
            if (preview.target>=0) {
                const Vec b=pos(t.pieces[preview.target].cell);
                const Vec d=(b-a).normalized();
                for (float i=10; i<(b-a).length()-14; i+=15) c.stroke(a+d*i,a+d*(i+8),red,4);
            } else {
                c.circle(a,13,ink,gold,2);
                c.stroke(a+Vec{-5,0},a+Vec{-1,4},gold,2.5f);
                c.stroke(a+Vec{-1,4},a+Vec{6,-5},gold,2.5f);
            }
        }

        const auto& action=t.action;
        const auto* fx=g.effects.attacks.empty() ? nullptr : &g.effects.attacks.back();
        for (int i=0; i<static_cast<int>(t.pieces.size()); ++i) {
            const auto& u=t.pieces[i];
            const auto attack=fx && fx->sourceId==i+1?fx:nullptr;
            const auto hit=fx && fx->targetId==i+1?fx:nullptr;
            if (!u.hp && !hit) continue;
            Vec p=pos(u.cell);
            float stride=0, facing=u.team==PLAYER?1.f:-1.f;
            if (action.plan.actor==i && !action.arrived && !action.plan.route.empty())
                p=walk(action,now,stride,facing);
            const bool active=t.selected==i && !t.busy() && !t.managing;
            const auto tone=faction(u.team);
            if (active) {
                c.fill(box(p.x-38,p.y-38,76,76),fade(gold,65),6);
                c.border(box(p.x-38,p.y-38,76,76),gold,3,6);
                const float y=p.y-47+2*std::sin(now*5);
                c.poly({{p.x-8,y-5},{p.x+8,y-5},{p.x,y+3}},gold);
            }
            const bool onRelay=t.relay(u.cell)>=0 || t.townAt(u.cell)>=0;
            const Vec foot=p+Vec{0,onRelay?14.f:24.f};
            cairo_save(c.cr());
            cairo_translate(c.cr(),foot.x,foot.y);
            cairo_scale(c.cr(),1,.32);
            c.circle({0,0},onRelay?17:24,fade(ink,155),tone,2.6f);
            cairo_restore(c.cr());
            if (u.kind==UName::BASE) {
                soldier(u.kind,u.team,p.x,p.y+2,75);
            } else {
                const float fall=u.hp>0 ? 0.f : (now-hit->hitTime())/Casualty::fadeSeconds;
                auto pose=poseAt(u.kind,u.team,i+1,{0,0},stride,now,attack,hit,fall);
                if (!t.busy() && g.battleClockRunning())
                    pose.breath=1.5f*std::sin(3.8f*time+i*2.4f);
                if (!attack) pose.facing=facing;
                if (attack && stats(u.kind).range==1) pose.position+=pose.aim*(13.f*pose.swing);
                cairo_save(c.cr());
                cairo_translate(c.cr(),foot.x,foot.y-13);
                cairo_scale(c.cr(),1.22,1.22);
                drawSoldier(c,assets.at("unit_parts").get(),pose);
                cairo_restore(c.cr());
            }
            if (!u.hp) continue;
            c.fill(box(p.x-24,p.y-34,48,7),ink,3);
            const float life=44.f*u.hp/stats(u.kind).health;
            c.fill(box(p.x-22,p.y-32,life,3),tone,1.5f);
            if (preview.target==i) {
                const float after=44.f*std::max(u.hp-preview.damage,0)/stats(u.kind).health;
                c.fill(box(p.x-22+after,p.y-32,life-after,3),red,1);
            }
            if (u.ready() && u.team==PLAYER && t.interactive() && !active)
                c.circle(p+Vec{29,-29},4,mint,ink,1.5f);
            if (i!=action.plan.actor && u.kind!=UName::BASE && u.team==t.side && u.spent) {
                Vec mark=p+Vec{28,23};
                c.circle(mark,10,ink);
                c.stroke(mark+Vec{-5,0},mark+Vec{-1,4},mint,2);
                c.stroke(mark+Vec{-1,4},mark+Vec{5,-4},mint,2);
            }
            if (u.guard) {
                c.fill(box(p.x+14,p.y+9,22,23),ink,6);
                c.text("守",p.x+25,p.y+20,14,mint,Bold,Center);
            }
        }
        if (fx) {
            drawStrike(c,*fx,local(fx->start),local(fx->end),now);
            if (now>=fx->hitTime()) {
                const auto p=local(fx->end)-Vec{0,34+62*(now-fx->hitTime())};
                c.fill(box(p.x-26,p.y-14,52,28),ink,7);
                c.text("-"+to_string(fx->damage),p.x,p.y,21,gold,Digits,Center);
            }
        }
        cairo_restore(c.cr());

        c.fill(box(0,0,1128,76),ink);
        for (int team : {PLAYER,AI}) {
            const float x=team==PLAYER ? 26 : 724;
            const auto tone=faction(team);
            sprite(team==PLAYER?"base_player":"base_enemy",x+21,38,50);
            c.text(team==PLAYER?"我方":"敌方",x+56,26,18,tone,Bold);
            c.text(to_string(t.score[team])+" / "+to_string(t.goal),x+56,53,22,paper,Digits);
            c.text("中继 "+to_string(t.held(team))+"    +"+to_string(t.income(team))+" 分",x+165,26,14,muted);
            for (int j=0;j<t.goal;++j)
                c.fill(box(x+165+j*91.f/t.goal,47,91.f/t.goal-2,9),j<t.score[team]?tone:line,2);
        }
        c.text("第 "+to_string(t.round)+" 轮",495,37,22,paper,Bold,Right);
        c.fill(box(513,17,155,42),t.side==PLAYER?gold:blue,21);
        c.text(t.side==PLAYER?"我方回合":"敌方回合",590,38,19,ink,Bold,Center);
        button(board::sound,g.audioEnabled?"音效 开   L":"音效 关   L",false,15);

        c.fill(box(0,754,1128,74),ink);
        c.text(regionNames[t.region],28,776,16,gold,Bold);
        c.text("每座中继每轮 +1 分，商队送达 +2 分。达到 "+to_string(t.goal)+" 分并领先，或攻破总部。",123,776,16,paper,Bold);
        std::string lineText;
        const int town=hovered<0?-1:t.townAt(hovered);
        if (hot(board::shuffle) && t.opening) lineText="换图会重置布阵。首次行动或花费资源后锁定地图。";
        else if (t.deploying || (hot(board::arrange) && t.opening))
            lineText="点选我方士兵，再点左侧亮格自由调位。点「完成布阵」进入战斗，不消耗行动。";
        else if (town>=0 && (!preview.valid() || preview.target<0)) {
            const auto& site=t.towns[town];
            lineText=name(site)+"    "+projects[site.building]+"    "+(site.fertile?"农庄每轮 +2 粮":"工坊每轮 +2 料")+
                (t.blocked(site)?"    受围停产，进驻可解围":site.owner!=PLAYER?"    站上此格即可占领":"    按 E 经营");
        } else if (t.managing) lineText=t.developed?t.message:"点击地图上的村镇查看或建设。按 E 返回作战，经营和增援各有一次机会。";
        else if (g.showDrill && t.opening && hovered<0 && !hot(board::assist))
            lineText="点亮格移动，点红框进攻。开局可换图和布阵，点「经营」发展村镇。";
        else if (hovered>=0 && t.relay(hovered)>=0 && t.contested(t.relay(hovered)))
            lineText="空站旁有敌军，暂时不得分。派兵站上中继即可解除争夺。";
        else if (preview.valid()) lineText=describe(t,preview);
        else if (hovered>=0 && t.occupant(hovered)>=0) {
            const auto& u=t.pieces[t.occupant(hovered)];
            lineText=std::string(unitTitle(u.kind))+"    生命 "+to_string(u.hp)+" / "+to_string(stats(u.kind).health)+
                "    攻击 "+to_string(stats(u.kind).attack)+"    射程 "+to_string(t.reach(u.kind,u.cell))+"    "+stats(u.kind).trait;
        } else if (hovered>=0 && t.terrain[hovered]==Water) lineText="水域无法通过，远程单位可以隔水攻击。";
        else if (hovered>=0 && t.terrain[hovered]==Woods) lineText="进入林地消耗 2 点移动力，受到的伤害降低 25%。";
        else if (hovered>=0 && t.terrain[hovered]==Peak) lineText="山峰无法翻越，也会阻挡射击。可沿山口迂回。";
        else if (hovered>=0 && t.terrain[hovered]==Hill) lineText="登高消耗 2 点移动力，射手和攻城车射程 +1。";
        else if (hovered>=0 && paved(t.terrain[hovered])) lineText="沿道路和桥梁连续行军，每格仅需半点移动力。";
        else lineText=t.message;
        for (int i=0; i<5; ++i) if (orders && hot(board::buy(i))) {
            const auto& s=stats(Roster[i]);
            lineText=std::string(unitTitle(Roster[i]))+"    生命 "+to_string(s.health)+"    攻击 "+to_string(s.attack)+
                "    移动 "+to_string(s.move)+"    射程 "+to_string(s.range)+"    "+s.trait;
        }
        if (orders && t.interactive() && t.readyCount()==0 && hovered<0 && !hot(box(left,445,width,221)))
            lineText="本轮行动完毕。可以招募增援，点击「结束回合」交给敌方行动。";
        if (lineText.empty()) lineText=g.showDrill?"点击亮格移动，点击红框敌人直接进攻。没有倒计时。":"本轮未行动的士兵将自动防守。";
        c.text(lineText,28,806,16,muted,Body,Left,756);
        if (t.opening) {
            button(board::shuffle,"换张地图   R",false,16);
            button(board::arrange,t.deploying?"完成布阵   D":"自由布阵   D",t.deploying,16);
        } else {
            bool trading=false;
            for (const auto& town:t.towns) if (town.caravan) {
                const float x=town.owner==PLAYER?813:969;
                c.text(town.owner==PLAYER?"我方商队":"敌方商队",x,776,15,faction(town.owner),Bold);
                c.text(t.blocked(town)?"受围暂停":"还需 "+to_string(town.caravan)+" 次结算",x,804,15,paper);
                trading=true;
            }
            if (!trading) {
                c.text("亮格  移动",810,790,15,mint,Bold);
                c.text("红框  进攻",916,790,15,red,Bold);
                c.text("金圈  中继",1020,790,15,gold,Bold);
            }
        }
        tacticsPanel(hint,hovered<0?Plan{}:options[hovered]);
    }

    void Frontend::tacticsPanel(const Plan& hint,const Plan& preview)
    {
        const auto& t=g.battle;
        auto& c=canvas;
        const bool enabled=t.interactive();
        const auto tone=faction(t.side);
        constexpr float right=left+width;
        c.fill(box(1128,0,344,828),deep);
        c.fill(box(1128,0,344,76),panel);
        c.fill(box(1128,74,344,2),fade(tone,165));
        c.text(t.deploying?"自由布阵":t.managing?"村镇经营":t.side==PLAYER ? "部队指挥" : "敌军行动",left,37,23,paper,Bold);
        c.text("待行动   "+to_string(t.readyCount())+" / "+to_string(t.living(t.side)),right,38,16,tone,Bold,Right);
        if (t.managing) {
            const auto& site=t.towns[t.focusTown];
            c.text(name(site),left,116,24,paper,Bold);
            c.text(t.blocked(site)?"受围停产":site.owner==PLAYER?"我方控制":site.owner<0?"中立":"敌方控制",right,116,16,faction(site.owner),Bold,Right);
            c.text(site.fertile?"沃土适合农庄，每轮产 2 粮":"矿区适合工坊，每轮产 2 料",left,153,16,muted);
            c.fill(box(left,180,width,46),ink,6);
            c.text(projects[site.building],left+14,203,17,paper,Bold);
            const std::string info=site.caravan?"商队还需 "+to_string(site.caravan)+" 次结算":
                site.building==Farm?"每轮 +"+to_string(site.yield(Farm))+" 粮":
                site.building==Workshop?"每轮 +"+to_string(site.yield(Workshop))+" 料":
                site.building==Outpost?"优先出兵":site.frontier?"可建前哨":"后方城镇";
            c.text(info,right-14,203,16,gold,Bold,Right);
        } else if (t.selected>=0) {
            const auto& u=t.pieces[t.selected];
            const auto& s=stats(u.kind);
            c.circle({left+36,133},35,ink,fade(tone,130));
            soldier(u.kind,u.team,left+36,131,77);
            c.text(unitTitle(u.kind),left+86,114,23,paper,Bold);
            c.text(to_string(u.hp)+" / "+to_string(s.health),right,115,19,tone,Digits,Right);
            c.text(s.trait,left+86,150,15,muted,Body,Left,221);
            c.fill(box(left,183,width,44),ink,6);
            const auto stat=[&](int i,const char* name,int value) {
                const auto x=left+102*i;
                c.text(name,x+14,205,15,muted);
                c.text(to_string(value),x+85,205,20,paper,Digits,Right);
                if (i) c.stroke({x,193},{x,217},line);
            };
            stat(0,"攻击",s.attack);
            stat(1,"移动",u.moved?0:s.move);
            stat(2,"射程",t.reach(u.kind,u.cell));
        } else {
            c.text(t.side==PLAYER?"本轮行动完毕":"敌方回合",left,130,23,paper,Bold);
            c.text(t.side==PLAYER?"可以增援，或结束回合。":"正在选择进攻目标…",left,176,17,muted);
        }
        if (t.managing) c.text("点击地图上的村镇切换选址",left,254,16,mint,Bold);
        else if (t.deploying) c.text("点士兵，再点左侧亮格调整位置",left,254,16,mint,Bold);
        else if (preview.valid()) c.text(describe(t,preview),left,254,16,preview.target>=0?red:mint,Bold,Left,width);
        else if (hint.valid()) c.text("建议    "+describe(t,hint),left,254,16,mint,Bold,Left,width);
        else c.text(t.busy()?t.message:t.side==AI?"请等待敌军行动":"可增援或经营村镇",left,254,16,muted);
        const auto control=[&](Box area,const std::string& text,bool available) {
            surface(area,false,available);
            c.text(text,area.getCenter().x,area.getCenter().y,16,available?paper:fade(muted,130),Bold,Center);
        };
        if (t.managing) button(board::assist,"返回作战     E",false,16);
        else if (t.deploying) button(board::assist,"完成布阵     D",false,16);
        else {
            control(board::assist,"按建议行动     F",hint.valid() && enabled);
            if (hint.valid() && enabled) c.border(board::assist,fade(mint,180),1.2f,6);
        }
        control(board::next,t.managing?"下一镇   Tab":"下一人   Tab",enabled && (t.managing || t.readyCount()>1));
        control(board::undo,"撤回移动   Z",t.canUndo());
        const auto gain=t.production(PLAYER);
        c.text("粮食",left,407,15,muted,Bold);
        c.text(to_string(t.funds[PLAYER]),left+48,407,21,gold,Digits);
        c.text("+"+to_string(gain.food)+" / 轮",left+88,407,14,mint,Bold);
        c.text("工料",left+158,407,15,muted,Bold);
        c.text(to_string(t.materials[PLAYER]),left+206,407,21,paper,Digits);
        c.text("+"+to_string(gain.materials)+" / 轮",right,407,14,mint,Bold,Right);
        control(board::army,"增援",enabled && !t.deploying);
        control(board::economy,t.developed?"经营 · 已用    E":"经营    E",enabled && !t.deploying);
        if (!t.developed && enabled && !t.deploying) c.circle({right-119,447},4,gold);
        const auto activeTab=t.managing ? board::economy : board::army;
        c.fill(box(activeTab.position.x+23,463,104,3),gold,1);
        if (t.managing) {
            const auto& site=t.towns[t.focusTown];
            c.text("每轮经营一次",left,488,15,muted);
            c.text(t.developed?"本轮已用":site.building==Vacant?"选择建设项目":"改建会替换旧建筑",right,488,14,gold,Bold,Right);
            const std::string benefit[]={"每轮 +"+to_string(site.yield(Farm))+" 粮","每轮 +"+to_string(site.yield(Workshop))+" 料",
                                         "就近增援","两次结算 +2 分"};
            std::string prompt=t.developed?"已经营，可切回增援页":site.owner!=PLAYER?"进驻村镇即可接收已有建筑":
                t.blocked(site)?"派兵进驻即可解围":"点地图选镇，悬停项目查看条件";
            for (int i=0;i<4;++i) {
                const auto area=board::build(i);
                const auto p=area.getCenter();
                const auto project=static_cast<Project>(i);
                const auto* reason=t.restriction(t.focusTown,project);
                const auto cost=prices[i];
                const auto price=(cost.food ? to_string(cost.food)+" 粮 " : "")+(cost.materials ? to_string(cost.materials)+" 料" : "");
                surface(area,false,!reason);
                c.text(to_string(i+1),left+15,p.y,14,muted,Digits,Center);
                c.text(projects[i],left+33,p.y,16,reason?muted:paper,Bold);
                c.text(benefit[i],left+90,p.y,14,!reason && i<2 && site.yield(project)==2 ? mint : muted);
                c.text(price,right-12,p.y,14,reason?muted:gold,Bold,Right);
                if (hot(area)) prompt=reason ? reason : i==3 ? "守住边镇，受围暂停，失守取消" :
                    i==2 ? "新兵优先出现在前哨旁边" : site.building==Vacant ? "立刻建成，本轮起产出" : "改建后原有产出会消失";
            }
            c.text(prompt,left,684,14,muted,Body,Left,width);
        } else {
            for (int i=0;i<5;++i) {
                const auto area=board::buy(i);
                const int kind=Roster[i];
                const bool ok=enabled && !t.deploying && t.canRecruit(kind);
                const auto p=area.position;
                const auto y=area.getCenter().y;
                const char* labels[]={"克骑兵","克步兵","突袭远程","重甲前排","远程攻城"};
                surface(area,false,ok);
                c.text(to_string(i+1),p.x+14,y,15,muted,Digits,Center);
                soldier(kind,PLAYER,p.x+46,y,40,ok?1.f:.56f);
                c.text(unitTitle(kind),p.x+75,y,16,ok?paper:muted,Bold);
                c.text(labels[i],p.x+151,y,14,muted);
                c.text(to_string(stats(kind).cost)+" 粮",right-16,y,15,ok?gold:muted,Bold,Right);
            }
            const auto prompt=t.deploying?"布阵期间可免费调整站位":t.side==AI?"敌军行动中，可用 X 加速":t.recruited?"已调遣增援，下轮出动":
                t.living(PLAYER)>=ArmyLimit?"兵力已满，上限 7 名":"每轮可招 1 人，下轮行动";
            c.text(prompt,left,684,14,muted);
        }
        if (enabled) {
            button(board::end,t.deploying?"确认站位    Enter":"结束回合    Enter",true,20);
            if (!t.deploying && hot(board::end)) {
                c.fill(box(left,669,width,30),deep);
                c.text("未移动也未攻击的士兵将自动防守",left,684,14,gold);
            }
        } else control(board::end,t.side==AI?"敌方回合":"行动中",false);
        button(speed,g.speed==1?"1 倍  X":"2 倍  X",false,14);
        button(help,"手册   H",false,14);
        button(pause,"暂停   Esc",false,14);
    }
}
