/*  RSE Egg Planner
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <cstdio>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonRSE_EggPlanner.h"
#include "PokemonRSE_RngSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


int base_calibration(StoryState state){
    switch (state){
    case StoryState::BEFORE_CREDITS:
        return 18;
    case StoryState::LATI_ROAMS:
        return 19;
    case StoryState::LATI_CAUGHT:
        return 20;
    }
    return 18;
}
const EnumDropdownDatabase<StoryState>& story_states(){
    static const EnumDropdownDatabase<StoryState> DATABASE({
        {StoryState::BEFORE_CREDITS,    "before-credits",   "The Champion is not beaten yet"},
        {StoryState::LATI_ROAMS,        "lati-roams",       "Beaten, and Latias or Latios roams"},
        {StoryState::LATI_CAUGHT,       "lati-caught",      "Beaten, and Latias or Latios is caught"},
    });
    return DATABASE;
}
const EnumDropdownDatabase<AdvEggCompatibility>& egg_compatibilities(){
    //  What the Day-Care Man says in Emerald, and in Ruby and Sapphire.
    static const EnumDropdownDatabase<AdvEggCompatibility> DATABASE({
        {AdvEggCompatibility::low,      "low",      "The two don't seem to like each other"},
        {AdvEggCompatibility::medium,   "medium",   "The two seem to get along"},
        {AdvEggCompatibility::high,     "high",     "The two seem to get along very well"},
    });
    return DATABASE;
}

const EnumDropdownDatabase<AdvAbility>& egg_abilities(){
    static const EnumDropdownDatabase<AdvAbility> DATABASE({
        {AdvAbility::Any,   "any",      "Any"},
        {AdvAbility::Zero,  "first",    "The first one"},
        {AdvAbility::One,   "second",   "The second one"},
    });
    return DATABASE;
}

EggParents read_parents(const PokemonFRLG::ParentIVsTable& table, AdvEggCompatibility compatibility){
    EggParents ret;
    ret.compatibility = compatibility;
    AdvIVs* const parents[2] = {&ret.a, &ret.b};
    size_t index = 0;
    for (const StaticTableRow* row : table.table()){
        if (index >= 2){
            break;
        }
        const PokemonFRLG::ParentIVsRow& ivs = static_cast<const PokemonFRLG::ParentIVsRow&>(*row);
        AdvIVs& parent = *parents[index++];
        parent.hp = ivs.hp;
        parent.attack = ivs.atk;
        parent.defense = ivs.def;
        parent.spatk = ivs.spa;
        parent.spdef = ivs.spd;
        parent.speed = ivs.spe;
    }
    return ret;
}


EggPlanner_Descriptor::EggPlanner_Descriptor()
    : ComputerProgramDescriptor(
        "PokemonRSE:EggPlanner",
        STRING_POKEMON + " RSE", "Egg Planner",
        "",
        "Calculate which eggs your two Pokémon in the Day Care can give, the best ones first, and when to take them. No game needed. (experimental)",
        PanelQualityStanding::EXPERIMENTAL
    )
{}

EggPlanner::~EggPlanner(){
    GAME.remove_listener(*this);
}
EggPlanner::EggPlanner()
    : HOW_TO(
        "This only calculates: no console, no capture card. An egg gets what it is at two moments, each counted from a reset."
        "<br><b>1. The step that makes it.</b> Every 256 steps with two Pokémon in the Day Care, the game rolls whether there "
        "is an egg. Save one step before that. In Emerald this step decides its nature, gender, ability and shine."
        "<br><b>2. The moment the Day-Care Man gives it</b> decides its IVs. Save again after step 1, so that you can try this "
        "as often as you like."
        "<br><b>The bag:</b> in Emerald, opening and closing the bag before the step changes the outcome of the same moment. "
        "So the plan can ask you to do that a number of times. One time too many gives another egg."
        "<br><b>Normal, Split, Alternate:</b> the game makes the IVs in one of three ways, and nobody can tell beforehand which. "
        "Most eggs on a GBA are Normal. The best moments are good in all three."
        "<br>Give no Pokémon an Everstone: the game rarely does what the calculation says then."
        "<br>The numbers behind this were checked with published eggs, the plan itself was not tried on a console yet."
    )
    , GAME(
        "<b>Game:</b>",
        {
            {Game::EMERALD,     "emerald",  "Emerald"},
            {Game::DRY_BATTERY, "rs-dry",   "Ruby or Sapphire with a dry battery"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Game::EMERALD
    )
    , EGG_SPECIES("<b>Egg Species:</b>", "PokemonFRLG/EggSpeciesGen3.json")
    , COMPATIBILITY(
        "<b>Parent Compatibility:</b><br>What the Day-Care Man says of the two parents. "
        "If he says \"The two prefer to play with other Pokemon than each other\", there will never be an egg: other parents are needed.",
        egg_compatibilities(),
        LockMode::LOCK_WHILE_RUNNING,
        AdvEggCompatibility::medium
    )
    , WANTED(false)
    , ABILITY(
        "<b>Ability:</b>",
        egg_abilities(),
        LockMode::LOCK_WHILE_RUNNING,
        AdvAbility::Any
    )
    , STORY(
        "<b>Your save:</b><br>Emerald counts differently in each part of the game.",
        story_states(),
        LockMode::LOCK_WHILE_RUNNING,
        StoryState::BEFORE_CREDITS
    )
    , FIRST_SECONDS(
        "<b>Earliest moment (seconds):</b><br>What you need from the reset until you stand ready.",
        LockMode::LOCK_WHILE_RUNNING,
        40, 15, 3600
    )
    , MOST_BAGS(
        "<b>Open the bag at most:</b><br>So many times before the step. More times, and an egg can be found that comes sooner.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 0, 50
    )
    , PLAN(
        "<b>The plan:</b>",
        LockMode::READ_ONLY,
        "", "", true
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(EGG_SPECIES);
    PA_ADD_OPTION(COMPATIBILITY);
    PA_ADD_OPTION(PARENTS);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(ABILITY);
    PA_ADD_OPTION(STORY);
    PA_ADD_OPTION(FIRST_SECONDS);
    PA_ADD_OPTION(MOST_BAGS);
    PA_ADD_OPTION(PLAN);

    EggPlanner::on_config_value_changed(this);
    GAME.add_listener(*this);
}
void EggPlanner::on_config_value_changed(void*){
    const ConfigOptionState state = GAME == Game::EMERALD ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    STORY.set_visibility(state);
    MOST_BAGS.set_visibility(state);
}


namespace{

std::string moment_text(uint32_t advance){
    const int seconds = static_cast<int>(advance / PICTURES_PER_SECOND);
    char text[64];
    snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
    return "advance " + std::to_string(advance) + " (" + text + " after the reset)";
}

}   //  namespace


void EggPlanner::program(ProgramEnvironment& env, CancellableScope&){
    const std::string species = EGG_SPECIES.slug();
    const int16_t threshold = gender_threshold_of(species);
    const EggParents parents = read_parents(PARENTS, COMPATIBILITY);
    RngFilters wanted = WANTED.filters();
    wanted.ability = ABILITY;
    const uint32_t first = static_cast<uint32_t>(FIRST_SECONDS * PICTURES_PER_SECOND);
    const uint32_t last = WANTED.max_advance();
    if (last <= first){
        throw UserSetupError(env.logger(), "Longest wait (minutes) has to be longer than Earliest moment (seconds).");
    }
    //  Five seconds to open and close the bag.
    const uint32_t BAG_PICTURES = 300;
    const size_t RESULTS = 8;

    std::string plan;
    auto line = [&](const std::string& text, Color color = COLOR_BLACK){
        env.log(text, color);
        plan += text + "\n";
    };

    bool found = true;
    if (GAME == Game::EMERALD){
        const std::vector<HeldEgg> helds = search_held(
            wanted, threshold, parents.compatibility, base_calibration(STORY), MOST_BAGS, BAG_PICTURES, first, last, RESULTS,
            egg_species_bit(species)
        );
        line("1. The step that makes the egg:", COLOR_BLUE);
        for (const HeldEgg& egg : helds){
            line(
                "- " + moment_text(egg.advance) + ", " +
                (egg.bags == 0 ? std::string("bag not opened") : "bag opened and closed " + std::to_string(egg.bags) + " times") +
                " (calibration " + std::to_string(egg.calibration) + "): " + egg_text(egg.pid, threshold, wanted)
            );
        }
        if (helds.empty()){
            found = false;
            line("- none. Allow a longer wait, open the bag more often, or ask for less.", COLOR_RED);
        }

        const std::vector<PickupEgg> pickups = search_pickup(wanted.min_ivs, parents, first, last, RESULTS);
        line("2. The moment the Day-Care Man gives it (HP/Attack/Defense/Sp. Atk/Sp. Def/Speed):", COLOR_BLUE);
        for (const PickupEgg& egg : pickups){
            line(
                "- " + moment_text(egg.advance) + ": Normal " + ivs_text(egg.ivs[0]) + ", Split " + ivs_text(egg.ivs[1]) +
                ", Alternate " + ivs_text(egg.ivs[2]) + (
                    egg.chance > 0.99 ? "" : ". Good enough in about " +
                    std::to_string(static_cast<int>(std::lround(egg.chance * 100))) + "% of the tries"
                )
            );
        }
        if (pickups.empty()){
            found = false;
            line("- none. Allow a longer wait, ask for lower IVs, or take parents with higher ones.", COLOR_RED);
        }
    }else{
        const std::vector<SplitEgg> eggs = search_ruby_sapphire(
            DRY_BATTERY_SEED, wanted, threshold, parents, first, last, RESULTS, egg_species_bit(species)
        );
        line("The step that makes the egg, and the moment the Day-Care Man gives it:", COLOR_BLUE);
        for (const SplitEgg& egg : eggs){
            line(
                "- step at " + moment_text(egg.held_advance) + ", egg at " + moment_text(egg.pickup_advance) + ": " +
                egg_text(egg.pokemon.pid, threshold, wanted) + ", IVs " + ivs_text(egg.pokemon.ivs)
            );
        }
        if (eggs.empty()){
            found = false;
            line("- none. Allow a longer wait, or ask for less.", COLOR_RED);
        }
    }
    PLAN.set(plan);
    env.log(found ? "The plan is on the page of this program." : "There is no egg like this within the longest wait.", found ? COLOR_BLUE : COLOR_RED);
}



}
}
}
