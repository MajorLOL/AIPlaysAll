/*  Candy Routines
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  Use Rare Candy or Exp. Candy from the bag on the Pokemon of the party, and
 *  wait until the messages and the evolution are over.
 *
 *  No picture of this part of the game was available when this was written. So
 *  it does not rely on where things are: it finds the cursor wherever it is on
 *  the screen, remembers what the line of the candy looks like, and compares
 *  before every use. If it does not see what it expects, it stops.
 */

#ifndef PokemonAutomation_PokemonSV_CandyRoutines_H
#define PokemonAutomation_PokemonSV_CandyRoutines_H

#include <stddef.h>
#include <stdint.h>
#include <array>
#include <functional>
#include <optional>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/FloatPixel.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Tools/VideoStream.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"

namespace PokemonAutomation{
    struct ProgramInfo;
    class ProgramEnvironment;
    class EventNotificationOption;
namespace NintendoSwitch{
namespace PokemonSV{


//  The bars of the bag, two pieces of the one at the top and the one at the
//  bottom. BagDetector accepts many blue pictures, also the sky behind the main
//  menu. These are compared with the bag that was open at the start.
struct BagBars{
    FloatPixel top_left;
    FloatPixel top_right;
    FloatPixel bottom;
};

//  What one picture of the screen shows.
struct CandyScreen{
    bool bag = false;                       //  The bag is open, maybe under a message.
    bool message = false;                   //  A text box. Inside the bag only one with the little arrow counts.
    bool complete = false;                  //  A text box with the little arrow: it waits for a button.
    bool question = false;                  //  A text box with a cursor beside it.
    BagBars bars;
    std::optional<ImageFloatBox> cursor;    //  The cursor, wherever it is. Only searched in the bag.
};
CandyScreen read_candy_screen(const ImageViewRGB32& screen);


BagBars read_bag_bars(const ImageViewRGB32& screen);

//  The same colors. How bright they are does not matter: the bag can be darker
//  while there is something in front of it.
bool is_same_bag(const BagBars& bars0, const BagBars& bars1);


//  The rows of the party, from the heights at which the cursor was seen while
//  it went around. From top to bottom, 6 at most. A height that does not follow
//  at the same distance as the others is no row of the party.
std::vector<double> party_rows(std::vector<double> heights);

//  The row at this height, or -1.
int party_row_at(const std::vector<double>& rows, double height);


//  Whether two pictures of a line in the bag show the same item: the share of
//  pixels that are clearly different, at the best vertical fit. The pictures
//  have to be of the same size.
double item_line_difference(const ImageViewRGB32& line0, const ImageViewRGB32& line1);
bool is_same_item_line(const ImageViewRGB32& line0, const ImageViewRGB32& line1);


//  The slots of a box: [column][row].
using BoxSlots = std::array<std::array<bool, 5>, 6>;

//  How many Pokemon are in a column. -1 if its first slot is empty while there
//  are Pokemon under it: such a column cannot be picked up in one go.
int pokemon_in_column(const BoxSlots& slots, size_t column);



class CandyUser{
public:
    CandyUser(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context);

    //  The bag is open and the cursor is on the candy. Remembers what it looks
    //  like. Throws UserSetupError if the bag is not open.
    void remember_candy();

    //  From the main menu to the candy in the bag. Returns false if the candy
    //  is not there (any more). "party_size" is how many Pokemon the party has,
    //  to check what is seen of it. 0 if that is not known.
    bool enter_bag(size_t party_size);

    //  From the bag to the main menu.
    void leave_bag();

    //  From the candy in the bag to the list of the party. Returns how many
    //  Pokemon are in the party. 0 if the cursor is not on the candy: then they
    //  are used up.
    size_t open_party();

    struct Result{
        bool used = false;      //  False: there are no candies left. Nothing was done.
        bool evolved = false;
        VideoSnapshot picture;  //  The last message of the evolution, with the new Pokemon.
    };
    //  In the bag, on the candy or in the list of the party. Give this many
    //  candies at once to the Pokemon in this slot of the party (0 = first).
    Result use(size_t slot, uint16_t amount);


private:
    struct Seen{
        CandyScreen screen;
        VideoSnapshot frame;
    };
    //  Wait for a screen that this function accepts. It returns for how long
    //  that screen has to stay the same, or a negative time to refuse it.
    using Accept = std::function<std::chrono::milliseconds(const CandyScreen&)>;
    std::optional<Seen> look(std::chrono::milliseconds timeout, const Accept& accept);

    enum class Place{
        CANDY,          //  In the list of items, on the candy.
        OTHER_ITEM,     //  In the list of items, on something else.
        PARTY,          //  In the list of the party.
        ELSEWHERE,
    };
    Place place_of(const Seen& seen) const;
    //  The bag, or the party in it, as they looked before.
    bool is_in_bag(const CandyScreen& screen) const;
    //  Both lists have the cursor at the same distance from the left side.
    bool lists_look_alike() const;
    ImageRGB32 line_at(const VideoSnapshot& frame, const ImageFloatBox& cursor) const;

    bool search_candy();
    void learn_party_rows(const ImageFloatBox& cursor);
    void move_to_slot(size_t slot);
    Result finish_messages();

    [[noreturn]] void fail(const std::string& message);


private:
    const ProgramInfo& m_info;
    VideoStream& m_stream;
    ProControllerContext& m_context;

    double m_list_x;                    //  Of the cursor in the list of items.
    ImageRGB32 m_candy;                 //  The line of the candy.

    std::vector<BagBars> m_bars;        //  Of the bag and of the party in it.

    double m_party_x;                   //  Of the cursor in the list of the party.
    std::vector<double> m_party_rows;
    size_t m_party_size;                //  0 if not known.

    //  From where the bag opens to the candy, once it had to be searched.
    bool m_path_known;
    size_t m_path_tabs;
    size_t m_path_rows;
};


//  Take the Pokemon of the boxes into the party, one column after the other,
//  and put them back. Starts in the main menu, with the first box as the last
//  one that was open and one Pokemon in the party, which stays there. Ends in
//  the box system.
//
//  "work" gets the main menu, with the Pokemon in the slots 1 to "count" of the
//  party. It has to end in the main menu. If it returns false, this is the last
//  column.
void for_each_box_column(
    ProgramEnvironment& env, VideoStream& stream, ProControllerContext& context,
    EventNotificationOption& notification,
    uint8_t boxes,
    const std::function<bool(uint8_t box, uint8_t column, uint8_t count)>& work,
    const std::function<void()>& box_done
);


void add_tests_CandyRoutines(UnitTestDatabase& database);


}
}
}
#endif
