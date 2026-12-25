#include "Tactics.h"
#include "TacticalLayout.h"
#include <algorithm>
#include <cmath>

namespace tactics
{
    namespace
    {
        using namespace UName;
        bool counters(int a, int b)
        {
            return (a==INFANTRY && b==CAVALRY) || (a==SHOOTER && b==INFANTRY)
                || (a==CAVALRY && (b==SHOOTER || b==SIEGE));
        }
        constexpr float stepSeconds = .115f;
    }

    const Stats& stats(int kind)
    {
        static constexpr Stats data[] = {
            {72,30,2,3,3,"远程齐射，克制步兵"},
            {110,36,3,1,2,"用长矛拦截骑兵"},
            {92,34,MaxMove,1,4,"移动 3 格冲锋，克制远程"},
            {82,38,2,4,5,"射程 2 至 4 格，攻城伤害翻倍"},
            {148,40,2,1,4,"重甲抵消 20% 伤害"},
            {205,0,0,0,0,"摧毁敌方总部立即获胜"}
        };
        return data[kind];
    }

    void Battle::start(unsigned seed, int choice, bool relaxed, bool quick)
    {
        *this = Battle{};
        easy = relaxed;
        goal = quick ? QuickGoal : StandardGoal;
        funds = {easy ? 4 : 3, easy ? 1 : 3};
        materials={2,2};
        generate(seed);
        pieces.reserve(2*(ArmyLimit+1));
        for (int team : {PLAYER,AI}) {
            const auto add = [this,team](int kind, int x, int y) {
                pieces.push_back({kind,team,team==PLAYER?at(x,y):opposite(at(x,y)),stats(kind).health});
            };
            add(BASE,0,5);
            add(INFANTRY,3,5);
            add(CAVALRY,2,2);
            add(SHOOTER,1,5);
            add(reserveSquads[team==PLAYER ? choice : seed%reserveTypes].unit,3,8);
        }
        next();
    }

    int Battle::occupant(int cell) const
    {
        for (int i=0; i<static_cast<int>(pieces.size()); ++i)
            if (pieces[i].hp>0 && pieces[i].cell==cell) return i;
        return -1;
    }

    int Battle::relay(int cell) const
    {
        for (int i=0; i<3; ++i) if (cell==relays[i]) return i;
        return -1;
    }

    int Battle::held(int team) const { return static_cast<int>(std::count(owner.begin(),owner.end(),team)); }
    bool Battle::contested(int r) const
    {
        return threatened(relays[r],owner[r]);
    }

    int Battle::income(int team) const
    {
        int points=0;
        for (int r=0; r<3; ++r) if (owner[r]==team && !contested(r)) ++points;
        return points;
    }

    int Battle::living(int team) const
    {
        return static_cast<int>(std::count_if(pieces.begin(),pieces.end(),[team](const Piece& u) {
            return u.team==team && u.hp>0 && u.kind!=BASE;
        }));
    }
    int Battle::readyCount() const
    {
        return static_cast<int>(std::count_if(pieces.begin(),pieces.end(),[this](const Piece& u) {
            return u.team==side && u.ready();
        }));
    }

    bool Battle::deploymentCell(int cell) const
    {
        return cell>=0 && cell<Count && col(cell)<4 && cell!=home(PLAYER)
            && passable(terrain[cell]) && occupant(cell)<0;
    }

    bool Battle::deploy(int cell)
    {
        if (!opening || !deploying || !interactive() || selected<0) return false;
        if (select(occupant(cell))) return true;
        if (!deploymentCell(cell)) return false;
        pieces[selected].cell=cell;
        return true;
    }

    bool Battle::canRecruit(int kind) const
    {
        return kind>=0 && kind<BASE && !busy() && winner<0 && !recruited &&
               funds[side]>=stats(kind).cost && living(side)<ArmyLimit && spawnCell()>=0;
    }

    bool Battle::recruit(int kind)
    {
        if (!canRecruit(kind)) return false;
        const int spawn=spawnCell();
        pieces.push_back({kind,side,spawn,stats(kind).health,false,true});
        opening=deploying=false;
        funds[side]-=stats(kind).cost;
        ++recruits[side];
        recruited=true;
        undoActor=-1;
        message=std::string(unitTitle(kind))+"已抵达，下回合可行动。";
        return true;
    }

    bool Battle::select(int id)
    {
        if (!interactive() || id<0 || id>=static_cast<int>(pieces.size()) ||
            pieces[id].team!=PLAYER || !pieces[id].ready()) return false;
        selected=id;
        message.clear();
        return true;
    }

    void Battle::next()
    {
        if (!interactive()) return;
        const int n=static_cast<int>(pieces.size());
        for (int j=1; j<=n; ++j)
            if (select((selected+j)%n)) return;
        selected=-1;
    }

    bool Battle::undo()
    {
        if (!canUndo()) return false;
        auto& u=pieces[undoActor];
        const int r=relay(u.cell);
        if (r>=0) {
            if (undoOwner!=PLAYER) --captures;
            owner[r]=undoOwner;
        }
        const int town=townAt(u.cell);
        if (town>=0) towns[town]=undoTown;
        u.cell=undoOrigin;
        u.moved=u.spent=false;
        u.steps=0;
        selected=undoActor;
        undoActor=-1;
        message="已撤回移动。";
        return true;
    }

    int Battle::damage(int id, int target, int steps) const
    {
        const auto& a=pieces[id];
        const auto& b=pieces[target];
        int power=stats(a.kind).attack;
        if (counters(a.kind,b.kind)) power=power*3/2;
        if (a.kind==CAVALRY && steps>=3) power+=14;
        if (a.kind==SIEGE && b.kind==BASE) power*=2;
        if (b.kind==GUARDIAN) power=power*4/5;
        if (terrain[b.cell]==Woods || b.guard) power=power*3/4;
        return power;
    }

    int Battle::priority(int id, int dest, int target, int steps) const
    {
        const auto& a=pieces[id];
        const int r=relay(dest);
        int value=terrain[dest]==Woods ? 8 : reach(a.kind,dest)>stats(a.kind).range ? 13 : 0;
        if (r>=0) {
            value+=(owner[r]!=side || contested(r)) ? 96 : 12;
            // A contested relay can swing two points. Standard AI will
            // recapture an exposed station instead of chasing a minor hit.
            if ((side==PLAYER || !easy) && owner[r]==1-side) value+=74;
        }
        int dist=toBase[1-side][dest];
        for (int i=0;i<3;++i) if (owner[i]!=side || contested(i)) dist=std::min(dist,toRelay[i][dest]);
        for (int i=0;i<TownCount;++i) {
            const auto& town=towns[i];
            if (town.owner!=side) {
                if (town.cell==dest) value+=town.caravan?185:town.owner>=0?92:62;
                dist=std::min(dist,toTown[i][dest]+(town.caravan?0:5));
            } else if (town.cell==dest && blocked(town)) value+=town.caravan?138:44;
        }
        value-=dist*6+steps;
        if (target>=0) {
            const auto& b=pieces[target];
            const int amount=damage(id,target,a.steps+steps);
            value+=110+std::min(amount,b.hp);
            if (amount>=b.hp) value+=b.kind==BASE ? 2000 : 85;
            if (a.kind==SHOOTER || a.kind==SIEGE) value+=distance(dest,b.cell)*4;
            if (b.kind==BASE && a.kind==SIEGE) value+=65;
        }
        return value;
    }

    // Shortest orthogonal routes. A direct click on an enemy chooses a
    // legal firing square, preferring an in-place attack when possible.
    Options Battle::options(int id) const
    {
        Options result{};
        if (id<0 || id>=static_cast<int>(pieces.size())) return result;
        const auto& a=pieces[id];
        if (!a.ready() || a.team!=side || busy() || winner>=0) return result;
        const auto& s=stats(a.kind);
        Costs previous, best, costs;
        best.fill(-100000);
        paths(a.cell,costs,&previous,a.moved ? 0 : s.move*2);
        for (int dest=0;dest<Count;++dest) {
            if (costs[dest]>s.move*2) continue;
            Route route;
            for (int c=dest; c!=a.cell; c=previous[c]) route.push_back(c);
            std::reverse(route.begin(),route.end());
            const int steps=static_cast<int>(route.size());
            if (steps) result[dest]={id,-1,route};
            for (int t=0; t<static_cast<int>(pieces.size()); ++t) {
                const auto& b=pieces[t];
                if (b.hp<=0 || b.team==side) continue;
                const int range=distance(dest,b.cell);
                if (range>reach(a.kind,dest) || (a.kind==SIEGE && range<2) || !clearShot(dest,b.cell)) continue;
                const int value=priority(id,dest,t,steps)+(steps==0?500:0);
                if (value>best[b.cell]) {
                    best[b.cell]=value;
                    result[b.cell]={id,t,route,damage(id,t,a.steps+steps)};
                }
            }
        }
        return result;
    }

    Plan Battle::suggestion(const Options& legal) const
    {
        Plan best;
        int score=-100000;
        for (const auto& plan : legal) if (plan.valid()) {
            const int id=plan.actor;
            const int dest=plan.route.empty()?pieces[id].cell:plan.route.back();
            int v=priority(id,dest,plan.target,static_cast<int>(plan.route.size()));
            if (v>score) { best=plan; score=v; }
        }
        return best;
    }

    void Battle::begin(const Plan& plan, float now)
    {
        undoActor=-1;
        opening=deploying=managing=false;
        selected=plan.actor;
        auto& u=pieces[selected];
        action={plan,u.cell,now,now+stepSeconds*plan.route.size()};
        action.finish=action.arrive;
        message=std::string(side==PLAYER?"我方":"敌方")+unitTitle(u.kind)+
                (plan.target<0 ? "移动中" : "进攻"+std::string(unitTitle(pieces[plan.target].kind)));
    }

    bool Battle::order(int cell, float now)
    {
        if (!interactive() || cell<0 || cell>=Count) return false;
        if (select(occupant(cell))) return true;
        const Plan p=options(selected)[cell];
        if (!p.valid()) return false;
        begin(p,now);
        return true;
    }

    bool Battle::assist(float now)
    {
        if (!interactive()) return false;
        const Plan best=suggestion(selected);
        if (!best.valid()) return false;
        begin(best,now);
        return true;
    }

    void Battle::arrive(float now, Effects& fx)
    {
        action.arrived=true;
        const auto& p=action.plan;
        auto& a=pieces[p.actor];
        if (!p.route.empty()) {
            a.cell=p.route.back();
            a.moved=true;
            a.steps=static_cast<int>(p.route.size());
            const int r=relay(a.cell);
            if (p.target<0 && side==PLAYER) {
                undoActor=p.actor;
                undoOrigin=action.origin;
                undoOwner=r<0 ? -1 : owner[r];
            }
            const int i=townAt(a.cell);
            if (i>=0) {
                auto& town=towns[i];
                undoTown=town;
                if (town.owner!=side) {
                    town.owner=side;
                    town.caravan=0;
                }
                if (side==PLAYER) focusTown=i;
            }
            if (r>=0 && owner[r]!=side) {
                if (side==PLAYER) ++captures;
                owner[r]=side;
            }
        }
        if (p.target<0) return;
        const auto& b=pieces[p.target];
        fx.strikeAt(now,a.kind,p.actor+1,ui::board::point(a.cell),ui::board::point(b.cell),
                    side==PLAYER?sf::Color(255,185,94):sf::Color(130,218,255),p.damage,p.target+1,
                    false,a.kind==CAVALRY && a.steps>=3);
        action.finish=now+fx.attacks.back().duration;
    }

    void Battle::finishSide(float now)
    {
        for (auto& u : pieces) if (u.team==side && u.kind!=BASE && u.hp>0)
            u.guard=!u.spent && !u.moved;
        if (side==AI) {
            planEconomy();
            settleEconomy();
            if (std::max(score[PLAYER],score[AI])>=goal && score[PLAYER]!=score[AI]) {
                winner=score[PLAYER]>score[AI]?PLAYER:AI;
                byPoints=true;
                return;
            }
            ++round;
        }
        // No plan or combat effect survives the handoff. Compact only here,
        // preserving turn order while bounding storage in a long stalemate.
        pieces.erase(std::remove_if(pieces.begin(),pieces.end(),[](const Piece& u){ return u.hp<=0; }),pieces.end());
        side=1-side;
        for (auto& u : pieces) if (u.team==side) {
            u.moved=u.spent=u.guard=false;
            u.steps=0;
        }
        undoActor=selected=-1;
        opening=deploying=managing=false;
        recruited=developed=false;
        if (side==AI) {
            planEconomy();
            thinkAt=now+.42f;
            // Give the player one full round before the first enemy reinforcement.
            if (round>1 && (!easy || round%2==0)) {
                const int wants[]={INFANTRY,SHOOTER,GUARDIAN,CAVALRY,SIEGE};
                const int kind=wants[(round-1)%5];
                if (!recruit(kind) && funds[AI]>=4) recruit(INFANTRY);
            }
            message="敌军正在调动部队。";
        } else {
            const auto report=message;
            next();
            message=report;
        }
    }

    bool Battle::endTurn(float now)
    {
        if (!interactive()) return false;
        finishSide(now);
        return true;
    }

    void Battle::update(float now, Effects& fx)
    {
        if (winner>=0) return;
        if (busy()) {
            if (now<action.arrive) return;
            if (!action.arrived) arrive(now,fx);
            const auto& p=action.plan;
            if (p.target>=0 && !action.hit && now>=fx.attacks.back().hitTime()) {
                auto& b=pieces[p.target];
                action.hit=true;
                b.hp=std::max(0,b.hp-p.damage);
                if (!b.hp && b.kind!=BASE) ++kills[side];
            }
            if (now<action.finish) return;
            const int actor=p.actor, target=p.target, dealt=p.damage;
            auto& u=pieces[actor];
            action={};
            if (target>=0 && pieces[target].kind==BASE && pieces[target].hp==0) {
                winner=side;
                return;
            }
            u.spent=side==AI || target>=0;
            if (!u.spent) {
                const auto choices=options(actor);
                u.spent=std::none_of(choices.begin(),choices.end(),[](const Plan& op){return op.target>=0;});
            }
            if (side==PLAYER) {
                if (u.spent) next();
                message=target>=0 ? (pieces[target].hp==0 ? "已击退敌军。" : "命中，造成 "+std::to_string(dealt)+" 点伤害。")
                    : townAt(u.cell)>=0 ? "已控制村镇。按 E 经营，可建设或通商。" : !u.spent ? "还可以攻击，点击红框内的敌人。" :
                      relay(u.cell)>=0 ? "已控制中继站。每轮结算获得 1 分。" : "移动完成。";
            } else thinkAt=now+.12f;
            return;
        }
        if (side!=AI || now<thinkAt) return;
        for (int id=0; id<static_cast<int>(pieces.size()); ++id) {
            auto& a=pieces[id];
            if (a.team!=AI || !a.ready()) continue;
            const auto plan=suggestion(id);
            if (!plan.valid()) { a.spent=true; continue; }
            begin(plan,now);
            return;
        }
        finishSide(now);
    }
}
