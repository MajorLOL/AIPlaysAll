/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: one step of the story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Plays one step of AIPlaysAll_PokemonOrreStory.h and knows when it is done:
 *
 *    - A way to another room is done when the screen went dark and is light again,
 *      and no battle began.
 *    - Something that is said or used is done when the right words were read and
 *      the game is quiet after it.
 *    - A battle is done when it is won. One that begins when a step has already
 *      happened, or in the middle of a scene, belongs to the next step.
 *    - A scene is done when the menu of the game opens again. So is something that
 *      begins by itself where somebody walks to.
 *    - What nobody can see is done when the player says so, by opening the menu of
 *      the game and closing it again.
 *
 *  It does not know how to walk. When nothing is on the screen and the step is
 *  not done it asks to walk on (WALK), and whoever does that decides where to:
 *  a way that is known, a search, an AI or the player.
 *
 *  It has no controller and no video, so a test can play a made-up game with it
 *  (add_tests_PokemonOrreStoryTask()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonOrreStoryTask_H
#define PokemonAutomation_AIPlaysAll_PokemonOrreStoryTask_H

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "AIPlaysAll_PokemonColosseumHunt.h"
#include "AIPlaysAll_PokemonOrreScreen.h"
#include "AIPlaysAll_PokemonOrreStory.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The menu of the field is open (X in Pokemon XD and in Colosseum): in all the
//  text of the screen.
bool orre_field_menu(const std::string& all);
//  A menu with SAVE in it: that of a PC in Colosseum.
bool orre_menu_with_save(const std::string& all);


class OrreStoryTask{
public:
    //  What the program read. "all" and "above" only when they are asked for.
    struct Seen{
        OrreLook look;
        bool dark = false;
        std::string all;
        std::string above;
    };
    enum class Action{
        PRESS,          //  "step"
        //  Nothing is on the screen, and it is not done: walk on.
        WALK,
        //  Choose the line "words", press A, and call chose().
        CHOOSE,
        //  The map of Orre is open: go to "words", and call chose().
        MAP,
        //  The shop is open: buy it, leave, and call shopped().
        SHOP,
        //  Throw a ball, and call thrown(). (second_target())
        THROW,
        //  Save the game, and call saved(): with the menu of the field in Pokemon
        //  XD, and in Colosseum at the PC, which is open now.
        SAVE,
        //  Can the player walk? Open the menu of the game, close it, and call
        //  menu_opened(). (Also when the player seems to say that it is done: he
        //  can have opened the menu for something else.)
        TRY_MENU,
        //  The program cannot do this: "words" says what is wrong. Somebody
        //  else goes on: call others_play().
        HELP,
        DONE,
        //  The battle is lost.
        LOST,
        //  It does not go on: "words" says why.
        STUCK,
    };
    struct Next{
        Action action = Action::PRESS;
        OrreStep step;
        std::string words;
    };

    OrreStoryTask(const OrreStoryStep& step, OrreGame game, std::vector<DqWords> favourites, WallClock now);
    ~OrreStoryTask();

    //  All the text of the screen is needed too, not only the text box.
    bool reads_all() const;
    //  In a battle with a menu, the names above it.
    bool reads_above() const;

    Next next(const Seen& seen, WallClock now);

    void chose(bool ok, WallClock now);
    void shopped(const std::string& problem, WallClock now);
    void thrown(bool ok, WallClock now);
    void saved(const std::string& problem, WallClock now);
    void menu_opened(bool opened, WallClock now);
    //  While he walked the screen went dark. (It can be light again at the next
    //  look.)
    void went_dark(WallClock now);
    //  From now on the player or an AI walks and presses the buttons. Only the
    //  battles are still played here.
    void others_play(WallClock now);
    //  They did something: they are still there.
    void others_played(WallClock now){ m_last_played = now; }
    //  The battles of these trainers come before this step, and were won before. After
    //  a lost battle they can come again.
    void battles_before(std::vector<std::string> trainers){ m_trainers_before = std::move(trainers); }
    //  Somebody says that it is done.
    void accept();

    bool in_battle() const{ return m_fight != nullptr; }
    //  There was a text, a battle or the dark at the last look: nobody walks then.
    bool busy() const{ return m_busy; }
    bool second_target() const;
    //  The Pokemon of the step that were snagged.
    const std::vector<std::string>& snagged() const{ return m_snagged; }

    //  What there is to tell since the last time.
    std::vector<std::string> remarks(){ return std::exchange(m_remarks, {}); }

private:
    struct Fight;

    static Next press(OrrePress button, uint32_t wait_ms);
    static Next say(Action action, std::string words = "");
    Next finish(Action action, std::string words = "");

    void begin_fight(WallClock now);
    Next fight(const Seen& seen, WallClock now);
    Next end_fight(OrreBattle::State state, WallClock now);
    Next read(const Seen& seen, WallClock now);
    //  This text stays whatever is done: it is something in the scenery.
    void take_as_scenery(const std::string& text);
    Next answer(const std::string& text, int times);
    Next quiet(const Seen& seen, WallClock now);
    Next sign(WallClock::duration silence, WallClock now);
    Next first_menu(const std::string& all, WallClock now);
    bool everything_happened() const;
    bool battle_is_of_next_step() const;
    void forget_fade();

    const OrreStoryStep m_step;
    const OrreGame m_game;
    const std::vector<DqWords> m_favourites;

    std::vector<std::string> m_trainers_before;
    std::unique_ptr<Fight> m_fight;
    std::optional<Next> m_end;

    bool m_others = false;
    //  The player opened the menu of the game.
    bool m_signal = false;
    int m_signal_tries = 0;
    bool m_busy = false;

    bool m_text = false;                //  Anything was said.
    bool m_words = false;               //  The right words were.
    bool m_won = false;
    bool m_dark = false;
    bool m_faded = false;               //  It was dark, and not because of a battle.
    bool m_arrived = false;             //  And after that somebody said something.
    bool m_after_fight = false;
    bool m_evolving = false;
    bool m_shopped = false;
    bool m_saved = false;
    bool m_chose_place = false;
    bool m_new_game = false;
    bool m_menu = false;                //  It opened, after everything else.

    WallClock m_begin;
    WallClock m_last_busy;
    WallClock m_last_menu_try;
    int m_menu_tries = 0;
    WallClock m_last_letters;           //  Anywhere on the screen.
    WallClock m_last_played;

    std::string m_last_text;
    int m_waited = 0;
    int m_same_text = 0;
    //  Before this text: was anything said?
    bool m_text_before = false;
    bool m_arrived_before = false;
    std::set<std::u32string> m_scenery;
    int m_not_chosen = 0;
    int m_not_saved = 0;
    std::string m_not_saved_why;
    std::map<std::string, int> m_questions;

    std::vector<std::string> m_snagged;
    std::vector<std::string> m_remarks;
};


void add_tests_PokemonOrreStoryTask(UnitTestDatabase& database);



}
}
#endif
