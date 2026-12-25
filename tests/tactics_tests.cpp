#include "Game.h"
#include "TacticalLayout.h"
#include <iostream>
#include <stdexcept>
#include <set>
#include <algorithm>

namespace
{
    using namespace tactics;
    using namespace UName;
    using Key=sf::Keyboard::Key;
    void check(bool ok,const char* what) { if (!ok) throw std::runtime_error(what); }
    void key(Game& g,Key k) { g.input({},sf::Event::KeyPressed{k}); }
    void click(Game& g, ui::Box area)
    {
        const sf::Vector2i p(area.getCenter());
        g.input(p,sf::Event::MouseButtonPressed{sf::Mouse::Button::Left,p});
        g.input(p,sf::Event::MouseButtonReleased{sf::Mouse::Button::Left,p});
    }
    void settle(Game& g)
    {
        for (int n=0;n<500 && g.battle.busy() && !g.gameOver;++n) g.advanceBattle(.025f);
        check(!g.battle.busy(),"animation failed to finish");
    }

    void inputRules()
    {
        Game g;
        g.matchSeedOverride=303;
        auto& t=g.battle;
        check(g.turnBased,"the default game mode should be turn-based");
        click(g,ui::audio);
        check(!g.audioEnabled,"mute from briefing");
        click(g,ui::deploy);
        check(t.side==PLAYER && t.round==1 && t.readyCount()==4,"turn starts with the player");
        for (int i=0;i<Count;++i)
            check(ui::board::cellAt(sf::Vector2i(ui::board::point(i)))==i,"hit test must match drawn tiles");
        for (int i=0;i<500;++i) g.advanceBattle(.25f);
        check(!g.gameTimeSeconds && t.funds[0]==3 && t.score[1]==0,"thinking time must be free");
        const int first=t.selected;
        check(t.pieces[first].cell==at(3,5),"first soldier in center lane");
        click(g,ui::board::tile(at(8,1)));
        check(!t.busy(),"water is impassable");
        click(g,ui::board::tile(t.relays[1]));
        check(t.busy(),"clicking a lit square starts walking");
        key(g,Key::Enter);
        key(g,Key::H);
        g.advanceBattle(.2f);
        check(t.side==PLAYER && g.gameTimeSeconds==0 && t.pieces[first].cell==at(3,5),"animation locks orders and manual freezes time");
        key(g,Key::Escape);
        settle(g);
        check(t.held(PLAYER)==1 && t.captures==1 && t.selected!=first && t.canUndo(),"arrival claims relay and advances selection");
        click(g,ui::board::undo);
        check(t.held(PLAYER)==0 && !t.captures && t.selected==first && t.pieces[first].cell==at(3,5) &&
              !t.pieces[first].spent && !t.canUndo(),"undo restores ownership, location and action");
        click(g,ui::board::assist);
        settle(g);
        click(g,ui::board::buy(1));
        click(g,ui::board::buy(0));
        check(t.funds[PLAYER]==0 && !t.canUndo() && t.recruits[PLAYER]==1 && !t.pieces.back().ready(),
              "reinforcement costs, action lock and undo boundary");
        const int recruit=static_cast<int>(t.pieces.size())-1;
        click(g,ui::board::end);
        check(t.side==AI && t.pieces[2].guard,"unused soldiers defend");
        const auto aiMoney=t.funds[AI];
        key(g,Key::Num1); key(g,Key::F); key(g,Key::Enter);
        check(t.side==AI && t.funds[AI]==aiMoney && !t.busy(),"player cannot give AI commands");
        key(g,Key::Escape);
        const float frozen=g.gameTimeSeconds;
        g.advanceBattle(.2f);
        check(g.gameTimeSeconds==frozen,"pause freezes the opponent");
        key(g,Key::Escape);
        for (int i=0;i<500 && t.side==AI;++i) g.advanceBattle(.04f);
        check(t.side==PLAYER && t.round==2 && t.funds[PLAYER]==2 && t.pieces[recruit].ready() &&
              t.score[PLAYER]==t.income(PLAYER) && t.score[AI]==t.income(AI),"one income and one score per full round");
        click(g,ui::board::sound);
        check(g.audioEnabled,"sound switches during play");
        key(g,Key::C); key(g,Key::Y);
        check(t.round==1 && !t.held(AI) && t.pieces.size()==10 && !t.busy() && !t.recruited,"restart resets tactics");
        key(g,Key::Escape); key(g,Key::M); key(g,Key::Y);
        click(g,ui::mode); click(g,ui::deploy);
        g.advanceBattle(.12f);
        check(!g.turnBased && g.gameTimeSeconds>0 && g.Base_red!=nullptr,"optional real-time mode is still playable");
    }

    void combat()
    {
        Game g;
        auto& t=g.battle;
        const auto setup=[&] {
            g.matchSeedOverride=303;
            g.startMatch();
            t.terrain.fill(Plain);
            t.pieces[t.selected].cell=at(5,5);
        };
        setup();
        const int a=t.selected,b=t.occupant(at(13,5));
        const int hp=t.pieces[b].hp;
        t.pieces[b].cell=at(9,5);
        const Plan hit=t.options(a)[at(9,5)];
        check(hit.target==b && hit.route.size()==3 && hit.damage==36,"click-to-approach preview");
        click(g,ui::board::tile(at(9,5)));
        for(int n=0;n<40 && g.effects.attacks.empty();++n) g.advanceBattle(.02f);
        check(!g.effects.attacks.empty() && t.pieces[b].hp==hp && t.pieces[a].cell==at(8,5),"arrival precedes damage");
        const float impact=g.effects.attacks.front().hitTime();
        while (g.gameTimeSeconds<impact) g.advanceBattle(.01f);
        check(t.pieces[b].hp==hp-hit.damage,"damage matches preview at contact");
        settle(g);
        check(t.message.find("36")!=std::string::npos,"completed attack notice must retain damage");
        check(t.pieces[a].spent && !t.canUndo() && t.held(PLAYER)==1 && !t.select(a),"one strike per turn");
        check(t.income(PLAYER)==1,"a garrison scores even with an adjacent enemy");
        t.pieces[a].hp=0;
        check(t.income(PLAYER)==0 && t.held(PLAYER)==1 && t.contested(1),"a contested empty relay keeps its flag but earns no point");
        t.pieces[b].cell=at(10,5);
        check(t.income(PLAYER)==1,"scoring resumes when enemy withdraws");
        setup();
        t.pieces[b].cell=at(9,5);
        click(g,ui::board::tile(at(8,5)));
        settle(g);
        check(t.selected==a && t.canUndo() && !t.options(a)[at(7,5)].valid() &&
              t.options(a)[at(9,5)].target==b,"a move leaves an attack but not a second move");
        t.pieces[b].hp=1;
        key(g,Key::F);
        settle(g);
        check(t.occupant(at(9,5))<0 && t.kills[PLAYER]==1 && !t.canUndo(),"lethal attack removes target");
        setup();
        t.pieces[b].cell=at(6,5);
        t.pieces[b].kind=CAVALRY;
        check(t.options(a)[at(6,5)].damage==54,"infantry counters cavalry");
        t.terrain[at(6,5)]=Woods;
        t.pieces[b].guard=true;
        check(t.options(a)[at(6,5)].damage==40,"cover and guarding must not stack");
        setup();
        t.pieces[a].kind=SIEGE;
        t.pieces[a].cell=at(12,5);
        const int hq=t.occupant(at(16,5));
        t.pieces[hq].hp=76;
        check(t.options(a)[at(16,5)].damage==76,"artillery doubles damage to a base");
        click(g,ui::board::tile(at(16,5)));
        settle(g);
        check(g.gameOver && g.gameWin && !t.byPoints && g.gameSceneState==SCENE_GAMEOVER,"HQ victory");
        key(g,Key::Enter);
        check(!g.gameOver && t.round==1 && t.pieces[a].kind==INFANTRY,"rematch is clean");
    }

    void maps()
    {
        std::set<std::array<Terrain,Count>> unique;
        for (unsigned seed=1;seed<=500;++seed) {
            Battle t, copy;
            t.start(seed,0,false,false);
            copy.start(seed,0,true,true);
            check(t.terrain==copy.terrain && t.relays==copy.relays,"fixed seed must reproduce the geography");
            unique.insert(t.terrain);
            std::array<bool,Count> seen{};
            std::vector<int> queue{home(PLAYER)};
            seen[queue.front()]=true;
            for (std::size_t i=0;i<queue.size();++i) {
                int c=queue[i];
                for (int n : {c-1,c+1,c-Columns,c+Columns}) {
                    if (n<0 || n>=Count || distance(c,n)!=1 || seen[n] || !passable(t.terrain[n])) continue;
                    seen[n]=true;
                    queue.push_back(n);
                }
            }
            for (int cell=0;cell<Count;++cell) {
                check(seen[cell]==passable(t.terrain[cell]),"isolated land");
                check(t.terrain[cell]==t.terrain[opposite(cell)],"unfair terrain");
            }
            check(t.relays[0]==opposite(t.relays[2]),"outlying relay offset");
            for (int c : t.relays) check(seen[c] && t.townAt(c)<0,"unreachable relay");
            for (int i=0;i<TownCount;++i) {
                const auto& town=t.towns[i];
                check(town.cell==copy.towns[i].cell && town.fertile==copy.towns[i].fertile,"seed changed site");
                check(town.cell==opposite(t.towns[i^1].cell) && seen[town.cell] && t.townAt(town.cell)==i &&
                    t.occupant(town.cell)<0,"overlapping or unreachable settlement");
            }
            for (const auto& u:t.pieces) check(seen[u.cell] && u.hp==stats(u.kind).health,"bad deployment");
            if (t.region==River) check(std::count(t.terrain.begin(),t.terrain.end(),Bridge)==3,"river crossings");
        }
        check(unique.size()==500,"map diversity");
        for (int seed=0;seed<75;++seed) {
            Battle t;
            t.start(seed,0,false,false);
            for (int id=1;id<=4;++id) {
                // Solve independently with bounded edge relaxation. Check
                // both missing destinations and the cost of each preview.
                auto unit=t.pieces[id];
                const int budget=stats(unit.kind).move*2;
                const auto cost=[&](int a,int b) {
                    if (t.terrain[b]==Woods || t.terrain[b]==Hill) return 4;
                    return paved(t.terrain[a]) && paved(t.terrain[b]) ? 1 : 2;
                };
                Costs best;
                best.fill(9999);
                best[unit.cell]=0;
                for (int k=0;k<budget;++k) for (int i=0;i<Count;++i) if (best[i]<budget)
                    for (int n : {i+1,i-1,i-Columns,i+Columns}) {
                        if (n<0 || n>=Count || distance(i,n)!=1 || !passable(t.terrain[n]) || t.occupant(n)>=0) continue;
                        best[n]=std::min(best[n],best[i]+cost(i,n));
                    }
                const auto legal=t.options(id);
                for (int i=0;i<Count;++i) {
                    const auto& plan=legal[i];
                    if (t.occupant(i)<0) check(plan.valid()==(best[i]<=budget),"incorrect movement range");
                    if (!plan.valid()) continue;
                    int last=unit.cell,spent=0;
                    for (int cell:plan.route) {
                        check(distance(last,cell)==1 && passable(t.terrain[cell]) && t.occupant(cell)<0,"invalid route");
                        spent+=cost(last,cell);
                        last=cell;
                    }
                    check(spent<=budget && spent==best[last],"nonoptimal tactical path");
                }
            }
        }
    }

    void terrainRules()
    {
        Battle t;
        t.start(300,0,false,false);
        int a=t.selected, b=t.occupant(at(13,5));
        t.terrain.fill(Plain);
        check(!t.options(a)[at(7,5)].valid(),"four plain tiles exceed three points");
        for (int x=3;x<=10;++x) t.terrain[at(x,5)]=Road;
        check(t.options(a)[at(9,5)].route.size()==6 && !t.options(a)[at(10,5)].valid(),"road discount");
        t.terrain[at(4,5)]=Woods;
        check(!t.options(a)[at(6,5)].valid(),"woods slow movement");
        t.terrain[at(4,5)]=Peak;
        check(!t.options(a)[at(4,5)].valid(),"peaks block movement");
        t.pieces[a].kind=SHOOTER;
        t.pieces[a].moved=true;
        t.pieces[b].cell=at(7,5);
        t.terrain[at(4,5)]=Water;
        check(!t.options(a)[at(7,5)].valid(),"range from low ground");
        t.terrain[at(3,5)]=Hill;
        check(t.options(a)[at(7,5)].target==b,"high ground reaches across water");
        t.terrain[at(5,5)]=Peak;
        check(!t.options(a)[at(7,5)].valid(),"mountains block shooting");
    }

    void economy()
    {
        Game g;
        g.matchSeedOverride=302;
        g.startMatch();
        auto& t=g.battle;
        int a=t.selected;
        const unsigned version=g.terrainVersion;
        click(g,ui::board::shuffle);
        check(g.currentMatchSeed==303 && t.region==River && g.terrainVersion!=version,"reroll updates map");
        key(g,Key::D);
        click(g,ui::board::tile(at(0,4)));
        check(t.pieces[a].cell==at(0,4) && !t.pieces[a].moved && t.readyCount()==4,"free setup");
        click(g,ui::board::tile(at(4,5)));
        check(t.pieces[a].cell==at(0,4),"cannot deploy at front");
        key(g,Key::Enter);
        check(!t.deploying && t.side==PLAYER,"confirm setup");
        click(g,ui::board::economy);
        check(t.managing && t.focusTown==0,"home settlement selected");
        click(g,ui::board::build(Farm));
        check(t.towns[0].building==Farm && t.materials[PLAYER]==0 && t.production(PLAYER).food==4,"local farm bonus");
        check(!t.invest(0,Workshop) && !t.opening && t.funds[PLAYER]==3,"one investment per turn");
        key(g,Key::R);
        key(g,Key::E);
        key(g,Key::Num1);
        check(g.currentMatchSeed==303 && t.recruited && t.funds[PLAYER]==1,"recruit independently and lock reroll");
        key(g,Key::Enter);
        for (int i=0;i<450 && t.side==AI;++i) g.advanceBattle(.06f);
        check(t.funds[PLAYER]==5 && t.materials[PLAYER]==1 && !t.developed && t.towns[1].building!=Vacant,
              "both economies settle once");
        check(t.invest(0,Workshop) && t.production(PLAYER).food==2 && t.production(PLAYER).materials==2,"replace building");

        // Capturing an active trading post cancels delivery unless undone.
        g.matchSeedOverride=303;
        g.startMatch();
        auto& town=t.towns[2];
        t.pieces[a].cell=town.cell-1;
        town.owner=AI;
        town.building=Workshop;
        town.caravan=1;
        check(t.blocked(town) && t.production(AI).materials==1,"blockade stops income");
        check(t.order(town.cell,0),"town capture order");
        settle(g);
        check(town.owner==PLAYER && !town.caravan && town.building==Workshop,"capture production and cancel trade");
        check(t.undo() && town.owner==AI && town.caravan==1,"undo recovers trade");
        check(t.order(town.cell,g.gameTimeSeconds),"recapture");
        settle(g);
        t.materials[PLAYER]=3;
        key(g,Key::E);
        click(g,ui::board::tile(town.cell));
        click(g,ui::board::build(Outpost));
        check(!t.canUndo() && town.building==Outpost && t.materials[PLAYER]==0,"spending commits capture");
        check(t.recruit(INFANTRY) && distance(t.pieces.back().cell,town.cell)==1 &&
              t.relay(t.pieces.back().cell)<0,"forward deployment");
        g.startMatch();
        town.owner=PLAYER;
        town.building=Farm;
        check(t.invest(2,Caravan) && t.funds[PLAYER]==0 && t.materials[PLAYER]==0,"dispatch costs");
        // Keep the other army stationary during these settlement checks.
        auto pass=[&] {
            check(t.endTurn(g.gameTimeSeconds),"next side");
            for (auto& u:t.pieces) if (u.team==AI) u.spent=true;
            for (int i=0;i<20 && t.side==AI && !g.gameOver;++i) g.advanceBattle(.05f);
        };
        pass();
        check(town.caravan==1 && !t.score[PLAYER],"delivery takes two settlements");
        t.pieces[6].cell=town.cell+1;
        pass();
        check(t.blocked(town) && town.caravan==1 && !t.score[PLAYER],"blockade pauses trade");
        t.pieces[a].cell=town.cell;
        t.score[PLAYER]=t.goal-2;
        pass();
        check(!town.caravan && t.tradePoints[PLAYER]==2 && t.winner==PLAYER && t.byPoints,"trade can win the game");
    }

    void rounds()
    {
        for (int easy : {0,1}) for (int choice : {0,1,2}) for (int seed=1;seed<=6;++seed) {
            Game g;
            g.matchSeedOverride=seed;
            g.reserveType[PLAYER]=choice;
            g.easyAI=easy;
            g.quickMatch=seed%2;
            g.startMatch();
            auto& t=g.battle;
            for (int step=0;step<6000 && !g.gameOver;++step) {
                if (t.interactive()) {
                    t.recruit(INFANTRY);
                    if (!t.assist(g.gameTimeSeconds)) t.endTurn(g.gameTimeSeconds);
                }
                g.advanceBattle(.065f);
                check(t.pieces.size()<=2*(ArmyLimit+1),"dead soldiers must not accumulate");
                for (int i=0;i<static_cast<int>(t.pieces.size());++i) {
                    const auto& u=t.pieces[i];
                    if (u.hp>0) check(t.occupant(u.cell)==i && passable(t.terrain[u.cell]),"no overlap or water entry");
                }
            }
            check(g.gameOver && t.winner>=0 && (!t.byPoints || (t.score[t.winner]>=t.goal &&
                t.score[t.winner]>t.score[1-t.winner])),"scripted matches must reach a valid result");
        }
    }
}

int main() try
{
    maps();
    terrainRules();
    economy();
    inputRules();
    combat();
    rounds();
    return 0;
} catch (const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
