/*  SID Finder
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <array>
#include <optional>
#include <set>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_ShinySymbolDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_SummaryNumberReader.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "PokemonFRLG_RngNavigation.h"
#include "PokemonFRLG_RngStatsDatabase.h"
#include "PokemonFRLG_RngTargetSearch.h"
#include "PokemonFRLG_SidHelper.h"
#include "PokemonFRLG_SidSearch.h"
#include "PokemonFRLG_SidFinder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace Pokemon;


SidFinder_Descriptor::SidFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:SidFinder",
        STRING_POKEMON + " FRLG", "SID Finder",
        "Programs/PokemonFRLG/SidFinder.html",
        "Find the Secret ID of the save you already have, from one shiny that you caught in it. "
        "Or that of a friend, from a shiny that they caught and traded to you.",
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
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Rare Candies");
        m_display_order.emplace_back("SIDs Left", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& rare_candies;
    std::atomic<uint64_t>& sids_left;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> SidFinder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


SidFinder::SidFinder()
    : HOW_TO(
        "<b>What you need:</b><br>A shiny that you caught in this save, as the last one in your party. "
        "Stand still in the game with no menu open."
        "<br>It must not have battled since you caught it. A shiny from an egg does not work. "
        "Raikou, Entei and Suicune do not work either. A shiny from a trade gives the SID of the trainer who "
        "caught it, not yours."
        "<br>The higher its level, the more its stats tell. Below level 70 you usually need some Rare Candies: "
        "about 10 to 15 for level 5, 5 to 10 for level 20, 3 for level 50."
        "<br>Save the game before you start. The program itself does not save: reset the game afterwards and you have "
        "your Rare Candies back."
        "<br>Always 8 SIDs give exactly the same shinies. The program shows the likeliest of the 8: use that one in "
        "the other RNG programs."
        "<br>Not tested on a console yet."
    )
    , OF_A_FRIEND(
        "<b>The SID of a friend:</b><br>A friend who wants to know their own SID can trade you a shiny that they caught "
        "in their own FireRed or LeafGreen and that has not battled. It keeps the Trainer ID of your friend, so the SID "
        "that comes out is your friend's."
        "<br>Do the trade yourselves; the program does not trade. The shiny comes in the place of the Pokémon that you "
        "gave: move it to the end of your party and save. The Rare Candies come out of your bag."
        "<br>Below, choose the friend's SID, and choose where your friend got the shiny. Ask if it hatched from an egg: "
        "the game does not show that of a traded Pokémon, and the SIDs would be wrong."
        "<br>Afterwards, reset the game and trade the shiny back. A second shiny must be from the same friend."
    )
    , WITHOUT_SHINY(
        "<b>No such shiny?</b><br>The game itself can show the SID with a box name code, a known glitch. That takes a "
        "longer set-up, and a code can damage the save, so save first. In the "
        "<a href=\"https://e-sh4rk.github.io/CodeGenerator/index_frlg.html\">code generator of E-Sh4rk</a>, choose your game and "
        "\"Replace TID with SID\" (not for the Japanese games on the Switch). After the code has run, the Trainer Card shows "
        "the SID. Then reset the game without saving."
        "<br>In the English games, the program Box Namer types the names of the boxes for you."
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
    , WHOSE_SID(
        "<b>Whose SID:</b><br>"
        "The program also looks at your Trainer Card, and stops when the shiny is not from the trainer you chose.",
        {
            {WhoseSid::PLAYER,  "player",   "Mine: I caught the shiny in this save"},
            {WhoseSid::FRIEND,  "friend",   "A friend's: they caught the shiny and traded it to me"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        WhoseSid::PLAYER
    )
    , ORIGIN(
        "<b>Where the shiny comes from:</b>",
        {
            {Origin::WILD,      "wild",     "Wild: grass, cave, water, fishing or the Safari Zone"},
            {Origin::STATIC,    "static",   "A gift or a prize, or it stood on the map (like Snorlax or Mewtwo)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Origin::WILD
    )
    , MAX_RARE_CANDIES(
        "<b>Max Rare Candies:</b><br>"
        "The number of Rare Candies in your bag, or fewer. Not more than you have: the program would then use the "
        "item below them. They must be at the top of the Items pocket of your bag. It stops as soon as it knows enough.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 95 // default, min, max
    )
    , EARLIER_SIDS(
        "<b>SIDs from an earlier shiny:</b><br>"
        "Only when the program left more than one SID and you have a second shiny: paste the list of the first one here, "
        "and it keeps those that fit both. Otherwise leave this empty.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "7337 Advances (97%): 64694"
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
    PA_ADD_STATIC(OF_A_FRIEND);
    PA_ADD_STATIC(WITHOUT_SHINY);
    PA_ADD_OPTION(SIDS_DISPLAY);
    PA_ADD_OPTION(SHINY_DISPLAY);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(WHOSE_SID);
    PA_ADD_OPTION(ORIGIN);
    PA_ADD_OPTION(MAX_RARE_CANDIES);
    PA_ADD_OPTION(EARLIER_SIDS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


namespace{

//  What the summary screen says of the shiny.
struct ShinySummary{
    uint16_t tid;
    std::string species;
    AdvNature nature;
    AdvGender gender;
    AdvAbility ability;
    uint8_t level;
    StatReads stats;
    uint32_t experience;

    bool operator==(const ShinySummary& other) const{
        return tid == other.tid
            && species == other.species
            && nature == other.nature
            && gender == other.gender
            && ability == other.ability
            && level == other.level
            && stats.hp == other.stats.hp
            && stats.attack == other.stats.attack
            && stats.defense == other.stats.defense
            && stats.spatk == other.stats.spatk
            && stats.spdef == other.stats.spdef
            && stats.speed == other.stats.speed
            && experience == other.experience;
    }
};

//  The Trainer ID of the player, from the Trainer Card. It only tells who caught the shiny, so go
//  on without it when it can't be read. Starts anywhere and ends in the overworld.
//  Do this after a summary was read and before the first Rare Candy: the START menu has SAVE right
//  below the player, and in the place of the player as long as there is no Pokedex.
std::optional<uint16_t> read_player_id(
    SingleSwitchProgramEnvironment& env, ProControllerContext& context, Language language
){
    pbf_mash_button(context, BUTTON_B, 5000ms); // return to overworld
    std::optional<uint16_t> tid;
    try{
        navigate_to_trainer_card(env, context, SelectionArrowPositionStartMenu::TRAINER);
        tid = read_tid(env, context, language);
    }catch (OperationFailedException&){
        env.log(
            "Your Trainer Card could not be read, so the program can't check who caught the shiny. "
            "Compare the Trainer ID that it shows with the one on the Trainer Card.",
            COLOR_RED
        );
    }
    pbf_mash_button(context, BUTTON_B, 5000ms); // return to overworld
    context.wait_for_all_requests();
    return tid;
}

//  Read both pages of the summary once. Starts on page 1 and ends on page 2.
//  Returns std::nullopt if something could not be read.
std::optional<ShinySummary> read_both_pages(
    ConsoleHandle& console, ProControllerContext& context, Language language
){
    const SummaryNumberReader reader;

    context.wait_for_all_requests();
    const std::optional<uint16_t> tid = reader.read_trainer_id(
        console, language, console.video().snapshot()
    );
    const AdvObservedPokemon pokemon = read_summary(console, context, language);
    const std::optional<uint32_t> experience = reader.read_experience(
        console, language, console.video().snapshot()
    );

    const StatReads& stats = pokemon.stats[0];
    if (!tid || !experience || pokemon.species.empty() || pokemon.nature == AdvNature::Any ||
        pokemon.level[0] < 2 || pokemon.level[0] > 100 ||
        stats.hp <= 0 || stats.attack <= 0 || stats.defense <= 0 ||
        stats.spatk <= 0 || stats.spdef <= 0 || stats.speed <= 0
    ){
        return std::nullopt;
    }
    console.log(
        "Trainer ID " + std::to_string(*tid) + ", " + pokemon.species +
        ", level " + std::to_string(pokemon.level[0]) + ", " + std::to_string(*experience) + " experience"
    );
    return ShinySummary{
        *tid, pokemon.species, pokemon.nature, pokemon.gender, pokemon.ability,
        pokemon.level[0], stats, *experience
    };
}

//  Open the summary of the last party member and read it until it says the same twice in a
//  row. A wrong number gives wrong SIDs, and those look just as good as the right ones.
ShinySummary read_shiny(ConsoleHandle& console, ProControllerContext& context, Language language){
    const size_t MAX_ROUNDS = 6;

    go_to_summary(console, context);

    ShinySymbolDetector shiny_symbol(COLOR_YELLOW);
    bool shiny = false;
    for (size_t c = 0; c < 4 && !shiny; c++){
        context.wait_for(500ms);
        shiny = shiny_symbol.read(console, console.video().snapshot());
    }
    if (!shiny){
        throw UserSetupError(
            console,
            "The last one in your party is not a shiny, or the program did not get to its summary. "
            "Put the shiny last in your party, stand still outside with no menu open, and start again."
        );
    }

    std::optional<ShinySummary> last;
    for (size_t round = 0; round < MAX_ROUNDS; round++){
        if (round > 0){
            SummaryWatcher page1(COLOR_RED);
            context.wait_for_all_requests();
            const int ret = run_until<ProControllerContext>(
                console, context,
                [](ProControllerContext& context){
                    for (int c = 0; c < 5; c++){
                        pbf_press_dpad(context, DPAD_LEFT, 200ms, 1800ms);
                    }
                },
                { page1 }
            );
            if (ret < 0){
                break;
            }
        }
        std::optional<ShinySummary> summary = read_both_pages(console, context, language);
        if (summary && last && *summary == *last){
            return *summary;
        }
        last = std::move(summary);
    }

    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "SidFinder(): could not read the summary of the shiny. No SIDs are given, because one wrong number "
        "gives wrong SIDs. Check that Game Language is the language of the game, and that the picture is sharp. "
        "If the shiny is hurt, heal it first.",
        console
    );
}

std::array<IvRange, 6> all_ranges(const IvRanges& ivs){
    return {ivs.hp, ivs.attack, ivs.defense, ivs.spatk, ivs.spdef, ivs.speed};
}
bool all_ivs_possible(const IvRanges& ivs){
    const std::array<IvRange, 6> ranges = all_ranges(ivs);
    return std::all_of(ranges.begin(), ranges.end(), [](const IvRange& range){
        return range.low >= 0;
    });
}
bool all_ivs_known(const IvRanges& ivs){
    const std::array<IvRange, 6> ranges = all_ranges(ivs);
    return std::all_of(ranges.begin(), ranges.end(), [](const IvRange& range){
        return range.low >= 0 && range.low == range.high;
    });
}

//  The base stats of the shiny. Deoxys has other ones in each game, and only the picture tells
//  them apart: take the forme that has IVs that fit.
BaseStats base_stats_of(const RngStats& species, const ShinySummary& shiny){
    BaseStats ret = species.base_stats;
    if (shiny.species.rfind("deoxys", 0) != 0){
        return ret;
    }
    for (const BaseStats& forme : {
        BaseStats{50, 180, 20, 180, 20, 150},   //  FireRed: Attack
        BaseStats{50, 70, 160, 70, 160, 90},    //  LeafGreen: Defense
    }){
        if (all_ivs_possible(ivs_from_stats(forme, shiny.nature, {{shiny.level, shiny.stats}}))){
            ret = forme;
        }
    }
    return ret;
}

//  The summary has the HP as "8/208". A shiny that was just caught is often hurt, and with less
//  than 10 HP left StatsReader can't tell a "/208" from a "/08": it then takes the last two
//  digits. Give the first one back when that is the only way in which the HP can be right.
//  The HP on one level differ by at most 31 from IV 0 to 31, so at most one digit fits.
void add_lost_digit_of_hp(ShinySummary& shiny, const BaseStats& base_stats){
    if (shiny.stats.hp >= 100){
        return;
    }
    StatReads stats = shiny.stats;
    for (; stats.hp < 800; stats.hp = int16_t(stats.hp + 100)){
        if (ivs_from_stats(base_stats, shiny.nature, {{shiny.level, stats}}).hp.low >= 0){
            shiny.stats.hp = stats.hp;
            return;
        }
    }
}

//  The bag opens where the player left it, and use_rare_candy() only goes up three lines. After
//  this the game remembers the first line.
void go_to_top_of_items_pocket(ConsoleHandle& console, ProControllerContext& context){
    open_bag_from_overworld(console, context);
    for (int c = 0; c < 3; c++){
        pbf_move_left_joystick(context, {-1, 0}, 200ms, 800ms);
    }
    //  Held down, the cursor moves a line every 5 frames after the first 40. There are at most 43 lines.
    pbf_move_left_joystick(context, {0, +1}, 5000ms, 300ms);
    pbf_mash_button(context, BUTTON_B, 5000ms); // return to overworld
    context.wait_for_all_requests();
}

//  "12345 Advances (97%)", "6789": SidHelperDisplay makes one line of them, which the option
//  "Possible SIDs" of the other RNG programs can read.
std::vector<std::pair<std::string, std::string>> sid_messages(const std::vector<PossibleSid>& sids){
    std::vector<std::pair<std::string, std::string>> messages;
    for (const PossibleSid& sid : sids){
        const int percent = int(sid.share * 100 + 0.5);
        messages.emplace_back(
            std::to_string(sid.advances) + " Advances (" +
            (percent > 0 ? std::to_string(percent) : "<1") + "%)",
            std::to_string(sid.sid)
        );
    }
    return messages;
}

}


void SidFinder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SidFinder_Descriptor::Stats& stats = env.current_stats<SidFinder_Descriptor::Stats>();
    ConsoleHandle& console = env.console;
    const Language language = LANGUAGE;
    const bool of_a_friend = WHOSE_SID == WhoseSid::FRIEND;

    std::set<uint16_t> earlier_sids;
    if (const std::string text = EARLIER_SIDS; text.find_first_not_of(" \t\r\n") != std::string::npos){
        std::string error;
        for (const SidCandidate& item : parse_sid_candidates(text, error)){
            earlier_sids.insert(item.sid);
        }
        if (!error.empty()){
            throw UserSetupError(console, "SIDs from an earlier shiny: " + error);
        }
    }

    //  The results of an earlier run can be of another save.
    SIDS_DISPLAY.reset();
    SHINY_DISPLAY.reset();

    home_black_border_check(console, context);

    ShinySummary shiny = read_shiny(console, context, language);

    if (shiny.species == "raikou" || shiny.species == "entei" || shiny.species == "suicune"){
        throw UserSetupError(
            console,
            "Raikou, Entei and Suicune can't be used: the game throws most of their IVs away. Take another shiny."
        );
    }
    const RngStats* species = frlg_rng_stats().get_nothrow(shiny.species);
    if (species == nullptr){
        throw InternalProgramError(&console.logger(), PA_CURRENT_FUNCTION, "No base stats of " + shiny.species);
    }
    if (!is_first_experience_of_level(shiny.level, shiny.experience)){
        throw UserSetupError(
            console,
            "This shiny has battled since it was caught: it is level " + std::to_string(shiny.level) + " with " +
            std::to_string(shiny.experience) + " experience points, and one that was just caught has exactly the points "
            "with which its level starts. The effort values of a battle change its stats, so they don't give the SID. "
            "Take a shiny that has not battled, or see \"No such shiny?\" on the page of this program. If its summary shows another level or other experience points than "
            "these, the program read them wrong: check the option Game Language, and that the picture is sharp."
        );
    }

    const std::optional<uint16_t> player_id = read_player_id(env, context, language);
    if (player_id && (*player_id != shiny.tid) != of_a_friend){
        const std::string ids =
            "The Trainer ID on its summary is " + std::to_string(shiny.tid) +
            ", and the one on your Trainer Card is " + std::to_string(*player_id) + ". ";
        throw UserSetupError(
            console,
            (of_a_friend
                ? "You caught this shiny yourself, so it does not give the SID of a friend. " + ids +
                  "For your own SID, set the option Whose SID to yours."
                : "Another trainer caught this shiny, so it does not give your SID. " + ids +
                  "Take a shiny that you caught in this save. For the SID of the friend who traded it to you, set the "
                  "option Whose SID to the friend's.") +
            " If one of these numbers is not what the game shows, check that Game Language is the language of the game, "
            "and that the picture is sharp."
        );
    }

    add_lost_digit_of_hp(shiny, species->base_stats);
    const BaseStats base_stats = base_stats_of(*species, shiny);
    std::vector<StatsOnLevel> levels{{shiny.level, shiny.stats}};

    ShinyForSidSearch known;
    known.tid = shiny.tid;
    known.nature = shiny.nature;
    known.gender = shiny.gender;
    //  The highest value that is a female. For the species with 25% females the data has 63, but
    //  the game only makes a female of a value below 63 (GetGenderFromSpeciesAndPersonality()).
    known.gender_threshold = species->gender_threshold == 63 ? int16_t(62) : species->gender_threshold;
    known.ability = shiny.ability;
    known.wild = ORIGIN == Origin::WILD;
    known.unown = shiny.species.rfind("unown", 0) == 0;

    SidSearchResult result;
    auto search = [&]{
        known.ivs = ivs_from_stats(base_stats, shiny.nature, levels);
        SHINY_DISPLAY.set(AdvRngFilters{
            shiny.species, levels.back().level, shiny.gender, shiny.nature, shiny.ability,
            known.ivs, AdvShinyType::Any, AdvRngMethod::Any
        });
        result = search_sids(known, earlier_sids);
        if (result.enough_known){
            console.log("SIDs that fit: " + std::to_string(result.sids.size()));
            SIDS_DISPLAY.set(shiny.tid, sid_messages(result.sids));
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

    uint8_t level = shiny.level;
    bool used_any = false;
    bool candy_failed = false;
    for (uint8_t c = 0; c < MAX_RARE_CANDIES && level < 100 && !done(); c++){
        if (c == 0){
            pbf_mash_button(context, BUTTON_B, 5000ms); // return to overworld
            go_to_top_of_items_pocket(console, context);
        }

        //  use_rare_candy() throws away a reading that doesn't fit the ones before it, and then
        //  loses count of the levels. So give it one level at a time, and count here.
        AdvObservedPokemon pokemon{
            shiny.species, shiny.gender, shiny.nature, shiny.ability,
            {level}, {levels.back().stats}, {EVs()}, AdvShinyType::Any
        };
        AdvRngFilters filters = observation_to_filters(pokemon, base_stats, AdvRngMethod::Any);
        const bool failed = use_rare_candy(
            console, context, language, pokemon, filters, base_stats, AdvRngMethod::Any, false, c == 0
        );
        if (!failed){
            level++;
            used_any = true;
            stats.rare_candies++;
        }
        if (!failed && !pokemon.level.empty() && pokemon.level.back() == level){
            levels.push_back({level, pokemon.stats.back()});
        }
        search();
        if (failed){
            candy_failed = true;
            stats.errors++;
            env.update_stats();
            console.log("A Rare Candy did not work. Are they at the top of the Items pocket, and are there enough?", COLOR_RED);
            break;
        }
    }

    if (used_any){
        //  The stats of a level-up are read once, those of the summary twice.
        pbf_mash_button(context, BUTTON_B, 8000ms);
        ShinySummary last = read_shiny(console, context, language);
        add_lost_digit_of_hp(last, base_stats);
        if (last.level != level){
            console.log(
                "The shiny is level " + std::to_string(last.level) + ", not " + std::to_string(level) +
                ": only the stats of the summary are used.", COLOR_RED
            );
            levels.resize(1);
        }
        levels.push_back({last.level, last.stats});
        search();
    }
    pbf_mash_button(context, BUTTON_B, 5000ms); // return to overworld

    if (!result.enough_known){
        throw UserSetupError(
            console,
            std::string("The stats of this shiny say too little: hundreds of SIDs or more fit it. ") +
            (candy_failed
                ? "It needs more Rare Candies, but the last one did not work. Put them at the top of the Items pocket, "
                  "and set Max Rare Candies to no more than you have."
                : "Give the program more Rare Candies, or take a shiny of a higher level.")
        );
    }
    if (result.sids.empty()){
        throw UserSetupError(
            console,
            earlier_sids.empty()
                ? "No SID fits this shiny. Check the option Where the shiny comes from. It can also be a shiny from an egg, "
                  "or one that battled or got vitamins before it got Rare Candies: those can't be used."
                : "None of the SIDs from the earlier shiny fits this one. Both must be caught in the same save, and neither may "
                  "have battled. Check the option Where the shiny comes from, or empty the list to use this shiny alone."
        );
    }

    const std::string trainer = of_a_friend
        ? " of your friend (Trainer ID " + std::to_string(shiny.tid) + ")"
        : "";
    if (result.sids.size() == 1){
        const std::string sid = std::to_string(result.sids[0].sid);
        console.log("The SID" + trainer + " is " + sid + ", or one of the 7 others that give the same shinies.", COLOR_BLUE);
    }else{
        console.log(
            std::to_string(result.sids.size()) + " SIDs" + trainer + " fit, the likeliest one is first. " +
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
    send_program_notification(env, NOTIFICATION_SIDS, COLOR_BLUE, "Possible SIDs" + trainer + ":", messages, "");

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
