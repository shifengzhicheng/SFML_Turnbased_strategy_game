#include "Frontend.h"
#include "LaneGeometry.h"
#include "TacticalLayout.h"
#include <cmath>

namespace ui
{
    namespace
    {
        float noise(int x, int y)
        {
            unsigned h = 277803737u * x + 747796405u * y;
            h = (h ^ (h >> 16)) * 2246822519u;
            return ((h ^ (h >> 13)) & 65535) / 65535.f;
        }

        float blend(float a, float b, float t) { return a + t * (b-a); }
        Color tint(Color a, Color b, float amount)
        {
            const float t = std::clamp(amount,0.f,1.f);
            return {static_cast<std::uint8_t>(blend(a.r,b.r,t)),static_cast<std::uint8_t>(blend(a.g,b.g,t)),
                    static_cast<std::uint8_t>(blend(a.b,b.b,t))};
        }

        void pine(Canvas& c, Vec p, float height, float tone)
        {
            const float x = p.x, y = p.y, w = height*.31f;
            const Color sun = tone > .91f ? Color{202,159,76} : tint({38,89,74},{104,148,94},tone);
            const Color shade = tone > .91f ? Color{128,98,55} : tint({15,52,54},{39,92,75},tone);
            c.poly({{x-w,y},{x+2,y+5},{x+w*1.9f,y+2},{x+w*.5f,y-3}},fade(ink,90));
            c.fill(box(x-1.5f,y-10,3,11),{76,64,42});
            for (int i=0;i<3;++i) {
                const float base = y-height*(.11f+.22f*i);
                const float side = w*(1-.21f*i);
                const Vec peak{x-1,base-height*.46f};
                c.poly({peak,{x+side,base},{x-side*.17f,base+2},{x-side,base}},shade);
                c.poly({peak,{x-side*.11f,base+1},{x-side,base}},tint(sun,shade,.18f*(2-i)));
                c.poly({peak,{x-side*.61f,base-2},{x-side,base}},fade(paper,45));
            }
        }

        void crag(Canvas& c, Vec p, float height)
        {
            const float x = p.x, y = p.y, w = height*.53f;
            const Vec peak{x-2,y-height};
            c.poly({{x-w,y},{x,y+4},{x+w*1.3f,y},{x+w*.7f,y-6}},fade(ink,120));
            c.poly({peak,{x+w,y},{x-3,y+1},{x-w,y}}, {59,84,78});
            c.poly({peak,{x+3,y-7},{x-2,y+1},{x-w,y}}, {125,139,110});
            c.poly({peak,{x-3,y-8},{x-w,y}}, {177,175,135});
            c.poly({peak,{x+w*.29f,y-height*.64f},{x-1,y-height*.74f},
                    {x-4,y-height*.59f},{x-6,y-height*.69f}}, {233,222,180});
        }
    }

    void Frontend::buildTerrain()
    {
        // Sample the same illustrated landscape on the larger tactics grid.
        // Keep visual obstructions inside the corresponding tactical cell.
        std::vector<MapPos> field;
        if (g.turnBased) {
            field.reserve(config::MapTilesX*config::MapTilesY);
            for (int y=0; y<config::MapTilesY; ++y) for (int x=0; x<config::MapTilesX; ++x) {
                const auto p=center({x,y})+Vec{0,config::MapTop};
                const int cell=board::cellAt(sf::Vector2i(p));
                tile::ID kind=tile::Empty;
                if (cell<0) kind=noise(x,y)<.32f ? tile::Mount : tile::Tree;
                else {
                    const auto ground=g.battle.terrain[cell];
                    if (ground==tactics::Water || ground==tactics::Bridge) kind=tile::River;
                    if (ground==tactics::Woods) kind=tile::Tree;
                    if (ground==tactics::Peak) kind=tile::Mount;
                }
                field.emplace_back(GridCell{x,y},kind);
            }
        }
        const auto& tiles=g.turnBased ? field : g.tiles;
        const auto tileAt = [&](int x,int y) {
            const int row = std::clamp(y,0,config::MapTilesY-1);
            return tiles[row*config::MapTilesX + std::clamp(x,0,config::MapTilesX-1)].getID();
        };
        // Interpolate terrain masks around cell centres, keeping the paths
        // and shores aligned with the pathfinder even on a new random seed.
        auto* surface = terrain.image.get();
        cairo_surface_flush(surface);
        auto* pixels = reinterpret_cast<std::uint32_t*>(cairo_image_surface_get_data(surface));
        // Split the lighting waves into horizontal and vertical terms. This
        // keeps trigonometry out of the per-pixel path on each map change.
        struct Light { float s1,c1,s2,c2,s3,c3; };
        const auto waves=[](float a,float b,float d) {
            return Light{std::sin(a),std::cos(a),std::sin(b),std::cos(b),std::sin(d),std::cos(d)};
        };
        std::array<Light,config::MapWidth> columns;
        for (int x=0;x<config::MapWidth;++x) {
            const float u=(x+.5f)/config::TileSize-.5f;
            columns[x]=waves(u*.34f,u*.1f,u*.87f);
        }
        for (int y=0; y<config::MapHeight; ++y) {
            const float v = (y+.5f)/config::TileSize -.5f;
            const int j = static_cast<int>(std::floor(v));
            const auto sy=waves(v*.24f,v*.53f,v*.33f);
            for (int x=0; x<config::MapWidth; ++x) {
                const float u = (x+.5f)/config::TileSize -.5f;
                const int i = static_cast<int>(std::floor(u));
                const auto a=tileAt(i,j), b=tileAt(i+1,j), d=tileAt(i,j+1), e=tileAt(i+1,j+1);
                const auto mask = [&](tile::ID k) {
                    return blend(blend(a==k,b==k,u-i),blend(d==k,e==k,u-i),v-j);
                };
                const float grain = (noise(x,y)-.5f)*.09f + (noise(x/4,y/4)-.5f)*.05f;
                const auto sx=columns[x];
                const float sun=.49f+.17f*(sx.s1*sy.c1+sx.c1*sy.s1)+.14f*(sx.c2*sy.c2+sx.s2*sy.s2)
                    +.10f*(sx.s3*sy.c3-sx.c3*sy.s3)+grain;
                const float road = mask(tile::Path) + grain;
                const float water = mask(tile::River) + grain*.55f;
                const float forest=mask(tile::Tree);
                Color ground = tint({60,107,83},{181,193,119},sun);
                if (forest>0) ground = tint(ground,{35,81,69},forest*.8f);
                if (road>.10f) {
                    ground = tint(ground,{190,180,115},(road-.10f)*3);
                    ground = tint(ground,tint({182,150,96},{242,216,156},sun),(road-.36f)*9);
                }
                if (water>.17f) {
                    ground = tint(ground,{210,204,148},(water-.17f)*8);
                    ground = tint(ground,{93,173,155},(water-.31f)*10);
                    ground = tint(ground,tint({24,91,108},{62,147,147},sun),(water-.49f)*3.7f);
                }
                const float edge = std::min({u,v,config::MapTilesX-1-u,config::MapTilesY-1-v});
                if (edge<2.4f) ground = tint(ground,ink,std::min((2.4f-edge)*.15f,.48f));
                pixels[y*config::MapWidth+x] = 0xff000000u | (ground.r<<16) | (ground.g<<8) | ground.b;
            }
        }
        cairo_surface_mark_dirty(surface);

        auto& c = terrain;
        for (const auto& tile : tiles) {
            const auto cell = tile.getIndex();
            const auto p = center(cell);
            const float r = noise(cell.x+3,cell.y);
            const int kind = tile.getID();
            const float x = p.x + 14*r-7, y = p.y + 14*noise(cell.y,cell.x)-7;
            if (kind == tile::River) {
                c.stroke({x-8,y},{x+5,y-1},fade(paper,90));
                if (r>.45f) c.stroke({x,y+3},{x+7,y+2},fade(paper,65));
            } else if (kind == tile::Path) {
                c.fill(box(x-5,y,3+r*7,1.7f),fade({126,93,51},50),1);
                c.circle({x+3,y+3},1.4f,fade(paper,85));
            } else if (kind != tile::Mount && kind != tile::Tree && r<.58f) {
                c.stroke({x-3,y-2},{x,y+1},fade(ink,64),1.3f);
                c.stroke({x,y+1},{x+1,y-4},fade(paper,94),1.4f);
                c.stroke({x,y+1},{x+4,y-2},fade(ink,55));
                if (r<.085f) {
                    c.circle({x+3,y-4},1.8f,gold);
                    c.circle({x-4,y-1},1.3f,paper);
                }
            }
        }
        if (g.turnBased) {
            using namespace tactics;
            const auto& map=g.battle.terrain;
            const auto local=[](int i){ return board::point(i)-Vec{0,config::MapTop}; };
            // Draw the exact road graph, including turns and junctions.
            for (int layer=0; layer<3; ++layer) {
                const float width=32.f-layer*5;
                const Color color[]={fade({107,82,53},86),{184,158,105},{219,195,136}};
                for (int i=0;i<Count;++i) if (paved(map[i])) {
                    const Vec p=local(i);
                    c.circle(p,width/2,color[layer]);
                    for (int n : {i+1,i+Columns}) if (n<Count && distance(i,n)==1 && paved(map[n]))
                        c.stroke(p,local(n),color[layer],width);
                }
            }
            for (int i=0;i<Count;++i) {
                const auto p=local(i);
                if (map[i]==Road) {
                    for (int j=0;j<13;++j) {
                        const auto q=p+Vec{noise(i,j)*19-10,noise(j,i)*19-10};
                        c.stroke(q,q+Vec{1+3*noise(i,j+9),0},fade(j%2 ? ink : paper,55),1.4f);
                    }
                } else if (map[i]==Bridge) {
                    c.fill(box(p.x-31,p.y-17,62,36),{77,55,42},2);
                    for (int j=0;j<10;++j)
                        c.fill(box(p.x-30+6*j,p.y-15,5,30),j%2 ? Color{164,105,60} : Color{188,134,73});
                    for (int d : {-1,1}) {
                        c.stroke(p+Vec{-31,14.f*d},p+Vec{31,14.f*d},{245,205,128},2);
                        for (int dx : {-27,0,27}) c.circle(p+Vec{float(dx),14.f*d},3,gold,ink);
                    }
                } else if (map[i]==Hill) {
                    const float x=p.x,y=p.y;
                    c.poly({{x-26,y+10},{x-16,y-8},{x-6,y-14},{x+10,y-15},{x+25,y+6},{x+14,y+14},{x-8,y+17}}, {106,87,57});
                    c.poly({{x-26,y+10},{x-16,y-8},{x-6,y-14},{x+10,y-15},{x+7,y+10},{x-7,y+14}}, {183,142,81});
                    c.poly({{x-23,y+2},{x-14,y-13},{x-6,y-18},{x+12,y-16},{x+22,y-3},{x+7,y+5},{x-9,y+7}}, {220,199,121});
                    c.poly({{x-20,y+1},{x-10,y-12},{x+10,y-13},{x+19,y-4},{x+6,y+2}}, {165,174,92});
                    c.stroke({x-11,y+7},{x-14,y+12},{126,99,60},2);
                    c.stroke({x+3,y+6},{x+1,y+13},{126,99,60},2);
                    for (int k=0;k<7;++k) {
                        const float u=x+noise(i,k)*19-10,v=y+noise(k,i)*8-8;
                        c.stroke({u,v},{u+2,v-3},fade(paper,145),1.4f);
                    }
                } else if (map[i]==Peak) {
                    crag(c,p+Vec{-6,16},43);
                    crag(c,p+Vec{10,20},33);
                    crag(c,p+Vec{-16,22},19);
                } else if (map[i]==Woods) {
                    pine(c,p+Vec{-11,13},32,noise(i,1));
                    pine(c,p+Vec{6,12},39,noise(i,2));
                    pine(c,p+Vec{15,20},26,noise(i,3));
                    pine(c,p+Vec{-3,23},28,noise(i,4));
                }
            }
        }
        for (const auto& tile : tiles) {
            const auto cell = tile.getIndex();
            if (g.turnBased && board::cellAt(sf::Vector2i(center(cell)+Vec{0,config::MapTop}))>=0) continue;
            const float r = noise(cell.x+74,cell.y);
            const auto root = center(cell) + Vec(7*r-4, 7+noise(cell.y,cell.x)*4);
            if (tile.getID()==tile::Tree) {
                pine(c,root,28+17*r,noise(cell.y+19,cell.x));
                if (r>.56f) pine(c,root+Vec(-9,2),19, r*.55f);
            } else if (tile.getID()==tile::Mount) {
                crag(c,root,21+r*17);
                if (r>.4f) crag(c,root+Vec(9,1),16);
            }
        }
        c.gradient(box(0,0,1128,36),fade(ink,104),fade(ink,0),true);
        c.gradient(box(0,669,1128,51),fade(ink,0),fade(ink,125),true);
        if (g.turnBased) {
            using namespace tactics;
            // The grid and terrain markers remain fixed until the next seed.
            // Bake them into the existing landscape instead of a second texture.
            c.fill(box(0,0,1128,720),fade(ink,27));
            c.border(box(board::Left-2,board::Top-config::MapTop-2,board::Size*Columns+4,board::Size*Rows+4),fade(ink,132),3,6);
            cairo_save(c.cr());
            cairo_translate(c.cr(),board::Left,board::Top-config::MapTop);
            cairo_scale(c.cr(),board::Size/82.f,board::Size/82.f);
            for (int cell=0;cell<Count;++cell) {
                Vec center{(col(cell)+.5f)*82,(row(cell)+.5f)*82};
                Box square=box(center.x-41,center.y-41,82,82);
                c.border(square,fade(ink,85),1.3f);
                c.border(box(center.x-40,center.y-40,80,80),fade(paper,35));
                if (g.battle.terrain[cell]==Hill) {
                    const Vec pin=center+Vec{-28,26};
                    c.circle(pin,10,fade(deep,200));
                    for (float y : {-3.f,2.f}) {
                        c.stroke(pin+Vec{-5,y+2},pin+Vec{0,y-2},gold,2);
                        c.stroke(pin+Vec{0,y-2},pin+Vec{5,y+2},gold,2);
                    }
                }
                if (g.battle.terrain[cell]==Woods) {
                    const Vec pin=center+Vec{-28,26};
                    c.circle(pin,10,fade(deep,191));
                    c.poly({pin+Vec{0,-7},pin+Vec{-5,3},pin+Vec{5,3}},mint);
                    c.stroke(pin+Vec{0,3},pin+Vec{0,6},mint,1.8f);
                }
            }
            cairo_restore(c.cr());
        }
        cachedTerrain = g.terrainVersion;
    }
}
