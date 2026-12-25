#include "Frontend.h"
#include "TacticalLayout.h"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#ifdef __APPLE__
#include <mach/mach.h>
#endif

namespace
{
    using Clock=std::chrono::steady_clock;
    using namespace tactics;
    struct Samples
    {
        std::vector<double> values;
        template<class F> void measure(F run) {
            const auto start=Clock::now();
            run();
            values.push_back(std::chrono::duration<double,std::micro>(Clock::now()-start).count());
        }
        void print(const char* label) {
            std::sort(values.begin(),values.end());
            const auto n=values.size();
            std::cout<<label<<" n="<<n<<" median="<<values[n/2]<<" us p95="<<values[n*95/100]<<" us\n";
        }
    };

    void memory(const char* phase)
    {
#ifdef __APPLE__
        mach_task_basic_info_data_t info{};
        mach_msg_type_number_t count=MACH_TASK_BASIC_INFO_COUNT;
        if (task_info(mach_task_self(),MACH_TASK_BASIC_INFO,reinterpret_cast<task_info_t>(&info),&count)==KERN_SUCCESS)
            std::cout<<phase<<" resident="<<info.resident_size/1048576.<<" MiB\n";
#else
        (void)phase;
#endif
    }

    // Issue the same player decisions in graphical and headless runs.
    void step(Game& game)
    {
        auto& b=game.battle;
        if (b.interactive()) {
            if (!b.developed) {
                for (Project p : {Caravan,Farm,Workshop}) {
                    for (int i=0;i<TownCount;++i) {
                        const auto& t=b.towns[i];
                        if (t.owner==PLAYER && (p==Caravan || t.building==Vacant) &&
                            !b.restriction(i,p)) { b.invest(i,p); break; }
                    }
                    if (b.developed) break;
                }
            }
            b.recruit(UName::INFANTRY);
            if (!b.assist(game.gameTimeSeconds)) b.endTurn(game.gameTimeSeconds);
        }
        game.advanceBattle(.04f);
    }
}

int main()
{
    std::cout<<std::fixed<<std::setprecision(2);
    Game game;
    game.pathfinding.setExecutionMode(PathfindingService::ExecutionMode::Synchronous);
    ui::Frontend view(game);
    Samples map,idle,draw,upload,hint,ai,astar;
    int sum=0;
    const auto render=[&] {
        view.draw(game.gameTimeSeconds);
        sum+=view.pixels()[1];
    };
    render();
    memory("menu");
    for (unsigned seed=303;seed<=305;++seed) {
        game.matchSeedOverride=seed;
        game.startMatch();
        render();
        for (int i=0;i<100;++i) {
            game.cursor=sf::Vector2i(ui::board::point(i%Count));
            idle.measure(render);
        }
        for (int i=0;i<2000;++i)
            hint.measure([&] { sum+=game.battle.suggestion(2).route.size(); });
        for (int i=0;i<120 && !game.gameOver;++i) {
            for (int j=0;j<6 && !game.gameOver;++j) step(game);
            draw.measure([&] { view.draw(game.gameTimeSeconds); });
            upload.measure([&] { sum+=view.pixels()[1]; });
        }
    }
    memory("warm");
    for (int i=0;i<24;++i) {
        game.matchSeedOverride=301+i;
        map.measure([&] {game.startMatch(); render();});
    }
    memory("maps");
    int wins=0,turns=0,trade=0;
    for (int i=0;i<300;++i) {
        game.matchSeedOverride=1+i;
        game.reserveType[PLAYER]=i/3%3;
        game.easyAI=i%2;
        ai.measure([&] {
            game.startMatch();
            for (int n=0;n<5000 && !game.gameOver;++n) step(game);
        });
        if (!game.gameOver) throw std::runtime_error("stalled match");
        wins+=game.gameWin;
        turns+=game.battle.round;
        trade+=game.battle.tradePoints[PLAYER];
    }
    memory("matches");
    game.turnBased=false;
    game.matchSeedOverride=303;
    game.startMatch();
    for (int i=0;i<3000;++i) {
        PathRequest r;
        r.start={2,i%25+1};
        r.goal={43,27-i%25};
        auto grid=std::make_shared<Astar::Maze>(game.maze);
        (*grid)[r.start.y][r.start.x]=(*grid)[r.goal.y][r.goal.x]=0;
        r.maze=std::move(grid);
        astar.measure([&] {
            game.pathfinding.submit(std::move(r));
            sum+=game.pathfinding.collectResults().front().path.size();
        });
    }
    map.print("start + first frame");
    idle.print("board + cursor + pixels");
    draw.print("battle draw");
    upload.print("pixel conversion");
    hint.print("rider suggestion");
    ai.print("full match without rendering");
    astar.print("real-time path job");
    std::cout<<"wins="<<wins<<" rounds="<<turns<<" trade="<<trade<<" checksum="<<sum<<"\n";
}
