#include "Frontend.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace ui
{
    namespace
    {
        constexpr double pi = config::Pi;
#ifdef __APPLE__
        constexpr const char* fonts[] = {"PingFang SC", "PingFang SC", "Songti SC", "Avenir Next", "DIN Alternate"};
#elif defined(_WIN32)
        constexpr const char* fonts[] = {"Microsoft YaHei", "Microsoft YaHei", "SimSun", "Segoe UI", "Bahnschrift"};
#else
        constexpr const char* fonts[] = {"Noto Sans CJK SC", "Noto Sans CJK SC", "Noto Serif CJK SC", "DejaVu Sans", "DejaVu Sans"};
#endif
        void path(cairo_t* c, Box b, float r)
        {
            const auto [x,y] = b.position;
            const auto [w,h] = b.size;
            if (r <= 0) { cairo_rectangle(c,x,y,w,h); return; }
            r = std::min(r,std::min(w,h)/2.f);
            cairo_new_sub_path(c);
            cairo_arc(c,x+w-r,y+r,r,-pi/2,0);
            cairo_arc(c,x+w-r,y+h-r,r,0,pi/2);
            cairo_arc(c,x+r,y+h-r,r,pi/2,pi);
            cairo_arc(c,x+r,y+r,r,pi,pi*1.5);
            cairo_close_path(c);
        }
    }

    std::string clockText(float time)
    {
        const int t = static_cast<int>(std::max(time,0.f));
        char out[24];
        std::snprintf(out,sizeof(out),"%02d:%02d",t/60,t%60);
        return out;
    }

    const char* unitRole(int unit)
    {
        constexpr const char* roles[] = {"远程压制步兵","前排拦截骑兵","突袭射手与攻城车","远程拆塔，需掩护","重甲前排，吸收伤害","保护己方总部"};
        return roles[unit];
    }

    Canvas::Canvas(int w, int h)
        : image(cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h), cairo_surface_destroy),
          context(cairo_create(image.get()), cairo_destroy)
    {
        if (cairo_status(cr()) != CAIRO_STATUS_SUCCESS) throw std::runtime_error("Cannot create drawing surface");
    }

    void Canvas::color(Color c) { cairo_set_source_rgba(cr(), c.r/255., c.g/255., c.b/255., c.a/255.); }
    void Canvas::fill(Box b, Color c, float r)
    {
        if (b.size.x <= 0 || b.size.y <= 0) return;
        path(cr(),b,r); color(c); cairo_fill(cr());
    }
    void Canvas::border(Box b, Color c, float w, float r)
    {
        path(cr(),b,r); color(c); cairo_set_line_width(cr(),w); cairo_stroke(cr());
    }
    void Canvas::stroke(Vec a, Vec b, Color c, float w)
    {
        color(c); cairo_set_line_width(cr(),w);
        cairo_move_to(cr(),a.x,a.y); cairo_line_to(cr(),b.x,b.y); cairo_stroke(cr());
    }
    void Canvas::poly(std::initializer_list<Vec> points, Color c)
    {
        for (auto p : points) cairo_line_to(cr(),p.x,p.y);
        cairo_close_path(cr()); color(c); cairo_fill(cr());
    }
    void Canvas::circle(Vec p, float r, Color face, Color edge, float w)
    {
        cairo_arc(cr(),p.x,p.y,r,0,2*pi);
        color(face); cairo_fill(cr());
        if (edge.a) arc(p,r,0,2*pi,edge,w);
    }
    void Canvas::arc(Vec p, float r, float a, float b, Color c, float w)
    {
        cairo_arc(cr(),p.x,p.y,r,a,b); color(c); cairo_set_line_width(cr(),w); cairo_stroke(cr());
    }
    void Canvas::gradient(Box b, Color a, Color z, bool vertical)
    {
        const auto [x,y] = b.position;
        auto* pattern = cairo_pattern_create_linear(x,y,vertical ? x : x+b.size.x,vertical ? y+b.size.y : y);
        cairo_pattern_add_color_stop_rgba(pattern,0,a.r/255.,a.g/255.,a.b/255.,a.a/255.);
        cairo_pattern_add_color_stop_rgba(pattern,1,z.r/255.,z.g/255.,z.b/255.,z.a/255.);
        path(cr(),b,0); cairo_set_source(cr(),pattern); cairo_fill(cr()); cairo_pattern_destroy(pattern);
    }
    void Canvas::text(const std::string& value, float x, float y, float size, Color c, Face face, Align align, float maxWidth)
    {
        if (value.empty()) return;
        cairo_save(cr());
        cairo_select_font_face(cr(), fonts[face], CAIRO_FONT_SLANT_NORMAL,
                               face == Body ? CAIRO_FONT_WEIGHT_NORMAL : CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr(),size);
        cairo_text_extents_t bounds;
        cairo_text_extents(cr(),value.c_str(),&bounds);
        const float scale = maxWidth > 0 && bounds.width > maxWidth ? maxWidth / bounds.width : 1;
        const float anchor = align == Left ? 0.f : align == Center ? .5f : 1.f;
        cairo_translate(cr(),std::round(x - scale * (bounds.x_bearing + anchor * bounds.width)),
                        std::round(y - bounds.y_bearing - bounds.height / 2));
        cairo_scale(cr(),scale,1);
        color(c); cairo_move_to(cr(),0,0); cairo_show_text(cr(),value.c_str());
        // Cairo keeps the pen position outside the saved graphics state.
        cairo_new_path(cr());
        cairo_restore(cr());
    }
    void Canvas::blit(cairo_surface_t* source, Box b, float alpha)
    {
        cairo_save(cr());
        cairo_translate(cr(),b.position.x,b.position.y);
        cairo_scale(cr(),b.size.x / cairo_image_surface_get_width(source), b.size.y / cairo_image_surface_get_height(source));
        cairo_set_source_surface(cr(),source,0,0);
        cairo_paint_with_alpha(cr(),alpha);
        cairo_restore(cr());
    }

    Frontend::Frontend(const Game& game) : g(game)
    {
        loadArt();
    }

    void Frontend::surface(Box b, bool active, bool enabled)
    {
        const bool pressed = hot(b) && hit(b,g.pressedAt);
        canvas.fill(b,active ? (hot(b) ? paper : gold) :
                       hot(b) ? hover : enabled ? panel : Color{21, 49, 52}, 6);
        if (!enabled) canvas.border(b,fade(line,124),1.f,6);
        if (pressed) canvas.fill(b,fade(ink,42),6);
        if (hot(b)) canvas.border(b,fade(paper,145),1.4f,6);
    }
    void Frontend::button(Box b, const std::string& label, bool active, float size)
    {
        surface(b,active);
        canvas.text(label,b.getCenter().x,b.getCenter().y,size,active ? ink : paper,Bold,Center,b.size.x-12);
    }

    void Frontend::draw(float t)
    {
        // Each scene starts by painting an opaque background across the
        // entire canvas. There is no need to restore last frame's byte order.
        uploadReady=false;
        time = t;
        if (g.gameSceneState == SCENE_GAME) {
            if (g.turnBased) {
                tacticsView();
            } else {
                world();
                hud();
                hints();
            }
        } else {
            landscape();
            if (g.gameSceneState == SCENE_START) briefing();
            else debrief();
        }
        overlay();
        if (cairo_status(canvas.cr()) != CAIRO_STATUS_SUCCESS)
            throw std::runtime_error(cairo_status_to_string(cairo_status(canvas.cr())));
    }

    void Frontend::save(const std::string& file)
    {
        if (uploadReady) convertPixels(false);
        if (cairo_surface_write_to_png(canvas.image.get(),file.c_str()) != CAIRO_STATUS_SUCCESS)
            throw std::runtime_error("Cannot write " + file);
    }

    void Frontend::convertPixels(bool toRGBA)
    {
        // Reuse the opaque ARGB32 surface for upload. SFML copies it before
        // returning. PNG capture after upload converts back exactly once.
        auto* frame=canvas.image.get();
        cairo_surface_flush(frame);
        auto* bytes=cairo_image_surface_get_data(frame);
        const std::uint32_t one=1;
        const bool little=*reinterpret_cast<const std::uint8_t*>(&one)==1;
        const int stride=cairo_image_surface_get_stride(frame);
        for (int y=0;y<config::WindowHeight;++y) {
            auto* row=bytes+y*stride;
            if (little) {
                for (int x=0;x<config::WindowWidth*4;x+=4) std::swap(row[x],row[x+2]);
            } else {
                for (int x=0;x<config::WindowWidth*4;x+=4)
                    std::rotate(row+x,row+x+(toRGBA?1:3),row+x+4);
            }
        }
        cairo_surface_mark_dirty(frame);
        uploadReady=toRGBA;
    }

    const std::uint8_t* Frontend::pixels()
    {
        if (!uploadReady) convertPixels(true);
        return cairo_image_surface_get_data(canvas.image.get());
    }
}
