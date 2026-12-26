/*  BDSP SID Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <optional>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "PokemonBDSP_SidFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;


//  Waiting around in the intro moves the RNG some 460 numbers an hour, so this is almost two days.
const uint64_t MAX_DISTANCE = 20000;

//  From here on, tell the user that the match can be a coincidence.
const double DOUBTFUL_CHANCE = 0.01;

const char* const NOT_SET = "-";


SidFinder_Descriptor::SidFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:SidFinder",
        STRING_POKEMON + " BDSP", "SID Finder",
        "",
        "Find the Secret ID of a new game, from what Intro Seed Finder found and the ID No. in the game.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}


TrainerIdDisplay::TrainerIdDisplay()
    : GroupOption("Your IDs", LockMode::READ_ONLY)
    , id_no(false, "<b>ID No.:</b>", LockMode::READ_ONLY, NOT_SET, "")
    , tid(false, "<b>TID:</b>", LockMode::READ_ONLY, NOT_SET, "")
    , sid(false, "<b>SID:</b>", LockMode::READ_ONLY, NOT_SET, "")
    , certainty(false, "<b>Certainty:</b>", LockMode::READ_ONLY, NOT_SET, "")
{
    PA_ADD_STATIC(id_no);
    PA_ADD_STATIC(tid);
    PA_ADD_STATIC(sid);
    PA_ADD_STATIC(certainty);
}
void TrainerIdDisplay::set(const SidMatch& match, const std::string& how_sure){
    id_no.set(shown_id_to_string(match.id.shown()));
    tid.set(std::to_string(match.id.tid()));
    sid.set(std::to_string(match.id.sid()));
    certainty.set(how_sure);
}
void TrainerIdDisplay::reset(){
    id_no.set(NOT_SET);
    tid.set(NOT_SET);
    sid.set(NOT_SET);
    certainty.set(NOT_SET);
}


SidFinder::SidFinder()
    : HOW_TO(
        "<b>How it works:</b><br>Only for a new game: the SID of a save that is past the intro can't be found."
        "<br>1. Start a new game. While Munchlax is on screen in the intro, run Intro Seed Finder. Stay on that "
        "screen until it has finished, which takes about ten minutes."
        "<br>2. Play on and choose your character and your name. Don't close the game before that."
        "<br>3. Later, bring your ID No. on screen: open your Trainer Card, or the summary of a Pokémon that you "
        "got yourself, such as your starter. Then start this program. It only looks at the screen."
        "<br>In these games the SID only matters for shinies from eggs: whether a wild Pokémon is shiny does not "
        "depend on it."
        "<br>Not tested on a console yet."
    )
    , ID_NO(
        "<b>ID No.:</b><br>0 = read it from the screen. If that fails, type the six digits here.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 999999 // default, min, max
    )
    , SEEDS(
        false,
        "<b>PokeFinder Seeds:</b><br>Leave this empty to use the last ones that Intro Seed Finder found. "
        "For older ones, paste them from the log.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "0123456789ABCDEF FEDCBA9876543210"
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_SID("SID Candidates", true, true)
    , NOTIFICATIONS({
        &NOTIFICATION_SID,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(RESULT);
    PA_ADD_OPTION(ID_NO);
    PA_ADD_OPTION(SEEDS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


bool SidFinder::seeds_from_option() const{
    const std::string text = SEEDS;
    return text.find_first_not_of(" \t\r\n") != std::string::npos;
}

Xorshift128State SidFinder::get_state(Logger& logger) const{
    if (seeds_from_option()){
        const std::string text = SEEDS;
        const std::optional<Xorshift128State> state = parse_rng_state(text);
        if (!state){
            throw UserSetupError(
                logger,
                "PokeFinder Seeds: this is not what Intro Seed Finder writes. Paste the two seeds of 16 characters "
                "from its log, or leave the option empty."
            );
        }
        logger.log("Using the seeds from the option: " + state->to_string());
        return *state;
    }

    const std::optional<SavedIntroState> saved = load_intro_state(intro_state_file());
    if (!saved){
        throw UserSetupError(
            logger,
            "There are no seeds yet. If Intro Seed Finder did find them for this game, in an older version or in "
            "another installation, paste them from its log in the option PokeFinder Seeds. If not: start a new game, "
            "and run Intro Seed Finder while Munchlax is on screen in the intro. For a save that is past the intro "
            "this can't be done afterwards."
        );
    }
    logger.log("Using the seeds that Intro Seed Finder found at " + saved->found_at + ": " + saved->state.to_string());
    return saved->state;
}

std::vector<SidMatch> SidFinder::search_id_on_screen(
    VideoStream& stream, CancellableScope& scope,
    const Xorshift128State& state,
    std::set<uint32_t>& seen
) const{
    const size_t ATTEMPTS = 5;
    for (size_t c = 0; c < ATTEMPTS; c++){
        if (c > 0){
            scope.wait_for(1000ms);
        }
        const VideoSnapshot screen = stream.video().snapshot();
        if (!screen){
            continue;
        }
        //  The Trainer Card and the summary have it in different places. So read everything: a
        //  number that isn't the ID, such as the money, does not match the RNG.
        //  Digits look the same in every language of the game.
        std::string text = OCR::ocr_read(Language::English, screen, OCR::PageSegMode::AUTO);
        const std::set<uint32_t> numbers = six_digit_numbers(text);
        std::replace(text.begin(), text.end(), '\n', '|');
        stream.log("Numbers of six digits on the screen: " + std::to_string(numbers.size()) + ". Text: " + text);

        seen.insert(numbers.begin(), numbers.end());
        std::vector<SidMatch> matches = search_sids(state, numbers, MAX_DISTANCE);
        if (!matches.empty()){
            return matches;
        }
    }
    return {};
}


static std::string percent_to_string(double chance){
    const double percent = chance * 100;
    return percent < 0.01 ? "less than 0.01%" : tostr_fixed(percent, 2) + "%";
}

void SidFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    ConsoleHandle& console = env.console;

    //  The result of an earlier run can be of another save.
    RESULT.reset();

    const Xorshift128State state = get_state(console);

    std::set<uint32_t> shown_ids;
    std::vector<SidMatch> matches;
    const uint32_t typed_id = ID_NO;
    if (typed_id != 0){
        shown_ids.insert(typed_id);
        matches = search_sids(state, shown_ids, MAX_DISTANCE);
    }else{
        matches = search_id_on_screen(console, context, state, shown_ids);
    }

    if (matches.empty()){
        if (shown_ids.empty()){
            throw UserSetupError(
                console,
                "No number of six digits was found on the screen. Open your Trainer Card or the summary of a Pokémon "
                "that you got yourself, or type your ID No. in the option."
            );
        }
        std::string numbers;
        for (uint32_t shown_id : shown_ids){
            numbers += (numbers.empty() ? "" : ", ") + shown_id_to_string(shown_id);
        }
        throw UserSetupError(
            console,
            "This ID No. does not belong to these seeds: " + numbers + ". If that is not your ID No., type the right one in "
            "the option. If it is, the seeds are probably of another game. " + std::string(seeds_from_option()
                ? "You gave them in the option PokeFinder Seeds: empty it to use the last ones that Intro Seed Finder found."
                : "They are the last ones that Intro Seed Finder found: older ones are in its log, paste them in the "
                  "option PokeFinder Seeds."
            ) + " If the game was closed between Intro Seed Finder and choosing your character, the SID can't be found "
            "any more."
        );
    }

    for (const SidMatch& match : matches){
        const int64_t advances = match.advances;
        console.log(
            "ID No. " + shown_id_to_string(match.id.shown()) +
            ": TID " + std::to_string(match.id.tid()) + ", SID " + std::to_string(match.id.sid()) +
            " (in PKHeX: TID " + shown_id_to_string(match.id.shown()) + ", SID " + tostr_padded(4, match.id.hidden()) + "), " +
            std::to_string(advances < 0 ? -advances : advances) + " advances " + (advances < 0 ? "before" : "after") + " the seeds."
        );
    }

    const SidMatch& match = matches[0];
    const double chance = sid_coincidence_chance(match.advances, shown_ids.size());
    const bool doubtful = chance >= DOUBTFUL_CHANCE;
    const std::string how_sure =
        (doubtful ? "Doubtful, far from the seeds. " : "") +
        ("Chance of a coincidence: " + percent_to_string(chance));
    RESULT.set(match, how_sure);

    console.log("The SID is " + std::to_string(match.id.sid()) + ". " + how_sure + ".", COLOR_BLUE);
    if (doubtful){
        console.log(
            "The ID No. is far from the seeds. Unless you waited for hours in the intro, the seeds are of another game "
            "and this SID is wrong.",
            COLOR_RED
        );
    }

    send_program_notification(
        env, NOTIFICATION_SID,
        doubtful ? COLOR_RED : COLOR_BLUE,
        doubtful ? "Secret ID found, but it is doubtful" : "Secret ID found",
        {
            {"ID No.", shown_id_to_string(match.id.shown())},
            {"TID", std::to_string(match.id.tid())},
            {"SID", std::to_string(match.id.sid())},
            {"Certainty", how_sure},
        },
        ""
    );

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
