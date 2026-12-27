/*  Static RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <optional>
#include "Common/Cpp/Strings/StringTools.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Language.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "PokemonFRLG_RngNavigation.h"
#include "PokemonFRLG_RngStatsDatabase.h"
#include "PokemonFRLG_HardReset.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_RngLoopRoutines.h"
#include "PokemonFRLG_RngMessages.h"
#include "PokemonFRLG_RngParity.h"
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_RngPlan.h"
#include "PokemonFRLG_StaticRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


StaticRng_Descriptor::StaticRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:StaticRng",
        Pokemon::STRING_POKEMON + " FRLG", "Static RNG",
        "Programs/PokemonFRLG/StaticRng.html",
        "Automatically calibrate timings to hit a specific RNG target for FRLG static encounters.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct StaticRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , shinies(m_stats["Shinies"])
        , nonshiny(m_stats["Non-Shiny Hits"])
        , sids_ruled_out(m_stats["SIDs Ruled Out"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Non-Shiny Hits", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("SIDs Ruled Out", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& nonshiny;
    std::atomic<uint64_t>& sids_ruled_out;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> StaticRng_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}

StaticRng::~StaticRng(){
    SEED.remove_listener(*this);
}

StaticRng::StaticRng()
    : m_calibration_displays(
        "<font size=4><b>Calibration Displays</b></font> — These will update automatically as the program runs"
    )
    , m_game_info(
        "<font size=4><b>Game Information</b></font>"
    )
    , GAME_VERSION(
        "<b>Game Version:</b>",
        {
            {GameVersion::firered, "firered", "FireRed"},
            {GameVersion::leafgreen, "leafgreen", "LeafGreen"}
        },
        LockMode::LOCK_WHILE_RUNNING,
        GameVersion::firered
    )
    , LANGUAGE(
        "<b>Game Language:</b>",
        {
            Language::English,
            Language::Japanese,
            Language::Spanish,
            Language::French,
            Language::German,
            Language::Italian,
        },
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , SOUND(
        "<b>Sound:</b><br>"
        "Your in-game sound setting. This affects the possible seeds.",
        {
            {SoundSetting::Mono, "mono", "Mono"},
            {SoundSetting::Stereo, "stereo", "Stereo"}
        },
        LockMode::LOCK_WHILE_RUNNING,
        SoundSetting::Mono
    )
    , m_target_settings(
        "<font size=4><b>Target Settings</b></font> — Get these from an RNG search tool"
    )
    , TARGET(
        "<b>Target:</b>",
        {
            {PokemonFRLG_RngTarget::electrode, "electrode", "Electrode"},
            {PokemonFRLG_RngTarget::snorlax, "snorlax", "Snorlax"},
            {PokemonFRLG_RngTarget::articuno, "articuno", "Articuno"},
            {PokemonFRLG_RngTarget::zapdos, "zapdos", "Zapdos"},
            {PokemonFRLG_RngTarget::moltres, "moltres", "Moltres"},
            {PokemonFRLG_RngTarget::mewtwo, "mewtwo", "Mewtwo"},
            {PokemonFRLG_RngTarget::hypno, "hypno", "Hypno"},
            {PokemonFRLG_RngTarget::hooh, "hooh", "Ho-oh"},
            {PokemonFRLG_RngTarget::lugia, "lugia", "Lugia"},
            {PokemonFRLG_RngTarget::deoxys_attack, "deoxys_attack", "Deoxys-Attack"},
            {PokemonFRLG_RngTarget::deoxys_defense, "deoxys_defense", "Deoxys-Defense"}
        },
        LockMode::LOCK_WHILE_RUNNING,
        PokemonFRLG_RngTarget::electrode
    )    
    , SEED(
        false,
        "<b>Target Seed:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "70FE", "70FE"
    )
    , ADVANCES(
        "<b>Advances:</b><br>The total number of RNG advances for your target.",
        LockMode::LOCK_WHILE_RUNNING,
        10000, 520, 1000000000 // default, min
    )
    , m_find_target(
        "<font size=4><b>Find the Target Myself (experimental)</b></font> — When you do not know your SID"
    )
    , FIND_TARGET(
        "<b>Find the target myself (experimental):</b><br>"
        "Instead of the Target Seed and Advances above, the program finds a shiny target for your TID and the SIDs "
        "that SID Helper gave, the way Ten Lines does: the one with the shortest wait per shiny. "
        "When it hits that target and it is not shiny, the SIDs it was shiny for are wrong: "
        "it drops them and finds the next target. It stops at a shiny, or when no SID is left. "
        "The target, the SIDs left and each new target are in the log. Not tested on a console yet.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , TID(
        "<b>TID:</b><br>"
        "Your Trainer ID, from the trainer card (SID Helper shows it too).",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 65535
    )
    , SIDS(
        "<b>Possible SIDs:</b><br>"
        "Paste the list of SID Helper here (\"12345 Advances: 6789\", one a line), or type the SIDs separated by commas. "
        "One SID when you know it for sure.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "7337 Advances: 64694"
    )
    , FIND_MIN_ADVANCES(
        "<b>Fewest advances:</b><br>"
        "The target found has at least this many advances.",
        LockMode::LOCK_WHILE_RUNNING,
        3000, 520, 1000000000
    )
    , FIND_MAX_ADVANCES(
        "<b>Most advances:</b><br>"
        "The target found has at most this many advances: about 7,200 a minute of waiting.",
        LockMode::LOCK_WHILE_RUNNING,
        100000, 520, 1000000000
    )
    , m_program_settings(
        "<font size=4><b>Program Settings</b></font>"
    )
    , USE_TEACHY_TV(
        "<b>Use Teachy TV:</b>"
        "<br>Opens the Teachy TV to quickly advance the RNG at 314x speed.<br>"
        "<i>Warning: can result in larger misses.</i>",
        LockMode::LOCK_WHILE_RUNNING,
        false // default
    )
    , SEED_RADIUS(
        "<b>Nearby Seed Radius:</b><br>"
        "The number of nearby seeds on each side of the target to search when identifying which seed was hit.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1 // default, min
    )
    , MAX_RESETS(
        "<b>Max Resets:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        50, 0 // default, min
    )
    , MAX_RARE_CANDIES(
        "<b>Max Rare Candies:</b><br>"
        "The number of rare candies in your bag. Make sure these are at the top position of the bag.<br>"
        "Rare candies used during calibration will be restored after resetting.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 70 // default, min, max
    )
    , MAX_BALL_THROWS(
        "<b>Max Balls Thrown:</b><br>"
        "The number of " + STRING_POKEBALL + "s in your bag to attempt to throw. Make sure these are at the top position of the bag.<br>"
        "Balls thrown during calibration will be restored after resetting.",
        LockMode::UNLOCK_WHILE_RUNNING,
        30, 1, 999 // default, min, max
    )
    , PROFILE(
        "<b>User Profile Position:</b><br>"
        "The position, from left to right, of the Switch profile with the FRLG save you'd like to use.<br>"
        "If this is set to 0, the User Profile Position of the Nintendo Switch Settings is used. If that is 0 too, Switch 1 defaults to the last-used profile, while Switch 2 defaults to the first profile (position 1)",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 8 // default, min, max
    )
    , TAKE_VIDEO(
        "<b>Take Video:</b><br>Record a video when the shiny is found.", 
        LockMode::LOCK_WHILE_RUNNING, 
        true // default
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_SHINY(
        "Shiny found",
        true, true, ImageAttachmentMode::JPG,
        {"Notifs", "Showcase"}
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_SHINY,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
    })
{
    PA_ADD_STATIC(GAME_OPTIONS);
    PA_ADD_OPTION(m_calibration_displays);
    PA_ADD_STATIC(RNG_TARGET);
    PA_ADD_OPTION(RNG_FILTERS);
    PA_ADD_OPTION(RNG_CALIBRATION);
    PA_ADD_OPTION(m_game_info);
    PA_ADD_OPTION(GAME_VERSION);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(SOUND);
    PA_ADD_OPTION(m_target_settings);
    PA_ADD_OPTION(TARGET);
    PA_ADD_OPTION(SEED);
    PA_ADD_OPTION(ADVANCES);
    PA_ADD_OPTION(m_find_target);
    PA_ADD_OPTION(FIND_TARGET);
    PA_ADD_OPTION(TID);
    PA_ADD_OPTION(SIDS);
    PA_ADD_OPTION(FIND_MIN_ADVANCES);
    PA_ADD_OPTION(FIND_MAX_ADVANCES);
    PA_ADD_OPTION(m_program_settings);
    PA_ADD_OPTION(USE_TEACHY_TV);
    PA_ADD_OPTION(SEED_RADIUS);
    PA_ADD_OPTION(MAX_RESETS);
    PA_ADD_OPTION(MAX_BALL_THROWS);
    PA_ADD_OPTION(MAX_RARE_CANDIES);
    PA_ADD_OPTION(PROFILE);
    PA_ADD_OPTION(TAKE_VIDEO);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    SEED.add_listener(*this);
}

void StaticRng::on_config_value_changed(void* object){
    if (object == &SEED){
        SEED.set(StringTools::strip(static_cast<std::string>(SEED)));
        return;
    }
}



void StaticRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    /*
    * Settings: Text Speed fast
    */

    StaticRng_Descriptor::Stats& stats = env.current_stats<StaticRng_Descriptor::Stats>();

    require_switch_for_rng(env.console);
    home_black_border_check(env.console, context);
    check_free_party_slots(env.console, context, 1);

    RNG_FILTERS.reset();
    RNG_CALIBRATION.reset_hits();

    SeedsDatabase seeds_db(seeds_json_path(GAME_VERSION == GameVersion::firered, LANGUAGE));
    warn_of_english_seed_list(env, NOTIFICATION_STATUS_UPDATE, LANGUAGE);

    static const uint64_t CONTINUE_SCREEN_FRAMES = 200;

    //  "Find the target myself": the SIDs that are still possible, and the target they gave.
    //  The same steps as in Starter RNG.
    std::vector<SidCandidate> sid_candidates;
    RngTarget found_target{};
    RngTargetFilters::Parity target_parity = RngTargetFilters::Parity::ANY;
    auto find_target = [&](){
        RngTargetFilters target_filters;
        target_filters.shiny_required = true;
        //  prepare_timings() refuses a target that comes before the program can be there. 100 more, because the
        //  calibration still moves a little.
        target_filters.min_advances = std::max<uint64_t>(
            FIND_MIN_ADVANCES,
            CONTINUE_SCREEN_FRAMES + min_ingame_advances(TARGET, LANGUAGE, RNG_CALIBRATION.advances_calibration) + 100
        );
        target_filters.max_advances = FIND_MAX_ADVANCES;
        target_filters.parity = target_parity;
        //  It refuses the earliest seeds of the list too.
        target_filters.min_seed_time_ms = find_target_min_seed_time_ms(RNG_CALIBRATION.seed_calibration);
        //  Only the "Help" button mode has seed lists (SeedsDatabase::find_seed()).
        std::vector<RngTarget> targets = search_rng_targets(
            initial_seed_entries(seeds_db, SOUND, "Help", LANGUAGE != Language::Japanese),
            TID, sid_candidates, target_filters
        );
        rank_rng_targets(targets);
        if (targets.empty()){
            throw UserSetupError(
                env.console,
                "No shiny target was found for this TID and these SIDs between the fewest and the most advances. "
                "Raise \"Most advances\", or check the TID and the SIDs."
            );
        }
        found_target = targets[0];
        std::string shiny_sids;
        for (const ShinyCandidate& item : found_target.shiny_for){
            shiny_sids += (shiny_sids.empty() ? "" : ", ") + std::to_string(sid_candidates[item.candidate].sid);
        }
        env.log(
            "Found a target among " + std::to_string(targets.size()) + ": seed " + to_hex_string(found_target.seed.seed)
            + ", " + std::to_string(found_target.advances) + " advances, shiny for SID " + shiny_sids
            + " (" + std::to_string(int(found_target.shiny_probability * 100 + 0.5)) + "% of the SIDs left)."
        );
    };

    uint16_t TARGET_SEED = 0;
    uint64_t TARGET_ADVANCES = ADVANCES;
    if (FIND_TARGET){
        std::string error;
        sid_candidates = parse_sid_candidates(SIDS, error);
        if (!error.empty()){
            throw UserSetupError(env.console, "Possible SIDs: " + error);
        }
        env.log("TID " + std::to_string(TID) + ", " + std::to_string(sid_candidates.size()) + " possible SIDs.");
        find_target();
        TARGET_SEED = found_target.seed.seed;
        TARGET_ADVANCES = found_target.advances;
    }else{
        TARGET_SEED = parse_seed(env.console, SEED);
    }

    std::vector<uint16_t> SEED_VALUES;
    int16_t SEED_POSITION = 0;
    uint64_t SEED_DELAY = 0;
    SeedButton SEED_BUTTON = SeedButton::A;
    BlackoutButton EXTRA_BUTTON = BlackoutButton::None;
    auto use_seed = [&](){
        //  A target that was found is reached the way find_target() found it.
        const SeedMatch seed_match = seeds_db.find_seed(
            TARGET_SEED, SOUND, SEED_RADIUS * WIDER_SEED_SEARCH,
            !FIND_TARGET || LANGUAGE != Language::Japanese
        );
        if (!seed_match.found){
            throw UserSetupError(env.console, "The target Seed was not found in the seed database for this game version, language, and sound setting.");
        }
        SEED_VALUES = seed_match.seed_values;
        SEED_POSITION = seed_match.seed_position;
        SEED_DELAY = seed_match.seed_delay;
        SEED_BUTTON = seed_match.seed_button;
        EXTRA_BUTTON = seed_match.extra_button;
        env.log("Seed delay: " + std::to_string(SEED_DELAY) + "ms, button mode: " + seed_match.button_mode
            + ", column: " + seed_match.column_name);
    };
    use_seed();

    std::string SPECIES;
    std::optional<BaseStats> FORM_BASE_STATS;
    uint8_t LEVEL = 30;
    switch (TARGET){
    case PokemonFRLG_RngTarget::electrode:
        SPECIES = "electrode";
        LEVEL = 34;
        break;
    case PokemonFRLG_RngTarget::snorlax:
        SPECIES = "snorlax";
        LEVEL = 30;
        break;
    case PokemonFRLG_RngTarget::articuno:
        SPECIES = "articuno";
        LEVEL = 50;
        break;
    case PokemonFRLG_RngTarget::zapdos:
        SPECIES = "zapdos";
        LEVEL = 50;
        break;
    case PokemonFRLG_RngTarget::moltres:
        SPECIES = "moltres";
        LEVEL = 50;
        break;
    case PokemonFRLG_RngTarget::mewtwo:
        SPECIES = "mewtwo";
        LEVEL = 70;
        break;
    case PokemonFRLG_RngTarget::hypno:
        SPECIES = "hypno";
        LEVEL = 30;
        break;
    case PokemonFRLG_RngTarget::hooh:
        SPECIES = "ho-oh";
        LEVEL = 70;
        break;
    case PokemonFRLG_RngTarget::lugia:
        SPECIES = "lugia";
        LEVEL = 70;
        break;
    case PokemonFRLG_RngTarget::deoxys_attack:
        SPECIES = "deoxys";
        FORM_BASE_STATS = BaseStats{ 50, 180, 20, 180, 20, 150 };
        LEVEL = 30;
        break;
    case PokemonFRLG_RngTarget::deoxys_defense:
        SPECIES = "deoxys";
        FORM_BASE_STATS = BaseStats{ 50, 70, 160, 70, 160, 90 };
        LEVEL = 30;
        break;
    default:
        break;
    }
    const RngStats& STATS = frlg_rng_stats().get_throw(SPECIES);
    const int16_t GENDER_THRESHOLD = STATS.gender_threshold;
    const BaseStats BASE_STATS = FORM_BASE_STATS.value_or(STATS.base_stats);

    static const int64_t FIXED_SEED_OFFSET = -845; // milliseconds, approximate

    const uint8_t MAX_HISTORY_LENGTH = USE_TEACHY_TV ? 2 : 10;

    const uint64_t INITIAL_ADVANCES_RADIUS = USE_TEACHY_TV ? 4096 : 1024;

    static const std::set<std::string> SPECIES_LIST = {
        "electrode", "snorlax", 
        "articuno", "zapdos", "moltres", "mewtwo", 
        "hypno", "ho-oh", "lugia", "deoxys" 
    };

    env.log("RNG Target: " + std::to_string(TARGET.current_value()));
    env.log("Target Seed: " + to_hex_string(TARGET_SEED));
    env.log("Target Advances: " + std::to_string(TARGET_ADVANCES));

    AdvRngSearcher searcher(TARGET_SEED, TARGET_ADVANCES, AdvRngMethod::Method1);
    AdvPokemonResult target_result = searcher.generate_pokemon();
    RNG_TARGET.set_target(target_result, SPECIES, LEVEL);
    log_target_pokemon(env.console, target_result, SPECIES, LEVEL);

    RngCalibrations calibrations = {
        RNG_CALIBRATION.seed_calibration / FRLG_FRAME_DURATION,
        RNG_CALIBRATION.csf_calibration,
        RNG_CALIBRATION.advances_calibration
    };
    log_calibrations(env.console, calibrations, true);

    Milliseconds launch_delay = INITIAL_LAUNCH_DELAY;

    RngUncertainHistory uncertain_history;
    RngCalibrationHistory calibration_history; 

    uint16_t failed_searches = 0;
    std::string finish_message;

    RngParityCheck parity_check(LANGUAGE);

    //  "Find the target myself": from the target that is hit now to another one.
    auto find_other_target = [&](){
        find_target();
        TARGET_SEED = found_target.seed.seed;
        TARGET_ADVANCES = found_target.advances;
        use_seed();
        searcher = AdvRngSearcher(TARGET_SEED, TARGET_ADVANCES, AdvRngMethod::Method1);
        target_result = searcher.generate_pokemon();
        RNG_TARGET.set_target(target_result, SPECIES, LEVEL);
        log_target_pokemon(env.console, target_result, SPECIES, LEVEL);
        //  The history belongs to the old seed. The calibrations found stay.
        calibration_history = RngCalibrationHistory();
        uncertain_history = RngUncertainHistory();
        parity_check = RngParityCheck(LANGUAGE);
        failed_searches = 0;
    };

    while (true){
        if (calibration_history.results.size() > 0){
            env.log("Checking for nonshiny target hit...");
            if (have_hit_target(TARGET_SEED, TARGET_ADVANCES, calibration_history.results.back())){
                env.log("Target Hit!");
                stats.nonshiny++;
                if (!FIND_TARGET){
                    finish_message = nonshiny_hit_message();
                    env.log(finish_message, COLOR_ORANGE);
                    break;
                }

                //  The target was hit and it is not shiny: the SID is none of those the
                //  target was shiny for. Find a target for the SIDs left.
                size_t before = sid_candidates.size();
                sid_candidates = drop_wrong_candidates(sid_candidates, found_target);
                stats.sids_ruled_out += before - sid_candidates.size();
                env.update_stats();
                std::string left;
                for (const SidCandidate& item : sid_candidates){
                    left += (left.empty() ? "" : ", ") + std::to_string(item.sid);
                }
                env.log("Not shiny, so the SID is none of those the target was shiny for. SIDs left: " + (left.empty() ? "none" : left));
                if (sid_candidates.empty()){
                    finish_message = no_sid_left_message(TID);
                    env.log(finish_message, COLOR_RED);
                    break;
                }
                find_other_target();
                continue;
            }
            env.log("Missed target.");
            if (parity_check.out_of_reach(calibration_history, TARGET_ADVANCES)){
                const std::string message = out_of_reach_message(TARGET_ADVANCES);
                env.log(message, COLOR_RED);
                if (!FIND_TARGET){
                    finish_message = message;
                    break;
                }
                target_parity = TARGET_ADVANCES % 2 == 0
                    ? RngTargetFilters::Parity::ODD
                    : RngTargetFilters::Parity::EVEN;
                find_other_target();
                continue;
            }
        }

        if (failed_searches >= 5){
            env.log("Failed to find any matches 5 times in a row");
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                no_matches_message(RNG_CALIBRATION.seed_calibration, SEED_RADIUS),
                env.console
            ); 
            break;
        }

        if (stats.resets > MAX_RESETS){
            env.log("Max resets reached.");
            break;
        }

        send_program_status_notification(
            env, NOTIFICATION_STATUS_UPDATE,
            "Calibrating."
        );
        env.update_stats();

        uint64_t advances_radius = get_advances_radius(env.console, calibration_history, INITIAL_ADVANCES_RADIUS);

        if (calibration_history.results.size() > 0){
            calibrations = get_calibrations(env.console, calibration_history, SEED_VALUES, SEED_POSITION, TARGET_ADVANCES);
        }

        // if previous resets had uncertain advances, slightly modify the seed delay to try to hit a different target
        apply_seed_bump(calibrations, uncertain_history);

        uint64_t ingame_advances = TARGET_ADVANCES - CONTINUE_SCREEN_FRAMES;

        RngTimings timings = prepare_timings(
            env.console, TARGET,
            SEED_DELAY, CONTINUE_SCREEN_FRAMES, ingame_advances,
            USE_TEACHY_TV, calibrations,
            FIXED_SEED_OFFSET
        );

        env.log("Resetting Game...");
        reset_and_perform_blind_sequence(
            env.console, context, LANGUAGE, TARGET, 
            SEED_BUTTON, EXTRA_BUTTON, timings, 
            launch_delay, false, PROFILE
        );
        stats.resets++;

        RNG_FILTERS.reset();
        RNG_CALIBRATION.set_calibrations(calibrations);
        RNG_CALIBRATION.reset_hits();

        bool shiny_found = check_for_shiny(env.console, context, TARGET);

        if (shiny_found){
            env.log("Shiny found!");
            stats.shinies++;
            RNG_CALIBRATION.hits.set("Shiny!");
            send_program_notification(
                env,
                NOTIFICATION_SHINY,
                COLOR_YELLOW,
                "Shiny found!",
                {}, "",
                env.console.video().snapshot(),
                true
            );
            if (TAKE_VIDEO){
                pbf_press_button(context, BUTTON_CAPTURE, 2000ms, 0ms);
            }
            break;
        }

        int balls_thrown = auto_catch(env.console, context, MAX_BALL_THROWS);
        if (balls_thrown < 0){
            stats.errors++;
            send_program_recoverable_error_notification(
                env, NOTIFICATION_ERROR_RECOVERABLE,
                "auto_catch() encountered an error."
            ); 
            continue;
        }else if(balls_thrown == 0){
            env.log("Failed catch.");
            continue;
        }

        // skip through dialogue after the Hypno battle
        if (TARGET == PokemonFRLG_RngTarget::hypno){
            pbf_mash_button(context, BUTTON_B, 15s);
        }

        go_to_summary(env.console, context);
        AdvObservedPokemon pokemon = read_summary(env.console, context, LANGUAGE, SPECIES_LIST);
        pokemon.level[0] = LEVEL;
        AdvRngFilters filters = observation_to_filters(pokemon, BASE_STATS);
        RNG_FILTERS.set(filters);

        std::vector<AdvRngState> search_hits = refine_calibration_with_rare_candy(
            env, context, LANGUAGE, pokemon, filters, BASE_STATS,
            uncertain_history, calibration_history, calibrations,
            MAX_HISTORY_LENGTH, MAX_RARE_CANDIES, AdvRngMethod::Method1, false,
            stats.errors, NOTIFICATION_ERROR_RECOVERABLE,
            [&](AdvRngFilters& f){
                return get_search_results(env.console, searcher, f, SEED_VALUES, SEED_POSITION, SEED_RADIUS, TARGET_ADVANCES, advances_radius, GENDER_THRESHOLD);
            },
            [&](const std::vector<AdvRngState>& h){ RNG_CALIBRATION.set_hits(h); },
            [&](const AdvRngFilters& f){ RNG_FILTERS.set(f); },
            [&](const std::vector<AdvRngState>& h){
                return all_equal(h) || all_indistinguishable(h, searcher, GENDER_THRESHOLD);
            }
        );

        env.log("RNG search finished.");
        update_failed_searches(failed_searches, search_hits);

    }

    if (GO_HOME_WHEN_DONE){
        pbf_press_button(context, BUTTON_HOME, 200ms, 1000ms);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, finish_message);

}



}
}
}
