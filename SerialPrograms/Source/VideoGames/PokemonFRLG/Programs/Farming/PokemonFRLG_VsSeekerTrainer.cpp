/*  VS Seeker Trainer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  What it decides is in PokemonFRLG_VsSeekerSession.h. This file is the
 *  program's page, and the session's hands and eyes in the game: all of them
 *  the AutoStory's (its walks, battles, nurse, bag and summary).
 *
 *  Unlike in the AutoStory, nothing is loaded again and retried here: an error
 *  stops the program where it is.
 *
 */

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryDex.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_VsSeekerSession.h"
#include "PokemonFRLG_VsSeekerTrainer.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;


VsSeekerTrainer_Descriptor::VsSeekerTrainer_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:VsSeekerTrainer",
        Pokemon::STRING_POKEMON + " FRLG", "VS Seeker Trainer",
        "",
        "Battle the same trainers again and again with the VS Seeker, for money and levels.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Multi-line OCR (battle text).
            "PaddleOCRDetection",
        }
    )
{}

struct VsSeekerTrainer_Descriptor::Stats : public StatsTracker{
    Stats()
        : wins(m_stats["Battles Won"])
        , money(m_stats["Prize Money"])
        , level_ups(m_stats["Level-ups"])
        , trips(m_stats["Trips"])
        , losses(m_stats["Losses"])
        , shinies(m_stats["Shinies"])
    {
        m_display_order.emplace_back("Battles Won");
        m_display_order.emplace_back("Prize Money");
        m_display_order.emplace_back("Level-ups");
        m_display_order.emplace_back("Trips", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Losses", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Shinies", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& wins;
    std::atomic<uint64_t>& money;
    std::atomic<uint64_t>& level_ups;
    std::atomic<uint64_t>& trips;
    std::atomic<uint64_t>& losses;
    std::atomic<uint64_t>& shinies;
};

std::unique_ptr<StatsTracker> VsSeekerTrainer_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


namespace{

DpadPosition direction_of(VsSeekerTrainer::Direction direction){
    switch (direction){
    case VsSeekerTrainer::Direction::UP:    return DPAD_UP;
    case VsSeekerTrainer::Direction::DOWN:  return DPAD_DOWN;
    case VsSeekerTrainer::Direction::LEFT:  return DPAD_LEFT;
    case VsSeekerTrainer::Direction::RIGHT: return DPAD_RIGHT;
    }
    return DPAD_NONE;
}


//  The session in the game.
class VsSeekerGame : public VsSeekerIO{
public:
    //  "line": beside a trainer, without a nurse. Null: "round", from a nurse.
    VsSeekerGame(
        StoryRuntime& rt, VsSeekerTally& tally, const StoryScript& script,
        const VsSeekerRound& round, const VsSeekerLine* line,
        std::function<void()> on_numbers, std::function<void()> on_trip, std::function<bool()> stop
    )
        : m_rt(rt)
        , m_tally(tally)
        , m_script(line == nullptr ? script : line->script())
        , m_round(round)
        , m_line(line)
        , m_rematch(line == nullptr ? *round.rematch : line->rematch())
        , m_on_numbers(std::move(on_numbers))
        , m_on_trip(std::move(on_trip))
        , m_stop(std::move(stop))
    {
        if (line == nullptr){
            m_prizes = vs_seeker_route13_prizes();
        }
        m_rt.on_battle = [this]{ battle_over(); };
    }
    ~VsSeekerGame(){
        m_rt.on_battle = nullptr;
    }

    virtual void begin() override{
        if (m_line != nullptr){
            if (!story_take_picture(m_rt, m_home)){
                fail("No picture of the game to start with.");
            }
            return;
        }
        for (int look = 0; !at_a_nurse(); look++){
            if (look >= 2){
                throw UserSetupError(
                    m_rt.console,
                    "The player does not stand in front of a nurse. Start in the Pokemon Center of Fuchsia City, "
                    "in front of the nurse, facing her."
                );
            }
            pbf_wait(m_rt.context, 1000ms);
            m_rt.context.wait_for_all_requests();
        }
        //  A heal first: from here on a loss brings the player back to this
        //  nurse.
        m_rt.facing = DPAD_UP;
        guarded([&]{ story_heal(m_rt, m_round.heal->label, true); });
    }

    virtual bool has_vs_seeker() override{
        bool found = false;
        guarded([&]{
            found = story_bag_has(
                m_rt, 1, -1, "indicates trainers|want to battle|battery charges|while traveling", "VS SEEKER"
            );
        });
        return found;
    }

    virtual int read_level() override{
        //  Not again while nobody grew. (A "grew to" may be missed: with a level
        //  as the goal it looks after every trip.)
        if (m_level > 0 && !m_rt.memory.level_up_seen && !m_tally.level_wanted()){
            return m_level;
        }
        guarded([&]{
            std::string species;
            const int level = story_read_slot(m_rt, 1, &species);
            if (level <= 0){
                return;
            }
            m_level = level;
            m_rt.memory.level_up_seen = false;
            m_rt.battle.lead_level = level;
            for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
                if (species == info.slug){
                    m_rt.battle.lead_species = &info;
                    m_rt.battle.lead_type1 = m_rt.lead_type1 = info.type1;
                    m_rt.battle.lead_type2 = m_rt.lead_type2 = info.type2;
                    break;
                }
            }
        });
        return m_level;
    }

    virtual void go_to_trainers() override{
        if (m_line != nullptr){
            return;
        }
        guarded([&]{
            for (size_t c = 0; c < m_round.there.size(); c++){
                if (c == 1){
                    //  Out of the door. Every Pokemon Center looks the same
                    //  inside: only here it shows that this is Fuchsia City.
                    check_place(m_script.leg(m_round.there[c]->leg), !m_town_known);
                    m_town_known = true;
                }
                walk(m_round.there[c]->leg);
            }
        });
    }

    virtual VsSeekerVisit battles(int wanted) override{
        StoryStep step = m_rematch;
        step.p0 = wanted;
        //  (Minutes. A round with a battle or two takes some 3 of them.)
        step.p1 = std::max<int>(60, 6 * wanted);
        m_worn_out = false;
        const uint64_t before = m_tally.wins();
        if (m_line == nullptr){
            const std::vector<int32_t> legs = m_script.leg_list(step.legs_a);
            if (!legs.empty()){
                guarded([&]{ check_place(m_script.leg(legs[0]), false); });
            }
        }
        m_with_trainers = true;
        for (int tries = 0;; tries++){
            try{
                guarded([&]{ story_rematch(m_rt, m_script, step); });
                break;
            }catch (OperationFailedException& e){
                if (!vs_seeker_try_again(e.message(), tries) || m_stop()){
                    throw;
                }
                m_rt.console.log(
                    "No trainer wanted a battle in three rounds. That is bad luck now and then: once more.",
                    COLOR_ORANGE
                );
            }
        }
        m_with_trainers = false;
        const bool worn_out = m_worn_out || m_rt.lead_fainted;
        if (m_line != nullptr){
            if (!worn_out){
                //  (It was only set to get out of the step.)
                story_flee_over(m_rt);
            }
            back_home();
        }
        if (m_rt.no_vs_seeker){
            return VsSeekerVisit::NO_VS_SEEKER;
        }
        if (worn_out){
            return VsSeekerVisit::WORN_OUT;
        }
        if (m_tally.wins() - before >= (uint64_t)wanted || m_tally.enough() || m_stop()){
            return VsSeekerVisit::DONE;
        }
        return VsSeekerVisit::NO_BATTLES;
    }

    virtual void go_to_nurse() override{
        if (m_line != nullptr){
            return;
        }
        guarded([&]{
            for (const StoryStep* step : m_round.back){
                switch (step->type){
                case StepType::WALK:
                    walk(step->leg);
                    break;
                case StepType::TALK_YES:
                    cut_tree(step->label);
                    story_cutscene(m_rt, 0ms, 60s, false, step->label);
                    break;
                case StepType::WAIT:
                    pbf_wait(m_rt.context, Milliseconds(step->p0));
                    m_rt.context.wait_for_all_requests();
                    break;
                default:
                    fail("A step that this program does not know: " + std::string(step->label));
                }
            }
            story_heal(m_rt, m_round.heal->label, true);
        });
    }

    virtual void trip_done() override{
        m_on_numbers();
        m_on_trip();
    }
    virtual bool stop_wanted() override{
        return m_stop();
    }

private:
    [[noreturn]] void fail(const std::string& message){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT, "VS Seeker Trainer: " + message, m_rt.console
        );
    }

    //  A loss comes out of the AutoStory's functions as an error, after they
    //  noted it.
    void guarded(const std::function<void()>& action){
        m_rt.whited_out = false;
        m_rt.poisoned_out = false;
        try{
            action();
        }catch (OperationFailedException&){
            if (m_rt.whited_out){
                //  (Poison on the way: not the battle with the trainer.)
                throw VsSeekerLost{m_last_wild || m_rt.poisoned_out};
            }
            throw;
        }
    }

    void cut_tree(const char* label){
        try{
            story_talk_answer(m_rt, true, label);
        }catch (OperationFailedException& e){
            fail(
                "The tree on the way back was not cut. Does a Pokemon of the party know Cut, and do you have the "
                "Cascade Badge? (" + e.message() + ")"
            );
        }
    }

    void walk(int32_t leg){
        m_rt.walking_leg = leg;
        walk_leg(m_rt, m_script, leg);
        m_rt.walking_leg = -1;
        m_rt.walks_done++;
    }

    bool at_a_nurse(){
        AutoStoryScroll::Screen screen;
        if (!story_take_picture(m_rt, screen)){
            return false;
        }
        AutoStoryPlace::Place place;
        const AutoStoryPlace::Nurse nurse = AutoStoryPlace::nurse_after_loss(screen, &place);
        m_rt.console.log("In front of a nurse? " + place.summary());
        return nurse == AutoStoryPlace::Nurse::POKEMON_CENTER;
    }

    //  Does the player stand where this walk starts? "sure": a picture that does
    //  not tell is not enough. (Else the walks and the VS SEEKER notice later.)
    void check_place(const StoryLeg& leg, bool sure){
        if (leg.start_map >= m_script.map_name_count){
            return;
        }
        const std::string map = m_script.map_names[leg.start_map];
        const std::string where = m_script.leg_start(leg);
        //  (The map's name shows for some seconds after a door.)
        for (int look = 0; look < 4; look++){
            if (look > 0){
                pbf_wait(m_rt.context, 1500ms);
                m_rt.context.wait_for_all_requests();
            }
            AutoStoryScroll::Screen screen;
            if (!story_take_picture(m_rt, screen)){
                continue;
            }
            const AutoStoryPlace::Place place = AutoStoryPlace::find_place(screen, map, leg.start_x, leg.start_y);
            m_rt.console.log("Is this " + where + "? " + place.summary());
            if (place.clear && place.x == 0 && place.y == 0){
                return;
            }
            sure |= place.clear;    //  Somewhere else, and that is sure.
        }
        if (sure){
            fail("The place is not recognized: the player should stand at " + where + ".");
        }
        m_rt.console.log("The picture does not tell whether this is " + where + ". Going on.", COLOR_ORANGE);
    }

    //  Beside the trainer: still on the tile where the program started?
    void back_home(){
        int x = 0;
        int y = 0;
        AutoStoryScroll::Screen now;
        if (!story_offset_from(m_rt, m_home, "beside the trainer", x, y, now)){
            m_rt.console.log("The picture does not tell whether the player still stands beside the trainer.", COLOR_ORANGE);
            return;
        }
        if (x == 0 && y == 0){
            return;
        }
        guarded([&]{
            if (!story_back_to_spot(m_rt, m_home, trainer_side(), "beside the trainer")){
                fail("The player is not beside the trainer any more, and did not get back there.");
            }
        });
    }
    DpadPosition trainer_side() const{
        return m_script.leg(0).face;
    }

    //  After each battle, before the AutoStory looks at how it ended.
    void battle_over(){
        const bool trainer = m_rt.trainer_battles > m_trainer_battles;
        m_trainer_battles = m_rt.trainer_battles;
        //  (A trainer on the way does not count.)
        m_last_wild = !trainer || !m_with_trainers;
        if (!m_last_wild){
            m_tally.battle(m_rt.memory.last_texts, m_prizes);
        }
        m_tally.look_for_level(m_rt.memory.last_texts);
        m_on_numbers();
        if (!m_with_trainers){
            return;
        }
        const bool worn_out = vs_seeker_worn_out(m_rt.memory.player_hp, low_on_damage_pp(m_rt.memory));
        if (worn_out || m_tally.enough() || m_stop()){
            //  story_rematch() ends for it, at the first trainer's side.
            m_worn_out |= worn_out;
            m_rt.flee_until_heal = true;
            m_rt.sparing_hp = false;
            m_rt.console.log(
                worn_out ? "Low on HP or PP: no more battles before a heal." : "Enough battles here.",
                COLOR_BLUE
            );
        }
    }

private:
    StoryRuntime& m_rt;
    VsSeekerTally& m_tally;
    const StoryScript& m_script;
    const VsSeekerRound& m_round;
    const VsSeekerLine* m_line;
    const StoryStep m_rematch;
    std::vector<int> m_prizes;
    const std::function<void()> m_on_numbers;
    const std::function<void()> m_on_trip;
    const std::function<bool()> m_stop;

    AutoStoryScroll::Screen m_home;
    int m_level = -1;
    bool m_town_known = false;
    uint64_t m_trainer_battles = 0;
    bool m_with_trainers = false;
    bool m_worn_out = false;
    bool m_last_wild = true;
};

}   //  namespace



VsSeekerTrainer::VsSeekerTrainer()
    : SETUP_TEXT(
        "<b>Experimental: not tried on a Switch yet.</b> Watch the first runs, and save the game by hand before "
        "you start.<br>"
        "<b>Setup:</b> the game in English. In its options: Text Speed Fast, Battle Scene Off, Battle Style Set, "
        "Button Mode not L=A. The VS Seeker in the Key Items pocket (registered or not). The woman left of the "
        "nurse in the Pokemon Center of Vermilion City gives it.<br>"
        "<b>The team:</b> the first Pokemon of the party fights. It uses no items and learns no new moves. The "
        "program runs from wild Pokemon.<br>"
        "<b>Route 13:</b> start in the Pokemon Center of Fuchsia City, <b>in front of the nurse, facing her</b>. "
        "Beat Sheila and Lola on Route 13 once before, and Jared, the Biker on the way. One Pokemon of the party "
        "must know Cut (with the Cascade Badge). Sheila and Lola have Pokemon up to level 29, and Sheila up to "
        "level 49 after the Elite Four.<br>"
        "<b>Beside a trainer:</b> start next to the trainer, on foot, facing them. It must be one trainer who stands still "
        "(not a pair) and whom you have beaten before, outdoors: trainers in Gyms, caves and buildings do "
        "not battle again.<br>"
        "<b>The stop button below</b> ends the run after a battle. At Route 13 the player first goes back to the "
        "nurse."
    )
    , STOP_AFTER_CURRENT("Battle")
    , PLACE(
        "<b>Place:</b><br>At Route 13 the program walks from the nurse to the trainers and back, and heals on "
        "every trip. Beside a trainer there is no nurse: it stops when the first Pokemon faints or is low on HP or PP.",
        {
            {Place::ROUTE13, "route13", "Route 13: Sheila and Lola, from the nurse of Fuchsia City"},
            {Place::HERE,    "here",    "Beside the trainer where the player stands (no nurse)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Place::ROUTE13
    )
    , BATTLES(
        "<b>Stop after battles won:</b><br>The program stops at the first of the three goals. 0: no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 100000
    )
    , MONEY(
        "<b>Stop after prize money:</b><br>What the battles of this run brought together. Sheila pays 2088 (3528 "
        "after the Elite Four), Lola 1944. 0: no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        50000, 0, 999999
    )
    , LEVEL(
        "<b>Stop at level:</b><br>The level of the first Pokemon of the party. 0: no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 100
    )
    , BATTLES_PER_TRIP(
        "<b>Route 13: battles per trip:</b><br>Then it goes back to the nurse. It goes back sooner when the first "
        "Pokemon faints or is low on HP or PP.",
        LockMode::LOCK_WHILE_RUNNING,
        12, 2, 50
    )
    , TRAINER(
        "<b>Beside a trainer: the trainer is:</b><br>Seen from the player.",
        {
            {Direction::UP,    "up",    "Above"},
            {Direction::DOWN,  "down",  "Below"},
            {Direction::LEFT,  "left",  "Left"},
            {Direction::RIGHT, "right", "Right"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Direction::UP
    )
    , LINE(
        "<b>Beside a trainer: the line goes:</b><br>The VS Seeker needs 100 steps. The player makes them back and "
        "forth along a straight line that starts where the player stands. Not toward the trainer.",
        {
            {Direction::UP,    "up",    "Up"},
            {Direction::DOWN,  "down",  "Down"},
            {Direction::LEFT,  "left",  "Left"},
            {Direction::RIGHT, "right", "Right"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Direction::RIGHT
    )
    , LINE_LENGTH(
        "<b>Beside a trainer: tiles in the line:</b><br>The player's tile included. All of them free to walk on, "
        "without ledges, and not in sight of a trainer you have not beaten yet.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 2, 12
    )
    , CATCH_SHINIES(
        "<b>Catch shiny Pokemon:</b><br>When a wild Pokemon on the way is shiny (its shiny sound plays), throw the "
        "best ball in the bag at it, never the Master Ball. If that does not catch it, the program stops in the "
        "battle and sends a message. Off: shiny Pokemon are not noticed, and the program runs from them. "
        "<b>Needs the game's sound.</b>",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , SAVE(
        "<b>Save the game:</b><br>Route 13: after every heal at the nurse, also at the start. Beside a trainer: "
        "once, when the program stops. Never after a loss.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , FAST_BATTLES(
        "<b>Faster battles (experimental):</b><br>Notice the end of a battle by the screen fading to black, "
        "instead of waiting 6 seconds for nothing of a battle to show any more: about 5 seconds less per "
        "battle. See the same option of the Auto Story. Off: the battles end as in the Auto Story's test runs.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , RUNNING(
        "<b>Run (experimental):</b><br>Hold B on the walks, twice as fast. Needs the Running Shoes.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , OVERLAY_NOTES(
        "<b>Progress on the video:</b><br>Show each battle's result and HP, the level, heals and saves in "
        "the log on the video (turn on \"Log\" above the video).",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_SHINY,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_OPTION(STOP_AFTER_CURRENT);
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(BATTLES);
    PA_ADD_OPTION(MONEY);
    PA_ADD_OPTION(LEVEL);
    PA_ADD_OPTION(BATTLES_PER_TRIP);
    PA_ADD_OPTION(TRAINER);
    PA_ADD_OPTION(LINE);
    PA_ADD_OPTION(LINE_LENGTH);
    PA_ADD_OPTION(CATCH_SHINIES);
    PA_ADD_OPTION(SAVE);
    PA_ADD_OPTION(FAST_BATTLES);
    PA_ADD_OPTION(RUNNING);
    PA_ADD_OPTION(OVERLAY_NOTES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}


void VsSeekerTrainer::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    VsSeekerTrainer_Descriptor::Stats& stats = env.current_stats<VsSeekerTrainer_Descriptor::Stats>();
    DeferredStopButtonOption::ResetOnExit reset_on_exit(STOP_AFTER_CURRENT);

    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (FRLG VS Seeker Trainer, experimental)", COLOR_BLUE);

    const bool nurse = PLACE == Place::ROUTE13;
    std::optional<VsSeekerLine> line;
    const StoryScript& script = autostory_routes();
    VsSeekerRound round;
    if (nurse){
        if (!vs_seeker_route13(script, round)){
            throw InternalProgramError(
                &env.logger(), PA_CURRENT_FUNCTION,
                "The Auto Story has no round to the trainers of Route 13."
            );
        }
    }else{
        const DpadPosition trainer = direction_of(TRAINER);
        const DpadPosition way = direction_of(LINE);
        if (!VsSeekerLine::possible(trainer, way)){
            throw UserSetupError(
                env.logger(),
                "The line goes toward the trainer. Choose another direction for the line."
            );
        }
        line.emplace(trainer, way, (int)(uint16_t)LINE_LENGTH);
    }

    VsSeekerGoals goals;
    goals.battles = (uint32_t)BATTLES;
    goals.money = (uint32_t)MONEY;
    goals.level = (int)(uint16_t)LEVEL;
    goals.battles_per_trip = (int)(uint16_t)BATTLES_PER_TRIP;
    //  Route 13: a prize that was not read counts as the least of them.
    VsSeekerTally tally(goals, nurse ? vs_seeker_route13_prizes().front() : 0);

    StoryRuntime rt(env.console, context);
    rt.standalone = true;
    //  The English game (the AutoStory's words in English; a run of the
    //  AutoStory before may have set another language).
    story_set_language(Language::English);
    rt.segment_id = "VS Seeker Trainer";
    rt.has_dex = true;
    //  The walks are checked on the video: that is how the program knows where
    //  a battle stopped the player.
    rt.verify_walking = true;
    rt.running = RUNNING;
    rt.save_after_heal = SAVE;
    rt.catch_shinies = CATCH_SHINIES;
    //  No team whose party slots have to be kept free.
    rt.party_order_final = true;
    rt.overlay_notes = OVERLAY_NOTES;
    rt.always_wild_run = true;
    rt.battle.wild_run = true;
    rt.battle.fast_end = FAST_BATTLES;
    rt.battle.heal_in_battle = false;
    rt.battle.never_learn = true;

    std::optional<AIPlaysAll::ShinyClipScope> shiny_clip;
    if (CATCH_SHINIES){
        //  A shiny goes to Discord with its picture (tag Showcase).
        story_shiny_messages(rt, env, NOTIFICATION_SHINY, "VsSeekerTrainer");
        //  Enough pictures a second for the clip of it.
        shiny_clip.emplace(env.console);
        rt.shiny_watch.reset(new StoryShinyWatch(env.console, context));
        rt.battle.shiny_stop = true;
    }

    story_check_memory_at_start(rt);
    story_memory_reset();
    home_black_border_check(env.console, context);

    auto show = [&]{
        stats.wins = tally.wins();
        stats.money = tally.money();
        stats.losses = tally.losses();
        stats.level_ups = rt.memory.level_ups;
        stats.shinies = rt.shinies;
        env.update_stats();
    };
    auto trip = [&]{
        if (nurse){
            stats.trips++;
        }
        env.update_stats();
        env.log("So far: " + tally.summary() + ".", COLOR_BLUE);
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
    };

    std::string summary;
    try{
        VsSeekerGame game(
            rt, tally, script, round, line ? &*line : nullptr,
            show, trip, [this]{ return STOP_AFTER_CURRENT.should_stop(); }
        );
        const VsSeekerEnd end = run_vs_seeker_session(game, tally, goals, nurse);
        show();
        summary = std::string(vs_seeker_end_text(end)) + " " + tally.summary() + ".";
        if (!nurse && SAVE && end != VsSeekerEnd::LOST && tally.wins() > 0){
            story_save(rt, rt.has_dex);
            story_saved(rt, 0);
        }
    }catch (const StoryShinyLeft& left){
        //  The battle is still on, at its battle menu: nothing in the game is
        //  pressed any more, and nothing is saved.
        rt.shinies++;
        show();
        const std::string name = left.species.empty() ? "Pokemon" : AIPlaysAll::shiny_species_text(left.species);
        const std::string what = left.why + " The battle is still on: catch it by hand, then save the game.";
        summary = "Stopped in the battle with a shiny " + name + ". " + what;
        send_program_notification(
            env, NOTIFICATION_SHINY,
            COLOR_YELLOW,
            "The shiny is still in the battle",
            AIPlaysAll::shiny_found_fields(left.species, {{"What happens:", what}}),
            "",
            env.console.video().snapshot(),
            true
        );
    }

    env.log(summary, COLOR_BLUE);
    story_note(rt, summary, COLOR_GREEN);
    if (rt.battle.fast_end){
        env.log(story_fast_end_summary(rt), COLOR_BLUE);
    }
    story_log_memory(rt, true);

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, summary);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
