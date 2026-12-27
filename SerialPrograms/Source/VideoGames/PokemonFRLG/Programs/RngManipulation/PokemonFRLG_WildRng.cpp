/*  Wild RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <set>
#include "Common/Cpp/Strings/StringTools.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Pokemon_LocationsDatabase.h"
#include "Pokemon/Pokemon_EncountersDatabase.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyHeldItemDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_WildEncounterReader.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_SafariOptimalAction.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "PokemonFRLG_RngNavigation.h"
#include "PokemonFRLG_HardReset.h"
#include "PokemonFRLG_RngCalibration.h"
#include "PokemonFRLG_RngLoopRoutines.h"
#include "PokemonFRLG_RngMessages.h"
#include "PokemonFRLG_RngParity.h"
#include "PokemonFRLG_RngStatsDatabase.h"
#include "PokemonFRLG_WildItem.h"
#include "PokemonFRLG_WildPid.h"
#include "PokemonFRLG_WildRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


WildRng_Descriptor::WildRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:WildRng",
        Pokemon::STRING_POKEMON + " FRLG", "Wild RNG",
        "Programs/PokemonFRLG/WildRng.html",
        "Automatically calibrate timings to hit a specific RNG target for FRLG random wild encounters.",
        PanelQualityStanding::OFFICIAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct WildRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , shinies(m_stats["Shinies"])
        , nonshiny(m_stats["Non-Shiny Hits"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Non-Shiny Hits", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& nonshiny;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> WildRng_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}

WildRng::~WildRng(){
    HELD_ITEM.remove_listener(*this);
    GAME_LOCATION.remove_listener(*this);
    SEED.remove_listener(*this);
}

WildRng::WildRng()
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
    , ENCOUNTER_TYPE(
        "<b>Encounter Type:</b>",
        {
            {EncounterType::grass, "grass", "Grass"},
            {EncounterType::rocksmash, "rocksmash", "Rock Smash"},
            {EncounterType::surfing, "surfing", "Surfing"},
            {EncounterType::oldrod, "oldrod", "Old Rod"},
            {EncounterType::goodrod, "goodrod", "Good Rod"},
            {EncounterType::superrod, "superrod", "Super Rod"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        EncounterType::grass
    )
    , LOCATIONS_DATABASE(std::make_shared<StringSelectDatabase>(make_locations_database("PokemonFRLG/Locations.json")))
    , GAME_LOCATION(
        "<b>Location:</b>",
        LOCATIONS_DATABASE,
        LockMode::LOCK_WHILE_RUNNING,
        "route_1"
    )    
    , RNG_METHOD(
        "<b>RNG Method:</b><br>"
        "This should usually be set to Method1 for Grass encounters. With a rod, Method4 is common too.<br>"
        "The method decides the IVs, not the nature or whether it is shiny.<br>"
        "All RNG methods are checked during calibration regardless of this setting.",
        {
            {AdvRngMethod::Method1, "Method1", "Method1"},
            {AdvRngMethod::Method2, "Method2", "Method2"},
            {AdvRngMethod::Method4, "Method4", "Method4"},

        },
        LockMode::LOCK_WHILE_RUNNING,
        AdvRngMethod::Method1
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
        10000, 700, 1000000000 // default, min
    )
    , HELD_ITEM(
        "<b>Held Item (experimental):</b><br>"
        "Aim for one that holds an item. The program then picks the Advances itself: from the ones above on, the same "
        + STRING_POKEMON + " where the item is most likely. Its nature and IVs can be any.",
        {
            {HeldItem::any, "any", "Any"},
            {HeldItem::common, "common", "The common item (50%)"},
            {HeldItem::rare, "rare", "The rare item (5%)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        HeldItem::any
    )
    , ITEM_DISTANCE(
        "<b>Item Distance:</b><br>"
        "How many random numbers after the " + STRING_POKEMON + " the game chooses its item. It differs per place and per "
        + STRING_POKEMON + ", and was only counted in an emulator: 92 at Mt. Moon, 94 in the Safari Zone. On a Switch it "
        "may be twice as many. The program corrects it with what it catches: the log says what it found.",
        LockMode::LOCK_WHILE_RUNNING,
        92, WildItemDistance::LOWEST, WildItemDistance::HIGHEST // default, min, max
    )
    , ITEM_SEARCH(
        "<b>Look This Far for the Item:</b><br>"
        "In advances after the target. Every 7,000 advances are a minute of waiting per reset.",
        LockMode::LOCK_WHILE_RUNNING,
        50000, 0, 100000000 // default, min, max
    )
    , ITEM_TID_SID(
        false,
        "<b>Shiny Too, for Trainer ID / Secret ID:</b><br>"
        "Example: 12345/54321. Empty: it does not have to be shiny.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "12345/54321"
    )
    , m_program_settings(
        "<font size=4><b>Program Settings</b></font>"
    )
    , AUTO_CATCH_SHINY(
        "<b>Auto Catch Shiny:</b><br>"
        "Attempt to catch shinies in the Safari Zone using the optimal catching strategy.<br>"
        "If the catch fails, reset and keep hunting.",
        LockMode::LOCK_WHILE_RUNNING,
        false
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
        0, 0, 98 // default, min, max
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
    PA_ADD_OPTION(ENCOUNTER_TYPE);
    PA_ADD_OPTION(GAME_LOCATION);
    PA_ADD_OPTION(RNG_METHOD);
    PA_ADD_OPTION(SEED);
    PA_ADD_OPTION(ADVANCES);
    PA_ADD_OPTION(HELD_ITEM);
    PA_ADD_OPTION(ITEM_DISTANCE);
    PA_ADD_OPTION(ITEM_SEARCH);
    PA_ADD_OPTION(ITEM_TID_SID);
    PA_ADD_OPTION(m_program_settings);
    PA_ADD_OPTION(AUTO_CATCH_SHINY);
    PA_ADD_OPTION(USE_TEACHY_TV);
    PA_ADD_OPTION(SEED_RADIUS);
    PA_ADD_OPTION(MAX_RESETS);
    PA_ADD_OPTION(MAX_BALL_THROWS);
    PA_ADD_OPTION(MAX_RARE_CANDIES);
    PA_ADD_OPTION(PROFILE);
    PA_ADD_OPTION(TAKE_VIDEO);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    WildRng::on_config_value_changed(this);
    GAME_LOCATION.add_listener(*this);
    SEED.add_listener(*this);
    HELD_ITEM.add_listener(*this);
}



void WildRng::on_config_value_changed(void* object){
    if (object == &SEED){
        SEED.set(StringTools::strip(static_cast<std::string>(SEED)));
        return;
    }

    AUTO_CATCH_SHINY.set_visibility(in_safari_zone() ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);

    const ConfigOptionState item = HELD_ITEM == HeldItem::any ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED;
    ITEM_DISTANCE.set_visibility(item);
    ITEM_SEARCH.set_visibility(item);
    ITEM_TID_SID.set_visibility(item);
}

bool WildRng::in_safari_zone() const{
    const std::string& loc_slug = GAME_LOCATION.slug();
    return loc_slug == "safari_zone_area_1_east"
        || loc_slug == "safari_zone_area_2_north"
        || loc_slug == "safari_zone_area_3_west"
        || loc_slug == "safari_zone_entrance";
}

namespace{

//  AIPlaysAll: the party menu shows a small bag next to a Pokemon that holds an item. From and to the overworld.
bool last_party_pokemon_holds_item(
    ConsoleHandle& console, ProControllerContext& context, Language language, StartMenuContext menu_context
){
    open_party_menu_from_overworld(console, context, menu_context);
    pbf_wait(context, 500ms);
    context.wait_for_all_requests();
    const PartySlot slot = detect_last_occupied_party_slot(console);
    PartyHeldItemDetector detector(COLOR_RED, &console.overlay(), slot, language);
    const bool holds_item = detector.detect(console.video().snapshot());
    pbf_mash_button(context, BUTTON_B, 2000ms);
    context.wait_for_all_requests();
    return holds_item;
}

}


void WildRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    /*
    * Settings: Text Speed fast
    */

    WildRng_Descriptor::Stats& stats = env.current_stats<WildRng_Descriptor::Stats>();

    require_switch_for_rng(env.console);
    home_black_border_check(env.console, context);
    check_free_party_slots(env.console, context, 1);

    RNG_FILTERS.reset();
    RNG_CALIBRATION.reset_hits();

    // get the relevant encounter slots
    EncountersDatabase encounters_data(GAME_VERSION == GameVersion::firered ? "PokemonFRLG/EncounterSlotsFR.json" : "PokemonFRLG/EncounterSlotsLG.json");

    EncounterType enc = ENCOUNTER_TYPE;
    int enc_idx = static_cast <int> (enc);
    auto enc_entry = ENCOUNTER_TYPE.database().find(enc_idx);
    std::string enc_slug = enc_entry->slug;


    std::string loc_slug = GAME_LOCATION.slug();

    std::map<std::string, std::vector<AdvEncounterSlot>> location_map = encounters_data.get_throw(enc_slug);
    if (location_map.find(loc_slug)==location_map.end()){
        throw UserSetupError(env.console, "The target encounter type / location combination could not be found.");
    }

    std::vector<AdvEncounterSlot> ENCOUNTER_SLOTS = location_map.find(loc_slug)->second;
    env.log("Encounter slots");
    for (size_t i=0; i<ENCOUNTER_SLOTS.size(); i++){
        AdvEncounterSlot& slot = ENCOUNTER_SLOTS[i];
        env.log("   Slot " + std::to_string(i) + ": " + slot.species + " " + std::to_string(slot.minlevel) + "-" + std::to_string(slot.maxlevel));
    }    

    std::set<std::string> SPECIES_LIST;
    for (auto slot : ENCOUNTER_SLOTS){
        if (slot.species.find("unown") != std::string::npos){
            SPECIES_LIST.emplace("unown");
        }else{
            SPECIES_LIST.emplace(slot.species);
        }
    }

    const bool SUPER_ROD = ENCOUNTER_TYPE == EncounterType::superrod;

    const bool UNOWN_BUMPS = (loc_slug == "tanoby_ruins_monean_chamber" ||
                              loc_slug == "tanoby_ruins_viapois_chamber");

    // prepare timings

    const uint16_t TARGET_SEED = parse_seed(env.console, SEED);
    SeedsDatabase seeds_db(seeds_json_path(GAME_VERSION == GameVersion::firered, LANGUAGE));
    warn_of_english_seed_list(env, NOTIFICATION_STATUS_UPDATE, LANGUAGE);
    const SeedMatch seed_match = seeds_db.find_seed(TARGET_SEED, SOUND, SEED_RADIUS * WIDER_SEED_SEARCH);
    if (!seed_match.found){
        throw UserSetupError(env.console, "The target Seed was not found in the seed database for this game version, language, and sound setting.");
    }
    const std::vector<uint16_t> SEED_VALUES = seed_match.seed_values;
    const int16_t SEED_POSITION = seed_match.seed_position;
    const uint64_t SEED_DELAY = seed_match.seed_delay;
    const SeedButton SEED_BUTTON = seed_match.seed_button;
    const BlackoutButton EXTRA_BUTTON = seed_match.extra_button;
    env.log("Seed delay: " + std::to_string(SEED_DELAY) + "ms, button mode: " + seed_match.button_mode
        + ", column: " + seed_match.column_name);

    PokemonFRLG_RngTarget TARGET = PokemonFRLG_RngTarget::sweetscent;

    const bool safari_zone = in_safari_zone();
    switch (ENCOUNTER_TYPE){
        case EncounterType::rocksmash:
            TARGET = PokemonFRLG_RngTarget::rocksmash;
            break;
        case EncounterType::grass:
            if (safari_zone){
                if (loc_slug == "safari_zone_area_1_east"){
                    TARGET = PokemonFRLG_RngTarget::safarizoneeast;
                }else if (loc_slug == "safari_zone_area_2_north"){
                    TARGET = PokemonFRLG_RngTarget::safarizonenorth;
                }else if (loc_slug == "safari_zone_area_3_west"){
                    TARGET = PokemonFRLG_RngTarget::safarizonewest;
                }else{
                    TARGET = PokemonFRLG_RngTarget::safarizonecenter;
                }
                break;
            }
        case EncounterType::surfing:
            TARGET = safari_zone ? PokemonFRLG_RngTarget::safarizonesurf : PokemonFRLG_RngTarget::sweetscent;
            break;
        case EncounterType::oldrod:
        case EncounterType::goodrod:
        case EncounterType::superrod:
            TARGET = safari_zone ? PokemonFRLG_RngTarget::safarizonefish : PokemonFRLG_RngTarget::fishing;
            break;
        default:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "WildRng(): Unrecognized encounter type",
                env.console
            ); 
    }

    static const int64_t FIXED_SEED_OFFSET = -845; // milliseconds, approximate

    static const uint64_t CONTINUE_SCREEN_FRAMES = 200;

    const uint64_t INITIAL_ADVANCES_RADIUS = USE_TEACHY_TV ? 4096 : 1024;

    const uint8_t MAX_HISTORY_LENGTH = USE_TEACHY_TV ? 2 : 10;

    env.log("Game Location: " + loc_slug);
    env.log("Encounter Type: " + enc_slug);
    env.log("Target Seed: " + to_hex_string(TARGET_SEED));
    env.log("Target Advances: " + std::to_string(ADVANCES));

    //  AIPlaysAll: the target can move to a later advance, to one on which the Pokemon holds the wanted item.
    uint64_t target_advances = ADVANCES;
    AdvRngWildSearcher searcher(TARGET_SEED, target_advances, ENCOUNTER_SLOTS, RNG_METHOD);
    AdvWildPokemonResult target_result = searcher.generate_pokemon(SUPER_ROD);

    const bool WANT_ITEM = HELD_ITEM != HeldItem::any;
    const WildItems target_items = wild_items(target_result.species);
    WildItemWish item_wish;
    WildItemDistance item_distance(ITEM_DISTANCE);
    std::set<uint64_t> items_tried;
    auto item_target_message = [](const WildItemTarget& target){
        return "Target for the item: advance " + std::to_string(target.advances) + ". Estimated chance that it holds it: " +
            std::to_string((int)(target.chance * 100 + 0.5)) + "%.";
    };
    if (WANT_ITEM){
        item_wish.species = target_result.species;
        item_wish.item = HELD_ITEM == HeldItem::common ? WildItemRoll::COMMON : WildItemRoll::RARE;
        const std::string& item_name = HELD_ITEM == HeldItem::common ? target_items.common : target_items.rare;
        if (item_name.empty()){
            const std::string& other = HELD_ITEM == HeldItem::common ? target_items.rare : target_items.common;
            throw UserSetupError(
                env.console,
                "Held Item: the " + STRING_POKEMON + " of this target (" + target_result.species + ") cannot hold " + (
                    other.empty()
                        ? "an item in the wild. Set Held Item to Any."
                        : "that one. In the wild it can hold: " + other + " (" +
                            (HELD_ITEM == HeldItem::common ? "the rare item)." : "the common item).")
                )
            );
        }
        const std::string ids = ITEM_TID_SID;
        if (!StringTools::strip(ids).empty()){
            uint16_t tid = 0;
            uint16_t sid = 0;
            if (!parse_tid_and_sid(ids, tid, sid)){
                throw UserSetupError(
                    env.console,
                    "Write the Trainer ID and the Secret ID with a / between them, up to 65535 each. Example: 12345/54321"
                );
            }
            item_wish.shiny = true;
            item_wish.tid_xor_sid = tid ^ sid;
        }
        env.log("Wanted item: " + item_name + (item_wish.shiny ? ", on a shiny" : "") + ".");
        const uint64_t last = ADVANCES + ITEM_SEARCH;
        WildItemTarget found;
        if (!find_wild_item_target(
            found, TARGET_SEED, ADVANCES, last, RNG_METHOD, ENCOUNTER_SLOTS, SUPER_ROD, item_wish, item_distance, items_tried
        )){
            throw UserSetupError(
                env.console,
                "Held Item: this seed gives no " + target_result.species + " with that item from advance " +
                std::to_string(ADVANCES) + " to " + std::to_string(last) +
                ". Look further, or pick another Target Seed."
            );
        }
        target_advances = found.advances;
        env.log(item_target_message(found), COLOR_BLUE);
        searcher.set_state_advances(target_advances);
        target_result = searcher.generate_pokemon(SUPER_ROD);
    }

    RNG_TARGET.set_target(target_result);
    log_target_pokemon(env.console, target_result);
    if (base_species_slug(target_result.species) != "unown"){
        const bool rod = ENCOUNTER_TYPE == EncounterType::oldrod
            || ENCOUNTER_TYPE == EncounterType::goodrod
            || ENCOUNTER_TYPE == EncounterType::superrod;
        const size_t rejected_pids = count_rejected_pids(searcher.state);
        env.log("PIDs that the game throws away for this target: " + std::to_string(rejected_pids));
        const std::string warning = wild_pid_warning(rejected_pids, RNG_METHOD, rod);
        if (!warning.empty()){
            env.log(warning, COLOR_ORANGE);
            //  Also when this page has just sent another one: that was about another target.
            NOTIFICATION_STATUS_UPDATE.reset_rate_limit();
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE, warning);
        }
    }

    RngCalibrations initial_calibrations = {
        RNG_CALIBRATION.seed_calibration / FRLG_FRAME_DURATION,
        RNG_CALIBRATION.csf_calibration,
        RNG_CALIBRATION.advances_calibration
    };
    RngCalibrations calibrations = initial_calibrations;
    log_calibrations(env.console, calibrations, true);

    Milliseconds launch_delay = INITIAL_LAUNCH_DELAY;

    RngUncertainHistory uncertain_history;
    RngCalibrationHistory calibration_history; 

    uint16_t failed_searches = 0;
    std::string finish_message;
    RngParityCheck parity_check(LANGUAGE);
    uint16_t advances_bump = 0;

    // The search hits of the last reset that gave a new result. The search accepts every RNG method, so these
    // tell whether the Pokemon that was caught on the target frame can be the target itself.
    std::vector<AdvRngState> last_hits;
    // The game may use the right method on a later try with the same timing, but not on every frame.
    const AdvRngMethod TARGET_METHOD = RNG_METHOD;
    // The same timing nearly always gives the same method.
    const uint8_t MAX_OTHER_METHOD_HITS = 2;
    uint8_t other_method_hits = 0;
    //  AIPlaysAll: whether the Pokemon of the last reset held an item, if that was looked at.
    bool holds_item = false;
    std::string last_species;

    while (true){
        if (!last_hits.empty()){
            if (WANT_ITEM && target_result.species == last_species){
                //  This one tells how far the item is from the Pokemon. Not when it can be from more than one advance.
                if (all_equal(last_hits)){
                    item_distance.add(last_hits, target_items, holds_item);
                    env.log(
                        std::string("It holds ") + (holds_item ? "an item" : "nothing") + ". Item Distance: " +
                        std::to_string(item_distance.distance()) + " (" +
                        std::to_string((int)(item_distance.certainty() * 100 + 0.5)) + "% sure, " +
                        std::to_string(item_distance.catches()) + " caught).",
                        COLOR_BLUE
                    );
                }
                const bool on_target = have_hit_target(TARGET_SEED, target_advances, calibration_history.results.back());
                const bool wrong_item = on_target && !holds_item;
                //  With one kind of item, this is what was asked for, whatever another target promises.
                const bool right_item = on_target && holds_item && (target_items.common.empty() || target_items.rare.empty());
                if (wrong_item){
                    items_tried.insert(target_advances);
                }
                //  Another target when this one held nothing, or now has less than half the chance of the best one.
                const double chance = wrong_item ? 0 : item_distance.chance(
                    wild_item_start(AdvRngWildSearcher(TARGET_SEED, target_advances, ENCOUNTER_SLOTS, RNG_METHOD).state),
                    item_wish.item
                );
                const uint64_t last = ADVANCES + ITEM_SEARCH;
                WildItemTarget found;
                const bool any = find_wild_item_target(
                    found, TARGET_SEED, ADVANCES, last, RNG_METHOD, ENCOUNTER_SLOTS, SUPER_ROD,
                    item_wish, item_distance, items_tried
                );
                if (wrong_item && !any){
                    finish_message =
                        "No target with a chance of the item is left up to advance " + std::to_string(last) +
                        " for Item Distance " + std::to_string(item_distance.distance()) +
                        ". Look further, or pick another Target Seed.";
                    env.log(finish_message, COLOR_RED);
                    break;
                }
                if (any && !right_item && chance < found.chance / 2){
                    env.log(item_target_message(found), COLOR_BLUE);
                    //  What was learned about the timing goes along to the new target.
                    if (!calibration_history.results.empty()){
                        initial_calibrations = get_calibrations(
                            env.console, calibration_history, SEED_VALUES, SEED_POSITION, target_advances
                        );
                    }
                    calibration_history = RngCalibrationHistory();
                    uncertain_history = RngUncertainHistory();
                    parity_check = RngParityCheck(LANGUAGE);
                    other_method_hits = 0;
                    last_hits.clear();
                    target_advances = found.advances;
                    target_result = AdvRngWildSearcher(
                        TARGET_SEED, target_advances, ENCOUNTER_SLOTS, RNG_METHOD
                    ).generate_pokemon(SUPER_ROD);
                    RNG_TARGET.set_target(target_result);
                    log_target_pokemon(env.console, target_result);
                    continue;
                }
            }
            env.log("Checking for nonshiny target hit...");
            if (have_hit_target(TARGET_SEED, target_advances, calibration_history.results.back())){
                stats.nonshiny++;
                const std::vector<AdvRngMethod> methods = methods_on_target(TARGET_SEED, target_advances, last_hits);
                if (methods.empty() || std::find(methods.begin(), methods.end(), TARGET_METHOD) != methods.end()){
                    env.log("Target Hit!");
                    finish_message = nonshiny_hit_message();
                    if (WANT_ITEM && holds_item){
                        finish_message = "The target was hit, and it holds an item.";
                        if (!target_items.common.empty() && !target_items.rare.empty()){
                            finish_message += " The program does not see which one: " + target_items.common + " or " + target_items.rare + ".";
                        }
                    }
                    env.log(finish_message, COLOR_ORANGE);
                    break;
                }
                other_method_hits++;
                env.log(other_method_message(TARGET_METHOD, methods), COLOR_ORANGE);
                if (other_method_hits >= MAX_OTHER_METHOD_HITS){
                    finish_message = other_method_message(TARGET_METHOD, methods);
                    break;
                }
                env.log("Trying again with the same timing.");
            }else{
                env.log("Missed target.");
            }
            if (parity_check.out_of_reach(calibration_history, target_advances)){
                finish_message = out_of_reach_message(target_advances);
                env.log(finish_message, COLOR_RED);
                break;
            }
            last_hits.clear();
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
            calibrations = get_calibrations(env.console, calibration_history, SEED_VALUES, SEED_POSITION, target_advances);
        }else{
            calibrations = initial_calibrations;
        }

        // there can be long runs of identical unowns (especially for A and Z), 
        // so a moderate offset may be needed to gain additional info about advances position
        if (UNOWN_BUMPS){
            if (uncertain_history.results.empty()){
                advances_bump = 0;
            }else{
                calibrations.ingame_offset += advances_bump;
            }
        }else{
            // if previous resets had uncertain advances, slightly modify the seed delay to try to hit a different target
            apply_seed_bump(calibrations, uncertain_history);
        }

        uint64_t ingame_advances = target_advances - CONTINUE_SCREEN_FRAMES;

        RngTimings timings = prepare_timings(
            env.console, TARGET,
            SEED_DELAY, CONTINUE_SCREEN_FRAMES, ingame_advances,
            USE_TEACHY_TV, calibrations,
            FIXED_SEED_OFFSET, LANGUAGE
        );

        env.log("Resetting Game...");
        reset_and_perform_blind_sequence(
            env.console, context, LANGUAGE, TARGET, 
            SEED_BUTTON, EXTRA_BUTTON, timings, 
            launch_delay, safari_zone, PROFILE
        );
        stats.resets++; 

        RNG_FILTERS.reset();
        RNG_CALIBRATION.set_calibrations(calibrations);
        RNG_CALIBRATION.reset_hits();

        int ret = watch_for_shiny_encounter(env.console, context);
        if (ret < 0){
            if (   TARGET == PokemonFRLG_RngTarget::fishing 
                || TARGET == PokemonFRLG_RngTarget::rocksmash
                || TARGET == PokemonFRLG_RngTarget::safarizonefish
            ){
                env.log("No battle triggered. Resetting...");
                continue;
            }else{
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "WildRng(): Failed to trigger battle",
                    env.console
                ); 
            }
        }
        bool shiny_found = (ret == 1);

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

            if (!AUTO_CATCH_SHINY || !safari_zone){
                break;
            }
        }

        int catch_result = 0;
        if (safari_zone){
            int safari_balls_remaining = 30;

            pbf_press_button(context, BUTTON_B, 100ms, 500ms);
            context.wait_for_all_requests();

            WildEncounterReader reader(COLOR_RED);
            VideoOverlaySet overlays(env.console.overlay());
            reader.make_overlays(overlays);
            VideoSnapshot screen = env.console.video().snapshot();
            PokemonFRLG_WildEncounter encounter = reader.read_encounter(env.logger(), LANGUAGE, screen, SAFARI_ZONE_POKEMON_SUBSET);

            catch_result = auto_catch_safari(env.console, context, LANGUAGE, safari_balls_remaining, encounter.name);
        }else{
            catch_result = auto_catch(env.console, context, MAX_BALL_THROWS);
        }

        if (catch_result < 0){
            stats.errors++;
            send_program_recoverable_error_notification(
                env, NOTIFICATION_ERROR_RECOVERABLE,
                safari_zone ? "auto_catch_safari() encountered an error." : "auto_catch() encountered an error."
            );
            continue;
        }else if (catch_result == 0){
            env.log("Failed catch.");
            continue;
        }

        if (shiny_found){
            env.log("Shiny caught!");
            break;
        }

        const StartMenuContext menu_context = safari_zone ? StartMenuContext::SAFARI_ZONE : StartMenuContext::STANDARD;
        if (WANT_ITEM){
            holds_item = last_party_pokemon_holds_item(env.console, context, LANGUAGE, menu_context);
        }
        go_to_summary(env.console, context, 0, menu_context);
        AdvObservedPokemon pokemon = read_summary(env.console, context, LANGUAGE, SPECIES_LIST);
        last_species = pokemon.species;
        const RngStats* species_stats = frlg_rng_stats().get_nothrow(pokemon.species);
        if (species_stats == nullptr){
            env.log("Failed to load base stats for species: \"" + pokemon.species + "\"", COLOR_RED);
            continue;
        }
        const BaseStats& base_stats = species_stats->base_stats;
        const int16_t gender_threshold = species_stats->gender_threshold;

        AdvRngFilters filters = observation_to_filters(pokemon, base_stats, AdvRngMethod::Any);
        bool valid_stats = validate_level(filters, pokemon, ENCOUNTER_SLOTS, base_stats);
        RNG_FILTERS.set(filters);

        if (!valid_stats){
            env.log("Invalid encounter stats. Resetting...", COLOR_RED);
            failed_searches++;
            continue;
        }

        std::vector<AdvRngState> search_hits = refine_calibration_with_rare_candy(
            env, context, LANGUAGE, pokemon, filters, base_stats,
            uncertain_history, calibration_history, calibrations,
            MAX_HISTORY_LENGTH, MAX_RARE_CANDIES, AdvRngMethod::Any, safari_zone,
            stats.errors, NOTIFICATION_ERROR_RECOVERABLE,
            [&](AdvRngFilters& f){
                const std::vector<AdvRngState> all_hits = get_wild_search_results(env.console, searcher, f, SEED_VALUES, SEED_POSITION, SEED_RADIUS, target_advances, advances_radius, gender_threshold, SUPER_ROD);
                //  Several advances can give the target itself. That is a hit, whichever of them it was.
                const std::vector<AdvRngState> hits = only_target_hits(all_hits, searcher, TARGET_SEED, target_advances, target_result, SUPER_ROD);
                if (hits.size() < all_hits.size()){
                    env.log("Only the target itself fits. More than one advance gives it: counted as a hit on " + std::to_string(target_advances) + ".");
                }
                return hits;
            },
            [&](const std::vector<AdvRngState>& h){ RNG_CALIBRATION.set_hits(h); },
            [](const AdvRngFilters&){}, // WildRng intentionally does not refresh the filter display mid-loop
            [&](const std::vector<AdvRngState>& h){
                return all_equal(h) || all_indistinguishable(h, searcher, gender_threshold, SUPER_ROD);
            }
        );

        env.log("RNG search finished.");
        update_failed_searches(failed_searches, search_hits);

        // Hits that are still uncertain have not become a result yet.
        if (uncertain_history.results.empty()){
            last_hits = search_hits;
        }

        if (   UNOWN_BUMPS
            && search_hits.size() > 0
            && same_seeds(search_hits)
            && search_hits[0].seed == TARGET_SEED
        ){
            // keep increasing advances until hitting something that provides new information (A/Z form with different nature/IVs or a !/? form)
            // only bump advances for the target seed to ensure nothing is missed
            advances_bump++;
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
