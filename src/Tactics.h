#pragma once

#include "Effects.h"
#include "GameTypes.h"
#include <array>
#include <cstdlib>
#include <cstdint>
#include <vector>

namespace tactics
{
    constexpr int Columns = 17, Rows = 11, Count = Columns * Rows;
    constexpr int at(int x, int y) { return x + Columns*y; }
    constexpr int col(int cell) { return cell % Columns; }
    constexpr int row(int cell) { return cell / Columns; }
    constexpr int home(int team) { return at(team==PLAYER?0:Columns-1,Rows/2); }
    constexpr int opposite(int cell) { return Count-1-cell; }
    inline int distance(int a,int b) { return std::abs(col(a)-col(b))+std::abs(row(a)-row(b)); }
    constexpr std::array<int,5> Roster{UName::INFANTRY,UName::SHOOTER,UName::CAVALRY,UName::GUARDIAN,UName::SIEGE};
    constexpr int ArmyLimit = 7, StandardGoal = 15, QuickGoal = 6;
    enum Terrain { Plain, Water, Woods, Road, Peak, Hill, Bridge };
    inline bool paved(Terrain t) { return t==Road || t==Bridge; }
    inline bool passable(Terrain t) { return t!=Water && t!=Peak; }
    enum Region { River, Ridge, Lakes };
    inline constexpr const char* regionNames[]={"曲河渡口","雪岭关隘","千湖林海"};
    enum Project { Farm, Workshop, Outpost, Caravan, Vacant };
    struct Cost { int food, materials; };
    inline constexpr Cost prices[]={{0,2},{2,0},{0,3},{3,2}};
    inline constexpr const char* projects[]={"农庄","工坊","前哨","商队","未开发"};
    constexpr int TownCount=6;
    struct Town
    {
        int cell=-1, owner=-1;
        bool fertile=false, frontier=false;
        Project building=Vacant;
        int caravan=0;
        int yield(Project p) const { return 1 + (p==Farm ? fertile : !fertile); }
    };
    using Costs = std::array<int,Count>;
    struct Stats { int health, attack, move, range, cost; const char* trait; };
    const Stats& stats(int kind);
    struct Piece
    {
        int kind, team, cell, hp;
        bool moved = false, spent = false, guard = false;
        int steps = 0;
        bool ready() const { return hp > 0 && !spent && kind != UName::BASE; }
    };
    // The fastest rider can cover ten road cells. Inline storage avoids
    // allocating a vector for every reachable square on every preview.
    constexpr int MaxMove=5;
    static_assert(Count<=256);
    struct Route
    {
        std::array<std::uint8_t,2*MaxMove> cells{};
        std::uint8_t length=0;
        void push_back(int cell) { cells.at(length++)=static_cast<std::uint8_t>(cell); }
        bool empty() const { return length==0; }
        int size() const { return length; }
        int back() const { return cells[length-1]; }
        int operator[](int i) const { return cells[i]; }
        auto begin() { return cells.begin(); }
        auto end() { return begin()+length; }
        auto begin() const { return cells.begin(); }
        auto end() const { return begin()+length; }
    };
    // Indices remain stable throughout an action. The route excludes its origin.
    struct Plan
    {
        int actor = -1, target = -1;
        Route route;
        int damage = 0;
        bool valid() const { return actor >= 0; }
    };
    using Options=std::array<Plan,Count>;
    struct Action
    {
        Plan plan;
        int origin = -1;
        float start = 0, arrive = 0, finish = 0;
        bool arrived = false, hit = false;
    };

    class Battle
    {
    public:
        Region region=River;
        std::array<Terrain,Count> terrain{};
        std::array<int,3> relays{};
        std::array<Town,TownCount> towns{};
        std::array<int,2> materials{}, tradePoints{};
        bool developed=false, opening=true, deploying=false, managing=false;
        int focusTown=0;
        std::array<int,3> owner{-1,-1,-1};
        std::array<int,2> score{}, funds{}, recruits{}, kills{};
        std::vector<Piece> pieces;
        int round = 1, side = PLAYER, selected = -1, winner = -1;
        int goal = StandardGoal, captures = 0;
        bool easy = true, recruited = false, byPoints = false;
        Action action;
        std::string message;
        void start(unsigned seed, int choice, bool relaxed, bool quick);
        int occupant(int cell) const;
        int held(int team) const;
        bool contested(int relayIndex) const;
        int income(int team) const;
        int townAt(int cell) const;
        bool blocked(const Town& town) const;
        Cost production(int team) const;
        const char* restriction(int index, Project project) const;
        bool invest(int index, Project project);
        void chooseTown();
        bool deploymentCell(int cell) const;
        bool deploy(int cell);
        int reach(int kind, int cell) const;
        int living(int team) const;
        int readyCount() const;
        int relay(int cell) const;
        bool busy() const { return action.plan.valid(); }
        bool interactive() const { return side == PLAYER && winner < 0 && !busy(); }
        bool canUndo() const { return interactive() && undoActor >= 0; }
        bool canRecruit(int kind) const;
        bool recruit(int kind);
        bool select(int id);
        void next();
        bool undo();
        Options options(int id) const;
        Plan suggestion(const Options& legal) const;
        Plan suggestion(int id) const { return suggestion(options(id)); }
        bool order(int cell, float now);
        bool assist(float now);
        bool endTurn(float now);
        void update(float now, Effects& fx);
    private:
        int undoActor = -1, undoOrigin = -1, undoOwner = -1;
        Town undoTown;
        std::array<Costs,3> toRelay;
        std::array<Costs,TownCount> toTown;
        std::array<Costs,2> toBase;
        void generate(unsigned seed);
        void paths(int start, Costs& costs, Costs* previous=nullptr, int budget=10000) const;
        bool clearShot(int from, int to) const;
        bool threatened(int cell,int team) const;
        void planEconomy();
        void settleEconomy();
        float thinkAt = 0;
        int spawnCell() const;
        int damage(int id, int target, int steps) const;
        int priority(int id, int dest, int target, int steps) const;
        void begin(const Plan& plan, float now);
        void arrive(float now, Effects& fx);
        void finishSide(float now);
    };
}
