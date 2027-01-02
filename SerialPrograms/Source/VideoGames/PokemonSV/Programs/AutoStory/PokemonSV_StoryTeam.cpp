/*  Story Team
 *
 *  AIPlaysAll's own.
 *
 */

#include <algorithm>
#include <array>
#include <chrono>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/FatalProgramException.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/UnexpectedBattleException.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_SaveGame.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "PokemonSV_AutoStoryTools.h"
#include "PokemonSV_PaldeaMap.h"
#include "PokemonSV_StoryLead.h"
#include "PokemonSV_StoryTeam.h"
#include "PokemonSV_StoryTraining.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{


namespace{

struct TrainingGoal{
    size_t checkpoint;      //  One of story_training_places().
    int skeledirge;
    int meowscarada;
    int quaquaval;
};

//  From a simulation of all battles of the main story with the moves of story_moves(), without
//  items: about the level at which 19 of 20 tries win the battles up to the next place. Lower where
//  that takes hours more than a few lost tries: the last goals win the whole League in about 1 of 3
//  tries. Not measured in the real game.
const std::vector<TrainingGoal>& training_goals(){
    static const std::vector<TrainingGoal> goals{
        {23, 17, 19, 17},       //  Cortondo's gym.
        {30, 27, 30, 25},       //  Bombirdier.
        {32, 30, 36, 31},       //  Team Star (Dark).
        {37, 38, 38, 38},       //  Kofu's trainer, and the last evolution.
        {39, 48, 50, 48},       //  Great Tusk or Iron Treads, up to Levincia.
        {54, 48, 54, 50},       //  Orthworm, Team Star (Poison), Larry.
        {64, 64, 62, 62},       //  Dondozo.
        {68, 95, 96, 93},       //  Team Star (Fairy) up to the end.
    };
    return goals;
}

//  At these levels each of the starters evolves. (StoryMove::learned_at() has them too.)
const std::vector<int> EVOLUTIONS{16, 36};

}


int story_training_goal(StoryLead lead, size_t checkpoint, int extra_levels){
    for (const TrainingGoal& goal : training_goals()){
        if (goal.checkpoint != checkpoint){
            continue;
        }
        switch (lead){
        case StoryLead::GARDEVOIR:
            return 0;
        case StoryLead::SKELEDIRGE:
            return std::min(goal.skeledirge + extra_levels, 100);
        case StoryLead::MEOWSCARADA:
            return std::min(goal.meowscarada + extra_levels, 100);
        case StoryLead::QUAQUAVAL:
            return std::min(goal.quaquaval + extra_levels, 100);
        }
    }
    return 0;
}

int moves_level(StoryLead lead, const std::array<std::string, 4>& moves, int level){
    for (const StoryMove& move : story_move_set(lead)[0]){
        if (move.can_be_known(level)){
            //  The best one belongs to the last evolution, which can come after its level.
            const bool has_it = std::find(moves.begin(), moves.end(), move.slug) != moves.end();
            return has_it ? level : move.learned_at(level) - 1;
        }
    }
    return level;
}

bool has_new_story_move(StoryLead lead, int before, int now){
    for (const std::vector<StoryMove>& slot : story_move_set(lead)){
        for (const StoryMove& move : slot){
            if (!move.can_be_known(before) && move.can_be_known(now)){
                return true;
            }
        }
    }
    return false;
}


StoryTeamKeeper::StoryTeamKeeper(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    AutoStoryStats& stats, EventNotificationOption& notif_status_update,
    int extra_levels, bool catch_as_speedrunners
)
    : m_env(env)
    , m_context(context)
    , m_stats(stats)
    , m_notif_status_update(notif_status_update)
    , m_extra_levels(extra_levels)
    , m_catch_as_speedrunners(catch_as_speedrunners)
    , m_catcher(env, context, stats, notif_status_update, stats.m_team.language)
    , m_trips(env, context, stats)
{}

void StoryTeamKeeper::prepare(size_t checkpoint){
    if (m_stats.m_team.lead == StoryLead::GARDEVOIR){
        return;
    }
    const size_t MAX_TRIES = 4;
    //  A better move is worth two tries. After that it goes on with the moves that it has.
    const size_t MAX_MOVES_FAILED = 2;
    size_t moves_failed = 0;
    for (size_t tries = 1;; tries++){
        AIPlaysAll::PartCounts::Go go("Get the starter ready");
        m_setting_moves = false;
        try{
            prepare_once(checkpoint, moves_failed < MAX_MOVES_FAILED);
            go.worked();
            AIPlaysAll::story_progress_note("");
            return;
        }catch (OperationFailedException& e){
            go.failed(e.message());
            m_env.log("Getting the starter ready failed. " + e.message(), COLOR_RED);
            if (m_catcher.is_on_trip()){
                //  The story does not need it, so this is no reason to stop. It gives up after two trips.
                m_catcher.failed();
                tries--;
            }
            if (m_trips.is_on_the_way()){
                //  The same. It gives up after some tries.
                m_trips.failed();
                tries--;
            }
            if (m_setting_moves){
                moves_failed++;
            }
            if (tries >= MAX_TRIES){
                throw;
            }
        }
        //  Back to the save of the checkpoint, or of the training there: the same place.
        m_context.wait_for_all_requests();
        reset_game(m_env.program_info(), m_env.console, m_context);
        m_stats.m_reset++;
        m_env.update_stats();
        AIPlaysAll::run_resets_count();
        m_moves_level = 0;
    }
}

void StoryTeamKeeper::prepare_once(size_t checkpoint, bool remember_moves){
    go_to_story_pokecenter(checkpoint);

    std::optional<int> level = lead_level(m_env.program_info(), m_env.console, m_context);
    m_env.log("The first Pokemon is level " + (level ? std::to_string(*level) : std::string("?")) + ".", COLOR_BLUE);

    const bool trained = train(checkpoint, level);
    m_setting_moves = true;
    set_moves(level, remember_moves);
    m_setting_moves = false;
    const bool made_trip = m_catch_as_speedrunners && m_catcher.go(checkpoint, level);
    const bool caught = fill_party(checkpoint);
    if (!trained && !made_trip && !caught){
        heal(checkpoint);
    }
    save_game_from_overworld(m_env.program_info(), m_env.console, m_context);
}

//  Builds before 0.3.26.9 saved at the Pokemon Center where they healed, and the story knows no way from there.
void StoryTeamKeeper::go_to_story_pokecenter(size_t checkpoint){
    const StoryTrainingPlace* place = story_training_place(checkpoint);
    if (place == nullptr || !place->story_pokecenter){
        return;
    }
    const MapPlace story = *place->story_pokecenter;
    const std::optional<MapPlace> here = locate_player(m_env.program_info(), m_env.console, m_context, {});
    if (!here || paldea_distance(closest_pokecenter(*here), story) < 1){
        return;
    }
    m_env.log("The save is at another Pokemon Center than the one where the story goes on. Flying to that one.", COLOR_BLUE);
    fly_to_pokecenter_with_retries(m_env.program_info(), m_env.console, m_context, story, {here, 80});
}

bool StoryTeamKeeper::train(size_t checkpoint, std::optional<int>& level){
    const int goal = story_training_goal(m_stats.m_team.lead, checkpoint, m_extra_levels);
    if (goal == 0 || (level && *level >= goal)){
        return false;
    }
    const StoryTrainingPlace* place = story_training_place(checkpoint);
    if (place == nullptr){
        throw InternalProgramError(&m_env.logger(), PA_CURRENT_FUNCTION, "There is no training place at checkpoint " + std::to_string(checkpoint));
    }
    m_env.log("The story needs it at level " + std::to_string(goal) + " from here on. Training at " + place->name + ".", COLOR_BLUE);

    if (level){
        const size_t candies = feed_candies_to_lead(m_env.program_info(), m_env.console, m_context, m_stats.m_team.language, goal);
        if (candies > 0){
            level = lead_level(m_env.program_info(), m_env.console, m_context);
        }
        if (level && *level >= goal){
            return false;
        }
    }

    const bool level_was_read = level.has_value();
    const std::optional<MapPlace> story = level ? start_of_trips(checkpoint, goal) : std::nullopt;

    StoryTrainingSettings settings;
    settings.language = m_stats.m_team.language;
    settings.notif_status_update = &m_notif_status_update;
    settings.evolves_at = EVOLUTIONS;
    //  Without a knock-out. With them a level can take hours: the last place alone needs about
    //  1,300 to 1,700.
    settings.no_level_limit = std::chrono::minutes(60);
    settings.time_limit = std::chrono::hours(48);

    //  Somewhere else it goes back sooner: where the story is, it can train too.
    StoryTrainingSettings settings_elsewhere = settings;
    settings_elsewhere.can_go_elsewhere = true;
    settings_elsewhere.no_level_limit = std::chrono::minutes(20);
    settings_elsewhere.least_wins_per_hour = 25;
    settings_elsewhere.reset_limit = 3;
    settings_elsewhere.save_every = std::chrono::minutes(30);   //  Two flights each time.

    while (!level || *level < goal){
        //  Up to where another place gets better.
        const TrainingTrip* trip = story ? m_trips.best(checkpoint, *level) : nullptr;
        const int next = story ? m_trips.next_level(checkpoint, *level) : 0;
        const int until = next == 0 ? goal : std::min(next, goal);

        StoryTrainingPlace where = *place;
        if (trip != nullptr){
            m_trips.open(*trip, *story);
            where = trip->place;
            where.story_pokecenter = story;
            m_env.log("Training at " + where.name + " up to level " + std::to_string(until) + ".", COLOR_BLUE);
        }
        const bool reached = train_lead_to_level(
            m_env, m_context, m_stats, until,
            [&]{ return lead_level(m_env.program_info(), m_env.console, m_context); },
            where, trip != nullptr ? settings_elsewhere : settings
        );
        const std::optional<int> now = lead_level(m_env.program_info(), m_env.console, m_context);
        if (reached){
            level = std::max(now.value_or(until), until);
        }else{
            m_trips.give_up(*trip);
            level = std::max(now.value_or(0), *level);
        }
    }
    //  If the level was not read before, it can have been enough already: then nothing was healed.
    return level_was_read;
}

std::optional<MapPlace> StoryTeamKeeper::start_of_trips(size_t checkpoint, int level){
    if (m_trips.best(checkpoint, level) == nullptr){
        return std::nullopt;
    }
    for (size_t tries = 0; tries < 3; tries++){
        const std::optional<MapPlace> here = locate_player(m_env.program_info(), m_env.console, m_context, {});
        if (here){
            return closest_pokecenter(*here);
        }
    }
    m_env.log("The map does not show at which Pokemon Center this is. Training here only.", COLOR_ORANGE);
    return std::nullopt;
}

void StoryTeamKeeper::set_moves(std::optional<int> level, bool remember_moves){
    //  Without a level, once per run.
    if (m_moves_level != 0 && (!level || !has_new_story_move(m_stats.m_team.lead, m_moves_level, *level))){
        return;
    }
    if (!remember_moves){
        m_env.log("Remembering a move failed twice. Going on with the moves that it has.", COLOR_ORANGE);
    }
    const LeadMoves moves = prepare_lead_moves(
        m_env.program_info(), m_env.console, m_context,
        m_stats.m_team, (uint8_t)level.value_or(0), remember_moves
    );
    if (!moves.problem.empty()){
        throw_and_log<FatalProgramException>(
            m_env.logger(), ErrorReportMode::NO_ERROR_REPORT,
            moves.problem + "\n"
            "With another starter, choose it at \"Starter Pokémon\". With a level 100 Gardevoir, choose that at \"Team for the Main Story\". "
            "Then start again.",
            m_env.console
        );
    }
    m_moves_level = moves_level(m_stats.m_team.lead, moves.moves, level.value_or(1));
}

bool StoryTeamKeeper::fill_party(size_t checkpoint){
    const StoryTrainingPlace* place = story_catching_place(checkpoint);
    if (place == nullptr){
        return false;
    }
    auto read_party_size = [&]{ return party_size(m_env.program_info(), m_env.console, m_context); };
    const std::optional<size_t> party = read_party_size();
    if (!party || *party >= TEAM_STAR_PARTY){
        return false;
    }
    m_env.log(
        "Nobody gets into the base of Team Star with fewer than " + std::to_string(TEAM_STAR_PARTY) + " Pokemon, and the party has " +
        std::to_string(*party) + ". Catching wild ones at " + place->name + ".",
        COLOR_BLUE
    );
    StoryTrainingSettings settings;
    settings.language = m_stats.m_team.language;
    settings.notif_status_update = &m_notif_status_update;
    catch_for_party(m_env, m_context, m_stats, *party, TEAM_STAR_PARTY, read_party_size, *place, settings);
    return true;
}

void StoryTeamKeeper::heal(size_t checkpoint){
    //  Also for the PP: the best moves have 10, and items do not give them back.
    m_env.log("Healing at the Pokemon Center.");
    const StoryTrainingPlace* place = story_training_place(checkpoint);
    if (place != nullptr && place->pokecenter && place->story_pokecenter){
        m_env.log("Healing at another Pokemon Center: here the player lands behind the building, where nobody answers.", COLOR_BLUE);
        fly_and_heal(*place->story_pokecenter, {*place->pokecenter});
        return;
    }
    try{
        heal_at_pokecenter(m_env.program_info(), m_env.console, m_context);
    }catch (OperationFailedException& e){
        m_env.log("That failed. " + e.message(), COLOR_ORANGE);
        press_Bs_to_back_to_overworld(m_env.program_info(), m_env.console, m_context);
        const std::optional<MapPlace> here = locate_player(m_env.program_info(), m_env.console, m_context, {});
        if (!here){
            throw;
        }
        const MapPlace pokecenter = closest_pokecenter(*here);
        //  First here again: in the save the player can stand in another way than after a flight.
        fly_and_heal(pokecenter, {pokecenter, next_pokecenter(pokecenter), next_pokecenter(pokecenter, 1)});
        return;
    }
    //  Back from the desk. The checkpoints start where a flight ends.
    pbf_move_left_joystick(m_context, {0, -1}, 800ms, 400ms);
    //  To this one, and not to the closest icon on the map: the player covers the icon of this one,
    //  and then that is another Pokemon Center. In Mesagoza it flew to the other side of the city.
    if (attempt_fly_to_overlapping_flypoint(m_env.program_info(), m_env.console, m_context)){
        return;
    }
    press_Bs_to_back_to_overworld(m_env.program_info(), m_env.console, m_context);
    const std::optional<MapPlace> here = locate_player(m_env.program_info(), m_env.console, m_context, {});
    if (here){
        m_env.log("The map did not let the player fly to where it is. Trying it another way.", COLOR_ORANGE);
        fly_to_pokecenter_with_retries(m_env.program_info(), m_env.console, m_context, closest_pokecenter(*here), {here, 80});
        return;
    }
    m_env.log("There is no Pokemon Center on the map where the player is. Flying to the closest one.", COLOR_ORANGE);
    reset_to_pokecenter(m_env.program_info(), m_env.console, m_context);
}

void StoryTeamKeeper::fly_and_heal(const MapPlace& story, const std::vector<MapPlace>& pokecenters){
    for (size_t c = 0;; c++){
        try{
            fly_to_pokecenter_and_heal(m_env.program_info(), m_env.console, m_context, pokecenters[c], {story, 700});
            break;
        }catch (UnexpectedBattleException&){
            throw;
        }catch (OperationFailedException& e){
            if (c + 1 >= pokecenters.size()){
                throw;
            }
            m_env.log("That failed too. " + e.message(), COLOR_ORANGE);
            press_Bs_to_back_to_overworld(m_env.program_info(), m_env.console, m_context);
        }
    }
    fly_to_pokecenter_with_retries(m_env.program_info(), m_env.console, m_context, story, {story, 700});
}


//
//  Tests
//

namespace{

class Test_StoryTeam : public UnitTest{
public:
    Test_StoryTeam() : UnitTest("PokemonSV::AutoStory - where the starter is trained, and to what level") {}

    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override{
        for (StoryLead lead : {StoryLead::SKELEDIRGE, StoryLead::MEOWSCARADA, StoryLead::QUAQUAVAL}){
            int last = 0;
            for (size_t checkpoint = 0; checkpoint < 120; checkpoint++){
                const int goal = story_training_goal(lead, checkpoint);
                if (goal == 0){
                    if (story_training_goal(lead, checkpoint, 5) != 0){
                        return "Extra levels where there is no training: " + std::to_string(checkpoint);
                    }
                    continue;
                }
                const StoryTrainingPlace* place = story_training_place(checkpoint);
                if (place == nullptr){
                    return "No place for the training of checkpoint " + std::to_string(checkpoint);
                }
                if (goal < last || goal < place->lowest_level || goal > place->highest_level){
                    return place->name + ": level " + std::to_string(goal);
                }
                if (story_training_goal(lead, checkpoint, 100) != 100 || story_training_goal(StoryLead::GARDEVOIR, checkpoint, 5) != 0){
                    return place->name + ": the extra levels.";
                }
                last = goal;
            }
            if (last < 80){
                return std::string("No training for the end of the story.");
            }
            const std::string best = story_move_set(lead)[0][0].slug;
            if (moves_level(lead, {"growl", best, "", ""}, 40) != 40 || moves_level(lead, {"growl", "", "", ""}, 40) != 35){
                return std::string("When the move of the last evolution is not there yet.");
            }
            if (!has_new_story_move(lead, 0, 5) || !has_new_story_move(lead, 35, 38) || has_new_story_move(lead, 60, 100) || has_new_story_move(lead, 36, 36)){
                return std::string("When there is a new move.");
            }
        }
        //  Fuecoco learns Bite at 12 and no Lick; Crocalor learns Incinerate at 17.
        if (has_new_story_move(StoryLead::SKELEDIRGE, 7, 11) || !has_new_story_move(StoryLead::SKELEDIRGE, 11, 12) || !has_new_story_move(StoryLead::SKELEDIRGE, 16, 17)){
            return std::string("The moves of the forms before the last one.");
        }
        return !has_new_story_move(StoryLead::GARDEVOIR, 0, 100);
    }
};

}

void add_tests_StoryTeam(UnitTestDatabase& database){
    database.add<Test_StoryTeam>();
}


}
}
}
