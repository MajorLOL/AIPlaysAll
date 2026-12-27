/*  RSE Egg RNG
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cmath>
#include <optional>
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/StartupChecks/StartProgramChecks.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Pokemon_Strings.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "PokemonRSE_EggPlanner.h"
#include "PokemonRSE_EggRng.h"
#include "PokemonRSE_EggTiming.h"
#include "PokemonRSE_RngSession.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using namespace Pokemon;


////////////////////////////////////////////////////////////////////////////////
//  The row. Everything in pictures of the game.

namespace{

//  Longer than a turn (8) and the start of a step, shorter than two steps.
constexpr int64_t STEP_HOLD_MS = 290;
//  A turn and a step (24), and then some.
constexpr double STEP = 40;
//  START until the menu listens.
constexpr double MENU = 30;
constexpr double OPEN_POKEDEX = 200;
//  B until the START menu listens again.
constexpr double CLOSE_POKEDEX = 170;
constexpr double CLOSE_MENU = 9;
//  One page of text at the text speed Fast.
constexpr double PAGE = 120;
//  "... received the EGG", with its music.
constexpr double FANFARE = 240;
//  From talking to him until YES: four pages come before the question.
constexpr double TALK_TO_YES = 5 * PAGE;
constexpr double YES_TO_END = FANFARE + PAGE;

}

double EggRow::first_step() const{
    return m_field + 2 * STEP + MENU + OPEN_POKEDEX + CLOSE_POKEDEX + CLOSE_MENU;
}
void EggRow::add_step(TimedPresses& row, Step step, double moment) const{
    //  He stands above the player.
    if (step == Step::AWAY){
        //  Only turn around.
        row.press(ms(m_field), DPAD_DOWN);
    }else{
        row.press(ms(m_field), DPAD_DOWN, STEP_HOLD_MS);
        row.press(ms(m_field + STEP), DPAD_UP);
    }
    const double menu = m_field + 2 * STEP;
    //  The POKeDEX is the first line of the menu, and after a reset the cursor is there.
    row.press(ms(menu), BUTTON_PLUS);
    row.press(ms(menu + MENU), BUTTON_A);
    row.press(ms(moment - CLOSE_MENU - CLOSE_POKEDEX), BUTTON_B);
    row.press(ms(moment - CLOSE_MENU), BUTTON_B);
    //  Straight away: nobody else moves in the first pictures.
    row.press(ms(moment), step == Step::AWAY ? DPAD_DOWN : DPAD_UP, 150);
}

double EggRow::first_pickup(double step_moment) const{
    return step_moment + 2 * STEP + MENU + OPEN_POKEDEX + CLOSE_POKEDEX + CLOSE_MENU + TALK_TO_YES + YES_TO_END;
}
void EggRow::add_pickup(TimedPresses& row, Step step, double step_moment, double moment) const{
    if (step == Step::AWAY){
        row.press(ms(step_moment + STEP), DPAD_UP, STEP_HOLD_MS);
    }
    const double menu = step_moment + 2 * STEP;
    row.press(ms(menu), BUTTON_PLUS);
    row.press(ms(menu + MENU), BUTTON_A);
    const double talk = moment - YES_TO_END - TALK_TO_YES;
    row.press(ms(talk - CLOSE_MENU - CLOSE_POKEDEX), BUTTON_B);
    row.press(ms(talk - CLOSE_MENU), BUTTON_B);
    for (int page = 0; page <= 5; page++){
        row.press(ms(talk + page * PAGE), BUTTON_A);
    }
    row.press(ms(moment - PAGE), BUTTON_A);
    row.press(ms(moment), BUTTON_A);
}
double EggRow::question_from(double pickup_moment) const{
    return pickup_moment - YES_TO_END - 0.6 * PAGE;
}
double EggRow::question_until(double pickup_moment) const{
    return pickup_moment - YES_TO_END;
}



////////////////////////////////////////////////////////////////////////////////
//  The page.

EggRng_Descriptor::EggRng_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:EggRng",
        STRING_POKEMON + " RSE", "Egg RNG",
        "",
        "Take an egg from the Day-Care Man at the two moments that give the one you want. Only Emerald. (experimental)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct EggRng_Descriptor::Stats : public StatsTracker{
    Stats()
        : resets(m_stats["Resets"])
        , eggs(m_stats["Eggs Hatched"])
        , found(m_stats["Found"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Eggs Hatched");
        m_display_order.emplace_back("Found");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& eggs;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> EggRng_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


EggRng::EggRng()
    : HOW_TO(
        "<b>Before you start</b> (only Emerald): two Pokémon in the Day Care on Route 117 that can have an egg, and no egg "
        "waiting there. One free place in the party, no egg in it, the Running Shoes, and the text speed on Fast. "
        "Stand right below the Day-Care Man and look at him. With Flame Body or Magma Armor in the party, hatching takes half as long."
        "<br><b>1.</b> The program walks up and down to find the step on which the game makes an egg, and refuses the eggs that "
        "come from that. This takes 10 to 40 minutes. Then it <b>saves the game</b>, once, just before that step."
        "<br><b>2.</b> It resets, takes the step and asks for an egg, 10 to 30 times. Egg or no egg tells how far off the timing is."
        "<br><b>3.</b> It takes eggs and hatches them, 5 to 25 minutes each. The first ones are for learning. After that, the egg "
        "you want often takes a few more."
        "<br>It stops at the egg you want, and at any shiny. It does not save again: do that yourself."
        "<br>Give the parents no Everstone. When somebody calls you while it walks, it starts counting again.<br><br>"
        "Experimental: tested against a drawn game, not on a console yet."
    )
    , START_AT(
        "<b>Start at:</b>",
        {
            {StartAt::PREPARE,          "prepare",  "1: find the step, and save"},
            {StartAt::SAVE_IS_READY,    "ready",    "2: this program saved there already"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        StartAt::PREPARE
    )
    , LANGUAGE("<b>Game Language:</b>", rng_languages(), LockMode::LOCK_WHILE_RUNNING, true)
    , EGG_SPECIES("<b>Egg Species:</b>", "PokemonFRLG/EggSpeciesGen3.json")
    , COMPATIBILITY(
        "<b>Parent Compatibility:</b><br>What the Day-Care Man says of the two parents. "
        "If he says \"The two prefer to play with other Pokemon than each other\", there will never be an egg: other parents are needed.",
        egg_compatibilities(),
        LockMode::LOCK_WHILE_RUNNING,
        AdvEggCompatibility::medium
    )
    , WANTED(false)
    , ABILITY(
        "<b>Ability:</b>",
        egg_abilities(),
        LockMode::LOCK_WHILE_RUNNING,
        AdvAbility::Any
    )
    , MAX_EGGS(
        "<b>Most eggs:</b><br>After hatching this many the program stops. 0: no limit.",
        LockMode::UNLOCK_WHILE_RUNNING,
        40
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
    PA_ADD_OPTION(START_AT);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(EGG_SPECIES);
    PA_ADD_OPTION(COMPATIBILITY);
    PA_ADD_OPTION(PARENTS);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(ABILITY);
    PA_ADD_OPTION(MAX_EGGS);
    PA_ADD_OPTION(NOTIFICATIONS);
}



////////////////////////////////////////////////////////////////////////////////
//  The hunt.

namespace{

//  Stops the row when YES and NO do not come: then there is no egg, and the rest of the row is only waiting.
class NoEggWatcher : public VisualInferenceCallback{
public:
    NoEggWatcher(WallClock from, WallClock until)
        : VisualInferenceCallback("NoEggWatcher")
        , m_from(from)
        , m_until(until)
        , m_detector(COLOR_RED)
    {}
    virtual void make_overlays(VideoOverlaySet& items) const override{
        m_detector.make_overlays(items);
    }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        if (m_seen || timestamp < m_from){
            return false;
        }
        m_seen = m_detector.detect(frame);
        return !m_seen && timestamp > m_until;
    }

private:
    const WallClock m_from;
    const WallClock m_until;
    SelectionDialogDetector m_detector;
    bool m_seen = false;
};

bool in_ranges(const AdvIVs& ivs, const IvRanges& ranges){
    const auto in = [](uint8_t iv, const IvRange& range){
        return range.low <= iv && iv <= range.high;
    };
    return in(ivs.hp, ranges.hp) && in(ivs.attack, ranges.attack) && in(ivs.defense, ranges.defense)
        && in(ivs.spatk, ranges.spatk) && in(ivs.spdef, ranges.spdef) && in(ivs.speed, ranges.speed);
}

std::string percent(double chance){
    return std::to_string(static_cast<int>(std::lround(chance * 100))) + "%";
}

}   //  namespace


class EggRng::Hunt{
public:
    Hunt(EggRng& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context)
        : m_env(env)
        , m_console(env.console)
        , m_context(context)
        , m_stats(env.current_stats<EggRng_Descriptor::Stats>())
        , m_species(program.EGG_SPECIES.slug())
        , m_threshold(gender_threshold_of(m_species))
        , m_species_bit(egg_species_bit(m_species))
        , m_parents(read_parents(program.PARENTS, program.COMPATIBILITY))
        , m_wanted(wanted_of(program))
        , m_max_advance(program.WANTED.max_advance())
        , m_session(m_console, context, RseGame::EMERALD, program.LANGUAGE)
    {}

    //  Finds the step, and saves before it.
    void prepare();
    //  After this the offset of the step is known.
    void learn_step();
    //  True: found.
    bool hatch_until_found(EggRng& program);

    //  Stops early when no egg within the longest wait can be the wanted one.
    void check_wish() const;

private:
    enum class Answer{
        EGG,
        NO_EGG,
        SILENT,
    };

    static RngFilters wanted_of(const EggRng& program){
        RngFilters ret = program.WANTED.filters();
        ret.ability = program.ABILITY;
        return ret;
    }

    //  In front of the man. After EGG the question is still open.
    Answer ask();
    void refuse();
    //  Pairs of steps, away from the man and back. False: somebody called, and steps were lost.
    bool walk(int pairs);
    void end_call();
    void save();

    void reset_model();
    double moment_ms(double picture) const{ return std::round(m_session.to_ms(picture)); }
    void silent();
    void add_error(const std::string& text);

    //  After the egg is in the party. False: nothing hatched.
    bool hatch();

    bool good_pid(uint32_t pid) const;
    //  The part of the ways in which the IVs can be made that fits what was read, and the part that is also good.
    struct PickupFit{
        double fits = 0;
        double good = 0;
    };
    PickupFit fit_pickup(int64_t advance, const IvRanges& seen) const;
    std::optional<PickupEgg> choose_pickup(uint32_t first_advance) const;

private:
    SingleSwitchProgramEnvironment& m_env;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    EggRng_Descriptor::Stats& m_stats;

    const std::string m_species;
    const int16_t m_threshold;
    const std::optional<bool> m_species_bit;
    const EggParents m_parents;
    const RngFilters m_wanted;
    const uint32_t m_max_advance;

    RngSession m_session;
    EggRow::Step m_step = EggRow::Step::BACK;
    std::optional<EggStepModel> m_model;
    int m_errors = 0;
};


////////////////////////////////////////////////////////////////////////////////
//  Talking and walking, by looking.

EggRng::Hunt::Answer EggRng::Hunt::ask(){
    SelectionDialogDetector question(COLOR_RED);
    DialogDetector text(COLOR_GREEN);
    pbf_press_button(m_context, BUTTON_A, 100ms, 1400ms);
    bool answered = false;
    //  B turns the pages, and never starts a new talk.
    for (int page = 0; page < 14; page++){
        bool shown = false;
        for (int look = 0; look < 3 && !shown; look++){
            m_context.wait_for_all_requests();
            const VideoSnapshot screen = m_console.video().snapshot();
            if (screen && question.detect(screen)){
                return Answer::EGG;
            }
            shown = screen && text.detect(screen);
            if (!shown){
                m_context.wait_for(250ms);
            }
        }
        if (!shown){
            return answered ? Answer::NO_EGG : Answer::SILENT;
        }
        answered = true;
        pbf_press_button(m_context, BUTTON_B, 100ms, 1400ms);
    }
    return Answer::SILENT;
}

void EggRng::Hunt::refuse(){
    //  "You do want it, yes?" No. "You do want this, yes?" No. "Well then, I'll keep it."
    pbf_press_button(m_context, BUTTON_B, 100ms, 1900ms);
    pbf_press_button(m_context, BUTTON_B, 100ms, 1900ms);
    pbf_press_button(m_context, BUTTON_B, 100ms, 900ms);
    pbf_press_button(m_context, BUTTON_B, 100ms, 900ms);
    m_context.wait_for_all_requests();
}

bool EggRng::Hunt::walk(int pairs){
    PokenavDialogWatcher call(COLOR_RED);
    m_context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [pairs](ProControllerContext& context){
            for (int c = 0; c < pairs; c++){
                pbf_press_dpad(context, DPAD_DOWN, Milliseconds(STEP_HOLD_MS), 310ms);
                pbf_press_dpad(context, DPAD_UP, Milliseconds(STEP_HOLD_MS), 310ms);
            }
        },
        {call}
    );
    m_context.wait_for_all_requests();
    if (ret < 0){
        return true;
    }
    m_console.log("Somebody calls. Some steps may be lost, so the count starts again.", COLOR_ORANGE);
    end_call();
    return false;
}
void EggRng::Hunt::end_call(){
    pbf_mash_button(m_context, BUTTON_B, 12000ms);
    //  Back in front of him, wherever it stopped.
    pbf_press_dpad(m_context, DPAD_UP, 700ms, 500ms);
    m_context.wait_for_all_requests();
}

void EggRng::Hunt::save(){
    m_console.log("Saving the game, one or two steps before the egg.", COLOR_BLUE);
    if (!m_session.open_start_menu(StartMenuSlot::SAVE)){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT, "The line SAVE of the START menu was not found. Nothing is saved.", m_console
        );
    }
    pbf_press_button(m_context, BUTTON_A, 100ms, 900ms);
    SelectionDialogDetector question(COLOR_RED);
    DialogDetector text(COLOR_GREEN);
    int yes = 0;
    int quiet = 0;
    int not_yes = 0;
    const WallClock deadline = current_time() + std::chrono::seconds(40);
    while (current_time() < deadline){
        m_context.wait_for_all_requests();
        const VideoSnapshot screen = m_console.video().snapshot();
        if (screen && question.detect(screen)){
            m_context.wait_for(300ms);
            const VideoSnapshot still = m_console.video().snapshot();
            if (!still || !ConfirmSlotDetector(COLOR_RED, ConfirmSlot::YES).detect(still)){
                //  The game proposes NO when the save belongs to another player. Not after one look: the menu can also be
                //  on its way in or out.
                if (++not_yes >= 5){
                    throw UserSetupError(
                        m_console, "The game does not propose to save over the old save. Nothing is saved: look at the screen."
                    );
                }
                continue;
            }
            pbf_press_button(m_context, BUTTON_A, 100ms, 900ms);
            yes++;
            quiet = 0;
            not_yes = 0;
            continue;
        }
        quiet = screen && !text.detect(screen) ? quiet + 1 : 0;
        if (yes > 0 && quiet >= 6){
            m_console.log("Saved.", COLOR_BLUE);
            return;
        }
        m_context.wait_for(300ms);
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT, "The game was not seen to finish saving.", m_console
    );
}

void EggRng::Hunt::silent(){
    throw UserSetupError(
        m_console,
        "The Day-Care Man does not answer. Stand right below him on Route 117 and look at him."
    );
}


void EggRng::Hunt::prepare(){
    const int ROUNDS = 40;
    const int PAIRS = 128;      //  256 steps.
    const int BLOCK = 8;

    switch (ask()){
    case Answer::EGG:
        throw UserSetupError(
            m_console, "An egg is waiting already. Take it or refuse it, take it out of the party, and start again."
        );
    case Answer::SILENT:
        silent();
        break;
    case Answer::NO_EGG:
        break;
    }

    auto egg_after = [&](int pairs, bool& call){
        call = !walk(pairs);
        Answer answer = ask();
        if (answer == Answer::SILENT && !call){
            m_console.log("The Day-Care Man does not answer. Perhaps somebody called: trying once more.", COLOR_ORANGE);
            end_call();
            call = true;
            answer = ask();
        }
        if (answer == Answer::SILENT){
            silent();
        }
        if (answer == Answer::EGG){
            refuse();
        }
        return answer == Answer::EGG;
    };

    bool block_known = false;
    for (int round = 1; round <= ROUNDS;){
        bool call = false;
        if (!block_known){
            m_console.log("Round " + std::to_string(round) + ": 256 steps, and asking for an egg after every 16.");
            for (int c = 0; c < PAIRS / BLOCK && !block_known; c++){
                block_known = egg_after(BLOCK, call);
            }
            if (block_known){
                m_console.log("An egg came within the last 16 steps.", COLOR_BLUE);
            }
            round++;
            continue;
        }

        m_console.log("Round " + std::to_string(round) + ": to the same 16 steps, and asking after every second one.");
        round++;
        block_known = walk(PAIRS - BLOCK);
        bool found = false;
        for (int c = 0; c < BLOCK && block_known && !found; c++){
            found = egg_after(1, call);
            block_known = !call;
        }
        if (!found || !block_known){
            continue;
        }

        m_console.log("An egg came within the last two steps. The next time is 256 steps from here.", COLOR_BLUE);
        if (walk(PAIRS - 1)){
            save();
            return;
        }
        block_known = false;
    }
    throw UserSetupError(
        m_console,
        "The step that makes an egg was not found in " + std::to_string(ROUNDS) + " rounds of 256 steps. "
        "Can these two have an egg, and is the Parent Compatibility right?"
    );
}



////////////////////////////////////////////////////////////////////////////////
//  Learning when to press.

void EggRng::Hunt::reset_model(){
    EggStepModel::Settings settings;
    settings.compatibility = m_parents.compatibility;
    settings.gender_threshold = m_threshold;
    //  A step takes 16 pictures, and the Pokedex and the people on the map take some numbers.
    settings.offset = m_session.first_offset(22);
    settings.offset_uncertainty = 20;
    settings.calibration = 26;
    settings.calibration_uncertainty = 15;
    settings.difference_uncertainty = 12;
    m_model.emplace(settings);
}

void EggRng::Hunt::add_error(const std::string& text){
    m_console.log(text, COLOR_RED);
    m_stats.errors++;
    m_env.update_stats();
    if (++m_errors >= 4){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, text + " That is four times in a row.", m_console);
    }
}

void EggRng::Hunt::learn_step(){
    const int MOST_TRIES = 60;
    m_session.check_start();
    const EggRow rows(m_session.pictures_per_second(), m_session.to_pictures(m_session.field_ms()));
    const double first = std::ceil(rows.first_step());
    reset_model();

    bool switched = false;
    int tries = 0;
    int eggs = 0;
    m_console.log("Learning the moment of the step: egg or no egg.", COLOR_BLUE);
    while (!m_model->step_known()){
        const double picture = m_model->next_question(first, first + 300);
        const double press_ms = moment_ms(picture);
        TimedPresses row = m_session.start_row();
        rows.add_step(row, m_step, m_session.to_pictures(press_ms));
        row.run(m_context, press_ms + 700);
        m_stats.resets++;
        m_env.update_stats();
        if (m_step == EggRow::Step::AWAY){
            pbf_press_dpad(m_context, DPAD_UP, Milliseconds(STEP_HOLD_MS), 410ms);
        }

        const Answer answer = ask();
        if (answer == Answer::SILENT){
            add_error("The Day-Care Man does not answer after the reset. Is the game saved right below him?");
            continue;
        }
        m_errors = 0;
        tries++;
        eggs += answer == Answer::EGG ? 1 : 0;
        m_model->add(m_session.to_pictures(press_ms), EggLook{answer == Answer::EGG});
        m_console.log(
            "Try " + std::to_string(tries) + ", picture " + std::to_string(static_cast<int>(picture)) + ": " +
            (answer == Answer::EGG ? "an egg" : "no egg") + ". Offset now " + std::to_string(static_cast<int>(std::lround(m_model->offset()))) +
            " (" + percent(m_model->offset_confidence()) + " sure)."
        );

        if (m_model->step_is_wrong()){
            if (switched){
                throw UserSetupError(
                    m_console,
                    "The moment of the step makes no difference for the egg, so the game is not saved at the right step. "
                    "Start at the beginning, and check the Parent Compatibility."
                );
            }
            m_console.log("The moment of this step does not matter: the game rolls on the step before it. Taking that one.", COLOR_BLUE);
            m_step = m_step == EggRow::Step::BACK ? EggRow::Step::AWAY : EggRow::Step::BACK;
            switched = true;
            tries = 0;
            eggs = 0;
            reset_model();
        }
        if (tries >= MOST_TRIES){
            throw UserSetupError(
                m_console,
                "The timing is not clear after " + std::to_string(MOST_TRIES) + " tries, " + std::to_string(eggs) +
                " of them with an egg. Is the Parent Compatibility right?"
            );
        }
    }
}



////////////////////////////////////////////////////////////////////////////////
//  Hatching.

bool EggRng::Hunt::good_pid(uint32_t pid) const{
    RngFilters wanted = m_wanted;
    wanted.min_ivs = AdvIVs{};
    return has_species_bit(pid, m_species_bit) && passes(egg_result(pid, AdvIVs{}), wanted, m_threshold);
}
EggRng::Hunt::PickupFit EggRng::Hunt::fit_pickup(int64_t advance, const IvRanges& seen) const{
    PickupFit ret;
    if (advance <= 0){
        return ret;
    }
    RngFilters ivs_only;
    ivs_only.min_ivs = m_wanted.min_ivs;
    for (EggMethod method : EGG_METHODS){
        const AdvIVs ivs = egg_ivs(RseGame::EMERALD, EMERALD_SEED, static_cast<uint32_t>(advance), method, m_parents);
        if (!in_ranges(ivs, seen)){
            continue;
        }
        ret.fits += egg_method_share(method);
        ret.good += passes(egg_result(0, ivs), ivs_only, m_threshold) ? egg_method_share(method) : 0;
    }
    return ret;
}

std::optional<PickupEgg> EggRng::Hunt::choose_pickup(uint32_t first_advance) const{
    //  A short wait is worth more than a few points more: half a minute when no IVs were asked for.
    if (iv_total(m_wanted.min_ivs) == 0){
        const std::vector<PickupEgg> eggs = search_pickup(m_wanted.min_ivs, m_parents, first_advance, first_advance + 1800, 1);
        return eggs.empty() ? std::optional<PickupEgg>() : eggs[0];
    }
    std::optional<PickupEgg> ret;
    for (uint32_t last = first_advance + 3600;; last += 5 * (last - first_advance)){
        const bool all = last >= m_max_advance;
        const std::vector<PickupEgg> eggs = search_pickup(
            m_wanted.min_ivs, m_parents, first_advance, all ? std::max(m_max_advance, first_advance) : last, 1
        );
        if (!eggs.empty()){
            ret = eggs[0];
        }
        if (all || (ret && ret->chance > 0.99)){
            return ret;
        }
    }
}

void EggRng::Hunt::check_wish() const{
    //  The calibration is not known yet: any that can come.
    const uint32_t first = 1500;
    bool held = false;
    for (int calibration = 16; calibration <= 45 && !held; calibration++){
        held = !search_held(
            m_wanted, m_threshold, m_parents.compatibility, calibration, 0, 0, first, std::max(m_max_advance, first), 1,
            m_species_bit
        ).empty();
    }
    if (!held){
        throw UserSetupError(
            m_console, "No egg within the longest wait has the nature, gender, ability and shine you asked for. Allow a longer wait, or ask for less."
        );
    }
    if (!choose_pickup(first)){
        throw UserSetupError(
            m_console,
            "These parents give no egg with those IVs within the longest wait. Allow a longer wait, ask for lower IVs, or take parents with higher ones."
        );
    }
}


bool EggRng::Hunt::hatch(){
    //  At most 40 times 256 steps, and one more round. Five steps in each direction.
    const int LEGS = 41 * 256 / 5 + 40;
    BlackScreenWatcher black(COLOR_RED);
    m_context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [](ProControllerContext& context){
            for (int c = 0; c < LEGS; c++){
                //  A new press of B each time: it closes "Huh?" and a call.
                pbf_controller_state(context, BUTTON_B, c % 2 == 0 ? DPAD_DOWN : DPAD_UP, {0, 0}, {0, 0}, 950ms);
                pbf_wait(context, 50ms);
            }
        },
        {black}
    );
    m_context.wait_for_all_requests();
    if (ret < 0){
        return false;
    }
    m_console.log("It hatches.");
    pbf_mash_button(m_context, BUTTON_B, 25000ms);
    m_context.wait_for_all_requests();
    return true;
}


bool EggRng::Hunt::hatch_until_found(EggRng& program){
    const EggRow rows(m_session.pictures_per_second(), m_session.to_pictures(m_session.field_ms()));
    const double first = std::ceil(rows.first_step());

    //  The same clock as the step. Between the two there is a step less.
    OffsetEstimator::Settings settings;
    settings.guess = m_model->offset() - 14;
    settings.uncertainty = 12;
    settings.range = 120;
    OffsetEstimator pickup(settings);

    const int MOST_MISSES = 25;
    int not_shiny = 0;
    int missed = 0;
    for (uint32_t eggs = 0; program.MAX_EGGS == 0 || eggs < program.MAX_EGGS;){
        //  The step.
        const bool known = m_model->calibration_confidence() >= 0.85;
        double step = 0;
        if (known){
            const uint32_t earliest = static_cast<uint32_t>(std::max(first + m_model->offset() + 3, 1.0));
            const std::vector<HeldEgg> targets = search_held(
                m_wanted, m_threshold, m_parents.compatibility, m_model->calibration(), 0, 0, earliest, std::max(m_max_advance, earliest), 1,
                m_species_bit
            );
            if (targets.empty()){
                throw UserSetupError(
                    m_console,
                    "Now that the calibration is known (" + std::to_string(m_model->calibration()) + "): no egg within the longest wait "
                    "is the one you asked for. Allow a longer wait, or ask for less."
                );
            }
            step = m_model->press_for(targets[0].advance);
            m_console.log(
                "Going for the step at advance " + std::to_string(targets[0].advance) + ", calibration " +
                std::to_string(targets[0].calibration) + ": " + egg_text(targets[0].pid, m_threshold, m_wanted) + ".", COLOR_BLUE
            );
        }else{
            step = m_model->best_egg(first, first + 600);
            m_console.log("Taking an egg to learn the calibration.", COLOR_BLUE);
        }
        const double step_ms = moment_ms(step);
        step = m_session.to_pictures(step_ms);

        //  The pickup.
        const double first_pickup = std::ceil(rows.first_pickup(step));
        const uint32_t earliest = static_cast<uint32_t>(std::max(first_pickup + pickup.offset() + 5, 1.0));
        const std::optional<PickupEgg> target = choose_pickup(earliest);
        if (!target){
            throw UserSetupError(
                m_console,
                "These parents give no egg with those IVs within the longest wait. Allow a longer wait, ask for lower IVs, or take parents with higher ones."
            );
        }
        const double end_ms = moment_ms(std::max(pickup.press_for(target->advance), first_pickup));
        const double end = m_session.to_pictures(end_ms);
        m_console.log(
            "Going for the egg at advance " + std::to_string(target->advance) + ": IVs " + ivs_text(target->ivs[0]) +
            " with the usual method (HP/Attack/Defense/Sp. Atk/Sp. Def/Speed)."
        );

        TimedPresses row = m_session.start_row();
        rows.add_step(row, m_step, step);
        rows.add_pickup(row, m_step, step, end);
        m_context.wait_for_all_requests();
        const WallClock start = current_time();
        auto at = [&](double picture){
            return start + Milliseconds(static_cast<int64_t>(m_session.to_ms(picture)));
        };
        //  A capture card shows it a little later.
        NoEggWatcher no_egg(at(rows.question_from(end)), at(rows.question_until(end)) + 600ms);
        const int ret = run_until<ProControllerContext>(
            m_console, m_context,
            [&](ProControllerContext& context){
                row.run(context, end_ms + 1500);
                context.wait_for_all_requests();
            },
            {no_egg}
        );
        m_context.wait_for_all_requests();
        m_stats.resets++;
        m_env.update_stats();
        if (ret >= 0){
            m_console.log("No egg this time.");
            m_model->add(step, EggLook{false});
            if (++missed >= MOST_MISSES){
                throw UserSetupError(
                    m_console,
                    "No egg came in " + std::to_string(MOST_MISSES) + " tries in a row. "
                    "Start at the beginning, and check the Parent Compatibility."
                );
            }
            continue;
        }

        const VideoSnapshot after = m_console.video().snapshot();
        if (after && DialogDetector(COLOR_RED).detect(after)){
            add_error("The Day-Care Man still talks when the egg should be in the party. Is the text speed on Fast?");
            continue;
        }
        std::optional<SummaryReading> reading;
        if (hatch()){
            bool opened = false;
            for (int tries = 0; tries < 3 && !reading; tries++){
                if (m_session.open_newest_summary()){
                    opened = true;
                    reading = m_session.read_summary();
                }
            }
            if (opened && !reading){
                //  It can be the one, or a shiny: not to be reset away.
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "The summary of what hatched could not be read. The game was not reset: look yourself whether it is the one you want.",
                    m_console
                );
            }
        }
        if (!reading){
            add_error("The egg did not hatch, or what hatched was not read. Is there a free place in the party?");
            continue;
        }
        if (reading->level != 5){
            throw UserSetupError(
                m_console,
                "The last Pokemon of the party has level " + std::to_string(reading->level) + ", not 5. Is there a free place in the party?"
            );
        }
        m_errors = 0;
        missed = 0;
        eggs++;
        m_stats.eggs++;
        m_env.update_stats();
        m_console.log("Hatched: " + describe_reading(*reading) + ".", COLOR_BLUE);

        //  What it teaches.
        //  A Volbeat instead of an Illumise has a gender that Illumise never has: that says nothing about the PID. (The
        //  summary shows no gender for a Nidoran.)
        const EggLook look{true, reading->nature, m_species_bit ? AdvGender::Any : reading->gender};
        const bool other_species = m_species_bit && reading->gender != AdvGender::Any
            && reading->gender != (*m_species_bit ? AdvGender::Male : AdvGender::Female);
        m_model->add(step, look);
        m_console.log(
            "The step: offset " + std::to_string(static_cast<int>(std::lround(m_model->offset()))) + " (" + percent(m_model->offset_confidence()) +
            " sure), calibration " + std::to_string(m_model->calibration()) + " (" + percent(m_model->calibration_confidence()) + " sure)."
        );
        const AdvRngFilters seen = reading_to_filters(*reading, m_species);
        const OffsetEstimator::Fit fit = [&](int64_t advance){
            return fit_pickup(advance, seen.ivs).fits;
        };
        learn_from_try(m_console, pickup, end, target->advance, fit);

        //  Whether this is the one.
        const double pid_share = m_model->share(step, look, [&](uint32_t pid){ return good_pid(pid); });
        const double ivs_share = iv_total(m_wanted.min_ivs) == 0 ? 1 : pickup.likely_share(end, fit, [&](int64_t advance){
            const PickupFit x = fit_pickup(advance, seen.ivs);
            return x.fits > 0 ? x.good / x.fits : 0;
        });
        const bool found = pid_share * ivs_share >= 0.7 && !other_species && (!m_wanted.shiny || reading->shiny);
        m_console.log(
            "The chance that this is what you asked for: " + percent(pid_share) + " for the nature, gender, ability and shine, " +
            percent(ivs_share) + " for the IVs."
        );
        if (m_wanted.shiny && !reading->shiny && pid_share >= 0.8 && ++not_shiny >= 2){
            throw UserSetupError(
                m_console, "The target was hit twice and it is not shiny. The Trainer ID or the Secret ID that the program was given is not right."
            );
        }
        if (found || reading->shiny){
            m_stats.found++;
            m_env.update_stats();
            const std::string text =
                found ? "The egg you asked for. Its IVs are not certain: look at them before you save." :
                "Not the egg you asked for, but it is shiny.";
            m_console.log(text, COLOR_BLUE);
            send_program_notification(
                m_env, program.NOTIFICATION_FOUND, COLOR_YELLOW, text,
                {{"Read:", describe_reading(*reading)}}, "", reading->screen, true
            );
            return true;
        }
        send_program_status_notification(m_env, program.NOTIFICATION_STATUS_UPDATE);
    }
    return false;
}



void EggRng::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    StartProgramChecks::check_performance_class_wired_or_wireless(context);

    Hunt hunt(*this, env, context);
    hunt.check_wish();
    if (START_AT == StartAt::PREPARE){
        hunt.prepare();
    }
    hunt.learn_step();
    if (hunt.hatch_until_found(*this)){
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
        return;
    }
    env.log("The most eggs are used up.", COLOR_RED);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, "The egg did not come in the number of eggs you gave.");
}



}
}
}
