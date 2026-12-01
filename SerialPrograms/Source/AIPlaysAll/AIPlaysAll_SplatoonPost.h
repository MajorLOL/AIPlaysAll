/*  AIPlaysAll Splatoon 3: Draw a post
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A picture drawn on a post of Splatoon 3, pixel by pixel, in the list of
 *  Splatoon 3 (its own tile, ClaudePlays::GameOnlyList). The idea is that of Switch-Fightstick and the printers after
 *  it (no code of theirs): the post is 320 by 120 pixels, the d-pad moves
 *  the cursor one pixel a press, and A paints the pixel under it with the
 *  pen that is picked.
 *
 *    - The picture (PNG, JPG, BMP) is fitted inside 320 by 120, centered,
 *      and made black and white: a pixel darker than the threshold is ink.
 *      A transparent pixel is never ink.
 *    - The cursor goes to the top left corner first: LEFT and UP are pressed
 *      more often than the post is wide and high, and the edge stops it.
 *    - Then row after row, only the rows with ink and only from their first
 *      to their last inked pixel, each row in the direction that is nearest
 *      from where the cursor is (plan_post()).
 *
 *  For the reaction time: every press goes to the board ahead of time, and
 *  the board holds it for its time itself, so the computer adds no wait
 *  between two presses; the time of a press and of the pause after it are
 *  options.
 *
 *  Experimental: not tried on a Switch yet.
 *
 *  The planning has no Qt and no controller, and is tested
 *  (add_tests_SplatoonPost()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_SplatoonPost_H
#define PokemonAutomation_AIPlaysAll_SplatoonPost_H

#include <cstdint>
#include <string>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{


//  The size of a post of Splatoon 3, in pixels.
constexpr int POST_WIDTH = 320;
constexpr int POST_HEIGHT = 120;

//  The pixels of a post: POST_WIDTH * POST_HEIGHT, row after row, 1 = ink.
struct PostPicture{
    std::vector<uint8_t> ink = std::vector<uint8_t>((size_t)POST_WIDTH * POST_HEIGHT, 0);

    bool at(int x, int y) const{
        return ink[(size_t)y * POST_WIDTH + x] != 0;
    }
    void set(int x, int y, bool on){
        ink[(size_t)y * POST_WIDTH + x] = on ? 1 : 0;
    }
    size_t count() const;
};

//  A picture made into a post: fitted inside 320 by 120 and centered, keeping
//  its shape; a pixel whose brightness (0 to 255) is below "threshold" is
//  ink, or the other way round with "invert". A transparent pixel is never
//  ink.
PostPicture post_from_image(const ImageViewRGB32& image, int threshold, bool invert);

//  What is pressed, one at a time.
enum class PostPress : uint8_t{
    LEFT,
    RIGHT,
    UP,
    DOWN,
    PAINT,
};

//  The presses that draw "picture", from the top left corner (0, 0). Only
//  the rows with ink, and in each only from its first to its last inked
//  pixel, starting at the end nearest the cursor.
std::vector<PostPress> plan_post(const PostPicture& picture);

//  The presses that bring the cursor to the top left corner from anywhere:
//  more LEFT and UP than the post is wide and high.
std::vector<PostPress> corner_presses();

void add_tests_SplatoonPost(UnitTestDatabase& database);

//  Adds the section of Splatoon 3's own programs to its list.
void add_splatoon_programs(std::vector<PanelEntry>& list);



class SplatoonPost_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    SplatoonPost_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};


class SplatoonPost : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    SplatoonPost();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    StringOption PICTURE;
    SimpleIntegerOption<uint16_t> THRESHOLD;
    BooleanCheckBoxOption INVERT;
    BooleanCheckBoxOption CORNER_FIRST;
    SimpleIntegerOption<uint16_t> PRESS_MS;
    SimpleIntegerOption<uint16_t> RELEASE_MS;
};



}
}
#endif
