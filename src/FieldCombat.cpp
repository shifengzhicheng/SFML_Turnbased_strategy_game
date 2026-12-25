#include "SoldierAnimation.h"

namespace ui
{
    namespace
    {
        using Style = AttackEffectStyle;
        constexpr float pi = static_cast<float>(config::Pi);

        Vec rotate(Vec v, float angle)
        {
            const float x = std::cos(angle), y = std::sin(angle);
            return {x*v.x-y*v.y, y*v.x+x*v.y};
        }

        void sparkBurst(Canvas& c, Vec p, Vec dir, const AttackEffect& fx, float age)
        {
            const bool blast = fx.style == Style::Shell;
            const bool heavy = blast || fx.style == Style::Heavy || fx.charged;
            const float f = age / (heavy ? .33f : .225f);
            if (f < 0 || f >= 1) return;
            const float size = (heavy ? 1.36f : fx.style == Style::Arrow ? .79f : 1.f) *
                               (fx.secondary ? .64f : 1.f);
            const float flash = std::max(0.f,1-2.8f*f);
            if (flash>0) {
                c.circle(p,13*size*(1.15f-flash*.42f),fade(fx.color,120*flash));
                for (int i=0;i<4;++i) {
                    const Vec axis = rotate(dir,i*pi/2+.32f);
                    const Vec side{-axis.y,axis.x};
                    const float radius = size*(i%2 ? 14 : 10)*std::sqrt(flash);
                    c.poly({p-side*3.f, p+axis*radius, p+side*3.f, p-axis*3.f},fade(paper,255*flash));
                }
                c.circle(p,3.5f*size*flash,paper);
            }
            if (heavy && !fx.secondary) {
                const float radius = 6+28*f*(2-f);
                c.circle(p,radius,fade(fx.color,blast ? 55*(1-f) : 0),fade(gold,210*(1-f)),2.5f*(1-f));
                if (blast) {
                    for (int i=0;i<4;++i) {
                        const Vec drift = rotate(dir,i*pi/2+.6f)*(3+15*f) - Vec{0,18*f*f};
                        c.circle(p+drift,4+7*f,fade({80,65,54},130*(1-f)));
                    }
                }
            }
            const int count = fx.secondary ? 3 : heavy ? 10 : 6;
            for (int i=0;i<count;++i) {
                const Vec v = rotate(dir, (i%2 ? -1.f : 1.f)*(.28f + i*.55f));
                const float distance = size*(14+(i*7%13));
                const Vec tip = p + v*((.17f+f*(1.7f-.87f*f))*distance) + Vec{0,14*f*f};
                const Vec tail = tip - v*(size*(1-f)*(6+i%5));
                const Vec wing = Vec{-v.y,v.x} * (size*(1-f));
                c.poly({tail,tip-wing*1.4f,tip+v*2.f,tip+wing*1.4f},fade(ink,144*(1-f)));
                c.poly({tail,tip-wing,tip+v,tip+wing},fade(i%3 ? gold : fx.color,255*(1-f)));
                c.stroke(tail+v*2.f,tip,fade(paper,245*(1-f)),size*(1-f));
            }
        }

        void projectile(Canvas& c, const AttackEffect& fx, Vec from, Vec to, Vec dir, float t)
        {
            if (t < fx.release) return;
            const bool shell = fx.style == Style::Shell;
            const float f = std::min(1.f,(t-fx.release)/(fx.impact-fx.release));
            const Vec origin = from + dir*std::min(20.f,(to-from).length()*.55f) - Vec{0,shell ? 20.f : 3.f};
            if (shell && t < fx.release+.13f && !fx.secondary) {
                const float flash = 1-(t-fx.release)/.13f;
                const Vec side{-dir.y,dir.x};
                c.circle(origin,10*flash,fade(gold,160*flash));
                c.poly({origin-side*5.f,origin+dir*21.f*flash,origin+side*5.f,origin-dir*4.f},fade(paper,255*flash));
            }
            if (t >= fx.impact) return;
            const float height = std::min(shell ? 32.f : 8.f, (to-origin).length()*.32f);
            const auto point = [&](float u) { return origin + (to-origin)*u - Vec{0,4*height*u*(1-u)}; };
            const Vec p = point(f);
            if (shell) {
                for (int i=1;i<=6;++i) {
                    const float u = f-.047f*i;
                    if (u>=0) c.circle(point(u),5-.5f*i,fade(i<3 ? gold : ink,170-22*i));
                }
                c.circle(p,4.8f,ink,gold,1.5f);
                c.circle(p-Vec{1,1},1.6f,paper);
            } else {
                const Vec tangent = to-origin-Vec{0,4*height*(1-2*f)};
                const Vec forward = tangent.lengthSquared()>0 ? tangent.normalized() : dir;
                const Vec side{-forward.y,forward.x};
                c.stroke(p-forward*18.f,p,ink,3.2f);
                c.stroke(p-forward*18.f,p,paper,1.5f);
                c.poly({p+forward*2.f,p-forward*6.f+side*3.5f,p-forward*6.f-side*3.5f},ink);
                c.stroke(p-forward*5.f,p,gold,1.6f);
                c.stroke(p-forward*16.f-side*2.f,p-forward*12.f,gold,2);
            }
        }

        void slash(Canvas& c, Vec source, Vec dir, float distance, float t, const AttackEffect& fx)
        {
            const float phase = (t-fx.release)/(fx.impact-fx.release);
            if (phase < 0 || t > fx.impact+.135f) return;
            const bool heavy = fx.style == Style::Heavy;
            const float opacity = 1-std::max(0.f,(t-fx.impact)/.135f);
            const float radius = std::clamp(distance-5,18.f,heavy ? 40.f : 36.f);
            const float sign = dir.x < 0 ? -1.f : 1.f;
            const float angle = -2.1f + 2.25f*std::min(1.f,phase) + .65f*(1-opacity);
            // A tapered crescent follows the blade rather than orbiting the victim.
            const auto point = [&](float u, float width) {
                return source + rotate(dir,sign*(angle-u*std::min(2.2f,phase*2.25f))) * (radius-6*u-width);
            };
            for (int i=0; i<10; ++i) {
                const float a = i*.1f, b = a+.1f;
                const float w = heavy ? 7.f : 4.6f;
                c.poly({point(a,0),point(b,0),point(b,w*(1-b)),point(a,w*(1-a))},
                       fade(fx.color,215*(1-a)*opacity));
                c.stroke(point(a,0),point(b,0),fade(paper,245*(1-a)*opacity),1.8f);
            }
        }
    }

    void drawStrike(Canvas& c, const AttackEffect& fx, Vec source, Vec target, float time)
    {
        const float t = time - fx.startTime;
        if (t<0 || t>=fx.duration) return;
        const Vec delta = target-source;
        const float distance = delta.length();
        const Vec dir = distance>.01f ? delta/distance : Vec{1,0};
        const Vec contact = target-dir*std::min(6.f,distance*.18f);
        switch (fx.style) {
        case Style::Arrow:
        case Style::Shell:
            projectile(c,fx,source,contact,dir,t);
            break;
        case Style::Beam:
            if (!fx.secondary && t < fx.impact+.13f) {
                const float fadeOut = 1-std::max(0.f,(t-fx.impact)/.13f);
                const Vec tip = source + (contact-source)*std::min(1.f,t/fx.impact);
                c.stroke(source,tip,fade(fx.color,190*fadeOut),5);
                c.stroke(source,tip,fade(paper,240*fadeOut),1.6f);
            }
            break;
        case Style::Slash:
        case Style::Heavy:
            if (!fx.secondary) slash(c,source,dir,distance,t,fx);
            break;
        case Style::Charge:
            if (t>=fx.release && t<fx.impact+.1f) {
                const Vec side{-dir.y,dir.x};
                const float f = std::min(1.f,(t-fx.release)/(fx.impact-fx.release));
                const float opacity = std::min(1.f,(fx.impact+.1f-t)*10);
                const Vec tip = source + (contact-source)*f;
                c.stroke(source+dir*7.f,tip,fade(paper,240*opacity),2.4f);
                if (fx.charged) for (int i : {-1,1}) {
                    const Vec at = source + side*(i*8.f);
                    c.poly({at+dir*14.f,at-dir*34.f+side*(i*4.f),at-dir*5.f},fade(gold,220*opacity));
                }
            }
            break;
        }
        sparkBurst(c,contact,dir,fx,t-fx.impact);
    }

    namespace
    {
        struct Fighter
        {
            SoldierPose pose;
            Vec anchor, action;
            const MoveableUnit* unit;
            int health, maximum;
        };

        // Separate silhouettes locally, without changing occupied tiles, range
        // or paths. A fixed number of passes keeps the paused image identical.
        void spread(std::vector<Fighter>& army)
        {
            for (int pass=0;pass<3;++pass) {
                for (std::size_t i=0;i<army.size();++i) {
                    auto& a = army[i].pose;
                    for (std::size_t j=i+1;j<army.size();++j) {
                        auto& b = army[j].pose;
                        const bool ally = a.team == b.team;
                        const float gap = ally ? 26.f : 44.f;
                        Vec d = b.position-a.position;
                        d.y *= .83f;
                        if (d.lengthSquared() >= gap*gap) continue;
                        if (d.lengthSquared()<.01f) d = ally ? Vec{.84f,.54f} : Vec{1,0};
                        const Vec push = d.normalized() * ((gap-d.length())*.5f);
                        a.position -= push;
                        b.position += push;
                    }
                }
                for (auto& f : army) {
                    const Vec shift = f.pose.position-f.anchor;
                    if (shift.lengthSquared()>19*19) f.pose.position = f.anchor+shift.normalized()*19.f;
                }
            }
        }
    }

    void Frontend::combat()
    {
        auto& c = canvas;
        const float now = g.gameTimeSeconds;
        std::vector<Fighter> army;
        army.reserve(g.playerUnits.size()+g.enemyUnits.size()+g.effects.casualties.size());
        const auto add = [&](int id, int name, int team, Vec pos, int hp, int maxHP,
                             const MoveableUnit* unit, float fall) {
            const AttackEffect* strike = nullptr;
            const AttackEffect* hit = nullptr;
            for (const auto& fx : g.effects.attacks) {
                if (fx.sourceId && fx.sourceId == id && !fx.secondary) strike = &fx;
                if (fx.targetId != id) continue;
                if (now < fx.hitTime()) hp += fx.damage;
                else if (!hit || fx.hitTime()>hit->hitTime()) hit = &fx;
            }
            float stride = 0;
            if (unit && unit->strideSeconds>0) {
                stride = std::clamp((now-unit->lastMoveTime)/unit->strideSeconds,0.f,1.f);
                // Finish the last step into range as the weapon winds up.
                if (strike && strike->startTime >= unit->lastMoveTime && strike->start == pos)
                    stride = std::max(stride,std::clamp((now-strike->startTime)/strike->release,0.f,1.f));
                pos += (center(unit->previousCell)-pos)*(1-stride);
            }
            auto pose = poseAt(name,team,id,pos,stride,now,strike,hit,fall);
            if (unit && !strike && stride<1 && unit->x != unit->previousCell.x)
                pose.facing = unit->x < unit->previousCell.x ? -1.f : 1.f;
            const Vec action = pose.position-pos;
            pose.position = pos;
            army.push_back({pose, pos, action, unit, std::clamp(hp,1,maxHP), maxHP});
        };
        for (const auto* list : {&g.playerUnits,&g.enemyUnits})
            for (const auto& u : *list)
                add(u->entityId,u->unitName,u->myteam,center({u->x,u->y}),u->Health,u->maxHealth(),u.get(),0);
        for (const auto& f : g.effects.casualties)
            add(f.id,f.name,f.team,f.position,f.health,f.maxHealth,nullptr,(now-f.hitTime)/Casualty::fadeSeconds);
        spread(army);
        // Apply lunges and recoil after spacing, otherwise the separation
        // pass would push a striking soldier back into the idle pose.
        for (auto& f : army) f.pose.position += f.action;
        std::stable_sort(army.begin(),army.end(),[](const Fighter& a,const Fighter& b) {
            return a.pose.position.y < b.pose.position.y;
        });

        const Vec cursor = Vec(g.cursor)-Vec(0,config::MapTop);
        const Fighter* hovered = nullptr;
        float nearest = 21*21;
        auto* sheet = assets.at("unit_parts").get();
        for (const auto& fighter : army) {
            const auto& p = fighter.pose;
            const auto* u = fighter.unit;
            const Vec foot = p.position + Vec(0,9);
            const float opacity = 1-p.fall;
            cairo_save(c.cr());
            cairo_translate(c.cr(),foot.x,foot.y);
            cairo_scale(c.cr(),1,.35);
            c.circle({},16,fade(ink,94*opacity));
            cairo_restore(c.cr());
            if (p.stride>0 && p.stride<1) {
                const float step = std::fmod(p.stride*2,1.f);
                const float dust = p.name==UName::CAVALRY ? 1.5f : 1.f;
                const Vec back = foot - Vec{p.facing*(7+10*step),4*step};
                c.circle(back,(2+3*step)*dust,fade({251,222,157},116*std::sin(pi*step)));
            }
            if (!u) continue;
            const float d = (cursor-p.position+Vec{0,10}).lengthSquared();
            if (d<nearest) { nearest=d; hovered=&fighter; }
            c.fill(box(foot.x-10,foot.y-2,20,3.5f),faction(p.team),2);
            if (g.isSurgeActive(p.team,u->laneIndex))
                c.circle(p.position,22+2*std::sin(now*4),fade(gold,34),gold,2);
            if (u->deploymentReadyTime>now)
                c.arc(foot,12,-pi/2,-pi/2+2*pi*(1-(u->deploymentReadyTime-now)/config::ArmyWaveIntervalSeconds),gold,2);
            if (u->flashEnd>now) c.circle(p.position,18,fade(u->flashColor,120));
        }
        for (const auto& fighter : army)
            drawSoldier(c, sheet, fighter.pose);

        // Contact and projectile endpoints follow the rendered torsos, including
        // interpolated movement, crowd separation and the final knockback.
        const auto torso = [&](int id,Vec fallback) {
            if (id) for (const auto& f : army)
                if (f.pose.id==id) return f.pose.position-Vec{0,11};
            return fallback-Vec{0,10};
        };
        for (const auto& fx : g.effects.attacks)
            drawStrike(c,fx,torso(fx.sourceId,fx.start),torso(fx.targetId,fx.end),now);

        std::vector<Vec> bars;
        for (const auto& f : army) {
            if ((f.health>=f.maximum && &f!=hovered) || f.pose.fall>0) continue;
            Vec at = f.pose.position-Vec{0,39};
            for (const Vec other : bars)
                if (std::abs(other.x-at.x)<25 && std::abs(other.y-at.y)<6) at.y = other.y-6;
            bars.push_back(at);
            c.fill(box(at.x-12,at.y-1,24,5),ink,2);
            c.fill(box(at.x-11,at.y,22.f*f.health/f.maximum,3),faction(f.pose.team),1);
        }
        if (hovered) {
            const Vec p = hovered->pose.position;
            c.fill(box(p.x-54,p.y-70,108,24),ink,4);
            c.text(std::string(unitTitle(hovered->pose.name))+"  "+std::to_string(hovered->health)+"/"+
                   std::to_string(hovered->maximum),p.x,p.y-58,12,paper,Bold,Center,100);
        }
    }
}
