#include "Tactics.h"
#include <algorithm>

namespace tactics
{
    int Battle::townAt(int cell) const
    {
        for (int i=0;i<TownCount;++i) if (towns[i].cell==cell) return i;
        return -1;
    }

    bool Battle::threatened(int cell,int team) const
    {
        if (team<0 || occupant(cell)>=0) return false;
        for (const auto& u : pieces)
            if (u.hp>0 && u.team!=team && distance(u.cell,cell)==1) return true;
        return false;
    }

    bool Battle::blocked(const Town& town) const
    {
        return threatened(town.cell,town.owner);
    }

    Cost Battle::production(int team) const
    {
        Cost result{2,1};
        for (const auto& t : towns) if (t.owner==team && !blocked(t)) {
            if (t.building==Farm) result.food+=t.yield(Farm);
            if (t.building==Workshop) result.materials+=t.yield(Workshop);
        }
        return result;
    }

    const char* Battle::restriction(int index, Project p) const
    {
        if (index<0 || index>=TownCount || p<Farm || p>=Vacant || busy() || winner>=0) return "当前无法经营";
        const auto& t=towns[index];
        if (t.owner!=side) return "先让士兵停在村镇，取得控制权";
        if (blocked(t)) return "村镇被围，进驻或清敌可恢复";
        if (developed) return "本轮已经营，下轮可再次经营";
        if (t.caravan) return "商队在途，请守住村镇";
        if (p==t.building) return "已有这座建筑";
        if (!t.frontier && (p==Caravan || p==Outpost)) return "仅限边镇，请先占领一处边镇";
        if (p==Caravan) {
            if (t.building==Vacant) return "先在这座边镇建造任一建筑";
            for (const auto& other : towns)
                if (other.owner==side && other.caravan) return "已有一支商队在途";
        }
        if (funds[side]<prices[p].food) return "粮食不足";
        if (materials[side]<prices[p].materials) return "工料不足";
        return nullptr;
    }

    bool Battle::invest(int index, Project p)
    {
        if (const auto* reason=restriction(index,p)) {
            message=reason;
            return false;
        }
        auto& t=towns[index];
        funds[side]-=prices[p].food;
        materials[side]-=prices[p].materials;
        if (p==Caravan) t.caravan=2;
        else t.building=p;
        developed=true;
        opening=deploying=false;
        undoActor=-1;
        message=p==Caravan ? "商队已出发。守住边镇两次结算，获得 2 分。" :
            std::string(projects[p])+"已建成。"+(p==Outpost?"增援优先抵达前哨。":"本轮开始产出。");
        return true;
    }

    void Battle::chooseTown()
    {
        // Prefer a newly captured, undeveloped site when opening the panel.
        if (towns[focusTown].owner==PLAYER && towns[focusTown].building==Vacant && !blocked(towns[focusTown])) return;
        int first=-1;
        for (int i=0;i<TownCount;++i) if (towns[i].owner==PLAYER && !blocked(towns[i])) {
            if (towns[i].building==Vacant) { focusTown=i; return; }
            if (first<0 || towns[i].frontier) first=i;
        }
        if (first>=0) focusTown=first;
    }

    void Battle::planEconomy()
    {
        if (developed) return;
        for (int i=0;i<TownCount;++i) if (towns[i].owner==AI && !blocked(towns[i])) {
            if (!easy && !restriction(i,Caravan)) { invest(i,Caravan); return; }
            if (towns[i].building!=Vacant) continue;
            if (towns[i].frontier && !restriction(i,Outpost)) { invest(i,Outpost); return; }
            if (invest(i,towns[i].fertile ? Farm : Workshop)) return;
            if (invest(i,Farm)) return;
        }
    }

    void Battle::settleEconomy()
    {
        for (int team : {PLAYER,AI}) {
            const auto gain=production(team);
            funds[team]+=gain.food;
            materials[team]+=gain.materials;
            score[team]+=income(team);
        }
        message="新回合。";
        for (auto& t : towns) {
            if (!t.caravan || blocked(t)) continue;
            if (--t.caravan==0) {
                tradePoints[t.owner]+=2;
                score[t.owner]+=2;
                message+=t.owner==PLAYER ? "我方商队抵达，得 2 分。" : "敌方商队抵达，得 2 分。";
            }
        }
        if (income(PLAYER)<held(PLAYER)) message+="中继受围，进驻可恢复得分。";
    }

    int Battle::spawnCell() const
    {
        // Reinforcements never take territory for free. Outposts prefer the
        // free adjacent square with the shortest route towards the enemy.
        int best=-1, cost=10001;
        for (const auto& t : towns) if (t.owner==side && t.building==Outpost && !blocked(t)) {
            for (int cell : {t.cell-1,t.cell+1,t.cell-Columns,t.cell+Columns}) {
                if (cell<0 || cell>=Count || distance(t.cell,cell)!=1 ||
                    occupant(cell)>=0 || townAt(cell)>=0 || relay(cell)>=0) continue;
                if (toBase[1-side][cell]<cost) {
                    cost=toBase[1-side][cell];
                    best=cell;
                }
            }
        }
        if (best>=0) return best;
        for (int r=1;r<=3;++r) for (int cell=0;cell<Count;++cell)
            if (distance(cell,home(side))==r && passable(terrain[cell]) &&
                occupant(cell)<0 && relay(cell)<0 && townAt(cell)<0) return cell;
        return -1;
    }
}
