/*  AIPlaysAll Pokemon Colosseum: Shiny Hunt
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <random>
#include <regex>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonColosseumHunt.h"
#include "AIPlaysAll_PokemonOrreMenu.h"
#include "AIPlaysAll_PokemonOrrePlayer.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


//
//  The colours
//

namespace{

//  Every so many pixels of the longest side one is looked at.
constexpr size_t PIXELS_ACROSS = 200;

//  A value between two steps counts for both: a picture that is a little
//  lighter is not another one.
struct Steps{
    size_t lower;
    size_t upper;
    double to_upper;

    //  "at": 0 is the middle of the first step.
    Steps(double at, size_t count, bool around){
        if (around){
            const double whole = std::floor(at);
            lower = (size_t)whole % count;
            upper = (lower + 1) % count;
            to_upper = at - whole;
            return;
        }
        at = std::clamp(at, 0.0, (double)(count - 1));
        lower = std::min((size_t)at, count - 1);
        upper = std::min(lower + 1, count - 1);
        to_upper = at - (double)lower;
    }
    template <typename Function>
    void each(double weight, Function function) const{
        function(lower, weight * (1 - to_upper));
        function(upper, weight * to_upper);
    }
};

}   //  namespace

void ColourParts::add(const ColourParts& x, double times){
    for (size_t c = 0; c < parts.size(); c++){
        parts[c] += x.parts[c] * times;
    }
}
double ColourParts::difference(const ColourParts& x) const{
    double ret = 0;
    for (size_t c = 0; c < parts.size(); c++){
        ret += std::abs(parts[c] - x.parts[c]);
    }
    return ret / 2;
}

ColourParts colour_parts(const ImageViewRGB32& image){
    constexpr size_t GREYS = 4;
    constexpr size_t FIRST_GREY = 12 * 2 * 2;
    ColourParts ret;
    const size_t step = std::max<size_t>(std::max(image.width(), image.height()) / PIXELS_ACROSS, 1);

    //  As light as the average picture: a capture card that makes all of it a
    //  little lighter does not make another picture of it.
    double light = 0;
    size_t looked_at = 0;
    for (size_t y = step / 2; y < image.height(); y += step){
        for (size_t x = step / 2; x < image.width(); x += step){
            const uint32_t pixel = image.pixel(x, y);
            light += (double)std::max({(pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff});
            looked_at++;
        }
    }
    const double times = light <= 0 ? 1 : std::clamp(110 * (double)looked_at / light, 0.5, 2.0);

    for (size_t y = step / 2; y < image.height(); y += step){
        for (size_t x = step / 2; x < image.width(); x += step){
            const uint32_t pixel = image.pixel(x, y);
            const double red = std::min(times * (double)((pixel >> 16) & 0xff), 255.0);
            const double green = std::min(times * (double)((pixel >> 8) & 0xff), 255.0);
            const double blue = std::min(times * (double)(pixel & 0xff), 255.0);
            const double most = std::max({red, green, blue});
            const double chroma = most - std::min({red, green, blue});

            //  Grey, or not quite: the hue of that is only noise.
            const double coloured = std::clamp((chroma - 16) / 32, 0.0, 1.0);
            Steps(most / 255 * (double)(GREYS - 1), GREYS, false).each(1 - coloured, [&](size_t grey, double weight){
                ret.parts[FIRST_GREY + grey] += weight;
            });
            if (coloured <= 0){
                continue;
            }
            const double hue =
                most == red ? (green - blue) / chroma + 6 :
                most == green ? (blue - red) / chroma + 8 :
                (red - green) / chroma + 10;
            Steps(hue * 2, 12, true).each(coloured, [&](size_t h, double of_hue){
                Steps((chroma / most - 0.3) / 0.4, 2, false).each(of_hue, [&](size_t s, double of_strong){
                    Steps((most / 255 - 0.35) / 0.4, 2, false).each(of_strong, [&](size_t v, double weight){
                        ret.parts[(h * 2 + s) * 2 + v] += weight;
                    });
                });
            });
        }
    }
    for (double& part : ret.parts){
        part /= (double)std::max<size_t>(looked_at, 1);
    }
    return ret;
}

NormalColours::Result NormalColours::add(const ColourParts& colours){
    Result ret;
    if (m_count == 0){
        ret.first = true;
        m_normal = colours;
        m_count = 1;
        return ret;
    }
    //  How much two normal ones differ is not known at first.
    ret.difference = colours.difference(m_normal);
    if (m_differences.size() < 4){
        ret.limit = 3 * m_least;
    }else{
        std::vector<double> sorted = m_differences;
        std::nth_element(sorted.begin(), sorted.begin() + (std::ptrdiff_t)(sorted.size() / 2), sorted.end());
        ret.limit = std::max(m_least, 3 * sorted[sorted.size() / 2]);
    }
    ret.different = ret.difference > ret.limit;
    if (ret.different){
        return ret;
    }
    m_differences.emplace_back(ret.difference);
    if (m_differences.size() > 200){
        m_differences.erase(m_differences.begin());
    }
    //  The average, of the last fifty when there are more.
    m_count = std::min<size_t>(m_count + 1, 50);
    const double times = 1.0 / (double)m_count;
    ColourParts average;
    average.add(m_normal, 1 - times);
    average.add(colours, times);
    m_normal = average;
    return ret;
}



//
//  From the reset to the battle
//

namespace{

//  Longer than the console and the game take to start.
constexpr auto TITLE_LIMIT = 4min;
//  And after that, than it takes to load the save.
constexpr auto LOADING_LIMIT = 2min;
//  The picture is not black any more for this long: the player can walk.
constexpr auto LOADING_TIME = 7s;
//  The same menu is there for this long after the press: that got lost.
constexpr auto MENU_STAYS = 4s;
//  Longer than what any trainer says before his battle, and without a word.
constexpr auto TALK_LIMIT = 6min;
constexpr auto NO_TEXT_LIMIT = 30s;

//  A turn takes longer than this, and the choices of one turn do not.
constexpr auto SHORTEST_TURN = 6s;
constexpr uint32_t MOST_THROWS = 15;

bool says_one_of(const std::string& text, std::initializer_list<const char*> phrases){
    return std::any_of(phrases.begin(), phrases.end(), [&](const char* phrase){
        return orre_says(text, phrase);
    });
}

//  "1.5". (Not std::stod(): on Linux and the Mac that wants a comma in it when the
//  computer is set to Dutch or German.)
double number_in(const std::string& digits){
    double ret = 0;
    double place = 0;
    for (char ch : digits){
        if (ch == '.'){
            place = 1;
        }else if (place > 0){
            place /= 10;
            ret += place * (ch - '0');
        }else{
            ret = std::min(ret * 10 + (ch - '0'), 1e6);
        }
    }
    return ret;
}

}   //  namespace

bool colosseum_way(const std::string& typed, std::vector<ColosseumStep>& steps, std::string& wrong){
    static const std::regex STEP(
        "\\s*(?:(up|down)?[\\s-]*(left|right)?\\s*([0-9]+(?:\\.[0-9]+)?)|wait\\s*([0-9]+(?:\\.[0-9]+)?)|(a))\\s*",
        std::regex::icase
    );
    //  Nobody walks longer than this without a corner: a typing mistake.
    constexpr double LONGEST = 60;

    steps.clear();
    size_t begin = 0;
    while (begin <= typed.size()){
        const size_t end = std::min(typed.find_first_of(",;\n", begin), typed.size());
        const std::string part = typed.substr(begin, end - begin);
        begin = end + 1;
        if (part.find_first_not_of(" \t\r") == std::string::npos){
            continue;
        }
        wrong = part;
        std::smatch match;
        if (!std::regex_match(part, match, STEP)){
            return false;
        }
        ColosseumStep step;
        if (match[5].matched){
            step.what = ColosseumStep::Do::PRESS_A;
            steps.emplace_back(step);
            continue;
        }
        const double seconds = number_in(match[4].matched ? match[4].str() : match[3].str());
        if (seconds > LONGEST){
            return false;
        }
        step.ms = (uint32_t)(seconds * 1000 + 0.5);
        if (!match[4].matched){
            auto is = [&](size_t group, char first){
                return match[group].matched && (match[group].str()[0] | 0x20) == first;
            };
            step.what = ColosseumStep::Do::WALK;
            step.x = is(2, 'r') ? 1 : is(2, 'l') ? -1 : 0;
            step.y = is(1, 'u') ? 1 : is(1, 'd') ? -1 : 0;
            if (step.x == 0 && step.y == 0){
                return false;
            }
            if (step.x != 0 && step.y != 0){
                step.x *= 0.7071;
                step.y *= 0.7071;
            }
        }
        steps.emplace_back(step);
    }
    wrong.clear();
    return true;
}


ColosseumStart::ColosseumStart(bool from_the_title, WallClock now)
    : m_place(from_the_title ? Place::TITLE : Place::LOADING)
    , m_since(now)
    //  (Without a title there is nothing to wait for.)
    , m_quiet(from_the_title ? now : now - LOADING_TIME)
{}

ColosseumStart::Press ColosseumStart::failed(std::string problem){
    m_problem = std::move(problem);
    return Press::NOTHING;
}

ColosseumStart::Press ColosseumStart::next(const std::string& text, bool dark, WallClock now){
    if (!m_problem.empty()){
        return Press::NOTHING;
    }
    //  The menu of the PC that the player stands at after a reset.
    const bool pc = orre_says(text, "STORAGE");
    //  A would say yes to these.
    const bool about_the_save = orre_has_word(text, {
        "format", "erase", "erased", "delete", "deleted", "overwrite", "corrupted", "damaged",
    });
    const bool can_continue = orre_says(text, "CONTINUE");
    const bool new_game = orre_says(text, "NEW GAME");

    switch (m_place){
    case Place::TITLE:
        if (now - m_since > TITLE_LIMIT){
            return failed("the game did not get to CONTINUE");
        }
        if (about_the_save){
            return failed("the game asks something about the save: " + orre_one_line(text));
        }
        if (pc){
            //  Its menu was not read, and an A of here was one too many.
            m_place = Place::LOADING;
            m_quiet = now;
            return Press::B;
        }
        if (orre_says(text, "PRESS START")){
            return Press::START;
        }
        if (can_continue){
            m_place = Place::LOADING;
            m_quiet = now;
            return Press::CONTINUE;
        }
        if (new_game){
            return failed("the game offers a new game, and not to continue one");
        }
        if (orre_says(text, "STORY MODE") && says_one_of(text, {"BATTLE MODE", "OPTIONS"})){
            return Press::STORY_MODE;
        }
        return Press::A;

    case Place::LOADING:
        if (now - m_since > TITLE_LIMIT + LOADING_LIMIT){
            return failed("the game did not load");
        }
        if (about_the_save){
            return failed("the game asks something about the save: " + orre_one_line(text));
        }
        if (pc){
            m_quiet = now;
            return Press::B;
        }
        if (dark){
            m_quiet = now;
        }
        if (can_continue && new_game && now - m_quiet >= MENU_STAYS){
            m_place = Place::TITLE;
            return Press::NOTHING;
        }
        if (now - m_quiet < LOADING_TIME){
            return Press::NOTHING;
        }
        m_place = Place::FIELD;
        m_since = now;
        m_quiet = now;
        return Press::WALK;

    case Place::FIELD:
        if (pc){
            return failed("the PC opened: the way does not lead to the trainer");
        }
        if (OCR::normalize_utf32(text).size() >= 3){
            m_quiet = now;
        }
        if (now - m_quiet > NO_TEXT_LIMIT){
            return failed("nobody said anything at the end of the way");
        }
        if (now - m_since > TALK_LIMIT){
            return failed("the battle did not begin");
        }
        return orre_never_yes(text) ? Press::B : Press::A;
    }
    return Press::NOTHING;
}
void ColosseumStart::walked(WallClock now){
    m_since = now;
    m_quiet = now;
}



//
//  The battle
//

ColosseumSnag::~ColosseumSnag() = default;
ColosseumSnag::ColosseumSnag(std::string pokemon, std::vector<DqWords> favourites, WallClock now)
    : m_pokemon(std::move(pokemon))
    , m_battle(std::move(favourites), now)
    , m_last_menu_at(now)
{}

ColosseumSnag::Next ColosseumSnag::failed(std::string problem){
    if (m_problem.empty()){
        m_problem = std::move(problem);
    }
    Next ret;
    ret.action = Action::FAILED;
    return ret;
}
ColosseumSnag::Next ColosseumSnag::press(OrrePress button, uint32_t wait_ms){
    Next ret;
    ret.step = OrreStep{button, wait_ms};
    return ret;
}

void ColosseumSnag::read_before(const std::string& text){
    m_out |= orre_says(text, m_pokemon) && says_one_of(text, {"sent out", "SHADOW"});
}
void ColosseumSnag::thrown(bool ok, WallClock now){
    //  The bag took its time: the next menu is still of this turn.
    m_last_menu_at = now;
    if (ok){
        m_threw = true;
        m_throws++;
        m_no_ball = 0;
    }else if (++m_no_ball >= 3){
        m_problem = "the ball could not be chosen in the bag";
    }
}

ColosseumSnag::Next ColosseumSnag::command(const OrreLook& look){
    //  ITEM, and then CALL for the other one: that does no harm.
    const int wanted = m_threw ? 3 : 1;
    if (look.chosen != wanted){
        if (++m_directions > 10){
            return failed("the program could not see which command is chosen");
        }
        if (look.chosen < 0){
            return press(OrrePress::NOTHING, 300);
        }
        if (look.chosen % 2 == 0){
            return press(OrrePress::RIGHT, 300);
        }
        return press(look.chosen < wanted ? OrrePress::DOWN : OrrePress::UP, 300);
    }
    m_directions = 0;
    if (m_threw){
        return press(OrrePress::A, 800);
    }
    Next ret;
    ret.action = Action::THROW;
    return ret;
}

ColosseumSnag::Next ColosseumSnag::next(const OrreLook& look, const std::string& above, WallClock now){
    if (!m_problem.empty()){
        return failed("");
    }

    const OrreScreen screen = orre_screen(look.text);
    if (screen == OrreScreen::OTHER_TEXT && !m_snagged){
        const bool about_it = orre_says(look.text, m_pokemon);
        if (about_it && orre_says(look.text, "fainted")){
            return failed(m_pokemon + " fainted before it was snagged");
        }
        const bool refused = orre_has_word(look.text, {"cant", "cannot", "not", "blocked", "thief", "dont"});
        if (orre_says(look.text, "snagged") && !refused){
            m_snagged = true;
        }
        read_before(look.text);
        m_reached |= m_threw && says_one_of(look.text, {
            "broke free", "escaped", "popped out", "so close", "appeared to be caught", "almost had it",
        });
    }

    if (screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES){
        const bool next_turn = now - m_last_menu_at >= SHORTEST_TURN;
        m_last_menu_at = now;
        if (next_turn && m_threw){
            //  Without a word that it got out, the ball went to the other one.
            if (!m_reached){
                m_second_target = !m_second_target;
            }
            m_threw = false;
            m_reached = false;
            if (!m_snagged && m_throws >= MOST_THROWS){
                return failed("no ball held " + m_pokemon);
            }
        }
        m_out |= !m_snagged && orre_says(above, m_pokemon);
        if (m_out && !m_snagged){
            //  No attack now. (It only has to know that the battle goes on.)
            m_battle.step(look, now);
            if (m_battle.state() == OrreBattle::State::STUCK){
                //  The same menu all the time: CALL did nothing, for example.
                return failed(m_battle.problem());
            }
            return screen == OrreScreen::MOVES ? press(OrrePress::B, 700) : command(look);
        }
    }

    const OrreStep step = m_battle.step(look, now);
    switch (m_battle.state()){
    case OrreBattle::State::FIGHTING:
        return press(step.press, step.wait_ms);
    case OrreBattle::State::STUCK:
        return failed(m_battle.problem());
    case OrreBattle::State::LOST:
        return failed("the battle was lost");
    default:
        break;
    }
    if (!m_snagged && m_throws == 0){
        return failed("the battle was over before " + m_pokemon + " was snagged");
    }
    //  (After a throw it can be snagged and nobody read it: the party tells. A reset
    //  now could throw a shiny one away.)
    Next ret;
    ret.action = Action::DONE;
    return ret;
}



//
//  One try
//

namespace{

//  This many tries in a row that do not get to the summary: stop.
constexpr int MAX_FAILED_TRIES = 5;

//  Red, green and blue of the game together: a GameCube that starts is darker.
constexpr double DARK = 45;
constexpr auto RESET_TIME = 15s;
constexpr auto PLAYER_RESET_TIME = 60min;
//  The program cannot compare the first one with anything: the player looks.
constexpr auto FIRST_LOOK = 60s;

//  In the order of the story.
const std::vector<std::string>& shadow_pokemon(){
    static const std::vector<std::string> NAMES{
        "Makuhita", "Bayleef", "Quilava", "Croconaw", "Noctowl", "Flaaffy", "Skiploom", "Quagsire", "Misdreavus",
        "Slugma", "Furret", "Yanma", "Remoraid", "Mantine", "Qwilfish", "Meditite", "Dunsparce", "Swablu", "Sudowoodo",
        "Hitmontop", "Entei", "Ledian", "Suicune", "Gligar", "Stantler", "Piloswine", "Sneasel", "Aipom", "Murkrow",
        "Forretress", "Ariados", "Granbull", "Vibrava", "Raikou", "Sunflora", "Delibird", "Heracross", "Skarmory",
        "Miltank", "Absol", "Houndoom", "Tropius", "Metagross", "Tyranitar", "Smeargle", "Ursaring", "Shuckle",
        "Togetic",
    };
    return NAMES;
}
const IntegerEnumDropdownDatabase& shadow_pokemon_database(){
    static const IntegerEnumDropdownDatabase database = []{
        IntegerEnumDropdownDatabase ret;
        for (size_t c = 0; c < shadow_pokemon().size(); c++){
            std::string slug = shadow_pokemon()[c];
            slug[0] = (char)(slug[0] - 'A' + 'a');
            ret.add(c, slug, shadow_pokemon()[c]);
        }
        return ret;
    }();
    return database;
}

class HuntTry{
public:
    HuntTry(
        OrrePlayer& player, std::string pokemon, std::string ball,
        const std::vector<DqWords>& favourites, const std::vector<ColosseumStep>& way
    )
        : m_player(player)
        , m_pokemon(std::move(pokemon))
        , m_ball(std::move(ball))
        , m_favourites(favourites)
        , m_way(way)
    {}

    //  These say what went wrong, or nothing.
    std::string start_the_battle(bool from_the_title){
        using Press = ColosseumStart::Press;
        ColosseumStart start(from_the_title, current_time());
        while (true){
            if (in_battle()){
                return start.too_early() ? "a battle goes on: the game was not reset" : "";
            }
            const std::string text = m_player.read(m_player.view().game());
            const Press press = start.next(text, m_player.brightness() < DARK, current_time());
            if (!start.problem().empty()){
                return start.problem();
            }
            switch (press){
            case Press::NOTHING:    m_player.press(OrrePress::NOTHING, 400ms); break;
            case Press::A:          m_player.press(OrrePress::A, 600ms); break;
            case Press::B:          m_player.press(OrrePress::B, 600ms); break;
            case Press::START:      m_player.press_start(900ms); break;
            case Press::STORY_MODE: take_line("STORY MODE"); break;
            case Press::CONTINUE:
                take_line("CONTINUE");
                start.continued(current_time());
                break;
            case Press::WALK:
                walk();
                start.walked(current_time());
                break;
            }
        }
    }

    std::string snag(){
        ColosseumSnag battle(m_pokemon, m_favourites, current_time());
        battle.read_before(m_sent_out);
        //  The last A of the talk can have been on FIGHT already: then the moves are
        //  the first menu.
        bool command_seen = false;
        while (true){
            const OrreLook look = m_player.look();
            const OrreScreen screen = orre_screen(look.text);
            command_seen |= screen == OrreScreen::COMMAND;
            std::string above;
            if (battle.looks_for_it() && (screen == OrreScreen::COMMAND || (screen == OrreScreen::MOVES && !command_seen))){
                //  Two looks: an attack at it could be one too many.
                above = names_above();
                if (!orre_says(above, m_pokemon)){
                    m_player.press(OrrePress::NOTHING, 300ms);
                    m_player.snapshot();
                    above += "\n" + names_above();
                }
            }
            const ColosseumSnag::Next next = battle.next(look, above, current_time());
            m_snagged = battle.snagged();
            switch (next.action){
            case ColosseumSnag::Action::PRESS:
                m_player.do_step(next.step, look.chosen);
                break;
            case ColosseumSnag::Action::THROW:{
                const std::string problem = throw_ball(battle.second_target());
                battle.thrown(problem.empty(), current_time());
                m_player.env().log(
                    problem.empty()
                    ? "Throws " + m_ball + " " + std::to_string(battle.throws()) + "."
                    : "No ball: " + problem + ".",
                    problem.empty() ? COLOR_BLUE : COLOR_ORANGE
                );
                break;
            }
            case ColosseumSnag::Action::DONE:
                return "";
            case ColosseumSnag::Action::FAILED:
                return battle.problem();
            }
        }
    }
    //  It is in the party now: do not reset before somebody looked at it.
    bool snagged() const{ return m_snagged; }

    std::string open_summary(){
        std::string problem;
        for (int tries = 0; tries < 3; tries++){
            m_player.press_menu(1200ms);
            if (!choose("POKEMON")){
                problem = "the menu of the game did not open";
            }else{
                m_player.press(OrrePress::A, 1500ms);
                problem = summary_from_party();
                if (problem.empty()){
                    return "";
                }
            }
            for (int c = 0; c < 5; c++){
                m_player.press(OrrePress::B, 700ms);
            }
        }
        return problem;
    }

    //  The Pokemon moves, and light goes over a Shadow Pokemon: a few seconds of
    //  it together.
    ColourParts look_at_the_colours(){
        constexpr int PICTURES = 14;
        ColourParts ret;
        m_player.press(OrrePress::NOTHING, 1500ms);
        for (int c = 0; c < PICTURES; c++){
            m_player.snapshot();
            ret.add(colour_parts(extract_box_reference(*m_player.screen().frame, m_player.view().game())), 1.0 / PICTURES);
            m_player.press(OrrePress::NOTHING, 270ms);
        }
        return ret;
    }

private:
    bool in_battle(){
        const std::string text = m_player.look().text;
        const OrreScreen screen = orre_screen(text);
        if (screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES){
            return true;
        }
        if (orre_says(text, "sent out")){
            m_sent_out += text + "\n";
        }
        return false;
    }
    std::string names_above() const{
        std::string ret;
        for (const OrreLine& line : m_player.read_lines(m_player.view().box(0, 0, 1, 0.70))){
            ret += line.text + "\n";
        }
        return ret;
    }
    void take_line(const std::string& words){
        //  (After this many presses the mark of a list of two is where it was.)
        if (!choose(words, 11)){
            m_player.env().log(
                "The program could not see if " + words + " is chosen. It takes the line that was chosen already.",
                COLOR_ORANGE
            );
        }
        m_player.press(OrrePress::A, 900ms);
    }
    void walk(){
        for (const ColosseumStep& step : m_way){
            switch (step.what){
            case ColosseumStep::Do::WALK:
                pbf_move_left_joystick(m_player.context(), {step.x, step.y}, Milliseconds(step.ms), 250ms);
                m_player.context().wait_for_all_requests();
                break;
            case ColosseumStep::Do::WAIT:
                m_player.press(OrrePress::NOTHING, Milliseconds(step.ms));
                break;
            case ColosseumStep::Do::PRESS_A:
                m_player.press(OrrePress::A, 600ms);
                break;
            }
            //  The trainer came by himself.
            if (in_battle()){
                return;
            }
        }
    }

    //  A line with only these words, and the number of them maybe.
    static int line_with(const std::vector<OrreLine>& lines, const std::string& words){
        for (size_t c = 0; c < lines.size(); c++){
            std::string letters;
            for (char ch : lines[c].text){
                if (ch < '0' || ch > '9'){
                    letters += ch;
                }
            }
            if (letters.size() <= words.size() + 4 && orre_says(letters, words)){
                return (int)c;
            }
        }
        return -1;
    }
    bool choose(const std::string& words, int max_presses = 30){
        return m_player.choose_line(
            [&](const std::vector<OrreLine>& lines){ return line_with(lines, words); }, max_presses
        );
    }
    //  It is not known what comes first: the Pokemon, or SUMMARY, SWITCH and
    //  ITEMS. Each of the two is taken once.
    std::string summary_from_party(){
        bool took_pokemon = false;
        bool took_summary = false;
        for (int looks = 0; looks < 6; looks++){
            m_player.snapshot();
            //  (SUMMARY without a Pokemon can be that of the first one of the party.)
            const std::string text = m_player.read(m_player.view().game());
            if (is_summary(text) && (took_pokemon || orre_says(text, m_pokemon))){
                return "";
            }
            const std::vector<OrreLine> lines = m_player.read_lines(m_player.view().game());
            const bool summary = !took_summary && line_with(lines, "SUMMARY") >= 0;
            if (!summary && (took_pokemon || line_with(lines, m_pokemon) < 0)){
                m_player.press(OrrePress::NOTHING, 700ms);
                continue;
            }
            if (!choose(summary ? "SUMMARY" : m_pokemon)){
                return (summary ? "SUMMARY" : m_pokemon) + " could not be chosen in the party";
            }
            (summary ? took_summary : took_pokemon) = true;
            m_player.press(OrrePress::A, 1800ms);
        }
        return
            !took_pokemon ? m_pokemon + " was not found in the party" :
            !took_summary ? "SUMMARY was not found in the party" :
            "the summary was not recognised";
    }
    static bool is_summary(const std::string& text){
        int words = 0;
        for (const char* word : {"TYPE", "ID No", "ABILITY", "nature", "MEMO", "NAME", "EXP. POINTS", "SKILLS"}){
            words += orre_says(text, word);
        }
        return words >= 2;
    }

    std::string throw_ball(bool second_target){
        m_player.press(OrrePress::A, 1200ms);
        auto line_of_ball = [&]{
            m_player.snapshot();
            m_lines = m_player.read_lines(m_player.view().game());
            return line_with(m_lines, m_ball);
        };
        int line = line_of_ball();
        for (int pockets = 0; line < 0 && pockets < 7; pockets++){
            m_player.press(OrrePress::RIGHT, 700ms);
            line = line_of_ball();
        }
        if (line < 0){
            for (int c = 0; c < 3; c++){
                m_player.press(OrrePress::B, 700ms);
            }
            return m_ball + " was not found in the bag";
        }
        //  The mark is at the top of a pocket that was not opened before.
        const ImageFloatBox& place = m_lines[(size_t)line].box;
        const bool first = std::none_of(m_lines.begin(), m_lines.end(), [&](const OrreLine& x){
            return x.box.y < place.y - 0.02 && std::abs(x.box.x - place.x) < 0.03;
        });
        if (!first && !choose(m_ball) && ++m_not_chosen < 2){
            for (int c = 0; c < 3; c++){
                m_player.press(OrrePress::B, 700ms);
            }
            return "the program could not see which line of the bag is chosen";
        }
        //  (The second time it takes what is chosen: a reset undoes it.)

        //  Some menus ask once more if it should be used.
        for (int c = 0; c < 4; c++){
            m_player.press(OrrePress::A, 900ms);
            if (line_of_ball() < 0){
                break;
            }
        }
        const std::string text = m_player.read(m_player.view().text());
        const OrreScreen screen = orre_screen(text);
        if (screen == OrreScreen::COMMAND){
            return "";
        }
        //  At whom.
        if (second_target){
            m_player.press(OrrePress::RIGHT, 500ms);
        }
        m_player.press(OrrePress::A, 900ms);
        return "";
    }

private:
    OrrePlayer& m_player;
    const std::string m_pokemon;
    const std::string m_ball;
    const std::vector<DqWords>& m_favourites;
    const std::vector<ColosseumStep>& m_way;
    std::vector<OrreLine> m_lines;
    std::string m_sent_out;
    int m_not_chosen = 0;
    bool m_snagged = false;
};


//  Waits until the console starts again.
bool wait_for_dark(OrrePlayer& player, WallClock limit){
    while (current_time() < limit){
        if (!player.snapshot() || player.brightness() < DARK){
            return true;
        }
        player.press(OrrePress::NOTHING, 150ms);
    }
    return false;
}

}   //  namespace



//
//  The program
//

PokemonColosseumHunt_Descriptor::PokemonColosseumHunt_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonColosseum:ShinyHunt",
        orre_game_name(OrreGame::COLOSSEUM), "Shiny Hunt",
        "",
        "Reset for a shiny Shadow Pokemon. Every try snags it and looks at its summary.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct PokemonColosseumHunt_Descriptor::Stats : public StatsTracker{
    Stats()
        : tries(m_stats["Tries"])
        , different(m_stats["Different"])
        , failed(m_stats["Errors"])
    {
        m_display_order.emplace_back("Tries");
        m_display_order.emplace_back("Different");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& tries;
    std::atomic<uint64_t>& different;
    std::atomic<uint64_t>& failed;
};
std::unique_ptr<StatsTracker> PokemonColosseumHunt_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PokemonColosseumHunt_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PokemonColosseumHunt>();
}


PokemonColosseumHunt::PokemonColosseumHunt()
    : HOW_TO(
        "<b>Before you start:</b> the game must be in English. Save at the PC that is closest to the trainer, <b>before "
        "you ever met this Shadow Pokemon</b>: the first time that it is sent out decides for good if you get a shiny one. "
        "Beat the other trainers on the way first. Bring at least two strong Pokemon, no other one of its kind, and leave a place free in your "
        "party. Put the ball at the top of its pocket.<br><br>"
        "In every try the program resets, walks to the trainer, snags the Pokemon, wins the battle and looks at its "
        "summary. It never saves. "
        "<b>In this game a Shadow Pokemon never sparkles in that battle:</b> only when you snag it, it becomes shiny or "
        "not. Every Shadow Pokemon can be. Espeon, Umbreon, Plusle and Ho-Oh never are.<br><br>"
        "What a shiny one looks like on the summary is not known. So the program compares the colours with those of the "
        "tries before, and stops when they are clearly different. Then save the game yourself. The first try has nothing "
        "to compare with: look at that one yourself, and press Stop when it is shiny.<br><br>"
        "<b>One in 8192 is shiny, and a try takes some minutes: on average that is weeks.</b><br><br>"
        "Experimental: not tried on a console yet. The first menus, the bag, the party and the summary were made without "
        "pictures of the game. Watch the first tries."
    )
    , RESET(
        "<b>How to reset:</b><br>The game has no buttons for it. A BlueRetro adapter only has them when it is built into "
        "the GameCube with the wire of the reset button.",
        {
            {ColosseumReset::BLUERETRO,     "blueretro",    "The reset buttons of a BlueRetro adapter"},
            {ColosseumReset::MYSELF,        "myself",       "I press the reset button when the program asks"},
            {ColosseumReset::SUSPEND_POINT, "suspend",      "Switch 2: the first suspend point (when the game comes to the GameCube app)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ColosseumReset::BLUERETRO
    )
    , WAY(
        false,
        "<b>The way from the PC to the trainer:</b><br>Steps with a comma between them: how the stick is held (up, down, "
        "left, right, up left and so on) and for how many seconds, \"wait\" and the seconds, or A. Walk into walls where you "
        "can: then it ends at the same place every time. At the end the program talks to the trainer.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "down 1.5, wait 3, up left 2, A, right 0.8"
    )
    , POKEMON(
        "<b>Shadow Pokemon:</b>",
        shadow_pokemon_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , BALL(
        false,
        "<b>Ball:</b><br>As the game writes it. A reset gives it back, so take the best one that you have.",
        LockMode::LOCK_WHILE_RUNNING,
        "ULTRA BALL",
        "MASTER BALL"
    )
    , MOVES(
        false,
        "<b>Moves to use:</b><br>As the game writes them, the best one first, with a comma between them. A Pokemon "
        "that has none of them uses the move that is chosen already. A move without PP is left out.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Surf, Earthquake, Psychic"
    )
    , DIFFERENCE(
        "<b>Stop when the colours are this different (%):</b><br>The log says how different every try is. When normal ones "
        "differ more among themselves, the program stops later by itself.",
        LockMode::LOCK_WHILE_RUNNING,
        2.5, 0.2, 50
    )
    , MAX_TRIES(
        "<b>Stop after this many tries:</b><br>0: no limit.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 1000000
    )
    , NOTIFICATION_FOUND("Found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_RESET("Press reset", true, true, ImageAttachmentMode::NO_SCREENSHOT, {"Notifs"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_RESET,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(RESET);
    PA_ADD_OPTION(WAY);
    PA_ADD_OPTION(POKEMON);
    PA_ADD_OPTION(BALL);
    PA_ADD_OPTION(MOVES);
    PA_ADD_OPTION(DIFFERENCE);
    PA_ADD_OPTION(MAX_TRIES);
    PA_ADD_OPTION(KEEP_PICTURES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void PokemonColosseumHunt::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    PokemonColosseumHunt_Descriptor::Stats& stats = env.current_stats<PokemonColosseumHunt_Descriptor::Stats>();

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (!context->is_ready()){
        throw UserSetupError(env.logger(), "Controller is not ready.");
    }
    const ColosseumReset how = RESET;
    std::vector<ColosseumStep> way;
    std::string wrong;
    if (!colosseum_way(WAY, way, wrong)){
        throw UserSetupError(
            env.logger(),
            "The way to the trainer: \"" + wrong + "\" is not a step. Write it like this: down 1.5, wait 3, up left 2, A."
        );
    }
    if (way.empty() && how != ColosseumReset::SUSPEND_POINT){
        throw UserSetupError(
            env.logger(),
            "Write down the way from the PC to the trainer. The game only saves at a PC, so every try begins there."
        );
    }
    if (split_words(BALL).empty()){
        throw UserSetupError(env.logger(), "Fill in the ball to throw, as the game writes it.");
    }
    OrrePlayer player(
        env, context, OrreGame::COLOSSEUM,
        how == ColosseumReset::SUSPEND_POINT ? OrreConsole::GAMECUBE_APP : OrreConsole::GAMECUBE
    );
    ResetPictures pictures(env.console, "Colosseum-ShinyHunt", KEEP_PICTURES);
    const std::vector<DqWords> favourites = split_words(MOVES);
    const std::string pokemon = shadow_pokemon()[POKEMON.current_value()];

    std::mt19937 random(std::random_device{}());
    //  What went wrong, or nothing.
    auto reset = [&]() -> std::string{
        switch (how){
        case ColosseumReset::BLUERETRO:
            pbf_press_button(context, BUTTON_ZL | BUTTON_ZR | BUTTON_PLUS | BUTTON_Y, 1500ms, 100ms);
            context.wait_for_all_requests();
            return wait_for_dark(player, current_time() + RESET_TIME) ? "" :
                "the console did not reset. That only works with a BlueRetro adapter inside the GameCube, on the wire of "
                "its reset button";
        case ColosseumReset::MYSELF:
            env.log("Press the reset button of the GameCube.", COLOR_PURPLE);
            send_program_notification(
                env, NOTIFICATION_RESET, COLOR_BLUE,
                "Press reset", {{"Shiny Hunt:", "Press the reset button of the GameCube. The program does the rest."}}, ""
            );
            return wait_for_dark(player, current_time() + PLAYER_RESET_TIME) ? "" : "nobody pressed the reset button";
        case ColosseumReset::SUSPEND_POINT:{
            const std::string problem = player.choose_first_suspend_point();
            if (!problem.empty()){
                return problem;
            }
            player.press(OrrePress::A, 2500ms);
            //  The game goes on from the same moment every time: only another
            //  time to begin the battle gives another Pokemon.
            const uint32_t wait = std::uniform_int_distribution<uint32_t>(0, 60000)(random);
            env.log("Waits " + std::to_string(wait) + " ms before the battle.");
            context.wait_for(Milliseconds(wait));
            return "";
        }
        }
        return "";
    };

    NormalColours normal(DIFFERENCE / 100);
    int failed_tries = 0;
    for (uint32_t number = 1;; number++){
        const uint32_t max_tries = MAX_TRIES;
        if (max_tries != 0 && number > max_tries){
            env.log("No other colours in " + std::to_string(max_tries) + " tries.", COLOR_ORANGE);
            break;
        }
        env.log("Try " + std::to_string(number), COLOR_PURPLE);
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        std::string failed = reset();
        if (!failed.empty() && how != ColosseumReset::SUSPEND_POINT){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT, "No reset: " + failed + ".", env.console
            );
        }
        HuntTry hunt(player, pokemon, BALL, favourites, way);
        if (failed.empty()) failed = hunt.start_the_battle(how != ColosseumReset::SUSPEND_POINT);
        if (failed.empty()) failed = hunt.snag();
        if (failed.empty()) failed = hunt.open_summary();
        stats.tries++;
        if (!failed.empty() && hunt.snagged()){
            //  It can be the shiny one.
            env.update_stats();
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                pokemon + " is snagged, but the program did not get to its summary: " + failed
                    + ". Look at it yourself before you start again.",
                env.console
            );
        }
        if (!failed.empty()){
            stats.failed++;
            env.update_stats();
            env.log("This try did not get to the summary: " + failed + ".", COLOR_RED);
            if (++failed_tries >= MAX_FAILED_TRIES){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    std::to_string(MAX_FAILED_TRIES) + " tries in a row did not get to the summary. The last one: "
                        + failed + ".",
                    env.console
                );
            }
            continue;
        }
        failed_tries = 0;

        const NormalColours::Result result = normal.add(hunt.look_at_the_colours());
        pictures.add(*player.screen().frame);
        const std::string difference =
            tostr_fixed(result.difference * 100, 1) + "% different, up to " + tostr_fixed(result.limit * 100, 1)
                + "% is normal";
        if (result.first){
            env.log("The first one: the others are compared with it. Look at it yourself.", COLOR_PURPLE);
            env.update_stats();
            if (how != ColosseumReset::MYSELF){
                //  Time to look, and to press Stop.
                env.log("The next try begins in a minute.");
                context.wait_for(FIRST_LOOK);
            }
            continue;
        }
        if (!result.different){
            env.log(difference + ".");
            env.update_stats();
            continue;
        }

        stats.different++;
        env.update_stats();
        const std::string found =
            "The colours of " + pokemon + " are not as before (" + difference + "). The game waits on its summary. It is "
            "not saved yet.";
        env.log(found, COLOR_GREEN);
        send_program_notification(
            env, NOTIFICATION_FOUND, COLOR_GREEN,
            "Found", {{"Shiny Hunt:", found}}, "", *player.screen().frame, true
        );
        break;
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//
//  Tests
//

namespace{

//  A summary: a Pokemon of two colours that moves, and other texts every time.
ImageRGB32 made_up_summary(uint32_t body, uint32_t belly, int number, double light){
    ImageRGB32 image(640, 480);
    std::minstd_rand random((uint32_t)number + 1);
    auto shade = [&](uint32_t color){
        uint32_t ret = 0xff000000;
        for (int shift = 0; shift < 24; shift += 8){
            const double noise = (double)(random() % 9) - 4;
            const double value = std::clamp((double)((color >> shift) & 0xff) * light + noise, 0.0, 255.0);
            ret |= (uint32_t)value << shift;
        }
        return ret;
    };
    const double at_x = 170 + number % 7;
    const double at_y = 240 + number % 5;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const double far_x = ((double)x - at_x) / 80;
            const double far_y = ((double)y - at_y) / 110;
            const double away = far_x * far_x + far_y * far_y;
            const bool letter = x > 320 && x < 580 && y / 24 % 2 == 0 && (x / 6 * 7 + y / 4 * 3 + (size_t)number * 5) % 5 < 2;
            image.pixel(x, y) = shade(
                away < 0.3 ? belly : away < 1 ? body : letter ? 0xfff0f0f0 : 0xff303c78
            );
        }
    }
    return image;
}

class Test_ColosseumHunt_Colours : public UnitTest{
public:
    Test_ColosseumHunt_Colours()
        : UnitTest("AIPlaysAll::ColosseumHunt - other colours on the summary")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        struct Coat{
            const char* name;
            uint32_t body;
            uint32_t belly;
            uint32_t shiny_body;
            uint32_t shiny_belly;
        };
        for (const Coat& coat : {
            Coat
            {"yellow to orange", 0xffe0c850, 0xfff0e8c0, 0xffd08838, 0xfff0e8c0},
            {"brown to grey",    0xff9c6034, 0xffd8d0c0, 0xff7c7468, 0xffd8d0c0},
            {"blue to green",    0xff4870c0, 0xffe0e0e8, 0xff40a078, 0xffe0e0e8},
        }){
            NormalColours normal(0.025);
            for (int c = 0; c < 40; c++){
                //  The picture of a capture card is not always as light.
                const NormalColours::Result result = normal.add(
                    colour_parts(made_up_summary(coat.body, coat.belly, c, 0.97 + 0.01 * (c % 7)))
                );
                check(
                    !result.different && result.first == (c == 0),
                    std::string(coat.name) + ", try " + std::to_string(c) + ": " + std::to_string(result.difference)
                );
            }
            const NormalColours::Result shiny = normal.add(
                colour_parts(made_up_summary(coat.shiny_body, coat.shiny_belly, 40, 1.0))
            );
            logger.log(
                std::string(coat.name) + ": " + std::to_string(shiny.difference) + ", normal up to "
                    + std::to_string(shiny.limit)
            );
            check(shiny.different, std::string(coat.name) + ": the shiny one is not seen");
            check(!normal.add(colour_parts(made_up_summary(coat.body, coat.belly, 41, 1.0))).different, "and it does not count for the others");
        }
        ColourParts all = colour_parts(made_up_summary(0xffe0c850, 0xfff0e8c0, 1, 1));
        double sum = 0;
        for (double part : all.parts){
            sum += part;
        }
        check(std::abs(sum - 1) < 0.001, "the parts together are 1: " + std::to_string(sum));

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  A battle against one trainer: his first Pokemon and the Shadow Pokemon, or
//  that one alone in the second turn.
struct MadeUpShadowBattle{
    enum class Place{ INTRO, SENT, COMMAND, MOVES, TARGET, THROWN, TURN, FAINTED, DEFEATED, FIELD };
    WallClock now = WallClock() + std::chrono::hours(1000);
    WallClock since = now;
    Place place = Place::INTRO;
    bool shadow_is_second = false;  //  At the right.
    bool comes_later = false;       //  Only after the first one fainted.
    bool names_above = true;
    bool late = false;              //  The program only looks from the first menu.
    bool dies = false;              //  The own Pokemon hit it.
    bool no_call = false;           //  CALL does nothing.
    bool unread = false;            //  That it is snagged can't be read.
    int needs = 1;                  //  Throws that reach it.
    int pokemon = 0;
    int own = 2;
    int cursor = 0;
    int turn = 0;
    bool there = true;
    bool snagged = false;
    int threw_at = -1;
    int throws = 0;
    int reached = 0;
    int attacks_on_it = 0;
    int attacks = 0;
    int bag = 0;

    void go(Place next){
        place = next;
        since = now;
    }
    void next_pokemon(){
        cursor = 0;
        if (++pokemon < own){
            go(Place::COMMAND);
        }else{
            pokemon = 0;
            go(threw_at >= 0 ? Place::THROWN : Place::TURN);
        }
    }
    void throw_at(int target){
        throws++;
        threw_at = target;
        next_pokemon();
    }
    void pass(uint32_t ms){
        now += std::chrono::milliseconds(ms);
        const auto time = now - since;
        if (place == Place::INTRO && time > 4s){
            go(Place::SENT);
        }else if (place == Place::SENT && time > 3s){
            go(Place::COMMAND);
        }else if (place == Place::THROWN && time > 5s){
            const bool at_it = there && threw_at == (shadow_is_second ? 1 : 0);
            threw_at = -1;
            reached += at_it;
            if (at_it && reached >= needs){
                snagged = true;
                there = false;
            }
            go(Place::TURN);
        }else if (place == Place::TURN && time > 9s){
            turn++;
            if (dies){
                go(Place::FAINTED);
            }else if (comes_later && turn == 2){
                there = true;
                go(Place::SENT);
            }else if (snagged && turn >= 4){
                go(Place::DEFEATED);
            }else{
                go(Place::COMMAND);
            }
        }
    }
    void press(OrrePress button){
        const bool a = button == OrrePress::A;
        const bool b = button == OrrePress::B;
        switch (place){
        case Place::COMMAND:
            if (button == OrrePress::RIGHT && cursor % 2 == 0) cursor++;
            if (button == OrrePress::LEFT && cursor % 2 == 1) cursor--;
            if (button == OrrePress::DOWN && cursor < 2) cursor += 2;
            if (button == OrrePress::UP && cursor >= 2) cursor -= 2;
            if (a && cursor == 0) go(Place::MOVES);
            if (a && cursor == 1) bag++;
            if (a && cursor == 3 && !no_call) next_pokemon();
            break;
        case Place::MOVES:      if (a) go(Place::TARGET); if (b) go(Place::COMMAND); break;
        case Place::TARGET:
            if (a){ attacks++; attacks_on_it += there && !shadow_is_second; next_pokemon(); }
            if (b) go(Place::MOVES);
            break;
        case Place::FAINTED: case Place::DEFEATED: if (a || b) go(Place::FIELD); break;
        default: break;
        }
    }
    OrreLook look() const{
        OrreLook ret;
        switch (place){
        case Place::INTRO:      ret.text = "MIROR B. would like\nto battle!"; break;
        case Place::SENT:       ret.text = there ? "MIROR B. sent out\nMAKUHITA!" : "MIROR B. sent out\nLUDICOLO!"; break;
        case Place::COMMAND:    ret.text = "ESPEON\nFIGHT ITEM\nPOKEMON CALL"; ret.chosen = cursor; break;
        case Place::MOVES: case Place::TARGET:
            ret.text = "ESPEON\nPSYCHIC BITE PP 9/ 9\nSWIFT Move Type PSYCHC";
            ret.moves = {"PSYCHIC", "BITE", "SWIFT", ""};
            ret.chosen = 0;
            ret.pp = 9;
            break;
        case Place::THROWN:
            if (now - since < 2s) ret.text = "KEV used the\nULTRA BALL!";
            else if (threw_at != (shadow_is_second ? 1 : 0)) ret.text = "The TRAINER blocked the BALL!";
            else if (unread) ret.text = "MAKUHITA wxxx";
            else ret.text = reached + 1 >= needs ? "MAKUHITA was\nsuccessfully Snagged!" : "Oh, no!\nThe POKEMON broke free!";
            break;
        case Place::TURN:       if ((now - since) / 1s % 4 < 2) ret.text = "ESPEON used\nPSYCHIC!"; break;
        case Place::FAINTED:    ret.text = "MAKUHITA fainted!"; break;
        case Place::DEFEATED:   ret.text = "KEV defeated\nMIROR B.!"; break;
        case Place::FIELD: break;
        }
        return ret;
    }
    std::string above() const{
        return names_above && there ? "LUDICOLO Lv. 28\nMAKUHITA Lv. 30" : "LUDICOLO Lv. 28";
    }
};

class Test_ColosseumHunt_Snag : public UnitTest{
public:
    Test_ColosseumHunt_Snag()
        : UnitTest("AIPlaysAll::ColosseumHunt - snagging in a made-up battle")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Action = ColosseumSnag::Action;
        std::string failures;
        //  What went wrong, or nothing.
        auto play = [](MadeUpShadowBattle& game) -> std::string{
            ColosseumSnag battle("Makuhita", split_words("Psychic"), game.now);
            while (game.late && game.place != MadeUpShadowBattle::Place::COMMAND){
                battle.read_before(game.look().text);
                game.pass(350);
            }
            for (int c = 0; c < 5000; c++){
                game.pass(350);
                const OrreLook look = game.look();
                const ColosseumSnag::Next next = battle.next(look, battle.looks_for_it() ? game.above() : "", game.now);
                switch (next.action){
                case Action::PRESS:
                    game.press(next.step.press);
                    game.pass(next.step.wait_ms + 120);
                    break;
                case Action::THROW:
                    //  The bag takes a while.
                    if (game.place != MadeUpShadowBattle::Place::COMMAND || game.cursor != 1){
                        return "ITEM is not chosen";
                    }
                    for (int time = 0; time < 9; time++){
                        game.now += 1s;
                    }
                    game.throw_at(battle.second_target() ? 1 : 0);
                    battle.thrown(true, game.now);
                    break;
                case Action::DONE:
                    return "";
                case Action::FAILED:
                    return battle.problem();
                }
            }
            return "it does not end";
        };
        auto check = [&](const std::string& name, MadeUpShadowBattle game, bool ok, int throws, bool may_hit = false){
            const std::string problem = play(game);
            if (problem.empty() != ok || (throws >= 0 && game.throws != throws) || game.snagged != ok ||
                (game.attacks_on_it > 0 && !may_hit) || game.bag > 0
            ){
                failures += name + ": " + problem + ", " + std::to_string(game.throws) + " throws, "
                    + std::to_string(game.attacks_on_it) + " attacks on it\n";
            }
        };

        check("at the left", {}, true, 1);
        MadeUpShadowBattle game;
        game.shadow_is_second = true;
        check("at the right", game, true, 2);
        game.needs = 3;
        check("at the right, three balls", game, true, 4);
        game = {};
        game.needs = 4;
        check("four balls", game, true, 4);
        game = {};
        game.comes_later = true;
        game.there = false;
        check("it comes later", game, true, 1);
        game = {};
        game.own = 1;
        check("one Pokemon of my own", game, true, 1);
        game = {};
        game.names_above = false;
        check("only the text says that it is there", game, true, 1);
        game.late = true;
        check("only a text before the first menu says it", game, true, 1);
        game = {};
        game.needs = 100;
        check("no ball holds it", game, false, 15);
        game = {};
        game.dies = true;
        game.needs = 100;
        check("it fainted", game, false, -1, true);
        game = {};
        game.unread = true;
        check("nobody read that it was snagged", game, true, -1);
        game = {};
        game.no_call = true;
        if (play(game) == "it does not end"){
            failures += "CALL does nothing: it does not end\n";
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_ColosseumHunt_Start : public UnitTest{
public:
    Test_ColosseumHunt_Start()
        : UnitTest("AIPlaysAll::ColosseumHunt - from the reset to the trainer")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Press = ColosseumStart::Press;
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const WallClock begin = WallClock() + std::chrono::hours(1000);

        //  The first menus.
        for (const auto& [text, press, fails] : {
            std::tuple<const char*, Press, bool>
            {"", Press::A, false},
            {"PRESS START", Press::START, false},
            {"STORY MODE\nBATTLE MODE\nOPTIONS", Press::STORY_MODE, false},
            {"CONTINUE\nNEW GAME", Press::CONTINUE, false},
            {"NEW GAME\nOPTIONS", Press::NOTHING, true},
            {"The Memory Card is corrupted.\nFormat it?", Press::NOTHING, true},
            {"POKEMON STORAGE\nITEM STORAGE\nSAVE\nEXIT", Press::B, false},
        }){
            ColosseumStart start(true, begin);
            check(start.next(text, false, begin) == press && start.problem().empty() != fails, "\"" + std::string(text) + "\"");
        }
        {
            ColosseumStart start(true, begin);
            start.next("", false, begin + 5min);
            check(!start.problem().empty(), "it does not press A forever");
        }

        //  The PC is in front of the player after CONTINUE: nothing before the way.
        {
            ColosseumStart start(true, begin);
            WallClock now = begin;
            start.next("CONTINUE\nNEW GAME", false, now);
            check(!start.too_early(), "a battle after CONTINUE is one of this try");
            Press press = Press::NOTHING;
            for (int c = 0; c < 200 && press == Press::NOTHING; c++){
                now += 500ms;
                press = start.next("", now - begin < 10s, now);
            }
            check(press == Press::WALK && now - begin >= 15s && now - begin < 20s, "it waits until the game is loaded");
            now += 40s;
            start.walked(now);
            check(start.next("", false, now + 1s) == Press::A, "it talks to the trainer");
            check(start.next("You want to save her?", false, now + 2s) == Press::B, "never a yes to this");
            check(start.next("I will show you my SHADOW POKEMON!", false, now + 3s) == Press::A, "it goes on");
            check(start.next("", false, now + 20s) == Press::A && start.problem().empty(), "a silence");
            start.next("", false, now + 40s);
            check(!start.problem().empty(), "nobody is there");
        }
        {
            ColosseumStart start(true, begin);
            start.next("CONTINUE\nNEW GAME", false, begin);
            check(
                start.next("CONTINUE\nNEW GAME", false, begin + 5s) == Press::NOTHING &&
                start.next("CONTINUE\nNEW GAME", false, begin + 6s) == Press::CONTINUE,
                "the press on CONTINUE got lost"
            );
        }
        {
            //  The line was hard to find, and after the press the menu is still there
            //  for a moment: it does not walk yet.
            ColosseumStart start(true, begin);
            start.next("CONTINUE\nNEW GAME", false, begin);
            start.continued(begin + 12s);
            check(
                start.next("", false, begin + 13s) == Press::NOTHING && start.next("", false, begin + 20s) == Press::WALK,
                "it waits from the press on CONTINUE"
            );
        }
        {
            ColosseumStart start(true, begin);
            start.next("CONTINUE\nNEW GAME", false, begin);
            for (int c = 0; c < 1000 && start.problem().empty(); c++){
                start.next("", true, begin + c * 1s);
            }
            check(!start.problem().empty(), "it does not wait forever for a black picture");
        }
        {
            ColosseumStart start(false, begin);
            check(!start.too_early() && start.next("", false, begin) == Press::WALK, "from a suspend point it walks at once");
            start.walked(begin);
            start.next("ITEM STORAGE\nPOKEMON STORAGE", false, begin + 1s);
            check(!start.problem().empty(), "the PC is not the trainer");
        }

        //  The way.
        std::vector<ColosseumStep> way;
        std::string wrong;
        check(colosseum_way("Down 1.5, wait 3; up left 2,A , down-right 0.25,", way, wrong) && way.size() == 5, "a way: " + wrong);
        if (way.size() == 5){
            using Do = ColosseumStep::Do;
            check(way[0].what == Do::WALK && way[0].x == 0 && way[0].y == -1 && way[0].ms == 1500, "down");
            check(way[1].what == Do::WAIT && way[1].ms == 3000, "wait");
            check(way[2].what == Do::WALK && way[2].x < -0.7 && way[2].y > 0.7 && way[2].ms == 2000, "up left");
            check(way[3].what == Do::PRESS_A, "A");
            check(way[4].x > 0.7 && way[4].y < -0.7 && way[4].ms == 250, "down right");
        }
        check(colosseum_way(" , ", way, wrong) && way.empty(), "no way");
        const std::string endless = "left " + std::string(400, '9');
        for (const char* typed : {"down 1,5", "down", "wait", "around 2", "left 900", "3", "up down 1", "A 2", endless.c_str()}){
            check(!colosseum_way(typed, way, wrong) && !wrong.empty(), "\"" + std::string(typed) + "\" is not a way");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace


void add_tests_PokemonColosseumHunt(UnitTestDatabase& database){
    database.add<Test_ColosseumHunt_Colours>();
    database.add<Test_ColosseumHunt_Snag>();
    database.add<Test_ColosseumHunt_Start>();
}



}
}
