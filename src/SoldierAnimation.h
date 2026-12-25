#pragma once
#include "Frontend.h"

namespace ui
{
    // The game owns combat. This pose can be sampled at any simulation time,
    // including the same instant repeatedly while a dialog is open.
    struct SoldierPose
    {
        int name, team, id;
        Vec position, aim;
        float facing, stride, breath, windup, swing, recoil, hit, fall;
    };

    SoldierPose poseAt(int name, int team, int id, Vec position, float stride, float time,
                       const AttackEffect* attack, const AttackEffect* reaction, float fall = 0);
    void drawSoldier(Canvas& canvas, cairo_surface_t* sheet, const SoldierPose& pose);
    void drawStrike(Canvas& canvas, const AttackEffect& fx, Vec source, Vec target, float time);
}
