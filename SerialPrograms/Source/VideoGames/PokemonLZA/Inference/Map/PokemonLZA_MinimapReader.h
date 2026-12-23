/*  PokemonLZA - Minimap reader
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Reads the round minimap at the top left: what the ground around the player
 *  is, where the camera and the player look, and where the followed mission is.
 *
 *  The minimap always has north at the top and the player in the middle. It
 *  shows the 59 metres around the player at 2 pixels (of 1080p) per metre.
 *
 */

#ifndef PokemonAutomation_PokemonLZA_MinimapReader_H
#define PokemonAutomation_PokemonLZA_MinimapReader_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>
#include "Common/Cpp/Color.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/VisualDetector.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLZA{


//  What one square metre of the minimap is.
enum class MinimapGround : uint8_t{
    UNKNOWN,    //  Under an icon, or a color the map does not use.
    STREET,
    GRASS,
    ZONE,       //  Inside a wild zone.
    BATTLE,     //  Inside a battle zone of the Z-A Royale, at night.
    WATER,
    BUILDING,
    OUTSIDE,    //  Not a part of the city.
    LINE,       //  The outline of a building, a curb or steps.
    FENCE,      //  The border of a zone. Its gates are drawn on it as icons.
};

//  Where the followed mission is, in metres from the player.
struct MinimapMission{
    double east = 0;
    double south = 0;
    //  False: the mission is farther than the minimap shows. The marker is on
    //  the rim, and only its direction means something.
    bool on_map = false;
    //  A mission of Mega Dimension, not of the main story.
    bool hyperspace = false;

    //  Degrees, 0 = north, 90 = east.
    double bearing() const;
    double distance() const;
};

//  Something drawn on the minimap, in metres from the player.
struct MinimapIcon{
    double east = 0;
    double south = 0;
};

struct MinimapView{
    //  One cell is one metre.
    static constexpr int RADIUS = 58;
    static constexpr int SIDE = 2 * RADIUS + 1;

    std::array<MinimapGround, (size_t)SIDE * SIDE> ground{};

    //  Degrees, 0 = north, 90 = east. The camera's is where "up" on the left
    //  stick goes.
    std::optional<double> camera;
    std::optional<double> player;

    std::optional<MinimapMission> mission;

    //  The gates in the borders of the zones.
    std::vector<MinimapIcon> gates;
    //  Holovators and other ways up.
    std::vector<MinimapIcon> lifts;

    //  The moon stands over the map, and its colors are the night's.
    bool night = false;

    //  (0, 0) is the player. UNKNOWN outside the circle.
    MinimapGround at(int east, int south) const{
        if (east < -RADIUS || east > RADIUS || south < -RADIUS || south > RADIUS){
            return MinimapGround::UNKNOWN;
        }
        return ground[(size_t)(south + RADIUS) * SIDE + (size_t)(east + RADIUS)];
    }
};


//  The minimap of `screen`; none when it does not show (a talk, a menu, inside).
std::optional<MinimapView> read_minimap(const ImageViewRGB32& screen);


//  Sees that the minimap shows, in any language, in and out of battle.
class MinimapDetector : public StaticScreenDetector{
public:
    explicit MinimapDetector(Color color = COLOR_CYAN);

    virtual void make_overlays(VideoOverlaySet& items) const override;
    virtual bool detect(const ImageViewRGB32& screen) override;

private:
    Color m_color;
};



} // namespace PokemonLZA
} // namespace NintendoSwitch
} // namespace PokemonAutomation
#endif
