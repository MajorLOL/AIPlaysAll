/*  PokemonSwSh AutoStory: where the player is, Pokemon Centers, and a taxi to
 *  a place by its name
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <format>
#include <functional>
#include <iterator>
#include <map>
#include <numbers>
#include <optional>
#include <string>
#include <vector>
#include "PokemonSwSh_AutoStoryMenus.h"
#include "PokemonSwSh_AutoStoryPlaces.h"
#include "PokemonSwSh_AutoStoryWalks.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace std::chrono_literals;
using Pokemon::StoryFailure;


//
//  Where the player is
//

namespace{

//  Out of the save screen without a save: with B, and never with A while the
//  cursor is on the answer that saves.
bool leave_save_screen(SwShStoryBackend& backend){
    auto is_gone = [&](Milliseconds timeout){
        return backend.wait_for_screen(timeout, [](const StoryScreen& screen){
            return screen.save == StorySaveScreen::NOT_SHOWN;
        });
    };
    for (size_t presses = 0; presses < 3; presses++){
        backend.tap(BUTTON_B, 500ms);
        if (is_gone(2s)){
            return true;
        }
    }
    //  "Back to your adventure" is below "Save your progress", which is black
    //  while the cursor is on it.
    backend.tap(DPAD_DOWN, 500ms);
    const StorySaveScreen save = backend.read_screen().save;
    if (save != StorySaveScreen::SAVING_OR_DONE){
        return save == StorySaveScreen::NOT_SHOWN;
    }
    backend.tap(BUTTON_A, 500ms);
    return is_gone(5s);
}

//  The save screen can still slide in, so the name has to read the same twice.
std::string read_place_twice(SwShStoryBackend& backend){
    std::string before;
    for (size_t looks = 0; looks < 5; looks++){
        std::string place = backend.read_save_place();
        if (!place.empty() && place == before){
            return place;
        }
        before = std::move(place);
        backend.wait(300ms);
    }
    return before;
}

}   //  namespace

std::string look_at_story_place(SwShStoryBackend& backend){
    if (!backend.is_english()){
        return "";
    }
    if (const StoryResult failure = open_story_menu(backend)){
        backend.log_detail(std::format("The save screen was not opened to see where the player is: {}", *failure));
        return "";
    }
    //  This only opens the question. Nothing is saved until A.
    backend.tap(BUTTON_R, 500ms);
    std::string place;
    if (backend.wait_for_screen(5s, [](const StoryScreen& screen){ return screen.save == StorySaveScreen::PROMPT; })){
        place = read_place_twice(backend);
    }else{
        backend.log_detail("R did not open the save screen to see where the player is.");
    }
    if (backend.read_screen().save != StorySaveScreen::NOT_SHOWN && !leave_save_screen(backend)){
        backend.log("The save screen did not close after a look at the place.");
    }
    //  To the X menu or to the player.
    backend.wait_for_screen(2s, [](const StoryScreen& screen){ return screen.main_menu || screen.y_comm; });
    if (close_story_menu(backend)){
        backend.log_detail("The menu did not close after a look at the place.");
    }
    if (!place.empty()){
        backend.log_detail(std::format("The save screen says that the player is in: {}", place));
    }
    return place;
}

StoryResult expect_story_place(SwShStoryBackend& backend, const std::string& place){
    if (!backend.is_english()){
        backend.log_detail(std::format(
            "Place: only the names of the English game are known, so it is not checked that this is {}.", place
        ));
        return std::nullopt;
    }
    std::string read;
    StoryPlaceMatch match = StoryPlaceMatch::UNCLEAR;
    for (size_t looks = 0; looks < 2; looks++){
        read = look_at_story_place(backend);
        match = match_story_place(read, place);
        if (match == StoryPlaceMatch::SAME){
            //  So the way up to here was right.
            backend.last_door = {};
            return std::nullopt;
        }
    }
    if (match == StoryPlaceMatch::OTHER){
        return StoryFailure{
            .code = "wrong_place",
            .detail = std::format("the game says that the player is in {} instead of {}", read, place)
        };
    }
    backend.log(std::format("Place: it cannot be read whether this is {} (\"{}\"). Going on.", place, read));
    return std::nullopt;
}


//
//  Pokemon Centers
//

namespace{

bool talk_shows(SwShStoryBackend& backend, Milliseconds timeout){
    return backend.wait_for_screen(timeout, [](const StoryScreen& screen){ return screen.dialog_or_fade(); });
}

//  A in front of the counter, first from here and then a little to the right and
//  to the left of it.
bool call_nurse(SwShStoryBackend& backend){
    struct Try{
        double degrees;
        Milliseconds time;
    };
    for (const Try& side : {Try{0, 0ms}, Try{90, 400ms}, Try{270, 800ms}}){
        if (side.time > 0ms){
            backend.stick(side.degrees, side.time, 200ms, Pokemon::StoryPace::WALK);
        }
        //  Up to the counter, which stops the player.
        backend.stick(0, side.time > 0ms ? 400ms : 150ms, 300ms, Pokemon::StoryPace::WALK);
        backend.tap(BUTTON_A, 400ms);
        if (talk_shows(backend, 2500ms)){
            return true;
        }
        backend.log_detail("Pokemon Center: nobody talks here.");
    }
    return false;
}

//  A through what the nurse says, up to and with Yes to her question. Returns
//  whether the question was seen.
bool accept_heal(SwShStoryBackend& backend){
    constexpr size_t MAX_PRESSES = 8;
    for (size_t presses = 0; presses < MAX_PRESSES; presses++){
        //  Her question can take a moment. The machine takes longer.
        if (!talk_shows(backend, 2s)){
            //  She turns to the machine.
            return false;
        }
        //  The picture is late, so the box can come up right after a look.
        const bool asks = backend.wait_for(800ms, [&]{ return backend.read_battle().scene == BattleScene::QUESTION; });
        backend.tap(BUTTON_A, 500ms);
        if (asks && backend.wait_for(1500ms, [&]{ return backend.read_battle().scene != BattleScene::QUESTION; })){
            return true;
        }
    }
    return false;
}

//  The HP of the first of the party, 0 to 1. Negative: it cannot be read.
double look_at_lead_hp(SwShStoryBackend& backend){
    if (const StoryResult failure = go_to_story_menu_tile(backend, X_MENU_POKEMON)){
        backend.log_detail(std::format("The party was not opened to see its HP: {}", *failure));
        return -1;
    }
    backend.tap(BUTTON_A, 1400ms);
    double ret = -1;
    backend.wait_for(3s, [&]{
        const double hp = backend.read_battle().party_hp[0];
        //  The same twice: the list slides in.
        const bool stands = hp >= 0 && std::abs(hp - ret) < 0.02;
        ret = hp;
        return stands;
    });
    for (size_t presses = 0; presses < 6 && !backend.read_screen().main_menu; presses++){
        backend.tap(BUTTON_B, 700ms);
        backend.wait_for_screen(700ms, [](const StoryScreen& screen){ return screen.main_menu; });
    }
    if (close_story_menu(backend)){
        backend.log_detail("The menu did not close after a look at the party.");
    }
    return ret;
}

}   //  namespace

StoryResult heal_at_story_center(SwShStoryBackend& backend){
    //  A search came to this door: behind it can also be a house with someone in it.
    const bool is_guess = !backend.last_door.id.empty();
    if (StoryResult failure = walk_story(backend, StoryWalk{.legs = {{0, 5000ms}}, .end = StoryWalkEnd::WALL})){
        //  5 seconds are more than enough, so the player is at the counter also
        //  when that was not seen. A at it tells.
        if (failure->code != "walk_no_wall" && failure->code != "walk_stalled"){
            return failure;
        }
        backend.log_detail(std::format("Pokemon Center: {}", *failure));
    }
    //  Full HP only tells that she healed when it was not full before.
    constexpr double FULL = 0.95;
    const double hp_before = is_guess ? look_at_lead_hp(backend) : -1;
    const bool was_hurt = hp_before >= 0 && hp_before < FULL;
    constexpr size_t MAX_TALKS = 2;
    for (size_t talks = 1;; talks++){
        if (!call_nurse(backend)){
            return StoryFailure{.code = "no_nurse", .detail = "nobody talked at the counter of the Pokemon Center"};
        }
        const bool asked = accept_heal(backend);
        //  With B, because A would start a new talk after the last text.
        if (StoryResult failure = mash_story(backend, StoryMash{.with_b = true, .timeout = 2min})){
            return failure;
        }
        if (asked){
            backend.log("Pokemon Center: healed.");
            break;
        }
        //  B can have said No to her.
        const double hp = look_at_lead_hp(backend);
        if (was_hurt && hp >= FULL){
            backend.log("Pokemon Center: healed. The question of the nurse was not seen.");
            break;
        }
        if (is_guess && (hp < 0 || hp >= FULL)){
            if (talks < MAX_TALKS){
                continue;
            }
            return StoryFailure{.code = "no_nurse", .detail = "the one behind this door did not ask whether to heal the Pokemon"};
        }
        if (hp < 0 || hp >= FULL){
            backend.log(
                "Pokemon Center: talked at the counter. The question of the nurse was not seen, so it is not sure that she healed."
            );
            break;
        }
        backend.log(std::format(
            "Pokemon Center: the first Pokemon has {:.0f}% of its HP after the talk at the counter, so the nurse did not heal.", hp * 100
        ));
        if (talks >= MAX_TALKS){
            return StoryFailure{.code = "not_healed", .detail = "the Pokemon are not healed after two talks at the counter"};
        }
    }
    return std::nullopt;
}


//
//  The Flying Taxi
//

namespace{

constexpr const char* GOAL = "goal";

//  The towns that R goes to on the Town Map, in this order from the moment that
//  the map opens (https://bulbapedia.bulbagarden.net/wiki/Town_Map).
constexpr const char* TOWNS[] = {
    "Postwick", "Wedgehurst", "Motostoke", "Turffield", "Hulbury", "Hammerlocke",
    "Stow-on-Side", "Ballonlea", "Circhester", "Spikemuth", "Wyndon",
};
constexpr int64_t TOWN_COUNT = (int64_t)std::size(TOWNS);

std::optional<int64_t> town_index(const std::string& name){
    const auto town = std::find(std::begin(TOWNS), std::end(TOWNS), name);
    return town == std::end(TOWNS) ? std::nullopt : std::optional<int64_t>(town - std::begin(TOWNS));
}

//  The other taxi places of a town: on the map somewhere to that side of the
//  town's own point.
struct TaxiSide{
    const char* town;
    size_t stop;
    double degrees;
};
constexpr TaxiSide TAXI_SIDES[] = {
    {"Motostoke",   2, 270},
    {"Hammerlocke", 2, 270},
    {"Hammerlocke", 3, 90},
    {"Wyndon",      2, 45},
};
//  Taxi places that are no town: to that side of a town that R goes to.
struct TaxiPlace{
    const char* place;
    const char* town;
    double degrees;
};
constexpr TaxiPlace TAXI_PLACES[] = {
    //  The camp.
    {"Route 10",    "Wyndon", 180},
};
const TaxiPlace* taxi_place(const std::string& name){
    const TaxiPlace* const ret = std::find_if(std::begin(TAXI_PLACES), std::end(TAXI_PLACES), [&](const TaxiPlace& place){
        return name == place.place;
    });
    return ret == std::end(TAXI_PLACES) ? nullptr : ret;
}
std::optional<double> side_of_stop(const std::string& town, size_t stop){
    for (const TaxiSide& side : TAXI_SIDES){
        if (town == side.town && stop == side.stop){
            return side.degrees;
        }
    }
    return std::nullopt;
}


constexpr Milliseconds MAP_KEY_HOLD = 100ms;
//  Between two presses of L or R.
constexpr Milliseconds MAP_KEY_RELEASE = 350ms;
constexpr Milliseconds MAP_OPENS = 2500ms;
constexpr Milliseconds MAP_SETTLES = 800ms;
//  The cursor moves at this speed with the stick held, at 1080p.
constexpr double MAP_PIXELS_PER_MS = 1.6;
constexpr Milliseconds FLIGHT_TIMEOUT = 90s;

//  "with_plus": the X menu opens the map with + too, at the goal of the story.
StoryResult open_town_map(SwShStoryBackend& backend, bool with_plus){
    if (!with_plus){
        if (const StoryResult failure = go_to_story_menu_tile(backend, X_MENU_TOWN_MAP)){
            backend.log_detail(std::format("Flying Taxi: {}. Opening the map with + instead.", *failure));
            with_plus = true;
        }
    }
    if (with_plus){
        if (StoryResult failure = open_story_menu(backend)){
            return failure;
        }
    }
    backend.press(with_plus ? BUTTON_PLUS : BUTTON_A, MAP_KEY_HOLD, MAP_OPENS);
    if (!backend.wait_for_screen(3s, [](const StoryScreen& screen){ return !screen.main_menu; })){
        return StoryFailure{.code = "map_not_open", .detail = "the Town Map did not open from the menu"};
    }
    return std::nullopt;
}

StoryResult leave_town_map(SwShStoryBackend& backend){
    for (size_t presses = 0; presses < 8; presses++){
        const StoryScreen screen = backend.read_screen();
        if (screen.main_menu || screen.y_comm){
            return close_story_menu(backend);
        }
        backend.tap(BUTTON_B, 700ms);
    }
    return confirm_story_control(backend);
}

//  A text box or a list of answers.
bool map_asks(SwShStoryBackend& backend){
    if (backend.read_screen().dialog != StoryDialog::NONE){
        return true;
    }
    const BattleScene scene = backend.read_battle().scene;
    return scene == BattleScene::QUESTION || scene == BattleScene::CHOICE;
}

//  Whether the question of the map was seen on this console before.
const std::string QUESTION_KEY = "taxi question seen";

//  A on the place under the cursor asks whether to call a taxi, with Yes first.
//  Returns whether the taxi came. "quick": when the question is known to be seen
//  and does not show, no more is done.
bool call_taxi(SwShStoryBackend& backend, bool quick){
    const bool looks_like_one = map_asks(backend);
    backend.press(BUTTON_A, MAP_KEY_HOLD, 500ms);
    const bool asked = backend.wait_for(1500ms, [&]{ return map_asks(backend); }) && !looks_like_one;
    if (asked && backend.is_english()){
        backend.log_detail(std::format("Flying Taxi: the map asks: \"{}\"", backend.read_text_box()));
    }
    if (!asked && quick && backend.learned(QUESTION_KEY)){
        return false;
    }
    //  Also when no question was seen: A does nothing on a map that asks nothing.
    backend.press(BUTTON_A, MAP_KEY_HOLD, 500ms);
    const WallClock deadline = backend.now() + backend.fitted_timeout(asked ? 20s : 6s);
    while (true){
        const StoryScreen screen = backend.read_screen();
        //  The flight, or the player who can walk after it.
        if (screen.fade != StoryFade::NONE || screen.y_comm){
            if (asked){
                backend.learn(QUESTION_KEY, 1);
            }
            return true;
        }
        if (backend.now() >= deadline){
            return false;
        }
        if (screen.dialog != StoryDialog::NONE){
            backend.press(BUTTON_A, MAP_KEY_HOLD, 700ms);
        }else{
            backend.wait(200ms);
        }
    }
}


class TaxiRide{
public:
    //  "place": what the save screen says there, the town or a place beside it.
    TaxiRide(
        SwShStoryBackend& backend, const std::string& town, const std::string& place, size_t stop, std::optional<double> side
    )
        : m_backend(backend)
        , m_place(place)
        , m_index(*town_index(town))
        , m_name(stop == 1 ? place : std::format("{} ({})", place, stop))
        , m_side(side)
        , m_steps_key("taxi steps: " + town)
        , m_probe_key("taxi point: " + m_name)
        , m_steps(std::clamp<int64_t>(backend.learned(m_steps_key).value_or(m_index + 1), 1, MAX_STEPS))
    {
        if (m_side){
            m_probe = std::clamp<int64_t>(backend.learned(m_probe_key).value_or(0), 0, PROBES - 1);
            //  The game does not say which of the town's taxi places this is. The
            //  same flight again so soon in the same checkpoint is a new try after a
            //  failure, so it goes to the next one.
            if (backend.last_taxi == m_name && (backend.last_taxi_bad || backend.now() - backend.last_taxi_at < 1h)){
                m_probe = (m_probe + 1) % PROBES;
            }
        }
    }

    StoryResult run(){
        const std::string start = where();
        //  Where taxis landed, and how often.
        std::map<std::string, size_t> landings;
        //  How often R was pressed when no taxi came.
        std::vector<int64_t> refusals;
        for (size_t flights = 0; flights < MAX_FLIGHTS; flights++){
            if (StoryResult failure = open_town_map(m_backend, false)){
                return failure;
            }
            go_to_town();
            bool came = m_side ? call_beside_town() : call_taxi(m_backend, false);
            m_tried.push_back(m_steps);
            if (StoryResult failure = came
                ? mash_story(m_backend, StoryMash{.timeout = FLIGHT_TIMEOUT})
                : leave_town_map(m_backend)
            ){
                return failure;
            }

            const std::string place = where();
            //  A flight that was not seen brings the player somewhere else all
            //  the same.
            came = came || (is_story_place(start) && is_story_place(place) && place != start && landings.empty());
            if (!came){
                m_backend.log(std::format("Flying Taxi: none came for {} after {} times R on the map.", m_name, m_steps));
                refusals.push_back(m_steps);
                if (refusals.size() >= (size_t)(m_side ? 2 : 3)){
                    break;
                }
                choose_steps(std::nullopt);
                continue;
            }
            const StoryPlaceMatch match = match_story_place(place, m_place);
            if (match != StoryPlaceMatch::OTHER){
                arrived(match == StoryPlaceMatch::SAME);
                return std::nullopt;
            }
            m_backend.log(std::format("Flying Taxi: it landed in {} instead of {}.", place, m_place));
            m_landed = place;
            const std::optional<int64_t> town = town_index(place);
            if (m_side && (!town || *town == m_index)){
                //  The town was right, and the spot beside it was wrong.
                m_probe = (m_probe + 1) % PROBES;
                m_backend.learn(m_probe_key, m_probe);
                continue;
            }
            if (town && std::find(refusals.begin(), refusals.end(), m_steps + m_index - *town) != refusals.end()){
                //  So the cursor was on the wanted town when no taxi came.
                return no_taxi(m_name);
            }
            if (++landings[place] >= 2){
                //  L and R do nothing on this map.
                break;
            }
            choose_steps(town);
        }
        if (!m_landed.empty()){
            return StoryFailure{
                .code = "wrong_place",
                .detail = std::format("the Flying Taxi went to {} instead of {}", m_landed, m_name)
            };
        }
        return no_taxi(m_name);
    }

    static StoryFailure no_taxi(const std::string& name){
        return StoryFailure{
            .code = "no_taxi",
            .detail = std::format(
                "no Flying Taxi came for {}: it does not go there, the player was never there, or cannot call one from here", name
            )
        };
    }

private:
    std::string where(){
        return m_backend.is_english() ? look_at_story_place(m_backend) : std::string();
    }

    void press_steps(int64_t steps){
        for (int64_t c = 0; c < std::abs(steps); c++){
            m_backend.press(steps > 0 ? BUTTON_R : BUTTON_L, MAP_KEY_HOLD, MAP_KEY_RELEASE);
        }
        m_backend.wait(MAP_SETTLES);
    }

    //  The town whose name shows on the map, when there is exactly one.
    std::optional<int64_t> town_on_map(){
        if (!m_backend.is_english()){
            return std::nullopt;
        }
        std::optional<int64_t> ret;
        for (const std::string& name : m_backend.read_map_places()){
            const std::optional<int64_t> index = town_index(name);
            if (!index){
                continue;
            }
            if (ret){
                return std::nullopt;
            }
            ret = index;
        }
        return ret;
    }

    //  From a map that was just opened.
    void go_to_town(){
        press_steps(m_steps);
        std::optional<int64_t> shown = town_on_map();
        for (size_t looks = 0; shown && *shown != m_index && looks < 3; looks++){
            const int64_t more = m_index - *shown;
            m_backend.log_detail(std::format(
                "Flying Taxi: the map says {} after {} times R, {} more.", TOWNS[*shown], m_steps, more
            ));
            press_steps(more);
            const std::optional<int64_t> now = town_on_map();
            if (!now || now == shown){
                //  Not a name that goes with the cursor.
                press_steps(-more);
                return;
            }
            m_steps += more;
            shown = now;
        }
    }

    //  Tries one spot of the map after the other on that side of the town.
    bool call_beside_town(){
        double x = 0;
        double y = 0;
        const int64_t first = m_probe;
        for (int64_t c = 0; c < PROBES; c++){
            m_probe = (first + c) % PROBES;
            const double along = 120 + 40 * (double)(m_probe % PROBES_IN_ROW);
            constexpr double ROWS[] = {0, -70, 70};
            const double radians = *m_side * std::numbers::pi / 180;
            const double aside = ROWS[m_probe / PROBES_IN_ROW];
            const double to_x = std::sin(radians) * along + std::cos(radians) * aside;
            const double to_y = -std::cos(radians) * along + std::abs(std::sin(radians)) * aside;
            move_cursor(to_x - x, to_y - y);
            x = to_x;
            y = to_y;
            if (call_taxi(m_backend, true)){
                return true;
            }
        }
        return false;
    }

    void move_cursor(double right, double down){
        double degrees = std::atan2(right, -down) * 180 / std::numbers::pi;
        if (degrees < 0){
            degrees += 360;
        }
        const Milliseconds hold((int64_t)std::llround(std::hypot(right, down) / MAP_PIXELS_PER_MS));
        m_backend.stick(degrees, hold, 500ms, Pokemon::StoryPace::WALK);
    }

    void arrived(bool sure){
        if (sure){
            m_backend.learn(m_steps_key, m_steps);
        }
        if (m_side){
            m_backend.learn(m_probe_key, m_probe);
            m_backend.last_taxi = m_name;
            m_backend.last_taxi_at = m_backend.now();
            m_backend.last_taxi_bad = false;
        }
        m_backend.log(std::format(
            "Flying Taxi: landed in {}{}.", m_name, sure ? "" : " (as far as the program can tell)"
        ));
    }

    //  How often to press R in the next try: as far beside this one as the town
    //  that it landed in is beside the wanted one, or else the nearest number
    //  that was not tried yet.
    void choose_steps(std::optional<int64_t> landed_in){
        auto is_new = [&](int64_t steps){
            return 1 <= steps && steps <= MAX_STEPS && std::find(m_tried.begin(), m_tried.end(), steps) == m_tried.end();
        };
        if (landed_in && is_new(m_steps + m_index - *landed_in)){
            m_steps += m_index - *landed_in;
            return;
        }
        for (int64_t beside = 1; beside <= MAX_STEPS; beside++){
            for (const int64_t steps : {m_index + 1 + beside, m_index + 1 - beside}){
                if (is_new(steps)){
                    m_steps = steps;
                    return;
                }
            }
        }
    }

    static constexpr size_t MAX_FLIGHTS = 5;
    //  Wyndon is there twice, and other places can be there too.
    static constexpr int64_t MAX_STEPS = TOWN_COUNT + 4;
    static constexpr int64_t PROBES_IN_ROW = 5;
    static constexpr int64_t PROBES = 3 * PROBES_IN_ROW;

    SwShStoryBackend& m_backend;
    const std::string m_place;
    const int64_t m_index;
    const std::string m_name;
    const std::optional<double> m_side;
    const std::string m_steps_key;
    const std::string m_probe_key;
    //  How often R is pressed.
    int64_t m_steps;
    //  Which spot beside the town.
    int64_t m_probe = 0;
    std::vector<int64_t> m_tried;
    //  Where the last taxi landed that did not go to the town.
    std::string m_landed;
};

//  Y puts the cursor on the flag of the goal. + in the X menu opens the map
//  there, for when Y does not.
StoryResult fly_to_goal(SwShStoryBackend& backend){
    for (const bool with_plus : {false, true}){
        if (StoryResult failure = open_town_map(backend, with_plus)){
            return failure;
        }
        if (!with_plus){
            backend.press(BUTTON_Y, MAP_KEY_HOLD, MAP_SETTLES);
        }
        if (call_taxi(backend, false)){
            if (StoryResult failure = mash_story(backend, StoryMash{.timeout = FLIGHT_TIMEOUT})){
                return failure;
            }
            const std::string place = backend.is_english() ? look_at_story_place(backend) : std::string();
            backend.log(place.empty()
                ? "Flying Taxi: landed at the goal of the story."
                : std::format("Flying Taxi: landed at the goal of the story, in {}.", place)
            );
            return std::nullopt;
        }
        if (StoryResult failure = leave_town_map(backend)){
            return failure;
        }
    }
    return TaxiRide::no_taxi("the goal of the story");
}

}   //  namespace

bool story_taxi_goes_to(const std::string& place, size_t stop){
    if (place == GOAL){
        return stop == 1;
    }
    if (taxi_place(place) != nullptr){
        return stop == 1;
    }
    return town_index(place) && (stop == 1 || side_of_stop(place, stop));
}

StoryResult fly_story_taxi_to(SwShStoryBackend& backend, const std::string& place, size_t stop){
    if (!story_taxi_goes_to(place, stop)){
        return StoryFailure{
            .code = "taxi_unknown",
            .detail = std::format("the program knows no taxi place {} of {}", stop, place),
            .repeats = true
        };
    }
    //  Another landing than the wanted one says nothing about the doors before it.
    backend.last_door = {};
    if (place == GOAL){
        return fly_to_goal(backend);
    }
    if (const TaxiPlace* const beside = taxi_place(place)){
        return TaxiRide(backend, beside->town, place, 1, beside->degrees).run();
    }
    return TaxiRide(backend, place, place, stop, side_of_stop(place, stop)).run();
}


//
//  The credits
//

StoryResult watch_story_credits(SwShStoryBackend& backend){
    constexpr Milliseconds LIMIT = 25min;
    //  Nobody can walk for at least this long when the credits run.
    constexpr Milliseconds SHORTEST = 2min;
    //  Between two presses.
    constexpr Milliseconds PAUSE = 5s;
    //  A second each.
    constexpr size_t BATTLE_LOOKS = 5;

    const WallClock start = backend.now();
    //  Pictures of the credits are not taken for a screen that still shows a
    //  little later.
    auto still_shows = [&](const std::function<bool()>& shows){
        if (!shows()){
            return false;
        }
        backend.wait(700ms);
        return shows();
    };
    size_t battle_looks = 0;
    //  The title screen takes any button. X also shows when the player can walk.
    bool with_x = false;
    while (true){
        const StoryScreen screen = backend.read_screen();
        const Milliseconds so_far = std::chrono::duration_cast<Milliseconds>(backend.now() - start);
        if (screen.main_menu && still_shows([&]{ return backend.read_screen().main_menu; })){
            if (StoryResult failure = close_story_menu(backend)){
                return failure;
            }
            //  The save starts in the player's own house.
            if (so_far < SHORTEST && look_at_story_place(backend) != "Postwick"){
                return StoryFailure{
                    .code = "no_credits",
                    .detail = std::format("the player could walk again after {} s, without the credits", so_far.count() / 1000)
                };
            }
            backend.log("The credits are over, and the game is in its save.");
            return std::nullopt;
        }
        if (so_far >= LIMIT){
            return StoryFailure{
                .code = "credits_timeout",
                .detail = std::format("the credits did not lead into the save within {} minutes", LIMIT.count() / 60000)
            };
        }
        if (screen.battle_slot){
            if (++battle_looks >= BATTLE_LOOKS){
                return StoryFailure{.code = "battle_on_screen", .detail = "a battle goes on instead of the credits"};
            }
            backend.wait(1s);
            continue;
        }
        battle_looks = 0;
        if (screen.dialog_or_fade()){
            backend.tap(BUTTON_A, 500ms);
            continue;
        }
        if (still_shows([&]{ return backend.read_new_game_screen().language.has_value(); })){
            return StoryFailure{
                .code = "no_save",
                .detail = "the title screen led to a new game: this user has no save of the game"
            };
        }
        if (!screen.y_comm){
            backend.wait(PAUSE);
        }
        backend.tap(with_x || screen.y_comm ? BUTTON_X : BUTTON_A, 1s);
        with_x = !with_x;
    }
}



}
}
}
