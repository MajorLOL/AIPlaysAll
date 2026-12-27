/*  Stats Reset - Starter
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <initializer_list>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/StartupChecks/VideoResolutionCheck.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonSV/PokemonSV_Settings.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_PokemonSummaryReader.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_StatHexagonReader.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_TutorialDetector.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_GameEntry.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryTools.h"
#include "PokemonSV_StatsResetStarter.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonSV{

using namespace Pokemon;


//  This many errors in a row stop the program.
constexpr size_t STARTER_MAX_ERRORS = 3;
//  Read the page this many times before it counts as unreadable.
constexpr size_t STARTER_MAX_READS = 3;



BaseStats reset_starter_base_stats(ResetStarter starter){
    //  https://pokemondb.net/pokedex/stats/gen9
    switch (starter){
    case ResetStarter::Sprigatito:  return {40, 61, 54, 45, 45, 65};
    case ResetStarter::Fuecoco:     return {67, 45, 59, 63, 40, 36};
    case ResetStarter::Quaxly:      return {55, 65, 45, 50, 45, 50};
    }
    return {};
}

NatureCheckerValue nature_from_adjustments(const NatureAdjustments& nature){
    //  The table counts the stats as: Attack, Defense, SpAtk, SpDef, Speed.
    int raised = -1;
    int lowered = -1;
    int index = 0;
    for (NatureAdjustment stat : {nature.attack, nature.defense, nature.spatk, nature.spdef, nature.speed}){
        if (stat == NatureAdjustment::POSITIVE){
            if (raised >= 0){
                return NatureCheckerValue::UnableToDetect;
            }
            raised = index;
        }
        if (stat == NatureAdjustment::NEGATIVE){
            if (lowered >= 0){
                return NatureCheckerValue::UnableToDetect;
            }
            lowered = index;
        }
        index++;
    }
    return NatureCheckerValue_helphinder_to_enum({raised, lowered});
}


namespace{

//  All natures that a filter can ask for, to see if an unread nature matters.
const std::initializer_list<NatureCheckerValue> ALL_NATURES{
    NatureCheckerValue::Neutral,
    NatureCheckerValue::Bold,
    NatureCheckerValue::Modest,
    NatureCheckerValue::Calm,
    NatureCheckerValue::Timid,
    NatureCheckerValue::Lonely,
    NatureCheckerValue::Mild,
    NatureCheckerValue::Gentle,
    NatureCheckerValue::Hasty,
    NatureCheckerValue::Adamant,
    NatureCheckerValue::Impish,
    NatureCheckerValue::Careful,
    NatureCheckerValue::Jolly,
    NatureCheckerValue::Naughty,
    NatureCheckerValue::Lax,
    NatureCheckerValue::Rash,
    NatureCheckerValue::Naive,
    NatureCheckerValue::Brave,
    NatureCheckerValue::Relaxed,
    NatureCheckerValue::Quiet,
    NatureCheckerValue::Sassy,
};

bool fits(const StatsHuntIvRangeFilterTable& filters, NatureCheckerValue nature, const IvRanges& ivs){
    return filters.get_action(false, StatsHuntGenderFilter::Any, nature, ivs) != StatsHuntAction::Discard;
}

}


StarterVerdict judge_starter(
    IvRanges& ranges,
    const StatsHuntIvRangeFilterTable& filters,
    ResetStarter starter, const StarterReads& reads
){
    ranges = IvRanges();
    if (reads.level >= 0 && reads.level != RESET_STARTER_LEVEL){
        return StarterVerdict::NOT_THIS_STARTER;
    }

    NatureCheckerValue nature = reads.nature_read
        ? nature_from_adjustments(reads.nature)
        : NatureCheckerValue::UnableToDetect;

    //  Without the nature the stats say too little about the IVs.
    if (nature != NatureCheckerValue::UnableToDetect){
        ranges = calc_iv_ranges(
            reset_starter_base_stats(starter), RESET_STARTER_LEVEL, EVs(),
            reads.stats, reads.nature
        );
    }

    //  "possible": what it can still be, with everything that was not read.
    IvRanges possible = ranges;
    bool everything_read = true;
    bool impossible_stat = false;
    auto complete = [&](IvRange& range, int16_t stat){
        if (range.low >= 0){
            return;
        }
        everything_read = false;
        if (nature != NatureCheckerValue::UnableToDetect && stat >= 0){
            impossible_stat = true;
        }
        range = IvRange{0, 31};
    };
    complete(possible.hp, reads.stats.hp);
    complete(possible.attack, reads.stats.attack);
    complete(possible.defense, reads.stats.defense);
    complete(possible.spatk, reads.stats.spatk);
    complete(possible.spdef, reads.stats.spdef);
    complete(possible.speed, reads.stats.speed);

    //  A stat that this starter can't have: another starter was taken, or a
    //  digit was misread. Either way the other numbers are not to be trusted.
    if (impossible_stat){
        return StarterVerdict::NOT_THIS_STARTER;
    }

    if (nature == NatureCheckerValue::UnableToDetect){
        for (NatureCheckerValue value : ALL_NATURES){
            if (fits(filters, value, possible)){
                return StarterVerdict::UNREADABLE;
            }
        }
        return StarterVerdict::DISCARD;
    }

    if (!fits(filters, nature, possible)){
        return StarterVerdict::DISCARD;
    }
    if (everything_read || fits(filters, nature, ranges)){
        return StarterVerdict::KEEP;
    }
    return StarterVerdict::UNREADABLE;
}



StatsResetStarter_Descriptor::StatsResetStarter_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonSV:StatsResetStarter",
        STRING_POKEMON + " SV", "Stats Reset - Starter",
        "",
        "Take your first partner " + STRING_POKEMON + " again and again until it has the nature and the stats that you want. "
        "It can never be shiny: the game does not allow it.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
struct StatsResetStarter_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , matches(m_stats["Matches"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Matches");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& matches;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> StatsResetStarter_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


StatsResetStarter::StatsResetStarter()
    : STARTER(
        "<b>Starter:</b><br>"
        "Stand right in front of this one in Nemona's house, facing it, and save there. Turn Autosave off first.<br>"
        "The program does not save: do that yourself when it has found a good one.",
        {
            {ResetStarter::Sprigatito,  "sprigatito",   "Sprigatito"},
            {ResetStarter::Fuecoco,     "fuecoco",      "Fuecoco"},
            {ResetStarter::Quaxly,      "quaxly",       "Quaxly"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        ResetStarter::Sprigatito
    )
    , FILTERS(
        "<b>Stop Conditions:</b><br>"
        "The program stops when the starter fits one of these lines.<br>"
        "The IVs are calculated from the stats. At level 5 a stat shows at most three groups of IVs "
        "(such as 0-17 and 18-31), and a line fits when its range overlaps with the group. "
        "So 31 means \"in the best group\", not a sure 31.",
        {
            .action = false,
            .shiny = false,
            .gender = false,
            .nature = true,
        }
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    {
        std::vector<std::unique_ptr<EditableTableRow>> ret;
        auto row = std::make_unique<StatsHuntIvRangeFilterRow>(FILTERS);
        row->misc.nature.set(NatureCheckerFilter::Adamant);
        row->iv_atk.set(31, 31);
        ret.emplace_back(std::move(row));
        FILTERS.set_default(std::move(ret));
        FILTERS.restore_defaults();
    }

    PA_ADD_STATIC(CALCULATED_IVS);
    PA_ADD_OPTION(STARTER);
    PA_ADD_OPTION(FILTERS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}
std::string StatsResetStarter::check_validity() const{
    if (FILTERS.current_rows() == 0){
        return "Add at least one line to the stop conditions.";
    }
    return SingleSwitchProgramInstance::check_validity();
}


void StatsResetStarter::take_starter(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  The same steps as Auto Story after it walked to the starter
    //  (checkpoint_03 of PokemonSV_AutoStory_Segment_01.cpp).
    env.log("Choosing the starter...");
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    clear_dialog(env.console, context, ClearDialogMode::STOP_PROMPT, 20, {CallbackEnum::PROMPT_DIALOG});

    env.log("Accepting the starter...");
    pbf_press_button(context, BUTTON_A, 160ms, 840ms);
    clear_dialog(env.console, context, ClearDialogMode::STOP_PROMPT, 20, {CallbackEnum::PROMPT_DIALOG});

    env.log("No nickname...");
    pbf_mash_button(context, BUTTON_B, 800ms);
    clear_dialog(env.console, context, ClearDialogMode::STOP_OVERWORLD, 20, {CallbackEnum::OVERWORLD});

    //  The first X after this shows the tutorial of Auto Heal.
    context.wait_for_all_requests();
    TutorialWatcher tutorial;
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [](ProControllerContext& context){
            for (int i = 0; i < 10; i++){
                pbf_press_button(context, BUTTON_X, 160ms, 2000ms);
            }
        },
        {tutorial}
    );
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The tutorial that comes after the choice of the starter did not appear.",
            env.console
        );
    }
    clear_tutorial(env.console, context);
    press_Bs_to_back_to_overworld(env.program_info(), env.console, context);
}

void StatsResetStarter::open_stats_page(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  This presses A on the first Pokemon, which opens its small menu.
    enter_menu_from_overworld(env.program_info(), env.console, context, 0, MenuSide::LEFT);
    context.wait_for_all_requests();

    //  "Check summary" is the first line of that menu.
    PokemonSummaryWatcher summary(COLOR_MAGENTA);
    int ret = run_until<ProControllerContext>(
        env.console, context,
        [](ProControllerContext& context){
            for (int i = 0; i < 3; i++){
                pbf_press_button(context, BUTTON_A, 160ms, 4840ms);
            }
        },
        {summary}
    );
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "The summary of the starter did not open.",
            env.console
        );
    }
    context.wait_for(std::chrono::milliseconds(500));

    //  The page with the stats is the next one to the right.
    pbf_press_dpad(context, DPAD_RIGHT, 160ms, 1840ms);
    context.wait_for_all_requests();
}

bool StatsResetStarter::check_starter(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  The boxes of this reader were made for Pokemon with stats of three
    //  digits. That they also fit the two digits (HP: "20/20") and the one digit
    //  of a level 5 Pokemon was not checked on a real picture. A read that
    //  can't be right is never used: see judge_starter().
    SummaryStatsReader reader;
    VideoOverlaySet overlays(env.console.overlay());
    reader.make_overlays(overlays);

    StarterVerdict verdict = StarterVerdict::UNREADABLE;
    for (size_t attempt = 0; attempt < STARTER_MAX_READS; attempt++){
        if (attempt > 0){
            context.wait_for(std::chrono::seconds(1));
        }
        VideoSnapshot snapshot = env.console.video().snapshot();
        if (!snapshot){
            continue;
        }

        StarterReads reads;
        reads.level = reader.read_level(env.logger(), snapshot);
        reads.stats = reader.read_stats(env.logger(), snapshot);
        try{
            reads.nature = reader.read_nature(env.logger(), snapshot);
            reads.nature_read = true;
        }catch (OperationFailedException&){
            env.log("The nature could not be read.", COLOR_RED);
        }

        IvRanges ranges;
        verdict = judge_starter(ranges, FILTERS, STARTER, reads);
        CALCULATED_IVS.set(ranges);

        switch (verdict){
        case StarterVerdict::KEEP:
            env.log("The starter fits the stop conditions.", COLOR_BLUE);
            return true;
        case StarterVerdict::DISCARD:
            env.log("The starter does not fit the stop conditions.");
            return false;
        case StarterVerdict::UNREADABLE:
            env.log("The starter may fit, but not everything could be read.", COLOR_RED);
            break;
        case StarterVerdict::NOT_THIS_STARTER:
            env.log("These numbers don't belong to this starter at level 5.", COLOR_RED);
            break;
        }
    }

    //  Stop here and leave the summary open. A reset could throw away a good one.
    if (verdict == StarterVerdict::NOT_THIS_STARTER){
        throw UserSetupError(
            env.logger(),
            "The stats on the summary don't belong to the chosen starter at level 5. "
            "Check the option \"Starter\". The game was not reset."
        );
    }
    throw UserSetupError(
        env.logger(),
        "The stats of the starter could not be read, and it may be a good one. "
        "Look at the summary yourself. The game was not reset."
    );
}


void StatsResetStarter::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    assert_16_9_720p_min(env.logger(), env.console);
    StatsResetStarter_Descriptor::Stats& stats = env.current_stats<StatsResetStarter_Descriptor::Stats>();

    //  Connect the controller. (L does nothing in front of the starters.)
    require_player(env.console, context, BUTTON_L);

    size_t errors_in_a_row = 0;
    while (true){
        env.update_stats();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        try{
            take_starter(env, context);
            open_stats_page(env, context);
            if (check_starter(env, context)){
                break;
            }
            errors_in_a_row = 0;
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            errors_in_a_row++;
            if (errors_in_a_row >= STARTER_MAX_ERRORS){
                throw;
            }
            e.send_recoverable_error_notif_and_telemetry_report(env, NOTIFICATION_ERROR_RECOVERABLE);
        }

        //  Nothing was saved, so this puts the player in front of the starter again.
        stats.resets++;
        env.update_stats();
        pbf_press_button(context, BUTTON_HOME, 160ms, GameSettings::instance().GAME_TO_HOME_DELAY1);
        reset_game_from_home(env.program_info(), env.console, context, 5000ms);
    }

    stats.matches++;
    env.update_stats();
    auto snapshot = env.console.video().snapshot();
    GO_HOME_WHEN_DONE.run_end_of_program(context);
    send_program_finished_notification(
        env, NOTIFICATION_PROGRAM_FINISH,
        "Save the game yourself to keep this starter.\n"
        "HP: " + (std::string)CALCULATED_IVS.hp + "\n" +
        "Atk: " + (std::string)CALCULATED_IVS.atk + "\n" +
        "Def: " + (std::string)CALCULATED_IVS.def + "\n" +
        "SpAtk: " + (std::string)CALCULATED_IVS.spatk + "\n" +
        "SpDef: " + (std::string)CALCULATED_IVS.spdef + "\n" +
        "Speed: " + (std::string)CALCULATED_IVS.speed,
        snapshot,
        true
    );
}



//
//  Unit tests
//

namespace{

NatureAdjustments make_nature(int raised, int lowered){
    auto adjust = [&](int index){
        return index == raised ? NatureAdjustment::POSITIVE
            : index == lowered ? NatureAdjustment::NEGATIVE
            : NatureAdjustment::NEUTRAL;
    };
    return {adjust(0), adjust(1), adjust(2), adjust(3), adjust(4)};
}

//  The stats that the game shows for a starter with the same IV everywhere.
StarterReads make_reads(ResetStarter starter, uint8_t iv, int raised, int lowered){
    BaseStats base = reset_starter_base_stats(starter);
    StarterReads ret;
    ret.level = RESET_STARTER_LEVEL;
    ret.nature_read = true;
    ret.nature = make_nature(raised, lowered);
    const uint8_t level = RESET_STARTER_LEVEL;
    ret.stats.hp        = (int16_t)calc_stats_hp(base.hp, level, iv, 0);
    ret.stats.attack    = (int16_t)calc_stats_nonhp(base.attack, level, iv, 0, ret.nature.attack);
    ret.stats.defense   = (int16_t)calc_stats_nonhp(base.defense, level, iv, 0, ret.nature.defense);
    ret.stats.spatk     = (int16_t)calc_stats_nonhp(base.spatk, level, iv, 0, ret.nature.spatk);
    ret.stats.spdef     = (int16_t)calc_stats_nonhp(base.spdef, level, iv, 0, ret.nature.spdef);
    ret.stats.speed     = (int16_t)calc_stats_nonhp(base.speed, level, iv, 0, ret.nature.speed);
    return ret;
}

class UnitTest_StatsResetStarter : public UnitTest{
public:
    UnitTest_StatsResetStarter()
        : UnitTest("PokemonSV::StatsResetStarter")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope& scope) const override;
};

UnitTestResult UnitTest_StatsResetStarter::run(Logger&, CancellableScope&) const{
    const int ATK = 0, SPATK = 2, SPEED = 4;

    //  Natures.
    if (nature_from_adjustments(make_nature(ATK, SPATK)) != NatureCheckerValue::Adamant){
        return "Attack up, Sp. Atk down is Adamant.";
    }
    if (nature_from_adjustments(make_nature(SPEED, ATK)) != NatureCheckerValue::Timid){
        return "Speed up, Attack down is Timid.";
    }
    if (nature_from_adjustments(make_nature(-1, -1)) != NatureCheckerValue::Neutral){
        return "No change is a neutral nature.";
    }
    if (nature_from_adjustments(make_nature(ATK, -1)) != NatureCheckerValue::UnableToDetect){
        return "One changed stat is no nature.";
    }

    //  The base stats of each starter add up to 310.
    for (ResetStarter starter : {ResetStarter::Sprigatito, ResetStarter::Fuecoco, ResetStarter::Quaxly}){
        BaseStats base = reset_starter_base_stats(starter);
        if (base.hp + base.attack + base.defense + base.spatk + base.spdef + base.speed != 310){
            return "The base stats of a starter don't add up to 310.";
        }
    }

    StatsHuntIvRangeFilterTable filters("", {.action = false, .shiny = false, .gender = false, .nature = true});
    IvRanges ranges;

    //  No lines: nothing fits.
    StarterReads best = make_reads(ResetStarter::Sprigatito, 31, ATK, SPATK);
    if (judge_starter(ranges, filters, ResetStarter::Sprigatito, best) != StarterVerdict::DISCARD){
        return "Without a line nothing may fit.";
    }

    //  Adamant with the best group of Attack.
    {
        std::vector<std::unique_ptr<EditableTableRow>> rows;
        auto row = std::make_unique<StatsHuntIvRangeFilterRow>(filters);
        row->misc.nature.set(NatureCheckerFilter::Adamant);
        row->iv_atk.set(31, 31);
        rows.emplace_back(std::move(row));
        filters.set_default(std::move(rows));
        filters.restore_defaults();
    }

    if (judge_starter(ranges, filters, ResetStarter::Sprigatito, best) != StarterVerdict::KEEP){
        return "Adamant with Attack 31 must be kept.";
    }
    if (ranges.attack.low != 18 || ranges.attack.high != 31){
        return "Attack 31 of Sprigatito shows as 18-31, not as "
            + std::to_string(ranges.attack.low) + "-" + std::to_string(ranges.attack.high) + ".";
    }
    if (judge_starter(
        ranges, filters, ResetStarter::Sprigatito,
        make_reads(ResetStarter::Sprigatito, 17, ATK, SPATK)
    ) != StarterVerdict::DISCARD){
        return "Attack 17 is in the lower group.";
    }
    if (judge_starter(
        ranges, filters, ResetStarter::Sprigatito,
        make_reads(ResetStarter::Sprigatito, 31, SPEED, SPATK)
    ) != StarterVerdict::DISCARD){
        return "Jolly is not Adamant.";
    }

    //  Something that no line asks for was not read.
    {
        StarterReads reads = best;
        reads.stats.hp = -1;
        reads.level = -1;
        if (judge_starter(ranges, filters, ResetStarter::Sprigatito, reads) != StarterVerdict::KEEP){
            return "An unread stat that no line asks for does not matter.";
        }
    }
    //  Something that matters was not read.
    {
        StarterReads reads = best;
        reads.stats.attack = -1;
        if (judge_starter(ranges, filters, ResetStarter::Sprigatito, reads) != StarterVerdict::UNREADABLE){
            return "Without its Attack the starter may be a good one.";
        }
        reads = make_reads(ResetStarter::Sprigatito, 31, SPEED, SPATK);
        reads.stats.attack = -1;
        if (judge_starter(ranges, filters, ResetStarter::Sprigatito, reads) != StarterVerdict::DISCARD){
            return "With another nature it can't be a good one.";
        }
    }
    {
        StarterReads reads = best;
        reads.nature_read = false;
        if (judge_starter(ranges, filters, ResetStarter::Sprigatito, reads) != StarterVerdict::UNREADABLE){
            return "Without its nature the starter may be a good one.";
        }
    }

    //  Not this Pokemon.
    {
        StarterReads reads = best;
        reads.level = 15;
        if (judge_starter(ranges, filters, ResetStarter::Sprigatito, reads) != StarterVerdict::NOT_THIS_STARTER){
            return "The starter has level 5.";
        }
    }
    if (judge_starter(
        ranges, filters, ResetStarter::Sprigatito,
        make_reads(ResetStarter::Fuecoco, 31, ATK, SPATK)
    ) != StarterVerdict::NOT_THIS_STARTER){
        return "The stats of Fuecoco don't belong to Sprigatito.";
    }

    //  Every IV must be in its own calculated range, for each starter and nature.
    for (ResetStarter starter : {ResetStarter::Sprigatito, ResetStarter::Fuecoco, ResetStarter::Quaxly}){
        for (int raised = -1; raised < 5; raised++){
            for (int lowered = -1; lowered < 5; lowered++){
                if ((raised < 0) != (lowered < 0) || (raised >= 0 && raised == lowered)){
                    continue;
                }
                for (uint8_t iv = 0; iv < 32; iv++){
                    StarterReads reads = make_reads(starter, iv, raised, lowered);
                    if (judge_starter(ranges, filters, starter, reads) == StarterVerdict::NOT_THIS_STARTER){
                        return "A real starter was refused at IV " + std::to_string(iv) + ".";
                    }
                    for (const IvRange& range : {ranges.hp, ranges.attack, ranges.defense, ranges.spatk, ranges.spdef, ranges.speed}){
                        if (range.low > iv || range.high < iv){
                            return "IV " + std::to_string(iv) + " is outside of its range.";
                        }
                    }
                }
            }
        }
    }

    return true;
}

}

void add_tests_StatsResetStarter(UnitTestDatabase& database){
    database.add<UnitTest_StatsResetStarter>();
}



}
}
}
