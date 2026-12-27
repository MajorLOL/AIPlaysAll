/*  Box Navigation
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: walks through the boxes and looks after every step where the cursor really is.
 */

#ifndef PokemonAutomation_PokemonSwSh_BoxNavigation_H
#define PokemonAutomation_PokemonSwSh_BoxNavigation_H

#include <array>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_BoxCursorFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{


constexpr uint8_t BOX_ROWS = 5;
constexpr uint8_t BOX_COLUMNS = 6;
constexpr size_t BOX_SIZE = 30;

//  true = something is in it. Row by row.
using BoxContent = std::array<bool, BOX_SIZE>;

inline size_t box_index(uint8_t row, uint8_t column){
    return (size_t)row * BOX_COLUMNS + column;
}
inline BoxPlace box_place(size_t index){
    return {SlotLocation::BOX, (uint8_t)(index / BOX_COLUMNS), (uint8_t)(index % BOX_COLUMNS)};
}

//  All that is in the box, in the order with the fewest steps: to the right, down, to the left, down...
std::vector<BoxPlace> places_to_visit(const BoxContent& content);

//  The next step from one place to another one, never over an edge of the box.
struct BoxStep{
    DpadPosition button;
    BoxPlace next;
};
BoxStep next_box_step(const BoxPlace& from, const BoxPlace& to);

//  Which slots are filled. This needs the cursor in the first row: everywhere else its label covers
//  the row above it.
BoxContent read_box_content(const ImageViewRGB32& screen);

//  Which slots are certainly empty, with the cursor at "cursor" and maybe a Pokemon in the hand.
BoxContent read_box_empty_slots(const ImageViewRGB32& screen, const BoxPlace& cursor);

//  Whether these are two different boxes: another name or other Pokemon.
bool is_another_box(const ImageViewRGB32& before, const ImageViewRGB32& after);



class BoxNavigator{
public:
    BoxNavigator(VideoStream& stream, ProControllerContext& context);

    //  Finds the cursor and turns the selection mode to "Select" (the red one). Throws if the game is
    //  not in the boxes, or if they do not show "Sort Pokemon".
    void start();

    //  Where the cursor is now. Throws if there is none.
    BoxCursor locate();

    void move_to(uint8_t row, uint8_t column);
    void change_box(bool to_the_right);

    //  Wait until the panel shows what is under the cursor, and take a picture.
    VideoSnapshot look();

    //  Where the arrow of a menu or of a list of choices can be in front of the box, on any line.
    static ImageFloatBox choices_box();
    //  Whether the menu of a Pokemon, a list of choices or a message is in front of the box.
    bool is_something_open();
    //  Closes menus and messages with B. It never presses B when only the box is there: that leaves
    //  the boxes. Throws if it does not get back.
    void back_to_box();

    //  Stop with a picture. The message says so if a Pokemon may be in the hand.
    [[noreturn]] void fail(ErrorReportMode mode, std::string message);

    //  While you hold a Pokemon it is not certain that the cursor can be found. Then the steps are
    //  counted and corrected when it is seen.
    void set_holding(bool holding){ m_holding = holding; }
    const BoxPlace& place() const{ return m_place; }

private:
    VideoStream& m_stream;
    ProControllerContext& m_context;
    BoxPlace m_place;
    bool m_holding = false;
};


void add_tests_BoxNavigation(UnitTestDatabase& database);


}
}
}
#endif
