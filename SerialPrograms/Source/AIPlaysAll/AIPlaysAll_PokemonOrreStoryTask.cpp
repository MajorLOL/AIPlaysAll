/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: one step of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <array>
#include <chrono>
#include <iterator>
#include <sstream>
#include <utility>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonTools/OCR/OCR_StringNormalization.h"
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonOrreMenu.h"
#include "AIPlaysAll_PokemonOrreMtBattle.h"
#include "AIPlaysAll_PokemonOrreStoryTask.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace std::chrono_literals;


namespace{

//  So long without a text and in the light: what was going on is over.
constexpr auto DONE_QUIET = 2500ms;
//  After a fade the next room is there at once.
constexpr auto ROOM_QUIET = 1500ms;
//  Somebody said something just before it: that can be a battle that begins.
constexpr auto TALK_ROOM_QUIET = 6s;
//  Between two parts of a way.
constexpr auto WALK_QUIET = 300ms;
//  After a text the scene can go on without one for a moment.
constexpr auto SCENE_QUIET = 4s;
//  A scene that nothing is said in for a while.
constexpr auto MENU_QUIET = 4s;
constexpr auto MENU_AGAIN = 8s;
//  He comes by himself: somebody only has to stand there.
constexpr auto COMES_QUIET = 10s;
//  After a fade the map of Orre shows a name.
constexpr auto MAP_LIMIT = 12s;
//  After the player closed the menu of the game: he can also have gone from it to
//  something else, that is only read in part.
constexpr auto SIGN_QUIET = 1500ms;
constexpr auto SIGN_LIMIT = 8s;
constexpr size_t SIGN_LETTERS = 12;
//  While a Pokemon evolves there is no text.
constexpr auto EVOLVING_LIMIT = 40s;
//  A scene without an end, and a player who does not come.
constexpr auto SCENE_LIMIT = 15min;
constexpr auto PLAYER_LIMIT = 60min;
//  Something that the story can do without.
constexpr auto OPTIONAL_LIMIT = 15min;
//  Looks at one text that stays, and times that one question comes back.
constexpr int TEXT_STAYS = 60;
//  The same for a few letters: those can be a pattern in the scenery.
constexpr int LETTERS_STAY = 8;
constexpr int QUESTION_STAYS = 8;

bool says_one_of(const std::string& text, const std::vector<std::string>& phrases){
    return std::any_of(phrases.begin(), phrases.end(), [&](const std::string& phrase){
        return orre_says(text, phrase);
    });
}
std::string in_one_line(std::string text){
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}
std::string letters_of_question(const std::string& text){
    std::string ret;
    std::copy_if(text.begin(), text.end(), std::back_inserter(ret), [](char ch){
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
    });
    return ret;
}

}   //  namespace


bool orre_field_menu(const std::string& all){
    //  Each of them is alone on its line. (Somebody can talk about them too.)
    std::array<bool, 6> found{};
    std::istringstream stream(all);
    for (std::string line; std::getline(stream, line);){
        const std::u32string letters = OCR::normalize_utf32(line);
        if (letters.size() < 2 || letters.size() > 10){
            continue;
        }
        size_t c = 0;
        for (const char* name : {"POKEMON", "ITEMS", "SAVE", "EXIT", "OPTIONS"}){
            found[c++] |= orre_same_words(line, name);
        }
        //  (The star in the middle of P*DA is read as anything.)
        found[c] |= letters.size() <= 5 && letters.front() == U'p' && letters.ends_with(U"da");
    }
    //  (A PC has POKEMON STORAGE.)
    return found[0] && std::count(found.begin(), found.end(), true) >= 3;
}
bool orre_menu_with_save(const std::string& all){
    std::istringstream stream(all);
    for (std::string line; std::getline(stream, line);){
        if (orre_same_words(line, "SAVE")){
            return true;
        }
    }
    return false;
}


//
//  The battle
//

struct OrreStoryTask::Fight{
    Fight(const std::vector<DqWords>& favourites, std::vector<std::string> wanted, WallClock now)
        : m_favourites(favourites)
        , m_wanted(std::move(wanted))
    {
        next_one(now);
    }

    //  The next Shadow Pokemon to snag, or only the battle.
    void next_one(WallClock now){
        m_battle.reset();
        if (m_wanted.empty()){
            m_snag.reset();
            m_battle = std::make_unique<OrreBattle>(m_favourites, now);
        }else{
            m_snag = std::make_unique<ColosseumSnag>(m_wanted.front(), m_favourites, now);
        }
    }

    const std::vector<DqWords>& m_favourites;
    std::vector<std::string> m_wanted;
    //  One of these two.
    std::unique_ptr<ColosseumSnag> m_snag;
    std::unique_ptr<OrreBattle> m_battle;
    bool m_told = false;
    uint64_t m_menus = 0;
    //  Whose battle is it: of the trainer of this step, or of one before him?
    bool m_own = false;
    bool m_of_another = false;
};

void OrreStoryTask::begin_fight(WallClock now){
    m_fight = std::make_unique<Fight>(m_favourites, m_step.what == OrreDo::BATTLE && !m_won ? m_step.snag : std::vector<std::string>(), now);
    //  The dark before it was that of the battle.
    forget_fade();
    m_dark = false;
    m_signal = false;
    m_new_game |= m_step.what == OrreDo::NEW_GAME;
}

OrreStoryTask::Next OrreStoryTask::fight(const Seen& seen, WallClock now){
    Fight& fight = *m_fight;
    m_busy = true;
    m_last_busy = now;
    const OrreScreen screen = orre_screen(seen.look.text);
    fight.m_menus += screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES;

    //  The next trainer can come before it was quiet for long enough.
    const bool announced = says_one_of(seen.look.text, {"would like to battle", "wants to battle", "wants to fight", "challenged by"});
    const bool next_trainer = announced && (fight.m_snag ? fight.m_snag->battle_ended() : fight.m_battle->ended());
    if (m_step.what == OrreDo::BATTLE && (announced || says_one_of(seen.look.text, {"sent out", "defeated"}))){
        const bool own = !m_step.who.empty() && orre_says(seen.look.text, m_step.who);
        if (next_trainer){
            //  He only comes now.
            fight.m_of_another |= own && !fight.m_own;
        }else{
            fight.m_own |= own;
            fight.m_of_another |= !own && says_one_of(seen.look.text, m_trainers_before);
        }
    }
    if (next_trainer){
        if (fight.m_snag){
            if (!fight.m_told && !fight.m_of_another){
                m_remarks.emplace_back(fight.m_wanted.front() + " is not snagged: the battle is over.");
            }
            return end_fight(fight.m_snag->finish_battle(), now);
        }
        fight.m_battle->finish(OrreBattle::State::OVER);
        return end_fight(fight.m_battle->state(), now);
    }

    if (fight.m_snag){
        const ColosseumSnag::Next next = fight.m_snag->next(seen.look, seen.above, now);
        if (fight.m_snag->snagged() && !fight.m_told){
            fight.m_told = true;
            m_snagged.emplace_back(fight.m_wanted.front());
            m_remarks.emplace_back(fight.m_wanted.front() + " is snagged.");
        }
        switch (next.action){
        case ColosseumSnag::Action::PRESS:
            if (fight.m_told && fight.m_wanted.size() > 1){
                //  Now the other one.
                fight.m_wanted.erase(fight.m_wanted.begin());
                fight.m_told = false;
                fight.next_one(now);
            }
            return press(next.step.press, next.step.wait_ms);
        case ColosseumSnag::Action::THROW:
            return say(Action::THROW, fight.m_wanted.front());
        case ColosseumSnag::Action::DONE:
            return end_fight(OrreBattle::State::WON, now);
        case ColosseumSnag::Action::FAILED:
            //  Without it the battle still has to be won.
            if (!fight.m_of_another){
                m_remarks.emplace_back(fight.m_wanted.front() + " is not snagged: " + fight.m_snag->problem() + ".");
            }
            switch (fight.m_snag->battle()){
            case OrreBattle::State::FIGHTING:
            case OrreBattle::State::STUCK:
                break;
            default:
                return end_fight(fight.m_snag->battle(), now);
            }
            fight.m_wanted.erase(fight.m_wanted.begin());
            fight.m_told = false;
            fight.next_one(now);
            return press(OrrePress::NOTHING, 0);
        }
    }

    const OrreStep step = fight.m_battle->step(seen.look, now);
    if (fight.m_battle->state() == OrreBattle::State::FIGHTING){
        return press(step.press, step.wait_ms);
    }
    if (fight.m_battle->state() == OrreBattle::State::STUCK){
        return finish(Action::STUCK, fight.m_battle->problem());
    }
    return end_fight(fight.m_battle->state(), now);
}

OrreStoryTask::Next OrreStoryTask::end_fight(OrreBattle::State state, WallClock now){
    const bool fought = m_fight->m_menus > 0;
    const bool of_another = m_fight->m_of_another && !m_fight->m_own;
    m_fight.reset();
    m_last_busy = now;
    m_last_text.clear();
    m_waited = 0;
    m_same_text = 0;
    if (!fought){
        //  It was only a text about battles.
        m_text = true;
        return press(OrrePress::NOTHING, 0);
    }
    m_after_fight = true;
    m_text = true;
    if (state == OrreBattle::State::LOST){
        if (m_step.what != OrreDo::BATTLE || !m_step.may_lose || of_another){
            return finish(Action::LOST);
        }
        m_remarks.emplace_back("The battle is lost, and the story goes on.");
    }else if (state == OrreBattle::State::OVER){
        m_remarks.emplace_back("The battle is over. How it ended was not read.");
    }else{
        m_remarks.emplace_back("The battle is won.");
    }
    if (of_another){
        m_remarks.emplace_back("That was the battle before this one.");
        return press(OrrePress::NOTHING, 0);
    }
    m_won = true;
    return press(OrrePress::NOTHING, 0);
}


//
//  Everything else
//

OrreStoryTask::~OrreStoryTask() = default;
OrreStoryTask::OrreStoryTask(
    const OrreStoryStep& step, OrreGame game, std::vector<DqWords> favourites, WallClock now
)
    : m_step(step)
    , m_game(game)
    , m_favourites(std::move(favourites))
    , m_begin(now)
    , m_last_busy(now)
    , m_last_menu_try(now)
    , m_last_letters(now)
    , m_last_played(now)
{}

OrreStoryTask::Next OrreStoryTask::press(OrrePress button, uint32_t wait_ms){
    Next ret;
    ret.step = OrreStep{button, wait_ms};
    return ret;
}
OrreStoryTask::Next OrreStoryTask::say(Action action, std::string words){
    Next ret;
    ret.action = action;
    ret.words = std::move(words);
    return ret;
}
OrreStoryTask::Next OrreStoryTask::finish(Action action, std::string words){
    m_end = say(action, std::move(words));
    return *m_end;
}

void OrreStoryTask::accept(){
    if (!m_end){
        finish(Action::DONE);
    }
}
void OrreStoryTask::others_play(WallClock now){
    m_others = true;
    m_begin = now;
    m_last_busy = now;
    m_waited = 0;
    m_same_text = 0;
    m_questions.clear();
    //  With somebody's help it can work now.
    m_not_chosen = 0;
    m_not_saved = 0;
}

void OrreStoryTask::went_dark(WallClock now){
    if (!m_fight){
        m_dark = true;
        m_last_busy = now;
    }
}

bool OrreStoryTask::second_target() const{
    return m_fight && m_fight->m_snag && m_fight->m_snag->second_target();
}
void OrreStoryTask::thrown(bool ok, WallClock now){
    if (m_fight && m_fight->m_snag){
        m_fight->m_snag->thrown(ok, now);
    }
}
void OrreStoryTask::chose(bool ok, WallClock now){
    m_last_busy = now;
    if (!ok){
        m_not_chosen++;
        return;
    }
    m_not_chosen = 0;
    m_chose_place |= m_step.what == OrreDo::TRAVEL && m_faded;
    if (m_chose_place){
        forget_fade();
    }
}
void OrreStoryTask::shopped(const std::string& problem, WallClock now){
    m_shopped = true;
    m_last_busy = now;
    if (!problem.empty()){
        m_remarks.emplace_back("Not everything is bought: " + problem + ".");
    }
}
void OrreStoryTask::saved(const std::string& problem, WallClock now){
    m_last_busy = now;
    m_saved = problem.empty();
    if (!m_saved){
        m_not_saved++;
        m_not_saved_why = problem;
        m_remarks.emplace_back("The game is not saved: " + problem + ".");
    }
}
void OrreStoryTask::menu_opened(bool opened, WallClock now){
    m_menu = opened;
    m_last_menu_try = now;
    m_menu_tries++;
    if (m_signal){
        m_signal_tries++;
        if (opened && !m_end){
            m_remarks.emplace_back("The menu of the game was opened: this step is done.");
            finish(Action::DONE);
        }
        return;
    }
    if (opened && m_step.what == OrreDo::WATCH && !m_words && !m_step.words.empty()){
        m_remarks.emplace_back("The right words were not read. The game goes on, so it is taken as done.");
    }
}

bool OrreStoryTask::reads_all() const{
    if (m_fight){
        return false;
    }
    return
        //  The player's sign that it is done.
        m_others ||
        m_step.what == OrreDo::NEW_GAME || m_step.what == OrreDo::BUY ||
        (m_step.what == OrreDo::SAVE && m_game == OrreGame::COLOSSEUM) ||
        (m_step.what == OrreDo::TRAVEL && m_faded);
}
bool OrreStoryTask::reads_above() const{
    return m_fight && m_fight->m_snag && m_fight->m_snag->looks_for_it();
}

bool OrreStoryTask::everything_happened() const{
    const bool words = m_words || m_step.words.empty();
    switch (m_step.what){
    case OrreDo::GO:
        return m_faded;
    case OrreDo::TRAVEL:
        return m_chose_place && m_faded;
    case OrreDo::BATTLE:
        return m_won;
    case OrreDo::TALK:
    case OrreDo::USE:
    case OrreDo::HEAL:
        return m_text && words;
    case OrreDo::STEP_ON:
        return (m_text || m_faded) && words;
    case OrreDo::BUY:
        return m_shopped;
    case OrreDo::WATCH:
        return m_menu;
    case OrreDo::NEW_GAME:
        return m_new_game && m_menu;
    case OrreDo::SAVE:
        return m_saved;
    case OrreDo::PUZZLE:
    case OrreDo::TRAIN:
    case OrreDo::BY_HAND:
        //  Only who does it knows.
        return false;
    }
    return false;
}
void OrreStoryTask::forget_fade(){
    m_faded = false;
    m_arrived = false;
}
bool OrreStoryTask::battle_is_of_next_step() const{
    switch (m_step.what){
    case OrreDo::WATCH:
        //  The scene ends with it.
        return true;
    case OrreDo::GO:
    case OrreDo::TRAVEL:
        //  A battle on the way there begins with a text and the dark. Here it was
        //  dark first, and then somebody said something.
        return everything_happened() && m_arrived;
    default:
        return everything_happened();
    }
}


OrreStoryTask::Next OrreStoryTask::next(const Seen& seen, WallClock now){
    if (m_end){
        return *m_end;
    }
    m_busy = false;
    if (m_fight){
        return fight(seen, now);
    }

    const OrreScreen screen = orre_screen(seen.look.text);
    int area = 0;
    const MtBattleWords about = mt_battle_words(seen.look.text, area);
    const bool battle_menu = screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES;
    if (battle_menu || about == MtBattleWords::BATTLE){
        if (!battle_is_of_next_step()){
            begin_fight(now);
            return fight(seen, now);
        }
        if (battle_menu || m_step.what == OrreDo::BATTLE){
            return finish(Action::DONE);
        }
        //  (Somebody can also only talk about a battle.)
    }

    if (m_step.what == OrreDo::NEW_GAME){
        const Next menu = first_menu(seen.all, now);
        if (menu.action != Action::WALK){
            return menu;
        }
    }else if (about == MtBattleWords::TITLE){
        return finish(Action::STUCK, "The game is at its first menu again.");
    }

    if (OCR::normalize_utf32(seen.all).size() >= SIGN_LETTERS){
        m_last_letters = now;
    }
    if (m_others && orre_field_menu(seen.all)){
        m_signal = true;
        m_signal_tries = 0;
        m_busy = true;
        m_last_busy = now;
        return press(OrrePress::NOTHING, 200);
    }

    if (seen.dark){
        m_dark = true;
        m_busy = true;
        m_last_busy = now;
        return press(OrrePress::NOTHING, 100);
    }
    if (m_dark){
        m_dark = false;
        m_last_busy = now;
        m_faded |= !m_after_fight;
    }

    if (m_step.what == OrreDo::TRAVEL && m_faded && !m_chose_place){
        if (says_one_of(seen.all, orre_map_places(m_game))){
            m_busy = true;
            if (m_not_chosen >= 2){
                if (!m_others){
                    return say(Action::HELP, "The program could not choose " + m_step.to + " on the map.");
                }
                //  The player chooses it.
                m_chose_place = true;
                forget_fade();
                m_last_busy = now;
                return press(OrrePress::NOTHING, 200);
            }
            return say(Action::MAP, m_step.to);
        }
        if (now - m_last_busy > MAP_LIMIT){
            //  Another room.
            forget_fade();
            m_last_busy = now;
            if (!m_others){
                return say(Action::HELP, "The map of Orre did not open.");
            }
        }
        if (screen == OrreScreen::NOTHING){
            return press(OrrePress::NOTHING, 300);
        }
    }
    if (m_step.what == OrreDo::BUY && !m_shopped && orre_says(seen.all, "BUY") && orre_says(seen.all, "SELL")){
        m_busy = true;
        return say(Action::SHOP);
    }

    if (m_step.what == OrreDo::SAVE && !m_saved){
        if (m_others && orre_saving(seen.look.text).is == OrreSaving::Is::DONE){
            //  The player did that too.
            m_saved = true;
        }else if (m_not_saved >= 2){
            if (!m_others){
                return say(Action::HELP, "The game could not be saved: " + m_not_saved_why + ".");
            }
        }else if (
            m_game == OrreGame::COLOSSEUM &&
            (orre_menu_with_save(seen.all) || orre_saving(seen.look.text).step.press == OrrePress::A)
        ){
            m_busy = true;
            m_last_busy = now;
            return say(Action::SAVE);
        }
    }

    if (screen != OrreScreen::NOTHING && !m_scenery.contains(OCR::normalize_utf32(seen.look.text))){
        return read(seen, now);
    }
    m_last_text.clear();
    m_waited = 0;
    m_same_text = 0;
    return quiet(seen, now);
}

OrreStoryTask::Next OrreStoryTask::first_menu(const std::string& all, WallClock now){
    if (m_others || m_new_game){
        return say(Action::WALK);
    }
    const bool story_mode = orre_says(all, "STORY MODE");
    const bool new_game = orre_says(all, "NEW GAME");
    if (!story_mode && !new_game){
        return say(Action::WALK);
    }
    m_busy = true;
    m_last_busy = now;
    if (m_not_chosen >= 3){
        return say(Action::HELP, "The program could not choose NEW GAME.");
    }
    if (new_game){
        return say(Action::CHOOSE, "NEW GAME");
    }
    return say(Action::CHOOSE, "STORY MODE");
}

void OrreStoryTask::take_as_scenery(const std::string& text){
    m_scenery.insert(OCR::normalize_utf32(text));
    m_text = m_text_before;
    m_arrived = m_arrived_before;
}

OrreStoryTask::Next OrreStoryTask::read(const Seen& seen, WallClock now){
    const std::string& text = seen.look.text;
    const bool letters = orre_is_short(text);
    m_busy = true;
    m_last_busy = now;
    if (m_last_text.empty()){
        m_text_before = m_text;
        m_arrived_before = m_arrived;
    }
    if (!letters){
        m_text = true;
        m_arrived |= m_faded;
    }
    m_menu = false;
    m_menu_tries = 0;
    m_evolving = orre_screen(text) == OrreScreen::EVOLVING;
    m_words |= says_one_of(text, m_step.words);
    if (m_step.what == OrreDo::NEW_GAME && !orre_says(text, "PRESS START") && !orre_says(text, "NEW GAME")){
        //  The film or the first words: the menu is behind us. (The title has no
        //  text that this reads, only its name.)
        m_new_game |= orre_is_question(text) || OCR::normalize_utf32(text).size() > 30;
    }
    const OrreScreen screen = orre_screen(text);
    if (m_others){
        //  (He can also let a text wait.)
        m_same_text = text == m_last_text ? m_same_text + 1 : 0;
        m_last_text = text;
        if (screen == OrreScreen::OTHER_TEXT && m_same_text > (letters ? LETTERS_STAY : 2 * TEXT_STAYS)){
            take_as_scenery(text);
        }
        return press(OrrePress::NOTHING, 250);
    }
    if (screen == OrreScreen::EVOLVING){
        return press(OrrePress::NOTHING, 1000);
    }

    //  A text that is still being written is another one at every look.
    const bool same = text == m_last_text;
    m_last_text = text;
    if (!same && m_waited < 3){
        m_waited++;
        m_same_text = 0;
        return press(OrrePress::NOTHING, 250);
    }
    m_waited = 0;
    m_same_text++;
    if (letters && m_same_text > LETTERS_STAY && screen == OrreScreen::OTHER_TEXT){
        take_as_scenery(text);
        return press(OrrePress::NOTHING, 0);
    }
    if (m_same_text > TEXT_STAYS){
        if (screen == OrreScreen::OTHER_TEXT){
            take_as_scenery(text);
        }
        return say(Action::HELP, "The game does not go on. It says: " + in_one_line(text));
    }

    int times = 0;
    if (orre_is_question(text)){
        int& asked = m_questions[letters_of_question(text)];
        asked += m_same_text == 1;
        times = asked;
        if (times > QUESTION_STAYS){
            return say(Action::HELP, "The game keeps asking the same: " + in_one_line(text));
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
    return answer(text, times);
}

OrreStoryTask::Next OrreStoryTask::answer(const std::string& text, int times){
    const bool question = orre_is_question(text);
    if (m_not_chosen < 3){
        for (const auto& [about, line] : m_step.answers){
            if (orre_says(text, about) && (question || orre_says(text, line))){
                return say(Action::CHOOSE, line);
            }
        }
    }
    if (question){
        if (orre_never_yes(text)){
            return press(OrrePress::B, 800);
        }
        //  YES is the first one, and it goes on with the story. One that comes back
        //  after it wants a no.
        return press(times >= 3 || m_same_text % 8 == 0 ? OrrePress::B : OrrePress::A, 800);
    }
    //  B goes on with a text as A does, and does not begin a new one after the last
    //  one. A text that stays gets an A.
    return press(m_same_text % 4 == 0 ? OrrePress::A : OrrePress::B, 600);
}

OrreStoryTask::Next OrreStoryTask::quiet(const Seen& seen, WallClock now){
    const WallClock::duration silence = now - m_last_busy;
    if (m_evolving && silence < EVOLVING_LIMIT){
        m_busy = true;
        return press(OrrePress::NOTHING, 500);
    }

    const bool room = m_step.what == OrreDo::GO || m_step.what == OrreDo::TRAVEL;
    const WallClock::duration enough =
        !room || m_after_fight ? WallClock::duration(DONE_QUIET) :
        m_text ? WallClock::duration(TALK_ROOM_QUIET) :
        WallClock::duration(ROOM_QUIET);
    if (everything_happened() && silence >= enough){
        if (m_step.what == OrreDo::STEP_ON && !m_menu && !m_signal && m_menu_tries < 3){
            //  It can go on without a text for a while.
            return m_menu_tries == 0 || now - m_last_menu_try >= MENU_AGAIN
                ? say(Action::TRY_MENU)
                : press(OrrePress::NOTHING, 300);
        }
        return finish(Action::DONE);
    }
    if (silence >= DONE_QUIET){
        //  The dark after a battle is behind us.
        m_after_fight = false;
    }

    if (m_others){
        if (m_signal){
            return sign(silence, now);
        }
        const WallClock last = std::max({m_begin, m_last_busy, m_last_played});
        if (now - last > (m_step.optional ? OPTIONAL_LIMIT : PLAYER_LIMIT)){
            return finish(Action::STUCK, "Nobody helped.");
        }
        return press(OrrePress::NOTHING, 200);
    }

    if (m_step.what == OrreDo::WATCH || m_step.what == OrreDo::NEW_GAME){
        if (now - m_begin > SCENE_LIMIT){
            return say(Action::HELP, "The scene does not end.");
        }
        if (silence >= MENU_QUIET && now - m_last_menu_try >= MENU_AGAIN){
            //  (It also goes on with a film and with the title.)
            if (m_step.what == OrreDo::NEW_GAME && !m_new_game){
                m_last_menu_try = now;
                return press(OrrePress::A, 900);
            }
            if (m_step.what == OrreDo::WATCH && !m_step.to.empty() && !m_faded && now - m_begin < 30s){
                return press(OrrePress::NOTHING, 300);
            }
            return say(Action::TRY_MENU);
        }
        return press(OrrePress::NOTHING, 300);
    }

    if (everything_happened()){
        return press(OrrePress::NOTHING, 200);
    }
    if (m_step.what == OrreDo::BATTLE && m_step.comes && !m_text && now - m_begin < COMES_QUIET){
        return press(OrrePress::NOTHING, 300);
    }
    const bool scene = m_text || m_faded;
    if (silence < (scene ? WallClock::duration(SCENE_QUIET) : WallClock::duration(WALK_QUIET))){
        return press(OrrePress::NOTHING, 200);
    }
    //  What was said was about something else.
    m_text = false;
    forget_fade();
    if (m_step.what == OrreDo::SAVE && m_game == OrreGame::XD){
        return say(Action::SAVE);
    }
    return say(Action::WALK);
}

OrreStoryTask::Next OrreStoryTask::sign(WallClock::duration silence, WallClock now){
    m_busy = true;
    if (
        silence < SIGN_QUIET || (now - m_last_letters < SIGN_QUIET && silence < SIGN_LIMIT) ||
        (m_signal_tries > 0 && now - m_last_menu_try < MENU_AGAIN)
    ){
        return press(OrrePress::NOTHING, 200);
    }
    if (m_step.what == OrreDo::SAVE && m_not_saved < 2){
        //  Nothing is saved because somebody says so. (When the program cannot do
        //  it, he did it.)
        m_signal = false;
        if (m_game == OrreGame::XD){
            return say(Action::SAVE);
        }
        m_remarks.emplace_back("The game is not saved yet: that is done at the PC.");
        return press(OrrePress::NOTHING, 200);
    }
    return say(Action::TRY_MENU);
}



//
//  Tests
//

namespace{

//  A game that is a list of things that happen, one after the other. Each goes
//  on when the right thing is done.
struct MadeUpScene{
    enum class What{
        FIELD,          //  Until somebody walked "count" times.
        QUIET,          //  Nothing, for "ms".
        NOBODY_WALKS,   //  The same, but nobody may walk.
        DARK,           //  For "ms".
        TEXT,           //  Until A or B.
        QUESTION,       //  Until "press"; the other button brings it back.
        CHOICE,         //  Until the line "wanted" is chosen.
        BATTLE,         //  Two turns, and then "wanted".
        MAP,            //  Until "wanted" is chosen.
        SHOP,
        SAVE,           //  The menu of a PC, or in the field: until it is saved.
        MENU,           //  The player opened the menu of the game, for "ms".
        BAG,            //  And something in it that has no text box.
    };
    What what = What::FIELD;
    std::string text;
    std::string wanted;
    OrrePress press = OrrePress::A;
    int count = 1;
    int ms = 0;
};

class MadeUpStoryGame{
public:
    using What = MadeUpScene::What;
    using Action = OrreStoryTask::Action;

    explicit MadeUpStoryGame(std::vector<MadeUpScene> scenes)
        : m_scenes(std::move(scenes))
        , m_now(WallClock(1000s))
        , m_scene_since(m_now)
    {}

    //  How the step ended, and what was wrong.
    std::string play(const OrreStoryStep& step, OrreGame game, Action wanted, bool others = false){
        OrreStoryTask task(step, game, split_words("Psychic"), m_now);
        task.battles_before(m_trainers_before);
        if (others){
            task.others_play(m_now);
        }
        for (int looks = 0; looks < 12000; looks++){
            if (std::exchange(m_was_dark, false)){
                task.went_dark(m_now);
            }
            OrreStoryTask::Seen seen;
            show(seen, task);
            pass(250ms);
            const OrreStoryTask::Next next = task.next(seen, m_now);
            for (std::string& remark : task.remarks()){
                m_remarks += remark + "\n";
            }
            switch (next.action){
            case Action::PRESS:
                press(next.step.press);
                pass(Milliseconds(next.step.wait_ms));
                break;
            case Action::WALK:
                m_walks++;
                if (!done() && scene().what == What::FIELD && --scene().count <= 0){
                    go_on();
                }else if (!done() && scene().what != What::FIELD && scene().what != What::QUIET){
                    return "it walks in the middle of something";
                }
                pass(1500ms);
                break;
            case Action::CHOOSE:
                if (done() || (scene().what != What::CHOICE && scene().what != What::QUESTION)){
                    return "it chooses " + next.words + " where nothing is asked";
                }
                if (scene().wanted != next.words){
                    return "it chooses " + next.words;
                }
                go_on();
                pass(1500ms);
                task.chose(true, m_now);
                break;
            case Action::MAP:
                if (done() || scene().what != What::MAP || scene().wanted != next.words){
                    return "it goes to " + next.words + " on the map";
                }
                go_on();
                pass(1500ms);
                task.chose(true, m_now);
                break;
            case Action::SHOP:
                if (done() || scene().what != What::SHOP){
                    return "it buys where no shop is";
                }
                go_on();
                pass(5s);
                task.shopped("", m_now);
                break;
            case Action::THROW:
                m_throws++;
                m_battle_turn++;
                pass(4s);
                task.thrown(true, m_now);
                break;
            case Action::SAVE:
                if (done() || scene().what != What::SAVE){
                    return "it saves where it cannot";
                }
                pass(5s);
                if (scene().wanted.empty()){
                    go_on();
                    task.saved("", m_now);
                }else{
                    task.saved(scene().wanted, m_now);
                }
                break;
            case Action::TRY_MENU:
                m_menus++;
                pass(2s);
                if (!done() && scene().what == What::BAG){
                    return "it opens the menu while the player is busy";
                }
                task.menu_opened(done() || scene().what == What::FIELD, m_now);
                break;
            case Action::HELP:
            case Action::DONE:
            case Action::LOST:
            case Action::STUCK:
                if (next.action != wanted){
                    return "it ends with " + std::to_string((int)next.action) + ": " + next.words;
                }
                if (next.action == Action::DONE && !done() && !(m_walks_on && m_at + 1 == m_scenes.size())){
                    return "it says that it is done, and " + std::to_string(m_scenes.size() - m_at) + " things are left";
                }
                return "";
            }
        }
        return "it does not end";
    }

    int m_walks = 0;
    //  The last scene is only the room after it.
    bool m_walks_on = false;
    std::vector<std::string> m_trainers_before;
    int m_menus = 0;
    int m_throws = 0;
    std::string m_remarks;

private:
    bool done() const{ return m_at >= m_scenes.size(); }
    MadeUpScene& scene(){ return m_scenes[m_at]; }
    void go_on(){
        m_at++;
        m_scene_since = m_now;
        m_battle_turn = 0;
    }
    //  Somebody watches all the time if it is dark.
    void pass(Milliseconds time){
        for (Milliseconds c = 0ms; c < time; c += 50ms){
            m_now += 50ms;
            m_was_dark |= !done() && scene().what == What::DARK;
            while (!done() && scene().ms > 0 && m_now - m_scene_since >= Milliseconds(scene().ms)){
                go_on();
            }
        }
    }
    void show(OrreStoryTask::Seen& seen, const OrreStoryTask& task){
        if (done()){
            return;
        }
        const MadeUpScene& now = scene();
        switch (now.what){
        case What::FIELD:
        case What::QUIET:
        case What::NOBODY_WALKS:
            seen.look.text = now.text;
            break;
        case What::DARK:
            seen.dark = true;
            break;
        case What::TEXT:
        case What::QUESTION:
        case What::CHOICE:
            seen.look.text = m_now < m_hidden_until ? "" : now.text;
            break;
        case What::MAP:
            seen.all = now.text;
            break;
        case What::SHOP:
            seen.all = "BUY\nSELL\nEXIT";
            break;
        case What::SAVE:
            seen.all = now.text;
            break;
        case What::MENU:
            seen.all = "POKEMON\nITEMS\nP*DA\nEXIT";
            break;
        case What::BAG:
            seen.all = "POTION 3\nSUPER POTION 2\nFULL HEAL 1\nCANCEL";
            break;
        case What::BATTLE:
            if (m_battle_turn == 0 && m_now - m_scene_since < 2s){
                seen.look.text = now.text;
            }else if (m_battle_turn < 4){
                seen.look.text = "ESPEON\nFIGHT ITEM\nPOKEMON CALL";
                seen.look.chosen = m_mark;
                seen.above = now.press == OrrePress::B ? "MAKUHITA" : "";
            }else{
                seen.look.text = now.wanted;
            }
            break;
        }
        if (!task.reads_all()){
            seen.all.clear();
        }else if (seen.all.empty()){
            seen.all = seen.look.text;
        }
        if (!task.reads_above()){
            seen.above.clear();
        }
    }
    void press(OrrePress button){
        if (done()){
            return;
        }
        MadeUpScene& now = scene();
        switch (now.what){
        case What::TEXT:
            if (button == OrrePress::A || button == OrrePress::B){
                go_on();
            }
            break;
        case What::QUESTION:
            if (button == now.press){
                go_on();
            }else if (button != OrrePress::NOTHING){
                m_hidden_until = m_now + 1s;
            }
            break;
        case What::BATTLE:
            if (m_battle_turn >= 4){
                if (button == OrrePress::A || button == OrrePress::B){
                    go_on();
                }
                break;
            }
            m_mark =
                button == OrrePress::RIGHT ? m_mark | 1 : button == OrrePress::LEFT ? m_mark & 2 :
                button == OrrePress::DOWN ? m_mark | 2 : button == OrrePress::UP ? m_mark & 1 : m_mark;
            if (button == OrrePress::A){
                //  (The time that a turn takes.)
                m_battle_turn++;
                m_mark = 0;
                m_now += 8s;
            }
            break;
        default:
            break;
        }
    }

    std::vector<MadeUpScene> m_scenes;
    size_t m_at = 0;
    WallClock m_now;
    WallClock m_scene_since;
    WallClock m_hidden_until;
    bool m_was_dark = false;
    int m_battle_turn = 0;
    int m_mark = 0;
};

class Test_PokemonOrre_StoryTask : public UnitTest{
public:
    Test_PokemonOrre_StoryTask()
        : UnitTest("AIPlaysAll::PokemonOrre - every kind of step of the story")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using namespace OrreStorySpec;
        using What = MadeUpScene::What;
        using Action = OrreStoryTask::Action;
        const MadeUpScene walk{What::FIELD, "", "", OrrePress::A, 3};
        const MadeUpScene dark{What::DARK, "", "", OrrePress::A, 1, 1200};
        const MadeUpScene pause{What::QUIET, "", "", OrrePress::A, 1, 1500};
        const MadeUpScene text{What::TEXT, "Welcome to our town.\nIt has a fountain."};
        const MadeUpScene right_text{What::TEXT, "The MAYOR is upstairs."};
        const MadeUpScene won{What::BATTLE, "HUNTER KOSS would like\nto battle!", "HUNTER KOSS was\ndefeated!"};
        const MadeUpScene lost{What::BATTLE, "HUNTER KOSS would like\nto battle!", "KEV has no more\nusable POKEMON!"};
        const MadeUpScene menu{What::MENU, "", "", OrrePress::A, 1, 3000};

        std::string failures;
        auto check = [&](
            const char* what, const OrreStoryStep& step, std::vector<MadeUpScene> scenes, Action wanted = Action::DONE,
            bool others = false, const std::string& remark = "", OrreGame game = OrreGame::COLOSSEUM, bool walks_on = false
        ){
            MadeUpStoryGame made_up(std::move(scenes));
            made_up.m_walks_on = walks_on;
            const std::string problem = made_up.play(step, game, wanted, others);
            if (!problem.empty()){
                failures += std::string(what) + ": " + problem + "\n";
            }
            if (!remark.empty() && made_up.m_remarks.find(remark) == std::string::npos){
                failures += std::string(what) + ": it does not say \"" + remark + "\" but \"" + made_up.m_remarks + "\"\n";
            }
            return made_up;
        };

        const OrreStoryStep out = go("M1_pc_1F", "M1_out", "Out.");
        check("through a door", out, {walk, dark});
        check("a talk on the way", out, {walk, text, text, walk, dark});
        check("a battle on the way", out, {walk, right_text, dark, {What::QUIET, "", "", OrrePress::A, 1, 4000}, won, text, dark, pause, walk, dark});
        check("a lost battle on the way", out, {walk, dark, lost}, Action::LOST);
        //  Somebody who waits behind the door: that battle is of the next step.
        auto leaves_the_battle = [&](const char* what, const OrreStoryStep& step, std::vector<MadeUpScene> scenes){
            scenes.emplace_back(won);
            MadeUpStoryGame made_up(std::move(scenes));
            const std::string problem = made_up.play(step, OrreGame::COLOSSEUM, Action::DONE);
            if (problem != "it says that it is done, and 1 things are left"){
                failures += std::string(what) + ": the battle after it is not left to the next step: " + problem + "\n";
            }
        };
        leaves_the_battle("a battle behind the door", out, {walk, dark, text, dark});
        leaves_the_battle("a battle in a scene", watch("M1_out", "A scene", "Read.", {.words = {"LUGIA"}}), {text, text, dark});
        leaves_the_battle("a battle after a talk", talk("M1_out", "KOSS", "Koss", "There."), {walk, text});
        leaves_the_battle("a battle after a battle", battle("S1_out", "KOSS", "Koss", "By the door."), {walk, text, won, text, dark, text});
        check("a talk about battles in a scene", watch("M1_out", "A scene", "Read."), {
            text, {What::TEXT, "My son wants to battle\nall day long."}, {What::QUIET, "", "", OrrePress::A, 1, 9000}, text
        });
        check("a Pokemon evolves", out, {
            walk, {What::TEXT, "What?\nEEVEE is evolving!", "", OrrePress::A, 1, 3000}, {What::NOBODY_WALKS, "", "", OrrePress::A, 1, 15000},
            text, walk, dark
        });
        //  A few letters that are only something in the room.
        const MadeUpScene scenery{What::FIELD, "I \xE2\x85\xA1", "", OrrePress::A, 3};
        check("letters in the scenery", out, {scenery, dark});
        const MadeUpStoryGame no_talk = check("letters are no talk", talk("M1_out", "KOSS", "Koss", "There."), {scenery, text});
        if (no_talk.m_walks < 3){
            failures += "letters in the scenery count as a talk\n";
        }
        MadeUpScene sign = scenery;
        sign.text = "POKEMON CENTER";
        check("a sign in the scenery", out, {sign, dark}, Action::HELP);
        sign.what = What::QUIET;
        sign.ms = 90000;
        check("a sign, and the player walks", out, {sign, dark}, Action::DONE, true);
        check("a battle in front of the letters", battle("S1_out", "KOSS", "Koss", "There."), {
            walk, won, {What::FIELD, scenery.text, "", OrrePress::A, 100}
        }, Action::DONE, false, "", OrreGame::COLOSSEUM, true);
        //  After a lost battle: the trainer before this one fights again too.
        auto second_trainer = [&](const char* what, std::vector<MadeUpScene> scenes, std::vector<std::string> before, bool snags){
            MadeUpStoryGame made_up(std::move(scenes));
            made_up.m_trainers_before = std::move(before);
            OrreStoryStep step = battle("S1_out", "BOB", "Bob", "He comes.", {.comes = true});
            if (snags){
                step.snag = {"MAKUHITA"};
            }
            const std::string problem = made_up.play(step, OrreGame::COLOSSEUM, Action::DONE);
            const bool told = made_up.m_remarks.find("That was the battle before this one.") != std::string::npos;
            if (!problem.empty() || !told || made_up.m_remarks.find("not snagged: the battle is over") != std::string::npos){
                failures += std::string(what) + ": " + problem + "; " + made_up.m_remarks + "\n";
            }
        };
        const MadeUpScene bob{What::BATTLE, "BOB would like\nto battle!", "KEV defeated BOB!"};
        const MadeUpScene bobs_shadow{What::BATTLE, bob.text, bob.wanted, OrrePress::B};
        second_trainer("the trainer before him", {won, text, walk, bob}, {"KOSS"}, false);
        second_trainer("the trainer before him, and he right after that", {won, bob}, {"KOSS"}, false);
        second_trainer("the trainer before him, whose name is not read", {
            {What::BATTLE, "", "KEV defeated a HUNTER!"}, bob
        }, {}, false);
        second_trainer("the trainer before him, and a Shadow Pokemon", {won, bobs_shadow}, {"KOSS"}, true);
        check("the title", out, {walk, {What::CHOICE, "CONTINUE\nNEW GAME\nOPTIONS", "x"}}, Action::STUCK);

        const OrreStoryStep mayor = talk("M1_houseA_1F", "MAYOR", "The mayor", "Upstairs.", {.words = {"MAYOR"}});
        check("a talk", mayor, {walk, text, right_text, text});
        check("a talk with a pause in it", mayor, {walk, right_text, pause, text, pause, right_text});
        check("somebody else first", mayor, {walk, text, walk, right_text});
        check("a question", mayor, {walk, {What::QUESTION, "Are you the MAYOR?\nYES\nNO"}, text});
        check("a question that wants a no", mayor, {
            walk, {What::QUESTION, "Shall the MAYOR tell it again?\nYES\nNO", "", OrrePress::B}, text
        });
        OrreStoryStep floors = go("M4_out", "M4_enter_1F", "The lift.", {.answers = {{"DISK", "F-DISK"}, {"MAYOR", "NO"}}});
        check("a line to choose", floors, {
            walk, {What::CHOICE, "Which DISK?\nU-DISK\nF-DISK", "F-DISK"}, {What::QUESTION, "The MAYOR?\nYES\nNO", "NO", OrrePress::B}, dark
        });
        check("a text that stays", mayor, {walk, {What::CHOICE, "It is stuck.", "x"}}, Action::HELP);

        const OrreStoryStep koss = battle("S1_out", "KOSS", "Koss", "By the door.");
        check("a battle", koss, {walk, text, won, text, dark, text}, Action::DONE, false, "The battle is won.");
        check("a lost battle", koss, {walk, text, lost}, Action::LOST);
        OrreStoryStep may_lose = koss;
        may_lose.may_lose = true;
        check("a battle that may be lost", may_lose, {walk, lost, text}, Action::DONE, false, "the story goes on");
        OrreStoryStep comes = koss;
        comes.comes = true;
        const MadeUpStoryGame waited = check("he comes by himself", comes, {{What::QUIET, "", "", OrrePress::A, 1, 5000}, text, won});
        if (waited.m_walks > 0){
            failures += "it walks away from who comes by himself\n";
        }
        check("he does not come", comes, {walk, won});
        OrreStoryStep snag = koss;
        snag.snag = {"MAKUHITA"};
        MadeUpScene shadow = won;
        shadow.press = OrrePress::B;
        const MadeUpStoryGame threw = check("a Shadow Pokemon", snag, {walk, shadow});
        if (threw.m_throws == 0){
            failures += "no ball is thrown at a Shadow Pokemon\n";
        }

        const OrreStoryStep town = travel("S1_out", "PHENAC CITY", "Leave.");
        const MadeUpScene map{What::MAP, "OUTSKIRT STAND", "PHENAC CITY"};
        check("over the map", town, {walk, dark, pause, map, pause, dark});
        check("another room and no map", town, {walk, dark}, Action::HELP);

        check("buying", buy("M1_shop_1F", "CLERK", "Balls", "There.", {{"GREAT BALL", 5}}), {walk, text, {What::SHOP}, text});

        const OrreStoryStep keep = save("M1_pc_1F", "At the PC.");
        const MadeUpScene pc{What::SAVE, "ITEMS\nPOKEMON STORAGE\nSAVE\nEXIT"};
        const MadeUpScene bad_pc{What::SAVE, pc.text, "the Memory Card is full"};
        auto bad_pc_for = [&](int ms){
            MadeUpScene ret = bad_pc;
            ret.ms = ms;
            return ret;
        };
        check("saving at a PC", keep, {walk, text, pc});
        check("saving at a PC that does not work", keep, {walk, text, bad_pc}, Action::HELP, false, "is full");
        check("saving with the menu", keep, {{What::SAVE}}, Action::DONE, false, "", OrreGame::XD);
        check("the player saves", keep, {
            {What::QUIET, "", "", OrrePress::A, 1, 20000}, {What::TEXT, "The game was saved.", "", OrrePress::A, 1, 2000}
        }, Action::DONE, true);

        const MadeUpStoryGame scene = check("a scene", watch("M1_out", "A scene", "Read."), {text, {What::QUIET, "", "", OrrePress::A, 1, 9000}, text, dark, text});
        if (scene.m_walks > 0){
            failures += "it walks in a scene\n";
        }
        check("a scene without the right words", watch("M1_out", "A scene", "Read.", {.words = {"LUGIA"}}), {text}, Action::DONE, false, "right words");
        check("something begins", step_on("M1_out", "A scene", "On."), {
            walk, text, {What::NOBODY_WALKS, "", "", OrrePress::A, 1, 9000}, dark, text
        });
        check("something without a menu after it", step_on("M1_out", "A scene", "On."), {walk, text, {What::NOBODY_WALKS, "", "", OrrePress::A, 1, 23000}});

        check("a new game", new_game("New game", "Begin."), {
            {What::QUIET, "", "", OrrePress::A, 1, 9000}, {What::CHOICE, "STORY MODE\nBATTLE MODE\nOPTIONS", "STORY MODE"},
            {What::CHOICE, "NEW GAME\nOPTIONS", "NEW GAME"}, dark, {What::QUIET, "", "", OrrePress::A, 1, 60000},
            {What::TEXT, "This is a long text in the middle of the film of the game."}, won,
            {What::QUESTION, "Is this name OK?\nYES\nNO"}, dark, text,
        });

        //  Somebody else plays.
        check("the player walks", out, {walk, text}, Action::STUCK, true);
        const MadeUpScene closes{What::TEXT, "Welcome.", "", OrrePress::A, 1, 3000};
        const MadeUpScene waits{What::QUIET, "", "", OrrePress::A, 1, 20000};
        check("the player goes through the door", out, {waits, closes, waits, dark}, Action::DONE, true);
        check("the player talks", mayor, {waits, {What::TEXT, "The MAYOR.", "", OrrePress::A, 1, 2000}}, Action::DONE, true);
        check("the player battles", koss, {waits, closes, won}, Action::DONE, true);
        check("the player travels", town, {waits, dark, map, pause, dark}, Action::DONE, true);
        check("the player goes to the shop", buy("M1_shop_1F", "CLERK", "Balls", "There.", {{"GREAT BALL", 5}}), {
            waits, closes, {What::SHOP}, closes
        }, Action::DONE, true);
        check("the player goes to the PC", keep, {waits, closes, pc}, Action::DONE, true);
        check("the player did it", by_hand("M1_out", "A stone", "Use it."), {waits, closes, waits, menu}, Action::DONE, true, "menu");
        check("the player says so", mayor, {waits, menu}, Action::DONE, true, "menu");
        check("the player uses something", by_hand("M1_out", "A stone", "Use it."), {
            waits, menu, {What::BAG, "", "", OrrePress::A, 1, 6000}, {What::TEXT, "What?\nEEVEE is evolving!", "", OrrePress::A, 1, 2000},
            {What::NOBODY_WALKS, "", "", OrrePress::A, 1, 15000}, closes, menu
        }, Action::DONE, true, "menu");
        check("the player says that it is saved", keep, {waits, menu, waits, closes, pc}, Action::DONE, true, "not saved yet");
        check("the player lets the program save", keep, {
            waits, {What::MENU, "", "", OrrePress::A, 1, 3000}, {What::SAVE}
        }, Action::DONE, true, "", OrreGame::XD);
        check("the player saves what the program cannot", keep, {
            waits, closes, bad_pc_for(20000), waits, menu
        }, Action::DONE, true, "is full");

        for (const auto& [all, is_menu] : {
            std::pair<const char*, bool>
            {"POK\xC3\xA9MON\nP*DA\nITEMS\nEXIT", true},
            {"POK\xC3\xA9MON\nITEMS\nP\xE2\x98\x85" "DA\nSAVE\nOPTIONS", true},
            {"WALREIN\nFIGHT ITEM\nPOK\xC3\xA9MON CALL\nSAVE EXIT", false},
            {"ITEMS\nPOKEMON STORAGE\nSAVE\nEXIT", false},
            {"BUY\nSELL\nEXIT\nPOKEMON ITEMS", false},
            {"Save your POKEMON at the exit.", false},
            {"", false},
        }){
            if (orre_field_menu(all) != is_menu){
                failures += std::string("the menu of the game: \"") + all + "\"\n";
            }
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace


void add_tests_PokemonOrreStoryTask(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_StoryTask>();
}



}
}
