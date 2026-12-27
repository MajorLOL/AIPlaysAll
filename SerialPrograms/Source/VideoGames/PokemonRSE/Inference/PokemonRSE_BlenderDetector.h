/*  Blender Detector
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The screen of the BERRY BLENDER in Ruby, Sapphire and Emerald (the same picture in all three).
 *
 *  What the game does (berry_blender.c of pret/pokeemerald and pret/pokeruby):
 *   -  The place of the arrow is a number of 16 bits: 0 is up, and it grows as the arrow turns to the left (0x4000 is
 *      left, 0x8000 down). Each picture adds the speed: 128 at the start, more with every hit, one less every six
 *      pictures. The dial shows "speed * 3600 / 65536" turns a minute.
 *   -  The markers are at 0x2000 (top left), 0x6000 (bottom left), 0xA000 (bottom right) and 0xE000 (top right).
 *      An A within 1024 of the middle of the own marker is "Best", within 6144 "Good", else "Miss".
 *   -  With three computer players the own marker is the one at the top left, with one or two it is the top right
 *      one. Markers that nobody has are dark.
 *   -  The picture in which the game reads the A also shows the answer: the own marker turns white with stripes for ten
 *      pictures, and beside it comes a red circle (Good), a target that blinks red and yellow (Best) or a blue
 *      cross (Miss) for twenty. So the arrow in the first such picture is where it was for the game: that measures
 *      how late a press comes and how late its picture is, both at once.
 *   -  At high speed a Best shakes the whole picture by a few pixels. So the arrow is measured by its own long axis,
 *      not from the middle of the screen.
 *
 *  Experimental: not tried on a console yet.
 *
 */

#ifndef PokemonAutomation_PokemonRSE_BlenderDetector_H
#define PokemonAutomation_PokemonRSE_BlenderDetector_H

#include <optional>
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


enum class BlenderView{
    //  Another screen, or a fade.
    NONE,
    //  The machine, with no window over it.
    MACHINE,
    //  A text at the bottom.
    MESSAGE,
    //  "Would you like to blend another BERRY?" with YES / NO.
    QUESTION,
    //  The ranking, or the results.
    TABLE,
};
BlenderView read_blender_view(const ImageViewRGB32& frame);


//  A full turn of the arrow.
inline constexpr double BLENDER_TURN = 65536;
//  "position" - "target", the short way round: -32768 to 32768.
double blender_distance(double position, double target);

enum class BlenderSide{
    TOP_LEFT,
    TOP_RIGHT,
};
//  The middle of its zone.
double blender_target(BlenderSide side);

//  The place of the arrow, 0 to 65536. Nothing: no arrow, or something is over it.
std::optional<double> read_blender_arrow(const ImageViewRGB32& frame);


//  One of the two upper markers. Parts of 0 to 1 of what is searched.
struct BlenderMarker{
    double red = 0;         //  The marker itself: 0.33 when someone has it, 0.16 at most while it flashes, 0.01 when nobody has it.
    double yellow = 0;      //  The target of a "Best", in some of its pictures.
    double blue = 0;        //  The cross of a "Miss".
};
BlenderMarker read_blender_marker(const ImageViewRGB32& frame, BlenderSide side);


}
}
}
#endif
