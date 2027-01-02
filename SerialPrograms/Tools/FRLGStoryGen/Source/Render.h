/*  FRLG Story Generator: map pictures
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  The C++ form of render.py (FireRed maps drawn from the decomp's own
 *  graphics, to check the routes by eye), of generate.py's pictures of the
 *  legs, and of start_positions.py (the guide of start positions, drawn as
 *  a plan from the game data, not with the game's graphics).
 *
 */

#ifndef PokemonAutomation_FRLGStoryGen_Render_H
#define PokemonAutomation_FRLGStoryGen_Render_H

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "Decomp.h"
#include "Generate.h"
#include "Image.h"

namespace PokemonAutomation{
namespace FRLGStoryGen{

class Renderer{
public:
    explicit Renderer(const Decomp& decomp);
    Image render_map(const MapData& m, int scale = 2);
    const Image& metatile_image(const Layout& layout, int metatile);

private:
    struct Gfx{
        IndexedPng tiles;
        std::vector<std::vector<Color>> palettes;
        int tile_count() const{ return (tiles.width / 8) * (tiles.height / 8); }
        int index(int tile, int px, int py) const{
            int w = tiles.width / 8;
            return tiles.at((tile % w) * 8 + px, (tile / w) * 8 + py) & 0xF;
        }
    };
    std::string gfx_folder(const std::string& symbol);
    const Gfx& gfx(const std::string& symbol);

    const Decomp& d;
    std::map<std::string, std::unique_ptr<Gfx>> m_gfx;
    std::map<std::tuple<std::string, std::string, int>, Image> m_metatiles;
    bool m_have_paths = false;
    std::map<std::string, std::string> m_gfx_paths;
};

//  generate.py's render_images(): every leg on its maps, a file per map
//  (the other starters only for legs BULBASAUR does not have). Returns the
//  files of each (variant, leg id).
LegImages render_images(
    const Decomp& decomp, const std::vector<VariantStory>& results, const std::string& out_dir
);

//  frlg_storygen gen-maps: PokemonFRLG_AutoStoryMapsData.h, how bright each
//  quarter of each tile of each map is (AutoStoryPlace looks with it where the
//  player stands). "summary": a line for the console.
//  With Game::EMERALD: PokemonRSE_AutoStoryMapsData.h, of pret/pokeemerald.
//  "story_json" not empty: only the maps that story goes over, and the ones
//  that join on to them.
//  With Game::RUBY: PokemonRSE_AutoStoryMapsDataRS.h, of pret/pokeruby;
//  "places": PokemonRSE_LevelTrainerMapsDataRS.h.
//  "only" not empty: only those maps, for a program of its own with the name
//  "program" (PokemonRSE_<program>MapsData.h, of Ruby ...MapsDataRS.h).
std::string maps_header(
    const std::string& decomp_root, std::string& summary,
    Game game = Game::FRLG, const std::string& story_json = "", bool places = false,
    const std::set<std::string>& only = {}, const std::string& program = ""
);

//  start_positions.py: frlg_storygen start-positions <story.json> <pokefirered> <guide_dir>
//  [CHARMANDER] [--images-url URL]
int start_positions_main(const std::vector<std::string>& args);


}
}
#endif
