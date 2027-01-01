/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: what is on the screen
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <initializer_list>
#include <regex>
#include <sstream>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
//  split_words() and count_words(): words in a text that was read.
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonXdEevee.h"
#include "AIPlaysAll_PokemonOrreMenu.h"
#include "AIPlaysAll_PokemonOrreScreen.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace std::chrono_literals;


namespace{

//  Red, green and blue together, 0 to 765.
constexpr int BLACK = 45;
//  A picture this dark does not tell where the game is.
constexpr double TOO_DARK = 90;
//  No border is wider than this part of the picture.
constexpr double WIDEST_BORDER = 0.2;

//  The red mark: this part of its box is more red than green and blue. In the
//  videos 0.26 to 0.51 of it, and 0.00 where it is not.
constexpr double MARK_PART = 0.10;
constexpr int MARK_RED = 15;

//  The rows of the Suspend Menu, and how much lighter the chosen one is than
//  the others (red, green and blue together).
constexpr double SUSPEND_ROWS[6] = {0.279, 0.364, 0.451, 0.538, 0.624, 0.711};
constexpr double SUSPEND_LIGHTER = 90;


int sum_of(uint32_t pixel){
    return (int)((pixel >> 16) & 0xff) + (int)((pixel >> 8) & 0xff) + (int)(pixel & 0xff);
}

double brightness(const ImageViewRGB32& screen, const ImageFloatBox& box){
    return image_stats(extract_box_reference(screen, box)).average.sum();
}

}   //  namespace


//
//  Where things are
//

OrreView::OrreView(OrreGame game, OrreConsole console)
    : m_game(game)
{
    if (console == OrreConsole::GAMECUBE_APP){
        //  4:3 in the middle of 16:9, with a pattern on both sides.
        m_left = 0.125;
        m_right = 0.125;
        m_fixed = true;
    }
}

void OrreView::look_for_borders(const ImageViewRGB32& screen){
    if (m_fixed || !screen || image_stats(screen).average.sum() < TOO_DARK){
        return;
    }
    const size_t width = screen.width();
    const size_t height = screen.height();
    auto black_column = [&](size_t x){
        for (size_t y = 0; y < height; y += 4){
            if (sum_of(screen.pixel(x, y)) > BLACK){
                return false;
            }
        }
        return true;
    };
    auto black_row = [&](size_t y){
        for (size_t x = 0; x < width; x += 4){
            if (sum_of(screen.pixel(x, y)) > BLACK){
                return false;
            }
        }
        return true;
    };
    const size_t most_x = (size_t)((double)width * WIDEST_BORDER);
    const size_t most_y = (size_t)((double)height * WIDEST_BORDER);
    size_t left = 0;
    size_t right = 0;
    size_t top = 0;
    size_t bottom = 0;
    while (left < most_x && black_column(left)) left++;
    while (right < most_x && black_column(width - 1 - right)) right++;
    while (top < most_y && black_row(top)) top++;
    while (bottom < most_y && black_row(height - 1 - bottom)) bottom++;

    auto keep = [&](double& border, size_t pixels, size_t all){
        const double now = (double)pixels / (double)all;
        border = m_measured ? std::min(border, now) : now;
    };
    keep(m_left, left, width);
    keep(m_right, right, width);
    keep(m_top, top, height);
    keep(m_bottom, bottom, height);
    m_measured = true;
}

ImageFloatBox OrreView::box(double x, double y, double width, double height) const{
    const double all_x = 1 - m_left - m_right;
    const double all_y = 1 - m_top - m_bottom;
    return ImageFloatBox(m_left + x * all_x, m_top + y * all_y, width * all_x, height * all_y);
}
ImageFloatBox OrreView::game() const{
    return box(0, 0, 1, 1);
}
ImageFloatBox OrreView::text() const{
    return box(0.01, 0.56, 0.98, 0.39);
}
ImageFloatBox OrreView::field_menu() const{
    return box(0.66, 0.15, 0.32, 0.41);
}
ImageFloatBox OrreView::move(size_t index) const{
    const bool right = index % 2 != 0;
    const double y = index < 2 ? 0.777 : 0.837;
    if (m_game == OrreGame::XD){
        return right ? box(0.372, y, 0.255, 0.058) : box(0.098, y, 0.245, 0.058);
    }
    return right ? box(0.386, y - 0.007, 0.222, 0.055) : box(0.126, y - 0.007, 0.232, 0.055);
}
ImageFloatBox OrreView::pp() const{
    return m_game == OrreGame::XD ? box(0.635, 0.777, 0.31, 0.058) : box(0.615, 0.770, 0.31, 0.055);
}

int OrreView::chosen(const ImageViewRGB32& screen) const{
    const bool xd = m_game == OrreGame::XD;
    const double xs[2] = {xd ? 0.081 : 0.110, xd ? 0.357 : 0.374};
    const double ys[2] = {xd ? 0.807 : 0.794, xd ? 0.867 : 0.854};

    int ret = -1;
    double most = 0;
    double second = 0;
    for (int index = 0; index < 4; index++){
        const ImageViewRGB32 image = extract_box_reference(
            screen, box(xs[index % 2] - 0.018, ys[index / 2] - 0.025, 0.036, 0.050)
        );
        size_t red = 0;
        for (size_t y = 0; y < image.height(); y++){
            for (size_t x = 0; x < image.width(); x++){
                const uint32_t pixel = image.pixel(x, y);
                const int r = (int)((pixel >> 16) & 0xff);
                const int g = (int)((pixel >> 8) & 0xff);
                const int b = (int)(pixel & 0xff);
                red += r - std::max(g, b) > MARK_RED;
            }
        }
        const double part = (double)red / (double)std::max<size_t>(image.width() * image.height(), 1);
        if (part > most){
            second = most;
            most = part;
            ret = index;
        }else{
            second = std::max(second, part);
        }
    }
    return most >= MARK_PART && most >= 2 * second ? ret : -1;
}

int suspend_menu_row(const ImageViewRGB32& screen){
    //  The names of the rows are at the right of them: their left part is even.
    std::array<double, 6> rows;
    for (size_t c = 0; c < rows.size(); c++){
        rows[c] = brightness(screen, ImageFloatBox(0.135, SUSPEND_ROWS[c] - 0.015, 0.110, 0.030));
    }
    const size_t lightest = (size_t)(std::max_element(rows.begin(), rows.end()) - rows.begin());
    for (size_t c = 0; c < rows.size(); c++){
        if (c != lightest && rows[lightest] - rows[c] < SUSPEND_LIGHTER){
            return -1;
        }
    }
    return (int)lightest;
}
bool suspend_menu_first_slot(const ImageViewRGB32& screen){
    const double first = brightness(screen, ImageFloatBox(0.690, 0.250, 0.180, 0.028));
    const double second = brightness(screen, ImageFloatBox(0.690, 0.447, 0.180, 0.028));
    return first - second >= SUSPEND_LIGHTER;
}


//
//  What it says
//

namespace{

//  Phrases that were made ready once.
struct Phrases{
    std::vector<std::u32string> letters;
    Phrases(std::initializer_list<const char*> phrases){
        for (const char* phrase : phrases){
            letters.emplace_back(OCR::normalize_utf32(phrase));
        }
    }
    //  One of them.
    bool in(const std::u32string& text) const{
        return std::any_of(letters.begin(), letters.end(), [&](const std::u32string& phrase){
            return count_words(text, phrase) > 0;
        });
    }
};

}   //  namespace

bool orre_says(const std::string& text, const std::string& phrase){
    return count_words(OCR::normalize_utf32(text), OCR::normalize_utf32(phrase)) > 0;
}

OrreScreen orre_screen(const std::string& text){
    static const Phrases MOVE_TYPE{"Move Type"};
    static const Phrases FIGHT{"FIGHT"};
    static const Phrases COMMANDS{"CALL", "GIVE IN", "ITEM"};
    static const Phrases SHIFT{"SHIFT"};
    static const Phrases SUMMARY{"SUMMARY", "Do what with"};
    static const Phrases CHOOSE{"Choose a POKEMON"};
    static const Phrases EVOLVING{"is evolving"};
    static const Phrases DELETE{"Delete a move", "to make room for", "Should a move be deleted"};
    static const Phrases STOP{"Stop learning", "Give up on learning", "Stop trying to teach"};
    static const Phrases WON{
        "winning your challenge", "marvelous run of battles", "You're the champion", "championship prize", "cash prize",
    };
    static const Phrases LOST{
        "Thank you for making a challenge", "the results weren't the best", "come back to train",
    };
    static const Phrases DESK{
        "Would you like to enter", "knockout challenge", "Will you be entering with", "you will participate with",
    };

    const std::u32string letters = OCR::normalize_utf32(text);
    //  A letter or two are read in any picture.
    if (letters.size() < 3){
        return OrreScreen::NOTHING;
    }
    if (MOVE_TYPE.in(letters) || read_orre_pp(text) >= 0){
        return OrreScreen::MOVES;
    }
    if (FIGHT.in(letters) && COMMANDS.in(letters)){
        return OrreScreen::COMMAND;
    }
    if (SHIFT.in(letters) && SUMMARY.in(letters)){
        return OrreScreen::SHIFT_MENU;
    }
    for (const auto& [phrases, screen] : {
        std::pair<const Phrases&, OrreScreen>
        {CHOOSE,    OrreScreen::CHOOSE_POKEMON},
        {EVOLVING,  OrreScreen::EVOLVING},
        {STOP,      OrreScreen::STOP_LEARNING},
        {DELETE,    OrreScreen::DELETE_MOVE},
        {WON,       OrreScreen::WON},
        {LOST,      OrreScreen::LOST},
        {DESK,      OrreScreen::DESK},
    }){
        if (phrases.in(letters)){
            return screen;
        }
    }
    return OrreScreen::OTHER_TEXT;
}

bool orre_is_short(const std::string& text){
    return OCR::normalize_utf32(text).size() < 6;
}

int read_orre_pp(const std::string& text){
    static const std::regex PP("P\\s*P[^0-9/]{0,6}([0-9]{1,2})\\s*/\\s*[0-9]{1,2}");
    std::smatch match;
    return std::regex_search(text, match, PP) ? std::stoi(match[1].str()) : -1;
}

void read_xd_summary(const std::string& text, XdEeveeSeen& seen){
    std::smatch match;
    auto number = [&](const char* pattern, size_t group){
        return std::regex_search(text, match, std::regex(pattern)) ? std::stoi(match[group].str()) : -1;
    };
    const int id = number("ID\\s*N[o0]\\s*\\.?\\s*([0-9]{1,5})(?![0-9])", 1);
    if (id >= 0 && id <= 0xffff){
        seen.trainer_id = id;
        const int nature = xd_read_nature(text);
        if (nature >= 0){
            seen.nature = nature;
        }
        return;
    }
    if (std::regex_search(text, match, std::regex("ATTACK"))){
        static const char* const STATS[6] = {
            "[0-9]{1,3}\\s*/\\s*([0-9]{1,3})",
            "ATTACK\\s*([0-9]{1,3})",
            "DEFEN[SC]E\\s*([0-9]{1,3})",
            "SP\\.?\\s*ATK\\.?\\s*([0-9]{1,3})",
            "SP\\.?\\s*DEF\\.?\\s*([0-9]{1,3})",
            "SPEED\\s*([0-9]{1,3})",
        };
        for (size_t c = 0; c < seen.stats.size(); c++){
            const int stat = number(STATS[c], 1);
            if (stat >= 0){
                seen.stats[c] = stat;
            }
        }
    }
}


//
//  What to do
//

namespace{

//  Longer than any film before the first battle.
constexpr auto DESK_LIMIT = 4min;
//  Longer than any turn, and than the way to the next battle.
constexpr auto FIGHT_LIMIT = 5min;
constexpr auto EVOLUTION_LIMIT = 40s;
//  No text for this long: something may wait for a button that is not said.
constexpr auto QUIET_LIMIT = 8s;
//  A turn takes longer than this: the same Pokemon choosing again so soon means
//  that the game did not take the move, and a menu that was away for this long
//  that a turn was played.
constexpr auto SHORTEST_TURN = 6s;

//  As a move of the four, "wanted" was read as "name".
bool same_move(const std::string& name, const DqWords& wanted){
    const std::u32string letters = OCR::normalize_utf32(name);
    return letters.size() <= wanted.letters.size() + 1 && count_words(letters, wanted.letters) > 0;
}

std::string first_line(const std::string& text){
    return text.substr(0, text.find('\n'));
}

}   //  namespace

OrreRound::~OrreRound() = default;
OrreRound::OrreRound(std::vector<DqWords> favourites, WallClock now)
    : m_favourites(std::move(favourites))
    , m_since(now)
    , m_last_progress(now)
    , m_last_menu_at(now)
    , m_last_text_at(now)
{}
void OrreRound::begin_fighting(WallClock now){
    m_state = State::FIGHTING;
    m_since = now;
    m_last_progress = now;
    m_last_menu_at = now;
    m_last_text_at = now;
}

OrreStep OrreRound::towards(int from, int to){
    //  Up first: a Pokemon with three moves has nothing at the bottom right,
    //  and the mark may not go there.
    m_directions++;
    if (from >= 2 && to < 2){
        return {OrrePress::UP, 250};
    }
    if (from % 2 != to % 2){
        return {from % 2 == 0 ? OrrePress::RIGHT : OrrePress::LEFT, 250};
    }
    return {from < to ? OrrePress::DOWN : OrrePress::UP, 250};
}

OrreStep OrreRound::command(const OrreLook& look){
    m_picked = false;
    m_presses = 0;
    m_useless.fill(false);
    m_choices = 0;
    m_moved = false;
    m_sent = false;
    m_second = false;
    if (look.chosen > 0 && m_directions < 6){
        return towards(look.chosen, 0);
    }
    m_directions = 0;
    m_commands++;
    return {OrrePress::A, 500};
}

int OrreRound::pick_move(const OrreLook& look) const{
    std::array<bool, 4> usable;
    for (size_t c = 0; c < usable.size(); c++){
        usable[c] = !m_useless[c] && !OCR::normalize_utf32(look.moves[c]).empty();
    }
    for (const DqWords& favourite : m_favourites){
        for (size_t c = 0; c < usable.size(); c++){
            if (usable[c] && same_move(look.moves[c], favourite)){
                return (int)c;
            }
        }
    }
    if (look.chosen >= 0 && !m_useless[(size_t)look.chosen]){
        return look.chosen;
    }
    for (size_t c = 0; c < usable.size(); c++){
        if (usable[c]){
            return (int)c;
        }
    }
    return std::max(look.chosen, 0);
}

OrreStep OrreRound::moves(const OrreLook& look, WallClock now){
    if (m_picked){
        //  Whom to use it on: the first opponent, where the mark is. (The text
        //  is the same as before the press, so a lost press comes here too.)
        if (m_presses < 5){
            m_presses++;
            return {OrrePress::A, 600};
        }
        m_picked = false;
        m_presses = 0;
        if (look.chosen >= 0){
            //  B can go back to FIGHT, and from there it begins again.
            m_useless[(size_t)look.chosen] = true;
            m_given[{first_line(look.text), look.chosen}] = now;
        }
        return {OrrePress::B, 600};
    }

    const std::string name = first_line(look.text);
    for (int c = 0; c < 4; c++){
        const auto given = m_given.find({name, c});
        if (given != m_given.end() && now - given->second < SHORTEST_TURN){
            m_useless[(size_t)c] = true;
        }
    }
    const int wanted = pick_move(look);
    if (look.chosen >= 0 && look.chosen != wanted && m_directions < 8){
        return towards(look.chosen, wanted);
    }
    const bool on_it = look.chosen == wanted;
    if (on_it && look.pp == 0 && !m_useless[(size_t)wanted]){
        //  Used up: another one. Without any left this comes here once for
        //  each, and then takes it anyway.
        m_useless[(size_t)wanted] = true;
        m_directions = 0;
        return {OrrePress::NOTHING, 0};
    }
    m_directions = 0;
    m_picked = true;
    m_presses = 0;
    m_given[{name, look.chosen >= 0 ? look.chosen : wanted}] = now;
    return {OrrePress::A, 600};
}

OrreStep OrreRound::choose_pokemon(){
    //  The two that fight are at the left, the others at the right. One that
    //  cannot fight any more is not taken: then the next one down.
    if (m_sent && !m_second){
        //  It was taken, and the other one needs one too: the mark is at the
        //  left again. (Once in a turn, for a "no" that is not known here.)
        m_second = true;
        m_choices = 0;
    }
    m_sent = false;
    if (!m_moved){
        m_moved = true;
        return {m_choices % 6 == 0 ? OrrePress::RIGHT : OrrePress::DOWN, 350};
    }
    m_moved = false;
    if (++m_choices > 24){
        m_state = State::STUCK;
        m_problem = "None of the POKEMON could be sent out.";
        return {};
    }
    return {OrrePress::A, 700};
}

OrreStep OrreRound::nothing(WallClock now){
    if (now - m_last_text_at < QUIET_LIMIT){
        return {};
    }
    m_last_text_at = now;
    m_quiet_presses++;
    return {m_quiet_presses % 3 == 0 ? OrrePress::A : OrrePress::B, 500};
}

OrreStep OrreRound::step(const OrreLook& look, WallClock now){
    const OrreScreen screen = orre_screen(look.text);
    const bool menu =
        screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES ||
        screen == OrreScreen::CHOOSE_POKEMON || screen == OrreScreen::SHIFT_MENU;

    if (m_state == State::AT_THE_DESK){
        //  Started in the middle of a battle: A would forget a move.
        const bool learning =
            screen == OrreScreen::DELETE_MOVE ||
            orre_says(look.text, "is trying to learn") || orre_says(look.text, "more than four moves");
        if (!menu && !learning){
            if (now - m_since > DESK_LIMIT){
                m_state = State::STUCK;
                m_problem = "No battle began. The player has to stand in front of the desk, with a party that may enter.";
                return {};
            }
            //  A for everything: it talks to the desk, goes on with the text,
            //  and ENTRY and YES are the first choices.
            return {orre_never_yes(look.text) ? OrrePress::B : OrrePress::A, 700};
        }
        begin_fighting(now);
    }
    if (m_state != State::FIGHTING){
        return {};
    }

    if (menu){
        m_quiet_presses = 0;
        if (now - m_last_menu_at >= SHORTEST_TURN){
            m_last_progress = now;
        }
        m_last_menu_at = now;
    }
    if (screen != OrreScreen::NOTHING){
        m_last_text_at = now;
    }
    //  A menu can be read wrong once, and B in it takes the last choice back.
    const bool look_again = screen == OrreScreen::OTHER_TEXT && m_after_menu;
    if (screen != OrreScreen::NOTHING){
        m_after_menu = menu;
    }
    if (screen != OrreScreen::MOVES && screen != OrreScreen::NOTHING && !look_again){
        m_picked = false;
        m_presses = 0;
    }
    if (now - m_last_progress > FIGHT_LIMIT){
        m_state = State::STUCK;
        m_problem = "The battle does not go on.";
        return {};
    }
    if (m_evolving && screen != OrreScreen::EVOLVING){
        //  Its text can go away before the end, and B would stop it.
        const bool busy =
            screen == OrreScreen::NOTHING ||
            (screen == OrreScreen::OTHER_TEXT && !orre_says(look.text, "evolved into"));
        if (busy && now - *m_evolving < EVOLUTION_LIMIT){
            return {OrrePress::NOTHING, 500};
        }
        m_evolving.reset();
    }
    const bool same = screen == OrreScreen::OTHER_TEXT && look.text == m_last_text;
    m_last_text = look.text;
    if (look_again){
        return {OrrePress::NOTHING, 200};
    }

    switch (screen){
    case OrreScreen::NOTHING:
        return nothing(now);
    case OrreScreen::COMMAND:
        return command(look);
    case OrreScreen::MOVES:
        return moves(look, now);
    case OrreScreen::CHOOSE_POKEMON:
        return choose_pokemon();
    case OrreScreen::SHIFT_MENU:
        m_sent = true;
        return {OrrePress::A, 800};
    case OrreScreen::DELETE_MOVE:
        //  B is NO: no move is ever forgotten. Never A, not even after DOWN: a
        //  press that got lost would make it YES.
        return {OrrePress::B, 700};
    case OrreScreen::STOP_LEARNING:
        return {OrrePress::A, 700};
    case OrreScreen::EVOLVING:
        //  B would stop it.
        if (!m_evolving){
            m_evolving = now;
        }
        return now - *m_evolving < EVOLUTION_LIMIT ? OrreStep{OrrePress::NOTHING, 1000} : OrreStep{OrrePress::A, 700};
    case OrreScreen::WON:
        m_state = State::WON;
        return {};
    case OrreScreen::LOST:
    case OrreScreen::DESK:
        //  Back at the desk without a word about winning.
        m_state = State::LOST;
        return {};
    case OrreScreen::OTHER_TEXT:
        break;
    }
    if (orre_says(look.text, "no energy") || orre_says(look.text, "already")){
        m_sent = false;
    }
    if (!same && m_waited < 3){
        //  Maybe it is still being written, and says something else when it is
        //  all there: B is wrong for "... is evolving!". (A text that is read
        //  differently every time does not hold it up for long.)
        m_waited++;
        m_same_text = 0;
        return {OrrePress::NOTHING, 200};
    }
    m_waited = 0;
    //  B goes on with a text as A does, and does nothing in the menu that can
    //  come after it. For what does not go away with it, A now and then.
    m_presses = 0;
    m_same_text = same ? m_same_text + 1 : 0;
    return {m_same_text % 6 == 5 && !orre_never_yes(look.text) ? OrrePress::A : OrrePress::B, 500};
}


//
//  One battle
//

namespace{

//  After "... defeated ...!" and the words that follow it: no text for this
//  long, and the player can walk again.
constexpr auto END_OF_BATTLE = 4s;
//  No menu and no text for this long: longer than any move. The battle is over,
//  and nobody read how it ended.
constexpr auto NO_BATTLE = 30s;

//  "KEV was defeated by HUNTER KOSS!", and not "KEV defeated BODYBUILDER KAI!": with
//  room for a letter that is read wrong those are the same.
bool was_defeated_by(const std::string& text){
    std::istringstream stream(text);
    bool defeated = false;
    for (std::string word; stream >> word;){
        const std::u32string letters = OCR::normalize_utf32(word);
        if (letters.empty()){
            continue;
        }
        if (defeated){
            //  (It is read as "bv" too. No trainer has a name like that.)
            return letters.size() == 2 && word.front() >= 'a' && word.front() <= 'z';
        }
        if (letters.size() > 8 && letters.ends_with(U"defeatedby")){
            return true;
        }
        defeated = letters.size() <= 9 && orre_says(word, "defeated");
    }
    return false;
}

}   //  namespace

OrreBattle::OrreBattle(std::vector<DqWords> favourites, WallClock now)
    : m_round(std::move(favourites), now)
    , m_last_text_at(now)
{
    m_round.begin_fighting(now);
}

OrreStep OrreBattle::step(const OrreLook& look, WallClock now){
    if (m_state != State::FIGHTING){
        return {};
    }
    const OrreScreen screen = orre_screen(look.text);
    if (screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES){
        //  It goes on: the words were about something else.
        m_ended = false;
    }
    //  (After the battle there is scenery again.)
    if (screen == OrreScreen::NOTHING || (m_ended && screen == OrreScreen::OTHER_TEXT && orre_is_short(look.text))){
        const WallClock::duration limit =
            m_evolving ? WallClock::duration(EVOLUTION_LIMIT) + 5s :
            m_ended ? WallClock::duration(END_OF_BATTLE) :
            WallClock::duration(NO_BATTLE);
        if (now - m_last_text_at >= limit){
            m_state = m_said;
            return {};
        }
        if (m_ended && !m_evolving){
            return {OrrePress::NOTHING, 400};
        }
    }else{
        m_last_text_at = now;
        m_evolving = screen == OrreScreen::EVOLVING;
        //  (That is always after a battle.)
        m_ended |= m_evolving;
    }

    if (!m_ended && screen == OrreScreen::OTHER_TEXT){
        //  First how it is lost: "... was defeated by ..." has both.
        if (was_defeated_by(look.text)){
            m_ended = true;
            m_said = State::LOST;
        }
        for (const char* words : {
            "no more usable", "no usable", "out of usable", "blacked out", "whited out",
            "You lost", "lost the battle", "lost to",
        }){
            if (orre_says(look.text, words)){
                m_ended = true;
                m_said = State::LOST;
            }
        }
        if (!m_ended && orre_says(look.text, "defeated")){
            m_ended = true;
            m_said = State::WON;
        }
    }

    if (screen == OrreScreen::WON || screen == OrreScreen::LOST || screen == OrreScreen::DESK){
        //  Words of the desk of a colosseum, said by somebody else.
        return {OrrePress::B, 500};
    }
    const OrreStep ret = m_round.step(look, now);
    if (m_round.state() == OrreRound::State::STUCK){
        m_state = State::STUCK;
    }
    return ret;
}

void OrreBattle::finish(State otherwise){
    if (m_state == State::FIGHTING){
        m_state = m_said == State::OVER ? otherwise : m_said;
    }
}

int read_orre_level(const std::string& text, std::string& name){
    //  "Lv." is read as "Ly", "1v" and so on.
    static const std::regex GREW("([A-Za-z][^\\n]*?)\\s+grew\\s+to[^0-9]{0,12}([0-9]{1,3})(?![0-9])");
    std::smatch match;
    if (!std::regex_search(text, match, GREW)){
        return 0;
    }
    const int level = std::stoi(match[2].str());
    if (level < 2 || level > 100){
        return 0;
    }
    name = match[1].str();
    return level;
}



//
//  Tests
//

namespace{

std::string name_of(OrreScreen screen){
    static const char* const NAMES[] = {
        "NOTHING", "OTHER_TEXT", "COMMAND", "MOVES", "CHOOSE_POKEMON", "SHIFT_MENU", "DELETE_MOVE",
        "STOP_LEARNING", "EVOLVING", "DESK", "WON", "LOST",
    };
    return NAMES[(size_t)screen];
}

class Test_PokemonOrre_Texts : public UnitTest{
public:
    Test_PokemonOrre_Texts()
        : UnitTest("AIPlaysAll::PokemonOrre - what the texts of Colosseum and XD mean")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  As the program read them from videos of the games, mistakes and all.
        for (const auto& [text, screen] : {
            std::pair<const char*, OrreScreen>
            {"", OrreScreen::NOTHING},
            {"v", OrreScreen::NOTHING},
            {"WALREIN\nFIGHT ITEM\nPOK\xC3\xA9MON CALL", OrreScreen::COMMAND},
            {"SLUGMA\nFIGHT ITEMS\nPKMN CALL", OrreScreen::COMMAND},
            {"SALAMENCE\nFIGHT ITEM\nPOK\xC3\xA9MON GIVE IN", OrreScreen::COMMAND},
            {"ESPEON\nPSYCHIC BITE PP 10/ 10\nSWIFT SHADOW BALL Move Type PSYCHC", OrreScreen::MOVES},
            {"SLUGMA\nSUNNY DAY JAWN PP \xC2\xA3" "15/15\nROOK THROW FIAMEHROWER MOVE TFE FIRE", OrreScreen::MOVES},
            {":Hello!\nThis is the PYRITE COLOSSEUM.\nWould you like to enter a knockout battle\nchallenge?", OrreScreen::DESK},
            {"Hello!\nWelcome to PHENAC STADIUM!\nWould you like to enter the knockout\nchallenge?", OrreScreen::DESK},
            {"You will enter?\nExcellent!\nWill you be entering with the POK\xC3\xA9MON in\nyour party?", OrreScreen::DESK},
            {"Okay, so you will participate with\nthe POK\xC3\xA9MON that you have in\nyour party now?", OrreScreen::DESK},
            {"Okay. please enter the STADIUM\nthrough the doors to the right or\nleft side.", OrreScreen::OTHER_TEXT},
            {"Congratulations for winning your\nchallenge!\nWhat a marvelous run of battles!v", OrreScreen::WON},
            {"Congratulations! You're the champion!\nYour battles were fantastic!", OrreScreen::WON},
            {"Thank you for making a challenge.\nIt's too bad the results weren't the best, but do\ncome back to train again.", OrreScreen::LOST},
            {"AMPHAROS gained\n243 EXP. Points!", OrreScreen::OTHER_TEXT},
            {"HP 110 SP. ATK 90\nATTACK 63 SP. DEF 60\nDEFENSE 59 SPEED 49", OrreScreen::OTHER_TEXT},
            {"NUZLEAF is trying to\nlearn FAKE OUT.", OrreScreen::OTHER_TEXT},
            {"But NUZLEAF can't learn\nmore than four moves.", OrreScreen::OTHER_TEXT},
            {"Delete a move to make\nroom for FAKE OUT?\nYES\nNO", OrreScreen::DELETE_MOVE},
            {"Stop learning FAKE OUT?\nYES\nNO", OrreScreen::STOP_LEARNING},
            {"What?\nNUZLEAF is evolving!", OrreScreen::EVOLVING},
            {"Congratulations! Your NUZLEAF\nevolved into SHIFTRY!", OrreScreen::OTHER_TEXT},
            {"Choose a POK\xC3\xA9MON.", OrreScreen::CHOOSE_POKEMON},
            {"Do what with\nHOUNDOOM?\nSHIFT\nSUMMARY\nCANCEL", OrreScreen::SHIFT_MENU},
            {"HOUNDOOM has no energy\nleft to battle!", OrreScreen::OTHER_TEXT},
        }){
            const OrreScreen found = orre_screen(text);
            check(found == screen, "\"" + std::string(text) + "\" is " + name_of(found));
        }

        check(read_orre_pp("PP 10/ 15") == 10 && read_orre_pp("P P : 5/ 5") == 5, "the PP");
        check(read_orre_pp("PP 0/ 5") == 0, "none left");
        check(read_orre_pp("107/ 107") == -1, "HP are not PP");

        //  The summary of XD.
        XdEeveeSeen seen;
        read_xd_summary("NAME EEVEE 8\nTYPE NORMAL\nOT KEV\nID No. 14500\nITEM None\nQUIET nature.\nObtained from KEV's dad.", seen);
        check(seen.trainer_id == 14500 && seen.nature == 17, "page 1: " + seen.to_str());
        read_xd_summary("BCANCEL\n33/ 33\nHP\nATTACK 17\nDEFENSE 17\nSP. ATK 15\nSP. DEF 19\nSPEED 16\nEXP.POINTS 1250", seen);
        check(seen.stats == XdStats{{33, 17, 17, 15, 19, 16}}, "page 2: " + seen.to_str());
        XdEeveeSeen none;
        read_xd_summary("POK\xC3\xA9MON\nITEMS\nSAVE\nEXIT", none);
        check(none.trainer_id == -1 && none.nature == -1 && none.stats[0] == -1, "another screen has none of it");

        //  How a battle ended.
        for (const auto& [text, state] : std::initializer_list<std::pair<const char*, OrreBattle::State>>{
            {"KEV defeated\nHUNTER KOSS!", OrreBattle::State::WON},
            {"KEV defeated\nBODYBUILDER KAI!", OrreBattle::State::WON},
            {"KEV defeated BANDANA GUY\nBOB!", OrreBattle::State::WON},
            {"HUNTER KOSS was\ndefeated!", OrreBattle::State::WON},
            {"KEV was defeated by\nHUNTER KOSS!", OrreBattle::State::LOST},
            {"KEV was defeated\nbv BODYBUILDER KAI!", OrreBattle::State::LOST},
            {"KEV was defeatedby\nBOB!", OrreBattle::State::LOST},
            {"KEV has no more\nusable POK\xC3\xA9MON!", OrreBattle::State::LOST},
        }){
            WallClock now = WallClock(1000s);
            OrreBattle battle({}, now);
            OrreLook look;
            look.text = text;
            battle.step(look, now);
            look.text.clear();
            for (int c = 0; c < 20; c++){
                now += 500ms;
                battle.step(look, now);
            }
            check(battle.state() == state, std::string("a battle that ends with ") + text);
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


void fill(ImageRGB32& image, const ImageFloatBox& box, uint32_t color){
    const size_t end_x = (size_t)((box.x + box.width) * (double)image.width());
    const size_t end_y = (size_t)((box.y + box.height) * (double)image.height());
    for (size_t y = (size_t)(box.y * (double)image.height()); y < std::min(end_y, image.height()); y++){
        for (size_t x = (size_t)(box.x * (double)image.width()); x < std::min(end_x, image.width()); x++){
            image.pixel(x, y) = color;
        }
    }
}

class Test_PokemonOrre_Pictures : public UnitTest{
public:
    Test_PokemonOrre_Pictures()
        : UnitTest("AIPlaysAll::PokemonOrre - the red mark, the borders and the Suspend Menu")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  A GameCube with black borders: 4:3 in the middle, and more black at
        //  the sides, as a capture card shows it.
        for (OrreGame game : {OrreGame::XD, OrreGame::COLOSSEUM}){
            const std::string name = game == OrreGame::XD ? "XD: " : "Colosseum: ";
            ImageRGB32 screen(1280, 720);
            screen.fill(0xff000000);
            const ImageFloatBox picture(0.150, 0.0, 0.700, 0.980);
            OrreView view(game, OrreConsole::GAMECUBE);
            view.look_for_borders(screen);
            check(view.game().width == 1, name + "a black screen says nothing about the borders");
            fill(screen, picture, 0xff808c78);
            view.look_for_borders(screen);
            const ImageFloatBox found = view.game();
            check(
                std::abs(found.x - picture.x) < 0.003 && std::abs(found.width - picture.width) < 0.005 &&
                std::abs(found.height - picture.height) < 0.005,
                name + "the picture without its borders"
            );
            //  A dark side of the arena does not make it smaller.
            ImageRGB32 dark = screen.copy();
            fill(dark, view.box(0, 0, 0.05, 1), 0xff000000);
            view.look_for_borders(dark);
            check(std::abs(view.game().x - picture.x) < 0.003, name + "the borders stay");

            check(view.chosen(screen) == -1, name + "no mark");
            for (int index = 0; index < 4; index++){
                ImageRGB32 menu = screen.copy();
                fill(menu, view.box(0.05, 0.75, 0.9, 0.17), 0xff303432);
                const ImageFloatBox text = view.move((size_t)index);
                //  The mark is left of its text.
                fill(menu, ImageFloatBox(text.x - 0.018, text.y + 0.012, 0.012, text.height - 0.024), 0xff8f6f6a);
                check(view.chosen(menu) == index, name + "the mark of " + std::to_string(index) + " is at " + std::to_string(view.chosen(menu)));
            }
        }
        check(OrreView(OrreGame::XD, OrreConsole::GAMECUBE_APP).game().x == 0.125, "the app shows 4:3 in the middle");

        //  The Suspend Menu.
        ImageRGB32 menu(1280, 720);
        menu.fill(0xff3c2a28);
        check(suspend_menu_row(menu) == -1, "it is not there");
        for (int row = 0; row < 6; row++){
            ImageRGB32 open = menu.copy();
            fill(open, ImageFloatBox(0.124, SUSPEND_ROWS[row] - 0.033, 0.385, 0.066), 0xffdae4e0);
            check(suspend_menu_row(open) == row, "row " + std::to_string(row) + " is chosen");
            check(!suspend_menu_first_slot(open), "the list next to it is not open");
        }
        ImageRGB32 slots = menu.copy();
        fill(slots, ImageFloatBox(0.672, 0.130, 0.30, 0.157), 0xffdae4e0);
        check(suspend_menu_first_slot(slots), "the first suspend point is chosen");
        ImageRGB32 second = menu.copy();
        fill(second, ImageFloatBox(0.672, 0.325, 0.30, 0.157), 0xffdae4e0);
        check(!suspend_menu_first_slot(second), "the second one is not the first one");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  A colosseum that only knows its texts: it shows one, and goes on when the
//  right button is pressed or when its time is over.
struct MadeUpColosseum{
    enum class Place{
        ROOM, HELLO, ENTER, PARTY, FILM, INTRO, COMMAND, MOVES, TARGET, TURN, LEARNING, DELETE, STOP, FAINTED, PARTY_SCREEN,
        SHIFT, REFUSED, EVOLVING, EVOLVED, CONGRATULATIONS, PRIZE, TOO_BAD,
    };
    WallClock now = WallClock() + std::chrono::hours(1000);
    WallClock since = now;
    Place place = Place::ROOM;
    int battle = 0;
    int turn = 0;
    int pokemon = 0;            //  Of the two that fight: whose turn it is to choose.
    int cursor = 0;
    int party_cursor = 0;
    bool loses = false;
    int disabled = -1;          //  The game does not take this move, and does not show it.
    std::array<bool, 6> fainted{};
    bool both_faint = false;
    int to_send = 0;
    int refused = 0;
    //  The first Pokemon has only three moves, and the mark does not go to the
    //  empty place.
    bool three_moves = false;
    //  Letters of a text a second. 0: all at once.
    int letters = 0;
    //  Pictures that are read wrong: the first look at a menu, all of an
    //  evolution after its first words, and the name of the Pokemon.
    bool missed_looks = false;
    bool wrong_names = false;
    int looks = 0;              //  At this place.
    int all_looks = 0;
    std::array<std::array<int, 4>, 2> move_pp{{{{2, 9, 9, 9}}, {{9, 9, 9, 9}}}};

    int forgotten = 0;
    int stopped_evolutions = 0;
    int evolutions = 0;
    int learned_nothing = 0;
    int moved_target = 0;
    std::map<std::string, int> used;

    static const std::array<std::array<std::string, 4>, 2>& move_names(){
        static const std::array<std::array<std::string, 4>, 2> NAMES{{
            {{"HYDRO PUMP", "BITE", "SURF", "ICE BEAM"}}, {{"TACKLE", "GROWL", "", ""}},
        }};
        return NAMES;
    }
    std::string move_name(int index) const{
        return three_moves && index == 3 ? "" : move_names()[(size_t)pokemon][(size_t)index];
    }
    static constexpr const char* EVOLVING_TEXT = "What?\nNUZLEAF is evolving!";

    void go(Place next){
        place = next;
        since = now;
        looks = 0;
    }
    void after_turn(){
        turn++;
        pokemon = 0;
        cursor = 0;
        if (loses && battle == 1 && turn == 2){
            go(Place::TOO_BAD);
        }else if (battle == 0 && turn == 1){
            go(Place::LEARNING);
        }else if (battle == 1 && turn == 1){
            fainted[1] = true;
            fainted[2] = true;
            to_send = both_faint ? 2 : 1;
            go(Place::FAINTED);
        }else if (turn >= 4){
            turn = 0;
            battle++;
            //  Between the battles the desk heals the party.
            move_pp = {{{{2, 9, 9, 9}}, {{9, 9, 9, 9}}}};
            go(battle == 2 ? Place::EVOLVING : battle == 4 ? Place::CONGRATULATIONS : Place::INTRO);
        }else{
            go(Place::COMMAND);
        }
    }
    void pass(uint32_t ms){
        now += std::chrono::milliseconds(ms);
        const auto time = now - since;
        if (place == Place::FILM && time > 25s) go(Place::INTRO);
        if (place == Place::INTRO && time > 9s) go(Place::COMMAND);
        if (place == Place::TURN && time > 14s){
            //  (Not only at the moment of a look.)
            after_turn();
            since -= time - 14s;
            if (place == Place::EVOLVING || place == Place::CONGRATULATIONS || place == Place::TOO_BAD){
                //  The picture is dark first.
                since += 1500ms;
            }
        }
        if (place == Place::EVOLVING && time > 15s){
            evolutions++;
            go(Place::EVOLVED);
        }
    }
    //  The letters of the text that are there now.
    std::string written(const std::string& text) const{
        return letters == 0 ? text : text.substr(0, (size_t)std::max<int64_t>(0, (now - since) / 1ms * letters / 1000));
    }
    void press(OrrePress button){
        const bool a = button == OrrePress::A;
        const bool b = button == OrrePress::B;
        if (button == OrrePress::NOTHING || now < since){
            return;
        }
        auto grid = [&]{
            const int before = cursor;
            if (button == OrrePress::RIGHT && cursor % 2 == 0) cursor++;
            if (button == OrrePress::LEFT && cursor % 2 == 1) cursor--;
            if (button == OrrePress::DOWN && cursor < 2) cursor += 2;
            if (button == OrrePress::UP && cursor >= 2) cursor -= 2;
            if (place == Place::MOVES && move_name(cursor).empty()) cursor = before;
        };
        switch (place){
        case Place::ROOM:       if (a) go(Place::HELLO); break;
        case Place::HELLO:      if (a || b) go(Place::ENTER); break;
        case Place::ENTER:      if (a) go(Place::PARTY); if (b) go(Place::ROOM); break;
        case Place::PARTY:      if (a) go(Place::FILM); break;
        case Place::COMMAND:
            grid();
            if (a && cursor == 0) go(Place::MOVES);
            if (b && pokemon == 1){ pokemon = 0; cursor = 0; }
            break;
        case Place::MOVES:
            grid();
            if (a && move_pp[(size_t)pokemon][(size_t)cursor] > 0 && cursor != disabled) go(Place::TARGET);
            if (b) go(Place::COMMAND);
            break;
        case Place::TARGET:
            moved_target += !a && !b;
            if (b) go(Place::MOVES);
            if (a){
                used[move_name(cursor)]++;
                move_pp[(size_t)pokemon][(size_t)cursor]--;
                cursor = 0;
                if (pokemon == 0){ pokemon = 1; go(Place::COMMAND); }else{ go(Place::TURN); }
            }
            break;
        case Place::LEARNING:   if (a || b) go(Place::DELETE); break;
        case Place::DELETE:     if (a){ forgotten++; go(Place::COMMAND); } if (b) go(Place::STOP); break;
        case Place::STOP:       if (a){ learned_nothing++; go(Place::COMMAND); } if (b) go(Place::DELETE); break;
        case Place::FAINTED:    if (a || b){ party_cursor = 0; go(Place::PARTY_SCREEN); } break;
        case Place::PARTY_SCREEN:
            if (button == OrrePress::RIGHT && party_cursor < 2) party_cursor = 2;
            if (button == OrrePress::LEFT && party_cursor >= 2) party_cursor = 0;
            if (button == OrrePress::DOWN) party_cursor = party_cursor < 2 ? 1 : std::min(party_cursor + 1, 5);
            if (button == OrrePress::UP) party_cursor = party_cursor < 2 ? 0 : std::max(party_cursor - 1, 2);
            if (a) go(Place::SHIFT);
            break;
        case Place::SHIFT:
            if (a && (party_cursor < 2 || fainted[(size_t)party_cursor])){
                refused++;
                go(Place::REFUSED);
            }else if (a){
                //  It fights now.
                fainted[(size_t)party_cursor] = true;
                party_cursor = 0;
                go(--to_send > 0 ? Place::PARTY_SCREEN : Place::COMMAND);
            }
            if (b) go(Place::PARTY_SCREEN);
            break;
        case Place::REFUSED:    if (a || b) go(Place::PARTY_SCREEN); break;
        case Place::EVOLVING:
            //  From the moment that its text is there.
            if (b && written(EVOLVING_TEXT) == EVOLVING_TEXT){ stopped_evolutions++; go(Place::INTRO); }
            break;
        case Place::EVOLVED:    if (a || b) go(Place::INTRO); break;
        case Place::CONGRATULATIONS: if (a || b) go(Place::PRIZE); break;
        case Place::PRIZE:
        case Place::TOO_BAD:
            if (a || b){ battle = 0; turn = 0; go(Place::ROOM); }
            break;
        case Place::FILM: case Place::INTRO: case Place::TURN: break;
        }
    }
    OrreLook look(){
        OrreLook ret;
        looks++;
        all_looks++;
        if (now < since){
            return ret;
        }
        if (missed_looks){
            if (looks == 1 && place == Place::TARGET){
                return ret;
            }
            if ((looks == 1 && place == Place::COMMAND) || (place == Place::EVOLVING && now - since > 3s)){
                ret.text = "aaneppsisiiiiataine";
                return ret;
            }
        }
        const std::string name = (pokemon == 0 ? "WALREIN" : "SLUGMA") + (wrong_names ? std::to_string(all_looks) : "");
        switch (place){
        case Place::ROOM: case Place::FILM: break;
        case Place::HELLO:      ret.text = "Hello!\nThis is the PYRITE COLOSSEUM."; break;
        case Place::ENTER:      ret.text = "Would you like to enter a knockout battle\nchallenge?"; break;
        case Place::PARTY:      ret.text = "Will you be entering with the POKEMON in\nyour party?"; break;
        case Place::INTRO:      if (now - since < 3s) ret.text = "ROLLER BOY LON would like\nto battle!"; break;
        case Place::COMMAND:
            ret.text = name + "\nFIGHT ITEM\nPOKEMON CALL";
            ret.chosen = cursor;
            break;
        case Place::MOVES: case Place::TARGET:{
            for (int c = 0; c < 4; c++){
                ret.moves[(size_t)c] = move_name(c);
            }
            ret.chosen = cursor;
            ret.pp = move_pp[(size_t)pokemon][(size_t)cursor];
            ret.text = name + "\n" + ret.moves[0] + " " + ret.moves[1] + " PP " + std::to_string(ret.pp) + "/ 9\n"
                + ret.moves[2] + " " + ret.moves[3] + " Move Type WATER";
            break;
        }
        case Place::TURN:       if ((now - since) / 1s % 4 < 2) ret.text = name + " used\nSURF!"; break;
        case Place::LEARNING:   ret.text = "But NUZLEAF can't learn\nmore than four moves."; break;
        case Place::DELETE:     ret.text = "Delete a move to make\nroom for FAKE OUT?"; break;
        case Place::STOP:       ret.text = "Stop learning FAKE OUT?"; break;
        case Place::FAINTED:    ret.text = "SLUGMA fainted!"; break;
        case Place::PARTY_SCREEN: ret.text = "Choose a POKEMON.\nCANCEL"; break;
        case Place::SHIFT:      ret.text = "Do what with\nHOUNDOOM?\nSHIFT\nSUMMARY\nCANCEL"; break;
        case Place::REFUSED:    ret.text = "HOUNDOOM has no energy\nleft to battle!"; break;
        case Place::EVOLVING:   ret.text = EVOLVING_TEXT; break;
        case Place::EVOLVED:    ret.text = "Congratulations! Your NUZLEAF\nevolved into SHIFTRY!"; break;
        case Place::CONGRATULATIONS: ret.text = "Congratulations for winning your\nchallenge!"; break;
        case Place::PRIZE:      ret.text = "You have also won a TM18!"; break;
        case Place::TOO_BAD:    ret.text = "It's too bad the results weren't the best."; break;
        }
        if (place != Place::TURN){
            ret.text = written(ret.text);
        }
        return ret;
    }
};

class Test_PokemonOrre_Round : public UnitTest{
public:
    Test_PokemonOrre_Round()
        : UnitTest("AIPlaysAll::PokemonOrre - a round of a colosseum")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        using State = OrreRound::State;

        auto play = [&](MadeUpColosseum& game, const std::string& favourites, uint32_t late = 150){
            OrreRound round(split_words(favourites), game.now);
            const WallClock start = game.now;
            while (
                (round.state() == State::AT_THE_DESK || round.state() == State::FIGHTING) &&
                game.now - start < std::chrono::hours(1)
            ){
                //  A press takes effect a moment after the look.
                const OrreStep step = round.step(game.look(), game.now);
                game.pass(late);
                game.press(step.press);
                game.pass(step.wait_ms + 50);
            }
            logger.log(
                favourites + ": " + std::to_string((game.now - start) / 1s) + " seconds, "
                + std::to_string(round.commands()) + " commands. " + round.problem()
            );
            return round.state();
        };

        MadeUpColosseum game;
        check(play(game, "Hydro Pump, Surf") == State::WON, "the round is won");
        check(game.used["HYDRO PUMP"] == 8, "Hydro Pump until its PP are gone: " + std::to_string(game.used["HYDRO PUMP"]));
        check(game.used["SURF"] == 8, "then Surf: " + std::to_string(game.used["SURF"]));
        check(game.used["TACKLE"] == 16, "the other one has only its first move: " + std::to_string(game.used["TACKLE"]));
        check(game.forgotten == 0 && game.learned_nothing == 1, "no move is forgotten for a new one");
        check(game.evolutions == 1 && game.stopped_evolutions == 0, "an evolution is not stopped");

        //  The next round, from the last words of the desk.
        check(play(game, "") == State::WON, "the second round is won");
        check(
            game.used["HYDRO PUMP"] == 16 && game.used["BITE"] == 8 && game.used["SURF"] == 8,
            "without a favourite move: the one that is chosen, and the next one when that is used up"
        );

        //  A game that takes no move at all.
        MadeUpColosseum broken;
        broken.move_pp = {};
        check(play(broken, "") == State::STUCK, "it does not try forever");
        //  Or not the favourite one, with a name that is read in another way
        //  every time.
        MadeUpColosseum refuses;
        refuses.disabled = 2;
        check(play(refuses, "Surf") == State::WON && refuses.used["SURF"] == 0, "a move that is refused is not tried again");
        MadeUpColosseum names;
        names.disabled = 2;
        names.wrong_names = true;
        check(play(names, "Surf") == State::STUCK, "and it does not try forever without the name");

        //  Pictures that say nothing or something else.
        MadeUpColosseum missed;
        missed.missed_looks = true;
        check(play(missed, "Hydro Pump, Surf") == State::WON, "a menu that is not read at first");
        check(missed.moved_target == 0, "the target stays the first opponent: " + std::to_string(missed.moved_target));
        check(
            missed.used["HYDRO PUMP"] == 8 && missed.used["SURF"] == 8,
            "the same moves as without it: " + std::to_string(missed.used["HYDRO PUMP"]) + ", " + std::to_string(missed.used["SURF"])
        );
        check(missed.evolutions == 1 && missed.stopped_evolutions == 0, "an evolution goes on without its text");

        //  Three moves: from the third one to the second one.
        MadeUpColosseum three;
        three.three_moves = true;
        check(play(three, "Surf, Bite") == State::WON, "with three moves");
        three = MadeUpColosseum();
        three.three_moves = true;
        three.move_pp[0][2] = 1;
        three.disabled = 0;
        play(three, "Surf, Bite");
        check(three.used["BITE"] > 0, "the second one, after the third one is used up: " + std::to_string(three.used["BITE"]));

        //  Both of the two faint in one turn.
        MadeUpColosseum both;
        both.both_faint = true;
        check(play(both, "Surf") == State::WON, "two that faint");
        check(both.refused <= 3, "no more tries than needed: " + std::to_string(both.refused));

        //  Texts that are written letter by letter, and presses that come
        //  sooner or later after the look.
        for (uint32_t late = 150; late <= 600; late += 25){
            MadeUpColosseum slow;
            slow.letters = 40;
            const State state = play(slow, "Surf", late);
            check(
                state == State::WON && slow.evolutions == 1 && slow.stopped_evolutions == 0 && slow.forgotten == 0,
                "texts that are written slowly, and " + std::to_string(late) + " ms: " + std::to_string((int)state) + ", "
                + std::to_string(slow.stopped_evolutions) + " evolutions stopped, " + std::to_string(slow.forgotten) + " forgotten"
            );
        }

        //  Started when a Pokemon wants to learn a move.
        MadeUpColosseum middle;
        middle.turn = 1;
        middle.place = MadeUpColosseum::Place::LEARNING;
        check(play(middle, "") == State::WON && middle.forgotten == 0, "nothing is forgotten when it starts in a battle");
        MadeUpColosseum question;
        question.turn = 1;
        question.place = MadeUpColosseum::Place::DELETE;
        check(play(question, "") == State::WON && question.forgotten == 0, "or on the question itself");

        MadeUpColosseum lost;
        lost.loses = true;
        check(play(lost, "Surf") == State::LOST, "a lost round is noticed");

        //  Nobody at the desk.
        OrreRound alone({}, lost.now);
        for (int c = 0; c < 400 && alone.state() == State::AT_THE_DESK; c++){
            lost.now += 1s;
            alone.step({}, lost.now);
        }
        check(alone.state() == State::STUCK && !alone.problem().empty(), "it does not press A forever");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace

void add_tests_PokemonOrreScreen(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_Texts>();
    database.add<Test_PokemonOrre_Pictures>();
    database.add<Test_PokemonOrre_Round>();
}



}
}
