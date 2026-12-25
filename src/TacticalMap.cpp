#include "Tactics.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <random>

namespace tactics
{
    namespace
    {
        // Half a movement point is the smallest unit. Only a continuous road
        // gives the bonus. Approaching a road from open ground costs one.
        int cost(Terrain from, Terrain to)
        {
            if (paved(from) && paved(to)) return 1;
            return to==Woods || to==Hill ? 4 : 2;
        }
    }

    void Battle::paths(int start, Costs& costs, Costs* previous, int budget) const
    {
        // Orders search forward through unoccupied cells. Strategic distances
        // are computed once, backwards from objectives, ignoring temporary units.
        using Visit = std::pair<int,int>;
        std::priority_queue<Visit,std::vector<Visit>,std::greater<Visit>> queue;
        costs.fill(10001);
        costs[start]=0;
        queue.push({0,start});
        while (!queue.empty()) {
            const auto [used,cell]=queue.top();
            queue.pop();
            if (used!=costs[cell] || used>=budget) continue;
            for (int n : {cell-1,cell+1,cell-Columns,cell+Columns}) {
                if (n<0 || n>=Count || distance(cell,n)!=1 || !passable(terrain[n])) continue;
                const int total=used+(previous ? cost(terrain[cell],terrain[n]) : cost(terrain[n],terrain[cell]));
                if (total>budget || total>=costs[n] || (previous && occupant(n)>=0)) continue;
                costs[n]=total;
                if (previous) (*previous)[n]=cell;
                queue.push({total,n});
            }
        }
    }

    int Battle::reach(int kind,int cell) const
    {
        const int r=stats(kind).range;
        return r + (r>1 && terrain[cell]==Hill);
    }

    bool Battle::clearShot(int from,int to) const
    {
        // Sample the line between cell centres. Use absolute coordinates so
        // that reversing a shot never changes its visibility.
        int dx=col(to)-col(from), dy=row(to)-row(from);
        int count=std::max(std::abs(dx),std::abs(dy));
        for (int i=1; i<count; ++i) {
            const int x=std::lround(col(from)+dx*double(i)/count);
            const int y=std::lround(row(from)+dy*double(i)/count);
            if (terrain[at(x,y)]==Peak) return false;
        }
        return true;
    }

    void Battle::generate(unsigned seed)
    {
        region=static_cast<Region>(seed%3);
        std::mt19937 rng(seed);
        const auto roll=[&](unsigned n) { return static_cast<int>(rng()%n); };
        const auto pair=[&](int x,int y,Terrain t) {
            terrain[at(x,y)]=terrain[opposite(at(x,y))]=t;
        };
        const int mid=Columns/2, cy=Rows/2;
        const int north=1+roll(3), south=Rows-1-north;
        const int offset=(roll(2)?1:-1)*(1+roll(2));
        relays={at(mid+offset,north),at(mid,cy),at(mid-offset,south)};

        // Rotate the two halves so an exposed crossing for one player is
        // balanced by the same opportunity on the other wing.
        for (int i=0;i<Count/2;++i) {
            const int k=roll(100);
            pair(col(i),row(i),k<17?Woods:k<25?Hill:Plain);
        }
        for (int i=0;i<6;++i) {
            int x=1+roll(6), y=roll(Rows);
            Terrain ground=i<2 ? (region==Lakes?Peak:Water) : i==2?Peak:Woods;
            for (int j=0; j<2+int(region==Lakes); ++j) {
                pair(x,y,ground);
                x=std::clamp(x+roll(3)-1,1,7);
                y=std::clamp(y+roll(3)-1,0,Rows-1);
            }
        }

        if (region==Lakes) {
            // Paired, irregular lakes create peninsulas and inland shortcuts.
            for (int i=0; i<2; ++i) {
                const int x=i?3+roll(2):6+roll(3), y=i?7+roll(2):1+roll(3);
                for (int dy=-1;dy<=1;++dy) for (int dx=-2;dx<=2;++dx)
                    if (std::abs(dx)+std::abs(dy)<=1 || roll(3)) pair(x+dx,y+dy,Water);
            }
        } else {
            // River and ridge form continuous barriers except for three
            // guaranteed crossings. The bends change the available firing lines.
            int x=mid;
            for (int y=cy-1; y>=0; --y) {
                const int bend=y==north ? mid : std::clamp(x+roll(3)-1,mid-1,mid+1);
                for (int j=std::min(bend,x);j<=std::max(bend,x);++j)
                    pair(j,y,region==River ? Water : Peak);
                if (region==Ridge && y!=north) {
                    int d=roll(2)?1:-1;
                    pair(bend+d,y,Peak);
                    pair(bend+2*d,y,Hill);
                }
                x=bend;
            }
        }

        // The post road bends around the middle, with two shorter feeder
        // roads on each wing. Leave gaps for woodland and high-ground play.
        const int direction=roll(2)?1:-1;
        const int bend=cy+direction*roll(2);
        const int turn=4+roll(2);
        for (int x=0;x<=turn;++x) pair(x,cy,Road);
        for (int x=turn;x<=mid-1;++x) pair(x,bend,Road);
        pair(mid-1,cy,Road);
        pair(mid,cy,region==River?Bridge:Road);
        for (int y : {north,south}) {
            const int start=1+roll(3);
            const int end=4+roll(3);
            for (int x=start;x<=end;++x) pair(x,y,Road);
            for (int x=end+1;x<mid;++x) if (!passable(terrain[at(x,y)])) pair(x,y,Plain);
            const int join=start+roll(2);
            for (int r=std::min(y,cy)+1;r<std::max(y,cy);++r)
                if (roll(2) || !passable(terrain[at(join,r)])) pair(join,r,Road);
        }
        pair(mid,north,region==River?Bridge:Road);
        for (int c : relays) if (!paved(terrain[c])) terrain[c]=Plain;
        for (int c : {at(2,2),at(3,8)}) pair(col(c),row(c),Road);

        const bool wheat=roll(2);
        const auto townPair=[&](int i,int c,bool fertile) {
            towns[i]={c,i==0?PLAYER:-1,fertile,i!=0};
            towns[i+1]={opposite(c),i==0?AI:-1,fertile,i!=0};
            if (!paved(terrain[c])) pair(col(c),row(c),Plain);
        };
        const int homeX=1+roll(2),homeY=roll(2)?3:7;
        townPair(0,at(homeX,homeY),roll(2)!=0);
        for (int i : {2,4}) {
            const int y=i==2?north:south;
            int x=5+roll(2);
            int r=std::clamp(y+roll(3)-1,1,Rows-2);
            if (relay(at(x,r))>=0) --x;
            // A village can always reach the nearest pass.
            if (!passable(terrain[at(x,y)])) pair(x,y,Plain);
            townPair(i,at(x,r),i==2?wheat:!wheat);
        }
        // Clear any isolated pockets from the playable grid. Fixed roads
        // connect all objectives. Ensure the two starting wings connect too.
        for (int c : {at(2,2),at(3,8),towns[0].cell}) {
            const int target=row(c)<cy?north:south;
            for (int r=std::min(target,row(c));r<=std::max(target,row(c));++r)
                if (!passable(terrain[at(col(c),r)])) pair(col(c),r,Plain);
            for (int x=col(c);x<4;++x)
                if (!passable(terrain[at(x,target)])) pair(x,target,Plain);
        }
        paths(home(PLAYER),toBase[PLAYER]);
        for (int i=0;i<Count;++i) if (passable(terrain[i]) && toBase[PLAYER][i]>10000) terrain[i]=Peak;
        paths(home(AI),toBase[AI]);
        for (int i=0;i<3;++i) paths(relays[i],toRelay[i]);
        for (int i=0;i<TownCount;++i) paths(towns[i].cell,toTown[i]);
    }
}
