/*  PokemonSwSh AutoStory: the goal of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "PokemonSwSh_AutoStoryGoal.h"
#include "PokemonSwSh_AutoStoryImage.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace StoryImage;


namespace{

//  The two lines of text.
constexpr Box GOAL_TEXT{500, 884, 920, 120};
constexpr int CELL = 10;
//  Between the letters (253, and 225 on a dark capture card) and the box around
//  them: 57 to 62, and 36 where the red band behind it is dark.
constexpr int LETTER = 150;

//  A dark box, half see-through, with the red of the menu above and below it.
bool goal_box_shows(const ImageViewRGB32& frame){
    auto is_dark = [&](const Box& box){
        const ImageStats strip = stats(frame, box);
        return all_at_most(strip.average, 110) && strip.stddev.sum() <= 25;
    };
    auto is_red = [&](const Box& box){
        const FloatPixel color = stats(frame, box).average;
        return color.r >= 150 && color.r >= color.g + 80 && color.r >= color.b + 80;
    };
    return
        is_dark({600, 868, 480, 8}) && is_dark({600, 1004, 700, 6}) &&
        is_red({600, 838, 480, 10}) && is_red({600, 1020, 700, 8});
}

}   //  namespace


StoryGoal read_story_goal(const ImageViewRGB32& frame){
    StoryGoal ret;
    if (!frame || !goal_box_shows(frame)){
        return ret;
    }
    double sum = 0;
    for (int y = 0; y < GOAL_TEXT.h; y += CELL){
        for (int x = 0; x < GOAL_TEXT.w; x += CELL){
            const double ink = share(frame, {GOAL_TEXT.x + x, GOAL_TEXT.y + y, CELL, CELL}, [](Color pixel){
                return pixel.red() >= LETTER && pixel.green() >= LETTER && pixel.blue() >= LETTER;
            });
            ret.ink.emplace_back((float)ink);
            sum += ink;
        }
    }
    const double ink = sum / (double)ret.ink.size();
    if (ink < 0.005 || ink > 0.4){
        ret.ink.clear();
    }
    return ret;
}

std::string read_story_goal_text(const ImageViewRGB32& frame){
    if (!frame || !goal_box_shows(frame)){
        return "";
    }
    size_t letters = 0;
    const ImageRGB32 processed = to_blackwhite_rgb32_range(
        letters, part(frame, GOAL_TEXT),
        true, 0xff909090, 0xffffffff
    );
    std::string ret;
    for (const char ch : letters == 0 ? std::string() : OCR::ocr_read(Language::English, processed, OCR::PageSegMode::SINGLE_BLOCK)){
        const char next = ch == '\r' || ch == '\n' ? ' ' : ch;
        if (next != ' ' || (!ret.empty() && ret.back() != ' ')){
            ret += next;
        }
    }
    while (!ret.empty() && ret.back() == ' '){
        ret.pop_back();
    }
    return ret;
}

bool same_story_goal(const StoryGoal& a, const StoryGoal& b){
    if (!a.shows() || a.ink.size() != b.ink.size()){
        return false;
    }
    const double n = (double)a.ink.size();
    double sum_a = 0;
    double sum_b = 0;
    for (size_t c = 0; c < a.ink.size(); c++){
        sum_a += a.ink[c];
        sum_b += b.ink[c];
    }
    double ab = 0;
    double aa = 0;
    double bb = 0;
    for (size_t c = 0; c < a.ink.size(); c++){
        const double da = a.ink[c] - sum_a / n;
        const double db = b.ink[c] - sum_b / n;
        ab += da * db;
        aa += da * da;
        bb += db * db;
    }
    //  The same words give 0.97 and more, also in the colors of two capture cards.
    //  Other words in the same letters give 0.5 at most.
    return ab >= 0.85 * std::sqrt(aa * bb) && aa > 0 && bb > 0;
}



}
}
}
