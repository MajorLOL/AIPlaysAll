/*  Overworld Shiny RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: calculates when a fixed spawn will be shiny, and walks to it at that moment.
 *
 *  Every attempt:
 *   1. Start the game again, open the party and read the RNG state from about 80 attack animations.
 *   2. Close and open the menu to find out how many NPCs use random numbers then.
 *   3. Calculate how many advances it takes until the spawn is shiny, and do them.
 *   4. Close the menu and walk to the spawn. The game makes it as soon as it comes into view.
 */

#include <algorithm>
#include <cmath>
#include <map>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSwSh/PokemonSwSh_Settings.h"
#include "VideoGames/PokemonSwSh/ShinyHuntTracker.h"
#include "VideoGames/PokemonSwSh/Commands/PokemonSwSh_Commands_DateSpam.h"
#include "VideoGames/PokemonSwSh/Inference/Battles/PokemonSwSh_BattleMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/Battles/PokemonSwSh_StartBattleDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_MainMenuDetector.h"
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_YCommDetector.h"
#include "VideoGames/PokemonSwSh/Inference/RNG/PokemonSwSh_OrbeetleAttackAnimationDetector.h"
#include "VideoGames/PokemonSwSh/Inference/ShinyDetection/PokemonSwSh_ShinyEncounterDetector.h"
#include "VideoGames/PokemonSwSh/Programs/OverworldBot/PokemonSwSh_OverworldMovement.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_EncounterHandler.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_MenuNavigation.h"
#include "PokemonSwSh_BasicRNG.h"
#include "PokemonSwSh_OverworldShinyRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


namespace{

//  So many advances before the target, the state is read once more. That takes 10 to 25 advances.
const size_t ADVANCES_LEFT_FOR_CHECK = 50;
const Milliseconds LAST_RELEASE_DURATION = 500ms;

//  Of so many calculated Pokemon in a row at least one should be shiny.
const size_t MAX_MISSES = 8;

//  AIPlaysAll: how many advances the rates of a spawn are measured on (about a second), what an
//  attempt costs besides the advances (starting the game, reading the state, counting the NPCs),
//  the most that the program suggests for Max Advances (an attempt that is longer risks that the
//  clock passes midnight: another day has another weather), and how long it may take at most on
//  average before the program refuses.
const size_t RATE_ADVANCES = (size_t)1 << 21;
const double OVERHEAD_SECONDS = 300;
const double MAX_SUGGESTED_ADVANCES = 60000;
const double MAX_TOTAL_SECONDS = 7 * 86400;

//  "shiny_known": the shiny value was given. Without it, whether it is shiny is not known.
std::string target_text(const OverworldPokemon& pokemon, bool shiny_known){
    const std::string text = to_string(pokemon);
    if (shiny_known){
        return text;
    }
    const size_t comma = text.find(", ");
    return comma == std::string::npos ? text : text.substr(comma + 2);
}

std::string duration_text(double seconds){
    if (seconds < 90 * 60){
        return std::to_string((uint64_t)std::ceil(seconds / 60)) + " minutes";
    }
    if (seconds < 48 * 3600){
        return std::to_string((uint64_t)std::ceil(seconds / 3600)) + " hours";
    }
    return std::to_string((uint64_t)std::ceil(seconds / 86400)) + " days";
}

//  An RNG gives this many equal animations in a row once in 500 million times.
const size_t MAX_SAME_ANIMATIONS = 30;

const size_t MAX_CONSECUTIVE_ERRORS = 3;

}



OverworldShinyRNG_Descriptor::OverworldShinyRNG_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:OverworldShinyRNG",
        STRING_POKEMON + " SwSh", "Overworld Shiny RNG",
        "Programs/PokemonSwSh/OverworldShinyRNG.html",
        "Calculate when a " + STRING_POKEMON + " that always stands in the same place is shiny, and walk to it at that moment.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_PerformanceClassSensitive,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct OverworldShinyRNG_Descriptor::Stats : public ShinyHuntTracker{
    Stats()
        : ShinyHuntTracker(true)
        , attempts(m_stats["Attempts"])
        , states_read(m_stats["States Read"])
    {
        m_display_order.insert(m_display_order.begin(), Stat("States Read"));
        m_display_order.insert(m_display_order.begin(), Stat("Attempts"));
    }
    std::atomic<uint64_t>& attempts;
    std::atomic<uint64_t>& states_read;
};
std::unique_ptr<StatsTracker> OverworldShinyRNG_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



OverworldShinyRNG::OverworldShinyRNG()
    : m_about(
        "<b>What you need:</b><br>"
        "Your shiny value: run <i>Shiny Value Finder</i> once per save.<br>"
        "A " + STRING_POKEMON + " that always stands in the same place. Go so far away from it that it disappears, "
        "then walk back to just before the place where it appears, with nothing between you and it and few people and "
        + STRING_POKEMON + " around you. No rain or thunderstorm.<br>"
        "One Orbeetle that is not shiny as the first of your party, and the cursor of the party menu on it. "
        "Text Speed on Fast.<br>"
        "Turn off the internet clock of the Switch: every day has other weather, so this program sets the time back every hour. "
        "Save the game there on the day that you start. "
        "This program closes the game and starts it again: what you did after saving is lost.<br>"
        "It stops in the battle with the shiny, so that you can catch it. An attempt takes about 20 minutes with the Shiny Charm and 25 without it, and not every attempt works.<br>"
        "Not tested on a console yet."
    )
    , SHINY_VALUES(
        false,
        "<b>Shiny Value:</b><br>The number from <i>Shiny Value Finder</i>. If it gave more than one, type them all with commas between them: this program tries them in turn.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "2816"
    )
    , SPAWN(
        "<b>" + STRING_POKEMON + ":</b><br>A few differ from the others. Is it one of these?",
        FixedSpawnType_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        FixedSpawnType::ORDINARY
    )
    , WEATHER(
        "<b>Weather:</b><br>The weather where you saved.",
        {
            {OverworldWeather::CLEAR,       "clear",        "Clear, or inside"},
            {OverworldWeather::OVERCAST,    "overcast",     "Overcast"},
            {OverworldWeather::FOG,         "fog",          "Heavy fog"},
            {OverworldWeather::SUN,         "sun",          "Intense sun"},
            {OverworldWeather::SNOW,        "snow",         "Snow"},
            {OverworldWeather::SNOWSTORM,   "snowstorm",    "Snowstorm"},
            {OverworldWeather::SANDSTORM,   "sandstorm",    "Sandstorm"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        OverworldWeather::CLEAR
    )
    , SHINY_CHARM(
        "<b>Shiny Charm:</b><br>You have the Shiny Charm.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , MARK_CHARM(
        "<b>Mark Charm:</b><br>You have the Mark Charm.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , WALK_DIRECTION(
        "<b>Walk Direction:</b><br>Which way to hold the left stick to walk to the " + STRING_POKEMON + ".",
        {
            {Direction::UP,         "up",           "Up"},
            {Direction::UP_RIGHT,   "up-right",     "Up and right"},
            {Direction::RIGHT,      "right",        "Right"},
            {Direction::DOWN_RIGHT, "down-right",   "Down and right"},
            {Direction::DOWN,       "down",         "Down"},
            {Direction::DOWN_LEFT,  "down-left",    "Down and left"},
            {Direction::LEFT,       "left",         "Left"},
            {Direction::UP_LEFT,    "up-left",      "Up and left"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Direction::UP
    )
    , WALK_TIME(
        "<b>Walk Time:</b><br>How long it takes to walk into the " + STRING_POKEMON + ". After that the program whistles and walks in circles to find it.",
        LockMode::LOCK_WHILE_RUNNING,
        "4 s"
    )
    , SHINY_NEEDED(
        "<b>Shiny Needed:</b><br>Only stop at a shiny. Turn this off to look for the nature, IVs and mark below "
        "in a " + STRING_POKEMON + " that does not have to be shiny, like a Ditto with six IVs of 31: then the "
        "shiny value is not needed. The program cannot see the IVs on the screen. It trusts the calculation and "
        "stops when the battle starts: catch the " + STRING_POKEMON + " and check it with the judge. If it is "
        "not right, close the game without saving and start the program again.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , NATURE(
        "<b>Nature:</b><br>Only stop at a " + STRING_POKEMON + " with this nature. That takes about 25 times as many advances.",
        NatureCheckerFilter_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        NatureCheckerFilter::Any
    )
    , IV_TEXT(
        "<b>IVs:</b> only stop at a " + STRING_POKEMON + " with these IVs, as the judge says them. Each IV of 31 "
        "takes about 32 times as many advances. Six IVs of 31 are only possible with 3 guaranteed IVs, like the "
        "Ditto in the Workout Sea: 1 in 32,768 of its " + STRING_POKEMON + ", on average less than an hour with "
        "the best Max Advances. A shiny one with six IVs of 31 is out of reach (more than a week)."
    )
    , IV_HP("<b>HP:</b>")
    , IV_ATK("<b>Attack:</b>")
    , IV_DEF("<b>Defense:</b>")
    , IV_SPATK("<b>Sp. Atk:</b>")
    , IV_SPDEF("<b>Sp. Def:</b>")
    , IV_SPEED("<b>Speed:</b>")
    , MARK(
        "<b>Mark:</b><br>Only stop at a " + STRING_POKEMON + " with this mark.",
        OverworldMarkFilter_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        OverworldMarkFilter::ANYTHING
    )
    , PERSONALITY_MARK(
        "<b>Personality Mark:</b><br>Only when \"Mark\" is a personality mark. One of the 28 takes 28 times as many "
        "advances as any of them.",
        PersonalityMark_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        ANY_PERSONALITY_MARK
    )
    , MAX_ADVANCES(
        "<b>Max Advances:</b><br>If the target is further away than this, start the game again for another state. "
        "About 6 advances take a second. On average a shiny is about 5,500 to 7,000 advances away, or 4,200 with "
        "the Shiny Charm; what you ask for above makes that longer. At the start the program says how far it is "
        "on average, and which Max Advances is the fastest.",
        LockMode::LOCK_WHILE_RUNNING,
        20000, 100
    )
    , GO_HOME_WHEN_DONE(false)
    , ENCOUNTER_BOT_OPTIONS(false, false)
    , NOTIFICATIONS({
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_NONSHINY,
        &ENCOUNTER_BOT_OPTIONS.NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_advanced_options(
        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
    )
    , HOLD_DIRECTION(
        "<b>Walk While the Menu Closes:</b><br>Already hold the left stick when the menu closes. The game then uses fewer random numbers, and you are at the " + STRING_POKEMON + " sooner.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , MAX_NPCS(
        "<b>Max Expected NPCs:</b><br>At most this many people and " + STRING_POKEMON + " are near you.",
        LockMode::LOCK_WHILE_RUNNING,
        15
    )
    , EXTRA_ADVANCES(
        "<b>Extra Advances:</b><br>How many random numbers the game uses between the menu and the " + STRING_POKEMON + ", if you know that it uses some.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , MAX_ADVANCES_AFTER_START(
        "<b>Max Advances After the Start:</b><br>The first attack animation is at most this many advances after the game was started. "
        "If it is more, the program reads 128 animations.",
        LockMode::LOCK_WHILE_RUNNING,
        5000
    )
    , ADVANCE_PRESS_DURATION(
        "<b>Advance Press Duration:</b><br>Hold the button down for this long to advance once.",
        LockMode::LOCK_WHILE_RUNNING,
        "80 ms"
    )
    , ADVANCE_RELEASE_DURATION(
        "<b>Advance Release Duration:</b><br>After releasing the button, wait this long before pressing it again.",
        LockMode::LOCK_WHILE_RUNNING,
        "80 ms"
    )
    , SAVE_SCREENSHOTS(
        "<b>Save Debug Screenshots:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , LOG_VALUES(
        "<b>Log Animation Values:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
{
    PA_ADD_STATIC(m_about);
    PA_ADD_OPTION(START_LOCATION);
    PA_ADD_OPTION(SHINY_VALUES);
    PA_ADD_OPTION(SPAWN);
    PA_ADD_OPTION(WEATHER);
    PA_ADD_OPTION(SHINY_CHARM);
    PA_ADD_OPTION(MARK_CHARM);
    PA_ADD_OPTION(WALK_DIRECTION);
    PA_ADD_OPTION(WALK_TIME);
    PA_ADD_OPTION(SHINY_NEEDED);
    PA_ADD_OPTION(NATURE);
    PA_ADD_STATIC(IV_TEXT);
    PA_ADD_OPTION(IV_HP);
    PA_ADD_OPTION(IV_ATK);
    PA_ADD_OPTION(IV_DEF);
    PA_ADD_OPTION(IV_SPATK);
    PA_ADD_OPTION(IV_SPDEF);
    PA_ADD_OPTION(IV_SPEED);
    PA_ADD_OPTION(MARK);
    PA_ADD_OPTION(PERSONALITY_MARK);
    PA_ADD_OPTION(MAX_ADVANCES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(TIME_ROLLBACK_HOURS);

    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(ENCOUNTER_BOT_OPTIONS);
    PA_ADD_OPTION(NOTIFICATIONS);

    PA_ADD_STATIC(m_advanced_options);
    PA_ADD_OPTION(HOLD_DIRECTION);
    PA_ADD_OPTION(MAX_NPCS);
    PA_ADD_OPTION(EXTRA_ADVANCES);
    PA_ADD_OPTION(MAX_ADVANCES_AFTER_START);
    PA_ADD_OPTION(ADVANCE_PRESS_DURATION);
    PA_ADD_OPTION(ADVANCE_RELEASE_DURATION);
    PA_ADD_OPTION(SAVE_SCREENSHOTS);
    PA_ADD_OPTION(LOG_VALUES);
}


OverworldTargetFilter OverworldShinyRNG::target_filter() const{
    OverworldTargetFilter filter;
    filter.shiny = SHINY_NEEDED;
    filter.natures = 0;
    for (uint8_t c = 0; c < 25; c++){
        if (NatureChecker_filter_match(NATURE, nature_from_index(c))){
            filter.natures |= 1u << c;
        }
    }
    filter.ivs = {
        judge_to_range(IV_HP),
        judge_to_range(IV_ATK),
        judge_to_range(IV_DEF),
        judge_to_range(IV_SPATK),
        judge_to_range(IV_SPDEF),
        judge_to_range(IV_SPEED),
    };
    filter.mark = MARK;
    filter.personality = (uint8_t)std::min<size_t>(PERSONALITY_MARK.current_value(), ANY_PERSONALITY_MARK);
    return filter;
}

void OverworldShinyRNG::log_estimate(
    SingleSwitchProgramEnvironment& env,
    const FixedSpawnSearch& search, const OverworldTargetFilter& filter
) const{
    const double chance = target_filter_chance(filter, search.spawn, search.luck, search.weather);
    if (filter.mark == OverworldMarkFilter::WEATHER_MARK && search.weather == OverworldWeather::CLEAR){
        throw UserSetupError(
            env.console,
            "There is no weather mark in clear weather. Choose another \"Mark\", or a spawn and a day with other weather."
        );
    }
    if (chance <= 0){
        throw UserSetupError(
            env.console,
            "No " + STRING_POKEMON + " of this spawn can have these IVs: without guaranteed IVs the game makes the "
            "IVs from a number of 32 bits, and none of the 4,294,967,296 gives six IVs of 31. Pick a spawn with 3 "
            "guaranteed IVs, like the Ditto in the Workout Sea, or ask for fewer IVs of 31."
        );
    }
    const FixedSpawnRates rates = measure_fixed_spawn_rates(search, RATE_ADVANCES);
    const double average = average_advances_to_target(rates, filter.shiny, chance);
    const double seconds_per_advance =
        (double)(ADVANCE_PRESS_DURATION.get() + ADVANCE_RELEASE_DURATION.get()).count() / 1000;
    const double overhead = OVERHEAD_SECONDS / seconds_per_advance;
    double best_total = 0;
    const size_t best = best_max_advances(average, overhead, MAX_SUGGESTED_ADVANCES, best_total);
    const double max_advances = (double)(uint32_t)MAX_ADVANCES;
    const double total = total_advances_to_target(average, overhead, max_advances);
    const std::string distance = "about " + tostr_u_commas((int64_t)average) + " advances";
    //  What could be asked before the filters below it came (a shiny with a nature, any mark or the
    //  Rare Mark) is never refused: the player may be lucky.
    const bool only_old_filters =
        filter.shiny && (filter.mark <= OverworldMarkFilter::RARE_MARK) &&
        std::all_of(filter.ivs.begin(), filter.ivs.end(), [](const ObservedShiny::Range& range){
            return range.min == 0 && range.max == 31;
        });
    if (!only_old_filters && best_total * seconds_per_advance > MAX_TOTAL_SECONDS){
        throw UserSetupError(
            env.console,
            "On average this is " + distance + " away: even with the best Max Advances it takes about " +
            duration_text(best_total * seconds_per_advance) + ". That is out of reach. Ask for less, for example "
            "no shiny, fewer IVs of 31 or any nature."
        );
    }
    const double within = chance_within_advances(average, max_advances);
    env.log(
        "On average the target is " + distance + " away (with " + std::to_string(search.num_npcs) + " NPCs). "
        "With Max Advances " + tostr_u_commas((int64_t)max_advances) + ", " +
        std::to_string((int)std::round(within * 100)) + "% of the attempts can reach it, and it takes about " +
        duration_text(total * seconds_per_advance) + " in all on average. Max Advances " +
        tostr_u_commas((int64_t)best) + " would take about " + duration_text(best_total * seconds_per_advance) + ".",
        total > best_total * 1.5 ? COLOR_ORANGE : COLOR_BLUE
    );
}


void OverworldShinyRNG::return_to_overworld(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const{
    context.wait_for_all_requests();
    YCommIconWatcher overworld;
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_B, 20000ms);
        },
        {overworld}
    );
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Cannot detect the Y-Comm icon.",
            env.console
        );
    }
    //  The icon can be there before the game accepts buttons again.
    context.wait_for(300ms);
}
void OverworldShinyRNG::open_party(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const{
    pbf_press_button(context, BUTTON_X, 80ms, GameSettings::instance().OVERWORLD_TO_MENU_DELAY0);
    pbf_wait(context, 200ms);
    navigate_to_menu_app(env.console, context, 1);
    pbf_press_button(context, BUTTON_A, 80ms, 3000ms);
    context.wait_for_all_requests();
}


Xoroshiro128PlusState OverworldShinyRNG::find_state_after_start(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context
) const{
    const size_t TOTAL = 128;
    const size_t enough = animations_needed_since_boot(MAX_ADVANCES_AFTER_START, DEFAULT_CONFIRMATIONS);

    OrbeetleAttackAnimationDetector detector(env.console, context);
    std::vector<bool> animations;
    bool after_start = true;
    while (animations.size() < TOTAL){
        std::string text = std::to_string(animations.size() + 1) + "/" + std::to_string(after_start ? enough : TOTAL);
        env.log("RNG: Attack animation " + text);
        context.wait_for_all_requests();
        OrbeetleAttackAnimationDetector::Detection detection = detector.run(SAVE_SCREENSHOTS, LOG_VALUES);
        if (detection == OrbeetleAttackAnimationDetector::NO_DETECTION){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Attack animation could not be detected.",
                env.console
            );
        }
        bool is_special = detection == OrbeetleAttackAnimationDetector::SPECIAL;
        animations.emplace_back(is_special);
        env.console.overlay().add_log(text + (is_special ? " : Special" : " : Physical"), COLOR_BLUE);
        pbf_wait(context, 1440ms);

        if (animations.size() == MAX_SAME_ANIMATIONS &&
            std::all_of(animations.begin(), animations.end(), [&](bool value){ return value == is_special; })
        ){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "Every attack animation looks the same. An Orbeetle that is not shiny must be the first of your party, "
                "with the cursor of the party menu on it.",
                env.console
            );
        }
        if (!after_start || animations.size() < enough){
            continue;
        }
        std::vector<Xoroshiro128PlusState> states = find_states_since_boot(animations, MAX_ADVANCES_AFTER_START, 2);
        if (states.size() == 1){
            env.log("RNG: state[0] = " + tostr_hex(states[0].s0));
            env.log("RNG: state[1] = " + tostr_hex(states[0].s1));
            return states[0];
        }
        if (states.empty()){
            env.log("RNG: This is not a state shortly after the start of the game. Reading 128 animations.", COLOR_ORANGE);
            after_start = false;
        }
    }

    uint64_t bits[2] = {0, 0};
    for (size_t c = 0; c < TOTAL; c++){
        bits[c / 64] |= (uint64_t)animations[c] << (63 - c % 64);
    }
    Xoroshiro128Plus rng = Xoroshiro128Plus::xoroshiro128plus_from_last_bits({bits[0], bits[1]});
    for (size_t c = 0; c < TOTAL; c++){
        rng.next();
    }
    env.log("RNG: state[0] = " + tostr_hex(rng.state.s0));
    env.log("RNG: state[1] = " + tostr_hex(rng.state.s1));
    return rng.state;
}


size_t OverworldShinyRNG::count_npcs(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    Xoroshiro128Plus& rng, std::optional<size_t> expected
) const{
    const size_t MAX_ROUNDS = 6;
    std::map<size_t, size_t> counts;
    for (size_t round = 0; round < MAX_ROUNDS; round++){
        env.console.overlay().add_log("Counting NPCs", COLOR_WHITE);
        return_to_overworld(env, context);
        open_party(env, context);

        const Xoroshiro128PlusState before = rng.state;
        //  No extra animations to confirm the state: it also has to fit an NPC count.
        auto [state, animations] = refind_rng_state_and_animations(
            env.console, context, before, 0, 100, SAVE_SCREENSHOTS, LOG_VALUES, 0
        );
        rng.state = state;

        std::vector<size_t> possible;
        for (size_t npcs = 0; npcs <= MAX_NPCS; npcs++){
            Xoroshiro128Plus after(before);
            advance_menu_close(after, npcs, WEATHER, false);
            for (uint64_t c = 0; c < animations; c++){
                after.next();
            }
            if (after.state.s0 == state.s0 && after.state.s1 == state.s1){
                possible.emplace_back(npcs);
            }
        }

        std::string text;
        for (size_t npcs : possible){
            text += (text.empty() ? "" : " or ") + std::to_string(npcs);
        }
        env.log("NPCs: " + (text.empty() ? "no number fits" : text), text.empty() ? COLOR_RED : COLOR_BLUE);
        env.console.overlay().add_log("NPCs: " + (text.empty() ? "?" : text), COLOR_BLUE);

        for (size_t npcs : possible){
            size_t count = ++counts[npcs];
            if (possible.size() > 1){
                continue;
            }
            //  The same number as in the previous attempt, or at least twice and more often than not.
            if (npcs == expected || (count >= 2 && count * 2 > round + 1)){
                return npcs;
            }
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The number of NPCs is not the same every time the menu closes. "
        "Stand in a place with fewer people and " + STRING_POKEMON + ", and check the weather that you chose.",
        env.console
    );
}


std::optional<OverworldPokemon> OverworldShinyRNG::advance_to_target(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context,
    Xoroshiro128Plus& rng, const FixedSpawnSearch& search, const OverworldTargetFilter& filter
) const{
    while (true){
        std::optional<FixedSpawnTarget> target = find_fixed_spawn(
            rng.state, 0, MAX_ADVANCES, search,
            [&](const OverworldPokemon& pokemon){ return target_filter_match(filter, pokemon); }
        );
        if (!target.has_value()){
            return std::nullopt;
        }

        const size_t left = target->middle_advances();
        Milliseconds per_advance = ADVANCE_PRESS_DURATION.get() + ADVANCE_RELEASE_DURATION.get();
        env.log(
            "RNG: target in " + tostr_u_commas(left) + " advances (" +
            std::to_string((left * per_advance) / 60000ms) + " minutes): " +
            to_string(target->pokemon),
            COLOR_BLUE
        );
        env.console.overlay().add_log((filter.shiny ? "Shiny in " : "Target in ") + tostr_u_commas(left) + " advances", COLOR_YELLOW);

        //  A check takes advances too, so nothing checks the last ones. Press slower, so that none is missed.
        if (left <= ADVANCES_LEFT_FOR_CHECK * 2){
            do_rng_advances(
                env.console, context, rng, left,
                ADVANCE_PRESS_DURATION, std::max<Milliseconds>(ADVANCE_RELEASE_DURATION, LAST_RELEASE_DURATION)
            );
            context.wait_for_all_requests();
            return target->pokemon;
        }

        //  A button press can be missed. See how many there really were.
        const Xoroshiro128PlusState before = rng.state;
        const size_t advances = left - ADVANCES_LEFT_FOR_CHECK;
        do_rng_advances(env.console, context, rng, advances, ADVANCE_PRESS_DURATION, ADVANCE_RELEASE_DURATION);
        //  Let the last animation end: the detector compares with the picture before its own.
        pbf_wait(context, 2000ms);
        rng.state = refind_rng_state(
            env.console, context,
            before, advances - advances / 10, advances + 10,
            SAVE_SCREENSHOTS, LOG_VALUES
        );
    }
}


bool OverworldShinyRNG::walk_to_spawn(SingleSwitchProgramEnvironment& env, ProControllerContext& context) const{
    double x = 0;
    double y = 0;
    switch (WALK_DIRECTION){
    case Direction::UP:         y = +1; break;
    case Direction::UP_RIGHT:   x = +1; y = +1; break;
    case Direction::RIGHT:      x = +1; break;
    case Direction::DOWN_RIGHT: x = +1; y = -1; break;
    case Direction::DOWN:       y = -1; break;
    case Direction::DOWN_LEFT:  x = -1; y = -1; break;
    case Direction::LEFT:       x = -1; break;
    case Direction::UP_LEFT:    x = -1; y = +1; break;
    }
    const JoystickPosition stick(x, y);

    context.wait_for_all_requests();
    {
        MainMenuWatcher main_menu;
        int ret = run_until<ProControllerContext>(
            env.console, context,
            [](ProControllerContext& context){
                pbf_press_button(context, BUTTON_B, 160ms, 5000ms);
            },
            {main_menu}
        );
        if (ret < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "Could not go back from the party to the menu.",
                env.console
            );
        }
        context.wait_for(300ms);
    }

    StandardBattleMenuWatcher battle_menu(false);
    StartBattleWatcher battle_start;
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [&](ProControllerContext& context){
            if (HOLD_DIRECTION){
                pbf_controller_state(context, BUTTON_B, DPAD_NONE, stick, {0, 0}, 160ms);
            }else{
                pbf_press_button(context, BUTTON_B, 160ms, GameSettings::instance().MENU_TO_OVERWORLD_DELAY0);
            }
            pbf_move_left_joystick(context, stick, WALK_TIME, 0ms);
            for (size_t c = 0; c < 5; c++){
                pbf_press_button(context, BUTTON_LCLICK, 160ms, 1500ms);
                move_in_circle_up(context, c % 2 == 0);
                pbf_wait(context, 500ms);
            }
            //  A battle that starts now is seen a moment later.
            pbf_wait(context, 5000ms);
        },
        {battle_menu, battle_start}
    );
    return ret >= 0;
}


void OverworldShinyRNG::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    OverworldShinyRNG_Descriptor::Stats& stats = env.current_stats<OverworldShinyRNG_Descriptor::Stats>();

    const OverworldTargetFilter filter = target_filter();
    const std::optional<std::vector<uint16_t>> parsed_values = parse_shiny_values(SHINY_VALUES);
    std::vector<uint16_t> shiny_values = parsed_values.value_or(std::vector<uint16_t>());
    //  AIPlaysAll: without a shiny the shiny value is not needed.
    const bool shiny_value_known = !shiny_values.empty();
    if (!parsed_values.has_value() || (filter.shiny && !shiny_value_known)){
        throw UserSetupError(env.console, "\"Shiny Value\" must be a number from 0 to 65535, or several with commas between them. Run Shiny Value Finder to find yours.");
    }
    if (!shiny_value_known){
        shiny_values.emplace_back(0);
        if (SHINY_CHARM){
            //  A shiny roll ends the rolls of the charm early, so the shiny value moves what comes after.
            env.log(
                "Without your shiny value the calculation is wrong in about 1 of 1,000 cases (the Shiny Charm "
                "stops rolling at a shiny).",
                COLOR_ORANGE
            );
        }
    }
    {
        //  Before the NPCs are counted: a guess of one.
        FixedSpawnSearch guess{
            to_fixed_spawn(SPAWN),
            {shiny_values[0], SHINY_CHARM, MARK_CHARM},
            WEATHER,
            1,
            HOLD_DIRECTION,
            EXTRA_ADVANCES
        };
        log_estimate(env, guess, filter);
    }

    if (START_LOCATION.start_in_grip_menu()){
        grip_menu_connect_go_home(context);
    }else{
        //  Connect the controller.
        require_player(env.console, context, BUTTON_B);
        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0);
    }

    StandardEncounterHandler handler(
        env, env.console, context,
        LANGUAGE,
        ENCOUNTER_BOT_OPTIONS,
        stats
    );

    WallDuration PERIOD = std::chrono::hours(TIME_ROLLBACK_HOURS);
    WallClock last_touch = current_time();

    std::optional<size_t> num_npcs;
    std::optional<size_t> estimated_npcs;
    size_t misses = 0;

    //  In a row, and apart for the calculation and the battle. If the walk is wrong, every calculation
    //  before it still works.
    size_t calculation_errors = 0;
    size_t battle_errors = 0;

    while (true){
        const uint16_t shiny_value = shiny_values[misses % shiny_values.size()];
        stats.attempts++;
        env.update_stats();
        env.log("Attempt " + std::to_string(stats.attempts) + ", shiny value " + std::to_string(shiny_value));

        //  Another day has another weather.
        if (TIME_ROLLBACK_HOURS > 0 && current_time() - last_touch >= PERIOD){
            rollback_hours_from_home(
                env.console, context,
                TIME_ROLLBACK_HOURS,
                ConsoleSettings::instance().SETTINGS_TO_HOME_DELAY0
            );
            last_touch += PERIOD;
        }
        reset_game_from_home_with_inference(
            env.console, context,
            ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST
        );

        bool calculated = false;
        try{
            return_to_overworld(env, context);
            open_party(env, context);
            Xoroshiro128Plus rng(find_state_after_start(env, context));
            stats.states_read++;
            env.update_stats();

            num_npcs = count_npcs(env, context, rng, num_npcs);

            FixedSpawnSearch search{
                to_fixed_spawn(SPAWN),
                {shiny_value, SHINY_CHARM, MARK_CHARM},
                WEATHER,
                num_npcs.value(),
                HOLD_DIRECTION,
                EXTRA_ADVANCES
            };
            if (estimated_npcs != num_npcs){
                log_estimate(env, search, filter);
                estimated_npcs = num_npcs;
            }
            std::optional<OverworldPokemon> expected = advance_to_target(env, context, rng, search, filter);
            calculated = true;
            calculation_errors = 0;
            if (!expected.has_value()){
                env.log("RNG: no target within " + tostr_u_commas(MAX_ADVANCES) + " advances.", COLOR_ORANGE);
                env.console.overlay().add_log(filter.shiny ? "No shiny close enough" : "No target close enough", COLOR_ORANGE);
                pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0);
                continue;
            }

            if (!walk_to_spawn(env, context)){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "No battle started. Check \"Walk Direction\" and \"Walk Time\".",
                    env.console
                );
            }

            //  AIPlaysAll: without a shiny nothing on the screen says whether it worked.
            if (!filter.shiny){
                env.log("Calculated: " + target_text(expected.value(), shiny_value_known), COLOR_BLUE);
                for (int offset : {-2, -1, 1, 2}){
                    Xoroshiro128PlusState state = rng.state;
                    for (int c = 0; c < std::abs(offset); c++){
                        if (offset < 0){
                            state = previous_state(state);
                        }else{
                            Xoroshiro128Plus next(state);
                            next.next();
                            state = next.state;
                        }
                    }
                    std::optional<FixedSpawnTarget> other = find_fixed_spawn(
                        state, 0, 0, search, [](const OverworldPokemon&){ return true; }
                    );
                    if (other.has_value()){
                        env.log(
                            "With " + std::to_string(std::abs(offset)) + (offset < 0 ? " advance(s) fewer: " : " advance(s) more: ") +
                            target_text(other->pokemon, shiny_value_known)
                        );
                    }
                }
                env.log(
                    "The battle started. The program cannot see the IVs and trusts the calculation: catch the " +
                    STRING_POKEMON + " and check it with the judge. If it is not right, close the game without "
                    "saving and start the program again. The lines above show what one or two advances more or "
                    "fewer would have given.",
                    COLOR_GREEN
                );
                env.console.overlay().add_log("Battle started: check the IVs", COLOR_GREEN);
                break;
            }

            ShinyDetectionResult result = detect_shiny_battle(
                env.console, context,
                SHINY_BATTLE_REGULAR,
                std::chrono::seconds(30)
            );
            env.log("Calculated: " + to_string(expected.value()), COLOR_BLUE);
            if (result.shiny_type == ShinyType::UNKNOWN){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "Could not see if the " + STRING_POKEMON + " in this battle is shiny.",
                    env.console
                );
            }
            battle_errors = 0;

            const bool shiny = is_likely_shiny(result.shiny_type);
            if (shiny && shiny_values.size() > 1){
                env.log("The correct shiny value is " + std::to_string(shiny_value) + ".", COLOR_BLUE);
                SHINY_VALUES.set(std::to_string(shiny_value));
            }
            //  Never leave a shiny that was calculated, also not if "Stop on" says something else.
            if (handler.handle_standard_encounter(result) || shiny){
                break;
            }
            misses++;
        }catch (OperationFailedException& e){
            stats.add_error();
            env.update_stats();
            num_npcs.reset();
            size_t& errors = calculated ? battle_errors : calculation_errors;
            errors++;
            if (errors >= MAX_CONSECUTIVE_ERRORS){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
        }

        if (misses >= MAX_MISSES * shiny_values.size()){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "None of the last " + std::to_string(misses) + " " + STRING_POKEMON + " was shiny, so something is wrong. "
                "Check the shiny value, the charms and the weather, and that nothing else appears or walks around between you and the " + STRING_POKEMON + ". "
                "Some can never be shiny: the three birds of the Crown Tundra, Keldeo and the Corvisquire on Route 3.",
                env.console
            );
        }
        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY_SAFE0);
    }

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
