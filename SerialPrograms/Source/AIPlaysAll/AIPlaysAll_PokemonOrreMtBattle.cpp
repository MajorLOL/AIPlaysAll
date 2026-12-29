/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: Mt. Battle
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <regex>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonOrreMtBattle.h"
#include "AIPlaysAll_PokemonOrrePlayer.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


//
//  The way to the next trainer
//

namespace{

//  Straight on and to the sides first, back only when that is not it. The
//  lengths and the order were compared in a simulation of platforms with a
//  bridge somewhere: nobody knows the real ones.
constexpr uint32_t LEG_MS[] = {1200, 600, 900};
constexpr int MOST_LEGS_IN_A_ROW = 4;
//  Of a way that is longer than this only the last two directions are remembered.
constexpr size_t SHORT_WAY = 12;

}   //  namespace

double OrreWalk::Leg::x() const{
    static constexpr double X[] = {0, 0.7071, 1, 0.7071, 0, -0.7071, -1, -0.7071};
    return X[(size_t)direction];
}
double OrreWalk::Leg::y() const{
    static constexpr double Y[] = {1, 0.7071, 0, -0.7071, -1, -0.7071, 0, 0.7071};
    return Y[(size_t)direction];
}

void OrreWalk::begin(int place){
    m_place = place;
    m_round = 0;
    m_legs.clear();
    m_planned.clear();
    const auto known = m_known.find(place);
    if (known != m_known.end()){
        m_planned.assign(known->second.begin(), known->second.end());
    }
}

void OrreWalk::plan_round(){
    static const std::vector<int> ORDERS[] = {
        {0, 1, 7, 2, 6},
        {0, 7, 1, 6, 2, 5, 3, 4},
        //  All around, along the walls: that also finds a PC.
        {0, 7, 6, 5, 4, 3, 2, 1},
        {0, 1, 2, 3, 4, 5, 6, 7},
    };
    const std::vector<int>& order = ORDERS[(size_t)m_round % std::size(ORDERS)];
    const uint32_t ms = LEG_MS[(size_t)m_round % std::size(LEG_MS)];
    m_round++;

    auto add = [&](int direction, int legs){
        m_planned.insert(m_planned.end(), (size_t)legs, Leg{direction, ms});
    };
    //  The way that was right last time gets the longest try at once.
    add(m_forward, MOST_LEGS_IN_A_ROW);
    for (int direction : order){
        if (direction != m_forward){
            add(direction, std::min(m_round, MOST_LEGS_IN_A_ROW));
        }
    }
}

OrreWalk::Leg OrreWalk::next(){
    if (m_planned.empty()){
        plan_round();
    }
    const Leg ret = m_planned.front();
    m_planned.pop_front();
    m_legs.emplace_back(ret);
    return ret;
}

void OrreWalk::arrived(){
    if (m_legs.empty()){
        return;
    }
    m_forward = m_legs.back().direction;
    if (m_legs.size() > SHORT_WAY){
        //  The others led nowhere. The last leg can be only a step to the side, so
        //  the direction before it comes as well.
        const Leg last = m_legs.back();
        const auto other = std::find_if(m_legs.rbegin(), m_legs.rend(), [&](const Leg& leg){
            return leg.direction != last.direction;
        });
        const Leg before = other == m_legs.rend() ? last : *other;
        m_legs.assign(MOST_LEGS_IN_A_ROW, last);
        m_legs.insert(m_legs.end(), MOST_LEGS_IN_A_ROW, before);
        m_legs.insert(m_legs.end(), MOST_LEGS_IN_A_ROW, last);
    }
    m_known[m_place] = std::move(m_legs);
    m_legs.clear();
    m_planned.clear();
}



//
//  What the texts are about
//

namespace{

bool says_one_of(const std::string& text, std::initializer_list<const char*> phrases){
    return std::any_of(phrases.begin(), phrases.end(), [&](const char* phrase){
        return orre_says(text, phrase);
    });
}

}   //  namespace

MtBattleWords mt_battle_words(const std::string& text, int& area){
    static const std::regex NUMBER("(?:AREA|ZONE|Area|Zone)\\s*([0-9]{1,2})(?![0-9])");
    area = 0;
    if (OCR::normalize_utf32(text).size() < 3){
        return MtBattleWords::NOTHING;
    }
    std::smatch match;
    if (std::regex_search(text, match, NUMBER)){
        area = std::stoi(match[1].str());
    }

    if (orre_says(text, "NEW GAME") && says_one_of(text, {"CONTINUE", "OPTIONS"})){
        return MtBattleWords::TITLE;
    }
    const bool question = orre_is_question(text);
    if (orre_says(text, "TELEPORT")){
        return MtBattleWords::TELEPORT;
    }
    if (question && says_one_of(text, {
        "give up", "quit", "forfeit", "leave", "registration counter", "go back", "go down",
    })){
        return MtBattleWords::QUIT;
    }
    if ((question && says_one_of(text, {"next AREA", "next ZONE"})) ||
        (orre_says(text, "ADVANCE") && orre_says(text, "STOP"))
    ){
        return MtBattleWords::NEXT_AREA;
    }
    if (says_one_of(text, {"cleared AREA", "cleared ZONE", "you have cleared", "you've cleared", "conquered"})){
        return MtBattleWords::CLEARED;
    }
    if (question && says_one_of(text, {"continue", "try again", "challenge again", "start over"})){
        return MtBattleWords::GO_ON;
    }
    //  (After "continue your challenge?", which nearly has the same letters.)
    if (question && says_one_of(text, {"end your challenge", "stop your challenge", "end the challenge"})){
        return MtBattleWords::QUIT;
    }
    if (says_one_of(text, {"would like to battle", "wants to battle", "wants to fight", "sent out", "challenged by"})){
        return MtBattleWords::BATTLE;
    }
    if (question && says_one_of(text, {
        "ready", "like to battle", "want to battle", "care to battle", "accept my challenge", "begin the battle",
    })){
        return MtBattleWords::READY;
    }
    return MtBattleWords::OTHER;
}

OrreSaving orre_saving(const std::string& text){
    using Is = OrreSaving::Is;
    if (orre_has_word(text, {
        "different", "another", "other", "lost", "erase", "erased", "delete", "deleted", "format", "formatted",
        "corrupted", "damaged", "inserted", "cannot", "cant", "unable", "failed", "insufficient", "enough",
    }) || says_one_of(text, {"could not be saved", "no memory card"})){
        return {Is::REFUSED, {OrrePress::B, 800}};
    }
    if (orre_is_question(text)){
        if (says_one_of(text, {"save", "overwrite", "write over", "replace"})){
            //  YES is the first one.
            return {Is::BUSY, {OrrePress::A, 1000}};
        }
        return {};
    }
    if (says_one_of(text, {"saving", "turn off", "turn the power", "do not touch", "don't touch", "do not remove", "don't remove"})){
        return {Is::BUSY, {OrrePress::NOTHING, 500}};
    }
    if (orre_has_word(text, {"already", "previous", "previously"}) && says_one_of(text, {"save"})){
        //  "There is already a saved file." is not that it is saved now: the
        //  question about it comes next.
        return {Is::BUSY, {OrrePress::A, 1000}};
    }
    if (says_one_of(text, {"saved", "save completed", "save complete"})){
        return {Is::DONE, {OrrePress::B, 700}};
    }
    return {};
}



//
//  What to do
//

namespace{

//  Platform 100 of an area is the room with the PC.
constexpr int BREAK_ROOM = 100;

//  After a text the picture can be dark for a while, and then a battle begins.
constexpr auto PAUSE_AFTER_TEXT = 5s;
constexpr auto PAUSE_AFTER_LEG = 300ms;
constexpr auto PAUSE_BEFORE_SAVING = 2s;
//  Without a trainer for this long: somebody else has to look.
constexpr auto SEARCH_LIMIT = 5min;
//  And without one for this long after that, or when the player walks: stop.
constexpr auto PLAYER_LIMIT = 30min;
//  Looks at one text that stays, and times that one question comes back.
constexpr int TEXT_STAYS = 60;
constexpr int QUESTION_STAYS = 8;

std::string in_one_line(std::string text){
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

}   //  namespace

OrreMtBattle::~OrreMtBattle() = default;
OrreMtBattle::OrreMtBattle(std::vector<DqWords> favourites, const Goals& goals, WallClock now)
    : m_favourites(std::move(favourites))
    , m_goals(goals)
    , m_since(now)
    , m_last_text_at(now)
{
    m_walk.begin(0);
}

OrreMtBattle::Next OrreMtBattle::press(OrrePress button, uint32_t wait_ms){
    Next ret;
    ret.step = OrreStep{button, wait_ms};
    return ret;
}
OrreMtBattle::Next OrreMtBattle::stop(std::string reason, bool failed){
    m_stopped = true;
    m_reason = std::move(reason);
    m_failed = failed;
    Next ret;
    ret.action = Action::STOP;
    return ret;
}

void OrreMtBattle::walk_from(int place, WallClock now){
    m_walk.begin(place);
    m_since = now;
    m_last_text_at = now;
    m_text_since_leg = true;
    m_last_text.clear();
    m_waited = 0;
    m_same_text = 0;
}

void OrreMtBattle::saved(const std::string& problem, WallClock now){
    m_must_save = false;
    if (!problem.empty()){
        stop(
            "The game could not be saved: " + problem + ". Save it yourself, or choose to go on without saving.",
            true
        );
        return;
    }
    m_remarks.emplace_back("The game is saved.");
    walk_from(BREAK_ROOM, now);
}


void OrreMtBattle::level_up(const std::string& text){
    std::string name;
    const int level = read_orre_level(text, name);
    if (level == 0){
        return;
    }
    const auto known = std::find_if(m_levels.begin(), m_levels.end(), [&](const auto& pokemon){
        return orre_same_words(pokemon.first, name);
    });
    if (known == m_levels.end()){
        m_levels.emplace_back(name, level);
    }else if (known->second == level){
        return;
    }else{
        known->second = level;
    }
    m_remarks.emplace_back(name + " is level " + std::to_string(level) + " now.");
}
bool OrreMtBattle::enough_levels() const{
    const auto there = std::count_if(m_levels.begin(), m_levels.end(), [&](const auto& pokemon){
        return pokemon.second >= m_goals.level;
    });
    return m_goals.level > 0 && (size_t)there >= m_goals.pokemon_at_level;
}

bool OrreMtBattle::one_lost(){
    m_lost++;
    m_lost_in_a_row++;
    //  The area begins again.
    m_trainer = 0;
    m_remarks.emplace_back("Battle " + std::to_string(m_battles) + " is lost.");
    return m_lost_in_a_row >= m_goals.losses_in_a_row;
}

void OrreMtBattle::begin_battle(WallClock now){
    if (m_must_save){
        m_must_save = false;
        m_remarks.emplace_back("The next battle began before the game was saved: it is saved after the next area.");
    }
    if (m_goals.walk == MtBattleWalk::PROGRAM && !m_asked_for_help){
        m_walk.arrived();
    }
    if (m_unknown_end){
        //  After a loss it would have asked to go on.
        m_lost_in_a_row = 0;
    }
    m_battle = std::make_unique<OrreBattle>(m_favourites, now);
    m_in_break_room = false;
    m_unknown_end = false;
    m_asked_for_help = false;
    m_first = false;
    m_questions.clear();
}

OrreMtBattle::Next OrreMtBattle::end_battle(WallClock now){
    const OrreBattle::State state = m_battle->state();
    const std::string problem = m_battle->problem();
    const bool fought = m_battle->commands() > 0;
    m_battle.reset();

    if (state == OrreBattle::State::STUCK){
        return stop(problem, true);
    }
    if (!fought && state == OrreBattle::State::OVER){
        //  It was only a text about battles.
        walk_from(m_trainer, now);
        return press(OrrePress::NOTHING, 0);
    }

    m_battles++;
    const std::string lost = "Stopped after a loss: " + std::to_string(m_lost_in_a_row + 1) + " in a row.";
    switch (state){
    case OrreBattle::State::LOST:
        if (one_lost()){
            return stop(lost, false);
        }
        break;
    case OrreBattle::State::WON:
        m_won++;
        m_lost_in_a_row = 0;
        m_trainer++;
        m_remarks.emplace_back("Battle " + std::to_string(m_battles) + " is won.");
        break;
    default:
        m_unknown_end = true;
        m_trainer++;
        m_remarks.emplace_back("Battle " + std::to_string(m_battles) + " is over. How it ended was not read.");
        break;
    }

    if (enough_levels() && !m_goals.level_after_area){
        return stop("The level is reached.", false);
    }
    if (m_goals.battles > 0 && m_battles >= m_goals.battles){
        return stop("All battles are done.", false);
    }
    walk_from(m_trainer, now);
    return press(OrrePress::NOTHING, 0);
}


OrreMtBattle::Next OrreMtBattle::next(const OrreLook& look, WallClock now){
    if (m_stopped){
        return stop(std::move(m_reason), m_failed);
    }

    if (m_battle){
        level_up(look.text);
        int area = 0;
        const MtBattleWords words = mt_battle_words(look.text, area);
        const OrreScreen screen = orre_screen(look.text);
        const bool menu =
            screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES ||
            screen == OrreScreen::DELETE_MOVE || screen == OrreScreen::STOP_LEARNING;
        //  (TELEPORT is also a move: in the list of the four, and "ABRA used
        //  TELEPORT!".)
        const bool past_it = !menu && (
            words == MtBattleWords::CLEARED || words == MtBattleWords::NEXT_AREA || words == MtBattleWords::GO_ON ||
            words == MtBattleWords::TITLE ||
            ((words == MtBattleWords::QUIT || words == MtBattleWords::TELEPORT) && m_battle->ended())
        );
        if (past_it){
            //  In a battle these texts would get a B. That is a no here.
            if (words == MtBattleWords::GO_ON){
                m_battle->finish(OrreBattle::State::LOST);
            }else if (words == MtBattleWords::CLEARED || words == MtBattleWords::NEXT_AREA){
                m_battle->finish(OrreBattle::State::WON);
            }else{
                m_battle->finish(OrreBattle::State::OVER);
            }
            return end_battle(now);
        }
        const OrreStep step = m_battle->step(look, now);
        if (m_battle->state() == OrreBattle::State::FIGHTING){
            return press(step.press, step.wait_ms);
        }
        return end_battle(now);
    }

    switch (orre_screen(look.text)){
    case OrreScreen::COMMAND:
    case OrreScreen::MOVES:{
        begin_battle(now);
        const OrreStep step = m_battle->step(look, now);
        return press(step.press, step.wait_ms);
    }
    default:
        return between(look, now);
    }
}

OrreMtBattle::Next OrreMtBattle::between(const OrreLook& look, WallClock now){
    int area = 0;
    const MtBattleWords words = mt_battle_words(look.text, area);
    switch (words){
    case MtBattleWords::TITLE:
        return stop("The game is at its first menu again.", true);
    case MtBattleWords::BATTLE:
        begin_battle(now);
        return press(OrrePress::NOTHING, 300);
    case MtBattleWords::CLEARED:
    case MtBattleWords::NEXT_AREA:
        if (m_in_break_room){
            break;
        }
        walk_from(BREAK_ROOM, now);
        m_in_break_room = true;
        m_unknown_end = false;
        m_trainer = 0;
        m_areas++;
        m_remarks.emplace_back(area > 0 ? "Area " + std::to_string(area) + " is cleared." : "The area is cleared.");
        if (area == 10){
            return stop(
                m_goals.after_area == MtBattleBreak::SAVE
                    ? "Mt. Battle is cleared. The last area is not saved yet: do that yourself."
                    : "Mt. Battle is cleared.",
                false
            );
        }
        if (enough_levels()){
            return stop("The level is reached. The game waits in the text about the area.", false);
        }
        if (m_goals.after_area == MtBattleBreak::STOP){
            return stop("Stopped after an area. The game waits in the text about it.", false);
        }
        m_must_save = m_goals.after_area == MtBattleBreak::SAVE && m_goals.walk == MtBattleWalk::PROGRAM;
        break;
    case MtBattleWords::GO_ON:
        if (m_unknown_end){
            m_unknown_end = false;
            const std::string lost = "Stopped after a loss: " + std::to_string(m_lost_in_a_row + 1) + " in a row.";
            if (one_lost()){
                return stop(lost, false);
            }
        }
        break;
    default:
        break;
    }

    if (m_goals.walk == MtBattleWalk::PLAYER || m_asked_for_help){
        if (now - m_since > PLAYER_LIMIT){
            return stop("No battle began for 30 minutes.", true);
        }
        return press(OrrePress::NOTHING, 300);
    }

    if (words != MtBattleWords::NOTHING){
        m_last_text_at = now;
        m_text_since_leg = true;
        return answer(look.text, words, now);
    }
    m_last_text.clear();
    m_waited = 0;
    m_same_text = 0;

    if (m_first){
        //  Maybe the player stands in front of a trainer already.
        m_first = false;
        m_last_text_at = now;
        m_text_since_leg = false;
        return press(OrrePress::A, 900);
    }
    if (m_must_save){
        if (now - m_last_text_at < PAUSE_BEFORE_SAVING){
            return press(OrrePress::NOTHING, 300);
        }
        Next ret;
        ret.action = Action::SAVE;
        return ret;
    }
    const WallClock::duration pause = m_text_since_leg
        ? WallClock::duration(PAUSE_AFTER_TEXT)
        : WallClock::duration(PAUSE_AFTER_LEG);
    if (now - m_last_text_at < pause){
        return press(OrrePress::NOTHING, 250);
    }
    if (now - m_since > SEARCH_LIMIT){
        m_asked_for_help = true;
        m_since = now;
        Next ret;
        ret.action = Action::ASK_FOR_HELP;
        return ret;
    }
    m_text_since_leg = false;
    Next ret;
    ret.action = Action::WALK;
    ret.leg = m_walk.next();
    return ret;
}

OrreMtBattle::Next OrreMtBattle::answer(const std::string& text, MtBattleWords words, WallClock now){
    const OrreScreen screen = orre_screen(text);
    if (screen == OrreScreen::EVOLVING){
        return press(OrrePress::NOTHING, 1000);
    }

    //  A question that is still being written looks like another text.
    const bool same = text == m_last_text;
    m_last_text = text;
    if (!same && m_waited < 3){
        m_waited++;
        m_same_text = 0;
        return press(OrrePress::NOTHING, 250);
    }
    m_waited = 0;
    m_same_text++;
    if (m_same_text > TEXT_STAYS){
        return stop("The game does not go on. It says: " + in_one_line(text), true);
    }

    int times = 0;
    if (orre_is_question(text) && m_same_text == 1){
        std::string key;
        std::copy_if(text.begin(), text.end(), std::back_inserter(key), [](char ch){
            return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
        });
        times = ++m_questions[key];
        if (times > QUESTION_STAYS){
            return stop("The game keeps asking the same: " + in_one_line(text), true);
        }
    }

    switch (screen){
    case OrreScreen::DELETE_MOVE:
        return press(OrrePress::B, 700);
    case OrreScreen::STOP_LEARNING:
        return press(OrrePress::A, 700);
    default:
        break;
    }
    switch (words){
    case MtBattleWords::NEXT_AREA:
        if (m_must_save){
            //  First to the PC.
            return press(OrrePress::B, 800);
        }
        //  ADVANCE is the first one.
        walk_from(0, now);
        return press(OrrePress::A, 800);
    case MtBattleWords::GO_ON:
        walk_from(0, now);
        return press(OrrePress::A, 800);
    case MtBattleWords::READY:
        return press(OrrePress::A, 800);
    case MtBattleWords::TELEPORT:
    case MtBattleWords::QUIT:
        return press(OrrePress::B, 800);
    default:
        break;
    }
    //  B goes on with a text as A does, and is a no to a question. One that does
    //  not go away with it, or comes back all the time, gets an A.
    const bool with_a = !orre_never_yes(text) && (times >= 3 || m_same_text % 4 == 0);
    return press(with_a ? OrrePress::A : OrrePress::B, 600);
}



//
//  Saving
//

namespace{

//  The whole picture: nobody knows where the menus are.
int save_line(const std::vector<OrreLine>& lines){
    for (size_t c = 0; c < lines.size(); c++){
        if (orre_same_words(lines[c].text, "SAVE")){
            return (int)c;
        }
    }
    return -1;
}

//  From the question if the game should be saved. What went wrong, or nothing.
std::string confirm_save(OrrePlayer& player){
    auto close = [&]{
        int quiet = 0;
        for (int c = 0; c < 12 && quiet < 2; c++){
            player.snapshot();
            const std::string text = player.read(player.view().game());
            quiet = OCR::normalize_utf32(text).size() < 3 ? quiet + 1 : 0;
            player.press(quiet > 0 ? OrrePress::NOTHING : OrrePress::B, 600ms);
        }
    };

    int presses = 0;
    int nothing = 0;
    int unfinished = 0;
    bool said_saved = false;
    std::string last;
    const WallClock limit = current_time() + 60s;
    while (current_time() < limit){
        player.snapshot();
        const std::string text = player.read(player.view().game());
        OrreSaving saving = orre_saving(text);
        //  A text that is still being written can say something else when it is
        //  all there: that the file is of another game, or that this is only a
        //  question about it. So two looks before a yes, and before it is saved.
        const bool same = orre_same_words(text, last);
        last = text;
        if (saving.step.press == OrrePress::A && !same && ++unfinished < 4){
            player.press(OrrePress::NOTHING, 400ms);
            continue;
        }
        unfinished = 0;
        if (saving.is == OrreSaving::Is::DONE && !said_saved){
            said_saved = true;
            player.press(OrrePress::NOTHING, 500ms);
            continue;
        }
        if (said_saved && saving.is == OrreSaving::Is::SOMETHING_ELSE && !orre_is_question(text)){
            //  It went away by itself.
            saving.is = OrreSaving::Is::DONE;
        }
        said_saved = false;
        switch (saving.is){
        case OrreSaving::Is::DONE:
            player.env().log("Saved: " + orre_one_line(text));
            close();
            return "";
        case OrreSaving::Is::REFUSED:
            close();
            return "the game says \"" + orre_one_line(text) + "\"";
        case OrreSaving::Is::BUSY:
            nothing = 0;
            if (saving.step.press == OrrePress::A && ++presses > 6){
                close();
                return "its question stays: \"" + orre_one_line(text) + "\"";
            }
            break;
        case OrreSaving::Is::SOMETHING_ELSE:
            if (++nothing > 30){
                close();
                return "the program did not read that it was saved";
            }
            break;
        }
        player.do_step(saving.step, -1);
    }
    close();
    return "it took too long";
}

std::string choose_save(OrrePlayer& player){
    if (!player.choose_line(save_line)){
        for (int c = 0; c < 4; c++){
            player.press(OrrePress::B, 600ms);
        }
        return "the program could not see which line of the menu with SAVE is chosen";
    }
    player.press(OrrePress::A, 1200ms);
    return confirm_save(player);
}

}   //  namespace

std::string orre_save_with_menu(OrrePlayer& player){
    for (int c = 0; c < 3; c++){
        player.press_menu(1200ms);
        player.snapshot();
        if (save_line(player.read_lines(player.view().game())) >= 0){
            return choose_save(player);
        }
        player.press(OrrePress::B, 900ms);
    }
    return "the menu of the game did not open, or SAVE is not in it";
}
std::string orre_save_here(OrrePlayer& player){
    player.snapshot();
    return save_line(player.read_lines(player.view().game())) >= 0 ? choose_save(player) : confirm_save(player);
}

namespace{

//  Pokemon Colosseum only saves at a PC. "walk" remembers where it was.
std::string save_at_pc(OrrePlayer& player, OrreWalk& walk){
    walk.begin(BREAK_ROOM);
    const WallClock limit = current_time() + SEARCH_LIMIT;
    std::string last;
    int same = 0;
    while (current_time() < limit){
        player.snapshot();
        const std::string text = player.read(player.view().game());
        const OrreScreen screen = orre_screen(text);
        if (screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES){
            return "a battle began before the PC was found";
        }
        int area = 0;
        const MtBattleWords words = mt_battle_words(text, area);
        const bool about_mt_battle = words != MtBattleWords::NOTHING && words != MtBattleWords::OTHER;
        if (!about_mt_battle && save_line(player.read_lines(player.view().game())) >= 0){
            walk.arrived();
            return choose_save(player);
        }
        if (!about_mt_battle && orre_saving(text).step.press == OrrePress::A){
            walk.arrived();
            return confirm_save(player);
        }
        if (words != MtBattleWords::NOTHING){
            same = text == last ? same + 1 : 0;
            last = text;
            //  B is a no. (A does not go on with a question about something else.)
            const bool with_a = same % 4 == 3 && !about_mt_battle && !orre_is_question(text);
            player.press(with_a ? OrrePress::A : OrrePress::B, 700ms);
            continue;
        }
        const OrreWalk::Leg leg = walk.next();
        player.walk(leg.x(), leg.y(), Milliseconds(leg.ms), 900ms);
    }
    return "the PC was not found";
}

}   //  namespace



//
//  The program
//

OrreMtBattle_Descriptor::OrreMtBattle_Descriptor(OrreGame game)
    : SingleSwitchProgramDescriptor(
        game == OrreGame::XD ? "PokemonXD:MtBattle" : "PokemonColosseum:MtBattle",
        orre_game_name(game), "Mt. Battle",
        "",
        "Level up a team on Mt. Battle, one trainer after the other. No move that you want to keep is forgotten.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        //  To walk to a trainer yourself while it runs.
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
    , m_game(game)
{}

struct OrreMtBattle_Descriptor::Stats : public StatsTracker{
    Stats()
        : won(m_stats["Won"])
        , lost(m_stats["Lost"])
        , areas(m_stats["Areas"])
        , saves(m_stats["Saves"])
        , moves(m_stats["Moves learned"])
    {
        m_display_order.emplace_back("Won");
        m_display_order.emplace_back("Lost", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Areas", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Saves", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Moves learned", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& won;
    std::atomic<uint64_t>& lost;
    std::atomic<uint64_t>& areas;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& moves;
};
std::unique_ptr<StatsTracker> OrreMtBattle_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> OrreMtBattle_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<OrreMtBattleProgram>(m_game);
}


OrreMtBattleProgram::OrreMtBattleProgram(OrreGame game)
    : m_game(game)
    , HOW_TO(
        "<b>Before you start:</b> the game must be in English. Save. Tell the desk of Mt. Battle in which area you want "
        "to begin, go there, stand in front of the next trainer and close every text. Bring a strong party.<br><br>"
        "The program talks to the trainer, plays the battle and looks for the next one. The game heals your party after "
        "every battle. After a loss the area begins again at its first trainer; what your Pokemon learned stays.<br><br>"
        "<b>With \"Save the game\" below, the program saves over your save after every area.</b> In Pokemon Colosseum it "
        "looks for the PC there. Without it, it never saves.<br><br>"
        "Experimental: not tried on a console yet. The way from one trainer to the next is not known: the program looks "
        "for it by walking around, and asks for your help when it does not find him. Watch the first area."
    )
    , CONSOLE(
        "<b>What the game runs on:</b>",
        {
            {OrreConsole::GAMECUBE_APP, "gamecube-app", "Switch 2, the GameCube app of Nintendo Switch Online"},
            {OrreConsole::GAMECUBE,     "gamecube",     "GameCube, with a BlueRetro adapter"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        game == OrreGame::XD ? OrreConsole::GAMECUBE_APP : OrreConsole::GAMECUBE
    )
    , MOVES(
        false,
        "<b>Moves to use:</b><br>As the game writes them, the best one first, with a comma between them. A Pokemon "
        "that has none of them uses the move that is chosen already. A move without PP is left out.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Surf, Earthquake, Psychic"
    )
    , LEARN(
        "<b>Learn new moves:</b><br>Off: a Pokemon that has four moves never learns another one. On: it forgets a move "
        "for the new one, but never one of the moves to use or to keep.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , KEEP(
        false,
        "<b>Moves to keep:</b><br>These are never forgotten either. With a comma between them.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Cut, Protect, Rain Dance"
    )
    , WALK(
        "<b>Who walks to the next trainer:</b><br>When you walk yourself (with the keyboard, for example), the program "
        "only plays the battles. Then you also answer the questions between them, and save yourself.",
        {
            {MtBattleWalk::PROGRAM, "program",  "The program looks for him"},
            {MtBattleWalk::PLAYER,  "player",   "I walk to him myself"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        MtBattleWalk::PROGRAM
    )
    , AFTER_AREA(
        "<b>After the ten trainers of an area:</b>",
        {
            {MtBattleBreak::GO_ON,  "go-on",    "Go on with the next area"},
            {MtBattleBreak::SAVE,   "save",     "Save the game, then go on"},
            {MtBattleBreak::STOP,   "stop",     "Stop"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        MtBattleBreak::GO_ON
    )
    , BATTLES(
        "<b>Stop after this many battles:</b><br>0: no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 1000000
    )
    , LEVEL(
        "<b>Stop at this level:</b><br>0: no limit. The program reads it when a Pokemon grows a level. When it misses one, it "
        "stops a level later.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 100
    )
    , POKEMON_AT_LEVEL(
        "<b>So many Pokemon must reach that level:</b><br>Pokemon with the same name count as one.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 6
    )
    , MAX_LOSSES(
        "<b>Stop after this many lost battles in a row:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 100
    )
    , NOTIFICATION_HELP("Your help is needed", true, true, ImageAttachmentMode::JPG, {"Notifs"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_HELP,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CONSOLE);
    PA_ADD_OPTION(MOVES);
    PA_ADD_OPTION(LEARN);
    PA_ADD_OPTION(KEEP);
    PA_ADD_OPTION(WALK);
    PA_ADD_OPTION(AFTER_AREA);
    PA_ADD_OPTION(BATTLES);
    PA_ADD_OPTION(LEVEL);
    PA_ADD_OPTION(POKEMON_AT_LEVEL);
    PA_ADD_OPTION(MAX_LOSSES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void OrreMtBattleProgram::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    OrreMtBattle_Descriptor::Stats& stats = env.current_stats<OrreMtBattle_Descriptor::Stats>();

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (!context->is_ready()){
        throw UserSetupError(env.logger(), "Controller is not ready.");
    }
    OrrePlayer player(env, context, m_game, CONSOLE);
    OrreMoveGuard guard(LEARN, split_words((std::string)MOVES + "," + (std::string)KEEP));
    player.check_names(guard);

    OrreMtBattle::Goals goals;
    goals.walk = WALK;
    goals.after_area = AFTER_AREA;
    goals.battles = BATTLES;
    goals.level = LEVEL;
    goals.pokemon_at_level = POKEMON_AT_LEVEL;
    goals.losses_in_a_row = MAX_LOSSES;
    OrreMtBattle mt_battle(split_words(MOVES), goals, current_time());
    OrreWalk way_to_pc;

    //  The time that went into something else than looking: OrreMtBattle counts
    //  how long there was no text.
    WallClock::duration away{};
    auto now = [&]{ return current_time() - away; };
    int not_pressed = 0;

    while (true){
        const OrreLook look = player.look();
        if (orre_screen(look.text) == OrreScreen::DELETE_MOVE && guard.wants(look.text)){
            const WallClock begin = current_time();
            if (player.learn_move(guard, look.text)){
                stats.moves++;
                env.update_stats();
            }
            away += current_time() - begin;
            continue;
        }

        const OrreMtBattle::Next next = mt_battle.next(look, now());
        for (const std::string& remark : mt_battle.remarks()){
            env.log(remark, COLOR_BLUE);
        }
        if (stats.won != mt_battle.won() || stats.lost != mt_battle.lost() || stats.areas != mt_battle.areas()){
            stats.won = mt_battle.won();
            stats.lost = mt_battle.lost();
            stats.areas = mt_battle.areas();
            env.update_stats();
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
        }

        switch (next.action){
        case OrreMtBattle::Action::PRESS:
            //  Reading takes a moment, and the next text can be there by now: a
            //  press would close "... grew to Lv. 35!" unread. (Twice at most,
            //  for a box with something that moves behind it.)
            if (
                mt_battle.in_battle() && not_pressed < 2 &&
                (next.step.press == OrrePress::A || next.step.press == OrrePress::B) &&
                orre_screen(look.text) == OrreScreen::OTHER_TEXT && player.text_is_gone()
            ){
                not_pressed++;
                break;
            }
            not_pressed = 0;
            player.do_step(next.step, look.chosen);
            break;
        case OrreMtBattle::Action::WALK:
            player.walk(next.leg.x(), next.leg.y(), Milliseconds(next.leg.ms), 900ms);
            break;
        case OrreMtBattle::Action::SAVE:{
            env.log("Saves the game.", COLOR_PURPLE);
            const std::string problem = m_game == OrreGame::XD ? orre_save_with_menu(player) : save_at_pc(player, way_to_pc);
            mt_battle.saved(problem, now());
            if (problem.empty()){
                stats.saves++;
                env.update_stats();
            }
            break;
        }
        case OrreMtBattle::Action::ASK_FOR_HELP:
            env.log("The next trainer was not found: walk to him and talk to him yourself.", COLOR_ORANGE);
            send_program_notification(
                env, NOTIFICATION_HELP, COLOR_ORANGE,
                "Your help is needed", {{
                    "Mt. Battle:",
                    "The program did not find the next trainer. Walk to him and talk to him yourself. When the battle "
                    "begins, the program goes on."
                }}, "", *player.screen().frame
            );
            break;
        case OrreMtBattle::Action::STOP:
            if (mt_battle.failed()){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT, mt_battle.reason(), env.console
                );
            }
            env.log(mt_battle.reason(), COLOR_PURPLE);
            send_program_finished_notification(
                env, NOTIFICATION_PROGRAM_FINISH, mt_battle.reason(), *player.screen().frame
            );
            return;
        }
    }
}


//
//  Tests
//

namespace{

//  Platforms with a bridge from each to the next one, and a trainer at the end
//  of it.
struct MadeUpWay{
    double x = 0;
    double y = 0;
    int bridge = 0;             //  Its direction.
    double length = 2.5;

    void reset(int direction){
        x = 0;
        y = 0;
        bridge = direction;
    }
    bool can_stand(double at_x, double at_y) const{
        const OrreWalk::Leg way{bridge, 0};
        const double along = at_x * way.x() + at_y * way.y();
        const double beside = std::abs(at_x * way.y() - at_y * way.x());
        return std::hypot(at_x, at_y) <= 1.0 || (along > 0 && along <= 1.0 + length && beside <= 0.35);
    }
    //  Along a wall it goes on more slowly.
    void go(const OrreWalk::Leg& leg){
        for (uint32_t ms = 0; ms < leg.ms; ms += 50){
            for (double turned : {0.0, 0.5, -0.5, 1.0, -1.0}){
                const double step = 1.25 * 0.05 * std::cos(turned);
                const double to_x = x + step * (leg.x() * std::cos(turned) + leg.y() * std::sin(turned));
                const double to_y = y + step * (leg.y() * std::cos(turned) - leg.x() * std::sin(turned));
                if (can_stand(to_x, to_y)){
                    x = to_x;
                    y = to_y;
                    break;
                }
            }
        }
    }
    bool at_trainer() const{
        const OrreWalk::Leg way{bridge, 0};
        return std::hypot(x - way.x() * (1.0 + length), y - way.y() * (1.0 + length)) < 0.5;
    }
};

class Test_PokemonOrre_Walk : public UnitTest{
public:
    Test_PokemonOrre_Walk()
        : UnitTest("AIPlaysAll::PokemonOrre - the way to the next trainer of Mt. Battle")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto search = [](OrreWalk& walk, int place, int bridge){
            MadeUpWay way;
            way.reset(bridge);
            walk.begin(place);
            size_t legs = 0;
            while (!way.at_trainer() && legs < 200){
                way.go(walk.next());
                legs++;
            }
            walk.arrived();
            return legs;
        };
        size_t all_first = 0;
        size_t all_again = 0;
        for (int bridge = 0; bridge < 8; bridge++){
            OrreWalk walk;
            const size_t first = search(walk, 3, bridge);
            const size_t again = search(walk, 3, bridge);
            const size_t next = search(walk, 4, bridge);
            logger.log(
                "Bridge " + std::to_string(bridge) + ": " + std::to_string(first) + " legs, then " + std::to_string(again)
                    + ", and at the next platform " + std::to_string(next)
            );
            if (first >= 150){
                failures += "direction " + std::to_string(bridge) + " is not found\n";
            }
            all_first += first;
            all_again += again;
            if (next > first){
                failures += "direction " + std::to_string(bridge) + " is not the first one that is tried after it\n";
            }
        }
        if (2 * all_again > all_first){
            failures += "what it remembers does not help\n";
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_PokemonOrre_MtBattleTexts : public UnitTest{
public:
    Test_PokemonOrre_MtBattleTexts()
        : UnitTest("AIPlaysAll::PokemonOrre - the texts of Mt. Battle, of saving and of a new level")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using W = MtBattleWords;
        using Is = OrreSaving::Is;
        std::string failures;
        for (const auto& [text, words, number] : {
            std::tuple<const char*, W, int>
            {"", W::NOTHING, 0},
            {"You have cleared AREA 1!\nCongratulations!", W::CLEARED, 1},
            {"You have cleared ZONE 10!", W::CLEARED, 10},
            {"Would you like to go on to the\nnext AREA?", W::NEXT_AREA, 0},
            {"ADVANCE\nSTOP", W::NEXT_AREA, 0},
            {"Next time, you can start a new\nchallenge from the next AREA.", W::OTHER, 0},
            {"Okay, would you like to have our\nABRA TELEPORT you back to the\nregistration counter?", W::TELEPORT, 0},
            {"Do you want to give up and leave?", W::QUIT, 0},
            {"Will you continue your challenge?\nYES\nNO", W::GO_ON, 0},
            {"SANDSHREW's attack continues!", W::OTHER, 0},
            {"HUNTER KOSS would like\nto battle!", W::BATTLE, 0},
            {"HUNTER KOSS sent out\nZUBAT and LEDYBA!", W::BATTLE, 0},
            {"YES\nNO\nAre you ready to battle?", W::READY, 0},
            {"ADVANCE\nSTOP\nWould you like to go on to the\nnext AREA?", W::NEXT_AREA, 0},
            {"YES\nNO\nThere is nobody here.", W::OTHER, 0},
            {"AREA 8 starts with me!", W::OTHER, 8},
            {"CONTINUE\nNEW GAME\nOPTIONS", W::TITLE, 0},
        }){
            int area = -1;
            const W found = mt_battle_words(text, area);
            if (found != words || area != number){
                failures += "\"" + std::string(text) + "\" is " + std::to_string((int)found) + ", area " + std::to_string(area) + "\n";
            }
        }
        for (const auto& [text, is, press] : {
            std::tuple<const char*, Is, OrrePress>
            {"Would you like to save the game?\nYES\nNO", Is::BUSY, OrrePress::A},
            {"There is already a saved file.\nIs it OK to overwrite it?", Is::BUSY, OrrePress::A},
            {"YES\nNO\nThere is already a saved file.\nIs it OK to overwrite it?", Is::BUSY, OrrePress::A},
            {"There is a different game file.\nIs it OK to overwrite it?", Is::REFUSED, OrrePress::B},
            {"Saving... Don't turn off the power.", Is::BUSY, OrrePress::NOTHING},
            {"KEV saved the game.", Is::DONE, OrrePress::B},
            {"There is already a saved file.", Is::BUSY, OrrePress::A},
            {"The game could not be saved.", Is::REFUSED, OrrePress::B},
            {"It can't be saved here.", Is::REFUSED, OrrePress::B},
            {"All data on it will be lost.\nIs that OK?\nYES\nNO", Is::REFUSED, OrrePress::B},
            {"Would you like to go on to the\nnext AREA?", Is::SOMETHING_ELSE, OrrePress::NOTHING},
            {"", Is::SOMETHING_ELSE, OrrePress::NOTHING},
        }){
            const OrreSaving saving = orre_saving(text);
            if (saving.is != is || saving.step.press != press){
                failures += "saving: \"" + std::string(text) + "\" is " + std::to_string((int)saving.is) + "\n";
            }
        }
        for (const auto& [text, level, who] : {
            std::tuple<const char*, int, const char*>
            {"TURO grew to\nLv. 31!", 31, "TURO"},
            {"MR. MIME grew to Lv.100!", 100, "MR. MIME"},
            {"TURO gained\n1231 EXP. Points!", 0, ""},
        }){
            std::string name;
            const int found = read_orre_level(text, name);
            if (found != level || name != who){
                failures += "level: \"" + std::string(text) + "\" is " + std::to_string(found) + " of \"" + name + "\"\n";
            }
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  A Mt. Battle that only knows its texts. Its trainer is found after a number
//  of legs.
struct MadeUpMountain{
    enum class Place{
        FIELD, TALK, DARK, INTRO, COMMAND, MOVES, TARGET, TURN, LEVEL, DELETE, STOP, DEFEATED, QUOTE, CLEARED, NEXT, STOPPED,
        TELEPORT, COUNTER, LOST, GO_ON, TITLE, SAVE_ASK,
    };
    WallClock now = WallClock() + std::chrono::hours(1000);
    WallClock since = now;
    Place place = Place::FIELD;
    int trainer = 0;            //  In this area.
    int area = 1;
    int legs = 3;               //  To the next trainer.
    int walked = 0;
    int turn = 0;
    bool second = false;
    int level = 30;
    bool silent = false;        //  Not a word about how a battle ended.
    bool asks = false;          //  A trainer asks if you are ready.
    bool teleports = false;     //  A Pokemon has the move TELEPORT, and uses it.
    std::vector<int> loses;     //  These battles, from 1.

    int battles = 0;
    int saves = 0;
    int forgotten = 0;
    int left = 0;               //  Went back to the counter.
    int refused = 0;            //  Said no to a trainer.
    bool wants_to_save = false; //  Asks it after a battle, until the answer is yes.

    void go(Place next){
        place = next;
        since = now;
    }
    bool loses_this() const{
        return std::find(loses.begin(), loses.end(), battles) != loses.end();
    }
    void end_turn(){
        second = false;
        if (++turn < 2){
            go(Place::COMMAND);
            return;
        }
        turn = 0;
        go(loses_this() ? Place::LOST : Place::LEVEL);
    }
    void end_battle(){
        trainer++;
        walked = 0;
        go(trainer == 10 ? Place::CLEARED : Place::FIELD);
    }
    void pass(uint32_t ms){
        now += std::chrono::milliseconds(ms);
        const auto time = now - since;
        if (place == Place::DARK && time > 3s) go(Place::INTRO);
        if (place == Place::INTRO && time > 9s) go(Place::COMMAND);
        if (place == Place::TURN && time > 12s) end_turn();
    }
    void talk(){
        if (trainer == 10){
            go(Place::NEXT);
            return;
        }
        walked = 0;
        go(Place::TALK);
    }
    void walk(const OrreWalk::Leg& leg){
        pass(leg.ms);
        if (place == Place::FIELD && ++walked >= legs){
            talk();
        }
    }
    void begin(){
        battles++;
        turn = 0;
        go(Place::DARK);
    }
    void press(OrrePress button){
        const bool a = button == OrrePress::A;
        const bool b = button == OrrePress::B;
        if (!a && !b){
            return;
        }
        switch (place){
        case Place::TALK:       if (asks && b){ refused++; go(Place::FIELD); walked = legs - 1; }else{ begin(); } break;
        case Place::COMMAND:    if (a) go(Place::MOVES); break;
        case Place::MOVES:      go(a ? Place::TARGET : Place::COMMAND); break;
        case Place::TARGET:
            if (a && !second){ second = true; go(Place::COMMAND); }else if (a){ go(Place::TURN); }else{ go(Place::MOVES); }
            break;
        case Place::LEVEL:      level++; go(battles % 2 == 1 ? Place::DELETE : Place::DEFEATED); break;
        case Place::DELETE:     if (a){ forgotten++; go(Place::DEFEATED); }else{ go(Place::STOP); } break;
        case Place::STOP:       go(a ? Place::DEFEATED : Place::DELETE); break;
        case Place::DEFEATED:   go(Place::QUOTE); break;
        case Place::QUOTE:      if (wants_to_save) go(Place::SAVE_ASK); else end_battle(); break;
        case Place::SAVE_ASK:   if (a){ saves++; end_battle(); } break;
        case Place::CLEARED:    go(Place::NEXT); break;
        case Place::NEXT:
            if (a){ area++; trainer = 0; walked = 0; go(Place::FIELD); }else{ go(Place::STOPPED); }
            break;
        case Place::STOPPED:    go(Place::TELEPORT); break;
        case Place::TELEPORT:   if (a){ left++; go(Place::COUNTER); }else{ walked = 0; go(Place::FIELD); } break;
        case Place::LOST:       go(Place::GO_ON); break;
        case Place::GO_ON:
            if (a){ trainer = 0; walked = 0; go(Place::FIELD); }else{ left++; go(Place::COUNTER); }
            break;
        case Place::FIELD: case Place::DARK: case Place::INTRO: case Place::TURN: case Place::COUNTER: case Place::TITLE: break;
        }
    }
    OrreLook look() const{
        OrreLook ret;
        switch (place){
        case Place::FIELD: case Place::DARK: case Place::COUNTER: break;
        case Place::TALK:       ret.text = asks ? "Are you ready to battle?" : "I am strong here on this mountain."; break;
        case Place::INTRO:      if (now - since < 3s) ret.text = "HUNTER KOSS would like\nto battle!"; break;
        case Place::COMMAND:    ret.text = "WALREIN\nFIGHT ITEM\nPOKEMON CALL"; ret.chosen = 0; break;
        case Place::MOVES: case Place::TARGET:
            ret.text = teleports
                ? "KIRLIA\nSURF TELEPORT PP 9/ 9\nICE BEAM Move Type WATER"
                : "WALREIN\nSURF BITE PP 9/ 9\nICE BEAM Move Type WATER";
            ret.moves = {"SURF", teleports ? "TELEPORT" : "BITE", "ICE BEAM", ""};
            ret.chosen = 0;
            ret.pp = 9;
            break;
        case Place::TURN:       if ((now - since) / 1s % 4 < 2) ret.text = teleports ? "KIRLIA used\nTELEPORT!" : "WALREIN used\nSURF!"; break;
        case Place::LEVEL:      ret.text = "WALREIN grew to\nLv. " + std::to_string(level + 1) + "!"; break;
        case Place::DELETE:     ret.text = "Delete a move to make\nroom for BLIZZARD?"; break;
        case Place::STOP:       ret.text = "Stop learning BLIZZARD?"; break;
        case Place::DEFEATED:   ret.text = silent ? "What a battle!" : "KEV defeated\nHUNTER KOSS!"; break;
        case Place::QUOTE:      ret.text = "How could this be?"; break;
        case Place::CLEARED:    ret.text = "You have cleared AREA " + std::to_string(area) + "!\nCongratulations!"; break;
        case Place::NEXT:       ret.text = "Would you like to go on to the\nnext AREA?"; break;
        case Place::STOPPED:    ret.text = "Next time, you can start a new\nchallenge from the next AREA."; break;
        case Place::TELEPORT:   ret.text = "Okay, would you like to have our\nABRA TELEPORT you back to the\nregistration counter?"; break;
        case Place::LOST:       ret.text = silent ? "Too bad." : "KEV was defeated by\nHUNTER KOSS!"; break;
        case Place::GO_ON:      ret.text = "Would you like to continue your\nchallenge?"; break;
        case Place::TITLE:      ret.text = "CONTINUE\nNEW GAME\nOPTIONS"; break;
        case Place::SAVE_ASK:   ret.text = "Would you like to save the game?\nYES\nNO"; break;
        }
        return ret;
    }
};

class Test_PokemonOrre_MtBattle : public UnitTest{
public:
    Test_PokemonOrre_MtBattle()
        : UnitTest("AIPlaysAll::PokemonOrre - climbing a made-up Mt. Battle")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        using Action = OrreMtBattle::Action;

        //  The name of the test is in "what", for the message.
        struct Played{
            std::string reason;
            bool failed = false;
            uint32_t won = 0;
            uint32_t lost = 0;
            uint32_t areas = 0;
            int helped = 0;
        };
        auto play = [](MadeUpMountain& game, const OrreMtBattle::Goals& goals, bool player_helps = false){
            OrreMtBattle mt_battle(split_words("Surf"), goals, game.now);
            Played ret;
            for (int c = 0; c < 60000; c++){
                game.pass(350);
                const OrreMtBattle::Next next = mt_battle.next(game.look(), game.now);
                if (next.action == Action::STOP){
                    ret.reason = mt_battle.reason();
                    break;
                }
                switch (next.action){
                case Action::PRESS:
                    game.press(next.step.press);
                    game.pass(next.step.wait_ms + 120);
                    break;
                case Action::WALK:
                    game.walk(next.leg);
                    game.pass(900);
                    break;
                case Action::SAVE:
                    game.saves++;
                    game.pass(8000);
                    mt_battle.saved("", game.now);
                    break;
                case Action::ASK_FOR_HELP:
                    ret.helped++;
                    if (player_helps){
                        game.talk();
                        game.press(OrrePress::B);
                    }
                    break;
                default:
                    break;
                }
            }
            ret.failed = mt_battle.failed();
            ret.won = mt_battle.won();
            ret.lost = mt_battle.lost();
            ret.areas = mt_battle.areas();
            return ret;
        };
        auto report = [](const std::string& name, const MadeUpMountain& game, const Played& played){
            return name + ": won " + std::to_string(played.won) + ", lost " + std::to_string(played.lost) + ", areas "
                + std::to_string(played.areas) + ", saves " + std::to_string(game.saves) + ", forgotten "
                + std::to_string(game.forgotten) + ", left " + std::to_string(game.left) + ", at trainer "
                + std::to_string(game.trainer) + " of " + std::to_string(game.area) + ", helped "
                + std::to_string(played.helped) + ", " + played.reason;
        };

        {
            MadeUpMountain game;
            OrreMtBattle::Goals goals;
            goals.battles = 23;
            const Played played = play(game, goals);
            check(
                played.won == 23 && !played.failed && played.areas == 2 && game.saves == 0 && game.forgotten == 0 &&
                game.left == 0 && game.area == 3 && game.battles == 23,
                report("23 battles", game, played)
            );
        }
        {
            MadeUpMountain game;
            OrreMtBattle::Goals goals;
            goals.battles = 23;
            goals.after_area = MtBattleBreak::SAVE;
            const Played played = play(game, goals);
            check(
                played.won == 23 && !played.failed && played.areas == 2 && game.saves == 2 && game.left == 0 && game.area == 3,
                report("saves after an area", game, played)
            );
        }
        {
            MadeUpMountain game;
            OrreMtBattle::Goals goals;
            goals.after_area = MtBattleBreak::STOP;
            const Played played = play(game, goals);
            check(
                played.won == 10 && !played.failed && played.areas == 1 && game.saves == 0 && game.place == MadeUpMountain::Place::CLEARED,
                report("stops after an area", game, played)
            );
        }
        {
            MadeUpMountain game;
            game.loses = {4};
            const Played played = play(game, {});
            check(
                played.won == 3 && played.lost == 1 && !played.failed && game.left == 0 && game.place == MadeUpMountain::Place::GO_ON,
                report("stops after a loss", game, played)
            );
        }
        for (bool silent : {false, true}){
            MadeUpMountain game;
            game.loses = {2, 4, 5};
            game.silent = silent;
            OrreMtBattle::Goals goals;
            goals.losses_in_a_row = 2;
            const Played played = play(game, goals);
            check(
                game.battles == 5 && played.lost == 3 && !played.failed && game.left == 0,
                report(silent ? "two losses in a row, without a word about them" : "two losses in a row", game, played)
            );
        }
        {
            MadeUpMountain game;
            OrreMtBattle::Goals goals;
            goals.level = 34;
            const Played played = play(game, goals);
            check(played.won == 4 && !played.failed && game.level == 34, report("stops at a level", game, played));
        }
        {
            MadeUpMountain game;
            OrreMtBattle::Goals goals;
            goals.level = 34;
            goals.battles = 9;
            goals.pokemon_at_level = 2;
            const Played played = play(game, goals);
            check(played.won == 9, report("one Pokemon is not two", game, played));
        }
        {
            MadeUpMountain game;
            game.asks = true;
            OrreMtBattle::Goals goals;
            goals.battles = 2;
            const Played played = play(game, goals);
            check(played.won == 2 && game.refused == 0, report("a trainer who asks first", game, played));
        }
        {
            //  The word of the question about going back is also a move.
            MadeUpMountain game;
            game.teleports = true;
            OrreMtBattle::Goals goals;
            goals.battles = 12;
            const Played played = play(game, goals);
            check(
                played.won == 12 && game.battles == 12 && !played.failed && game.left == 0,
                report("a Pokemon with TELEPORT", game, played)
            );
        }
        {
            MadeUpMountain game;
            game.wants_to_save = true;
            const Played played = play(game, {});
            check(played.failed && game.saves == 0, report("a question about saving that nobody asked for", game, played));
        }
        {
            //  Nobody there: help, and then it stops.
            MadeUpMountain game;
            game.legs = 100000;
            const Played played = play(game, {});
            check(played.failed && played.helped == 1 && played.won == 0, report("no trainer", game, played));
        }
        {
            //  The player brings it to the trainer, and it goes on.
            MadeUpMountain game;
            game.legs = 100000;
            OrreMtBattle::Goals goals;
            goals.battles = 3;
            const Played played = play(game, goals, true);
            check(played.won == 3 && played.helped == 3 && !played.failed, report("the player helps", game, played));
        }
        {
            MadeUpMountain game;
            game.place = MadeUpMountain::Place::TITLE;
            const Played played = play(game, {});
            check(played.failed, report("the first menu of the game", game, played));
        }
        {
            //  It was not saved: stop, and do not go on without.
            MadeUpMountain game;
            OrreMtBattle mt_battle({}, {}, game.now);
            mt_battle.saved("no menu", game.now);
            check(mt_battle.next({}, game.now).action == Action::STOP && mt_battle.failed(), "it could not save");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace


void add_tests_PokemonOrreMtBattle(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_Walk>();
    database.add<Test_PokemonOrre_MtBattleTexts>();
    database.add<Test_PokemonOrre_MtBattle>();
}



}
}
