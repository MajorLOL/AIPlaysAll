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
    //  known.
    StoryResult walk(
        const Route& route, WalkEnd end,
        std::optional<double> degrees = std::nullopt,
        const Route* next = nullptr
    );
    //  Goes along with everything that comes, until the player stands at the
    //  start of "next". "catches": a wild Pokemon on the way is to be caught.
    StoryResult scene(const Route& next, bool catches = false);
    //  See StepType::CATCH.
    StoryResult catch_wild(const Route& grass, const std::vector<std::string>& slugs, size_t count);
    //  The player stands inside the door of a Pokemon Center. Until the party is
    //  healed and the player stands at the start of "outside", before the door.
    StoryResult heal(const Route& outside);

    //  The game has just been started, by a user without a save of it. Until the
    //  player stands at the start of "bedroom".
    StoryResult new_game(const StoryNewGame& choices, const Route& bedroom);
    //  The player stands in the world.
    StoryResult set_options();
    StoryResult save();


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
    void start_turn(const StoryLook& look);
    void choose_move(const StoryLook& look);
    void learn_move(const StoryLook& look);
    void leave_page(const StoryLook& look);
    void run_away(const StoryLook& look);
    //  The player stands in the world again.
    void in_the_world();

    //  Throws a ball at the wild Pokemon of the catch menu. Ends when something
    //  comes of it.
    StoryResult throw_ball(const StoryLook& look);

    //  After a door went dark: whether it led on.
    bool came_through(const Route& route, const Route* next);
    StoryResult talk(const Route& route, double degrees);
    //  Whether something comes on the screen after this A.
    bool somebody_answers();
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
    size_t m_learn_pages = 0;

    //  The way to throw that worked last.
    size_t m_throw_way = 0;
    bool m_throw_known = false;
    size_t m_throws = 0;            //  Without a catch.
    bool m_caught = false;          //  Experience for it came up.
};



}
}
}
#endif
