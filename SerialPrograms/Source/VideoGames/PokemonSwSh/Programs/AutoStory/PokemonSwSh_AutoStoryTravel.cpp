/*  PokemonSwSh AutoStory: trains, taxis and people to ask
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <numbers>
#include <vector>
#include "Common/Cpp/Color.h"
#include "PokemonSwSh_AutoStoryImage.h"
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryTravel.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using namespace StoryImage;
using Pokemon::StoryFailure;


//
//  A list of answers
//

namespace{


//  The game asks with a white card over the right end of the text box. Its last
//  row and its right edge are always in the same place, and it grows to the top
//  and to the left. The highlighted answer is white on a pill, whose grey goes
//  up and down between almost black and 90.
constexpr int CARD_BOTTOM = 844;
constexpr int ROW_HEIGHT = 60;
constexpr int LAST_ROW = 790;
//  From the middle of the first row up to the edge of the card.
constexpr int CARD_TOP_MARGIN = 56;

//  The part of the card that it always covers, however short its answers are.
constexpr int CARD_X = 1400;
constexpr int CARD_W = 140;
//  To the right of the longest answer.
constexpr int ROW_END_X = 1548;
constexpr int ROW_END_W = 16;

constexpr double MAX_PILL = 110;
//  White is 225 to 227 on the darkest capture card.
constexpr double MIN_CARD = 205;
constexpr double MAX_SPREAD = 20;
//  Of the letters of an answer, in pixels.
constexpr int MIN_LETTER_ON_PILL = 170;
constexpr double MIN_INK = 120;

bool is_pill(const ImageStats& color){
    return color.stddev.sum() <= MAX_SPREAD && all_at_most(color.average, MAX_PILL);
}
//  "white" is what white_limit() says of the frame.
bool is_card(const ImageStats& color, double white){
    return color.stddev.sum() <= MAX_SPREAD && all_at_least(color.average, white);
}

//  Where the card starts, seen along its bottom.
int find_card_left(const ImageViewRGB32& frame, double white){
    constexpr int STEP = 4;
    constexpr int FARTHEST = 800;
    int left = CARD_X;
    while (left > FARTHEST && is_card(stats(frame, {left - STEP, CARD_BOTTOM - 18, STEP, 10}), white)){
        left -= STEP;
    }
    return left;
}

bool has_text(const ImageViewRGB32& frame, int left, int row_y, bool highlighted){
    //  The first letter comes 35 after the start of the card, and the cursor
    //  ends before it.
    const int from = left + 30;
    const Box box{from, row_y - 22, ROW_END_X - from, 44};
    const double ink = share(frame, box, [=](Color pixel){
        const int low = std::min({pixel.red(), pixel.green(), pixel.blue()});
        const int high = std::max({pixel.red(), pixel.green(), pixel.blue()});
        return highlighted ? low >= MIN_LETTER_ON_PILL : high <= (int)MAX_PILL;
    });
    return ink * box.w * box.h >= MIN_INK;
}

//  The highlighted answer, from 0, of a card with so many of them.
std::optional<size_t> read_answers(const ImageViewRGB32& frame, size_t rows){
    const int first_row = LAST_ROW - ROW_HEIGHT * ((int)rows - 1);
    const int top = first_row - CARD_TOP_MARGIN;
    const double white = white_limit(frame, MIN_CARD);
    if (!is_card(stats(frame, {CARD_X, top + 8, CARD_W, 12}), white) ||
        !is_card(stats(frame, {CARD_X, CARD_BOTTOM - 20, CARD_W, 14}), white) ||
        //  A card with more rows goes on there.
        is_card(stats(frame, {ROW_END_X, top - 34, ROW_END_W, 20}), white)
    ){
        return std::nullopt;
    }
    std::optional<size_t> highlighted;
    for (size_t row = 0; row < rows; row++){
        const ImageStats end = stats(frame, {ROW_END_X, first_row + ROW_HEIGHT * (int)row - 10, ROW_END_W, 20});
        if (is_pill(end) && !highlighted){
            highlighted = row;
        }else if (!is_card(end, white)){
            return std::nullopt;
        }
    }
    if (!highlighted){
        return std::nullopt;
    }
    const int left = find_card_left(frame, white);
    for (size_t row = 0; row < rows; row++){
        if (!has_text(frame, left, first_row + ROW_HEIGHT * (int)row, row == *highlighted)){
            return std::nullopt;
        }
    }
    return highlighted;
}


}   //  namespace


//
//  Trains
//

std::optional<size_t> read_station_menu(const ImageViewRGB32& frame){
    return read_answers(frame, 3);
}

namespace{

constexpr Milliseconds LIST_TIMEOUT = 20s;
constexpr Milliseconds TALK_RELEASE = 1000ms;
constexpr Milliseconds CURSOR_RELEASE = 450ms;
//  Looks without a text, 300 ms apart, before the talk is seen as over.
constexpr size_t MAX_IDLE = 10;
constexpr size_t MAX_CURSOR_PRESSES = 4;
//  Both lists have the place to go to on their second row.
constexpr size_t PLACE_ROW = 1;

struct Train{
    const char* place;
    //  Why the list may not come. Can be empty.
    const char* why_no_list;
};

//  Talks until the list shows, and sets "row" to its highlighted row.
StoryResult ask_for_stations(
    SwShStoryBackend& backend, const Train& train,
    const std::function<std::optional<size_t>()>& station_row, size_t& row
){
    const WallClock deadline = backend.now() + backend.fitted_timeout(LIST_TIMEOUT);
    bool talked = false;
    size_t idle = 0;
    while (true){
        //  Before the list: A on a list that came in between would take its first
        //  place, which is another train.
        const bool text = backend.read_screen().dialog != StoryDialog::NONE;
        if (const std::optional<size_t> found = station_row()){
            row = *found;
            return std::nullopt;
        }
        if (backend.now() >= deadline){
            return StoryFailure{
                .code = "station_menu_not_shown",
                .detail = std::format("the list of stations did not come{}", train.why_no_list)
            };
        }
        if (text || !talked){
            backend.tap(BUTTON_A, TALK_RELEASE);
            talked = true;
            idle = 0;
        }else if (idle >= MAX_IDLE){
            return StoryFailure{
                .code = "attendant_no_dialog",
                .detail = std::format("the attendant of the station did not ask where to go{}", train.why_no_list)
            };
        }else{
            backend.wait(300ms);
            idle++;
        }
    }
}

StoryResult board_train(
    SwShStoryBackend& backend, const Train& train,
    const std::function<std::optional<size_t>()>& station_row
){
    size_t row = 0;
    if (StoryResult failure = ask_for_stations(backend, train, station_row, row)){
        return failure;
    }
    backend.log(std::format("Train: to {}.", train.place));
    //  A press can get lost, and the first row is another train.
    for (size_t presses = 0; row != PLACE_ROW; presses++){
        if (presses >= MAX_CURSOR_PRESSES){
            return StoryFailure{
                .code = "station_menu_stuck",
                .detail = std::format("the cursor did not go to {} in the list of stations", train.place)
            };
        }
        backend.tap(row < PLACE_ROW ? DPAD_DOWN : DPAD_UP, CURSOR_RELEASE);
        row = station_row().value_or(PLACE_ROW);
    }
    backend.tap(BUTTON_A, TALK_RELEASE);
    return std::nullopt;
}

}   //  namespace

StoryResult board_crown_tundra_train(
    SwShStoryBackend& backend, const std::function<std::optional<size_t>()>& station_row
){
    return board_train(
        backend,
        Train{
            .place = "the Crown Tundra",
            .why_no_list = ". Most likely this game does not have the expansion The Crown Tundra (Expansion Pass), "
                "which the story needs here",
        },
        station_row
    );
}

StoryResult board_wild_area_train(
    SwShStoryBackend& backend, const std::function<std::optional<size_t>()>& station_row
){
    return board_train(backend, Train{.place = "the Wild Area", .why_no_list = ""}, station_row);
}


//
//  The Max Lair
//

bool story_yes_highlighted(const ImageViewRGB32& frame){
    //  Yes is the first of two answers in every language.
    return read_answers(frame, 2) == (size_t)0 &&
        read_story_screen(frame).dialog != StoryDialog::NONE;
}

namespace{

constexpr Milliseconds ANSWER_RELEASE = 450ms;
constexpr Milliseconds QUESTION_TIMEOUT = 4s;
//  The question has to be written out before its answers come.
constexpr Milliseconds YES_TIMEOUT = 8s;
constexpr Milliseconds SCENE_TIMEOUT = 85s;
constexpr size_t MAX_YES_PRESSES = 4;

//  Where the scientist is when A did not reach her.
constexpr double SCIENTIST_DEGREES = 330;
constexpr Milliseconds SCIENTIST_TURN = 150ms;

bool a_opens_text(SwShStoryBackend& backend, const std::function<bool()>& yes_highlighted){
    backend.tap(BUTTON_A, ANSWER_RELEASE);
    return backend.wait_for(QUESTION_TIMEOUT, [&]{
        return backend.read_screen().dialog != StoryDialog::NONE || yes_highlighted();
    });
}

//  Leaves her question with Yes highlighted.
StoryResult ask_scientist(SwShStoryBackend& backend, const std::function<bool()>& yes_highlighted){
    if (!a_opens_text(backend, yes_highlighted)){
        backend.log_detail("Max Lair: nobody there. Turning to the scientist.");
        backend.stick(SCIENTIST_DEGREES, SCIENTIST_TURN, ANSWER_RELEASE, Pokemon::StoryPace::WALK);
        if (!a_opens_text(backend, yes_highlighted)){
            return StoryFailure{.code = "expected_question_missing", .detail = "the scientist of the Max Lair did not start to talk"};
        }
    }
    const WallClock deadline = backend.now() + backend.fitted_timeout(YES_TIMEOUT);
    while (!yes_highlighted()){
        if (backend.now() >= deadline){
            return StoryFailure{.code = "expected_yes_missing", .detail = "the scientist of the Max Lair did not ask a question with Yes"};
        }
        if (backend.read_screen().dialog == StoryDialog::NONE){
            backend.wait(250ms);
            continue;
        }
        backend.tap(BUTTON_A, ANSWER_RELEASE);
        //  Another A too soon would answer before Yes was seen.
        backend.wait_for(1s, yes_highlighted);
    }
    return std::nullopt;
}

StoryResult answer_yes(SwShStoryBackend& backend, const std::function<bool()>& yes_highlighted){
    for (size_t presses = 0; presses < MAX_YES_PRESSES; presses++){
        backend.tap(BUTTON_A, ANSWER_RELEASE);
        //  The B of the scene would turn a question that is still there into No.
        if (backend.wait_for(1500ms, [&]{ return !yes_highlighted(); })){
            return std::nullopt;
        }
    }
    return StoryFailure{.code = "yes_not_taken", .detail = "A on Yes did not answer the scientist of the Max Lair"};
}

//  With B: it goes through text and closes the cards of an explanation, but
//  accepts nothing.
StoryResult hear_scene(SwShStoryBackend& backend){
    const WallClock deadline = backend.now() + backend.fitted_timeout(SCENE_TIMEOUT);
    //  Presses in a row without a text on the screen.
    size_t quiet = 0;
    while (true){
        const StoryScreen screen = backend.read_screen();
        if (screen.main_menu){
            return close_story_menu(backend);
        }
        if (backend.now() >= deadline){
            return StoryFailure{.code = "scene_timeout", .detail = "the explanation of the Max Lair did not end"};
        }
        const bool text = screen.dialog != StoryDialog::NONE;
        if (quiet >= 2 && !text){
            StoryResult failure;
            if (story_control_is_free(backend, failure) || failure){
                return failure;
            }
            quiet = 0;
            continue;
        }
        backend.tap(BUTTON_B, ANSWER_RELEASE);
        quiet = text ? 0 : quiet + 1;
    }
}

}   //  namespace

StoryResult hear_max_lair_explanation(
    SwShStoryBackend& backend, const std::function<bool()>& yes_highlighted
){
    if (StoryResult failure = ask_scientist(backend, yes_highlighted)){
        return failure;
    }
    if (StoryResult failure = answer_yes(backend, yes_highlighted)){
        return failure;
    }
    return hear_scene(backend);
}


//
//  The clock of the Crown Tundra's station
//

namespace{

//  A neon sign, day and night: a round face of white with a touch of pink in a
//  pink ring, on a wall that the light makes a dull blue. Its middle is looked
//  for in the part of the screen where the station can be, 56 x 56 around it.
const Box CLOCK_AREA{400, 40, 1100, 360};
constexpr double CLOCK_HALF = 28;

//  Points on three circles, by their radius: on the face, on the ring and on
//  the wall.
constexpr double FACE_RADIUS = 8;
constexpr double RING_RADIUS = 14;
constexpr double WALL_RADIUS = 23;
constexpr size_t FACE_POINTS = 8;
constexpr size_t CIRCLE_POINTS = 16;
constexpr size_t MIN_FACE_POINTS = 6;
constexpr size_t MAX_CIRCLE_MISSES = 3;

//  How large it can be: it depends on where the player stands.
constexpr double CLOCK_SIZES[] = {0.8, 0.9, 1.0, 1.12, 1.25};
constexpr int CLOCK_STEP = 2;

struct Rgb{
    int r = 0;
    int g = 0;
    int b = 0;
};
bool is_ring(const Rgb& color){
    return color.r - color.g >= 45 && color.b - color.g >= 15 && color.r - color.b >= -15;
}
bool is_wall(const Rgb& color){
    return color.b - color.r >= 5 && std::abs(color.r - color.g) <= 25;
}

struct Offset{
    int x;
    int y;
};
std::vector<Offset> circle(double radius, size_t points, double scale_x, double scale_y){
    std::vector<Offset> ret;
    for (size_t c = 0; c < points; c++){
        //  Far apart from each other, so that a wrong place fails soon.
        const double turn = (double)(c * 5 % points) / (double)points * 2 * std::numbers::pi;
        ret.push_back(Offset{
            (int)std::lround(std::sin(turn) * radius * scale_x),
            (int)std::lround(std::cos(turn) * radius * scale_y),
        });
    }
    return ret;
}

//  Looks for a clock of one size.
class ClockFinder{
public:
    ClockFinder(const ImageViewRGB32& frame, double size)
        : m_frame(frame)
        , m_scale_x((double)frame.width() / FRAME_WIDTH)
        , m_scale_y((double)frame.height() / FRAME_HEIGHT)
        , m_face(circle(FACE_RADIUS * size, FACE_POINTS, m_scale_x, m_scale_y))
        , m_ring(circle(RING_RADIUS * size, CIRCLE_POINTS, m_scale_x, m_scale_y))
        , m_wall(circle(WALL_RADIUS * size, CIRCLE_POINTS, m_scale_x, m_scale_y))
    {}

    //  How well a clock with its middle there stands out. 0: there is none.
    double contrast(int x, int y) const{
        const int at_x = (int)(x * m_scale_x);
        const int at_y = (int)(y * m_scale_y);
        const std::optional<Rgb> ring = average(m_ring, at_x, at_y, is_ring);
        if (!ring){
            return 0;
        }
        const std::optional<Rgb> wall = average(m_wall, at_x, at_y, is_wall);
        if (!wall){
            return 0;
        }
        size_t bright = 0;
        int green = 0;
        for (const Offset& offset : m_face){
            const Rgb color = pixel(at_x + offset.x, at_y + offset.y);
            bright += color.g >= ring->g + 35 && color.b >= ring->b + 15;
            green += color.g;
        }
        if (bright < MIN_FACE_POINTS){
            return 0;
        }
        return (ring->r - ring->g) - (wall->r - wall->g) + (green / (int)FACE_POINTS - ring->g);
    }

private:
    Rgb pixel(int x, int y) const{
        const int right = (int)m_frame.width() - 1;
        const int bottom = (int)m_frame.height() - 1;
        const Color color(m_frame.pixel((size_t)std::clamp(x, 0, right), (size_t)std::clamp(y, 0, bottom)));
        return Rgb{color.red(), color.green(), color.blue()};
    }
    //  None: too much of the circle has another color.
    std::optional<Rgb> average(const std::vector<Offset>& points, int x, int y, bool (*test)(const Rgb& color)) const{
        size_t misses = 0;
        Rgb sum;
        for (const Offset& offset : points){
            const Rgb color = pixel(x + offset.x, y + offset.y);
            misses += !test(color);
            if (misses > MAX_CIRCLE_MISSES){
                return std::nullopt;
            }
            sum.r += color.r;
            sum.g += color.g;
            sum.b += color.b;
        }
        const int count = (int)points.size();
        return Rgb{sum.r / count, sum.g / count, sum.b / count};
    }

    const ImageViewRGB32& m_frame;
    const double m_scale_x;
    const double m_scale_y;
    const std::vector<Offset> m_face;
    const std::vector<Offset> m_ring;
    const std::vector<Offset> m_wall;
};

}   //  namespace

std::optional<double> find_station_clock(const ImageViewRGB32& frame){
    if (!frame){
        return std::nullopt;
    }
    double best = 0;
    double best_x = 0;
    for (const double size : CLOCK_SIZES){
        const ClockFinder finder(frame, size);
        const int half = (int)CLOCK_HALF;
        for (int y = CLOCK_AREA.y + half; y <= CLOCK_AREA.y + CLOCK_AREA.h - half; y += CLOCK_STEP){
            for (int x = CLOCK_AREA.x + half; x <= CLOCK_AREA.x + CLOCK_AREA.w - half; x += CLOCK_STEP){
                const double contrast = finder.contrast(x, y);
                if (contrast > best){
                    best = contrast;
                    best_x = x;
                }
            }
        }
    }
    return best > 0 ? std::optional<double>(best_x - CLOCK_HALF) : std::nullopt;
}

namespace{

//  Where the clock has to be for the door to be straight ahead.
constexpr double CLOCK_TARGET = 882;
constexpr double CLOCK_TOLERANCE = 30;
constexpr size_t MAX_CAMERA_TAPS = 10;
//  A little less than it takes, so that a tap does not go too far.
constexpr double TAP_MS_PER_100_PIXELS = 35;
constexpr Milliseconds SHORTEST_TAP = 30ms;
constexpr Milliseconds LONGEST_TAP = 250ms;
//  The camera swings on for a moment.
constexpr Milliseconds CAMERA_SETTLE = 300ms;

}   //  namespace

StoryResult aim_camera_at_station(
    SwShStoryBackend& backend, const std::function<std::optional<double>()>& clock_x
){
    for (size_t taps = 0;; taps++){
        std::optional<double> x;
        backend.wait_for(500ms, [&]{
            x = clock_x();
            return x.has_value();
        });
        if (!x){
            return StoryFailure{.code = "landmark_not_seen", .detail = "the clock of the Crown Tundra's station is not in view"};
        }
        const double off = *x - CLOCK_TARGET;
        if (std::abs(off) <= CLOCK_TOLERANCE){
            backend.log_detail(std::format("Camera: the station's clock is at {:.0f}, which is straight ahead.", *x));
            return std::nullopt;
        }
        if (taps >= MAX_CAMERA_TAPS){
            return StoryFailure{
                .code = "camera_not_aimed",
                .detail = std::format(
                    "the clock of the Crown Tundra's station is at {:.0f} instead of {:.0f} after {} turns of the camera",
                    *x, CLOCK_TARGET, taps
                )
            };
        }
        const Milliseconds hold = std::clamp(
            Milliseconds((int64_t)(std::abs(off) * TAP_MS_PER_100_PIXELS / 100)), SHORTEST_TAP, LONGEST_TAP
        );
        backend.log_detail(std::format(
            "Camera: the station's clock is at {:.0f} instead of {:.0f}: {} for {} ms.",
            *x, CLOCK_TARGET, off > 0 ? "right" : "left", hold.count()
        ));
        //  To the right, what is in view goes to the left.
        backend.turn_camera(off > 0 ? 1 : -1, hold, CAMERA_SETTLE);
    }
}


//
//  The Gym Challenge
//

namespace{

//  The keypad is the Switch's own, in one of the console's two themes.
const Box KEYPAD_DIGITS{540, 580, 820, 380};
//  The OK key, below its letters. It is grey until there is a number.
const Box KEYPAD_OK{1420, 880, 110, 40};
constexpr double MIN_DIGITS = 0.55;
//  Light keys are 235, and dark ones 45 to 70. Between capture cards that goes
//  from 211 to 255, and from 24 to 77.
constexpr int LIGHT_ABOVE = 190;
constexpr int DARK_ABOVE = 18;
constexpr int DARK_BELOW = 135;
constexpr double MAX_OK_SPREAD = 30;

double share_of_grey(const ImageViewRGB32& frame, const Box& box, int above, int below){
    return share(frame, box, [=](Color pixel){
        const int red = pixel.red();
        const int green = pixel.green();
        const int blue = pixel.blue();
        return std::abs(red - green) < 15 && std::abs(green - blue) < 15 && above < red && red < below;
    });
}

constexpr Milliseconds KEYPAD_TIMEOUT = 120s;
constexpr Milliseconds KEY_HOLD = 100ms;

}   //  namespace

bool uniform_number_can_be_confirmed(const ImageViewRGB32& frame){
    const bool light = share_of_grey(frame, KEYPAD_DIGITS, LIGHT_ABOVE, 256) > MIN_DIGITS;
    if (!light && share_of_grey(frame, KEYPAD_DIGITS, DARK_ABOVE, DARK_BELOW) <= MIN_DIGITS){
        return false;
    }
    const ImageStats ok = stats(frame, KEYPAD_OK);
    if (ok.stddev.sum() > MAX_OK_SPREAD){
        return false;
    }
    const bool teal = ok.average.r <= 60 && ok.average.g >= 200 && ok.average.b >= 160;
    const bool blue = ok.average.r <= 100 && ok.average.g <= 150 && ok.average.b >= 200;
    return teal || (light && blue);
}

StoryResult enter_uniform_number(
    SwShStoryBackend& backend, const std::function<bool()>& can_be_confirmed
){
    const WallClock deadline = backend.now() + backend.fitted_timeout(KEYPAD_TIMEOUT);
    //  Through the talk, and then onto the 1 that the keypad starts on.
    while (!can_be_confirmed()){
        if (backend.now() >= deadline){
            return StoryFailure{.code = "keypad_not_seen", .detail = "the keypad for the number on the uniform did not show"};
        }
        backend.press(BUTTON_A, KEY_HOLD, 600ms);
    }
    backend.press(BUTTON_PLUS, KEY_HOLD, 1500ms);
    backend.log("Gym Challenge: signed up with number 1.");
    return std::nullopt;
}


//
//  The Flying Taxi
//

namespace{

struct TaxiPlace{
    const char* name;
    StoryTaxiStop stop;
    //  On the Town Map before it scrolls.
    double x;
    double y;
};
//  Where the cursor of the Town Map starts in that town. Of Motostoke: where the
//  taxi stops, at its stadium.
constexpr TaxiPlace TAXI_PLACES[] = {
    {"turffield",                       StoryTaxiStop::TURFFIELD,               435,    540},
    {"motostoke",                       StoryTaxiStop::MOTOSTOKE,               936,    846},
    {"motostoke_west_pokemon_center",   StoryTaxiStop::MOTOSTOKE_WEST_CENTER,   680,    846},
    {"hulbury",                         StoryTaxiStop::HULBURY,                 1359,   540},
    {"motostoke_outskirts",             StoryTaxiStop::MOTOSTOKE_OUTSKIRTS,     1236,   846},
};
//  It starts at once and does not snap to anything on its way.
constexpr double MAP_PIXELS_PER_MS = 1.6;
constexpr Milliseconds MAP_CURSOR_SETTLE = 800ms;
constexpr Milliseconds TAXI_QUESTION = 1500ms;
constexpr Milliseconds FLIGHT_TIMEOUT = 60s;

const TaxiPlace& place_of(StoryTaxiStop stop){
    return *std::find_if(std::begin(TAXI_PLACES), std::end(TAXI_PLACES) - 1, [=](const TaxiPlace& place){
        return place.stop == stop;
    });
}

void move_map_cursor(SwShStoryBackend& backend, const TaxiPlace& from, const TaxiPlace& to){
    const double dx = to.x - from.x;
    const double dy = to.y - from.y;
    if (dx == 0 && dy == 0){
        return;
    }
    double degrees = std::atan2(dx, -dy) * 180 / std::numbers::pi;
    if (degrees < 0){
        degrees += 360;
    }
    const Milliseconds hold((int64_t)std::llround(std::hypot(dx, dy) / MAP_PIXELS_PER_MS));
    backend.stick(degrees, hold, MAP_CURSOR_SETTLE, Pokemon::StoryPace::WALK);
}

}   //  namespace

std::optional<StoryTaxiStop> story_taxi_stop(const std::string& name){
    for (const TaxiPlace& place : TAXI_PLACES){
        if (name == place.name){
            return place.stop;
        }
    }
    return std::nullopt;
}

StoryResult fly_story_taxi(SwShStoryBackend& backend, StoryTaxiStop from, StoryTaxiStop to){
    if (StoryResult failure = go_to_story_menu_tile(backend, X_MENU_TOWN_MAP)){
        return failure;
    }
    backend.press(BUTTON_A, KEY_HOLD, 2500ms);
    //  X puts its cursor on the player.
    backend.press(BUTTON_X, KEY_HOLD, 500ms);
    move_map_cursor(backend, place_of(from), place_of(to));
    //  A asks whether to call a taxi, with Yes first.
    backend.press(BUTTON_A, KEY_HOLD, TAXI_QUESTION);
    backend.press(BUTTON_A, KEY_HOLD, TAXI_QUESTION);
    backend.log("Flying Taxi: called one from the Town Map.");
    return mash_story(backend, StoryMash{.timeout = FLIGHT_TIMEOUT});
}



}
}
}
