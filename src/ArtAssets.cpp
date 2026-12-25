#include "Frontend.h"
#include <SFML/Graphics/Image.hpp>
#include <stdexcept>

namespace ui
{
    void Frontend::loadArt()
    {
        const sf::Image poster("data/art/frontier.jpg");
        const auto size = poster.getSize();
        Surface art(cairo_image_surface_create(CAIRO_FORMAT_RGB24, size.x, size.y), cairo_surface_destroy);
        auto* dst = reinterpret_cast<std::uint32_t*>(cairo_image_surface_get_data(art.get()));
        const auto* src = poster.getPixelsPtr();
        for (unsigned i = 0; i < size.x * size.y; ++i, src += 4)
            dst[i] = 0xff000000u | (src[0] << 16) | (src[1] << 8) | src[2];
        cairo_surface_mark_dirty(art.get());
        assets.emplace("background", std::move(art));

        const auto load = [&](const std::string& name) {
            const std::string path = "data/art/png/" + name + ".png";
            Surface png(cairo_image_surface_create_from_png(path.c_str()), cairo_surface_destroy);
            if (cairo_surface_status(png.get()) != CAIRO_STATUS_SUCCESS)
                throw std::runtime_error("Missing or invalid sprite: " + path);
            assets.emplace(name, std::move(png));
        };
        for (const char* stem : {"infantry","shooter","cavalry","siege","guardian","base","tower","barracks","relay"}) {
            load(std::string(stem) + "_player");
            load(std::string(stem) + "_enemy");
        }
        for (const char* name : {"relay_neutral","surge","command_crest"}) load(name);
        load("unit_parts");
        auto* parts = assets.at("unit_parts").get();
        if (cairo_image_surface_get_width(parts) != 864 || cairo_image_surface_get_height(parts) != 960)
            throw std::runtime_error("Invalid unit_parts.png. Rebuild the refresh_sprites target.");
    }

    void Frontend::sprite(const std::string& name, float x, float y, float size, float opacity)
    {
        canvas.blit(assets.at(name).get(), box(x - size/2, y - size/2, size, size), opacity);
    }

    void Frontend::soldier(int unit, int team, float x, float y, float size, float opacity)
    {
        constexpr const char* stems[] = {"infantry", "shooter", "cavalry", "siege", "guardian", "base"};
        const auto kind = unit == UName::BASE ? art::UnitKind::Base : unitDefinition(unit).artKind;
        sprite(std::string(stems[static_cast<int>(kind)]) + (team == PLAYER ? "_player" : "_enemy"),
               x, y, size, opacity);
    }
}
