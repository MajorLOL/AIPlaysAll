/*  RSE RNG Session
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <cmath>
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/ErrorDumper.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "VideoGames/PokemonFRLG/Programs/RngManipulation/PokemonFRLG_RngStatsDatabase.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BatteryDryDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_LoadMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_PartyMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_ShinyNumberDetector.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_StatsReader.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryBattle.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_RngOptions.h"
#include "PokemonRSE_RngSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


//  The title screens do not listen before this.
static constexpr double FIRST_START_MS = 1500;
static constexpr double FIRST_MENU_MS = 8000;
static constexpr double LAST_MENU_MS = 16000;
//  The message about the battery has two pages, which the game writes letter by letter.
static constexpr double BATTERY_PAGE_MS = 6000;
//  From CONTINUE until the player can move.
static constexpr double LOAD_MS = 4000;

//  The battle is read with the readers of Auto Story.
static StoryGame story_game(RseGame game){
    return game == RseGame::EMERALD ? StoryGame::EMERALD : StoryGame::RUBY_SAPPHIRE;
}


std::string describe_reading(const SummaryReading& reading){
    std::string ret = "level " + std::to_string(reading.level);
    if (reading.nature != AdvNature::Any){
        ret += ", " + nature_to_string(reading.nature);
    }
    if (reading.gender != AdvGender::Any){
        ret += ", " + gender_to_string(reading.gender);
    }
    const StatReads& stats = reading.stats;
    ret += ", stats " + std::to_string(stats.hp) + "/" + std::to_string(stats.attack) + "/" + std::to_string(stats.defense)
        + "/" + std::to_string(stats.spatk) + "/" + std::to_string(stats.spdef) + "/" + std::to_string(stats.speed);
    if (reading.item){
        ret += *reading.item == HeldItem::NONE ? ", no item" : *reading.item == HeldItem::COMMON ? ", the common item" : ", the rare item";
    }
    if (reading.shiny){
        ret += ", shiny";
    }
    return ret;
}


RngSession::RngSession(ConsoleHandle& console, ProControllerContext& context, RseGame game, Language language)
    : m_console(console)
    , m_context(context)
    , m_game(game)
    , m_language(language)
    , m_pictures_per_second(
        //  What a Switch shows runs at the speed of its own screen.
        GameSettings::instance().DEVICE == GameSettings::Device::switch_1_2 ? 60. : PICTURES_PER_SECOND
    )
    , m_menu_ms(FIRST_MENU_MS)
{}


static TimedPresses menu_row(double menu_ms){
    TimedPresses ret = soft_reset_presses();
    //  START skips the intro and starts the title screens, and does nothing in the menu and in the message.
    ret.repeat(FIRST_START_MS, menu_ms - 1000, BUTTON_PLUS, 400);
    return ret;
}

bool RngSession::snapshot_menu(double menu_ms, bool& battery_message){
    m_context.wait_for_all_requests();
    menu_row(menu_ms).run(m_context, menu_ms);
    m_context.wait_for_all_requests();
    const VideoSnapshot screen = m_console.video().snapshot();
    if (!screen){
        return false;
    }
    if (BatteryDryDetector(COLOR_BLUE).detect(screen)){
        battery_message = true;
        return true;
    }
    battery_message = false;
    return LoadMenuDetector(COLOR_RED).detect(screen);
}

void RngSession::check_start(){
    m_console.log("Looking when the menu with CONTINUE comes after a reset.");
    m_menu_ms = 0;
    for (double menu_ms = FIRST_MENU_MS; menu_ms <= LAST_MENU_MS; menu_ms += 2000){
        if (snapshot_menu(menu_ms, m_battery_message)){
            m_menu_ms = menu_ms;
            break;
        }
    }
    if (m_menu_ms == 0){
        throw UserSetupError(
            m_console,
            "The menu with CONTINUE does not come after a reset. "
            "Check the controller, the Device in Game Settings, and that there is a saved game."
        );
    }
    if (!m_battery_message){
        m_console.log("The menu is there after " + std::to_string(int(m_menu_ms)) + " ms.");
        if (m_game != RseGame::EMERALD){
            m_console.log(
                "The game does not say that its battery is dry. With a working clock it starts with other random numbers every "
                "minute, and then nothing that comes will fit.",
                COLOR_ORANGE
            );
        }
        return;
    }

    //  Close the message the way every row does, and look whether the menu comes.
    m_console.log("The battery of the cartridge is dry: the message is closed in every try.");
    TimedPresses row;
    row.press(BATTERY_PAGE_MS, BUTTON_A).press(2 * BATTERY_PAGE_MS, BUTTON_A);
    row.run(m_context, 2 * BATTERY_PAGE_MS + 1500);
    m_context.wait_for_all_requests();
    const VideoSnapshot screen = m_console.video().snapshot();
    if (!screen || BatteryDryDetector(COLOR_BLUE).detect(screen) || !LoadMenuDetector(COLOR_RED).detect(screen)){
        throw UserSetupError(
            m_console,
            "The menu with CONTINUE does not come after the message about the dry battery."
        );
    }
}

TimedPresses RngSession::start_row() const{
    TimedPresses ret = menu_row(m_menu_ms);
    double continue_ms = m_menu_ms;
    if (m_battery_message){
        ret.press(continue_ms + BATTERY_PAGE_MS, BUTTON_A).press(continue_ms + 2 * BATTERY_PAGE_MS, BUTTON_A);
        continue_ms += 2 * BATTERY_PAGE_MS + 2000;
    }
    ret.press(continue_ms, BUTTON_A);
    return ret;
}
double RngSession::field_ms() const{
    return static_cast<double>(start_row().end()) + LOAD_MS;
}

double RngSession::first_offset(double delay) const{
    //  The clock of the row starts when the four buttons go down. The game starts over until they are up, and then needs
    //  some pictures before it steps the generator. Loading the game costs a few numbers. (Measured by players in an
    //  emulator: the pictures plus 4.) The rest is a guess that the first tries put right.
    const double start = -to_pictures(static_cast<double>(RESET_HOLD_MS)) - 5;
    return start + load_save_advances(m_game, 0) + 1 + delay;
}


////////////////////////////////////////////////////////////////////////////////////////////
//  By looking.

bool RngSession::wait_for_battle_menu(Milliseconds timeout){
    BattleMenuWatcher battle_menu(COLOR_RED);
    m_context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [timeout](ProControllerContext& context){
            const int64_t presses = std::chrono::duration_cast<Milliseconds>(timeout).count() / 1000;
            for (int64_t c = 0; c < presses; c++){
                pbf_press_button(context, BUTTON_B, 100ms, 900ms);
            }
        },
        {battle_menu}
    );
    m_context.wait_for_all_requests();
    if (ret < 0){
        m_console.log("The battle menu does not come.", COLOR_RED);
        return false;
    }
    m_context.wait_for(300ms);
    return true;
}

FoeReading RngSession::read_foe(const std::set<std::string>& species){
    FoeReading ret;
    const PokemonNameReader reader(species);
    //  Its box does not move, but a picture can come while the menu still slides in.
    for (int tries = 0; tries < 4; tries++){
        const VideoSnapshot screen = m_console.video().snapshot();
        if (screen){
            if (ret.species.empty()){
                const ImageRGB32 letters = StoryBattleScreen::letters_picture(
                    screen, StoryBattleScreen::Letters::FOE_NAME, story_game(m_game)
                );
                const OCR::StringMatchResult result = reader.read_substring(
                    m_console, m_language, letters, OCR::BLACK_TEXT_FILTERS()
                );
                if (!result.results.empty()){
                    ret.species = result.results.begin()->second.token;
                }
            }
            if (ret.level == 0){
                //  Another place and other digits in Ruby and Sapphire.
                ret.level = static_cast<uint8_t>(StoryBattleScreen::read_foe_level(screen, story_game(m_game)));
            }
            if (ret.gender == AdvGender::Any){
                ret.gender = read_foe_gender(screen);
            }
        }
        if (!ret.species.empty() && ret.level != 0){
            break;
        }
        m_context.wait_for(400ms);
    }
    m_console.log(
        "The wild Pokemon: " + (ret.species.empty() ? std::string("(name not read)") : ret.species)
        + (ret.level == 0 ? std::string(", level not read") : ", level " + std::to_string(ret.level))
        + (ret.gender == AdvGender::Any ? "" : ", " + gender_to_string(ret.gender)) + "."
    );
    return ret;
}

BallResult RngSession::catch_foe(int ball_position, int throws){
    bool ball_chosen = false;
    for (int ball = 1; ball <= throws; ball++){
        m_console.log("Throwing a ball (" + std::to_string(ball) + ").");
        //  FIGHT  BAG
        //  POKeMON  RUN
        pbf_press_dpad(m_context, DPAD_RIGHT, 100ms, 300ms);
        pbf_press_button(m_context, BUTTON_A, 100ms, 2400ms);
        if (!ball_chosen){
            //  After a reset the bag opens at the items, and the balls are next. Later it stays where it was.
            pbf_press_dpad(m_context, DPAD_RIGHT, 100ms, 900ms);
            for (int c = 1; c < ball_position; c++){
                pbf_press_dpad(m_context, DPAD_DOWN, 100ms, 250ms);
            }
        }
        pbf_press_button(m_context, BUTTON_A, 100ms, 700ms);
        pbf_press_button(m_context, BUTTON_A, 100ms, 0ms);
        ball_chosen = true;
        m_context.wait_for_all_requests();

        //  Too early to look: the menu is still on the screen while the bag closes.
        pbf_wait(m_context, 5000ms);
        m_context.wait_for_all_requests();

        const BallResult result = finish_throw();
        if (result != BallResult::BROKE_FREE){
            return result;
        }
        m_context.wait_for(500ms);
    }
    return BallResult::BROKE_FREE;
}

BallResult RngSession::finish_throw(){
    //  Caught: its page of the Pokedex, "Give a nickname?" (B = no), the field. START does nothing in a battle.
    BattleMenuWatcher battle_menu(COLOR_RED);
    StartMenuWatcher start_menu(COLOR_GREEN);
    StartMenuWatcher early_menu(COLOR_GREEN, StartMenuState::PRE_POKENAV);
    m_context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [](ProControllerContext& context){
            for (int c = 0; c < 30; c++){
                pbf_press_button(context, BUTTON_B, 100ms, 900ms);
                pbf_press_button(context, BUTTON_PLUS, 100ms, 900ms);
            }
        },
        {battle_menu, start_menu, early_menu}
    );
    m_context.wait_for_all_requests();
    if (ret < 0){
        m_console.log("Neither the battle nor the field comes back after the ball.", COLOR_RED);
        return BallResult::LOST;
    }
    if (ret > 0){
        m_console.log("Caught.");
        return BallResult::CAUGHT;
    }
    m_console.log("It broke free.");
    return BallResult::BROKE_FREE;
}

int RngSession::read_shakes(const std::string& species, Milliseconds timeout){
    const std::string texts[] = {
        "Oh, no! The POKeMON broke free!",
        "Aww! It appeared to be caught!",
        "Aargh! Almost had it!",
        "Shoot! It was so close, too!",
        "Gotcha! " + species + " was caught!",
    };
    using StoryBattleScreen::Letters;
    m_context.wait_for_all_requests();
    const WallClock deadline = current_time() + timeout;
    std::vector<uint8_t> last;
    std::vector<uint8_t> done;
    while (current_time() < deadline){
        m_context.wait_for(80ms);
        const VideoSnapshot screen = m_console.video().snapshot();
        if (!screen){
            continue;
        }
        //  The game writes letter by letter: read it when it stands still.
        std::vector<uint8_t> look = StoryBattleScreen::letters_look(screen, Letters::BATTLE_TEXT, story_game(m_game));
        const bool still = !look.empty() && look == last;
        last = std::move(look);
        if (!still || last == done){
            continue;
        }
        done = last;
        const std::string text = StoryBattleScreen::read_letters(screen, Letters::BATTLE_TEXT, story_game(m_game));
        int best = -1;
        double best_likeness = 0.65;
        for (int c = 0; c < 5; c++){
            const double likeness = text_likeness(text, texts[c]);
            if (likeness > best_likeness){
                best_likeness = likeness;
                best = c;
            }
        }
        if (best >= 0){
            m_console.log(
                best == 4 ? std::string("The text says that it was caught.") : "The ball shook " + std::to_string(best) + " times.",
                COLOR_BLUE
            );
            return best;
        }
    }
    m_console.log("The text about the ball was not read.", COLOR_RED);
    return -1;
}


bool RngSession::wait_for_page(int page, Milliseconds timeout){
    const StatsReader reader(m_game == RseGame::EMERALD);
    //  Counted from the last press, not from the moment that the presses were put in the row.
    m_context.wait_for_all_requests();
    const WallClock deadline = current_time() + timeout;
    while (current_time() < deadline){
        const VideoSnapshot screen = m_console.video().snapshot();
        if (screen && reader.page(screen) == page){
            return true;
        }
        m_context.wait_for(100ms);
    }
    m_console.log("Page " + std::to_string(page + 1) + " of the summary does not come.", COLOR_RED);
    return false;
}

bool RngSession::open_summary_in_battle(bool only_one){
    pbf_press_dpad(m_context, DPAD_DOWN, 100ms, 300ms);
    pbf_press_button(m_context, BUTTON_A, 100ms, 2400ms);
    pbf_press_button(m_context, BUTTON_A, 100ms, 900ms);
    //  SHIFT, SUMMARY, CANCEL. With only one Pokemon Emerald leaves SHIFT out, Ruby and Sapphire do not.
    if (!only_one || m_game != RseGame::EMERALD){
        pbf_press_dpad(m_context, DPAD_DOWN, 100ms, 300ms);
    }
    pbf_press_button(m_context, BUTTON_A, 100ms, 1000ms);
    return wait_for_page(0, 5000ms);
}

bool RngSession::open_start_menu(StartMenuSlot slot){
    StartMenuWatcher start_menu(COLOR_GREEN);
    StartMenuWatcher early_menu(COLOR_GREEN, StartMenuState::PRE_POKENAV);
    m_context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [](ProControllerContext& context){
            pbf_wait(context, 700ms);
            for (int c = 0; c < 15; c++){
                pbf_press_button(context, BUTTON_B, 100ms, 900ms);
                pbf_press_button(context, BUTTON_PLUS, 100ms, 1200ms);
            }
        },
        {start_menu, early_menu}
    );
    m_context.wait_for_all_requests();
    if (ret < 0){
        m_console.log("The START menu does not open.", COLOR_RED);
        return false;
    }

    //  The cursor stays where it was the last time: on POKeMON when the program came from there.
    const StartMenuState state = ret == 0 ? StartMenuState::FULL : StartMenuState::PRE_POKENAV;
    StartMenuSlotDetector on_slot(COLOR_RED, slot, state);
    for (int c = 0; c < 9; c++){
        m_context.wait_for(300ms);
        const VideoSnapshot screen = m_console.video().snapshot();
        if (screen && on_slot.detect(screen)){
            return true;
        }
        pbf_press_dpad(m_context, DPAD_DOWN, 100ms, 150ms);
        m_context.wait_for_all_requests();
    }
    m_console.log("The cursor of the START menu is not seen where it should be.", COLOR_RED);
    return false;
}

bool RngSession::open_newest_summary(){
    for (int tries = 0; tries < 3; tries++){
        if (tries > 0){
            pbf_mash_button(m_context, BUTTON_B, 6000ms);
        }
        if (!open_start_menu()){
            continue;
        }
        PartyMenuWatcher party(COLOR_RED);
        pbf_press_button(m_context, BUTTON_A, 100ms, 0ms);
        m_context.wait_for_all_requests();
        const int ret = wait_until(m_console, m_context, 6000ms, {party});
        if (ret < 0){
            m_console.log("The party does not open.", COLOR_RED);
            continue;
        }
        //  From the first Pokemon, up is CANCEL, and up again the last one.
        pbf_wait(m_context, 600ms);
        pbf_press_dpad(m_context, DPAD_UP, 100ms, 300ms);
        pbf_press_dpad(m_context, DPAD_UP, 100ms, 300ms);
        pbf_press_button(m_context, BUTTON_A, 100ms, 700ms);
        pbf_press_button(m_context, BUTTON_A, 100ms, 1000ms);
        if (wait_for_page(0, 6000ms)){
            return true;
        }
    }
    return false;
}

std::optional<SummaryReading> RngSession::read_summary(const SpeciesFacts* species){
    const StatsReader reader(m_game == RseGame::EMERALD);
    if (!wait_for_page(0, 5000ms)){
        return std::nullopt;
    }
    //  The picture of the Pokemon jumps up and down at first, over its number.
    m_context.wait_for(2000ms);

    SummaryReading ret;
    int yellow = 0;
    int looks = 0;
    for (; looks < 6 && (looks < 3 || ret.level == 0 || ret.nature == AdvNature::Any || !ret.trainer_id); looks++){
        const VideoSnapshot screen = m_console.video().snapshot();
        if (screen){
            ret.screen = screen;
            if (ret.level == 0){
                ret.level = reader.read_level(screen);
            }
            if (ret.gender == AdvGender::Any){
                ret.gender = reader.read_gender(screen);
            }
            if (!ret.trainer_id){
                ret.trainer_id = reader.read_trainer_id(screen);
            }
            if (ret.nature == AdvNature::Any){
                ret.nature = reader.read_nature(m_console, m_language, screen);
            }
            yellow += ShinyNumberDetector(COLOR_YELLOW).read(m_console, screen);
        }
        m_context.wait_for(250ms);
    }
    ret.shiny = yellow * 2 > looks;

    pbf_press_dpad(m_context, DPAD_RIGHT, 100ms, 600ms);
    if (!wait_for_page(1, 5000ms)){
        return std::nullopt;
    }
    //  The numbers may still be written: the same twice.
    std::optional<StatReads> last;
    bool same = false;
    for (int c = 0; c < 10 && !same; c++){
        m_context.wait_for(250ms);
        const VideoSnapshot screen = m_console.video().snapshot();
        const std::optional<StatReads> stats = screen ? reader.read_stats(screen) : std::nullopt;
        same = stats && last
            && stats->hp == last->hp && stats->attack == last->attack && stats->defense == last->defense
            && stats->spatk == last->spatk && stats->spdef == last->spdef && stats->speed == last->speed;
        last = stats;
        if (same && species != nullptr && m_language == Language::English){
            const std::vector<std::string> names{"NONE", species->common_item, species->rare_item};
            const int item = reader.read_item(m_console, screen, names);
            if (item == 0){
                ret.item = HeldItem::NONE;
            }else if (item > 0){
                ret.item = item == 1 ? HeldItem::COMMON : HeldItem::RARE;
            }
        }
    }
    if (!same || ret.level == 0 || ret.nature == AdvNature::Any){
        m_console.log(
            "The summary was not read completely: "
            + std::string(ret.level == 0 ? "level " : "")
            + (ret.nature == AdvNature::Any ? "nature " : "") + (same ? "" : "stats "), COLOR_RED
        );
        return std::nullopt;
    }
    ret.stats = *last;
    m_console.log("Read: " + describe_reading(ret) + ".");
    return ret;
}

SummaryReading RngSession::read_saved_newest(){
    m_console.log("Reading the last Pokemon of the party first, to know a new one from it.");
    for (int tries = 0; tries < 3; tries++){
        start_row().run(m_context, field_ms());
        m_context.wait_for_all_requests();
        if (open_newest_summary()){
            std::optional<SummaryReading> reading = read_summary();
            if (reading){
                return std::move(*reading);
            }
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The summary of the last Pokemon of the party cannot be read. "
        "Check the Game Language, the Device in Game Settings, and that the player can move after the game is loaded.",
        m_console
    );
}

bool same_pokemon(const SummaryReading& a, const SummaryReading& b){
    return a.level == b.level && a.nature == b.nature && a.gender == b.gender
        && a.stats.hp == b.stats.hp && a.stats.attack == b.stats.attack && a.stats.defense == b.stats.defense
        && a.stats.spatk == b.stats.spatk && a.stats.spdef == b.stats.spdef && a.stats.speed == b.stats.speed
        && (!a.trainer_id || !b.trainer_id || *a.trainer_id == *b.trainer_id);
}


////////////////////////////////////////////////////////////////////////////////////////////

bool MissedTarget::next_target(Logger& logger, bool players_own){
    if (m_expected < 7){
        return false;
    }
    m_expected = 0;
    logger.log(
        std::string("The target should have come by now. The game can jump over a number") + (players_own
            ? ": if it keeps missing, give another advance."
            : ": going on to the next target."),
        COLOR_ORANGE
    );
    return !players_own;
}

int16_t gender_threshold_of(const std::string& species){
    const int16_t ret = PokemonFRLG::frlg_rng_stats().get_throw(species).gender_threshold;
    //  The highest number of a female. The list says 63 for the ones that are female in 1 of 4 (Abra, Machop, Makuhita),
    //  but in the games 63 is the first male.
    return ret == 63 ? static_cast<int16_t>(62) : ret;
}

AdvRngFilters reading_to_filters(const SummaryReading& reading, const std::string& species){
    AdvObservedPokemon seen;
    seen.species = species;
    seen.gender = reading.gender;
    seen.nature = reading.nature;
    seen.ability = AdvAbility::Any;
    seen.level = {reading.level};
    seen.stats = {reading.stats};
    seen.evs = {EVs()};
    seen.shiny = AdvShinyType::Any;
    BaseStats base_stats = PokemonFRLG::frlg_rng_stats().get_throw(species).base_stats;
    if (species == "deoxys"){
        //  Every Generation 3 game has its own form of it. This is the one of Emerald, the only one of the three
        //  games where it stands on the map.
        base_stats = {50, 95, 90, 95, 90, 180};
    }
    AdvRngFilters ret = observation_to_filters(seen, base_stats);
    //  A stat that this species cannot have with any IV is left as "not known", which fits everything. It has to fit
    //  nothing: the number was read wrong, or it is another Pokemon. (Below 10 and 5 it really is not known.)
    auto check = [](IvRange& range, int16_t stat, int16_t lowest){
        if (stat >= lowest && range.high < 0){
            range = {32, 32};
        }
    };
    check(ret.ivs.hp,       reading.stats.hp,       10);
    check(ret.ivs.attack,   reading.stats.attack,   5);
    check(ret.ivs.defense,  reading.stats.defense,  5);
    check(ret.ivs.spatk,    reading.stats.spatk,    5);
    check(ret.ivs.spdef,    reading.stats.spdef,    5);
    check(ret.ivs.speed,    reading.stats.speed,    5);
    return ret;
}

OffsetEstimator::Likely learn_from_try(
    Logger& logger, OffsetEstimator& estimator, double picture, uint32_t target, const OffsetEstimator::Fit& fit
){
    if (!estimator.add(picture, fit)){
        logger.log("Nothing near the target fits what was read: this try teaches nothing.", COLOR_ORANGE);
        return {};
    }
    const OffsetEstimator::Likely hit = estimator.likely_advance(picture, fit);
    const int64_t miss = hit.advance - static_cast<int64_t>(target);
    char text[64];
    snprintf(text, sizeof(text), "%.1f (%.0f%% sure)", estimator.offset(), estimator.confidence() * 100);
    logger.log(
        "Most likely advance " + std::to_string(hit.advance)
        + (miss == 0 ? std::string(": the target") : ", " + std::to_string(miss < 0 ? -miss : miss) + (miss < 0 ? " too early" : " too late"))
        + ". " + (estimator.settled() ? "Offset now " : "More than one offset fits. Still using ") + text + ".",
        miss == 0 ? COLOR_BLUE : COLOR_BLACK
    );
    return hit;
}


RngJudge::Verdict RngJudge::judge(
    OffsetEstimator& estimator, double picture, uint32_t target,
    const OffsetEstimator::Fit& fit, const PokemonAt& pokemon_at, const SummaryReading& reading
){
    if (m_filters.shiny && reading.trainer_id && *reading.trainer_id != m_filters.tid){
        throw UserSetupError(
            m_console,
            "The Pokemon has Trainer ID " + std::to_string(*reading.trainer_id) + ", and the program was given "
            + std::to_string(m_filters.tid) + ". With another ID the shiny ones come at other moments: correct it."
        );
    }

    const OffsetEstimator::Likely hit = learn_from_try(m_console, estimator, picture, target, fit);
    const Verdict other = reading.shiny ? Verdict::SHINY : Verdict::GO_ON;
    //  A match far away is no sign that all is well: something fits by chance once in a few tries.
    const double expected = picture + estimator.offset();
    if (hit.advance < 0){
        m_nothing_fits++;
    }else if (estimator.settled() && std::abs(static_cast<double>(hit.advance) - expected) <= 12){
        m_nothing_fits = 0;
    }
    if (other == Verdict::GO_ON && (m_nothing_fits >= 5 || estimator.unsettled_tries() >= 30)){
        throw UserSetupError(
            m_console,
            "What comes does not fit what the program calculates, try after try. Is it the right game, is the Device in Game "
            "Settings right, and is the starting seed right (Ruby and Sapphire)? With a working clock these two games "
            "start with other random numbers every minute, and then this cannot work."
        );
    }
    if (hit.advance < 0){
        return other;
    }

    const AdvPokemonResult wanted = pokemon_at(target);
    const double on_target = estimator.likely_share(picture, fit, [&](int64_t advance){
        const AdvPokemonResult pokemon = pokemon_at(static_cast<uint32_t>(advance));
        return pokemon.pid == wanted.pid && pokemon.ivs.hp == wanted.ivs.hp && pokemon.ivs.speed == wanted.ivs.speed ? 1. : 0.;
    });
    if (on_target >= (estimator.settled() ? 0.7 : 0.9)){
        if (m_filters.shiny && !reading.shiny && is_shiny(wanted.pid, m_filters.tid, m_filters.sid)){
            if (on_target < 0.95){
                m_console.log("This may be the target, but it does not look shiny.", COLOR_ORANGE);
                return Verdict::GO_ON;
            }
            //  Once can be a wrong look at the number.
            m_not_shiny++;
            m_console.log("This is the target, but it does not look shiny.", COLOR_RED);
            if (m_not_shiny >= 2){
                throw UserSetupError(
                    m_console,
                    "The target was hit twice and it does not look shiny. Look at it yourself: if it is not, the Secret ID that the "
                    "program was given is not right."
                );
            }
            return Verdict::GO_ON;
        }
        return Verdict::TARGET;
    }
    if (m_only_target || (m_filters.shiny && !reading.shiny)){
        return other;
    }
    const double as_good = estimator.likely_share(picture, fit, [&](int64_t advance){
        return passes(pokemon_at(static_cast<uint32_t>(advance)), m_filters, m_gender_threshold) ? 1. : 0.;
    });
    return as_good >= 0.9 ? Verdict::AS_GOOD : other;
}

std::string RngJudge::message(Verdict verdict, const AdvPokemonResult& target) const{
    switch (verdict){
    case Verdict::TARGET:
        return "This is the Pokemon you asked for: " + describe_pokemon(target, m_gender_threshold) + ".";
    case Verdict::AS_GOOD:
        return "This is not the target, but it has everything you asked for.";
    case Verdict::SHINY:
        return "This is not the target, but it is shiny.";
    case Verdict::GO_ON:
        break;
    }
    return "";
}



}
}
}
