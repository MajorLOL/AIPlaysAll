/*  Outbreak Reader
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Find the mass outbreaks on the map and read which Pokemon they are.
 */

#ifndef PokemonAutomation_PokemonSV_OutbreakReader_H
#define PokemonAutomation_PokemonSV_OutbreakReader_H

#include <stdint.h>
#include <memory>
#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


//  How far the map is zoomed in: 0 is the whole region, 3 is the closest.
//  Returns -1 if the zoom bar in the corner of the map is not visible.
int read_map_zoom_level(const ImageViewRGB32& screen);


//  The Pokemon that this can find: the Pokedex of Paldea, in its order, without
//  Koraidon, Miraidon and Palafin. Not all of them have mass outbreaks. For those that do:
//  https://bulbapedia.bulbagarden.net/wiki/List_of_mass_outbreaks_in_Paldea
const std::vector<std::string>& OUTBREAK_SPECIES();

//  The species of a sprite of ALL_POKEMON_SPRITES(). Most forms have a sprite
//  of their own: "tauros-paldean-aqua-breed" is "tauros".
//  Returns an empty string if there is no such species.
std::string species_of_sprite(const std::string& sprite_slug);


struct OutbreakIcon{
    ImageFloatBox box;          //  On the screen.
    std::string species;        //  Slug of the species.
    std::string sprite;         //  Slug of the sprite. This one tells the form too.
    double score = 0;           //  How well it matches. 1.0 is a perfect match.
};


//  Reads the icons of Pokemon on the map.
//
//  At zoom level 1 each of them is a mass outbreak. If the map is zoomed in
//  further, the wild Pokemon near the player are on it too, and they look the
//  same. There was no picture of zoom level 0 to look at.
//
//  A mass outbreak of a Pokemon that is not in your Pokedex yet has a question
//  mark instead. This does not find those.
//
//  This holds the icon of every Pokemon in the sizes in which the map shows
//  them. Make it once and keep it as long as you need it.
class OutbreakReader{
public:
    ~OutbreakReader();
    OutbreakReader();

    std::vector<OutbreakIcon> read(const ImageViewRGB32& screen) const;

    //  The part of the screen in which it looks.
    static const ImageFloatBox& area();

private:
    struct Data;
    std::unique_ptr<const Data> m_data;
};


//  How much of the map is land at each side of what is visible of it, from 0
//  (only sea) to 1. Paldea is one piece of land, so there is nothing to find
//  further that way if there is only sea.
struct MapSides{
    static constexpr double MIN_LAND = 0.01;

    double left = 0;
    double right = 0;
    double top = 0;
    double bottom = 0;
};
MapSides read_land_at_map_sides(const ImageViewRGB32& screen);

//  How far the cursor moved over the map between two pictures of it, in pixels
//  of a 1080p screen. Right and down are positive. The pictures must have the
//  same zoom level, and a good part of the map must be visible on both.
//  It can be much further than expected: up to about 800 pixels to one side and
//  400 up or down.
//  Returns false if it cannot be seen.
bool measure_map_move(
    const ImageViewRGB32& before, const ImageViewRGB32& after,
    double expected_x, double expected_y,
    double& move_x, double& move_y
);

//  Places on the map that become more and less red, in pictures of a map that
//  does not move. The icon of a mass outbreak has a pulsing red glow behind it.
//  This also finds the ones of which the icon is not known yet.
std::vector<ImageFloatBox> find_pulsing_places(const std::vector<ImageViewRGB32>& frames);


void add_tests_OutbreakReader(UnitTestDatabase& database);


}
}
}
#endif
