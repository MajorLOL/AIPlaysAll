/*  Egg RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <cmath>
#include <algorithm>
#include <format>
#include <functional>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Strings/StringTools.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/Language.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Pokemon_EncountersDatabase.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_DaycareManDetector.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_StartMenuNavigation.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "PokemonFRLG_RngNavigation.h"
#include "PokemonFRLG_HardReset.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_RngLoopRoutines.h"
#include "PokemonFRLG_RngMessages.h"
#include "PokemonFRLG_RngParity.h"
#include "PokemonFRLG_RngPlan.h"
#include "PokemonFRLG_EggRngChecks.h"
#include "PokemonFRLG_EggRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

static const int64_t FIXED_SEED_OFFSET = -845;              // ms, approximate
static const uint64_t CONTINUE_SCREEN_FRAMES = 200;

//  AIPlaysAll: 0 is any nature, the others are the AdvNature plus one.
static const IntegerEnumDropdownDatabase& egg_nature_database(){
    static const IntegerEnumDropdownDatabase database = [](){
        IntegerEnumDropdownDatabase ret;
        ret.add(0, "any", "Any");
        for (size_t c = 0; c < (size_t)AdvNature::Any; c++){
            const std::string name = nature_to_string(AdvNature(c));
            std::string slug = name;
            slug[0] = (char)(slug[0] - 'A' + 'a');
            ret.add(c + 1, slug, name);
        }
        return ret;
    }();
    return database;
}

ParentIVsRow::ParentIVsRow(int index, std::string&& label)
    : StaticTableRow(label)
    , parent(LockMode::LOCK_WHILE_RUNNING, label)
    , hp(LockMode::LOCK_WHILE_RUNNING, 31, 0, 31)
    , atk(LockMode::LOCK_WHILE_RUNNING, 31, 0, 31)
    , def(LockMode::LOCK_WHILE_RUNNING, 31, 0, 31)
    , spa(LockMode::LOCK_WHILE_RUNNING, 31, 0, 31)
    , spd(LockMode::LOCK_WHILE_RUNNING, 31, 0, 31)
    , spe(LockMode::LOCK_WHILE_RUNNING, 31, 0, 31)
    , index(index)
{
    PA_ADD_OPTION(parent);
    PA_ADD_OPTION(hp);
    PA_ADD_OPTION(atk);
    PA_ADD_OPTION(def);
    PA_ADD_OPTION(spa);
    PA_ADD_OPTION(spd);
    PA_ADD_OPTION(spe);
}

ParentIVsTable::ParentIVsTable()
    : StaticTableOption("<b>Parent IVs</b>.", LockMode::LOCK_WHILE_RUNNING)
{
    add_row(std::make_unique<ParentIVsRow>(0, "Parent A"));
    add_row(std::make_unique<ParentIVsRow>(1, "Parent B"));
    finish_construction();
}
std::vector<std::string> ParentIVsTable::make_header() const{
    std::vector<std::string> ret{
        "Parent",
        "HP",
        "Attack",
        "Defense",
        "Sp.Attack",
        "Sp.Defense",
        "Speed"
    };
    return ret;
}


EggRng_Descriptor::EggRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:EggRng",
        Pokemon::STRING_POKEMON + " FRLG", "Egg RNG",
        "Programs/PokemonFRLG/EggRng.html",
        "Automatically calibrate timings to hit a specific RNG target for daycare eggs.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct EggRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , heldframes(m_stats["Held Frames Checked"])
        , pickupframes(m_stats["Pickup Frames Checked"])
        , shinies(m_stats["Shinies"])
        , nonshiny(m_stats["Non-Shiny Hits"])
        , balls(m_stats["Balls Used"])
        , candies(m_stats["Rare Candies Used"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Held Frames Checked");
        m_display_order.emplace_back("Pickup Frames Checked");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Non-Shiny Hits", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Balls Used", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Rare Candies Used", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& heldframes;
    std::atomic<uint64_t>& pickupframes;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& nonshiny;
    std::atomic<uint64_t>& balls;
    std::atomic<uint64_t>& candies;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> EggRng_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}

EggRng::~EggRng(){
    HELD_SEED.remove_listener(*this);
    PICKUP_SEED.remove_listener(*this);
    STARTING_POINT.remove_listener(*this);
}

EggRng::EggRng()
    : m_calibration_displays("Calibration Displays")
    , HELD_CALIBRATION("Held Frame Calibration")
    , PICKUP_CALIBRATION("Pickup Frame Calibration")
    , m_game_info("Game Information")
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
    , GAME_VERSION(
        "<b>Game Version:</b>",
        {
            {GameVersion::firered, "firered", "FireRed"},
            {GameVersion::leafgreen, "leafgreen", "LeafGreen"}
        },
        LockMode::LOCK_WHILE_RUNNING,
        GameVersion::firered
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
    , m_target_settings("Target Settings")
    , EGG_SPECIES(
        "<b>Egg Species:</b>",
        "PokemonFRLG/EggSpeciesGen3.json"
        )
    , COMPATIBILITY(
        "<b>Parent Compatibility:</b><br>"
        "What the Day-Care Man says of the two parents. If he says \"The two prefer to play with other Pokemon than "
        "each other\", there will never be an egg: other parents are needed.",
        {
            {AdvEggCompatibility::low, "low", "The two don't seem to like each other"},
            {AdvEggCompatibility::medium, "medium", "The two seem to get along"},
            {AdvEggCompatibility::high, "high", "The two seem to get along very well"}
        },
        LockMode::LOCK_WHILE_RUNNING,
        AdvEggCompatibility::low
        )
    , m_held_settings("Held Frame Settings")
    , HELD_SEED(
        false,
        "<b>Held Seed:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "70FE", "70FE"
        )
    , HELD_ADVANCES(
        "<b>Held Advances:</b><br>The total number of RNG advances for your held target.",
        LockMode::LOCK_WHILE_RUNNING,
        DEFAULT_HELD_ADVANCES, MIN_HELD_ADVANCES, 1000000000 // default, min
        )
    , m_pickup_settings("Pickup Frame Settings")
    , PICKUP_SEED(
        false,
        "<b>Pickup Seed:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "70FE", "70FE"
        )
    , PICKUP_ADVANCES(
        "<b>Pickup Advances:</b><br>The total number of RNG advances for your pickup target.",
        LockMode::LOCK_WHILE_RUNNING,
        10000, 700, 1000000000 // default, min
        )
    , EGG_METHOD(
        "<b>Egg Method:</b><br>"
        "The method of your target in the RNG search tool. It decides the IVs of the egg, not its nature or whether it is shiny.<br>"
        "All methods are checked during calibration regardless of this setting.<br>"
        "Not sure which one? Let the program hatch the first eggs of the calibration and look in the log which method "
        "fits them (Rare Candies help to tell): on emulators Mixed was reported most often, on the Switch it is not "
        "measured.",
        {
            {AdvRngMethod::Method1, "normal", "Normal"},
            {AdvRngMethod::Method2, "split", "Split"},
            {AdvRngMethod::Method3, "alternate", "Alternate"},
            {AdvRngMethod::Method4, "mixed", "Mixed"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        AdvRngMethod::Method1
        )
    , m_shiny_egg_settings("Shiny Egg (experimental)")
    , SHINY_EGG(
        "<b>Make the egg shiny (experimental):</b><br>"
        "Whatever egg waits at the Day Care, 1 in 8,192 pickup advances makes it a shiny one. The program works out "
        "which one and aims for it, so you need no Pickup Seed or Pickup Advances from an RNG search tool: it does "
        "not use those two options.<br>"
        "It only works for an egg that the program let the parents make, or one of which you know the Held Seed and "
        "about the Held Advances: fill those in, and set \"Starting Point\" to \"Pickup Frame Calibration\". An egg of "
        "which you know nothing cannot be done: take it, and let the program make a new one. For a new egg the Held "
        "Seed and Held Advances can stay as they are. The program saves the first egg that it knows well enough, "
        "and fills in where that one was made.<br>"
        "It stops at a shiny. What it knows of the egg and each new target are in the log. Not tested on a console yet.",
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
    , SHINY_EGG_NATURE(
        "<b>Nature of the shiny egg:</b><br>"
        "An egg can only be shiny with 8 of the 25 natures, and which ones is fixed once the parents make it: about 1 egg "
        "in 3 can have the one that you choose. If the egg that waits cannot, the program stops as soon as it knows that, "
        "and says which ones it can have. Then choose one of those or \"Any\", or take the egg and start again at "
        "\"Parents Dropped Off\".",
        egg_nature_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
        )
    , SHINY_EGG_MIN_IVS(
        "<b>Fewest IVs in total:</b><br>"
        "The six IVs of the shiny egg added up, at most 186. 0: any IVs. It goes by the Parent IVs and the Egg "
        "Method above: with another method the IVs turn out different.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 186
        )
    , SHINY_EGG_MIN_ADVANCES(
        "<b>Fewest pickup advances:</b><br>"
        "The program picks the egg up after at least this many advances. It takes more if it needs them to get to the "
        "Day-Care Man.",
        LockMode::LOCK_WHILE_RUNNING,
        3000, 700, 10000000
        )
    , SHINY_EGG_MAX_ADVANCES(
        "<b>Most pickup advances:</b><br>"
        "The program picks the egg up after at most this many advances: about 7,200 a minute of waiting.",
        LockMode::LOCK_WHILE_RUNNING,
        100000, 700, 10000000
        )
    , m_program_settings("Program Settings")
    , SEED_RADIUS(
        "<b>Nearby Seed Radius:</b><br>"
        "The number of nearby seeds on each side of the target to search when identifying which seed was hit.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1 // default, min
        )
    , STARTING_POINT(
        "<b>Starting Point:</b>",
        {
            {EggProgramState::held_prep, "held_prep", "Parents Dropped Off"},
            {EggProgramState::held_calibration, "held_calibration", "Held Frame Calibration"},
            {EggProgramState::pickup_calibration, "pickup_frame", "Pickup Frame Calibration"}
        },
        LockMode::LOCK_WHILE_RUNNING,
        EggProgramState::held_prep
        )
    , ROCK_SMASH(
        "<b>Use Rock Smash:</b><br>"
        "When checked, the boulder on the beach will be smashed to prevent RNG noise.",
        LockMode::LOCK_WHILE_RUNNING,
        true // default
        )
    , MAX_RESETS(
        "<b>Max Resets:</b>",
        LockMode::UNLOCK_WHILE_RUNNING,
        400, 0 // default, min
        )
    , MAX_RARE_CANDIES(
        "<b>Max Rare Candies:</b><br>"
        "The number of rare candies in your bag. Make sure these are at the top position of the bag.<br>"
        "Rare candies used during calibration will be restored after resetting.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 999 // default, min, max
        )
    , MAX_BALL_THROWS(
        "<b>Max Balls Thrown:</b><br>"
        "The number of " + STRING_POKEBALL + "s in your bag to attempt to throw. Make sure these are at the top position of the bag.<br>"
                                "Balls thrown during calibration will be restored after resetting.",
        LockMode::UNLOCK_WHILE_RUNNING,
        20, 2, 999 // default, min, max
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
    PA_ADD_OPTION(HELD_CALIBRATION);
    PA_ADD_OPTION(PICKUP_CALIBRATION);
    PA_ADD_OPTION(m_game_info);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(GAME_VERSION);
    PA_ADD_OPTION(SOUND);
    PA_ADD_OPTION(m_target_settings);
    PA_ADD_OPTION(EGG_SPECIES);
    PA_ADD_OPTION(COMPATIBILITY);
    PA_ADD_OPTION(PARENT_IVS);
    PA_ADD_OPTION(m_held_settings);
    PA_ADD_OPTION(HELD_SEED);
    PA_ADD_OPTION(HELD_ADVANCES);
    PA_ADD_OPTION(m_pickup_settings);
    PA_ADD_OPTION(PICKUP_SEED);
    PA_ADD_OPTION(PICKUP_ADVANCES);
    PA_ADD_OPTION(EGG_METHOD);
    PA_ADD_OPTION(m_shiny_egg_settings);
    PA_ADD_OPTION(SHINY_EGG);
    PA_ADD_OPTION(TID);
    PA_ADD_OPTION(SIDS);
    PA_ADD_OPTION(SHINY_EGG_NATURE);
    PA_ADD_OPTION(SHINY_EGG_MIN_IVS);
    PA_ADD_OPTION(SHINY_EGG_MIN_ADVANCES);
    PA_ADD_OPTION(SHINY_EGG_MAX_ADVANCES);
    PA_ADD_OPTION(m_program_settings);
    PA_ADD_OPTION(SEED_RADIUS);
    PA_ADD_OPTION(STARTING_POINT);
    PA_ADD_OPTION(ROCK_SMASH);
    PA_ADD_OPTION(MAX_RESETS);
    PA_ADD_OPTION(MAX_BALL_THROWS);
    PA_ADD_OPTION(MAX_RARE_CANDIES);
    PA_ADD_OPTION(PROFILE);
    PA_ADD_OPTION(TAKE_VIDEO);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    HELD_SEED.add_listener(*this);
    PICKUP_SEED.add_listener(*this);
    STARTING_POINT.add_listener(*this);
}

void EggRng::on_config_value_changed(void* object){
    if (object == &HELD_SEED){
        HELD_SEED.set(StringTools::strip(static_cast<std::string>(HELD_SEED)));
        return;
    }
    if (object == &PICKUP_SEED){
        PICKUP_SEED.set(StringTools::strip(static_cast<std::string>(PICKUP_SEED)));
        return;
    }
    // switch between separate calibrations for the held and pickup frames
    if (STARTING_POINT.current_value() == 2){
        HELD_CALIBRATION.set_visibility(ConfigOptionState::HIDDEN);
        PICKUP_CALIBRATION.set_visibility(ConfigOptionState::ENABLED);
    }else{
        HELD_CALIBRATION.set_visibility(ConfigOptionState::ENABLED);
        PICKUP_CALIBRATION.set_visibility(ConfigOptionState::HIDDEN);
    }
}




void EggRng::prep_held_resets(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    use_max_repel(env.console, context);
    daycare_steps(env.console, context);
    save_game_to_overworld(env.console, context);
    pbf_wait(context, 5000ms);
    context.wait_for_all_requests();
}

// void EggRng::prep_pickup_resets(SingleSwitchProgramEnvironment& env, ProControllerContext& context){

// }


//  AIPlaysAll
static EggFrameTarget egg_frame_target(uint16_t seed, uint64_t advances, const SeedMatch& match){
    return {
        match.seed_delay, match.seed_values, match.seed_position, match.seed_button, match.extra_button,
        seed, advances
    };
}

//  What "Make the egg shiny" knows while the program runs.
struct EggRng::ShinyEggHunt{
    const SeedsDatabase* seeds_db;
    int16_t gender_threshold;
    AdvIVs parent_a;
    AdvIVs parent_b;
    std::vector<SidCandidate> sids;
    std::vector<InitialSeedEntry> seeds;
    RngTargetFilters::Parity parity = RngTargetFilters::Parity::ANY;

    //  Those of the options.
    RngCalibrations held_calibrations;
    RngCalibrations pickup_calibrations;

    //  The eggs that can be the one that waits, what is left of them, and the pickup that the program aims at. As long
    //  as there is no egg in the save they are about the one of the held target.
    bool egg_in_save = false;
    std::vector<HeldEgg> held_eggs;
    std::optional<ShinyEggPlan> plan;
    ShinyEggTarget target;
    //  Held Advances when the plan was made.
    uint64_t held_advances;
    //  The last ShinyEggPlan::message() in the log.
    std::string message;

    //  Whether the wild Pokemon of this reset told the seed.
    bool seed_known = false;
    //  The eggs that hatched in this part, held or pickup, and the timing that they have in common.
    std::vector<EggSighting> eggs;
    std::optional<double> timing;

    //  Whether the program is told to stop: with filters that nothing passes a search takes seconds.
    std::function<bool()> cancelled;

    //  As far from the target as an egg is searched for while Rare Candies can still tell more.
    uint64_t search_radius() const{ return timing ? KNOWN_TIMING_RADIUS : SHINY_EGG_RADIUS; }
};

std::unique_ptr<EggRng::ShinyEggHunt> EggRng::start_shiny_egg(
    SingleSwitchProgramEnvironment& env, const SeedsDatabase& seeds_db, const RngStats& EGG_STATS,
    const AdvIVs& PARENT_A, const AdvIVs& PARENT_B
){
    std::string error;
    std::vector<SidCandidate> sids = parse_sid_candidates(SIDS, error);
    if (!error.empty()){
        throw UserSetupError(env.console, "Possible SIDs: " + error);
    }
    env.log("TID " + std::to_string(TID) + ", " + std::to_string(sids.size()) + " possible SIDs.");
    if (TID == 0){
        env.log("The TID is still 0, the default. The egg only becomes shiny with your own Trainer ID.", COLOR_ORANGE);
    }
    env.log("\"Make the egg shiny\" is on: the Pickup Seed and Pickup Advances of the options are not used.");

    auto hunt = std::make_unique<ShinyEggHunt>();
    hunt->seeds_db = &seeds_db;
    hunt->gender_threshold = EGG_STATS.gender_threshold;
    hunt->parent_a = PARENT_A;
    hunt->parent_b = PARENT_B;
    hunt->sids = std::move(sids);
    //  As Static RNG does: only the "Help" button mode has seed lists (SeedsDatabase::find_seed()).
    hunt->seeds = initial_seed_entries(seeds_db, SOUND, "Help", LANGUAGE != Language::Japanese);
    hunt->held_calibrations = {
        HELD_CALIBRATION.seed_calibration / FRLG_FRAME_DURATION,
        HELD_CALIBRATION.csf_calibration,
        HELD_CALIBRATION.advances_calibration
    };
    hunt->pickup_calibrations = {
        PICKUP_CALIBRATION.seed_calibration / FRLG_FRAME_DURATION,
        PICKUP_CALIBRATION.csf_calibration,
        PICKUP_CALIBRATION.advances_calibration
    };
    return hunt;
}

ShinyEggFilters EggRng::shiny_egg_filters(const ShinyEggHunt& hunt) const{
    ShinyEggFilters filters;
    //  Which natures an egg can have when it is shiny only shows once it is made.
    const size_t nature = hunt.egg_in_save ? SHINY_EGG_NATURE.current_value() : 0;
    filters.nature = nature == 0 ? AdvNature::Any : AdvNature(nature - 1);
    filters.min_iv_total = SHINY_EGG_MIN_IVS;
    filters.method = EGG_METHOD;
    filters.parent_a = hunt.parent_a;
    filters.parent_b = hunt.parent_b;
    //  prepare_timings() refuses a target that comes before the program can be there. 200 more, because the
    //  calibration still moves.
    filters.min_advances = std::max<uint64_t>(
        SHINY_EGG_MIN_ADVANCES,
        CONTINUE_SCREEN_FRAMES
            + min_ingame_advances(PokemonFRLG_RngTarget::eggpickup, LANGUAGE, PICKUP_CALIBRATION.advances_calibration) + 200
    );
    filters.max_advances = SHINY_EGG_MAX_ADVANCES;
    //  It refuses the earliest seeds of the list too.
    filters.min_seed_time_ms = find_target_min_seed_time_ms(PICKUP_CALIBRATION.seed_calibration);
    filters.parity = hunt.parity;
    return filters;
}

std::string EggRng::plan_shiny_egg(
    SingleSwitchProgramEnvironment& env, ShinyEggHunt& hunt,
    EggFrameTargets& frame_targets, bool egg_in_save, std::vector<HeldEgg> held_eggs
){
    hunt.eggs.clear();
    hunt.timing.reset();
    hunt.egg_in_save = egg_in_save;
    hunt.held_advances = HELD_ADVANCES;
    hunt.held_eggs = std::move(held_eggs);
    hunt.plan.emplace(hunt.held_eggs, TID, hunt.sids);
    if (hunt.egg_in_save){
        hunt.message = hunt.plan->message(hunt.gender_threshold);
        env.log(hunt.message, COLOR_BLUE);
    }
    return aim_at_shiny_egg(
        env, hunt, frame_targets, hunt.plan->best_target(hunt.seeds, shiny_egg_filters(hunt), hunt.cancelled)
    );
}

//  With a target that is only shiny for eggs that the one that waits most likely is not, the program would go on for hours
//  for nothing: then the filters leave no pickup for the likely ones. As long as the timing is not known, the likely ones
//  still change with every egg that hatches.
double EggRng::least_probability(const ShinyEggHunt& hunt) const{
    if (!hunt.timing){
        return 0;
    }
    ShinyEggFilters any = shiny_egg_filters(hunt);
    any.nature = AdvNature::Any;
    any.min_iv_total = 0;
    const std::optional<ShinyEggTarget> best = hunt.plan->best_target(hunt.seeds, any, hunt.cancelled);
    return best ? best->probability / 30 : 0;
}

std::string EggRng::aim_at_shiny_egg(
    SingleSwitchProgramEnvironment& env, ShinyEggHunt& hunt,
    EggFrameTargets& frame_targets, const std::optional<ShinyEggTarget>& target
){
    const double least = least_probability(hunt);
    if (!target || target->probability < least){
        const ShinyEggFilters filters = shiny_egg_filters(hunt);
        std::string message = no_shiny_egg_target_message(filters, [&](const ShinyEggFilters& loosened){
            const std::optional<ShinyEggTarget> other = hunt.plan->best_target(hunt.seeds, loosened, hunt.cancelled);
            return other && other->probability >= least;
        });
        if (filters.nature != AdvNature::Any){
            message += " Each egg can only be shiny with 8 of the 25 natures. This one most likely can with: "
                + shiny_natures(*hunt.plan->likeliest_egg(), TID, hunt.plan->sids())
                + ". To go on with this egg, choose one of those or \"Any\" and start again. To try another egg, take "
                "this one, repeat the in-game setup and start at \"Parents Dropped Off\".";
        }
        return message;
    }
    //  It is reached the way initial_seed_entries() found it.
    const SeedMatch match = hunt.seeds_db->find_seed(
        target->seed.seed, SOUND, SEED_RADIUS * WIDER_SEED_SEARCH, LANGUAGE != Language::Japanese
    );
    if (!match.found){
        return "The target Seed was not found in the seed database for this game version, language, and sound setting.";
    }
    hunt.target = *target;
    frame_targets.pickup = egg_frame_target(target->seed.seed, target->advances, match);
    env.log(
        "Found a target: seed " + to_hex_string(target->seed.seed) + ", " + std::to_string(target->advances)
        + " advances, shiny for SID " + std::to_string(target->sid) + " and the egg of Held Advances "
        + std::to_string(target->egg.advances) + std::format(" ({:.1f}% that a hit is shiny).", target->probability * 100),
        COLOR_BLUE
    );
    RNG_TARGET.set_target(target->pokemon, EGG_SPECIES.slug(), 5);
    log_target_pokemon(env.console, target->pokemon, EGG_SPECIES.slug(), 5, egg_method_name(EGG_METHOD));
    return "";
}

//  Not select_calibrations_for_frame(): after an unclear egg of the pickup part that one goes for another seed. Here
//  only the seed of the target gives a shiny. It also leaves the wild Pokemon out once there are enough eggs, but the
//  eggs that count are all of resets that hit the seed: the misses show a drift.
RngCalibrations EggRng::shiny_egg_calibrations(
    SingleSwitchProgramEnvironment& env, const ShinyEggHunt& hunt,
    const EggCalibrationHistories& hist, const EggFrameTarget& target, bool pickup_frame, uint16_t times_not_held
){
    RngCalibrations calibrations = calibrations_of_timing(
        hunt.timing, pickup_frame ? hunt.pickup_calibrations : hunt.held_calibrations,
        (hunt.timing ? 0 : hunt.eggs.size()) + times_not_held / 4
    );
    if (!hist.wild.results.empty()){
        calibrations.seed_offset = get_seed_calibration_frames(
            agreeing_seeds(hist.wild, target.seed_values, target.seed_position), target.seed_values, target.seed_position
        );
        env.log("Updated Seed Calibration (frames): " + std::to_string(calibrations.seed_offset));
    }
    return calibrations;
}

std::optional<uint64_t> EggRng::shiny_egg_to_save(
    SingleSwitchProgramEnvironment& env, const ShinyEggHunt& hunt, const RngCalibrations& calibrations,
    const EggFrameTarget& target, uint16_t current_seed
){
    const std::vector<uint16_t> nearby = seeds_around(target.seed_values, target.seed_position, -1, SEED_RADIUS);
    if (std::find(nearby.begin(), nearby.end(), current_seed) == nearby.end()){
        env.log("This seed is far from the Held Seed, so the wild Pokemon may have been misread. Not saving this egg.");
        return std::nullopt;
    }
    const std::optional<uint64_t> advances = held_advances_to_save(
        hunt.eggs, hunt.timing, target.advances, calibrations
    );
    env.log(
        advances ? "The program knows well enough when this egg was made: it will do for the shiny one."
                 : "The program does not know well enough yet when this egg was made. Hatching it to find out..."
    );
    return advances;
}

void EggRng::remember_held_egg(Logger& logger, uint16_t seed, uint64_t advances){
    HELD_SEED.set(std::format("{:04X}", seed));
    HELD_ADVANCES.set(advances);
    logger.log(
        "The egg that waits was most likely made on seed " + to_hex_string(seed) + ", " + std::to_string(advances)
        + " advances. The Held Seed and Held Advances are set to that.",
        COLOR_BLUE
    );
}

std::string EggRng::learn_from_egg(
    SingleSwitchProgramEnvironment& env, EggRng_Descriptor::Stats& stats, ShinyEggHunt& hunt,
    EggCalibrationHistories& hist, EggFrameTargets& frame_targets
){
    if (!hunt.seed_known){
        env.log("Not shiny. Without the seed it was picked up on, this egg tells nothing else.");
        return "";
    }

    const uint64_t advances = frame_targets.pickup.advances;
    hunt.timing = pickup_timing(hunt.eggs, hunt.held_eggs, hunt.pickup_calibrations);
    if (hunt.timing){
        env.log(
            "The eggs so far agree on the timing: this one was expected on about "
            + std::to_string(expected_advances(*hunt.timing, advances, hist.calibrations)) + " advances."
        );
    }
    const ShinyEggResult result = shiny_egg_result(hunt.eggs.back(), hunt.timing);
    if (!result.on_target){
        env.log("Missed the target pickup frame.");
    }else if (std::all_of(result.hits.begin(), result.hits.end(), [&](const auto& hit){
        return hit.second.advance == advances;
    })){
        env.log("Target Hit, and the egg is not shiny.");
        stats.nonshiny++;
    }else{
        env.log("Possibly hit the target pickup frame, and the egg is not shiny.");
    }

    const ShinyEggStep step = hunt.plan->record(hunt.target, result);
    if (step == ShinyEggStep::NOTHING_LEFT){
        HELD_ADVANCES.set(hunt.held_advances);
        return no_shiny_egg_left_message();
    }
    const std::string message = hunt.plan->message(hunt.gender_threshold);
    if (message != hunt.message){
        hunt.message = message;
        env.log(message, COLOR_BLUE);
    }
    const std::vector<HeldEgg> eggs = hunt.plan->eggs();
    if (eggs.size() == 1 && eggs[0].advances != HELD_ADVANCES){
        remember_held_egg(env.console, eggs[0].seed, eggs[0].advances);
    }

    if (step == ShinyEggStep::SAME_TARGET){
        set_pickup_history(hunt, hist, frame_targets.pickup);
        return "";
    }
    const std::optional<ShinyEggTarget> next = hunt.plan->next_target(
        hunt.target, hunt.seeds, shiny_egg_filters(hunt), hunt.cancelled
    );
    if (next && next->seed.seed == frame_targets.pickup.seed && next->advances == advances
        && next->probability >= least_probability(hunt)
    ){
        hunt.target = *next;
        env.log(std::format("The target stays the same ({:.1f}% that a hit is shiny).", next->probability * 100));
        set_pickup_history(hunt, hist, frame_targets.pickup);
        return "";
    }
    return go_to_shiny_egg(env, hunt, hist, frame_targets, next);
}

//  For RngParityCheck, which looks at the last pickups.
void EggRng::set_pickup_history(const ShinyEggHunt& hunt, EggCalibrationHistories& hist, const EggFrameTarget& target){
    const std::optional<HeldEgg> likeliest = hunt.plan->likeliest_egg();
    hist.pickup = hunt.timing && likeliest
        ? pickups_of_timing(hunt.eggs, *hunt.timing, *likeliest, target.seed, target.advances)
        : RngCalibrationHistory();
}

//  The timing that was found stays, that of the seed too.
std::string EggRng::go_to_shiny_egg(
    SingleSwitchProgramEnvironment& env, ShinyEggHunt& hunt,
    EggCalibrationHistories& hist, EggFrameTargets& frame_targets, const std::optional<ShinyEggTarget>& target
){
    const EggFrameTarget old_target = frame_targets.pickup;
    const std::string problem = aim_at_shiny_egg(env, hunt, frame_targets, target);
    if (problem.empty()){
        hunt.pickup_calibrations.seed_offset = hist.calibrations.seed_offset;
        move_seeds_to_target(
            hist.wild, old_target.seed_values, old_target.seed_position,
            frame_targets.pickup.seed_values, frame_targets.pickup.seed_position
        );
        set_pickup_history(hunt, hist, frame_targets.pickup);
    }
    return problem;
}

std::string EggRng::aim_at_other_parity(
    SingleSwitchProgramEnvironment& env, ShinyEggHunt& hunt,
    EggCalibrationHistories& hist, EggFrameTargets& frame_targets
){
    const uint64_t advances = frame_targets.pickup.advances;
    env.log(out_of_reach_message(advances), COLOR_RED);
    hunt.parity = advances % 2 == 0 ? RngTargetFilters::Parity::ODD : RngTargetFilters::Parity::EVEN;
    return go_to_shiny_egg(
        env, hunt, hist, frame_targets, hunt.plan->best_target(hunt.seeds, shiny_egg_filters(hunt), hunt.cancelled)
    );
}

//  The matches of an egg that hatched with each of the eggs that can be the one that waits.
static EggHits search_held_eggs(
    Logger& logger, AdvRngEggSearcher& searcher, AdvRngFilters& filters,
    const std::vector<HeldEgg>& eggs, const EggFrameTarget& pickup, uint64_t radius,
    AdvIVs& PARENT_A, AdvIVs& PARENT_B, AdvEggCompatibility compatibility, int16_t gender_threshold
){
    EggHits ret;
    for (const HeldEgg& egg : eggs){
        const EggHits hits = searcher.search(
            filters, { egg.seed }, egg.advances, egg.advances,
            { pickup.seed }, pickup.advances - std::min(pickup.advances, radius), pickup.advances + radius,
            PARENT_A, PARENT_B, compatibility,
            gender_threshold, 0
        );
        ret.insert(ret.end(), hits.begin(), hits.end());
    }
    logger.log("Number of search hits: " + std::to_string(ret.size()));
    return ret;
}

//  "Make the egg shiny" learns the timing from all eggs together (held_timing() and pickup_timing()), and that of the
//  seed from every wild Pokemon that tells it. These are for what refine_egg_calibration() and
//  refine_calibration_with_rare_candy() make of a single one.
struct HistoriesOfOne{
    RngUncertainHistory uncertain;
    RngCalibrationHistory calibration;
};


bool EggRng::reset_and_check_seed(
    SingleSwitchProgramEnvironment& env, 
    ProControllerContext& context,
    EggRng_Descriptor::Stats& stats,
    EggCalibrationHistories& hist,
    const EggFrameTargets& frame_targets,
    AdvRngWildSearcher& wild_searcher,
    WallClock& timestamp,
    uint16_t& current_seed,
    uint64_t& balls_left,
    uint64_t& candies_left,
    uint16_t& failed_searches,
    uint16_t& times_not_held,
    bool& shiny_found,
    const bool& previously_hit_held_frame,
    Milliseconds& launch_delay,
    const std::set<std::string>& SPECIES_LIST,
    bool pickup_frame,
    ShinyEggHunt* hunt
){
    RngCalibrations& calibrations = hist.calibrations;
    RngUncertainHistory& wild_uncertain_history = hist.wild_uncertain;
    RngCalibrationHistory& wild_history = hist.wild;

    const EggFrameTarget& frame_target = frame_targets.frame(pickup_frame);
    const uint64_t& SEED_DELAY = frame_target.seed_delay;
    const std::vector<uint16_t>& SEED_VALUES = frame_target.seed_values;
    const int16_t& SEED_POSITION = frame_target.seed_position;
    const SeedButton& SEED_BUTTON = frame_target.seed_button;
    const BlackoutButton& EXTRA_BUTTON = frame_target.extra_button;

    static const uint64_t WILD_ADVANCES_RADIUS = 4096;
    
    //  "Make the egg shiny" learns the seed timing from the wild Pokemon alone: shiny_egg_calibrations().
    const uint16_t MAX_HISTORY_LENGTH = hunt != nullptr ? 5 : 2;

    send_program_status_notification(
        env, NOTIFICATION_STATUS_UPDATE,
        pickup_frame ? "Calibrating pickup frame" : "Calibrating held frame"
    );
    env.update_stats();

    uint64_t advances = frame_target.advances;
    PokemonFRLG_RngTarget target = pickup_frame ? PokemonFRLG_RngTarget::eggpickup : PokemonFRLG_RngTarget::eggheld;  

    if (hunt != nullptr){
        calibrations = shiny_egg_calibrations(env, *hunt, hist, frame_target, pickup_frame, times_not_held);
    }else{
        select_calibrations_for_frame(
            env, hist, SEED_VALUES, SEED_POSITION, advances, pickup_frame, previously_hit_held_frame, times_not_held
        );
    }

    uint64_t ingame_advances = advances - CONTINUE_SCREEN_FRAMES;

    RngTimings timings = prepare_timings(
        env.console, target,
        SEED_DELAY, CONTINUE_SCREEN_FRAMES, ingame_advances,
        false, calibrations,
        FIXED_SEED_OFFSET
    );

    // Step 1: reset and perform blind sequence
    env.log("Resetting Game...");
    reset_and_perform_blind_sequence(
        env.console, context, LANGUAGE, target,
        SEED_BUTTON, EXTRA_BUTTON,
        timings, launch_delay, false, PROFILE
    );
    stats.resets++; 

    RNG_FILTERS.reset();
    if (pickup_frame){
        PICKUP_CALIBRATION.set_calibrations(calibrations);
    }else{
        HELD_CALIBRATION.set_calibrations(calibrations);
    }

    // grab a timestamp after the blind button presses are over
    // this is used for estimating what advances wild encounters and test pickups occur on
    timestamp = current_time(); //

    // Step 2: walk to the pond
    if (pickup_frame){
        walk_from_daycare_man_to_pond(env.console, context);
    }else{
        leave_pokecenter(env.console, context);

        DaycareManWatcher egg_ready(COLOR_RED);
        context.wait_for_all_requests();
        int ret = wait_until(
            env.console, context,
            std::chrono::milliseconds(5000),
            { egg_ready }
        );

        if (ret < 0){
            env.log("Egg not ready. Resetting...");
            times_not_held++;
            return false;
        }
        env.log("Egg ready. Checking seed...");
        times_not_held = 0;

        walk_from_daycare_to_pond(env.console, context);
    }

    // Step 3: Catch a wild encounter and use it to determine the current seed
    AdvObservedPokemon pokemon;
    const RngStats* species_stats = nullptr;
    AdvRngFilters filters;
    uint64_t wild_advances_estimate;
    WildCatchOutcome catch_outcome = catch_wild_for_seed_id(
        env, context, stats.errors, NOTIFICATION_ERROR_RECOVERABLE, LANGUAGE,
        timestamp, advances, pickup_frame ? 2 : 0,
        balls_left, SPECIES_LIST,
        pokemon, species_stats, filters, wild_advances_estimate,
        [&](const AdvRngFilters& f){ RNG_FILTERS.set(f); }
    );
    shiny_found = (catch_outcome == WildCatchOutcome::shiny);
    if (shiny_found){
        env.log(
            "This is the wild Pokemon, not the egg: catch it yourself. If you save the game after that, repeat the "
            "in-game setup and start at \"Parents Dropped Off\" the next time."
        );
        return true;
    }
    if (catch_outcome == WildCatchOutcome::failed){
        return false;
    }

    // For the wild step we only need to confirm the correct seed was hit; advance timing is
    // irrelevant and wild_history is largely unused, so result_determined just checks same_seeds.
    HistoriesOfOne one_wild;
    std::vector<AdvRngState> search_hits = refine_calibration_with_rare_candy(
        env, context, LANGUAGE, pokemon, filters, species_stats->base_stats,
        hunt != nullptr ? one_wild.uncertain : wild_uncertain_history,
        hunt != nullptr ? one_wild.calibration : wild_history, calibrations,
        MAX_HISTORY_LENGTH, candies_left, AdvRngMethod::Any, false,
        stats.errors, NOTIFICATION_ERROR_RECOVERABLE,
        [&](AdvRngFilters& f){
            if (hunt != nullptr){
                return search_far_seeds_first(
                    env.console, SEED_VALUES, SEED_POSITION, SEED_RADIUS, wild_advances_estimate, WILD_ADVANCES_RADIUS,
                    [&](const std::vector<uint16_t>& seeds, uint64_t min_advances, uint64_t max_advances){
                        return wild_searcher.search(f, seeds, min_advances, max_advances, species_stats->gender_threshold);
                    }
                );
            }
            return get_wild_search_results(env.console, wild_searcher, f, SEED_VALUES, SEED_POSITION, SEED_RADIUS, wild_advances_estimate, WILD_ADVANCES_RADIUS, species_stats->gender_threshold);
        },
        [&](const std::vector<AdvRngState>& h){
            if (pickup_frame){ PICKUP_CALIBRATION.set_hits(h); }else{ HELD_CALIBRATION.set_hits(h); }
        },
        [&](const AdvRngFilters& f){ RNG_FILTERS.set(f); },
        [](const std::vector<AdvRngState>& h){ return same_seeds(h); }
    );
    candies_left -= uint64_t(pokemon.stats.size() - 1);

    //  AIPlaysAll: "Make the egg shiny" has the egg already in the pickup part. It is only left behind on another seed.
    if (hunt != nullptr){
        hunt->seed_known = !search_hits.empty() && same_seeds(search_hits);
        if (hunt->seed_known){
            wild_history.results.emplace_back(search_hits[0]);
            wild_history.calibrations.emplace_back(calibrations);
            wild_history.total_results++;
            if (wild_history.results.size() > MAX_HISTORY_LENGTH){
                wild_history.results.erase(wild_history.results.begin());
                wild_history.calibrations.erase(wild_history.calibrations.begin());
            }
        }
        if (!hunt->seed_known && pickup_frame && can_be_on_seed(search_hits, frame_target.seed)){
            env.log("The wild Pokemon does not tell the seed. The egg can be the shiny one all the same. Hatching it...");
            failed_searches = search_hits.empty() ? uint16_t(failed_searches + 1) : uint16_t(0);
            return true;
        }
        if (!hunt->seed_known && !pickup_frame && !search_hits.empty()){
            env.log("The wild Pokemon fits more than one seed, so this egg cannot be saved. Resetting...");
            failed_searches = 0;
            return false;
        }
    }

    if (search_hits.size() == 0){
        env.log("No Wild RNG matches found. Resetting...");
        failed_searches++;
        return false;
    }else{
        env.log("Wild RNG search finished.");
        failed_searches = 0;
    }

    if (search_hits[0].seed != SEED_VALUES[SEED_POSITION]){
        env.log("Wrong seed hit.");
        if (pickup_frame || previously_hit_held_frame){
            return false;
        }
    }else{
        env.log("Hit target seed.");
    }

    current_seed = search_hits[0].seed;
    return true;
}

//  AIPlaysAll: "hits" are the matches of the egg that just hatched.
static void count_egg_method(
    Logger& logger, EggMethodCounts& methods, const std::vector<std::pair<AdvRngState, AdvRngState>>& hits
){
    methods.add(hits);
    const std::string message = methods.message();
    if (!message.empty()){
        logger.log(message, COLOR_BLUE);
    }
}

bool EggRng::held_frame_check(
    SingleSwitchProgramEnvironment& env,
    ProControllerContext& context,
    EggRng_Descriptor::Stats& stats,
    EggCalibrationHistories& hist,
    AdvRngEggSearcher& egg_searcher,
    const WallClock& timestamp,
    const uint16_t& current_seed,
    uint64_t& candies_left,
    uint16_t& failed_searches,
    bool& shiny_found,
    bool& previously_hit_held_frame,
    const EggFrameTarget& TARGET,
    const RngStats& EGG_STATS,
    AdvIVs& PARENT_A,
    AdvIVs& PARENT_B,
    ShinyEggHunt* hunt
){
    RngCalibrations& calibrations = hist.calibrations;
    RngUncertainHistory& egg_uncertain_history = hist.egg_uncertain;
    RngCalibrationHistory& held_calibration_history = hist.held;

    static const uint64_t HELD_CHECK_ADVANCES_RADIUS = 8092;

    static const uint16_t MAX_HISTORY_LENGTH = 10;
    static const uint64_t INITIAL_ADVANCES_RADIUS = 128;

    uint64_t advances_radius = 
        previously_hit_held_frame ? 4 
        : hunt != nullptr ? hunt->search_radius()
        : get_advances_radius(env.console, held_calibration_history, INITIAL_ADVANCES_RADIUS);

    pbf_mash_button(context, BUTTON_B, 5000ms); // return to overworld
    walk_from_pond_to_daycare_man(env.console, context);

    // decide if it's a good idea to save and commit to this held frame
    std::optional<uint64_t> shiny_egg;
    if (hunt != nullptr){
        shiny_egg = shiny_egg_to_save(env, *hunt, calibrations, TARGET, current_seed);
    }
    bool locked_in = false;
    if (shiny_egg || (previously_hit_held_frame && (current_seed == TARGET.seed))){
        if (ROCK_SMASH){
            env.log("Smashing rock on the beach...");
            smash_daycare_rock(env.console, context);
        }
        env.log("Committing to this Held Frame and saving the game...");
        save_game_to_overworld(env.console, context);
        locked_in = true;
    }
    if (shiny_egg){
        //  If the program is stopped from here on, it can go on with this egg.
        context.wait_for_all_requests();
        remember_held_egg(env.console, current_seed, *shiny_egg);
        STARTING_POINT.set(EggProgramState::pickup_calibration);
    }

    // collect and hatch egg
    egg_pickup(env.console, context);
    WallDuration elapsed = current_time() - timestamp;
    pbf_press_button(context, BUTTON_MINUS, 200ms, 800ms); // hop on bike
    hatch_daycare_egg(env.console, context);
    shiny_found = shiny_check_summary(env.console, context);
    if (shiny_found){
        return true;
    }

    // read stats
    AdvObservedPokemon observed_egg = read_summary(env.console, context, LANGUAGE);
    observed_egg.level[0] = 5;
    AdvRngFilters filters = observation_to_filters(observed_egg, EGG_STATS.base_stats, AdvRngMethod::Any);
    RNG_FILTERS.set(filters);

    // narrow down possible hits 
    auto elapsed_ms = std::chrono::duration_cast<Milliseconds>(elapsed);
    uint64_t advances_estimate = uint64_t(TARGET.advances + 2 * elapsed_ms.count() / FRLG_FRAME_DURATION);
    env.log("Test pickup advances estimate: " + std::to_string(advances_estimate));    

    auto search_eggs = [&](AdvRngFilters& f, uint64_t radius){
        return get_egg_search_results(
            env.console, egg_searcher, f,
            { current_seed }, { current_seed },
            TARGET.advances, radius, advances_estimate, HELD_CHECK_ADVANCES_RADIUS,
            PARENT_A, PARENT_B, COMPATIBILITY,
            EGG_STATS.gender_threshold, 0
        );
    };
    std::vector<std::pair<AdvRngState, AdvRngState>> egg_hits;
    HistoriesOfOne one_egg;
    std::vector<AdvRngState> held_hits = refine_egg_calibration(
        env, context, LANGUAGE, observed_egg, filters, EGG_STATS.base_stats,
        hunt != nullptr ? one_egg.uncertain : egg_uncertain_history,
        hunt != nullptr ? one_egg.calibration : held_calibration_history, calibrations,
        MAX_HISTORY_LENGTH, candies_left,
        EggRefineOptions{ true, 1, 0 },
        stats.errors, NOTIFICATION_ERROR_RECOVERABLE,
        [&](AdvRngFilters& f){
            egg_hits = search_eggs(f, advances_radius);
            return egg_hits;
        },
        [&](const std::vector<AdvRngState>& h){ HELD_CALIBRATION.set_hits(h); },
        [&](const AdvRngFilters& f){ RNG_FILTERS.set(f); },
        [&](const std::vector<std::pair<AdvRngState, AdvRngState>>& pairs){
            return all_indistinguishable(pairs, egg_searcher, EGG_STATS.gender_threshold, PARENT_A, PARENT_B);
        }
    );

    candies_left -= uint64_t(observed_egg.stats.size() - 1);

    env.log("RNG Search finished");
    count_egg_method(env.console, hist.methods, egg_hits);
    if (held_hits.empty() && !search_eggs(filters, INITIAL_ADVANCES_RADIUS).empty()){
        //  The search radius has become smaller since: a miss, not an egg that cannot match.
        env.log("The egg matches further away from the target.");
        failed_searches = 0;
    }else{
        update_failed_searches(failed_searches, held_hits);
    }

    //  "Make the egg shiny" takes any egg that it knows. What just hatched came from the same save, and it tells better
    //  which one that is.
    if (hunt != nullptr){
        hunt->eggs.push_back({ TARGET.advances, calibrations, search_eggs(filters, SHINY_EGG_RADIUS) });
        if (!shiny_egg){
            hunt->timing = held_timing(hunt->eggs, hunt->held_calibrations);
            return false;
        }
        hunt->held_eggs = held_eggs_in_save(
            current_seed, COMPATIBILITY, EGG_SPECIES.slug(), hunt->eggs, hunt->held_calibrations
        );
        const std::optional<uint64_t> clear = clear_held_advances(hunt->held_eggs);
        if (clear && *clear != *shiny_egg){
            remember_held_egg(env.console, current_seed, *clear);
        }
        return true;
    }

    bool possibly_hit_held_frame = false;
    if (egg_uncertain_history.results.size()){
        for (const AdvRngState& hit : held_hits){
            if (have_hit_target(TARGET.seed, TARGET.advances, hit)){
                possibly_hit_held_frame = true;
                break;
            }
        }
    }

    if (held_calibration_history.results.empty()){
        return false;
    }

    bool definitely_hit_held_frame = confirm_held_frame_hit(
        held_calibration_history, egg_uncertain_history, locked_in, TARGET.seed, TARGET.advances
    );

    if (locked_in && definitely_hit_held_frame){
        env.log("Hit the target held frame!");
    }else if (!locked_in && definitely_hit_held_frame){
        env.log("Confirmed hit on the target held frame!");
    }else if(possibly_hit_held_frame){
        env.log("Possibly hit target held frame.");
    }else{
        env.log("Missed the target held frame.");
    }

    if (locked_in && !(definitely_hit_held_frame || possibly_hit_held_frame)){
        STARTING_POINT.set(EggProgramState::held_prep);
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "EggRng(): Missed held frame after saving. Restart the program after repeating the manual in-game setup.",
            env.console
        ); 
    }

    previously_hit_held_frame = definitely_hit_held_frame;

    return (locked_in && (definitely_hit_held_frame || possibly_hit_held_frame));
}


bool EggRng::pickup_frame_check(
    SingleSwitchProgramEnvironment& env, 
    ProControllerContext& context,
    EggRng_Descriptor::Stats& stats,
    EggCalibrationHistories& hist,
    AdvRngEggSearcher& egg_searcher,
    uint64_t& candies_left,
    uint16_t& failed_searches,
    bool& shiny_found,
    const EggFrameTargets& TARGETS,
    const RngStats& EGG_STATS,
    AdvIVs& PARENT_A,
    AdvIVs& PARENT_B,
    std::vector<AdvRngMethod>& methods_hit,
    ShinyEggHunt* hunt
){
    RngCalibrations& calibrations = hist.calibrations;
    RngUncertainHistory& egg_uncertain_history = hist.egg_uncertain;
    RngCalibrationHistory& pickup_calibration_history = hist.pickup;
    const size_t results_before = pickup_calibration_history.total_results;
    methods_hit.clear();

    static const uint16_t MAX_HISTORY_LENGTH = 5;
    static const uint64_t INITIAL_ADVANCES_RADIUS = 128;

    uint64_t advances_radius =
        hunt != nullptr ? hunt->search_radius()
        : get_advances_radius(env.console, pickup_calibration_history, INITIAL_ADVANCES_RADIUS);

    pbf_mash_button(context, BUTTON_B, 5000ms); // return to overworld
    walk_from_pond_to_daycare_man(env.console, context);

    // egg already collected. Hatch...
    pbf_press_button(context, BUTTON_MINUS, 200ms, 800ms); // hop on bike
    hatch_daycare_egg(env.console, context);
    shiny_found = shiny_check_summary(env.console, context, 1);
    if (shiny_found){
        return true;
    }
    if (hunt != nullptr && !hunt->seed_known){
        return false;
    }

    // ... read ...
    AdvObservedPokemon observed_egg = read_summary(env.console, context, LANGUAGE);
    observed_egg.level[0] = 5;
    AdvRngFilters filters = observation_to_filters(observed_egg, EGG_STATS.base_stats, AdvRngMethod::Any);
    RNG_FILTERS.set(filters);

    // ...and narrow down possible hits
    const EggFrameTarget& TARGET = TARGETS.pickup;
    auto search_eggs = [&](AdvRngFilters& f, uint64_t radius){
        if (hunt != nullptr){
            return search_held_eggs(
                env.console, egg_searcher, f, hunt->held_eggs, TARGET, radius,
                PARENT_A, PARENT_B, COMPATIBILITY, EGG_STATS.gender_threshold
            );
        }
        return get_egg_search_results(
            env.console, egg_searcher, f,
            { TARGETS.held.seed }, { TARGET.seed },
            TARGETS.held.advances, 0, TARGET.advances, radius,
            PARENT_A, PARENT_B, COMPATIBILITY,
            EGG_STATS.gender_threshold, 0
        );
    };
    std::vector<std::pair<AdvRngState, AdvRngState>> egg_hits;
    HistoriesOfOne one_egg;
    std::vector<AdvRngState> pickup_hits = refine_egg_calibration(
        env, context, LANGUAGE, observed_egg, filters, EGG_STATS.base_stats,
        hunt != nullptr ? one_egg.uncertain : egg_uncertain_history,
        hunt != nullptr ? one_egg.calibration : pickup_calibration_history, calibrations,
        MAX_HISTORY_LENGTH, candies_left,
        EggRefineOptions{ false, 2, 1 },
        stats.errors, NOTIFICATION_ERROR_RECOVERABLE,
        [&](AdvRngFilters& f){
            egg_hits = search_eggs(f, advances_radius);
            return egg_hits;
        },
        [&](const std::vector<AdvRngState>& h){ PICKUP_CALIBRATION.set_hits(h); },
        [&](const AdvRngFilters& f){ RNG_FILTERS.set(f); },
        [&](const std::vector<std::pair<AdvRngState, AdvRngState>>& pairs){
            return all_indistinguishable(pairs, egg_searcher, EGG_STATS.gender_threshold, PARENT_A, PARENT_B);
        }
    );
    candies_left -= uint64_t(observed_egg.stats.size() - 1);

    env.log("RNG Search finished");
    count_egg_method(env.console, hist.methods, egg_hits);

    //  Whether these eggs keep failing to match is up to ShinyEggPlan: learn_from_egg().
    if (hunt != nullptr){
        hunt->eggs.push_back({ TARGET.advances, calibrations, search_eggs(filters, SHINY_EGG_RADIUS) });
        return false;
    }

    if (pickup_hits.empty() && !search_eggs(filters, INITIAL_ADVANCES_RADIUS).empty()){
        //  The search radius has become smaller since: a miss, not an egg that cannot match.
        env.log("The egg matches further away from the target.");
        failed_searches = 0;
    }else{
        update_failed_searches(failed_searches, pickup_hits);
    }

    // an egg without a clear result says nothing: the newest result is then of an earlier egg
    if (pickup_calibration_history.total_results == results_before){
        return false;
    }

    if (!have_hit_target(TARGET.seed, TARGET.advances, pickup_calibration_history.results.back())){
        return false;
    }

    // the methods that give this egg on the target frame
    std::vector<AdvRngState> target_hits;
    for (const auto& pair : search_eggs(filters, 0)){
        target_hits.emplace_back(pair.second);
    }
    methods_hit = methods_on_target(TARGET.seed, TARGET.advances, target_hits);
    return true;
}


void EggRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    /*
    * Settings: Text Speed fast
    */

    EggRng_Descriptor::Stats& stats = env.current_stats<EggRng_Descriptor::Stats>();

    require_switch_for_rng(env.console);
    home_black_border_check(env.console, context);
    check_free_party_slots(env.console, context, STARTING_POINT == EggProgramState::pickup_calibration ? 2 : 3);

    const RngStats* egg_stats = frlg_rng_stats().get_nothrow(EGG_SPECIES.slug());
    if (egg_stats == nullptr){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "Egg species not found in base stats database: " + EGG_SPECIES.slug(),
            env.console
        );
    }
    const RngStats& EGG_STATS = *egg_stats;

    // get the relevant encounter slots
    EncountersDatabase encounters_data(GAME_VERSION == GameVersion::firered ? "PokemonFRLG/EncounterSlotsFR.json" : "PokemonFRLG/EncounterSlotsLG.json");
    std::map<std::string, std::vector<AdvEncounterSlot>> location_map = encounters_data.get_throw("surfing");
    std::vector<AdvEncounterSlot> ENCOUNTER_SLOTS = location_map.find("four_island")->second;
    env.log("Pond Encounter slots");
    for (size_t i=0; i<ENCOUNTER_SLOTS.size(); i++){
        AdvEncounterSlot& slot = ENCOUNTER_SLOTS[i];
        env.log("   Slot " + std::to_string(i) + ": " + slot.species + " " + std::to_string(slot.minlevel) + "-" + std::to_string(slot.maxlevel));
    }    

    std::set<std::string> SPECIES_LIST;
    for (auto slot : ENCOUNTER_SLOTS){
        SPECIES_LIST.emplace(slot.species);
    }

    const SeedsDatabase seeds_db(seeds_json_path(GAME_VERSION == GameVersion::firered, LANGUAGE));
    warn_of_english_seed_list(env, NOTIFICATION_STATUS_UPDATE, LANGUAGE);

    ParentIVsRow& rowA = static_cast<ParentIVsRow&>(*PARENT_IVS.table()[0]);
    ParentIVsRow& rowB = static_cast<ParentIVsRow&>(*PARENT_IVS.table()[1]);
    AdvIVs PARENT_A = { rowA.hp, rowA.atk, rowA.def, rowA.spa, rowA.spd, rowA.spe };
    AdvIVs PARENT_B = { rowB.hp, rowB.atk, rowB.def, rowB.spa, rowB.spd, rowB.spe };

    // AIPlaysAll: "Make the egg shiny". Null if it is off.
    std::unique_ptr<ShinyEggHunt> hunt;
    if (SHINY_EGG){
        hunt = start_shiny_egg(env, seeds_db, EGG_STATS, PARENT_A, PARENT_B);
        hunt->cancelled = [&context]{ return context.cancelled(); };
    }
    // It never goes back to the held seed of an egg that waits already, and looks at the advances around it too.
    const bool held_target_needed = !hunt || STARTING_POINT != EggProgramState::pickup_calibration;

    // held timings
    const uint16_t TARGET_HELD_SEED = parse_seed(env.console, HELD_SEED);
    const SeedMatch held_match = seeds_db.find_seed(TARGET_HELD_SEED, SOUND, SEED_RADIUS * WIDER_SEED_SEARCH);
    if (!held_match.found && held_target_needed){
        if (hunt){
            throw UserSetupError(env.console, held_seed_not_found_message(seed_with_egg(
                hunt->seeds, HELD_ADVANCES, COMPATIBILITY, find_target_min_seed_time_ms(HELD_CALIBRATION.seed_calibration)
            )));
        }
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "EggRng(): Held Seed was not found in the seed database for this game version, language, and sound setting.",
            env.console
        );
    }
    env.log("Target Held Seed Value: " + to_hex_string(TARGET_HELD_SEED)
        + " (delay " + std::to_string(held_match.seed_delay) + "ms, button mode " + held_match.button_mode + ")");

    if (!held_match.found){
        env.log(
            "The Held Seed is not in the seed list for this game version, language and sound setting. Is it a typing error? "
            "With another seed than that of the egg that waits, no egg will ever be shiny.",
            COLOR_ORANGE
        );
    }

    // An advance on which the game makes no egg cannot be hit. The pickup frames count on it too: the eggs are
    // compared with the one of the held target.
    const std::string no_egg = no_egg_on_target_message(
        TARGET_HELD_SEED, HELD_ADVANCES, COMPATIBILITY, STARTING_POINT == EggProgramState::pickup_calibration
    );
    const std::string other_species = other_species_on_target_message(
        EGG_SPECIES.slug(), TARGET_HELD_SEED, HELD_ADVANCES
    );
    if (no_egg.empty() && !other_species.empty() && held_target_needed){
        throw UserSetupError(env.console, other_species);
    }
    if (!no_egg.empty()){
        if (held_target_needed){
            throw UserSetupError(env.console, no_egg);
        }
        env.log(
            "The game makes no egg on exactly these Held Advances. The program looks at the "
            + std::to_string(SHINY_EGG_RADIUS) + " advances before and after them."
        );
    }

    EggFrameTargets frame_targets{
        egg_frame_target(TARGET_HELD_SEED, HELD_ADVANCES, held_match),
        {}
    };

    // pickup timings
    if (hunt){
        if (held_target_needed){
            env.log(
                "Looking for a shiny pickup for the egg of the held target, to see that there is one. "
                "The real target follows once there is an egg in the save."
            );
        }
        std::vector<HeldEgg> held_eggs = held_eggs_around(
            TARGET_HELD_SEED, HELD_ADVANCES, held_target_needed ? 0 : SHINY_EGG_RADIUS, COMPATIBILITY
        );
        std::erase_if(held_eggs, [&](const HeldEgg& egg){
            return !egg_can_be_species(EGG_SPECIES.slug(), egg.pid_low);
        });
        const std::string problem = plan_shiny_egg(
            env, *hunt, frame_targets, !held_target_needed, std::move(held_eggs)
        );
        context.throw_if_cancelled();
        if (!problem.empty()){
            throw UserSetupError(env.console, problem);
        }
    }else{
        const uint16_t TARGET_PICKUP_SEED = parse_seed(env.console, PICKUP_SEED);
        const SeedMatch pickup_match = seeds_db.find_seed(TARGET_PICKUP_SEED, SOUND, SEED_RADIUS * WIDER_SEED_SEARCH);
        if (!pickup_match.found){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "EggRng(): Pickup Seed was not found in the seed database for this game version, language, and sound setting.",
                env.console
            );
        }
        env.log("Target Pickup Seed Value: " + to_hex_string(TARGET_PICKUP_SEED)
            + " (delay " + std::to_string(pickup_match.seed_delay) + "ms, button mode " + pickup_match.button_mode + ")");
        frame_targets.pickup = egg_frame_target(TARGET_PICKUP_SEED, PICKUP_ADVANCES, pickup_match);
    }

    // searchers
    AdvRngWildSearcher wild_searcher(TARGET_HELD_SEED, HELD_ADVANCES, ENCOUNTER_SLOTS, AdvRngMethod::Any);
    AdvRngEggSearcher egg_searcher(
        TARGET_HELD_SEED, HELD_ADVANCES, frame_targets.pickup.seed, frame_targets.pickup.advances, EGG_METHOD
    );

    if (!hunt){
        AdvPokemonResult target_result = egg_searcher.generate_pokemon(PARENT_A, PARENT_B);
        RNG_TARGET.set_target(target_result, EGG_SPECIES.slug(), 5);
        log_target_pokemon(env.console, target_result, EGG_SPECIES.slug(), 5, egg_method_name(EGG_METHOD));
    }
    if (parent_ivs_not_set(PARENT_A, PARENT_B)){
        env.log(
            "Every Parent IV is still 31, the default. The eggs are only recognized with the IVs of your own two parents.",
            COLOR_ORANGE
        );
    }

    Milliseconds launch_delay = INITIAL_LAUNCH_DELAY;

    const RngCalibrations initial_held_calibrations = {
        HELD_CALIBRATION.seed_calibration / FRLG_FRAME_DURATION,
        HELD_CALIBRATION.csf_calibration,
        HELD_CALIBRATION.advances_calibration
    };

    EggCalibrationHistories hist(initial_held_calibrations);
    if (STARTING_POINT == EggProgramState::pickup_calibration){
        hist.calibrations = {
            PICKUP_CALIBRATION.seed_calibration / FRLG_FRAME_DURATION,
            PICKUP_CALIBRATION.csf_calibration,
            PICKUP_CALIBRATION.advances_calibration
        };
    }else{
        hist.calibrations = initial_held_calibrations;
    }

    log_calibrations(env.console, hist.calibrations, true);

    // check timings for the pickup phase before starting
    if (STARTING_POINT != EggProgramState::pickup_calibration){
        env.log("Checking held frame timings...");
        prepare_timings(
            env.console, PokemonFRLG_RngTarget::eggheld,
            frame_targets.held.seed_delay, CONTINUE_SCREEN_FRAMES, HELD_ADVANCES - CONTINUE_SCREEN_FRAMES,
            false, initial_held_calibrations,
            FIXED_SEED_OFFSET
        );
    }
    env.log("Checking pickup frame timings...");
    prepare_timings(
        env.console, PokemonFRLG_RngTarget::eggpickup,
        frame_targets.pickup.seed_delay, CONTINUE_SCREEN_FRAMES, frame_targets.pickup.advances - CONTINUE_SCREEN_FRAMES,
        false,
        {
            PICKUP_CALIBRATION.seed_calibration / FRLG_FRAME_DURATION,
            PICKUP_CALIBRATION.csf_calibration,
            PICKUP_CALIBRATION.advances_calibration
        },
        FIXED_SEED_OFFSET
    );

    bool shiny_found = false;

    bool previously_hit_held_frame = false;

    uint64_t balls_left = MAX_BALL_THROWS;
    uint64_t candies_left = MAX_RARE_CANDIES;
    uint16_t failed_searches = 0;
    //  Of the eggs only: a wild match sets failed_searches back to 0 before each egg.
    uint16_t failed_egg_searches = 0;
    std::string finish_message;
    uint16_t times_not_held = 0;
    RngParityCheck held_parity_check(LANGUAGE);
    RngParityCheck pickup_parity_check(LANGUAGE);

    // The methods of the last egg on the target frame. The same frame nearly always gives the same method,
    // so one more try is enough to know it.
    std::vector<AdvRngMethod> methods_hit;
    const AdvRngMethod TARGET_METHOD = EGG_METHOD;
    const uint8_t MAX_OTHER_METHOD_HITS = 2;
    uint8_t other_method_hits = 0;
    bool target_hit = false;

    EggProgramState program_state = STARTING_POINT;

    
    // main loop
    while (true){
        if (shiny_found){
            env.log("Shiny found!");
            stats.shinies++;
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

        // "Make the egg shiny" has nothing left to aim at. The save still has the egg, so the starting point stays.
        if (hunt && !finish_message.empty()){
            env.log(finish_message, COLOR_RED);
            break;
        }

        if (target_hit){
            env.log("Target Hit!");
            stats.nonshiny++;
            finish_message = nonshiny_hit_message();
            env.log(finish_message, COLOR_ORANGE);
            break;
        }

        if (other_method_hits >= MAX_OTHER_METHOD_HITS){
            finish_message = other_egg_method_message(TARGET_METHOD, methods_hit);
            break;
        }

        if (hunt){
            // It need not hit the held target, and it can take a pickup target that is within reach.
            if (pickup_parity_check.out_of_reach(hist.pickup, frame_targets.pickup.advances)){
                finish_message = aim_at_other_parity(env, *hunt, hist, frame_targets);
                context.throw_if_cancelled();
                pickup_parity_check = RngParityCheck(LANGUAGE);
                continue;
            }
        }else{
            // The save still has the egg that waits, so the starting point stays.
            const bool held_out_of_reach = held_parity_check.out_of_reach(hist.held, HELD_ADVANCES);
            if (held_out_of_reach || pickup_parity_check.out_of_reach(hist.pickup, PICKUP_ADVANCES)){
                finish_message = held_out_of_reach
                    ? "Held Advances: " + out_of_reach_message(HELD_ADVANCES)
                    : "Pickup Advances: " + out_of_reach_message(PICKUP_ADVANCES);
                env.log(finish_message, COLOR_RED);
                break;
            }
        }

        if (failed_searches >= 5){
            env.log("Failed to find any matches 5 times in a row");
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                no_matches_message(
                    std::abs((int64_t)HELD_CALIBRATION.seed_calibration) >= std::abs((int64_t)PICKUP_CALIBRATION.seed_calibration)
                        ? (int64_t)HELD_CALIBRATION.seed_calibration
                        : (int64_t)PICKUP_CALIBRATION.seed_calibration,
                    SEED_RADIUS
                ),
                env.console
            ); 
            break;
        }

        if (failed_egg_searches >= 5){
            env.log("Failed to find any matches for the egg 5 times in a row");
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                no_egg_matches_message(
                    program_state == EggProgramState::pickup_calibration,
                    parent_ivs_not_set(PARENT_A, PARENT_B)
                ),
                env.console
            ); 
            break;
        }

        if (stats.resets > MAX_RESETS){
            env.log("Max resets reached.");
            if (hunt && program_state == EggProgramState::pickup_calibration){
                finish_message = max_resets_without_shiny_egg_message(hunt->plan->sids().size());
                env.log(finish_message, COLOR_RED);
            }
            break;
        }

        bool hit_seed;
        bool held_finished;
        bool pickup_finished;

        WallClock timestamp; 

        uint16_t current_seed;

        uint64_t temp_balls_left;
        uint64_t temp_candies_left;

        switch (program_state){
        case EggProgramState::held_prep:
            prep_held_resets(env, context);
            hist.clear_uncertain();
            program_state = EggProgramState::held_calibration;
            STARTING_POINT.set(EggProgramState::held_calibration);
            continue;

        case EggProgramState::held_calibration:
            current_seed = 0;
            temp_balls_left = balls_left;
            temp_candies_left = candies_left;
            hit_seed = reset_and_check_seed(
                env, context, stats,
                hist, frame_targets, wild_searcher,
                timestamp, current_seed,
                temp_balls_left, temp_candies_left, failed_searches,
                times_not_held, shiny_found, previously_hit_held_frame,
                launch_delay,
                SPECIES_LIST,
                false, hunt.get()
            );

            if (!hit_seed || shiny_found) { continue; }

            held_finished = held_frame_check(
                env, context, stats,
                hist, egg_searcher,
                timestamp, current_seed,
                temp_candies_left, failed_egg_searches,
                shiny_found, previously_hit_held_frame,
                frame_targets.held,
                EGG_STATS, PARENT_A, PARENT_B, hunt.get()
            );
            stats.heldframes++;

            if (shiny_found){
                //  The egg hatched, so nothing waits at the Day Care once the player saves it.
                STARTING_POINT.set(EggProgramState::held_prep);
                continue;
            }

            if (held_finished){
                env.log(
                    hunt ? "The egg is in the save. Moving on to pickup frame calibration..."
                         : "Hit held frame after saving. Moving on to pickup frame calibration..."
                );
                stats.balls += (balls_left - temp_balls_left);
                stats.candies += (candies_left - temp_candies_left);
                balls_left = temp_balls_left;
                candies_left = temp_candies_left;
                hist.clear_uncertain();
                //  These wild Pokemon were caught on the Held Seed: they say nothing about the Pickup Seed.
                hist.wild = {};
                failed_egg_searches = 0;
                program_state = EggProgramState::pickup_calibration;
                STARTING_POINT.set(EggProgramState::pickup_calibration);
                hist.calibrations = {
                    PICKUP_CALIBRATION.seed_calibration / FRLG_FRAME_DURATION,
                    PICKUP_CALIBRATION.csf_calibration,
                    PICKUP_CALIBRATION.advances_calibration
                };
                if (hunt){
                    finish_message = plan_shiny_egg(env, *hunt, frame_targets, true, hunt->held_eggs);
                    context.throw_if_cancelled();
                }
            }
            continue;

        case EggProgramState::pickup_calibration:
            current_seed = 0; // unused here
            temp_balls_left = balls_left;
            temp_candies_left = candies_left;
            hit_seed = reset_and_check_seed(
                env, context, stats,
                hist, frame_targets, wild_searcher,
                timestamp, current_seed,
                temp_balls_left, temp_candies_left, failed_searches,
                times_not_held, shiny_found, previously_hit_held_frame,
                launch_delay,
                SPECIES_LIST,
                true, hunt.get()
            );

            if (!hit_seed || shiny_found) { continue; }

            pickup_finished = pickup_frame_check(
                env, context, stats,
                hist, egg_searcher,
                temp_candies_left, failed_egg_searches, shiny_found,
                frame_targets,
                EGG_STATS, PARENT_A, PARENT_B, methods_hit, hunt.get()
            );
            stats.pickupframes++;

            if (hunt && !shiny_found){
                finish_message = learn_from_egg(env, stats, *hunt, hist, frame_targets);
                context.throw_if_cancelled();
                continue;
            }

            if (!pickup_finished){
                env.log("Missed the target pickup frame.");
                continue;
            }

            if (!shiny_found && !methods_hit.empty()
                && std::find(methods_hit.begin(), methods_hit.end(), TARGET_METHOD) == methods_hit.end()
            ){
                other_method_hits++;
                stats.nonshiny++;
                env.log(other_egg_method_message(TARGET_METHOD, methods_hit), COLOR_ORANGE);
                if (other_method_hits < MAX_OTHER_METHOD_HITS){
                    env.log("Trying once more with the same timing.");
                }
                continue;
            }

            stats.balls += (balls_left - temp_balls_left);
            stats.candies += (candies_left - temp_candies_left);
            env.log("Hit pickup frame!");
            target_hit = !shiny_found;
            program_state = EggProgramState::finished;
            STARTING_POINT.set(EggProgramState::held_prep);
            continue;

        case EggProgramState::finished:
        default:
            break;
        }
    }

    if (GO_HOME_WHEN_DONE){
        pbf_press_button(context, BUTTON_HOME, 200ms, 1000ms);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, finish_message);

}



}
}
}
