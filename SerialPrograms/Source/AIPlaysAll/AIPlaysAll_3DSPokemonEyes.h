/*  AIPlaysAll Pokémon on the Nintendo 3DS: is this one shiny? (from pictures)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A gift or a Pokémon from an egg has no battle that takes longer when it is
 *  shiny, so the pictures of its summary have to say it. In Pokémon X, Y,
 *  Ultra Sun and Ultra Moon a shiny has a red star there, and its own colours
 *  (the summary shows it as a moving model). Where exactly the star is, nobody
 *  has measured for us yet, and it does not have to be known: the program
 *  keeps pictures of summaries that a person has called "not shiny", and
 *  compares each new one with them. Nothing is read, so the language of the
 *  game does not matter.
 *
 *  What makes a summary different:
 *
 *    - a coloured mark on a place where the normal ones have nothing (the
 *      star; whatever its place);
 *    - colours that the normal ones do not have, in a part of the screen as
 *      large as a piece of the Pokémon.
 *
 *  What may differ between two normal ones is left out: other digits and
 *  other words (they have no colour), the model that moves, the sign of the
 *  other sex in the place of the first, and one name of a stat in red with
 *  one in blue (the nature). A star can lie on one of these: something red that
 *  is more than the word, the number or the sign under it is not left out.
 *
 *  Whatever is different and cannot be explained that way counts as "look
 *  at it": the program that uses this stops then and never resets.
 *
 *  The pictures come as JPEG (NTR), so the comparing is done at half the size
 *  and with room for its noise.
 *
 *  Pure: pictures in, an answer out. Experimental: tested on drawn screens,
 *  not on pictures of a real 3DS.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_3DSPokemonEyes_H
#define PokemonAutomation_AIPlaysAll_3DSPokemonEyes_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <string>
#include <vector>
#include <QImage>
#include <QRect>

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ThreeDS{
namespace Hunts{


//  One Pokémon's summary: a few pictures of both screens, taken one after the
//  other (the model moves in between).
struct SummaryPictures{
    std::vector<QImage> top;
    std::vector<QImage> bottom;

    bool valid() const{ return !top.empty() && !bottom.empty(); }
};


//  One screen at half its size, from all pictures of it.
struct ScreenPlane{
    int width = 0;
    int height = 0;
    //  The mean of the pictures.
    std::vector<uint8_t> y;
    std::vector<uint8_t> cb;
    std::vector<uint8_t> cr;
    //  1: the same in all pictures.
    std::vector<uint8_t> steady;
    //  1: something is drawn here (it stands still, and it stands out from
    //  what is next to it).
    std::vector<uint8_t> ink;
    //  Which part of the screen has each colour, over all pictures; and only
    //  the points that do not stand still (the model).
    std::vector<float> colours;
    std::vector<float> moving_colours;

    bool valid() const{ return width > 0; }
    size_t size() const{ return y.size(); }
};
ScreenPlane screen_plane(const std::vector<QImage>& pictures, int width, int height);


enum class SummaryAnswer{
    NORMAL,
    SHINY,          //  a red (or yellow) mark that the normal ones do not have, or other colours
    DIFFERENT,      //  something else that the normal ones do not have
    OTHER_SCREEN,   //  not the screen of the normal ones
};

struct SummaryJudgement{
    SummaryAnswer answer = SummaryAnswer::OTHER_SCREEN;
    //  How much of what all normal ones have is there, 0 to 1.
    double layout = 0;
    //  Which part of a screen has colours that no normal one has, 0 to 1.
    double new_colours = 0;
    //  The new mark, on its screen (400 x 240 or 320 x 240); empty: none.
    QRect mark;
    bool mark_on_top = false;
    //  Not one digit is another than on the summary before this one.
    bool same_as_last = false;
    //  In words, for the log.
    std::string why;
};

//  What normal summaries look like.
class NormalSummaries{
public:
    //  The parts of what the normal ones have in common that must be there.
    static constexpr double LAYOUT_SAME = 0.70;
    //  New colours over this part of a screen: another colour of the Pokémon.
    static constexpr double NEW_COLOURS = 0.005;
    //  A mark has at least this many points at half the size (a star of 10 x
    //  10 pixels has about 14, one of 7 x 7 still 3 to 5), and a word in
    //  another colour this many.
    static constexpr size_t MARK_POINTS = 3;
    static constexpr size_t WORD_POINTS = 5;

    void clear();
    size_t count() const{ return m_count; }

    //  Takes over a summary that is not shiny.
    void learn(const SummaryPictures& pictures);

    //  "last": also compare with the one before (same_as_last).
    SummaryJudgement judge(const SummaryPictures& pictures) const;

    //  Only: is this the screen of the normal ones? 0 to 1.
    double layout(const SummaryPictures& pictures) const;

    //  Remembers the summary that same_as_last compares with. (learn() does
    //  not: what a person called normal can be from another day.)
    void set_last(const SummaryPictures& pictures);

private:
    struct Memory{
        ScreenPlane last;
        //  For each point: the colours it had while it stood still (16 x 16
        //  bits: Cb and Cr in steps of 16), the strongest one, how dark and how
        //  light it was, in how many normal ones something was drawn there,
        //  whether that was ever without a colour, and whether it ever moved.
        std::vector<std::array<uint16_t, 16>> seen;
        std::vector<uint8_t> strength;
        std::vector<uint8_t> low_y;
        std::vector<uint8_t> high_y;
        std::vector<uint16_t> ink;
        std::vector<uint8_t> plain_ink;
        std::vector<uint8_t> moving;
        std::vector<float> colours;
        std::vector<float> moving_colours;
    };
    struct Difference{
        double layout = 0;
        double new_colours = 0;
        //  At half the size.
        QRect mark;
        bool mark_is_warm = false;
        bool unexplained = false;
        QRect unexplained_place;
    };
    static void learn_screen(Memory& memory, const ScreenPlane& plane);
    double layout_of(const Memory& memory, const ScreenPlane& plane) const;
    Difference compare(const Memory& memory, const ScreenPlane& plane) const;

    size_t m_count = 0;
    Memory m_top;
    Memory m_bottom;
};


//  How far the picture of the world moved between two pictures of the top
//  screen: "x" pixels to the right and "y" down (what is seen moves to the
//  right when the player went to the left). "sure": it is the same place, and
//  the best fit is clearly better than the others.
struct SceneShift{
    int x = 0;
    int y = 0;
    bool sure = false;
};
SceneShift scene_shift(const QImage& before, const QImage& now);


}
}
}
}
#endif
