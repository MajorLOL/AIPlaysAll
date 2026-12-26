/*  AIPlaysAll Monster Hunter Rise: Sunbreak - Reading Qurious Crafting
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What the screen of the smithy says while an armor piece is augmented:
 *  which page or question it is, and on "Augmentation Results" the skills
 *  that came and went. The game must be in English.
 *
 *  The places on the screen, the words of the questions, the colours of the
 *  levels and the list of skills are those of sunbreak-augment-automation
 *  (https://github.com/pace-menggoyang/sunbreak-augment-automation), MIT
 *  License, Copyright (c) 2026 pace-menggoyang: see
 *  Licenses/sunbreak-augment-automation-MIT.txt. That tool plays the game on
 *  a PC. Here the lines are found by their text instead of at fixed places,
 *  so a small shift of the page does no harm.
 *
 *  Finding the lines needs the text models; everything after it does not, and
 *  is tested (add_tests_QuriousCrafting(), AIPlaysAll_QuriousCrafting.h).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_QuriousScreen_H
#define PokemonAutomation_AIPlaysAll_QuriousScreen_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{


//  The skills of the game, by their English names.
const std::vector<std::string>& qurious_skills();

//  The skill that was read, or an empty string if it is not clearly one.
std::string find_qurious_skill(const std::string& read);


enum class QuriousScreen : uint8_t{
    OTHER,          //  the list of materials, a fade, or something else
    RESULTS,        //  "Augmentation Results"
    ASK_PROCEED,    //  "Requires materials... Proceed with this transaction?"
    ASK_KEEP,       //  "Keep the previous results?"
    ASK_APPLY,      //  "Apply results?"
    ASK_CONTINUE,   //  "Continue Augmenting armor?"
    GAME_ERROR,     //  "A communication error has occurred."
};
const char* qurious_screen_name(QuriousScreen screen);

//  A line of text and its place, in fractions of the picture.
struct QuriousLine{
    std::string text;
    double x0 = 0;
    double y0 = 0;
    double x1 = 0;
    double y1 = 0;

    double middle_x() const{ return (x0 + x1) / 2; }
    double middle_y() const{ return (y0 + y1) / 2; }
};

//  What stands to the right of a skill: "Lv +1", "Lv -1" or "None".
struct QuriousValue{
    enum class Kind : uint8_t{
        BLANK,      //  nothing there: this is not a row of a skill
        UNCLEAR,
        CHANGE,     //  up or down by "levels"
        GONE,       //  "None": the skill is off the armor
    };
    Kind kind = Kind::BLANK;
    int levels = 0;
};

//  A skill that came or went.
struct QuriousRow{
    std::string skill;      //  empty: a name that is not in the list
    std::string read;       //  as it was read
    QuriousValue value;

    bool gained() const{ return value.kind == QuriousValue::Kind::CHANGE && value.levels > 0; }
    bool lost() const{
        return value.kind == QuriousValue::Kind::GONE
            || (value.kind == QuriousValue::Kind::CHANGE && value.levels < 0);
    }
    bool clear() const{ return !skill.empty() && value.kind != QuriousValue::Kind::UNCLEAR; }
};
//  "Artillery +1, Critical Boost gone", or "no skills".
std::string describe_qurious(const std::vector<QuriousRow>& rows);

using QuriousColour = std::array<double, 3>;    //  red, green, blue

struct QuriousView{
    QuriousScreen screen = QuriousScreen::OTHER;

    //  "Augmentation Results": this page, of so many.
    int page = 1;
    int pages = 1;
    std::vector<QuriousRow> rows;
    //  A row was missed: between two others, above the first or below the last.
    bool gap = false;
    //  The heights of rows with a level whose name was not read, or is not a
    //  skill that the program knows.
    std::vector<double> unread;

    //  The colours of the middle of the page, where the questions come.
    std::vector<QuriousColour> middle;

    //  A question: the colour behind its two answers. The one that is chosen
    //  is lit.
    std::optional<QuriousColour> yes;
    std::optional<QuriousColour> no;
};


//  The most that a red, green or blue differs, of 255.
double colour_change(const QuriousColour& x, const QuriousColour& y);

//  Nothing came over the middle of the page. A sparkle may.
bool same_middle(const std::vector<QuriousColour>& x, const std::vector<QuriousColour>& y);

//  "phrase" is somewhere in "text", give or take a letter in five. Only
//  letters and digits count.
bool qurious_says(const std::string& text, const std::string& phrase);

//  The value in this part of the picture, by its colour: green and gold went
//  up, red went down. The pink sparkles that the game puts on it are left out.
QuriousValue read_qurious_value(const ImageViewRGB32& box);

//  All there is to see, from the lines of text and the picture they are in.
QuriousView look_at_qurious(const ImageViewRGB32& picture, const std::vector<QuriousLine>& lines);

//  The lines of text in the part of the picture that matters. Takes a few
//  tenths of a second.
std::vector<QuriousLine> read_qurious_lines(const ImageViewRGB32& picture);

//  The two together, with another look at the names that were not read.
QuriousView read_qurious(const ImageViewRGB32& picture);



}
}
#endif
