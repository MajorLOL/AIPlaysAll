/*  RSE SID Finder
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The search is the one of FireRed and LeafGreen (PokemonFRLG_SidSearch): a
 *  Pokemon gets its PID and IVs in the same way. Which SIDs go with a Trainer
 *  ID is different: possible_sids().
 *
 */

#include <algorithm>
#include <array>
#include <optional>
#include <set>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngStatsDatabase.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngTargetSearch.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_SidSearch.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_PartyMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_StatsReader.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "PokemonRSE_RngOptions.h"
#include "PokemonRSE_RngSession.h"
#include "PokemonRSE_SidFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;
using PokemonFRLG::PossibleSid;
using PokemonFRLG::ShinyForSidSearch;
using PokemonFRLG::SidSearchResult;
using PokemonFRLG::StatsOnLevel;


namespace{

const EnumDropdownDatabase<SidSource>& sid_sources(){
    static const EnumDropdownDatabase<SidSource> DATABASE({
        {SidSource::EMERALD,        "emerald",  "Emerald"},
        {SidSource::DRY_BATTERY,    "rs-dry",   "Ruby or Sapphire, started with a dry battery or without a clock"},
        {SidSource::CLOCK,          "rs-clock", "Ruby or Sapphire, started with a clock that ran"},
    });
    return DATABASE;
}

std::vector<std::string> all_species(){
    std::vector<std::string> ret;
    for (const auto& item : PokemonFRLG::frlg_rng_stats()){
        ret.emplace_back(item.first);
    }
    std::sort(ret.begin(), ret.end());
    return ret;
}

//  With "advances" 0 the number means nothing.
std::string advances_text(uint64_t advances){
    return advances == 0 ? std::string("Any number of Advances") : std::to_string(advances) + " Advances";
}

}   //  namespace



SidFinder_Descriptor::SidFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:SidFinder",
        STRING_POKEMON + " RSE", "SID Finder",
        "",
        "Find the Secret ID of the save you already have, from one shiny that you caught in it. Ruby, Sapphire and Emerald. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct SidFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : rare_candies(m_stats["Rare Candies"])
        , sids_left(m_stats["SIDs Left"])
    {
        m_display_order.emplace_back("Rare Candies");
        m_display_order.emplace_back("SIDs Left", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& rare_candies;
    std::atomic<uint64_t>& sids_left;
};
std::unique_ptr<StatsTracker> SidFinder_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


SidFinder::SidFinder()
    : HOW_TO(
        "<b>What you need:</b><br>A shiny that you caught in this save, as the last one in your party. "
        "Stand still in the game with no menu open."
        "<br>It must not have battled since you caught it. A shiny from an egg or a trade does not work, and neither do "
        "the Latias and Latios that roam."
        "<br>The higher its level, the more its stats tell. Below level 70 you usually need some Rare Candies: "
        "about 10 to 15 for level 5, 5 to 10 for level 20, 3 for level 50."
        "<br><b>Rare Candies:</b> open the bag, put the cursor on RARE CANDY and close the bag again. The game remembers "
        "that place, and the program uses what the cursor is on."
        "<br>Save the game before you start. The program itself does not save: reset the game afterwards and you have "
        "your Rare Candies back."
        "<br>Always 8 SIDs give exactly the same shinies. The program shows the likeliest of the 8: use that one in "
        "the other RNG programs."
        "<br>Not tested on a console yet."
    )
    , GAME(
        "<b>Game:</b><br>How the game was when this save was started.",
        sid_sources(),
        LockMode::LOCK_WHILE_RUNNING,
        SidSource::EMERALD
    )
    , LANGUAGE("<b>Game Language:</b>", rng_languages(), LockMode::LOCK_WHILE_RUNNING, true)
    , SPECIES("<b>Which Pokémon it is:</b>", all_species(), "zigzagoon")
    , ORIGIN(
        "<b>Where the shiny comes from:</b>",
        {
            {Origin::WILD,      "wild",     "Wild: grass, cave, water, fishing or the Safari Zone"},
            {Origin::STATIC,    "static",   "A gift, a starter or a fossil, or it stood on the map (like Rayquaza)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Origin::WILD
    )
    , MAX_RARE_CANDIES(
        "<b>Max Rare Candies:</b><br>"
        "The number of Rare Candies in your bag, or fewer. It stops as soon as it knows enough.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 95 // default, min, max
    )
    , EARLIER_SIDS(
        "<b>SIDs from an earlier shiny:</b><br>"
        "Only when the program left more than one SID and you have a second shiny: paste the list of the first one here, "
        "and it keeps those that fit both. Otherwise leave this empty.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "1020 Advances (97%): 4161"
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_SIDS("SID Candidates", true, true)
    , NOTIFICATIONS({
        &NOTIFICATION_SIDS,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(SIDS_DISPLAY);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(SPECIES);
    PA_ADD_OPTION(ORIGIN);
    PA_ADD_OPTION(MAX_RARE_CANDIES);
    PA_ADD_OPTION(EARLIER_SIDS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

//  A summary that was read completely, with the experience points. Ends on its second page.
struct ShinySummary{
    SummaryReading reading;
    std::optional<uint32_t> experience;
};

std::optional<uint32_t> read_experience(const ImageViewRGB32& screen, bool emerald){
    //  Up to 7 digits, right-aligned: Emerald at x = 236, Ruby and Sapphire at 232.
    const ImageFloatBox area = emerald ? ImageFloatBox(190, 113, 48, 15) : ImageFloatBox(180, 112, 54, 15);
    const std::vector<std::string> numbers = read_gba_numbers(screen, area, emerald, false);
    if (numbers.size() != 1 || numbers[0].size() > 7){
        return std::nullopt;
    }
    return static_cast<uint32_t>(std::stoul(numbers[0]));
}

ShinySummary read_shiny(ConsoleHandle& console, ProControllerContext& context, RngSession& session, bool emerald){
    ShinySummary ret;
    std::optional<SummaryReading> reading;
    for (int tries = 0; tries < 3 && !reading; tries++){
        if (tries > 0){
            pbf_mash_button(context, BUTTON_B, 5000ms);
        }
        if (session.open_newest_summary()){
            reading = session.read_summary();
        }
    }
    if (!reading){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Could not read the summary of the last Pokemon in the party. No SIDs are given, because one wrong number gives "
            "wrong SIDs. Check that Game and Game Language are right, that the picture is sharp, and that no menu was open.",
            console
        );
    }
    ret.reading = std::move(*reading);
    //  The same twice.
    std::optional<uint32_t> last;
    for (int look = 0; look < 6 && !ret.experience; look++){
        const VideoSnapshot screen = console.video().snapshot();
        const std::optional<uint32_t> now = screen ? read_experience(screen, emerald) : std::nullopt;
        if (now && now == last){
            ret.experience = now;
        }
        last = now;
        context.wait_for(200ms);
    }
    return ret;
}

//  Uses what the cursor of the bag is on, for the last Pokemon in the party.
//  Ends in the START menu. False: it did not get to the party.
bool use_rare_candy(ConsoleHandle& console, ProControllerContext& context, RngSession& session){
    pbf_mash_button(context, BUTTON_B, 4000ms);
    if (!session.open_start_menu(StartMenuSlot::BAG)){
        return false;
    }
    //  The bag, the choices for the item, and USE, the first of them.
    pbf_press_button(context, BUTTON_A, 100ms, 2400ms);
    pbf_press_button(context, BUTTON_A, 100ms, 900ms);
    pbf_press_button(context, BUTTON_A, 100ms, 0ms);
    context.wait_for_all_requests();
    PartyMenuWatcher party(COLOR_RED);
    if (wait_until(console, context, 6000ms, {party}) < 0){
        console.log("The party did not open to use the item on a Pokemon.", COLOR_RED);
        return false;
    }
    context.wait_for(700ms);
    //  The cursor is where it was, on the last one. Or on the first: up is CANCEL, and up again the last one.
    const VideoSnapshot screen = console.video().snapshot();
    if (screen && PartySlotDetector(COLOR_YELLOW, PartySlot::ONE).detect(screen)){
        pbf_press_dpad(context, DPAD_UP, 100ms, 300ms);
        pbf_press_dpad(context, DPAD_UP, 100ms, 300ms);
    }
    pbf_press_button(context, BUTTON_A, 100ms, 1400ms);
    context.wait_for_all_requests();

    //  B through the texts: no evolution, and no new move for one of its four. Then two questions come by turns: "Delete a
    //  move to make room?" (B: no) and "Stop learning?" (A: yes). Every fifth time the turns shift, in case one was missed.
    //  An A on the wrong one only opens the list of moves. No question is seen there, so B leaves it without forgetting one.
    StartMenuDetector start_menu(COLOR_GREEN);
    StartMenuDetector early_menu(COLOR_GREEN, StartMenuState::PRE_POKENAV);
    ConfirmSlotDetector question(COLOR_RED, ConfirmSlot::YES);
    int questions = 0;
    for (int c = 0; c < 80; c++){
        const VideoSnapshot now = console.video().snapshot();
        if (now && (start_menu.detect(now) || early_menu.detect(now))){
            return true;
        }
        const bool asked = now && question.detect(now);
        questions += asked ? 1 : 0;
        const bool stop_learning = asked && (questions % 5 == 2 || questions % 5 == 4);
        if (asked){
            context.wait_for(300ms);
        }
        pbf_press_button(context, stop_learning ? BUTTON_A : BUTTON_B, 100ms, 800ms);
        context.wait_for_all_requests();
    }
    console.log("The START menu did not come back after the bag.", COLOR_RED);
    return false;
}

bool all_ivs_known(const IvRanges& ivs){
    const std::array<IvRange, 6> ranges{ivs.hp, ivs.attack, ivs.defense, ivs.spatk, ivs.spdef, ivs.speed};
    return std::all_of(ranges.begin(), ranges.end(), [](const IvRange& range){
        return range.low >= 0 && range.low == range.high;
    });
}
bool all_ivs_possible(const IvRanges& ivs){
    const std::array<IvRange, 6> ranges{ivs.hp, ivs.attack, ivs.defense, ivs.spatk, ivs.spdef, ivs.speed};
    return std::all_of(ranges.begin(), ranges.end(), [](const IvRange& range){
        return range.low >= 0;
    });
}

BaseStats base_stats_of(const std::string& species, bool emerald){
    if (species == "deoxys"){
        //  Emerald has the Speed Forme, Ruby and Sapphire the Normal Forme.
        return emerald ? BaseStats{50, 95, 90, 95, 90, 180} : BaseStats{50, 150, 50, 150, 50, 150};
    }
    return PokemonFRLG::frlg_rng_stats().get_throw(species).base_stats;
}

std::vector<std::pair<std::string, std::string>> sid_messages(const std::vector<PossibleSid>& sids){
    std::vector<std::pair<std::string, std::string>> messages;
    for (const PossibleSid& sid : sids){
        const int percent = static_cast<int>(sid.share * 100 + 0.5);
        messages.emplace_back(
            advances_text(sid.advances) + " (" + (percent > 0 ? std::to_string(percent) : "<1") + "%)",
            std::to_string(sid.sid)
        );
    }
    return messages;
}

}   //  namespace


void SidFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SidFinder_Descriptor::Stats& stats = env.current_stats<SidFinder_Descriptor::Stats>();
    ConsoleHandle& console = env.console;
    const SidSource source = GAME;
    const bool emerald = source == SidSource::EMERALD;

    std::set<uint16_t> earlier_sids;
    if (const std::string text = EARLIER_SIDS; text.find_first_not_of(" \t\r\n") != std::string::npos){
        std::string error;
        for (const PokemonFRLG::SidCandidate& item : PokemonFRLG::parse_sid_candidates(text, error)){
            earlier_sids.insert(item.sid);
        }
        if (!error.empty()){
            throw UserSetupError(console, "SIDs from an earlier shiny: " + error);
        }
    }
    const std::string species = SPECIES.slug();
    const BaseStats base_stats = base_stats_of(species, emerald);

    //  The results of an earlier run can be of another save.
    SIDS_DISPLAY.reset();
    home_black_border_check(console, context);

    RngSession session(console, context, emerald ? RseGame::EMERALD : RseGame::RUBY, LANGUAGE);
    const ShinySummary first = read_shiny(console, context, session, emerald);
    const SummaryReading& shiny = first.reading;
    if (!shiny.shiny){
        throw UserSetupError(
            console,
            "The last one in your party is not a shiny. Put the shiny last in your party, stand still with no menu open, "
            "and start again."
        );
    }
    if (!shiny.trainer_id){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT, "The Trainer ID on the summary could not be read.", console
        );
    }
    if (!first.experience){
        console.log("The experience points were not read. Go on only if this shiny has not battled.", COLOR_ORANGE);
    }else if (!PokemonFRLG::is_first_experience_of_level(shiny.level, *first.experience)){
        throw UserSetupError(
            console,
            "This shiny has battled since it was caught: it is level " + std::to_string(shiny.level) + " with " +
            std::to_string(*first.experience) + " experience points, and one that was just caught has exactly the points "
            "with which its level starts. The effort values of a battle change its stats, so they don't give the SID. "
            "Take a shiny that has not battled. If its summary shows another level or other experience points than these, "
            "the program read them wrong: check Game and that the picture is sharp."
        );
    }

    std::vector<StatsOnLevel> levels{{shiny.level, shiny.stats}};
    if (!all_ivs_possible(PokemonFRLG::ivs_from_stats(base_stats, shiny.nature, levels))){
        throw UserSetupError(
            console,
            "A " + species + " cannot have these stats: " + describe_reading(shiny) + ". Check the option Pokemon. It can also "
            "have battled or got vitamins."
        );
    }

    ShinyForSidSearch known;
    known.tid = *shiny.trainer_id;
    known.nature = shiny.nature;
    known.gender = shiny.gender;
    //  The highest value that is a female: for the species with 25% females the data has 63, but only a value below 63
    //  is one.
    known.gender_threshold = gender_threshold_of(species);
    if (known.gender_threshold == 63){
        known.gender_threshold = 62;
    }
    known.wild = ORIGIN == Origin::WILD;
    const std::vector<PossibleSid> possible = possible_sids(source, known.tid);

    SidSearchResult result;
    auto search = [&]{
        known.ivs = PokemonFRLG::ivs_from_stats(base_stats, shiny.nature, levels);
        result = PokemonFRLG::search_sids(known, possible, earlier_sids);
        if (result.enough_known){
            console.log("SIDs that fit: " + std::to_string(result.sids.size()));
            SIDS_DISPLAY.set(known.tid, sid_messages(result.sids));
            stats.sids_left = result.sids.size();
        }else{
            console.log("Too little is known of the shiny yet: hundreds of SIDs or more fit it.");
        }
        env.update_stats();
    };
    auto done = [&]{
        //  When nothing fits, more levels only help if a stat was read wrong.
        return (result.enough_known && result.sids.size() == 1)
            || (result.enough_known && result.sids.empty() && levels.size() > 4)
            || all_ivs_known(known.ivs);
    };
    search();

    bool candy_failed = false;
    for (uint8_t c = 0; c < MAX_RARE_CANDIES && levels.back().level < 100 && !done(); c++){
        console.log("Using a Rare Candy.");
        if (!use_rare_candy(console, context, session)){
            candy_failed = true;
            break;
        }
        const ShinySummary now = read_shiny(console, context, session, emerald);
        if (now.reading.level != levels.back().level + 1 || now.reading.nature != shiny.nature){
            candy_failed = true;
            break;
        }
        stats.rare_candies++;
        levels.push_back({now.reading.level, now.reading.stats});
        search();
    }
    pbf_mash_button(context, BUTTON_B, 5000ms); // return to overworld

    const std::string bag =
        "Open the bag, put the cursor on RARE CANDY, close the bag, and set Max Rare Candies to no more than you have.";
    if (candy_failed){
        console.log("A Rare Candy did not work. " + bag, COLOR_RED);
    }
    if (!result.enough_known){
        throw UserSetupError(
            console,
            "The stats of this shiny say too little: hundreds of SIDs or more fit it. " + (
                candy_failed
                    ? "It needs more Rare Candies, but the last one did not work. " + bag
                    : std::string("Give the program more Rare Candies, or take a shiny of a higher level.")
            )
        );
    }
    if (result.sids.empty()){
        throw UserSetupError(
            console,
            earlier_sids.empty()
                ? "No SID fits this shiny. Check the options Game and Where the shiny comes from. It can also be a shiny from "
                  "an egg or a trade, or one that battled or got vitamins: those can't be used."
                : "None of the SIDs from the earlier shiny fits this one. Both must be caught in this save, and neither may "
                  "have battled. Check the option Where the shiny comes from, or empty the list to use this shiny alone."
        );
    }

    if (result.sids.size() == 1){
        console.log(
            "The SID is " + std::to_string(result.sids[0].sid) + ", or one of the 7 others that give the same shinies.",
            COLOR_BLUE
        );
    }else{
        console.log(
            std::to_string(result.sids.size()) + " SIDs fit, the likeliest one is first. " +
            (all_ivs_known(known.ivs) ? "A second shiny leaves fewer." : "More Rare Candies or a second shiny leave fewer."),
            COLOR_BLUE
        );
    }
    std::vector<std::pair<std::string, std::string>> messages = sid_messages(result.sids);
    const size_t MAX_LOG_LINES = 100;
    for (size_t c = 0; c < messages.size() && c < MAX_LOG_LINES; c++){
        console.log(messages[c].first + ": " + messages[c].second);
    }
    const size_t MAX_MESSAGES = 10;
    if (messages.size() > MAX_MESSAGES){
        const size_t more = messages.size() - MAX_MESSAGES;
        messages.resize(MAX_MESSAGES);
        messages.emplace_back("And more", std::to_string(more));
    }
    send_program_notification(env, NOTIFICATION_SIDS, COLOR_BLUE, "Possible SIDs:", messages, "");

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



////////////////////////////////////////////////////////////////////////////////////////////
//  SID List

SidList_Descriptor::SidList_Descriptor()
    : ComputerProgramDescriptor(
        "PokemonRSE:SidList",
        STRING_POKEMON + " RSE", "SIDs of a Trainer ID",
        "",
        "Calculate which Secret IDs go with a Trainer ID, the likeliest first. No game needed. Ruby, Sapphire and Emerald. (experimental)",
        PanelQualityStanding::EXPERIMENTAL
    )
{}

SidList::SidList()
    : HOW_TO(
        "For a save without a shiny. This only calculates: no console, no capture card."
        "<br><b>Emerald:</b> the Trainer ID starts the random numbers, and the SID is one of the next: which one depends on "
        "how long PROF. BIRCH talked on after the name, 60 numbers a second. Saves that were made quickly have one between "
        "700 and 1,500."
        "<br><b>Ruby and Sapphire with a dry battery:</b> the same Trainer ID comes back about every 18 minutes, each time "
        "with another SID. So the list is short: the first one is most likely right."
        "<br>With a clock that ran, the Trainer ID says nothing about the SID: use SID Finder."
        "<br>To check a SID, hunt a shiny with it in the other RNG programs: they notice when it is not right."
    )
    , GAME(
        "<b>Game:</b><br>How the game was when this save was started.",
        sid_sources(),
        LockMode::LOCK_WHILE_RUNNING,
        SidSource::EMERALD
    )
    , TRAINER_ID(
        "<b>Trainer ID:</b><br>As on the Trainer Card.",
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , SECONDS(
        "<b>Seconds of talk:</b><br>Emerald: from the end of the screen for your name until you got small and stood in the "
        "truck, if you know it. 17 is about the fastest.",
        LockMode::LOCK_WHILE_RUNNING,
        17, 10, 7200
    )
    , COUNT(
        "<b>Number of SIDs:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        30, 1, 1000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(TRAINER_ID);
    PA_ADD_OPTION(SECONDS);
    PA_ADD_OPTION(COUNT);
    PA_ADD_OPTION(SIDS_DISPLAY);
}

void SidList::program(ProgramEnvironment& env, CancellableScope&){
    const uint16_t tid = TRAINER_ID;
    std::vector<IdPair> found;
    switch (GAME){
    case SidSource::EMERALD:
        found = emerald_sids(tid, static_cast<uint32_t>(SECONDS * PICTURES_PER_SECOND), COUNT);
        break;
    case SidSource::DRY_BATTERY:
        //  Two hours. The first is after 17 seconds of the introduction at the earliest.
        found = dry_battery_ids_with(tid, 1000, 430000, COUNT);
        break;
    case SidSource::CLOCK:
        throw UserSetupError(env.logger(), "With a clock that ran, the Trainer ID says nothing about the SID. Use SID Finder with a shiny.");
    }
    std::vector<std::pair<std::string, std::string>> messages;
    for (const IdPair& ids : found){
        messages.emplace_back(advances_text(ids.advance), std::to_string(ids.sid));
        env.log(messages.back().first + ": " + messages.back().second);
    }
    SIDS_DISPLAY.set(tid, messages);
    env.log(
        found.empty()
            ? "This Trainer ID does not come within two hours with a dry battery. The clock ran after all."
            : std::to_string(found.size()) + " SIDs, the likeliest first.",
        found.empty() ? COLOR_RED : COLOR_BLUE
    );
}



}
}
}
