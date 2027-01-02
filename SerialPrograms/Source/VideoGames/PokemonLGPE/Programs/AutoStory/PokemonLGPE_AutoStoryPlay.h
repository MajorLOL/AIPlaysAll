/*  Pokemon LGPE AutoStory: plays the game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Walks the routes, and does what the screens on the way ask for: talks,
 *  questions, battles, wild Pokemon and new moves. It goes by what the screen
 *  shows, not by what it says, so it plays in every language of the game.
 *
 */

#ifndef PokemonAutomation_PokemonLGPE_AutoStoryPlay_H
#define PokemonAutomation_PokemonLGPE_AutoStoryPlay_H

#include <stddef.h>
#include <array>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "PokemonLGPE_AutoStoryBackend.h"
#include "PokemonLGPE_AutoStoryRoute.h"
#include "PokemonLGPE_AutoStoryScript.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{


//  The answers for a new game.
struct StoryNewGame{
    //  The row in the list of languages of the game, from 0 (English).
    size_t language = 0;
    std::string player;
    std::string rival;
};


class StoryPlayer{
public:
    explicit StoryPlayer(LgpeStoryBackend& backend);

    //  See WalkEnd. "degrees": the way to face or to push at the end; none: the
    //  way the walk goes. "next": where the player stands after it, if that is
    //  known. "exact": it has to end in the middle of the last tile.
    StoryResult walk(
        const Route& route, WalkEnd end,
        std::optional<double> degrees = std::nullopt,
        const Route* next = nullptr, bool exact = false
    );
    //  Goes along with everything that comes, until the player stands at the
    //  start of "next". "catches": a wild Pokemon on the way is to be caught.
    StoryResult scene(const Route& next, bool catches = false);
    //  See StepType::CATCH.
    StoryResult catch_wild(const Route& grass, const std::vector<std::string>& slugs, size_t count);
    //  See StepType::TRAIN.
    StoryResult train(const Route& place, size_t count);
    //  See StepType::KINDS.
    StoryResult catch_kinds(const Route& place, size_t count, bool for_a_while = false);
    //  What a move works best against, or what it is.
    enum class MoveKind{
        ELECTRIC,
        FIGHTING,
        AGAINST_GRASS,      //  Flying or Psychic.
    };
    //  See StepType::LESSON. "degrees": the way to the teacher. "wanted": the move
    //  to learn.
    StoryResult lesson(double degrees, MoveKind wanted = MoveKind::ELECTRIC);
    //  See StepType::LIFT. "next": the walk that starts on the floor of that row.
    StoryResult lift(const Route& next, double degrees, size_t row, bool from_end = false);
    //  See StepType::FLY. "town": its square on the map. "next": the walk that
    //  starts where the player lands.
    StoryResult fly(const StoryMapSquare& town, const Route& next);
    //  The player stands before the clerk of a Poke Mart, which is at "degrees".
    //  Buys one and "tens" times ten of what is in this row of the list, counted
    //  from its top, or as many as there is money for.
    StoryResult shop(double degrees, size_t row, size_t tens);
    //  See StepType::PUSH. "count": none where it goes on until a text comes.
    StoryResult push(int degrees, std::optional<size_t> count);
    //  The player stands inside the door of a Pokemon Center. Until the party is
    //  healed and the player stands at the start of "outside", before the door.
    StoryResult heal(const Route& outside);
    //  See StepType::ITEMS.
    StoryResult use_medicine();
    //  See StepType::THE_END.
    StoryResult the_end();

    //  The game has just been started, by a user without a save of it. Until the
    //  player stands at the start of "bedroom".
    StoryResult new_game(const StoryNewGame& choices, const Route& bedroom);
    //  The player stands in the world.
    StoryResult set_options();
    StoryResult save();

    //  The next battles start with such a move, if there is one.
    void starts_battles_with(MoveKind kind){ m_first_move = kind; }
    //  Somebody in the next scene wants to see a Pokemon of the party: any is fine.
    void shows_a_pokemon(bool yes){ m_shows_one = yes; m_page_presses = 0; }
    //  The next scene has the quiz of Blaine in it.
    void has_a_quiz(bool yes){ m_quiz = Quiz{.on = yes}; }
    //  The last save is loaded again: what was caught after it is gone.
    void loaded();
    //  The last scene failed after a battle: it was probably lost.
    bool lost_battle() const{ return m_lost_battle; }
    //  The story did not go on, for somebody who has caught too few kinds of
    //  Pokemon. catch_kinds() then wants two more than are known here.
    void too_few_kinds(){ m_too_few_kinds = true; }
    //  Somebody only lets a strong Pokemon pass, and did not.
    void too_weak(){ m_too_weak = true; }
    //  The training before this checkpoint helps.
    bool needs_training() const{ return m_lost_battle || m_too_few_kinds || m_too_weak; }
    bool needs_kinds() const{ return m_too_few_kinds; }


private:
    //  What the last battle showed about the moves.
    struct Battle{
        bool on = false;
        std::optional<double> hp;           //  Of the opponent, before the last move.
        std::optional<size_t> slot;         //  The move that was used last.
        std::optional<size_t> choice;       //  The move for this turn.
        size_t presses = 0;                 //  On "choice", without anything happening.
        //  How much of its HP each move took from this opponent. None: not tried.
        std::array<std::optional<double>, 4> took{};
        //  The best move against the opponent before.
        std::optional<size_t> best;
        std::array<bool, 4> empty{};        //  No PP.
        size_t next_pokemon = 0;
        //  Two against two: each turn has two menus, and then the HP of the
        //  opponents does not say which move took it.
        bool two = false;
        size_t turns = 0;
        size_t targets = 0;                 //  Presses on the opponents to choose from.
        double second_menu = -1e9;          //  The last press on the second menu.
        bool from_back = false;             //  The cursor of the second menu starts on BACK.
    };

    void tell(const std::string& line);
    //  The next picture, with what is new since the last one.
    StoryLook look();

    //  Does what the screen asks for. False: it asks for nothing.
    bool act(const StoryLook& look);
    //  Nothing is known for a while: A goes on with a page or a film that is not
    //  known here.
    void poke_when_quiet(const StoryLook& look);
    void answer(const StoryLook& look);
    void answer_quiz(const StoryLook& look);
    void start_turn(const StoryLook& look);
    void choose_move(const StoryLook& look);
    size_t move_for_two(const StoryLook& look, const std::vector<size_t>& order) const;
    void choose_target();
    void choose_lesson();
    void learn_move(const StoryLook& look);
    void leave_page(const StoryLook& look);
    void run_away(const StoryLook& look);
    //  The player stands in the world again.
    void in_the_world();

    //  CATCH, TRAIN and KINDS.
    enum class Catches{
        ALL,            //  It fails when it does not catch "count" of them.
        UP_TO,
        NEW_KINDS,      //  Up to "count", and only kinds that are not in m_kinds.
    };
    //  "patience": it is enough when nothing was caught for so long. 0: no such limit.
    StoryResult catch_some(
        const Route& grass, const std::vector<std::string>& slugs, size_t count, Catches what, double patience = 0
    );
    //  Throws a ball at the wild Pokemon of the catch menu. Ends when something
    //  comes of it.
    StoryResult throw_ball(const StoryLook& look);
    StoryResult swing_ball();

    //  After a door went dark: whether it led on.
    bool came_through(const Route& route, const Route* next);
    StoryResult talk(const Route& route, double degrees);
    //  Whether something comes on the screen after this A.
    bool somebody_answers();
    //  What is on the screen after an A: OTHER when nothing comes.
    StoryShows press_and_look();
    //  Not found again on the same spot: a step aside, where there is more to see.
    //  "way": the one that the player went last.
    void step_aside(double way, size_t times_lost);
    //  Whether the player stands at the start of this walk.
    bool at_start(const Route& route, const StoryLook& look) const;


private:
    LgpeStoryBackend& m_backend;

    //  Times are those of the pictures (StoryLook::at_ms).
    double m_now = 0;
    double m_busy = 0;              //  The last time something was known on the screen.
    double m_poked = -1e9;
    double m_poke_after = 3500;
    StoryShows m_shown = StoryShows::OTHER;
    double m_shown_since = 0;

    Battle m_battle;
    size_t m_answers = 0;           //  Questions in a row.
    double m_answered = -1e9;
    double m_gave_up_move = -1e9;
    double m_closed_keyboard = -1e9;
    double m_closed_page = -1e9;
    size_t m_page_presses = 0;      //  For the same page.
    size_t m_learn_pages = 0;
    MoveKind m_first_move = MoveKind::ELECTRIC;
    bool m_shows_one = false;
    bool m_lost_battle = false;
    //  How far along its place the last training ended: the walk after it begins
    //  with that place.
    std::optional<double> m_training_ended;
    struct Lesson{
        bool on = false;
        MoveKind wanted = MoveKind::ELECTRIC;
        size_t row = 0;                     //  The move to ask for.
        size_t presses = 0;
        bool refused = false;               //  It has another type.
        bool learnt = false;
    } m_lesson;

    struct Quiz{
        bool on = false;
        size_t question = 0;                //  From 1. 0: none came yet.
        size_t flicks = 0;                  //  For this one.
        double seen = -1e9;
    } m_quiz;

    //  The way to throw that worked last.
    size_t m_throw_way = 0;
    bool m_throw_known = false;
    size_t m_throws = 0;            //  Without a catch.
    size_t m_misses = 0;            //  One after the other.
    bool m_caught = false;          //  Experience for it came up.

    //  The kinds that were caught in this run, and those of them in the save.
    //  Without the partner.
    std::set<std::string> m_kinds;
    std::set<std::string> m_saved_kinds;
    bool m_too_few_kinds = false;
    bool m_too_weak = false;
};



}
}
}
#endif
