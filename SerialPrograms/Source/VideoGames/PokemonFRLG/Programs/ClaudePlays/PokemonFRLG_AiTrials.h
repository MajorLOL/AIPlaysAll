/*  Pokemon FRLG AI Trials
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The short tasks of the AI comparison (PokemonFRLG_AiComparison.h), and how
 *  the program knows whether one is done: not from what the AI says, but from
 *  the game's own memory (the built-in mGBA). Where the player is, the team,
 *  the badges, the Pokedex, how far the scene in Oak's lab is, how often a
 *  Pokemon was caught and a Pokemon Center used.
 *
 *  The layout is that of FireRed and LeafGreen, with the offsets of the
 *  pret/pokefirered disassembly (include/global.h, constants/vars.h,
 *  constants/flags.h, constants/game_stat.h, constants/map_groups.h).
 *
 */

#ifndef PokemonAutomation_PokemonFRLG_AiTrials_H
#define PokemonAutomation_PokemonFRLG_AiTrials_H

#include <stdint.h>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "CommonFramework/Language.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "AIPlaysAll/Assistant/Assistant_Play.h"
#include "AIPlaysAll/ClaudePlays/ClaudePlays_Trials.h"

namespace PokemonAutomation{
class UnitTestDatabase;
namespace NintendoSwitch{
namespace PokemonFRLG{


//  What the tasks go by, read at one moment.
struct GameMoment{
    //  A map of the game, as it numbers them.
    struct Map{
        uint8_t group = 0;
        uint8_t number = 0;
        bool operator==(const Map& other) const = default;
    };
    Map map;
    int16_t x = 0;
    int16_t y = 0;

    size_t party = 0;
    uint8_t lead_level = 0;
    uint8_t badges = 0;         //  How many.
    bool has_dex = false;
    //  VAR_MAP_SCENE_PALLET_TOWN_PROFESSOR_OAKS_LAB: 3 once both have their
    //  first Pokemon, 4 after the battle with the rival, 6 with the Pokedex.
    uint16_t lab_scene = 0;
    //  The game's own counters.
    uint32_t caught = 0;        //  GAME_STAT_POKEMON_CAPTURES
    uint32_t healed = 0;        //  GAME_STAT_USED_POKECENTER
    //  In the Safari Zone: "caught" does not count there.
    bool safari = false;
    //  The play time, in frames. It only runs once the save is loaded, and
    //  stops at 1000 hours.
    uint64_t played = 0;
    static constexpr uint64_t MOST_PLAYED = 999ull * 60 * 60 * 60;

    //  "map 3.1 (12, 7), 2 Pokemon, the first level 7, 0 badges, ..."
    std::string words() const;
};
//  Nothing without a game (a cartridge without a save), or while the player goes
//  through a door: the game moves its data then. Throws what "read" throws.
//  On the title screen a save is read already: see game_goes_on().
std::optional<GameMoment> read_game_moment(const AIPlaysAll::FrlgMemory::ReadMemory& read);
//  Two moments, a little later: the play time runs, so the save is loaded.
bool game_goes_on(const GameMoment& before, const GameMoment& after);


enum class TrialCheck{
    NOT_YET,
    SOLVED,
    LOST,       //  It cannot be solved any more.
};

struct AiTrial{
    //  Stays the same: the results are kept under it.
    std::string id;
    //  For the user (a column of the table).
    std::string name;
    //  For the AI: where it begins, what to do, and when it is done.
    std::string goal;
    uint32_t max_actions = 100;
    //  From the moment that the try began, and the one now. Null: nothing the
    //  program can check, the AI's own word counts.
    std::function<TrialCheck(const GameMoment& start, const GameMoment& now)> check;
};

//  One after the other from a new game: each begins where the one before ended.
const std::vector<AiTrial>& new_game_trials();
//  These, and where they begin, changed: tries from before cannot be compared.
extern const char* const NEW_GAME_TRIALS_VERSION;

//  Tasks for any game that is under way.
AiTrial heal_trial();
AiTrial catch_trial();
AiTrial badge_trial();
AiTrial own_trial(const std::string& goal);


//  One try: this AI plays toward the goal from where the game is now, with the
//  tools of AI Plays (PokemonFRLG_ClaudePlays.cpp has this function), with every
//  rule and without saving.
struct AiTrialSetup{
    AIPlaysAll::Assistant::PlayAi ai;
    //  What the video's log calls it.
    std::string title;
    std::string goal;
    //  The game's.
    Language language = Language::English;
    uint32_t max_actions = 100;
    //  In US dollars. 0: no limit.
    double max_cost = 0;
    int64_t limit_ms = 30 * 60 * 1000;
    //  How it stands, from the game's memory: asked after each action, and once
    //  more at the end. What it says must still be so a moment later. Null: the
    //  AI's own word counts.
    std::function<TrialCheck(ProControllerContext& context)> look;
    //  Asked before and after each action: throws if the game that is played is
    //  no longer the one of the comparison. Can be null.
    std::function<void()> guard;
    //  The same, but it only answers (true: it is another game). Asked a few
    //  times a second, from another thread. Can be null.
    std::function<bool()> other_game;
};
struct AiTrialResult{
    AIPlaysAll::ClaudePlays::TryEnd end = AIPlaysAll::ClaudePlays::TryEnd::NOT_PLAYED;
    uint64_t actions = 0;
    AIPlaysAll::Assistant::PlayUsage usage;
    double seconds = 0;
    //  Not known (0) of a try whose time was up.
    double thinking_seconds = 0;
    uint64_t turns = 0;
    //  What the AI said at the end, or what went wrong.
    std::string note;
};
//  Throws as "context" does once the program is stopped, and what "look" throws.
AiTrialResult play_ai_trial(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, const AiTrialSetup& setup
);


//  The language of a cartridge by the last letter of its game code (BPRE,
//  BPGS ...). None: not FireRed or LeafGreen.
Language frlg_language_of(const std::string& game_code);


void add_tests_AiTrials(UnitTestDatabase& database);


}
}
}
#endif
