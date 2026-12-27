/*  Shiny Value Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 *  AIPlaysAll: finds the number of a save that decides which Pokemon are shiny in it.
 *
 *  It reads the RNG state after a shiny was caught, goes back to when the game made that shiny, and
 *  sees which shiny value made it shiny.
 */

#include <algorithm>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_Settings.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_GameEntry.h"
#include "PokemonSwSh_BasicRNG.h"
#include "PokemonSwSh_ShinyValueFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSwSh{

using namespace Pokemon;


namespace{

//  A thunderstorm uses about 17 million random numbers in a day.
const size_t MAX_ADVANCES_BACK = 50'000'000;

//  A fixed spawn that is in view when the game starts is made in the first advances.
const size_t MAX_ADVANCES_BY_RESETTING = 10'000;

const size_t MAX_VALUES_SHOWN = 50;


ObservedShiny::Range judge_to_range(IvJudgeFilter judge){
    switch (judge){
    case IvJudgeFilter::Anything:
        return {0, 31};
    case IvJudgeFilter::NoGood:
        return {0, 0};
    case IvJudgeFilter::Decent:
        return {1, 15};
    case IvJudgeFilter::PrettyGood:
        return {16, 25};
    case IvJudgeFilter::VeryGood:
        return {26, 29};
    case IvJudgeFilter::Fantastic:
        return {30, 30};
    case IvJudgeFilter::Best:
        return {31, 31};
    }
    return {0, 31};
}

}



ShinyValueFinder_Descriptor::ShinyValueFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSwSh:ShinyValueFinder",
        STRING_POKEMON + " SwSh", "Shiny Value Finder",
        "Programs/PokemonSwSh/ShinyValueFinder.html",
        "Find the shiny value of your save from one shiny that you just caught. Overworld Shiny RNG needs it.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct ShinyValueFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : values(m_stats["Shiny Values Left"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Shiny Values Left", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& values;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> ShinyValueFinder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



ShinyValueFinder::ShinyValueFinder()
    : m_about(
        "<b>What you need:</b><br>"
        "A shiny that you just caught in the wild with this save, and the game must not have been closed since it appeared. "
        "It must not have had a golden aura. Shinies from an egg, a raid, a trade or a gift do not work.<br>"
        "The judge in the boxes, which you get in the Battle Tower after the story, or the exact IVs of the shiny.<br>"
        "The easiest way: have an Orbeetle that is not shiny as the first of your party. "
        "Save on the exact spot of a " + STRING_POKEMON + " that always stands in the same place, so that it attacks you when the game starts. "
        "Run <i>Shiny Hunt Autonomous - Strong Spawn</i> until it stops at a shiny, and catch that one. The page of that program has the exact steps.<br>"
        "Then look at its summary and the judge, fill in what you see below, open the party menu, put the cursor on Orbeetle and start this program. "
        "It takes about 7 minutes.<br>"
        "You need this once per save.<br>"
        "Not tested on a console yet."
    )
    , SOURCE(
        "<b>Find It From:</b>",
        {
            {Source::NEW_SHINY,     "new-shiny",    "A shiny that you just caught"},
            {Source::SAME_SHINY,    "same-shiny",   "The same shiny once more, with the RNG state at the bottom"},
            {Source::TRAINER_IDS,   "trainer-ids",  "Your Trainer ID and Secret ID"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Source::NEW_SHINY
    )
    , m_shiny("<font size=4><b>The Shiny</b></font>")
    , FOUND(
        "<b>How You Found It:</b>",
        {
            {Found::BY_RESETTING,   "by-resetting", "It was there when the game started (Shiny Hunt Autonomous - Strong Spawn)"},
            {Found::OTHER,          "other",        "Another way in the wild"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Found::BY_RESETTING
    )
    , SPAWN(
        "<b>" + STRING_POKEMON + ":</b><br>A few differ from the others. Is it one of these?",
        FixedSpawnType_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        FixedSpawnType::ORDINARY
    )
    , NATURE(
        "<b>Nature:</b>",
        NatureCheckerFilter_Database(),
        LockMode::LOCK_WHILE_RUNNING,
        NatureCheckerFilter::Any
    )
    , GENDER(
        "<b>Gender:</b>",
        {
            {Gender::MALE,      "male",     "Male"},
            {Gender::FEMALE,    "female",   "Female"},
            {Gender::UNKNOWN,   "unknown",  "None, or the species always has the same one"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Gender::UNKNOWN
    )
    , ABILITY(
        "<b>Ability:</b><br>Is it the first or the second ability of the species? A species with one ability: I do not know.",
        {
            {Ability::FIRST,    "first",    "First"},
            {Ability::SECOND,   "second",   "Second"},
            {Ability::UNKNOWN,  "unknown",  "I do not know"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Ability::UNKNOWN
    )
    , IV_HP("<b>HP:</b>")
    , IV_ATK("<b>Attack:</b>")
    , IV_DEF("<b>Defense:</b>")
    , IV_SPATK("<b>Sp. Atk:</b>")
    , IV_SPDEF("<b>Sp. Def:</b>")
    , IV_SPEED("<b>Speed:</b>")
    , EXACT_IVS(
        false,
        "<b>Exact IVs:</b><br>Only if you know them: HP/Attack/Defense/Sp. Atk/Sp. Def/Speed. They replace what the judge says and leave fewer shiny values. Type x for one that you do not know: the program then uses the judge for it.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "31/4/20-22/x/6/29"
    )
    , EARLIER_VALUES(
        false,
        "<b>Shiny Values From an Earlier Shiny:</b><br>Only when you have a second shiny: paste the list of the first one here, and the program keeps those that fit both.",
        LockMode::LOCK_WHILE_RUNNING,
        "", ""
    )
    , m_ids("<font size=4><b>Trainer ID and Secret ID</b></font> (only if you chose them above)")
    , TRAINER_ID(
        "<b>Trainer ID:</b><br>The 6 digits on your League Card.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 999999
    )
    , SECRET_ID(
        "<b>Secret ID:</b><br>4 digits. The game does not show it, other tools for the game do. If you do not know it, find the shiny value from a shiny.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 4294
    )
    , m_result("<font size=4><b>Result</b></font>")
    , SHINY_VALUES(
        false,
        "<b>Shiny Value:</b><br>The program fills this in. Copy it to <i>Overworld Shiny RNG</i>.",
        LockMode::LOCK_WHILE_RUNNING,
        "", ""
    )
    , STATE(
        false,
        "<b>RNG State:</b><br>The program fills this in. With it you can calculate again if you typed something wrong above.",
        LockMode::LOCK_WHILE_RUNNING,
        "", ""
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
    , m_advanced_options(
        "<font size=4><b>Advanced Options:</b> You should not need to touch anything below here.</font>"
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
    PA_ADD_OPTION(SOURCE);

    PA_ADD_STATIC(m_shiny);
    PA_ADD_OPTION(FOUND);
    PA_ADD_OPTION(SPAWN);
    PA_ADD_OPTION(NATURE);
    PA_ADD_OPTION(GENDER);
    PA_ADD_OPTION(ABILITY);
    PA_ADD_OPTION(IV_HP);
    PA_ADD_OPTION(IV_ATK);
    PA_ADD_OPTION(IV_DEF);
    PA_ADD_OPTION(IV_SPATK);
    PA_ADD_OPTION(IV_SPDEF);
    PA_ADD_OPTION(IV_SPEED);
    PA_ADD_OPTION(EXACT_IVS);
    PA_ADD_OPTION(EARLIER_VALUES);

    PA_ADD_STATIC(m_ids);
    PA_ADD_OPTION(TRAINER_ID);
    PA_ADD_OPTION(SECRET_ID);

    PA_ADD_STATIC(m_result);
    PA_ADD_OPTION(SHINY_VALUES);
    PA_ADD_OPTION(STATE);

    PA_ADD_OPTION(NOTIFICATIONS);

    PA_ADD_STATIC(m_advanced_options);
    PA_ADD_OPTION(SAVE_SCREENSHOTS);
    PA_ADD_OPTION(LOG_VALUES);
}


ObservedShiny ShinyValueFinder::read_options(SingleSwitchProgramEnvironment& env) const{
    ObservedShiny ret{};
    ret.spawn = to_fixed_spawn(SPAWN);

    if (NATURE == NatureCheckerFilter::Any){
        throw UserSetupError(env.console, "Choose the nature of the shiny first.");
    }
    for (uint8_t nature = 0; nature < 25; nature++){
        if (NatureChecker_filter_match(NATURE, nature_from_index(nature))){
            ret.nature = nature;
        }
    }

    switch (GENDER){
    case Gender::MALE:
        ret.male = true;
        break;
    case Gender::FEMALE:
        ret.male = false;
        break;
    case Gender::UNKNOWN:
        break;
    }
    switch (ABILITY){
    case Ability::FIRST:
        ret.ability = (uint8_t)1;
        break;
    case Ability::SECOND:
        ret.ability = (uint8_t)2;
        break;
    case Ability::UNKNOWN:
        break;
    }

    ret.ivs = {
        judge_to_range(IV_HP),
        judge_to_range(IV_ATK),
        judge_to_range(IV_DEF),
        judge_to_range(IV_SPATK),
        judge_to_range(IV_SPDEF),
        judge_to_range(IV_SPEED),
    };
    std::string exact = EXACT_IVS;
    if (!exact.empty()){
        auto ivs = parse_ivs(exact);
        if (!ivs.has_value()){
            throw UserSetupError(env.console, "\"Exact IVs\" must be 6 numbers from 0 to 31 with / between them, like 31/4/20/31/6/29.");
        }
        for (size_t c = 0; c < ret.ivs.size(); c++){
            ret.ivs[c] = ivs.value()[c].value_or(ret.ivs[c]);
        }
    }
    bool anything = std::all_of(ret.ivs.begin(), ret.ivs.end(), [](const ObservedShiny::Range& range){
        return range.min == 0 && range.max == 31;
    });
    if (anything){
        throw UserSetupError(env.console, "Choose what the judge says about the shiny first, or type its exact IVs.");
    }
    return ret;
}


std::vector<uint16_t> ShinyValueFinder::find_from_shiny(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  All that was typed is checked before 7 minutes of reading.
    const ObservedShiny shiny = read_options(env);
    std::optional<std::vector<uint16_t>> earlier = parse_shiny_values(EARLIER_VALUES);
    if (!earlier.has_value()){
        throw UserSetupError(env.console, "\"Shiny Values From an Earlier Shiny\" must be numbers from 0 to 65535 with commas between them.");
    }

    Xoroshiro128PlusState state(0, 0);
    if (SOURCE == Source::SAME_SHINY){
        try{
            size_t end = 0;
            std::string text = STATE;
            state.s0 = std::stoull(text, &end, 16);
            state.s1 = std::stoull(text.substr(end), nullptr, 16);
        }catch (std::exception&){
            throw UserSetupError(env.console, "There is no RNG state at the bottom yet. Find it from a shiny that you just caught first.");
        }
    }else{
        if (START_LOCATION.start_in_grip_menu()){
            grip_menu_connect_go_home(context);
            resume_game_back_out(
                env.console, context,
                ConsoleSettings::instance().TOLERATE_SYSTEM_UPDATE_MENU_FAST,
                1600ms
            );
        }else{
            //  Connect the controller.
            require_player(env.console, context, BUTTON_LEFT);
        }
        state = find_rng_state(env.console, context, SAVE_SCREENSHOTS, LOG_VALUES);
        if (state.s0 == 0 && state.s1 == 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "Every attack animation looks the same. An Orbeetle that is not shiny must be the first of your party, "
                "with the cursor of the party menu on it.",
                env.console
            );
        }

        //  Any 128 animations give a state. These have to fit it.
        env.log("RNG: checking the state.");
        const size_t CHECKS = 10;
        state = refind_rng_state(env.console, context, state, 0, 0, SAVE_SCREENSHOTS, LOG_VALUES, CHECKS);
        STATE.set(tostr_hex(state.s0) + " " + tostr_hex(state.s1));
    }

    ShinyValueSearch search = find_shiny_values(
        state, shiny, MAX_ADVANCES_BACK,
        FOUND == Found::BY_RESETTING ? MAX_ADVANCES_BY_RESETTING : MAX_ADVANCES_BACK
    );
    if (search.reached_boot){
        env.log("RNG: the game started " + tostr_u_commas(search.advances) + " advances ago.");
    }else{
        env.log("RNG: the start of the game is more than " + tostr_u_commas(search.advances) + " advances ago.", COLOR_ORANGE);
    }
    if (search.matches.empty()){
        SHINY_VALUES.set("");
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "Nothing fits this shiny. Check what you filled in, also at \"How You Found It\", "
            "correct it and choose \"The same shiny once more\". Or the game was closed after the shiny appeared.",
            env.console
        );
    }

    std::vector<uint16_t> values;
    for (const ShinyValueMatch& match : search.matches){
        env.log(
            "Shiny value " + std::to_string(match.shiny_value) + ": " +
            tostr_u_commas(match.advances_ago) + " advances ago."
        );
        if (!earlier->empty() && std::none_of(earlier->begin(), earlier->end(), [&](uint16_t value){
            return (value & 0xfff0) == match.shiny_value;
        })){
            continue;
        }
        if (std::find(values.begin(), values.end(), match.shiny_value) == values.end()){
            values.emplace_back(match.shiny_value);
        }
    }
    if (values.empty()){
        SHINY_VALUES.set("");
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "This shiny fits, but none of its shiny values is in \"Shiny Values From an Earlier Shiny\". "
            "One of the two was filled in wrong, or they are from different saves.",
            env.console
        );
    }
    return values;
}


void ShinyValueFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ShinyValueFinder_Descriptor::Stats& stats = env.current_stats<ShinyValueFinder_Descriptor::Stats>();

    std::vector<uint16_t> values;
    if (SOURCE == Source::TRAINER_IDS){
        std::optional<uint16_t> value = shiny_value_from_ids(TRAINER_ID, SECRET_ID);
        if (TRAINER_ID == 0 || SECRET_ID == 0){
            throw UserSetupError(env.console, "Fill in both your Trainer ID and your Secret ID. If you do not know the Secret ID, find the shiny value from a shiny.");
        }
        if (!value.has_value()){
            throw UserSetupError(env.console, "No Trainer has this Trainer ID and Secret ID. The Trainer ID has 6 digits and the Secret ID 4.");
        }
        values.emplace_back(value.value());
    }else{
        try{
            values = find_from_shiny(env, context);
        }catch (OperationFailedException&){
            stats.errors++;
            env.update_stats();
            throw;
        }
    }

    stats.values = values.size();
    env.update_stats();

    std::string message = "Shiny value: " + shiny_values_to_string(values);
    if (values.size() > MAX_VALUES_SHOWN){
        message = tostr_u_commas(values.size()) + " shiny values fit. Type exact IVs, or use a second shiny.";
    }
    SHINY_VALUES.set(shiny_values_to_string(values));
    env.log(message, COLOR_BLUE);
    env.console.overlay().add_log(message, COLOR_YELLOW);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, message);
}


}
}
}
