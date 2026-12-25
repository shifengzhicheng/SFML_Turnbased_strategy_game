#include "Frontend.h"
#include "GameStateAccess.h"
#include "LaneGeometry.h"
#include <algorithm>
#include <cmath>

namespace ui
{
    namespace
    {
        constexpr float pi = static_cast<float>(config::Pi);

        void meter(Canvas& c, Vec p, float width, float ratio, Color color)
        {
            c.fill(box(p.x-width/2-1,p.y-1,width+2,6),ink,2);
            c.fill(box(p.x-width/2,p.y,width*std::clamp(ratio,0.f,1.f),4),color,1);
        }

        void drawLabels(Canvas& c, const Game& game)
        {
            std::vector<Vec> placed;
            for (const auto& fx : game.effects.labels) {
                const float t = game.gameTimeSeconds-fx.startTime;
                if (t < 0) continue;
                const float rise = 34*t;
                float y = fx.position.y-rise;
                // Reserve the full path of each label above the relay badges.
                while (y>=9) {
                    for (const auto& relay : game.laneRelays) {
                        const Vec p = center(relay.point);
                        if (std::abs(p.x-fx.position.x)<85 && y+rise>p.y-90 && y+rise<p.y-10)
                            y = p.y-90-rise;
                    }
                    const auto overlaps = [&](Vec p) { return std::abs(p.x - fx.position.x) < 67 && std::abs(p.y - y) < 18; };
                    if (std::none_of(placed.begin(),placed.end(),overlaps)) break;
                    y -= 19;
                }
                if (y < 9) continue;
                placed.push_back({fx.position.x,y});
                const float alpha = std::clamp((1-t)*2,0.f,1.f);
                const float size = fx.size*(1+.2f*std::max(0.f,1-t/.14f));
                for (Vec d : {Vec{-1,0}, Vec{1,0}, Vec{0,1}, Vec{0,-1}})
                    c.text(fx.text,fx.position.x+d.x,y+d.y,size,fade(ink,225*alpha),Bold,Center);
                c.text(fx.text,fx.position.x,y,size,fade(fx.color,255*alpha),Bold,Center);
            }
        }
    }

    void Frontend::world()
    {
        if (cachedTerrain != g.terrainVersion) buildTerrain();
        auto& c = canvas;
        const float t = g.gameTimeSeconds;
        const Vec shake = g.effects.shake(t);
        c.fill(box(0,0,config::WindowWidth,config::WindowHeight),ink);
        cairo_save(c.cr());
        cairo_rectangle(c.cr(),0,config::MapTop,config::MapWidth,config::MapHeight);
        cairo_clip(c.cr());
        cairo_translate(c.cr(),std::round(shake.x),config::MapTop+std::round(shake.y));
        c.blit(terrain.image.get(),box(0,0,config::MapWidth,config::MapHeight));
        const auto route = lane_geometry::laneRoute(config::MapTilesX,config::MapTilesY,g.playerSelectedLane);
        const bool holding = g.guardRelay[PLAYER][g.playerSelectedLane] && !g.finalAssaultActive();
        for (std::size_t i=1;i<route.size();++i) {
            const auto a = center(route[i-1]), b = center(route[i]);
            const auto dir = (b-a).normalized();
            const Vec normal{-dir.y,dir.x};
            if (holding && i>3) break;
            c.stroke(a,b,fade(paper,84),6);
            for (float d=std::fmod(16*t,34.f);d<(b-a).length();d+=34.f) {
                Vec tip = a+dir*d;
                c.poly({tip-dir*7.f-normal*5.f,tip,tip-dir*7.f+normal*5.f,tip-dir*4.f},fade({121,75,39},160));
            }
        }

        const float pulse = .5f + .5f*std::sin(t*3.2f);
        for (int i=0;i<lane::Count;++i) {
            const auto& relay = g.laneRelays[i];
            const auto p = center(relay.point);
            const int owner = relay.state.owner;
            const Color flag = faction(owner);
            const bool selected = g.playerSelectedLane == i;
            const auto radius = config::TileSize * strategy::CaptureRadiusTiles;
            if (selected) {
                const double dash[]{5,7};
                cairo_set_dash(c.cr(),dash,2,t*10.f);
                c.circle(p,radius,fade(gold,33),fade(ink,115),1.6f);
                cairo_set_dash(c.cr(),nullptr,0,0);
            }
            c.circle(p,35,fade(ink,57),fade(ink,110),2);
            c.circle(p,31,fade(flag,65),fade(paper,185),1.4f);
            if (selected) c.circle(p,39+3*pulse,transparent,fade(paper,190-90*pulse),2);
            const float progress = relay.state.progress / strategy::CaptureThreshold;
            if (std::abs(progress)>.001f)
                c.arc(p,33,-pi/2,-pi/2+2*pi*std::abs(progress),progress>0?red:blue,4);
            sprite(owner == PLAYER ? "relay_player" : owner == AI ? "relay_enemy" : "relay_neutral",
                   p.x,p.y-16,77);
        }

        for (const auto* base : {g.Base_red.get(),g.Base_blue.get()}) {
            const int team = base->myteam;
            const auto color = faction(team);
            const Vec p{(base->x+1.f)*config::TileSize,(base->y+1.f)*config::TileSize};
            const int besiegers = g.unitsInCommandZone(team == PLAYER ? AI : PLAYER);
            const bool inspect = (Vec(g.cursor)-Vec(0,config::MapTop)-p).lengthSquared() <= 45*45;
            if (besiegers || inspect) {
                c.circle(p,config::CommandZonePressureRadius*config::TileSize,fade(color,17),fade(color,130),1.4f);
                c.fill(box(p.x-55,p.y+48,110,23),ink,4);
                c.text(besiegers ? "遭围攻  " + std::to_string(besiegers) + " 人" : "总部防区",
                       p.x,p.y+60,13,besiegers ? gold : paper,Bold,Center);
            }
            c.circle(p,40,fade(ink,65),fade(paper,170),1.6f);
            c.circle(p,36,fade(color,70),color,2);
            if (g.baseShieldSecondsForTeam(team)>0) c.circle(p,45+pulse*4,fade(gold,30),gold,2);
            soldier(UName::BASE,team,p.x,p.y-5,78);
            meter(c,{p.x,p.y+40},68,static_cast<float>(base->Health)/config::BaseHealth,color);
        }

        for (const auto& b : g.buildings) {
            const Vec p = center(b.point);
            const bool isTower = b.type == building::DefenseTower;
            const std::string stem = isTower ? "tower" : "barracks";
            const Vec mouse = Vec(g.cursor) - Vec(0,config::MapTop);
            if (isTower && (p-mouse).lengthSquared() < 23*23)
                c.circle(p,g.defenseTowerRange(b.team)*config::TileSize,fade(faction(b.team),19),faction(b.team));
            c.circle(p,16,fade(ink,57));
            sprite(stem+(b.team==PLAYER?"_player":"_enemy"),p.x,p.y-9,56,b.complete?1:.5f);
            if (!b.complete) meter(c,{p.x,p.y+12},32,b.buildProgress/b.buildSeconds,gold);
            else if (b.production.activeUnit >= 0)
                meter(c,{p.x,p.y+12},32,b.production.progress/(game_internal::unitTrainSeconds(b.production.activeUnit)*g.teamTrainTimeMultiplier(b.team)),mint);
            if (b.health < b.maxHealth) meter(c,{p.x,p.y-36},32,static_cast<float>(b.health)/b.maxHealth,faction(b.team));
        }
        for (const auto& worker : g.workers) {
            if (worker.state == worker::Idle) continue;
            const auto p = center(worker.point);
            c.circle(p,7,ink);
            c.circle(p,5,faction(worker.team));
            c.fill(box(p.x-6,p.y-7,12,5),gold,2);
            if (worker.state == worker::Building)
                c.stroke({p.x+4,p.y},{p.x+10,p.y-7+4*std::sin(10*t)},ink,2.4f);
        }

        combat();
        drawLabels(c,g);
        // Keep ownership and progress readable when armies cross a transmitter.
        for (int i = 0; i < lane::Count; ++i) {
            const auto& relay = g.laneRelays[i];
            const Vec p = center(relay.point);
            const int owner = relay.state.owner;
            const auto flag = faction(owner);
            const bool selected = g.playerSelectedLane == i;
            const float progress = relay.state.progress / strategy::CaptureThreshold;
            c.fill(box(p.x-48,p.y-80,96,26),fade(ink,235),5);
            if (selected) c.border(box(p.x-48,p.y-80,96,26),gold,1.6f,5);
            c.text(keys[i],p.x-33,p.y-67,13,selected?gold:muted,Latin,Center);
            c.text(lanesCN[i],p.x-19,p.y-67,13,paper,Bold);
            const bool partial = std::abs(progress)>.01f && std::abs(progress)<.999f;
            const std::string control = partial ? std::to_string(static_cast<int>(std::abs(progress)*100)) + "%" :
                                         owner == PLAYER ? "我方" : owner == AI ? "敌方" : "中立";
            c.text(control,p.x+27,p.y-67,12,partial ? (progress>0?red:blue) : flag,Bold,Center,34);
        }
        cairo_restore(c.cr());
    }
}
