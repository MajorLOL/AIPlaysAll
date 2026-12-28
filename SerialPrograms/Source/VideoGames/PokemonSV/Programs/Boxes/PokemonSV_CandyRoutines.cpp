/*  Candy Routines
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <cmath>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_BagDetector.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_MainMenuDetector.h"
#include "VideoGames/PokemonSV/Inference/Boxes/PokemonSV_BoxDetection.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_GradientArrowDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "PokemonSV_BoxRoutines.h"
#include "PokemonSV_CandyRoutines.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


namespace{

const std::chrono::milliseconds REFUSE(-1);

//  Everything between the header and the bottom bar of the bag.
const ImageFloatBox CURSOR_AREA(0.00, 0.14, 1.00, 0.79);

//  Two cursors are at the same place.
bool is_same_place(const ImageFloatBox& a, const ImageFloatBox& b){
    return std::abs(a.x - b.x) < 0.02 && std::abs(a.y - b.y) < 0.02;
}
bool is_same_column(double x0, double x1){
    return std::abs(x0 - x1) < 0.03;
}

double middle(const ImageFloatBox& cursor){
    return cursor.y + cursor.height / 2;
}

}


BagBars read_bag_bars(const ImageViewRGB32& screen){
    //  The same places as in BagDetector.
    return BagBars{
        image_average(extract_box_reference(screen, ImageFloatBox(0.24, 0.09, 0.05, 0.05))),
        image_average(extract_box_reference(screen, ImageFloatBox(0.71, 0.09, 0.05, 0.05))),
        image_average(extract_box_reference(screen, ImageFloatBox(0.03, 0.94, 0.40, 0.04))),
    };
}
bool is_same_bag(const BagBars& bars0, const BagBars& bars1){
    auto is_same = [](const FloatPixel& a, const FloatPixel& b){
        const double sum0 = a.sum();
        const double sum1 = b.sum();
        if (sum0 < 15 || sum1 < 15){
            return false;
        }
        const double r = a.r / sum0 - b.r / sum1;
        const double g = a.g / sum0 - b.g / sum1;
        const double c = a.b / sum0 - b.b / sum1;
        return r * r + g * g + c * c < 0.08 * 0.08;
    };
    return is_same(bars0.top_left, bars1.top_left) &&
        is_same(bars0.top_right, bars1.top_right) &&
        is_same(bars0.bottom, bars1.bottom);
}


CandyScreen read_candy_screen(const ImageViewRGB32& screen){
    CandyScreen ret;
    if (!screen){
        return ret;
    }
    ret.bag = BagDetector().detect(screen);
    ret.bars = read_bag_bars(screen);
    ret.complete = AdvanceDialogDetector().detect(screen);
    //  The dark lists of the bag can look like a text box. So inside the bag
    //  only one with the little arrow counts.
    ret.message = ret.complete || (!ret.bag && DialogBoxDetector().detect(screen));
    if (ret.message){
        ret.question = PromptDialogDetector(COLOR_RED).detect(screen);
    }else if (ret.bag){
        ImageFloatBox cursor;
        if (GradientArrowDetector(COLOR_RED, GradientArrowType::RIGHT, CURSOR_AREA).detect(cursor, screen)){
            ret.cursor = cursor;
        }
    }
    return ret;
}



std::vector<double> party_rows(std::vector<double> heights){
    std::sort(heights.begin(), heights.end());

    //  The same row can be seen a little higher or lower.
    std::vector<double> rows;
    for (double height : heights){
        if (rows.empty() || height - rows.back() >= 0.03){
            rows.emplace_back(height);
        }
    }
    if (rows.size() < 2){
        return rows;
    }

    //  How far apart most of them are.
    std::vector<double> steps;
    for (size_t c = 1; c < rows.size(); c++){
        steps.emplace_back(rows[c] - rows[c - 1]);
    }
    std::sort(steps.begin(), steps.end());
    const double distance = steps[(steps.size() - 1) / 2];

    //  Koraidon and Miraidon can have a place of their own under the party. A
    //  row that was missed also ends it here: too few is better than the wrong
    //  Pokemon.
    size_t count = 1;
    while (count < rows.size() && count < 6 && std::abs(rows[count] - rows[count - 1] - distance) <= 0.25 * distance){
        count++;
    }
    rows.resize(count);
    return rows;
}
int party_row_at(const std::vector<double>& rows, double height){
    for (size_t c = 0; c < rows.size(); c++){
        if (std::abs(rows[c] - height) < 0.025){
            return (int)c;
        }
    }
    return -1;
}


double item_line_difference(const ImageViewRGB32& line0, const ImageViewRGB32& line1){
    const size_t width = line0.width();
    const size_t height = line0.height();
    if (width == 0 || height < 8 || line1.width() != width || line1.height() != height){
        return 1.0;
    }

    auto is_different = [](uint32_t a, uint32_t b){
        for (int shift = 0; shift < 24; shift += 8){
            const int c0 = (int)((a >> shift) & 0xff);
            const int c1 = (int)((b >> shift) & 0xff);
            if (std::abs(c0 - c1) > 80){
                return true;
            }
        }
        return false;
    };

    //  The cursor is not found at exactly the same height every time.
    const int reach = (int)std::max<size_t>(1, height / 12);
    double best = 1.0;
    for (int shift = -reach; shift <= reach; shift++){
        const size_t rows = height - (size_t)std::abs(shift);
        const size_t top0 = shift > 0 ? (size_t)shift : 0;
        const size_t top1 = shift < 0 ? (size_t)-shift : 0;
        size_t different = 0;
        for (size_t r = 0; r < rows; r++){
            for (size_t c = 0; c < width; c++){
                different += is_different(line0.pixel(c, top0 + r), line1.pixel(c, top1 + r));
            }
        }
        best = std::min(best, (double)different / (double)(rows * width));
    }
    return best;
}
bool is_same_item_line(const ImageViewRGB32& line0, const ImageViewRGB32& line1){
    //  One other letter in the name is about 0.004 or more.
    return item_line_difference(line0, line1) < 0.0015;
}


int pokemon_in_column(const BoxSlots& slots, size_t column){
    int count = 0;
    for (bool filled : slots[column]){
        count += filled ? 1 : 0;
    }
    return count > 0 && !slots[column][0] ? -1 : count;
}



namespace{

//  Returns true once a screen that is accepted has stayed the same long enough.
class CandyScreenWatcher : public VisualInferenceCallback{
public:
    using Accept = std::function<std::chrono::milliseconds(const CandyScreen&)>;

    CandyScreenWatcher(const Accept& accept)
        : VisualInferenceCallback("CandyScreenWatcher")
        , m_accept(accept)
        , m_since(WallClock::min())
    {}

    const CandyScreen& screen() const{ return m_screen; }
    const VideoSnapshot& frame() const{ return m_frame; }

    virtual void make_overlays(VideoOverlaySet& items) const override{
        BagDetector(COLOR_GREEN).make_overlays(items);
        AdvanceDialogDetector(COLOR_YELLOW).make_overlays(items);
        items.add(COLOR_RED, CURSOR_AREA);
    }

    using VisualInferenceCallback::process_frame;
    virtual bool process_frame(const VideoSnapshot& frame) override{
        CandyScreen screen = read_candy_screen(frame);
        const std::chrono::milliseconds hold = m_accept(screen);
        if (hold < std::chrono::milliseconds(0)){
            m_since = WallClock::min();
            return false;
        }
        if (m_since == WallClock::min() || !is_same(screen)){
            m_since = frame.timestamp;
        }
        m_screen = screen;
        m_frame = frame;
        return frame.timestamp - m_since >= hold;
    }

private:
    bool is_same(const CandyScreen& screen) const{
        if (screen.bag != m_screen.bag ||
            screen.message != m_screen.message ||
            screen.complete != m_screen.complete ||
            screen.question != m_screen.question ||
            screen.cursor.has_value() != m_screen.cursor.has_value()
        ){
            return false;
        }
        return !screen.cursor || is_same_place(*screen.cursor, *m_screen.cursor);
    }

private:
    const Accept& m_accept;
    CandyScreen m_screen;
    VideoSnapshot m_frame;
    WallClock m_since;
};


//  The bag that was open at the start.
class KnownBagDetector : public StaticScreenDetector{
public:
    KnownBagDetector(const std::vector<BagBars>& known)
        : m_known(known)
    {}
    virtual void make_overlays(VideoOverlaySet& items) const override{
        m_bag.make_overlays(items);
    }
    virtual bool detect(const ImageViewRGB32& screen) override{
        if (!m_bag.detect(screen)){
            return false;
        }
        const BagBars bars = read_bag_bars(screen);
        return std::any_of(m_known.begin(), m_known.end(), [&](const BagBars& known){
            return is_same_bag(known, bars);
        });
    }
private:
    const std::vector<BagBars>& m_known;
    BagDetector m_bag;
};
class KnownBagWatcher : public DetectorToFinder<KnownBagDetector>{
public:
    KnownBagWatcher(const std::vector<BagBars>& known)
        : DetectorToFinder("KnownBagWatcher", std::chrono::milliseconds(250), known)
    {}
};

//  The main menu, and not the bag: the cursor in the bag can be where the main
//  menu has one.
class MainMenuOnlyDetector : public MainMenuDetector{
public:
    MainMenuOnlyDetector(const std::vector<BagBars>& known)
        : MainMenuDetector(COLOR_RED)
        , m_bag(known)
    {}
    virtual bool detect(const ImageViewRGB32& screen) override{
        return !m_bag.detect(screen) && MainMenuDetector::detect(screen);
    }
private:
    KnownBagDetector m_bag;
};
class MainMenuOnlyWatcher : public DetectorToFinder<MainMenuOnlyDetector>{
public:
    MainMenuOnlyWatcher(const std::vector<BagBars>& known)
        : DetectorToFinder("MainMenuOnlyWatcher", std::chrono::milliseconds(250), known)
    {}
};

}



CandyUser::CandyUser(const ProgramInfo& info, VideoStream& stream, ProControllerContext& context)
    : m_info(info)
    , m_stream(stream)
    , m_context(context)
    , m_list_x(-1)
    , m_party_x(-1)
    , m_party_size(0)
    , m_path_known(false)
    , m_path_tabs(0)
    , m_path_rows(0)
{}

void CandyUser::fail(const std::string& message){
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        message,
        m_stream
    );
}

std::optional<CandyUser::Seen> CandyUser::look(std::chrono::milliseconds timeout, const Accept& accept){
    CandyScreenWatcher watcher(accept);
    m_context.wait_for_all_requests();
    //  Searching the whole screen for the cursor takes a while. 10 times a
    //  second is enough.
    const int ret = wait_until(
        m_stream, m_context,
        timeout,
        {{watcher, std::chrono::milliseconds(100)}}
    );
    if (ret < 0){
        return std::nullopt;
    }
    return Seen{watcher.screen(), watcher.frame()};
}


bool CandyUser::lists_look_alike() const{
    return m_party_x >= 0 && is_same_column(m_list_x, m_party_x);
}
bool CandyUser::is_in_bag(const CandyScreen& screen) const{
    return screen.bag && std::any_of(m_bars.begin(), m_bars.end(), [&](const BagBars& known){
        return is_same_bag(known, screen.bars);
    });
}
ImageRGB32 CandyUser::line_at(const VideoSnapshot& frame, const ImageFloatBox& cursor) const{
    //  To the right of the cursor: the picture of the item and its name, but not
    //  as far as the number that is left.
    ImageFloatBox box(m_list_x + 0.045, middle(cursor) - 0.028, 0.200, 0.056);
    return extract_box_reference(frame, box).copy();
}
CandyUser::Place CandyUser::place_of(const Seen& seen) const{
    if (!seen.screen.cursor){
        return Place::ELSEWHERE;
    }
    const ImageFloatBox& cursor = *seen.screen.cursor;
    if (is_same_column(cursor.x, m_list_x)){
        if (is_same_item_line(m_candy, line_at(seen.frame, cursor))){
            return Place::CANDY;
        }
        if (!lists_look_alike()){
            return Place::OTHER_ITEM;
        }
    }
    if (m_party_x >= 0 && is_same_column(cursor.x, m_party_x)){
        return Place::PARTY;
    }
    return Place::ELSEWHERE;
}


void CandyUser::remember_candy(){
    std::optional<Seen> first = look(std::chrono::seconds(5), [](const CandyScreen& screen){
        return screen.cursor ? std::chrono::milliseconds(300) : REFUSE;
    });
    if (!first){
        throw UserSetupError(
            m_stream.logger(),
            "The bag is not open. Open the bag from the main menu, put the cursor on the candy and start again."
        );
    }
    //  The list is on the left side. Elsewhere it is the menu of an item, the
    //  party or the main menu.
    if (first->screen.cursor->x > 0.20){
        throw UserSetupError(
            m_stream.logger(),
            "The cursor is not in the list of items of the bag. Open the bag from the main menu, put the cursor on the candy and start again."
        );
    }
    m_list_x = first->screen.cursor->x;
    m_candy = line_at(first->frame, *first->screen.cursor);
    m_bars = {first->screen.bars};
    m_stream.log("The cursor of the bag is at " + std::to_string(m_list_x) + ", " + std::to_string(middle(*first->screen.cursor)) + ".");

    //  If the line does not even look like itself, there is no point in going on.
    m_context.wait_for(std::chrono::milliseconds(500));
    std::optional<Seen> second = look(std::chrono::seconds(5), [](const CandyScreen& screen){
        return screen.cursor ? std::chrono::milliseconds(300) : REFUSE;
    });
    if (!second || place_of(*second) != Place::CANDY){
        fail("Unable to recognize the line of the candy in the bag.");
    }
}

bool CandyUser::enter_bag(size_t party_size){
    m_party_rows.clear();
    m_party_size = party_size;
    enter_bag_from_menu(m_info, m_stream, m_context);
    return search_candy();
}

bool CandyUser::search_candy(){
    const Accept any_cursor = [](const CandyScreen& screen){
        return screen.cursor ? std::chrono::milliseconds(250) : REFUSE;
    };
    auto on_candy = [&](std::chrono::milliseconds timeout){
        std::optional<Seen> seen = look(timeout, any_cursor);
        return seen && place_of(*seen) == Place::CANDY;
    };

    if (on_candy(std::chrono::seconds(3))){
        return true;
    }

    if (m_path_known){
        for (size_t c = 0; c < m_path_tabs; c++){
            pbf_press_dpad(m_context, DPAD_RIGHT, 160ms, 640ms);
        }
        for (size_t c = 0; c < m_path_rows; c++){
            pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 240ms);
        }
        if (on_candy(std::chrono::seconds(3))){
            return true;
        }
        return false;
    }

    //  The bag did not open where it was left. The candies are near the top of
    //  their part of the bag, so look at the first items of every part.
    const size_t TABS = 10;
    const size_t ROWS = 12;
    m_stream.log("The cursor is not on the candy. Searching the bag...", COLOR_ORANGE);
    for (size_t tab = 0; tab < TABS; tab++){
        for (size_t row = 0; row < ROWS; row++){
            if (on_candy(std::chrono::seconds(1))){
                m_stream.log("Found the candy: " + std::to_string(tab) + " to the right, " + std::to_string(row) + " down.");
                m_path_known = true;
                m_path_tabs = tab;
                m_path_rows = row;
                return true;
            }
            if (row + 1 < ROWS){
                pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 240ms);
            }
        }
        pbf_press_dpad(m_context, DPAD_RIGHT, 160ms, 640ms);
    }
    return false;
}

void CandyUser::leave_bag(){
    m_stream.log("Leaving the bag...");
    size_t nothing_seen = 0;
    for (size_t c = 0; c < 12; c++){
        MainMenuOnlyWatcher main_menu(m_bars);
        KnownBagWatcher bag(m_bars);
        m_context.wait_for_all_requests();
        const int ret = wait_until(
            m_stream, m_context,
            std::chrono::seconds(4),
            {main_menu, bag}
        );
        switch (ret){
        case 0:
            return;
        case 1:
            pbf_press_button(m_context, BUTTON_B, 160ms, 840ms);
            continue;
        default:
            nothing_seen++;
            if (nothing_seen >= 3){
                fail("Unable to get from the bag to the main menu.");
            }
        }
    }
    fail("Unable to close the bag.");
}


size_t CandyUser::open_party(){
    bool from_menu = false;
    for (size_t attempt = 0; attempt < 4; attempt++){
        std::optional<Seen> list = look(std::chrono::seconds(5), [](const CandyScreen& screen){
            return screen.cursor ? std::chrono::milliseconds(250) : REFUSE;
        });
        if (!list){
            if (from_menu || !MainMenuOnlyDetector(m_bars).detect(m_stream.video().snapshot())){
                fail("Unable to find the cursor in the bag.");
            }
            m_stream.log("The bag is closed. Opening it again.", COLOR_ORANGE);
            enter_bag_from_menu(m_info, m_stream, m_context);
            from_menu = true;
            continue;
        }
        Place place = place_of(*list);
        if (from_menu && place == Place::PARTY){
            //  The bag never opens with the party.
            place = Place::OTHER_ITEM;
        }
        switch (place){
        case Place::CANDY:
            break;
        case Place::OTHER_ITEM:
            return 0;
        default:
            //  A menu or the party is still open.
            pbf_press_button(m_context, BUTTON_B, 160ms, 640ms);
            continue;
        }
        const ImageFloatBox list_cursor = *list->screen.cursor;

        //  "Use this item" is the first line of the menu.
        pbf_press_button(m_context, BUTTON_A, 160ms, 240ms);
        std::optional<Seen> menu = look(std::chrono::seconds(3), [&](const CandyScreen& screen){
            if (screen.message){
                return std::chrono::milliseconds(200);
            }
            return screen.cursor && !is_same_place(*screen.cursor, list_cursor) ? std::chrono::milliseconds(300) : REFUSE;
        });
        if (!menu){
            m_stream.log("The menu of the candy did not open.", COLOR_ORANGE);
            continue;
        }
        if (menu->screen.message){
            fail("The game shows a message instead of the menu of the candy.");
        }
        const ImageFloatBox menu_cursor = *menu->screen.cursor;

        //  The party stands to the left of the items. If the cursor is there already, then this
        //  item has no menu.
        std::optional<Seen> party;
        if (menu_cursor.x < m_list_x - 0.03){
            party = std::move(menu);
        }else{
            pbf_press_button(m_context, BUTTON_A, 160ms, 240ms);
            party = look(std::chrono::seconds(5), [&](const CandyScreen& screen){
                if (screen.message){
                    return std::chrono::milliseconds(200);
                }
                return screen.cursor && !is_same_place(*screen.cursor, menu_cursor) ? std::chrono::milliseconds(400) : REFUSE;
            });
        }
        if (!party){
            m_stream.log("The party did not open.", COLOR_ORANGE);
            continue;
        }
        if (party->screen.message){
            fail("The game shows a message instead of the party. Is the cursor on a candy?");
        }

        const ImageFloatBox party_cursor = *party->screen.cursor;
        if (is_same_place(party_cursor, list_cursor) && place_of(*party) == Place::CANDY){
            m_stream.log("The menu of the candy closed again.", COLOR_ORANGE);
            continue;
        }

        m_party_x = party_cursor.x;
        if (!is_in_bag(party->screen)){
            m_bars.emplace_back(party->screen.bars);
        }
        if (party_row_at(m_party_rows, middle(party_cursor)) < 0){
            learn_party_rows(party_cursor);
        }
        return m_party_rows.size();
    }
    fail("Unable to open the party from the bag after 4 attempts.");
}

void CandyUser::learn_party_rows(const ImageFloatBox& cursor){
    ImageFloatBox last = cursor;
    for (size_t attempt = 0; attempt < 3; attempt++){
        //  Once around the party. Then it does not matter on which Pokemon the
        //  cursor starts and how far they are apart.
        std::vector<double> heights{middle(last)};
        size_t not_moved = 0;
        for (size_t c = 0; c < 12; c++){
            pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 240ms);
            std::optional<Seen> seen = look(std::chrono::seconds(3), [&](const CandyScreen& screen){
                return screen.cursor ? std::chrono::milliseconds(200) : REFUSE;
            });
            if (!seen){
                fail("Unable to find the cursor in the party.");
            }
            const ImageFloatBox now = *seen->screen.cursor;
            if (!is_same_column(now.x, m_party_x)){
                fail("The cursor left the party.");
            }
            if (is_same_place(now, last)){
                //  The end of the list, the only Pokemon, or a lost button.
                not_moved++;
                if (not_moved >= 2){
                    break;
                }
                continue;
            }
            not_moved = 0;
            last = now;
            const double height = middle(last);
            const bool known = std::any_of(heights.begin(), heights.end(), [&](double x){
                return std::abs(x - height) < 0.025;
            });
            if (known){
                break;
            }
            heights.emplace_back(height);
        }
        m_party_rows = party_rows(std::move(heights));

        std::string text = "The cursor of the party is at " + std::to_string(m_party_x) + ", with rows at";
        for (double row : m_party_rows){
            text += " " + std::to_string(row);
        }
        m_stream.log(text + ".");

        if (m_party_size == 0 || m_party_rows.size() == m_party_size){
            return;
        }
        m_stream.log("The party has " + std::to_string(m_party_size) + " " + STRING_POKEMON + ". Looking again.", COLOR_ORANGE);
    }
    fail(
        "Found " + std::to_string(m_party_rows.size()) + " " + STRING_POKEMON + " in the bag instead of the " +
        std::to_string(m_party_size) + " of the party."
    );
}

void CandyUser::move_to_slot(size_t slot){
    if (slot >= m_party_rows.size()){
        fail("The party in the bag has " + std::to_string(m_party_rows.size()) + " rows. Row " + std::to_string(slot + 1) + " is not there.");
    }
    for (size_t c = 0; c < 15; c++){
        std::optional<Seen> seen = look(std::chrono::seconds(3), [&](const CandyScreen& screen){
            return screen.cursor && is_same_column(screen.cursor->x, m_party_x) ? std::chrono::milliseconds(200) : REFUSE;
        });
        if (!seen){
            fail("Unable to find the cursor in the party.");
        }
        const int row = party_row_at(m_party_rows, middle(*seen->screen.cursor));
        if (row == (int)slot){
            return;
        }
        //  Not on a Pokemon of the party: go up, back to them.
        pbf_press_dpad(m_context, row >= 0 && row < (int)slot ? DPAD_DOWN : DPAD_UP, 160ms, 160ms);
    }
    fail("Unable to move the cursor to the " + STRING_POKEMON + " in the party.");
}


CandyUser::Result CandyUser::use(size_t slot, uint16_t amount){
    Result ret;
    std::optional<Seen> start = look(std::chrono::seconds(5), [](const CandyScreen& screen){
        return screen.cursor ? std::chrono::milliseconds(250) : REFUSE;
    });
    if (!start || place_of(*start) != Place::PARTY || lists_look_alike()){
        if (open_party() == 0){
            m_stream.log("The cursor is no longer on the candy. They are used up.", COLOR_ORANGE);
            return ret;
        }
    }

    const Accept any_message = [](const CandyScreen& screen){
        return screen.message ? std::chrono::milliseconds(100) : REFUSE;
    };

    bool answered = false;
    for (size_t attempt = 0; attempt < 3 && !answered; attempt++){
        move_to_slot(slot);
        m_stream.log("Giving " + std::to_string(amount) + " to slot " + std::to_string(slot + 1) + " of the party.");

        //  This asks how many. With one candy left it may not ask.
        pbf_press_button(m_context, BUTTON_A, 160ms, 340ms);
        answered = look(std::chrono::milliseconds(700), any_message).has_value();
        if (answered){
            if (amount > 1){
                m_stream.log("The game used one candy without asking how many. Was it the last one?", COLOR_ORANGE);
            }
            break;
        }

        for (uint16_t c = 1; c < amount; c++){
            pbf_press_dpad(m_context, DPAD_UP, 120ms, 120ms);
        }
        //  If the question did not come up, then this moved the cursor through
        //  the party.
        if (amount > 1){
            std::optional<Seen> check = look(std::chrono::milliseconds(600), [&](const CandyScreen& screen){
                return screen.cursor && is_same_column(screen.cursor->x, m_party_x) &&
                    party_row_at(m_party_rows, middle(*screen.cursor)) != (int)slot
                    ? std::chrono::milliseconds(200) : REFUSE;
            });
            if (check){
                m_stream.log("The game did not ask how many.", COLOR_ORANGE);
                continue;
            }
        }

        //  More than once: if the first press of all was lost, then this only
        //  opens the question.
        for (size_t c = 0; c < 3 && !answered; c++){
            pbf_press_button(m_context, BUTTON_A, 160ms, 340ms);
            answered = look(std::chrono::seconds(4), any_message).has_value();
        }
        break;
    }
    if (!answered){
        fail("The candy could not be used: no message came.");
    }

    ret = finish_messages();
    ret.used = true;

    if (lists_look_alike()){
        //  Back to the list of items, where the line of the candy tells where
        //  the cursor is. If the game went back by itself and there are no
        //  candies left, then this closes the bag. open_party() sees that.
        std::optional<Seen> end = look(std::chrono::seconds(3), [](const CandyScreen& screen){
            return screen.cursor ? std::chrono::milliseconds(250) : REFUSE;
        });
        if (end && place_of(*end) != Place::CANDY){
            pbf_press_button(m_context, BUTTON_B, 160ms, 640ms);
        }
    }
    return ret;
}


CandyUser::Result CandyUser::finish_messages(){
    Result ret;
    const WallClock deadline = current_time() + std::chrono::minutes(5);

    //  The level goes up inside the bag. Only the evolution has a screen of its
    //  own, and it takes a while. So a short time without the bag, such as
    //  something that covers the header, does not count.
    const std::chrono::milliseconds SHORTEST_EVOLUTION(5000);
    WallClock bag_seen = current_time();
    std::chrono::milliseconds without_bag(0);

    size_t nothing_seen = 0;
    size_t questions = 0;
    while (current_time() < deadline){
        std::optional<Seen> seen = look(std::chrono::seconds(5), [&](const CandyScreen& screen){
            const WallClock now = current_time();
            if (is_in_bag(screen)){
                bag_seen = now;
            }else{
                without_bag = std::max(without_bag, std::chrono::duration_cast<std::chrono::milliseconds>(now - bag_seen));
            }
            if (screen.message){
                //  A message that is still being written, or that goes away by
                //  itself.
                return std::chrono::milliseconds(screen.complete || screen.question ? 200 : 2000);
            }
            //  The bag can be visible for a moment between two messages and
            //  before the evolution starts.
            return screen.cursor ? std::chrono::milliseconds(1500) : REFUSE;
        });

        if (!seen){
            //  The evolution is going on, or a screen of the Pokedex waits for
            //  a button. B would stop the evolution. A does not.
            nothing_seen++;
            if (nothing_seen >= 18){
                break;
            }
            pbf_press_button(m_context, BUTTON_A, 160ms, 240ms);
            continue;
        }
        nothing_seen = 0;

        if (seen->screen.question){
            //  Whether to replace a move by a new one. No.
            m_stream.log("Detected a question. Answering no.");
            questions++;
            if (questions >= 40){
                break;
            }
            pbf_press_button(m_context, BUTTON_B, 160ms, 640ms);
            continue;
        }
        if (seen->screen.message){
            if (!is_in_bag(seen->screen)){
                //  The last one of these says what it evolved into.
                ret.picture = seen->frame;
            }
            pbf_press_button(m_context, BUTTON_A, 160ms, 240ms);
            continue;
        }

        ret.evolved = ret.picture && without_bag >= SHORTEST_EVOLUTION;
        m_stream.log(
            std::string(ret.evolved ? "It evolved." : "It did not evolve.") +
            " The bag was not visible for " + std::to_string(without_bag.count()) + " ms.",
            ret.evolved ? COLOR_BLUE : COLOR_BLACK
        );
        if (!ret.evolved){
            ret.picture = VideoSnapshot();
        }
        return ret;
    }
    fail("The messages after the candy did not end.");
}




void for_each_box_column(
    ProgramEnvironment& env, VideoStream& stream, ProControllerContext& context,
    EventNotificationOption& notification,
    uint8_t boxes,
    const std::function<bool(uint8_t box, uint8_t column, uint8_t count)>& work,
    const std::function<void()>& box_done
){
    const ProgramInfo& info = env.program_info();

    auto check_party = [&]{
        if (check_empty_slots_in_party(info, stream, context) != 5){
            throw UserSetupError(
                stream.logger(),
                "Your party should have one " + STRING_POKEMON + " and 5 empty slots."
            );
        }
    };
    auto read_box = [&]{
        //  The cursor would make an empty slot look like a filled one.
        move_box_cursor(info, stream, context, BoxCursorLocation::PARTY, 0, 0);
        //  The pictures of the Pokemon load slowly.
        context.wait_for(std::chrono::milliseconds(2000));

        BoxSlots slots;
        const VideoSnapshot screen = stream.video().snapshot();
        for (uint8_t column = 0; column < 6; column++){
            for (uint8_t row = 0; row < 5; row++){
                slots[column][row] = !BoxEmptySlotDetector(BoxCursorLocation::SLOTS, row, column).detect(screen);
            }
        }
        return slots;
    };

    //  This also works from the main menu.
    enter_box_system_from_overworld(info, stream, context);
    check_party();

    for (uint8_t box = 0; box < boxes; box++){
        if (box > 0){
            move_to_right_box(context);
        }
        const BoxSlots slots = read_box();

        for (uint8_t column = 0; column < 6; column++){
            const int count = pokemon_in_column(slots, column);
            if (count == 0){
                stream.log("Column " + std::to_string(column + 1) + " is empty.");
                continue;
            }
            if (count < 0){
                throw UserSetupError(
                    stream.logger(),
                    "The first slot of column " + std::to_string(column + 1) + " is empty, but not the slots under it. "
                    "Fill the columns from the top."
                );
            }

            load_one_column_to_party(env, stream, context, notification, column, false);
            const int loaded = 5 - (int)check_empty_slots_in_party(info, stream, context);
            if (loaded != count){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Expected " + std::to_string(count) + " " + STRING_POKEMON + " from the box in the party, but there are " + std::to_string(loaded) + ".",
                    stream
                );
            }

            enter_menu_from_box_system(info, stream, context, -1);
            const bool go_on = work(box, column, (uint8_t)count);

            enter_box_system_from_overworld(info, stream, context);
            unload_one_column_from_party(env, stream, context, notification, column, false);
            check_party();
            if (!go_on){
                return;
            }
        }
        box_done();
    }
}




namespace{

class Test_CandyRoutines : public UnitTest{
public:
    Test_CandyRoutines()
        : UnitTest("PokemonSV::CandyRoutines - rows of the party, lines of the bag and columns of a box")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  The cursor started in the middle and went around.
        std::vector<double> rows = party_rows({0.55, 0.66, 0.20, 0.317, 0.433});
        check(rows.size() == 5 && rows.front() == 0.20 && rows.back() == 0.66, "five rows from top to bottom");
        check(party_row_at(rows, 0.436) == 2, "a row that is seen a little lower");
        check(party_row_at(rows, 0.90) == -1, "a height without a row");
        check(party_rows({0.3}).size() == 1, "one Pokemon");
        check(party_rows({}).empty(), "no Pokemon");
        check(party_rows({0.20, 0.32, 0.44, 0.93}).size() == 3, "Koraidon has a place of its own");
        check(party_rows({0.10, 0.20, 0.30, 0.40, 0.50, 0.60, 0.70}).size() == 6, "never more than six");
        check(party_rows({0.20, 0.21, 0.32}).size() == 2, "the same row twice");
        check(party_rows({0.20, 0.44, 0.56, 0.68}).size() == 1, "the second row was missed");

        //  Letters as blocks of 20 x 28.
        auto line = [](std::vector<int> letters, size_t down){
            ImageRGB32 image(384, 60);
            image.fill(0xffffd000);
            for (size_t c = 0; c < letters.size(); c++){
                for (size_t y = 0; y < 28; y++){
                    for (size_t x = 0; x < 20; x++){
                        const bool ink = letters[c] == 0 ? x < 4 || y >= 24 : x == y * 20 / 28 || x + 2 > 20 - y * 20 / 28;
                        if (ink){
                            image.pixel(20 + 26 * c + x, 14 + down + y) = 0xff000000;
                        }
                    }
                }
            }
            return image;
        };
        const ImageRGB32 candy = line({0, 1, 0}, 0);
        check(is_same_item_line(candy, candy), "the same line");
        check(is_same_item_line(candy, line({0, 1, 0}, 2)), "the same line, 2 pixels lower");
        check(!is_same_item_line(candy, line({0, 1, 0, 0}, 0)), "one letter more");
        check(!is_same_item_line(candy, line({0, 1, 1}, 0)), "another letter");
        check(!is_same_item_line(candy, line({}, 0)), "an empty line");
        check(!is_same_item_line(candy, ImageRGB32(100, 60)), "another size");
        check(!is_same_item_line(candy, ImageRGB32()), "no picture");

        //  The bag, darker, a light blue picture and the bag in another color.
        const BagBars bag{{14, 40, 71}, {14, 41, 71}, {60, 16, 92}};
        check(is_same_bag(bag, bag), "the same bag");
        check(is_same_bag(bag, {{7, 20, 36}, {7, 20, 36}, {31, 8, 47}}), "the bag behind something");
        check(!is_same_bag(bag, {{170, 200, 255}, {170, 200, 255}, {170, 200, 255}}), "a light blue picture");
        check(!is_same_bag(bag, {{14, 40, 71}, {14, 41, 71}, {21, 42, 94}}), "another bar at the bottom");
        check(!is_same_bag(bag, {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}), "a black screen");

        BoxSlots slots{};
        slots[1] = {true, true, true, true, true};
        slots[2] = {true, false, true, false, false};
        slots[3] = {false, true, true, false, false};
        check(pokemon_in_column(slots, 0) == 0, "an empty column");
        check(pokemon_in_column(slots, 1) == 5, "a full column");
        check(pokemon_in_column(slots, 2) == 2, "a column with a gap");
        check(pokemon_in_column(slots, 3) == -1, "a column that does not start at the top");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_CandyRoutines(UnitTestDatabase& database){
    database.add<Test_CandyRoutines>();
}


}
}
}
