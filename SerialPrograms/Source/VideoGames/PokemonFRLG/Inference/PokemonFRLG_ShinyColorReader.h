/*  Shiny Color Reader
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A second sign of a shiny next to its sound: the colors of the wild Pokemon
 *  in a battle. A shiny has the same sprite as the others of its species, in
 *  other colors, and the game's sprites are in FrontSprites.png (normal) and
 *  FrontSpritesShiny.png. So:
 *
 *    1. The picture is brought back to the pixels of the game (240 x 160), and
 *       the sprite that fits best tells the species and the height at which it
 *       stands. Only the sprite's own pixels count, so the background doesn't
 *       matter.
 *    2. A sprite has at most 15 colors. For each of them the picture gives one
 *       color: what most of its pixels look like.
 *    3. No capture card shows a color exactly as it is. How this one changes
 *       them is worked out from colors that are known: the frames of the foe's
 *       box and of the text box, and the colors of the sprite itself, once as
 *       if the Pokemon is normal and once as if it is shiny. The one that needs
 *       the smaller change and leaves the smaller difference is right. When
 *       both are about as good, or neither is, the answer is NOT_SURE, and the
 *       sound decides alone.
 *
 *  This works from the moment that the text "Wild ... appeared!" stands until
 *  the first move: the sprite stands still, and the foe's box and the text box
 *  are on the screen.
 *
 *  Deoxys is the one that it does not know: the game draws its Normal Forme in a
 *  battle, and the resources only have the Attack and the Defense Forme (as on the
 *  summary page). It is known by its sound only.
 *
 *  Experimental: tried on pictures and clips, not on a Switch yet.
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_ShinyColorReader_H
#define PokemonAutomation_PokemonFRLG_ShinyColorReader_H

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace PokemonAutomation{

class CancellableScope;
class ImageViewRGB32;
class UnitTestDatabase;
class VideoStream;

namespace NintendoSwitch{
namespace PokemonFRLG{


struct ShinyColors{
    enum class Answer{
        NO_SPRITE,  //  There is no front sprite of a wild Pokemon on the screen.
        NOT_SURE,   //  There is one, but the colors fit both or neither.
        NORMAL,
        SHINY,
    };

    Answer answer = Answer::NO_SPRITE;
    std::string species;        //  Slug of the species whose sprite fits best.
    double sprite_error = 0;    //  How far its pixels are off (0 to 255), and
    double next_error = 0;      //  those of the next best species.
    double normal_misfit = 0;   //  How badly the colors fit a normal one
    double shiny_misfit = 0;    //  and a shiny one. (0 is exact.)

    //  For the log.
    std::string to_str() const;
};


class ShinyColorReader{
public:
    using Color3 = std::array<float, 3>;

    //  Throws a FileException when the sprites are not in the resources.
    ShinyColorReader();

    //  "frame" is the whole screen.
    ShinyColors read(const ImageViewRGB32& frame) const;

private:
    //  A color of a sprite, and the one that it has on a shiny.
    struct SpriteColor{
        Color3 normal;
        Color3 shiny;
        size_t pixels = 0;          //  How many pixels have it,
        size_t coarse_pixels = 0;   //  and how many of the coarse ones.
    };
    struct Sprite{
        std::string slug;
        std::vector<SpriteColor> colors;
        //  The pixels that are not transparent: y * 64 + x, and which color.
        //  First the coarse ones: those with an even x and y.
        std::vector<uint16_t> position;
        std::vector<uint8_t> color;
        size_t coarse_pixels = 0;
    };
    //  The pixels of the game around the sprite, and the known colors of the
    //  boxes as they are on this screen.
    struct Screen;

    static Screen read_screen(const ImageViewRGB32& frame);
    static double sprite_error(const Sprite& sprite, const Screen& screen, size_t y, bool coarse);
    static void find_sprite_height(const Sprite& sprite, const Screen& screen, double& error, size_t& y);
    static void judge(const Sprite& sprite, const Screen& screen, size_t y, ShinyColors& result);

private:
    std::vector<Sprite> m_sprites;
};


//  Looks at the wild Pokemon on the screen of a battle that has just started
//  (the text "Wild ... appeared!" or the first battle menu). A shiny is only
//  believed when two looks agree; when the colors can't be read, it looks up to
//  "looks" times. Takes no time beyond the first look when the answer is NORMAL.
//  Writes the answer to the log. NO_SPRITE when "Look at the Colors Too" is off
//  in the game settings, or when the sprites are missing.
ShinyColors look_at_shiny_colors(VideoStream& stream, CancellableScope& scope, size_t looks = 3);


void add_tests_ShinyColorReader(UnitTestDatabase& database);


}
}
}
#endif
