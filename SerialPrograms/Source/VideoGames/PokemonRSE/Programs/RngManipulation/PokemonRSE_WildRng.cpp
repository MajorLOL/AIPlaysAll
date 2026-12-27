/*  RSE Wild RNG
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <algorithm>
#include <array>
#include <cmath>
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Resources/Pokemon_PokemonNames.h"
#include "PokemonRSE_RngSession.h"
#include "PokemonRSE_WildRng.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


WildRng_Descriptor::WildRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:WildRng",
        STRING_POKEMON + " RSE", "Wild RNG",
        "",
        "Use Sweet Scent in the grass at the moment that gives the wild one you want, also with its item. "
        "Ruby, Sapphire and Emerald. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct WildRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , caught(m_stats["Caught"])
        , found(m_stats["Found"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Caught");
        m_display_order.emplace_back("Found");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& caught;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> WildRng_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


static std::shared_ptr<const StringSelectDatabase> place_list(RseGame game){
    auto ret = std::make_shared<StringSelectDatabase>();
    for (const WildPlace& place : wild_places(game, WildKind::GRASS)){
        //  The game does not let you save there. And the tables of Emerald still have maps that nobody can reach.
        if (place.name.find("Safari Zone") == std::string::npos && place.name.find("Unused") == std::string::npos){
            ret->add_entry(StringSelectEntry(place.name, place.name));
        }
    }
    return ret;
}
static WildPlace find_place(RseGame game, const std::string& name){
    std::vector<WildPlace> places = wild_places(game, WildKind::GRASS);
    for (WildPlace& place : places){
        if (place.name == name){
            return std::move(place);
        }
    }
    return std::move(places.front());
}
static std::shared_ptr<const StringSelectDatabase> species_list(const WildPlace& place){
    auto ret = std::make_shared<StringSelectDatabase>();
    std::set<std::string> added;
    for (const WildSlot& slot : place.slots){
        if (added.insert(slot.species).second){
            const PokemonNames* names = get_pokemon_name_nothrow(slot.species);
            ret->add_entry(StringSelectEntry(slot.species, names == nullptr ? slot.species : names->display_name()));
        }
    }
    return ret;
}
static EnumDropdownDatabase<AdvNature> lead_natures(){
    EnumDropdownDatabase<AdvNature> ret;
    for (int c = 0; c < static_cast<int>(AdvNature::Any); c++){
        const std::string name = nature_to_string(static_cast<AdvNature>(c));
        ret.add(static_cast<AdvNature>(c), name, name, true);
    }
    return ret;
}


WildRng::~WildRng(){
    LEAD.remove_listener(*this);
    PLACE.remove_listener(*this);
    GAME.GAME.remove_listener(*this);
}
WildRng::WildRng()
    : HOW_TO(
        "<b>Before you start:</b> stand in the grass, with at most five Pokémon in the party, one of which "
        "knows Sweet Scent, and the text speed on Fast. Save there.<br>"
        "The program resets, uses Sweet Scent at the calculated moment and catches what comes, to read it and to "
        "learn how far off the press was: the first tries miss. It never saves, so after each reset the "
        "balls are back. When it stops, save yourself.<br>"
        "<b>With an item:</b> the game draws the item later, when the battle starts. The program first learns how much "
        "later in this place. That takes 10 to 30 catches more. Put a Pokémon first that has a higher level than all "
        "wild ones here: the picture before the battle depends on it, and with it the time.<br><br>"
        "Experimental: tested against a drawn game, not on a console yet. Not for the Safari Zone or a route with an outbreak."
    )
    , LANGUAGE("<b>Game Language:</b>", rng_languages(), LockMode::LOCK_WHILE_RUNNING, true)
    , PLACE("<b>Place:</b>", place_list(RseGame::EMERALD), LockMode::LOCK_WHILE_RUNNING, "Route 117")
    , SPECIES("<b>Pokémon:</b>", species_list(find_place(RseGame::EMERALD, "Route 117")), LockMode::LOCK_WHILE_RUNNING, "")
    , ITEM(
        "<b>Held item:</b><br>English game only.",
        {
            {HeldItem::NONE,    "any",      "Does not matter"},
            {HeldItem::COMMON,  "common",   "The common one (half of them have it)"},
            {HeldItem::RARE,    "rare",     "The rare one (1 in 20)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        HeldItem::NONE
    )
    , LEAD(
        "<b>First Pokémon of the party:</b><br>"
        "In Emerald its ability can change what comes: not Cute Charm, Pressure, Hustle, Vital Spirit, Magnet Pull, "
        "Static, Compound Eyes or an Egg.",
        {
            {Lead::OTHER,       "other",        "Without such an ability"},
            {Lead::SYNCHRONIZE, "synchronize",  "Synchronize (Emerald)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Lead::OTHER
    )
    , LEAD_NATURE(
        "<b>Its nature:</b>",
        lead_natures(),
        LockMode::LOCK_WHILE_RUNNING,
        AdvNature::Adamant
    )
    , SWEET_SCENT_SLOT(
        "<b>Place of the one with Sweet Scent:</b><br>In the party, 1 to 6.",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 6
    )
    , SWEET_SCENT_ROW(
        "<b>Sweet Scent in its menu:</b><br>How many rows below SUMMARY: 1, or more when it knows other moves for the field.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 4
    )
    , BALL_POSITION(
        "<b>Place of the ball:</b><br>Which ball of the ball pocket to throw, counted from the top.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 13
    )
    , MAX_THROWS(
        "<b>Most throws:</b><br>After this many balls the program resets and tries again.",
        LockMode::UNLOCK_WHILE_RUNNING,
        10, 1, 99
    )
    , MAX_TRIES(
        "<b>Most tries:</b><br>0: no limit.",
        LockMode::UNLOCK_WHILE_RUNNING,
        100
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_FOUND("Target found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_FOUND,
        &NOTIFICATION_PROGRAM_FINISH,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(SPECIES);
    PA_ADD_OPTION(ITEM);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(LEAD);
    PA_ADD_OPTION(LEAD_NATURE);
    PA_ADD_OPTION(SWEET_SCENT_SLOT);
    PA_ADD_OPTION(SWEET_SCENT_ROW);
    PA_ADD_OPTION(BALL_POSITION);
    PA_ADD_OPTION(MAX_THROWS);
    PA_ADD_OPTION(MAX_TRIES);
    PA_ADD_OPTION(NOTIFICATIONS);

    update_lists();
    GAME.GAME.add_listener(*this);
    PLACE.add_listener(*this);
    LEAD.add_listener(*this);
}
void WildRng::on_config_value_changed(void* object){
    if (object == &GAME.GAME){
        PLACE.set_database(place_list(GAME.game()), "Route 117");
    }
    update_lists();
}
void WildRng::update_lists(){
    SPECIES.set_database(species_list(find_place(GAME.game(), PLACE.slug())), "");
    LEAD_NATURE.set_visibility(LEAD == Lead::SYNCHRONIZE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
}


void WildRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);
    WildRng_Descriptor::Stats& stats = env.current_stats<WildRng_Descriptor::Stats>();

    const RseGame game = GAME.game();
    const uint16_t seed = GAME.seed();
    const WildPlace place = find_place(game, PLACE.slug());
    const std::string species = SPECIES.slug();
    const int16_t threshold = gender_threshold_of(species);
    const SpeciesFacts* facts = species_facts(species);
    std::set<std::string> species_here;
    for (const WildSlot& slot : place.slots){
        species_here.insert(slot.species);
    }
    std::optional<AdvNature> synchronize;
    if (LEAD == Lead::SYNCHRONIZE){
        if (game != RseGame::EMERALD){
            throw UserSetupError(env.console, "Synchronize only helps to meet a nature in Emerald. Choose \"Without such an ability\".");
        }
        synchronize = LEAD_NATURE;
    }

    //  An item that all or none of them hold needs no search.
    HeldItem item = ITEM;
    if (item != HeldItem::NONE){
        if (LANGUAGE != Language::English){
            throw UserSetupError(env.console, "The program can only read the held item in an English game.");
        }
        const std::string name = facts == nullptr ? "" : item == HeldItem::COMMON ? facts->common_item : facts->rare_item;
        if (name.empty()){
            throw UserSetupError(env.console, "This Pokemon never holds that item in the wild. Choose the other one, or \"Does not matter\".");
        }
        env.log("Wanted item: " + name + ".", COLOR_BLUE);
        if (facts->common_item == facts->rare_item){
            item = HeldItem::NONE;
        }
    }

    RngSession session(env.console, context, game, LANGUAGE);
    session.check_start();
    const SummaryReading last_one = session.read_saved_newest();

    //  START, POKeMON, the one with Sweet Scent, and down to it in its menu. The game stands still in the menu, so
    //  the program waits there. The cursor of the START menu is at the top after every reset.
    TimedPresses start = session.start_row();
    double first_ms = session.field_ms();
    start.press(first_ms, BUTTON_PLUS).press(first_ms + 800, DPAD_DOWN).press(first_ms + 1200, BUTTON_A);
    first_ms += 3800;
    for (int c = 1; c < SWEET_SCENT_SLOT; c++){
        start.press(first_ms, DPAD_DOWN);
        first_ms += 300;
    }
    start.press(first_ms, BUTTON_A);
    first_ms += 900;
    for (int c = 0; c < SWEET_SCENT_ROW; c++){
        start.press(first_ms, DPAD_DOWN);
        first_ms += 300;
    }
    first_ms += 300;

    //  Measured by players: 264 pictures from the press to the Pokemon in Emerald, 256 in Ruby and Sapphire.
    OffsetEstimator estimator({
        .guess = session.first_offset(game == RseGame::EMERALD ? 264 : 256),
        .uncertainty = 20
    });
    ItemDelay item_delay;
    WildMethod method = usual_method(game);
    //  How often each of the three was seen.
    std::array<int, 3> methods_seen{};

    uint32_t first_advance = static_cast<uint32_t>(session.to_pictures(first_ms) + estimator.offset() + 60);
    //  Past the targets that never came.
    uint32_t search_from = first_advance;
    auto wild_at = [&](uint32_t advance){
        return wild_pokemon(rng_state(seed, advance), place, method, synchronize);
    };
    auto find_target = [&]() -> RngTarget{
        RngFilters filters = WANTED.filters();
        filters.species = species;
        if (item != HeldItem::NONE && !item_delay.known()){
            //  Of the next ones, the one whose item tells most about when it is drawn.
            RngFilters any;
            any.species = species;
            const std::vector<RngTarget> found = search_wild(
                game, seed, place, method, synchronize, any, threshold, first_advance, first_advance + 20000, 200
            );
            const RngTarget* best = nullptr;
            double best_information = -1;
            for (const RngTarget& candidate : found){
                const double information = item_delay.information(wild_at(candidate.advance).end_state, *facts);
                if (information > best_information){
                    best_information = information;
                    best = &candidate;
                }
            }
            if (best != nullptr){
                return *best;
            }
        }
        if (WANTED.advance() > 0){
            if (WANTED.advance() < first_advance){
                throw UserSetupError(
                    env.console,
                    "The target advance comes too early: the game needs " + std::to_string(first_advance) + " to get there."
                );
            }
            const WildPokemon wild = wild_at(WANTED.advance());
            RngTarget ret;
            ret.advance = WANTED.advance();
            ret.pokemon = wild.pokemon;
            ret.slot = wild.slot;
            ret.level = wild.level;
            return ret;
        }
        filters.item = item;
        filters.item_delay = item_delay.delay();
        const std::vector<RngTarget> found = search_wild(
            game, seed, place, method, synchronize, filters, threshold, search_from, WANTED.max_advance(), 1
        );
        if (found.empty()){
            throw UserSetupError(
                env.console,
                "No wild Pokemon like that comes within the longest wait. Ask for less, or raise \"Longest wait\"."
            );
        }
        return found[0];
    };
    auto log_target = [&](const RngTarget& target){
        env.log(
            "Target: advance " + std::to_string(target.advance) + ", " + place.slots[target.slot].species + " level "
            + std::to_string(target.level) + ", " + describe_pokemon(target.pokemon, threshold) + ".", COLOR_BLUE
        );
    };
    RngTarget target = find_target();
    log_target(target);

    RngJudge judge(env.console, WANTED.filters(), threshold, WANTED.advance() > 0);
    MissedTarget missed;
    auto next_target_if_missed = [&]{
        if (missed.next_target(env.logger(), WANTED.advance() > 0)){
            search_from = target.advance + 1;
            target = find_target();
            log_target(target);
        }
    };
    int failures = 0;
    int nothing_new = 0;
    int items_read = 0;
    for (uint32_t tries = 1; MAX_TRIES == 0 || tries <= MAX_TRIES; tries++){
        double wanted_picture = estimator.press_for(target.advance);
        if (estimator.settled() && session.to_ms(wanted_picture) < first_ms){
            //  The offset is another one than was guessed, and the first target came too early for it.
            env.log("The game cannot be there in time for this target. Looking for a later one.", COLOR_ORANGE);
            first_advance = static_cast<uint32_t>(session.to_pictures(first_ms) + estimator.offset() + 2);
            search_from = std::max(search_from, first_advance);
            target = find_target();
            log_target(target);
            missed.reset();
            wanted_picture = estimator.press_for(target.advance);
        }
        double chance = 0;
        if (estimator.settled()){
            //  The same Pokemon often comes at several moments close together: the middle of them is the safest.
            const uint32_t pid = target.pokemon.pid;
            const OffsetEstimator::Best best = estimator.best_press(wanted_picture - 15, wanted_picture + 15, [&](int64_t advance){
                const WildPokemon wild = wild_at(static_cast<uint32_t>(advance));
                return wild.pokemon.pid == pid && place.slots[wild.slot].species == species ? 1. : 0.;
            });
            wanted_picture = best.picture;
            chance = best.chance;
        }
        const double press_ms = std::max(std::round(session.to_ms(wanted_picture)), first_ms);
        const double picture = session.to_pictures(press_ms);
        env.log("Try " + std::to_string(tries) + ": Sweet Scent at " + std::to_string(static_cast<int64_t>(press_ms)) + " ms after the reset.");

        TimedPresses row = start;
        row.press(press_ms, BUTTON_A);
        row.run(context);
        stats.resets++;
        env.update_stats();

        FoeReading foe;
        if (session.wait_for_battle_menu(std::chrono::seconds(60))){
            foe = session.read_foe(species_here);
        }
        if (foe.species.empty()){
            stats.errors++;
            env.update_stats();
            if (++failures >= 4){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "No battle with a Pokemon of this place, four times in a row. "
                    "Was the game saved in the grass, and is Sweet Scent at the place that was given?",
                    env.console
                );
            }
            continue;
        }

        AdvRngFilters seen{};
        seen.species = foe.species;
        seen.level = foe.level;
        seen.gender = foe.gender;
        seen.nature = AdvNature::Any;
        seen.ability = AdvAbility::Any;
        seen.shiny = AdvShinyType::Any;
        const int16_t foe_threshold = gender_threshold_of(foe.species);
        const auto fit_seen = [&](int64_t advance){
            return double(fits_wild_reading(rng_state(seed, static_cast<uint32_t>(advance)), place, synchronize, seen, foe_threshold));
        };

        //  Catching takes long. Once the offset is known, what the battle shows is enough to see a miss. A neighbour of
        //  the target can be as good, or be another Pokemon that is just as shiny.
        const bool other = foe.species != species || (foe.level != 0 && foe.level != target.level);
        const auto worth_it = [&](int64_t advance){
            const WildPokemon wild = wild_at(static_cast<uint32_t>(advance));
            const bool good = place.slots[wild.slot].species == species && WANTED.advance() == 0
                && passes(wild.pokemon, WANTED.filters(), threshold);
            return good || (WANTED.shiny() && is_shiny(wild.pokemon.pid, WANTED.tid(), WANTED.sid())) ? 1. : 0.;
        };
        if (other && estimator.settled() && estimator.likely_share(picture, fit_seen, worth_it) < 0.05){
            env.log("This is not the target.");
            learn_from_try(env.console, estimator, picture, target.advance, fit_seen);
            missed.add(chance);
            failures = 0;
            next_target_if_missed();
            continue;
        }

        const BallResult result = session.catch_foe(BALL_POSITION, MAX_THROWS);
        if (result == BallResult::BROKE_FREE){
            learn_from_try(env.console, estimator, picture, target.advance, fit_seen);
            continue;
        }
        std::optional<SummaryReading> reading;
        if (result == BallResult::CAUGHT && session.open_newest_summary()){
            reading = session.read_summary(species_facts(foe.species));
        }
        if (!reading){
            stats.errors++;
            env.update_stats();
            if (++failures >= 4){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "The caught Pokemon was not reached or not read four times in a row. Is there a free place in the party?",
                    env.console
                );
            }
            continue;
        }
        failures = 0;
        if (same_pokemon(*reading, last_one)){
            env.log("The last Pokemon of the party is still the one that was there: the wild one got away.", COLOR_RED);
            learn_from_try(env.console, estimator, picture, target.advance, fit_seen);
            if (++nothing_new >= 3){
                throw UserSetupError(
                    env.console,
                    "Three times in a row the last Pokemon of the party was no new one. Is there a free place in the party? "
                    "If the wild one runs away each time, a Master Ball or a faster ball is needed."
                );
            }
            continue;
        }
        nothing_new = 0;
        stats.caught++;
        env.update_stats();
        missed.add(chance);
        if (foe.level != 0 && reading->level != foe.level){
            env.log("The battle showed level " + std::to_string(foe.level) + ". What the summary says counts.", COLOR_ORANGE);
        }

        AdvRngFilters filters = reading_to_filters(*reading, foe.species);
        filters.species = foe.species;
        filters.level = reading->level;
        const auto fit = [&](int64_t advance){
            return double(fits_wild_reading(rng_state(seed, static_cast<uint32_t>(advance)), place, synchronize, filters, foe_threshold));
        };
        RngJudge::Verdict verdict = judge.judge(
            estimator, picture, target.advance, fit,
            [&](uint32_t advance){ return wild_at(advance).pokemon; },
            *reading
        );

        bool new_target = false;
        const OffsetEstimator::Likely hit = estimator.likely_advance(picture, fit);
        if (hit.advance >= 0){
            const uint32_t advance = static_cast<uint32_t>(hit.advance);
            const uint32_t pid = wild_at(advance).pokemon.pid;
            const double same = estimator.likely_share(picture, fit, [&](int64_t x){
                return wild_at(static_cast<uint32_t>(x)).pokemon.pid == pid ? 1. : 0.;
            });
            if (same >= 0.8){
                //  Which of the three methods the game used shows in the IVs.
                constexpr WildMethod METHODS[] = {WildMethod::H1, WildMethod::H2, WildMethod::H4};
                std::vector<size_t> fitting;
                for (size_t c = 0; c < 3; c++){
                    const WildPokemon wild = wild_pokemon(rng_state(seed, advance), place, METHODS[c], synchronize);
                    if (fits_reading(wild.pokemon, filters, foe_threshold)){
                        fitting.emplace_back(c);
                    }
                }
                if (std::find(fitting.begin(), fitting.end(), static_cast<size_t>(method)) == fitting.end()){
                    if (verdict != RngJudge::Verdict::SHINY && verdict != RngJudge::Verdict::GO_ON){
                        env.log("The right Pokemon, but with other IVs: the game made them another way this time.");
                        verdict = reading->shiny ? RngJudge::Verdict::SHINY : RngJudge::Verdict::GO_ON;
                    }
                }
                if (fitting.size() == 1){
                    const size_t index = fitting[0];
                    methods_seen[index]++;
                    if (methods_seen[index] >= 3 && methods_seen[index] > 2 * methods_seen[static_cast<size_t>(method)]){
                        method = METHODS[index];
                        new_target = true;
                        env.log("The IVs show that the game makes them another way here. Looking for a new target.", COLOR_BLUE);
                    }
                    const SpeciesFacts* foe_facts = species_facts(foe.species);
                    if (item != HeldItem::NONE && !item_delay.known() && reading->item && foe_facts != nullptr){
                        const WildPokemon wild = wild_pokemon(rng_state(seed, advance), place, METHODS[index], synchronize);
                        item_delay.add(wild.end_state, *foe_facts, *reading->item);
                        items_read++;
                        env.log(
                            "The item is most likely drawn " + std::to_string(item_delay.delay()) + " steps later ("
                            + std::to_string(static_cast<int>(item_delay.confidence() * 100)) + "% sure)."
                        );
                        new_target = true;
                    }
                }
            }
        }
        if (items_read >= 60 && !item_delay.known()){
            throw UserSetupError(
                env.console,
                "After 60 catches the program still does not know when the game draws the held item. "
                "Look for this Pokemon without asking for the item."
            );
        }

        if (verdict == RngJudge::Verdict::TARGET || verdict == RngJudge::Verdict::AS_GOOD){
            //  A target that was only there to learn from is not what was asked for.
            const bool passed = foe.species == species && (WANTED.advance() == 0
                ? passes(wild_at(static_cast<uint32_t>(hit.advance)).pokemon, WANTED.filters(), threshold)
                : verdict == RngJudge::Verdict::TARGET && target.advance == WANTED.advance());
            const bool item_right = item == HeldItem::NONE || (reading->item && *reading->item == item);
            if (!item_right && passed){
                env.log("The right Pokemon, but not with the item.");
            }
            if (!passed || !item_right){
                verdict = reading->shiny ? RngJudge::Verdict::SHINY : RngJudge::Verdict::GO_ON;
            }
        }
        if (verdict != RngJudge::Verdict::GO_ON){
            stats.found++;
            env.update_stats();
            const std::string text = judge.message(verdict, target.pokemon);
            env.log(text, COLOR_BLUE);
            send_program_notification(
                env, NOTIFICATION_FOUND, COLOR_YELLOW, text,
                {{"Read:", foe.species + ", " + describe_reading(*reading)}}, "", reading->screen, true
            );
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        }
        if (new_target){
            target = find_target();
            log_target(target);
            missed.reset();
        }
        next_target_if_missed();
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
    }
    env.log("The most tries are used up.", COLOR_RED);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "The target was not hit in the number of tries you gave.");
}



}
}
}
