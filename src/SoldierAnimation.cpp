#include "SoldierAnimation.h"

namespace ui
{
    namespace
    {
        constexpr float pi = static_cast<float>(config::Pi);
        constexpr float deg = pi/180.f;
        using Style = AttackEffectStyle;
        // Columns of unit_parts.png. Every part uses the original 96 x 96
        // coordinate system, so pivots can be read off the SVG drawings.
        enum Part { Back, Front, Mantle, BodyPlate, Head, OffHand, Arm, Weapon, Mount };

        float ease(float start, float end, float t)
        {
            const float f = std::clamp((t-start)/(end-start), 0.f, 1.f);
            return f*f*(3.f-2.f*f);
        }

        struct Pivot
        {
            cairo_t* cr;
            Pivot(Canvas& c, Vec joint, float angle, Vec offset = {}) : cr(c.cr())
            {
                cairo_save(cr);
                cairo_translate(cr, joint.x+offset.x, joint.y+offset.y);
                cairo_rotate(cr, angle*deg);
                cairo_translate(cr, -joint.x, -joint.y);
            }
            ~Pivot() { cairo_restore(cr); }
        };

        struct Rig
        {
            Canvas& c;
            cairo_surface_t* sheet;
            int row;

            void part(Part layer, Vec joint = {}, float angle = 0, Vec offset = {}) const
            {
                Pivot pivot(c, joint, angle, offset);
                cairo_set_source_surface(c.cr(), sheet, -96*layer, -96*row);
                // The atlas is sampled at roughly half resolution. Keep the
                // resampling footprint local for each rotating limb.
                cairo_pattern_set_filter(cairo_get_source(c.cr()),CAIRO_FILTER_BILINEAR);
                cairo_rectangle(c.cr(), 0, 0, 96, 96);
                cairo_fill(c.cr());
            }
        };

        void bow(const Rig& rig, const SoldierPose& p, float step)
        {
            auto& c = rig.c;
            const float pull = p.windup;
            const float brace = p.swing;
            const float angle = std::atan2(p.aim.y, std::abs(p.aim.x))/deg;
            Pivot shoulder(c, {54,49}, 13 + 5*step + (std::clamp(angle,-54.f,54.f)-14)*brace - 8*p.recoil);
            // The nock follows the drawing hand. Both bow tips flex inward
            // under tension and the string snaps through on release.
            const Vec grip{76 + 6*brace, 49};
            const Vec nock{grip.x - 11 - 35*pull - 17*(1-brace) + 5*p.recoil, grip.y};
            const Vec top = grip + Vec{-7-7*pull, -31+4*pull};
            const Vec bottom = grip + Vec{-7-7*pull, 31-4*pull};
            rig.part(Arm, {59,50}, -32, {3*brace,-2});
            c.stroke({62,51},grip,ink,9);
            c.stroke({62,51},grip,{145,176,164},5);
            for (const auto end : {top,bottom}) {
                const auto curve = [&](Color color, float width) {
                    c.color(color);
                    cairo_set_line_width(c.cr(),width);
                    cairo_move_to(c.cr(),grip.x,grip.y);
                    cairo_curve_to(c.cr(),grip.x+1,grip.y+(end.y-grip.y)*.64f,
                                   end.x+5,end.y,end.x,end.y);
                    cairo_stroke(c.cr());
                };
                curve(ink,7);
                curve(gold,3.6f);
                c.stroke(end,nock,ink,3.6f);
                c.stroke(end,nock,paper,1.7f);
            }
            const Vec elbow{36-12*pull, 56-9*pull};
            c.stroke(elbow,nock,ink,10);
            c.stroke(elbow,nock,{151,178,169},5);
            rig.part(OffHand, {36,51}, 12*pull, {-6*pull,-6*pull});
            c.circle(nock,4,gold,ink,2);
            if (p.recoil < .01f && (pull > .01f || brace < .35f)) {
                const Vec tip = nock + Vec{52,0};
                c.stroke(nock,tip,ink,4);
                c.stroke(nock,tip,paper,2);
                c.poly({tip+Vec{3,0},tip+Vec{-8,-5},tip+Vec{-8,5}},gold);
            }
        }

        void footman(const Rig& rig, const SoldierPose& p)
        {
            const bool heavy = p.name == UName::GUARDIAN;
            const bool archer = p.name == UName::SHOOTER;
            const float phase = 2*pi*p.stride;
            const float step = std::sin(phase);
            const float plant = p.swing*(archer ? .45f : 1.f);
            const float bob = -3.4f*step*step + 3*p.windup + 2*p.hit + p.breath;
            rig.part(Mantle,{47,56}, -6*step - 9*plant, {0,bob*.45f});
            // One gait cycle covers one tile. A planted boot moves backward
            // at the exact speed of the body. The free boot passes above it.
            for (int side : {-1,1}) {
                const float cycle = std::fmod(p.stride+(side<0 ? .5f : 0.f),1.f);
                const float pass = std::max(0.f,2*cycle-1);
                const float stepLength = config::TileSize*48.f/(heavy ? 55.f : 51.f);
                const float x = cycle<=.5f ? .5f-2*cycle : ease(0,1,pass)-.5f;
                const float dx = stepLength*(x-side*.5f) + side*4*plant;
                const float lift = (heavy ? 6 : 9)*std::sin(pi*pass);
                const float angle = -dx*.7f + 12*std::sin(2*pi*pass);
                const Vec boot{48.f+side*10.f,89};
                rig.part(side<0 ? Back : Front, boot, angle, {dx,-lift-std::abs(angle)*.12f});
            }
            const float lean = 3*step - 10*p.windup + (archer ? 2 : 11)*plant - 12*p.hit;
            Pivot spine(rig.c, {48,66}, lean, {0,bob});
            rig.part(BodyPlate);
            rig.part(Head, {48,42}, -.64f*lean - 6*p.hit, {0, .45f*p.breath});
            if (archer) {
                bow(rig,p,step);
                return;
            }
            rig.part(OffHand, {32,49}, -10*step - 17*p.windup + 15*plant,
                     {5*p.windup - 4*plant, -6*p.windup - 3*p.hit});
            const float aim = std::clamp(std::atan2(p.aim.y,std::abs(p.aim.x))/deg,-53.f,47.f);
            const float arm = 12*step - (heavy ? 74 : 66)*p.windup - 19*plant;
            const Vec shoulder = heavy ? Vec{68,45} : Vec{58,50};
            const Vec wrist = heavy ? Vec{79,54} : Vec{70,53};
            const Vec raise{5*plant+6*p.windup, -16*p.windup};
            rig.c.stroke(shoulder,shoulder+raise,ink,heavy ? 15 : 11);
            rig.c.stroke(shoulder,shoulder+raise,{141,168,155},heavy ? 10 : 6);
            Pivot elbow(rig.c, shoulder, arm, raise);
            rig.part(Arm);
            // A separate wrist turn lets the blade accelerate past the elbow.
            const float blade = 17*p.windup + (88 + aim)*plant + 6*step;
            rig.part(Weapon,wrist,blade);
            rig.c.circle(wrist,4.5f,{141,168,155},ink,2.3f);
        }

        void horseman(const Rig& rig, const SoldierPose& p)
        {
            const float phase = 2*pi*p.stride;
            const float gallop = std::sin(phase);
            const float lift = std::sin(pi*p.stride);
            const float thrust = p.swing;
            const float bob = -7*lift + 4*thrust + p.breath;
            // The far pair lands slightly earlier than the near pair.
            for (int side : {-1,1}) {
                const bool fore = side > 0;
                const Vec hip{fore ? 67.f : 37.f,68};
                const auto leg = [&](float wave, float depth) {
                    rig.part(fore ? Front : Back, hip, side*(32*wave - 10*thrust),
                             {depth-4*side*wave,bob*.52f - 6*std::max(0.f,side*wave)});
                };
                leg(-gallop - .28f*lift, -9*side);
                leg(gallop,0);
            }
            Pivot mount(rig.c, {46,63}, 5*gallop - 10*p.windup + 4*thrust - 7*p.hit, {0,bob});
            rig.part(Mantle,{24,59},20*lift+8*gallop);
            rig.part(Mount);
            rig.part(OffHand,{67,52},6*gallop + 13*thrust);
            Pivot rider(rig.c,{48,54},-7*gallop+12*thrust-9*p.hit,{0,-3*lift});
            rig.part(BodyPlate);
            rig.part(Head,{50,38},-5*thrust);
            rig.part(Arm);
            const float aim = std::clamp(std::atan2(p.aim.y,std::abs(p.aim.x))/deg,-50.f,45.f);
            rig.part(Weapon,{70,40}, -14*p.windup + (41+aim)*thrust + 8*gallop, {3*thrust,0});
        }

        void artillery(const Rig& rig, const SoldierPose& p)
        {
            rig.part(Mount);
            rig.part(Back);
            rig.part(Front);
            for (float x : {25.f,68.f}) {
                Pivot axle(rig.c,{x,78},180*p.stride);
                rig.c.stroke({x-6,78},{x+6,78},ink,2.2f);
                rig.c.circle({x,78},2,paper);
            }
            const float bump = 1.6f*std::sin(4*pi*p.stride);
            Pivot frame(rig.c,{46,69}, -4*p.recoil - 4*p.hit, {-3*p.recoil,bump+3*p.recoil});
            rig.part(Arm);
            const float aim = std::clamp(std::atan2(p.aim.y,std::abs(p.aim.x))/deg,-35.f,30.f);
            {
                Pivot barrel(rig.c,{34,27}, (aim-12)*p.swing - 7*p.recoil);
                rig.part(Weapon,{34,27},0, {-13*p.recoil,2*p.recoil});
            }
            rig.part(BodyPlate);
        }
    }

    SoldierPose poseAt(int name, int team, int id, Vec position, float stride, float time,
                       const AttackEffect* attack, const AttackEffect* reaction, float fall)
    {
        SoldierPose p{};
        p.name = name;
        p.team = team;
        p.id = id;
        p.stride = stride;
        p.breath = 1.5f*std::sin(3.8f*time + id*2.4f);
        p.position = position;
        p.facing = team == PLAYER ? 1.f : -1.f;
        p.aim = {p.facing,0};
        p.fall = std::clamp(fall,0.f,1.f);
        if (attack) {
            const auto& a = *attack;
            const float t = time - a.startTime;
            const Vec d = a.end-a.start;
            if (d.lengthSquared()>0) p.aim = d.normalized();
            if (p.aim.x != 0) p.facing = p.aim.x < 0 ? -1.f : 1.f;
            const bool ranged = name == UName::SHOOTER || name == UName::SIEGE;
            const float load = ease(0, a.release, t);
            if (ranged) {
                const float fire = ease(a.release, a.release+.045f, t);
                p.windup = load*(1-fire);
                p.recoil = fire*(1-ease(a.release+.06f, a.release+.27f, t));
                p.swing = load*(1-ease(a.release+.1f,a.duration,t));
                p.position.x -= p.facing*p.recoil*(name == UName::SIEGE ? 3.f : 1.7f);
            } else {
                const float drive = ease(a.release, a.impact, t);
                const float hold = name == UName::GUARDIAN ? .095f : .062f;
                p.windup = load*(1-drive);
                p.swing = drive*(1-ease(a.impact+hold,a.duration,t));
                const float reach = a.charged ? 8.f : name == UName::CAVALRY ? 5.f : 3.2f;
                p.position += p.aim * (reach*p.swing-3.f*p.windup);
            }
        }
        if (reaction) {
            const float t = time - reaction->hitTime();
            const Vec d = reaction->end-reaction->start;
            const Vec direction = d.lengthSquared()>0 ? d.normalized() : Vec{-p.facing,0};
            const bool strong = reaction->charged || reaction->style == Style::Heavy ||
                                reaction->style == Style::Shell;
            // Independent of the swing, even when opponents attack on the same tick.
            p.hit = ease(0,.038f,t) * (1-ease(.07f,strong ? .31f : .24f,t));
            const float force = (strong ? 7.5f : 4.6f)*(reaction->secondary ? .6f : 1.f);
            p.position += direction * (force*p.hit);
            p.position.y -= (strong ? 2.8f : 1.3f)*p.hit;
        }
        return p;
    }

    void drawSoldier(Canvas& c, cairo_surface_t* sheet, const SoldierPose& p)
    {
        const auto kind = unitDefinition(p.name).artKind;
        const Rig rig{c,sheet,static_cast<int>(kind)*2+p.team};
        const float size = p.name == UName::GUARDIAN || p.name == UName::CAVALRY ? 55.f : 51.f;
        const float fall = ease(.04f,.78f,p.fall);
        const float alpha = 1-ease(.32f,1,p.fall);
        auto* cr = c.cr();
        cairo_save(cr);
        cairo_translate(cr,p.position.x,p.position.y+10);
        cairo_scale(cr,p.facing*size/96,size/96);
        cairo_translate(cr,-9*fall,-13*std::sin(pi*fall));
        cairo_rotate(cr,-1.23f*fall);
        cairo_translate(cr,-48,-89);
        const bool composite = p.hit>.01f || p.fall>0;
        if (composite) {
            cairo_rectangle(cr,-32,-40,192,184);
            cairo_clip(cr);
            cairo_push_group(cr);
        }
        if (p.name == UName::SIEGE) artillery(rig,p);
        else if (p.name == UName::CAVALRY) horseman(rig,p);
        else footman(rig,p);
        if (composite) {
            // Tint the actual silhouette without washing out its surroundings.
            cairo_set_operator(cr,CAIRO_OPERATOR_ATOP);
            c.color(fade({255,242,204},155*p.hit*p.hit));
            cairo_paint(cr);
            cairo_pop_group_to_source(cr);
            cairo_paint_with_alpha(cr,alpha);
        }
        cairo_restore(cr);
    }
}
