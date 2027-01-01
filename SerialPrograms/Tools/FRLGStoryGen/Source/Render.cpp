/*  FRLG Story Generator: map pictures
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <tuple>
#include "Json.h"
#include "Generate.h"
#include "Render.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{


namespace{

bool word_char(char c){
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}
size_t skip_ws(const std::string& s, size_t p){
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r' || s[p] == '\f' || s[p] == '\v')) p++;
    return p;
}

std::vector<Color> load_pal(const std::string& path){
    std::string text = read_file(path);
    std::vector<std::string> lines;
    size_t p = 0;
    while (p < text.size()){
        size_t e = text.find('\n', p);
        std::string l = text.substr(p, e == std::string::npos ? std::string::npos : e - p);
        p = e == std::string::npos ? text.size() : e + 1;
        size_t b = skip_ws(l, 0), f = l.size();
        while (f > b && (l[f - 1] == ' ' || l[f - 1] == '\t' || l[f - 1] == '\r')) f--;
        if (f > b) lines.push_back(l.substr(b, f - b));
    }
    std::vector<Color> colors;
    for (size_t i = 3; i < lines.size(); i++){
        int r = 0, g = 0, b = 0;
        if (std::sscanf(lines[i].c_str(), "%d %d %d", &r, &g, &b) != 3){
            throw std::runtime_error("Bad palette line in " + path);
        }
        colors.emplace_back(r, g, b);
    }
    while (colors.size() < 16) colors.emplace_back(0, 0, 0);
    return colors;
}

void write_text(const std::string& path, const std::string& text){
    std::ofstream f(path, std::ios::binary);
    f << text;
    if (!f) throw std::runtime_error("Cannot write " + path);
}

}


//  ------------------------------------------------------------------ render.py

Renderer::Renderer(const Decomp& decomp)
    : d(decomp)
{}

//  The folder with tiles.png and palettes/: usually the metatiles' folder,
//  but some tilesets share the graphics of another one (Silph Co. uses the
//  Condominiums graphics).
std::string Renderer::gfx_folder(const std::string& symbol){
    std::string folder = d.tileset(symbol).folder;
    if (file_exists(join_path(join_path(d.root(), folder), "tiles.png"))){
        return folder;
    }
    if (!m_have_paths && d.ruby()){
        m_have_paths = true;
        m_gfx_paths = ruby_tileset_folders(d.root(), "gTilesetTiles_");
    }
    if (!m_have_paths){
        m_have_paths = true;
        std::string headers = read_file(join_path(d.root(), "src/data/tilesets/headers.h"));
        std::string graphics = read_file(join_path(d.root(), "src/data/tilesets/graphics.h"));
        //  const u32 (gTilesetTiles_\w+)\[\] = INCBIN_U32\("([^"]+)/tiles\.4bpp
        std::map<std::string, std::string> paths;
        const std::string lit = "const u32 gTilesetTiles_";
        for (size_t p = graphics.find(lit); p != std::string::npos; p = graphics.find(lit, p + 1)){
            size_t e = p + lit.size();
            size_t s = e;
            while (e < graphics.size() && word_char(graphics[e])) e++;
            if (e == s) continue;
            std::string name = graphics.substr(p + 10, e - p - 10);
            const std::string mid = "[] = INCBIN_U32(\"";
            if (graphics.compare(e, mid.size(), mid) != 0) continue;
            size_t q = e + mid.size();
            size_t quote = graphics.find('"', q);
            std::string inner = graphics.substr(q, quote == std::string::npos ? std::string::npos : quote - q);
            //  ([^"]+)/tiles\.4bpp: the last "/tiles.4bpp" inside the quotes.
            size_t t = inner.rfind("/tiles.4bpp");
            if (t == std::string::npos || t == 0) continue;
            paths[name] = inner.substr(0, t);
        }
        //  const struct Tileset (gTileset_\w+) =\s*\{.*?\.tiles = (gTilesetTiles_\w+)
        const std::string head = "const struct Tileset gTileset_";
        size_t p = 0;
        while ((p = headers.find(head, p)) != std::string::npos){
            size_t e = p + head.size();
            size_t s = e;
            while (e < headers.size() && word_char(headers[e])) e++;
            if (e == s || headers.compare(e, 2, " =") != 0){
                p++;
                continue;
            }
            std::string name = headers.substr(p + 21, e - p - 21);
            size_t b = skip_ws(headers, e + 2);
            const std::string tiles = ".tiles = gTilesetTiles_";
            size_t t = b < headers.size() && headers[b] == '{' ? headers.find(tiles, b + 1) : std::string::npos;
            size_t w = t == std::string::npos ? t : t + tiles.size();
            while (w != std::string::npos && w < headers.size() && word_char(headers[w])) w++;
            if (t == std::string::npos || w == t + tiles.size()){
                p++;
                continue;
            }
            std::string v = headers.substr(t + 9, w - t - 9);
            auto it = paths.find(v);
            if (it != paths.end()) m_gfx_paths[name] = it->second;
            p = w;
        }
    }
    auto it = m_gfx_paths.find(symbol);
    return it == m_gfx_paths.end() ? folder : it->second;
}

const Renderer::Gfx& Renderer::gfx(const std::string& symbol){
    auto it = m_gfx.find(symbol);
    if (it != m_gfx.end()) return *it->second;
    std::string base = join_path(d.root(), gfx_folder(symbol));
    auto g = std::make_unique<Gfx>();
    g->tiles = read_indexed_png(join_path(base, "tiles.png"));
    for (int i = 0; i < 16; i++){
        char name[16];
        std::snprintf(name, sizeof(name), "%02d.pal", i);
        std::string path = join_path(join_path(base, "palettes"), name);
        g->palettes.push_back(file_exists(path) ? load_pal(path) : std::vector<Color>(16, Color(255, 0, 255)));
    }
    const Gfx& ref = *g;
    m_gfx[symbol] = std::move(g);
    return ref;
}

const Image& Renderer::metatile_image(const Layout& layout, int metatile){
    auto key = std::make_tuple(layout.primary, layout.secondary, metatile);
    auto it = m_metatiles.find(key);
    if (it != m_metatiles.end()) return it->second;
    //  include/fieldmap.h of each game.
    const int NUM_METATILES_IN_PRIMARY = d.emerald() ? 512 : 640;
    const int NUM_TILES_IN_PRIMARY = d.emerald() ? 512 : 640;
    const int NUM_PALS_IN_PRIMARY = d.emerald() ? 6 : 7;
    const Tileset& prim = d.tileset(layout.primary);
    const Tileset& sec = d.tileset(layout.secondary);
    const Gfx& gprim = gfx(layout.primary);
    const Gfx& gsec = gfx(layout.secondary);
    const std::vector<uint16_t>& all = metatile < NUM_METATILES_IN_PRIMARY ? prim.metatiles : sec.metatiles;
    size_t first = (size_t)(metatile < NUM_METATILES_IN_PRIMARY ? metatile : metatile - NUM_METATILES_IN_PRIMARY) * 8;
    Image img(16, 16, Color(0, 0, 0));
    if (first + 8 <= all.size()){
        for (int layer = 0; layer < 2; layer++){
            for (int k = 0; k < 4; k++){
                int e = all[first + (size_t)(layer * 4 + k)];
                int tile = e & 0x3FF;
                bool hflip = (e >> 10) & 1;
                bool vflip = (e >> 11) & 1;
                int pal = (e >> 12) & 0xF;
                const Gfx& g = tile < NUM_TILES_IN_PRIMARY ? gprim : gsec;
                int t = tile < NUM_TILES_IN_PRIMARY ? tile : tile - NUM_TILES_IN_PRIMARY;
                if (t >= g.tile_count()) continue;
                const std::vector<Color>& palette = (pal < NUM_PALS_IN_PRIMARY ? gprim : gsec).palettes[(size_t)pal];
                int ox = (k % 2) * 8, oy = (k / 2) * 8;
                for (int yy = 0; yy < 8; yy++){
                    for (int xx = 0; xx < 8; xx++){
                        int ci = g.index(t, hflip ? 7 - xx : xx, vflip ? 7 - yy : yy);
                        if (ci == 0 && layer == 1) continue;
                        img.set(ox + xx, oy + yy, palette[(size_t)ci]);
                    }
                }
            }
        }
    }
    return m_metatiles.emplace(key, std::move(img)).first->second;
}

Image Renderer::render_map(const MapData& m, int scale){
    Image img(m.width * 16, m.height * 16);
    for (int y = 0; y < m.height; y++){
        for (int x = 0; x < m.width; x++){
            int block = m.layout->blocks[(size_t)y * m.width + x];
            img.paste(metatile_image(*m.layout, block & 0x3FF), x * 16, y * 16);
        }
    }
    return scale != 1 ? img.scaled(scale) : img;
}


//  ------------------------------------------------- generate.py's pictures

LegImages render_images(
    const Decomp& decomp, const std::vector<VariantStory>& results, const std::string& out_dir
){
    Renderer r(decomp);
    LegImages images;
    std::filesystem::create_directories(join_path(out_dir, "images"));
    std::set<std::string> seen;
    std::map<std::string, Image> base_cache;
    const Color red(255, 0, 0), white(255, 255, 255);
    for (const VariantStory& vs : results){
        for (const Leg& leg : vs.legs){
            //  leg_signature(): start, runs, push, face, end.
            std::string sig = leg.start.map + "," + std::to_string(leg.start.x) + "," + std::to_string(leg.start.y) + "|";
            for (const StoryRunData& run : leg.runs){
                sig += std::to_string(run.dir) + "," + std::to_string(run.count) + "," + std::to_string((int)run.kind) + ";";
            }
            sig += "|" + std::to_string(leg.push) + "|" + std::to_string(leg.face) + "|" + leg.end;
            if (vs.variant != "BULBASAUR" && seen.count(sig)) continue;
            seen.insert(sig);
            std::vector<std::pair<std::string, std::vector<std::pair<int, int>>>> per_map;
            for (const Point& p : leg.points){
                if (per_map.empty() || per_map.back().first != std::get<0>(p)){
                    per_map.emplace_back(std::get<0>(p), std::vector<std::pair<int, int>>());
                }
                per_map.back().second.emplace_back(std::get<1>(p), std::get<2>(p));
            }
            std::vector<std::string> files;
            for (size_t i = 0; i < per_map.size(); i++){
                const MapData& m = decomp.map(per_map[i].first);
                auto bc = base_cache.find(m.id);
                if (bc == base_cache.end()){
                    bc = base_cache.emplace(m.id, r.render_map(m, 2)).first;
                }
                Image img = bc->second;
                std::vector<std::pair<int, int>> ps;
                for (const auto& xy : per_map[i].second){
                    ps.emplace_back(xy.first * 32 + 16, xy.second * 32 + 16);
                }
                if (ps.size() >= 2) img.line(ps, red, 4);
                if (!ps.empty()){
                    int x0 = ps[0].first, y0 = ps[0].second;
                    img.ellipse(x0 - 6, y0 - 6, x0 + 6, y0 + 6, &white, &red, 2);
                    int x1 = ps.back().first, y1 = ps.back().second;
                    img.rectangle(x1 - 6, y1 - 6, x1 + 6, y1 + 6, &red);
                }
                char id[16];
                std::snprintf(id, sizeof(id), "%d", leg.id);
                std::string title = vs.variant + " " + id + " " + leg.name + " - " + m.name;
                Image full(img.width(), img.height() + 18);
                full.fill(0, 0, img.width(), 18, Color(20, 20, 20));
                full.text(4, 3, title, white);
                full.paste(img, 0, 18);
                char num[16];
                std::snprintf(num, sizeof(num), "%04d", leg.id);
                std::string fname = vs.variant + "_" + num + "_" + m.name + "_" + std::to_string(i) + ".png";
                full.save(join_path(join_path(out_dir, "images"), fname));
                files.push_back(fname);
            }
            images[{vs.variant, leg.id}] = files;
        }
    }
    return images;
}


//  ---------------------------------------------------------- start_positions.py

namespace{

//  The pictures are drawn as a plan, not with the game's graphics: the
//  tiles, people and the player of the game are Nintendo's / Game Freak's
//  art. Each tile is drawn from what the game data says about it (blocked,
//  water, grass, ledge, door), people as dots and the player as an arrow.
const Color FLOOR(234, 228, 210);
const Color GRID(214, 207, 186);
const Color WALL(92, 94, 104);
const Color OUTSIDE(52, 54, 62);
const Color WATER(88, 150, 222);
const Color WATERFALL(52, 102, 186);
const Color GRASS(122, 188, 98);
const Color GRASS_DARK(84, 146, 66);
const Color LEDGE(150, 104, 58);
const Color DOOR(236, 150, 54);
const Color PERSON(70, 84, 150);
const Color PLAYER(220, 40, 40);
constexpr int COLS = 15, ROWS = 11;     //  About one Switch/GBA screen around the player.

//  re.sub(r"(?<=[a-z])(?=[A-Z0-9])|(?<=[A-Z])(?=[A-Z][a-z])", " ", part) for each "_" part.
std::string readable(const std::string& name){
    std::string out;
    size_t p = 0;
    bool first = true;
    while (true){
        size_t e = name.find('_', p);
        std::string part = name.substr(p, e == std::string::npos ? std::string::npos : e - p);
        if (!first) out += " ";
        first = false;
        auto lower = [](char c){ return c >= 'a' && c <= 'z'; };
        auto upper = [](char c){ return c >= 'A' && c <= 'Z'; };
        for (size_t i = 0; i < part.size(); i++){
            if (i > 0){
                char a = part[i - 1], b = part[i];
                bool split = (lower(a) && (upper(b) || (b >= '0' && b <= '9')))
                    || (upper(a) && upper(b) && i + 1 < part.size() && lower(part[i + 1]));
                if (split) out += ' ';
            }
            out += part[i];
        }
        if (e == std::string::npos) break;
        p = e + 1;
    }
    return out;
}

//  Python's repr() of a JSON value (a list of the story).
std::string py_repr(const Json& j){
    if (j.is_null()) return "None";
    if (j.is_bool()) return j.as_bool() ? "True" : "False";
    if (j.is_int()) return std::to_string(j.as_int());
    if (j.is_float()) return python_float_repr(j.as_double());
    if (j.is_string()){
        const std::string& s = j.as_string();
        bool single = s.find('\'') != std::string::npos && s.find('"') == std::string::npos;
        char q = single ? '"' : '\'';
        std::string out(1, q);
        for (char c : s){
            if (c == '\\' || c == q) out += '\\';
            out += c;
        }
        return out + q;
    }
    if (j.is_array()){
        std::string out = "[";
        for (size_t i = 0; i < j.items().size(); i++){
            if (i) out += ", ";
            out += py_repr(j.items()[i]);
        }
        return out + "]";
    }
    std::string out = "{";
    bool firstm = true;
    for (const auto& m : j.members()){
        if (!firstm) out += ", ";
        firstm = false;
        out += py_repr(Json(m.first)) + ": " + py_repr(m.second);
    }
    return out + "}";
}

class StartPositions{
public:
    explicit StartPositions(const Decomp& decomp) : d(decomp) {}

    std::string kind(const Layout& layout, int block) const{
        int metatile = block & 0x3FF;
        int collision = (block >> 10) & 0x3;
        uint32_t attrs = d.metatile_attributes(layout, metatile);
        std::string behavior = d.behaviors().name((int)(attrs & 0x1FF));
        int terrain = (attrs >> 9) & 0x1F;
        int encounter = (attrs >> 24) & 0x7;
        auto has = [&](const char* w){ return behavior.find(w) != std::string::npos; };
        if (terrain == 3 || has("WATERFALL")) return "waterfall";
        if (terrain == 2 || has("WATER") || has("POND") || has("OCEAN") || has("DEEP") || has("CURRENT") || has("PUDDLE")){
            return "water";
        }
        if (collision) return "wall";
        if (has("DOOR") || has("WARP") || has("STAIRS") || has("LADDER") || has("ESCALATOR")) return "door";
        for (const char* side : {"NORTH", "SOUTH", "EAST", "WEST"}){
            if (behavior.rfind("MB_JUMP_", 0) == 0 && has(side)){
                std::string s = side;
                for (char& c : s) c = (char)(c - 'A' + 'a');
                return "ledge_" + s;
            }
        }
        if (terrain == 1 || has("GRASS") || encounter == 1) return "grass";
        return "floor";
    }

    //  A 16x16 picture of one kind of tile.
    const Image& plan_tile(const std::string& k){
        auto it = m_tiles.find(k);
        if (it != m_tiles.end()) return it->second;
        Image img(16, 16, FLOOR);
        if (k == "outside"){
            img.fill(0, 0, 16, 16, OUTSIDE);
        }else if (k == "wall"){
            img.fill(0, 0, 16, 16, WALL);
        }else if (k == "water" || k == "waterfall"){
            img.fill(0, 0, 16, 16, k == "water" ? WATER : WATERFALL);
            for (int y : {4, 11}){
                img.line({{2, y}, {5, y - 1}, {8, y}, {11, y - 1}, {14, y}}, Color(170, 206, 245));
            }
        }else if (k == "grass"){
            img.fill(0, 0, 16, 16, GRASS);
            for (auto xy : {std::make_pair(3, 6), std::make_pair(9, 4), std::make_pair(6, 12), std::make_pair(12, 11)}){
                int x = xy.first, y = xy.second;
                img.line({{x - 1, y}, {x, y - 3}, {x + 1, y}}, GRASS_DARK);
            }
        }else if (k == "door"){
            img.fill(2, 2, 14, 14, DOOR);
        }else{
            img.rectangle(0, 0, 15, 15, nullptr, &GRID);
            if (k.rfind("ledge_", 0) == 0){
                std::string side = k.substr(6);
                if (side == "south") img.fill(0, 12, 16, 16, LEDGE);
                else if (side == "north") img.fill(0, 0, 16, 4, LEDGE);
                else if (side == "east") img.fill(12, 0, 16, 16, LEDGE);
                else img.fill(0, 0, 4, 16, LEDGE);
            }
        }
        return m_tiles.emplace(k, std::move(img)).first->second;
    }

    //  The plan of tile (x, y) of map m, also outside it (connected maps, else outside).
    const Image& tile_image(const MapData& m, int x, int y){
        if (m.in_bounds(x, y)){
            return plan_tile(kind(*m.layout, m.layout->blocks[(size_t)y * m.width + x]));
        }
        for (const Connection& c : m.connections){
            if (c.direction == NO_DIR) continue;
            const MapData* n = d.find(c.map);
            if (n == nullptr) continue;
            int o = c.offset;
            int ox, oy;
            if (c.direction == UP){
                ox = o;
                oy = -n->height;
            }else if (c.direction == DOWN){
                ox = o;
                oy = m.height;
            }else if (c.direction == LEFT){
                ox = -n->width;
                oy = o;
            }else{
                ox = m.width;
                oy = o;
            }
            if (n->in_bounds(x - ox, y - oy)){
                return plan_tile(kind(*n->layout, n->layout->blocks[(size_t)(y - oy) * n->width + (x - ox)]));
            }
        }
        return plan_tile("outside");
    }

    static void arrow(Image& img, double x0, double y0, double x1, double y1, const std::string& facing,
                      const Color* fill, const Color* outline){
        double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
        std::vector<std::pair<double, double>> pts;
        if (facing == "down") pts = {{x0, y0}, {x1, y0}, {cx, y1}};
        else if (facing == "up") pts = {{x0, y1}, {x1, y1}, {cx, y0}};
        else if (facing == "left") pts = {{x1, y0}, {x1, y1}, {x0, cy}};
        else pts = {{x0, y0}, {x0, y1}, {x1, cy}};
        //  Pillow takes the points as pixel positions; the fill covers the
        //  pixels whose centers are inside.
        for (auto& p : pts){
            p.first += 0.5;
            p.second += 0.5;
        }
        img.polygon(pts, fill, nullptr);
        if (outline){
            std::vector<std::pair<double, double>> raw = pts;
            for (auto& p : raw){
                p.first -= 0.5;
                p.second -= 0.5;
            }
            img.polygon(raw, nullptr, outline);
        }
    }

    void picture(const std::string& map_id, int x, int y, const std::string& facing,
                 const std::string& path, const std::string& title){
        const MapData& m = d.map(map_id);
        int x0 = x - COLS / 2, y0 = y - ROWS / 2;
        Image img(COLS * 16, ROWS * 16, Color(0, 0, 0, 255));
        for (int j = 0; j < ROWS; j++){
            for (int i = 0; i < COLS; i++){
                img.paste(tile_image(m, x0 + i, y0 + j), i * 16, j * 16);
            }
        }
        //  People that are always there (no flag): nurse, clerks, ...
        const Color white(255, 255, 255);
        if (m.objects.is_array()){
            for (const Json& o : m.objects.items()){
                const Json* flag = o.get("flag");
                std::string fs = flag == nullptr ? "0" : flag->is_string() ? flag->as_string() : py_repr(*flag);
                const Json* type = o.get("type");
                if (fs != "0" || (type != nullptr && type->as_string() != "object")) continue;
                int ox = (int)json_int(*o.get("x")), oy = (int)json_int(*o.get("y"));
                if (!(x0 - 1 <= ox && ox <= x0 + COLS && y0 - 1 <= oy && oy <= y0 + ROWS)) continue;
                const Json* mvj = o.get("movement_type");
                std::string mv = mvj && mvj->is_string() ? mvj->as_string() : "";
                std::string f = "down";
                for (const char* k : {"UP", "LEFT", "RIGHT"}){
                    std::string end = std::string("FACE_") + k;
                    if (mv.size() >= end.size() && mv.compare(mv.size() - end.size(), end.size(), end) == 0){
                        f = k;
                        for (char& c : f) c = (char)(c - 'A' + 'a');
                    }
                }
                int px = (ox - x0) * 16, py = (oy - y0) * 16;
                img.ellipse(px + 2, py + 2, px + 13, py + 13, &PERSON, &white);
                arrow(img, px + 5, py + 5, px + 10, py + 10, f, &white, nullptr);
            }
        }
        //  The tile to stand on and the player on it.
        int tx = (x - x0) * 16, ty = (y - y0) * 16;
        Image over(img.width(), img.height(), Color(0, 0, 0, 0));
        Color tint(255, 0, 0, 90);
        over.rectangle(tx, ty, tx + 15, ty + 15, &tint);
        img.alpha_composite(over);
        arrow(img, tx + 3, ty + 3, tx + 12, ty + 12, facing.empty() ? "down" : facing, &PLAYER, &white);
        img.rectangle(tx - 1, ty - 1, tx + 16, ty + 16, nullptr, &PLAYER, 2);
        img = img.scaled(2);
        Image full(img.width(), img.height() + 20);
        full.fill(0, 0, img.width(), 20, Color(20, 20, 20));
        full.text(6, 4, title, white);
        full.paste(img, 0, 20);
        full.save(path);
    }

private:
    static int64_t json_int(const Json& j){
        return j.is_string() ? std::stoll(j.as_string()) : j.as_int();
    }

    const Decomp& d;
    std::map<std::string, Image> m_tiles;
};

std::string facing_of(const Json& pos){
    if (pos.items().size() > 3 && pos.items()[3].is_string()) return pos.items()[3].as_string();
    return "";
}
const char* FACING_EN(const std::string& f){
    if (f == "up") return "up";
    if (f == "down") return "down";
    if (f == "left") return "left";
    if (f == "right") return "right";
    return "-";
}
std::string json_s(const Json* j){
    if (j == nullptr) return "";
    return j->is_string() ? j->as_string() : py_repr(*j);
}
bool same3(const Json& a, const Json& b){
    for (size_t i = 0; i < 3; i++){
        bool ha = i < a.items().size(), hb = i < b.items().size();
        if (ha != hb) return false;
        if (ha && a.items()[i] != b.items()[i]) return false;
    }
    return true;
}

}

int start_positions_main(const std::vector<std::string>& argv){
    std::vector<std::string> args = argv;
    std::string images_url = "images/";
    auto k = std::find(args.begin(), args.end(), "--images-url");
    if (k != args.end() && k + 1 != args.end()){
        std::string u = *(k + 1);
        while (!u.empty() && u.back() == '/') u.pop_back();
        images_url = u + "/";
        args.erase(k, k + 2);
    }
    if (args.size() < 3){
        std::fprintf(stderr, "Usage: frlg_storygen start-positions <story.json> <pokefirered> <guide_dir> [CHARMANDER|BULBASAUR|SQUIRTLE] [--images-url URL]\n");
        return 2;
    }
    std::string story_path = args[0], decomp_root = args[1], out_dir = args[2];
    std::string variant = args.size() > 3 ? args[3] : "CHARMANDER";

    Decomp d(decomp_root);
    Json story = Json::parse(read_file(story_path));
    const Json& data = *story.get(variant);
    const auto& segs = data.get("segments")->items();
    std::map<int64_t, const Json*> legs;
    for (const Json& l : data.get("legs")->items()){
        legs[l.get("id")->as_int()] = &l;
    }
    std::filesystem::create_directories(join_path(out_dir, "images"));
    StartPositions sp(d);

    auto first_walk_start = [&](const std::vector<Json>& steps, size_t from) -> const Json*{
        for (size_t i = from; i < steps.size(); i++){
            const std::string& t = steps[i].get("type")->as_string();
            if (t == "WALK") return legs.at(steps[i].get("leg")->as_int())->get("start");
            if (t == "GRIND" || t == "RAISE") return nullptr;
        }
        return nullptr;
    };
    auto next_label = [&](const std::vector<Json>& steps, size_t k2) -> std::string{
        if (k2 >= steps.size()) return "";
        return steps[k2].get("type")->as_string() + ": " + json_s(steps[k2].get("label"));
    };

    struct PointRow{ size_t seg; size_t step; const Json* pos; std::string why; };
    std::vector<PointRow> points;
    std::vector<std::string> problems;
    std::map<size_t, std::string> start_saved = {{0, "new"}};
    for (size_t si = 0; si < segs.size(); si++){
        const Json& seg = segs[si];
        const auto& steps = seg.get("steps")->items();
        points.push_back(PointRow{si, 1, seg.get("start"), "start"});
        for (size_t i = 0; i < steps.size(); i++){
            const Json& st = steps[i];
            const std::string& t = st.get("type")->as_string();
            const Json* at = st.get("at");
            std::vector<std::pair<size_t, std::string>> resume;
            if (t == "SAVE"){
                resume = {{i + 1, "save"}};
            }else if (t == "HEAL"){
                if (i + 1 < steps.size() && steps[i + 1].get("type")->as_string() == "SAVE") continue;
                resume = {{i + 1, "heal"}};
            }else if (t == "GRIND" || t == "RAISE"){
                resume = {{i, "grind"}, {i + 1, "grind_done"}};
            }else if (t == "PACE"){
                //  Saves in the middle of its walk (and one at its end).
                resume = {{i, "pace"}, {i + 1, "pace_done"}};
            }else if (t == "TEAM" && st.get("p0") != nullptr && st.get("p0")->is_int() && st.get("p0")->as_int() == 1){
                resume = {{i + 1, "team"}};
            }else{
                continue;
            }
            if (at == nullptr || at->is_null()){
                problems.push_back(seg.get("id")->as_string() + " step " + std::to_string(i + 1) + " " + t + ": no position");
                continue;
            }
            for (const auto& r : resume){
                size_t resume_at = r.first;
                if (resume_at >= steps.size()){
                    //  The next segment starts here.
                    if (si + 1 < segs.size()){
                        start_saved.emplace(si + 1, r.second);
                        const Json& nxt = *segs[si + 1].get("start");
                        if (!same3(nxt, *at)){
                            problems.push_back(seg.get("id")->as_string() + " end save at " + py_repr(*at) + ", but "
                                + segs[si + 1].get("id")->as_string() + " starts at " + py_repr(nxt));
                        }
                    }
                    continue;
                }
                const Json* w = first_walk_start(steps, resume_at);
                if (w != nullptr && !same3(*w, *at)){
                    problems.push_back(seg.get("id")->as_string() + " step " + std::to_string(resume_at + 1) + ": at "
                        + py_repr(*at) + ", first walk starts at " + py_repr(*w));
                }
                points.push_back(PointRow{si, resume_at + 1, at, r.second});
            }
        }
    }

    //  One entry per (segment, step).
    std::set<std::pair<size_t, size_t>> seen;
    std::vector<PointRow> uniq;
    for (PointRow p : points){
        if (p.why == "start"){
            auto how = start_saved.find(p.seg);
            std::string h = how == start_saved.end() ? "" : how->second;
            p.why = h == "new" ? "start_new" : h == "save" ? "start_save" : h == "heal" ? "start_heal" : "start_nosave";
        }
        if (!seen.insert({p.seg, p.step}).second) continue;
        uniq.push_back(p);
    }
    std::stable_sort(uniq.begin(), uniq.end(), [](const PointRow& a, const PointRow& b){
        return std::make_pair(a.seg, a.step) < std::make_pair(b.seg, b.step);
    });

    const std::map<std::string, std::string> WHY_EN = {
        {"start_new", "Start of the story (the new game saves here)"},
        {"start_save", "Start of the segment (the segment before saves here)"},
        {"start_heal", "Start of the segment (the segment before heals and saves here)"},
        {"start_nosave", "Start of the segment. *No save here*: the segment before goes on into this one"},
        {"save", "After a save"},
        {"heal", "After healing (with \"Save after healing\" on)"},
        {"grind", "Training: the party fainted or healed here (this step again)"},
        {"grind_done", "Training done: at the nurse"},
        {"team", "After putting the party back in order"},
        {"pace", "Pacing up and down (eggs, friendship): saved on the way (this step again)"},
        {"pace_done", "Pacing done"},
    };

    using Key = std::tuple<std::string, int64_t, int64_t, std::string>;
    auto key_of = [](const Json& pos){
        return Key(pos.items()[0].as_string(), pos.items()[1].as_int(), pos.items()[2].as_int(), facing_of(pos));
    };
    std::map<Key, std::string> images;
    for (const PointRow& p : uniq){
        Key k2 = key_of(*p.pos);
        if (images.count(k2)) continue;
        const MapData& m = d.map(std::get<0>(k2));
        std::string f = std::get<3>(k2);
        std::string name = m.name + "_" + std::to_string(std::get<1>(k2)) + "_" + std::to_string(std::get<2>(k2)) + "_"
            + (f.empty() ? "none" : f) + ".png";
        sp.picture(std::get<0>(k2), (int)std::get<1>(k2), (int)std::get<2>(k2), f,
            join_path(join_path(out_dir, "images"), name),
            readable(m.name) + " (" + std::to_string(std::get<1>(k2)) + ", " + std::to_string(std::get<2>(k2))
            + "), facing " + FACING_EN(f));
        images[k2] = name;
    }

    std::string cap = variant;
    for (size_t i = 0; i < cap.size(); i++){
        char& c = cap[i];
        if (i == 0 && c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (i > 0 && c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    }
    std::vector<std::string> L;
    L.push_back("# Start positions (" + cap + ")");
    L.push_back("");
    //  The steps of a segment are not the same for each starter: a guide each.
    auto file_of = [](const std::string& starter){
        return starter == "CHARMANDER" ? std::string("START-POSITIONS.md") : "START-POSITIONS-" + starter + ".md";
    };
    {
        std::string others;
        for (const char* starter : {"BULBASAUR", "CHARMANDER", "SQUIRTLE"}){
            if (variant == starter) continue;
            std::string name = starter;
            for (size_t i = 1; i < name.size(); i++) name[i] = (char)(name[i] - 'A' + 'a');
            others += (others.empty() ? "[" : " or [") + name + "](" + file_of(starter) + ")";
        }
        L.push_back("The step numbers are those of a game that began with " + cap + ". Another starter: " + others + ".");
        L.push_back("");
    }
    L.push_back("Where the player must stand (and face) for every **Start at segment** and **Start at step** "
        "the program can begin from: the start of each segment and every step it can go on from "
        "after a save (the log says it: `Saved. To go on from this save later: start at segment X, step N.`).");
    L.push_back("");
    L.push_back("- Save the game **standing on the red tile, facing the way the player faces in the picture**, then "
        "set *Start at segment* and *Start at step* to the values in the table and press Start. When the program "
        "then says that it last saved somewhere else, set both again and press Start once more.");
    L.push_back("- The coordinates are the map's tile coordinates of the game data (x to the right, y down, "
        "from the top left corner of the map); the picture is the easier way to find the tile.");
    L.push_back("- Steps after healing are only save points with **Save after healing** on (the default).");
    L.push_back("- Segment starts marked *No save here* are not places the program stops at: the game cannot always be "
        "saved there by hand (a scene goes on), so start from the last save before it instead.");
    L.push_back("- The pictures are a plan of the map, drawn from the game data (not the game's own graphics): "
        "light = floor, gray = blocked, green = grass or cave floor with wild Pok\xC3\xA9mon, blue = water, brown bar = ledge, orange = door or stairs, "
        "dark = outside the map. Blue dots are the people that are always there (people that come and go "
        "with the story are not drawn); the red arrow is the player and the way it faces.");
    L.push_back("");
    L.push_back("## Segments");
    L.push_back("");
    for (const Json& seg : segs){
        std::string id = seg.get("id")->as_string();
        std::string low = id;
        for (char& c : low){
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        }
        L.push_back("- [" + id + "](#" + low + ") \xE2\x80\x94 " + json_s(seg.get("title")));
    }
    L.push_back("");
    bool have_cur = false;
    size_t cur = 0;
    for (const PointRow& p : uniq){
        const Json& seg = segs[p.seg];
        if (have_cur && cur == p.seg) continue;
        have_cur = true;
        cur = p.seg;
        L.push_back("## " + seg.get("id")->as_string());
        L.push_back("");
        std::string title = json_s(seg.get("title"));
        if (seg.get("title") != nullptr && seg.get("title")->truthy()){
            L.push_back("*" + title + "*");
            L.push_back("");
        }
        L.push_back("| Start at step | Place | Tile (x, y) | Facing | Why | Next step |");
        L.push_back("|---|---|---|---|---|---|");
        std::vector<const PointRow*> rows;
        for (const PointRow& q : uniq){
            if (q.seg == p.seg) rows.push_back(&q);
        }
        const auto& steps = seg.get("steps")->items();
        for (const PointRow* r : rows){
            const auto& ps = r->pos->items();
            std::string label = next_label(steps, r->step - 1);
            std::replace(label.begin(), label.end(), '|', '/');
            L.push_back("| **" + std::to_string(r->step) + "** | " + readable(d.map(ps[0].as_string()).name) + " | ("
                + std::to_string(ps[1].as_int()) + ", " + std::to_string(ps[2].as_int()) + ") | "
                + FACING_EN(facing_of(*r->pos)) + " | " + WHY_EN.at(r->why) + " | " + label + " |");
        }
        L.push_back("");
        std::set<Key> shown;
        for (const PointRow* r : rows){
            Key k2 = key_of(*r->pos);
            std::string steps_here;
            for (const PointRow* q : rows){
                if (key_of(*q->pos) == k2){
                    steps_here += (steps_here.empty() ? "" : ", ") + std::to_string(q->step);
                }
            }
            if (!shown.insert(k2).second) continue;
            const auto& ps = r->pos->items();
            L.push_back("**Step " + steps_here + ":** " + readable(d.map(ps[0].as_string()).name) + " ("
                + std::to_string(ps[1].as_int()) + ", " + std::to_string(ps[2].as_int()) + "), facing "
                + FACING_EN(std::get<3>(k2)));
            L.push_back("");
            L.push_back("![" + seg.get("id")->as_string() + " step " + steps_here + "](" + images_url + images.at(k2) + ")");
            L.push_back("");
        }
    }
    std::string md;
    for (size_t i = 0; i < L.size(); i++){
        md += (i ? "\n" : "") + L[i];
    }
    write_text(join_path(out_dir, file_of(variant)), md + "\n");
    std::printf("%d start points, %d pictures\n", (int)uniq.size(), (int)images.size());
    for (const auto& pr : problems){
        std::printf("CHECK: %s\n", pr.c_str());
    }
    return 0;
}


}
}
