/*  AutoStory - New Game
 *
 *  AIPlaysAll's own.
 *
 *  The choices of a new game: the language, the look and the name, "Ready!",
 *  and A on the enrollment form. The first cutscene starts after that.
 *
 */

#ifndef PokemonAutomation_PokemonSV_AutoStoryNewGame_H
#define PokemonAutomation_PokemonSV_AutoStoryNewGame_H

#include <stddef.h>
#include <optional>
#include <string>
#include "CommonFramework/Language.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_NewGameScreens.h"

namespace PokemonAutomation{
    class UnitTestDatabase;
namespace NintendoSwitch{
    class ConsoleHandle;
namespace PokemonSV{


struct NewGameChoices{
    Language language = Language::None;
    size_t look = 0;        //  0 to 3 are the top row of the portraits, 4 to 7 the bottom row.
    std::string name;
};

//  Why the game or the program can't take these choices. Nothing if they are fine.
std::optional<std::string> new_game_choices_problem(const NewGameChoices& choices);

//  What one try learns for the next.
struct NewGameProgress{
    //  The keyboard to type the name on. Changed when the name turns out to be
    //  typed on another one: that try fails, and the next one is right.
    NameKeys keys = NameKeys::QWERTY;
    //  The user made the first choices by hand. Another try would make others.
    bool started_by_hand = false;
    //  The game was opened again by restart_new_game(), so one of the screens has to show.
    bool restarted = false;
};

//  Makes the choices, from the screen that shows: from the title or the list of
//  languages on, or only the ones that are left. Ends with A on the enrollment form.
//  Presses nothing if none of these screens shows within 15 seconds: then the
//  cutscene is taken to be running already.
void play_new_game_screens(
    ConsoleHandle& console, ProControllerContext& context,
    const NewGameChoices& choices, NewGameProgress& progress
);

//  Closes the game and opens it again. Without a save it starts with the list of languages.
void restart_new_game(ConsoleHandle& console, ProControllerContext& context);


void add_tests_AutoStoryNewGame(UnitTestDatabase& database);


}
}
}
#endif
