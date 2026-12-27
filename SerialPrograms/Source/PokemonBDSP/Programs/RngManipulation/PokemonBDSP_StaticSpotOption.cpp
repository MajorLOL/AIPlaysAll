/*  BDSP Static Spot Option
 *
 *  From: AIPlaysAll
 *
 */

#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP_StaticSpotOption.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


StaticSpotOption::StaticSpotOption()
    : GroupOption("Where You Meet It", LockMode::LOCK_WHILE_RUNNING)
    , ENTRANCE(
        "<b>From the save to the " + STRING_POKEMON + ":</b><br>"
        "Save where this works. Only people may be in sight there.",
        {
            {StaticEntrance::WalkUp,        "walk-up",      "Walk up until the screen fades"},
            {StaticEntrance::WalkDown,      "walk-down",    "Walk down until the screen fades"},
            {StaticEntrance::SameArea,      "same-area",    "Already in the same area"},
            {StaticEntrance::AzureFlute,    "azure-flute",  "Walk up, play the Azure Flute, walk up"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        StaticEntrance::WalkUp
    )
    , WALK_MILLISECONDS(
        "<b>Walk on for (milliseconds):</b><br>"
        "The " + STRING_POKEMON + " stops you, so too long is fine.",
        LockMode::LOCK_WHILE_RUNNING,
        5000, 0, 30000
    )
    , TOWARD_POKEMON(
        "<b>The " + STRING_POKEMON + " is then:</b>",
        {
            {DPAD_UP,       "up",       "Above you"},
            {DPAD_DOWN,     "down",     "Below you"},
            {DPAD_LEFT,     "left",     "Left of you"},
            {DPAD_RIGHT,    "right",    "Right of you"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        DPAD_UP
    )
    , PRESSES(
        "<b>A presses before the last one:</b><br>"
        "Count them once by hand. The last A press starts the battle, and that one is timed.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 0, 9
    )
    , HUMANOIDS(
        "<b>People next to the " + STRING_POKEMON + ":</b><br>"
        "Count yourself, and anyone just off screen.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 20
    )
    , DRAW_EYE_BOX(
        "Draw the eye box next to the " + STRING_POKEMON + " too:",
        "The first time you stand there, the program waits until you have drawn it."
    )
    , USE_EYE_BOX("Second Eye Box Ready")
    , EYE_BOX("Eye Box Next to the " + STRING_POKEMON)
{
    PA_ADD_OPTION(ENTRANCE);
    PA_ADD_OPTION(WALK_MILLISECONDS);
    PA_ADD_OPTION(TOWARD_POKEMON);
    PA_ADD_OPTION(PRESSES);
    PA_ADD_OPTION(HUMANOIDS);
    PA_ADD_OPTION(DRAW_EYE_BOX);
    PA_ADD_OPTION(USE_EYE_BOX);
    PA_ADD_OPTION(EYE_BOX);
}


void StaticSpotOption::show_for(const StaticSpot* spot){
    auto show = [](ConfigOption& option, bool visible){
        option.set_visibility(visible ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    };
    bool own = spot != nullptr && !spot->slate();
    bool own_walk = own && spot->blinks;
    bool draw = spot != nullptr && spot->blinks && !spot->eye_box_measured();
    show(ENTRANCE, own_walk);
    show(WALK_MILLISECONDS, own_walk);
    show(TOWARD_POKEMON, own);
    show(PRESSES, own);
    show(HUMANOIDS, own_walk);
    show(DRAW_EYE_BOX, draw);
    show(USE_EYE_BOX, draw);
    show(EYE_BOX, draw);
    show(*this, own || draw);
}

void StaticSpotOption::set_walk(const StaticSpotWalk& start){
    //  A slate's entrance is not one the user can pick.
    if (start.entrance == StaticEntrance::Slate){
        return;
    }
    ENTRANCE.set(start.entrance);
    WALK_MILLISECONDS.set(start.walk_milliseconds);
    TOWARD_POKEMON.set(start.toward_pokemon);
    PRESSES.set(start.presses);
    HUMANOIDS.set(start.humanoids);
}

StaticSpotWalk StaticSpotOption::walk(const StaticSpot& spot) const{
    if (spot.slate()){
        return spot.walk;
    }
    StaticSpotWalk ret;
    ret.entrance = ENTRANCE;
    ret.walk_milliseconds = WALK_MILLISECONDS;
    ret.toward_pokemon = TOWARD_POKEMON;
    ret.presses = PRESSES;
    ret.humanoids = HUMANOIDS;
    return ret;
}


}
}
}
