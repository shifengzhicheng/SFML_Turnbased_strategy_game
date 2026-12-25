#pragma once
#include "FieldUI.h"
#include "Game.h"
#include <cairo.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ui
{
    using Color = sf::Color;
    using Vec = sf::Vector2f;
    inline constexpr Color ink{12, 32, 36}, deep{17, 43, 46}, panel{26, 55, 57}, hover{37, 74, 74};
    inline constexpr Color line{62, 89, 87}, muted{161, 191, 181}, paper{255, 245, 217};
    inline constexpr Color gold{255, 202, 110}, red{255, 132, 93}, blue{111, 201, 249}, mint{147, 225, 183};
    inline constexpr Color transparent{0,0,0,0};
    inline constexpr const char* lanesCN[] = {"上路", "中路", "下路"};
    inline constexpr const char* keys[] = {"A", "S", "D"};
    inline Color faction(int team) { return team == PLAYER ? red : team == AI ? blue : gold; }
    inline Color fade(Color c, int alpha) { c.a = static_cast<std::uint8_t>(std::clamp(alpha,0,255)); return c; }
    inline Vec center(GridCell p) { return {(p.x + .5f) * config::TileSize, (p.y + .5f) * config::TileSize}; }
    inline std::string seconds(float t) { return std::to_string(static_cast<int>(std::ceil(std::max(t, 0.f)))) + "s"; }
    std::string clockText(float seconds);
    const char* unitRole(int unit);
    enum Face { Body, Bold, Display, Latin, Digits };
    enum Align { Left, Center, Right };

    using Surface = std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>;
    using Context = std::unique_ptr<cairo_t, decltype(&cairo_destroy)>;

    // The native window and the preview tool consume exactly the same pixels.
    class Canvas
    {
    public:
        Canvas(int w, int h);
        Surface image;
        Context context;
        cairo_t* cr() { return context.get(); }
        void color(Color c);
        void fill(Box b, Color c, float radius = 0);
        void border(Box b, Color c, float thickness = 1, float radius = 0);
        void stroke(Vec a, Vec b, Color c, float thickness = 1);
        void poly(std::initializer_list<Vec> points, Color c);
        void circle(Vec p, float r, Color fill, Color outline = transparent, float thickness = 1);
        void arc(Vec p, float r, float begin, float end, Color color, float width = 1);
        void gradient(Box b, Color start, Color end, bool vertical = false);
        void text(const std::string& value, float x, float y, float size, Color c,
                  Face face = Body, Align align = Left, float maxWidth = 0);
        void blit(cairo_surface_t* source, Box b, float alpha = 1);
    };

    class Frontend
    {
    public:
        explicit Frontend(const Game& game);
        void draw(float animationTime = 0.f);
        void save(const std::string& path);
        const std::uint8_t* pixels();
    private:
        const Game& g;
        Canvas canvas{config::WindowWidth, config::WindowHeight};
        Canvas terrain{config::MapWidth, config::MapHeight};
        std::map<std::string, Surface> assets;
        bool uploadReady=false;
        void convertPixels(bool toRGBA);
        unsigned cachedTerrain = 0;
        float time = 0;
        void loadArt();
        void sprite(const std::string& name, float x, float y, float size, float opacity = 1);
        void soldier(int name, int team, float x, float y, float size, float opacity = 1);
        void button(Box area, const std::string& label, bool primary = false, float size = 16);
        void surface(Box area, bool active = false, bool enabled = true);
        bool hot(Box area) const { return hit(area,g.cursor); }
        void landscape();
        void briefing();
        void debrief();
        void buildTerrain();
        void tacticsView();
        void tacticsPanel(const tactics::Plan& hint,const tactics::Plan& preview);
        void world();
        void combat();
        void hud();
        void hints();
        void overlay();
        void handbook();
        void rewards();
        void dialog(Box area);
    };
}
