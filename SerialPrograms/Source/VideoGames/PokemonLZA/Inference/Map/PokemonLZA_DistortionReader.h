/*  PokemonLZA - Distortion reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  What the full map (Plus) tells a player of Mega Dimension: where the
 *  distortions are, where the player stands and looks, how far the map is zoomed
 *  in, and what the panel of the distortion under the cursor says.
 *
 *  The city's map has north at the top. The map of Hyperspace is the same plan
 *  of the city at the same scale, but turned by an angle that differs from visit
 *  to visit.
 *
 *  Places on the picture are shares of its width and its height, 0 to 1.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_DistortionReader_H
#define PokemonAutomation_PokemonLZA_DistortionReader_H

#include <optional>
#include <vector>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
    class Logger;
namespace NintendoSwitch{
namespace PokemonLZA{


enum class DistortionKind{
    WILD,       //  Green, a star.
    BATTLE,     //  Red, a triangle.
    ARENA,      //  Black with spikes: a Rogue Mega Pokemon.
    UNKNOWN,    //  Yellow, a question mark: the game does not tell what is in it.
};

struct Distortion{
    DistortionKind kind = DistortionKind::UNKNOWN;
    //  1 to 5; 0 = not readable. An arena has none on the map.
    int stars = 0;
    double x = 0;
    double y = 0;
};

//  The ones of which enough shows, from the top down. One that lies under the
//  panel, the header or the buttons, or for the most part under other icons, is
//  missing. In Hyperspace: the portal back.
std::vector<Distortion> read_distortions(const ImageViewRGB32& screen);


struct MapArrow{
    //  Where the player stands.
    double x = 0;
    double y = 0;
    //  Where the player looks, in degrees: 0 = to the top of the map, 90 = to the right.
    double heading = 0;
    //  Where the camera looks, and so where "up" on the left stick goes.
    std::optional<double> camera;
};

//  The blue arrow. None when it lies outside the picture or under a menu.
std::optional<MapArrow> read_map_arrow(const ImageViewRGB32& screen);


//  The three steps of the right stick.
enum class MapZoom{
    WIDE,
    MIDDLE,
    CLOSE,
};

//  From the bar at the top right. None while it moves, and on the map of Hyperspace,
//  which has no bar and the scale of MIDDLE.
std::optional<MapZoom> read_map_zoom(const ImageViewRGB32& screen);

//  How many metres of the city the picture is wide: 1200, 600 or 271.5. It is 9/16 of that high.
double map_width_in_metres(MapZoom zoom);


//  A way on the map, in metres.
struct MapDistance{
    //  To the right of the map. In the city that is east.
    double right = 0;
    //  To the bottom of the map. In the city that is south.
    double down = 0;

    double metres() const;
    //  Degrees, as the heading of the arrow.
    double bearing() const;
};

//  From the player to (x, y). The player's place in the city plus this is the
//  place of a distortion.
MapDistance distance_on_map(const MapArrow& arrow, double x, double y, MapZoom zoom);


struct HyperspacePlace{
    MapArrow arrow;
    //  From the portal that the player came through.
    MapDistance from_portal;
    //  False: no portal shows, and `from_portal` is from the middle of the map,
    //  where the portal is as long as nobody moved the map.
    bool portal_seen = false;
};

//  `screen`: the map that Plus opens in Hyperspace. None on the map of the city.
std::optional<HyperspacePlace> read_hyperspace_place(const ImageViewRGB32& screen);


//  The dark panel at the right, for the distortion under the cursor. Whether its
//  zone is small stands there only in words.
struct DistortionPanel{
    DistortionKind kind = DistortionKind::UNKNOWN;
    //  0: none is lit. An arena that the player may not enter yet.
    int stars = 0;
    //  0: "---", or not readable.
    int level = 0;
};
std::optional<DistortionPanel> read_distortion_panel(Logger& logger, const ImageViewRGB32& screen);


//  The switch "Show Distortions Only" (Minus). None when it does not show.
std::optional<bool> read_distortions_only(const ImageViewRGB32& screen);



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
