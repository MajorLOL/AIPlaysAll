/*  Pokemon FRLG Egg Breeder
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet).
 *
 *  This file is the console's side: the options, and what each move of the
 *  session (PokemonFRLG_EggSession.cpp) is in presses and in looks at the
 *  screen. The parts of the AutoStory's own Day Care stage are used where they
 *  fit: seeing on which tile the player stands, the party, the save.
 *
 */

#include <algorithm>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/MemoryUtilization/MemoryUtilization.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_ShinySymbolDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_StatsReader.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryKindReader.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_StartMenuNavigation.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryMemory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_EggBreeder.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;
using namespace Pokemon;


namespace{

const EnumDropdownDatabase<EggGenderFilter>& EggGenderFilter_Database(){
    static const EnumDropdownDatabase<EggGenderFilter> database({
        {EggGenderFilter::ANY,      "any",      "Any"},
        {EggGenderFilter::MALE,     "male",     "Male"},
        {EggGenderFilter::FEMALE,   "female",   "Female"},
    });
    return database;
}

}   //  namespace

EggWantedRow::EggWantedRow(EditableTableOption& parent_table)
    : EditableTableRow(parent_table)
    , gender(EggGenderFilter_Database(), LockMode::LOCK_WHILE_RUNNING, EggGenderFilter::ANY)
    , nature(NatureCheckerFilter_Database(), LockMode::LOCK_WHILE_RUNNING, NatureCheckerFilter::Any)
{
    PA_ADD_OPTION(gender);
    PA_ADD_OPTION(nature);
}
std::unique_ptr<EditableTableRow> EggWantedRow::clone() const{
    std::unique_ptr<EggWantedRow> ret(new EggWantedRow(parent()));
    ret->gender.set(gender);
    ret->nature.set(nature);
    return ret;
}
EggWanted EggWantedRow::wanted() const{
    EggWanted ret;
    switch ((EggGenderFilter)gender){
    case EggGenderFilter::ANY:      break;
    case EggGenderFilter::MALE:     ret.gender = EggGender::MALE; break;
    case EggGenderFilter::FEMALE:   ret.gender = EggGender::FEMALE; break;
    }
    const NatureCheckerFilter filter = nature;
    if (filter != NatureCheckerFilter::Any){
        const EnumEntry* entry = NatureCheckerFilter_Database().find(filter);
        if (entry != nullptr){
            ret.nature = entry->slug;
        }
    }
    return ret;
}

EggWantedTable::EggWantedTable()
    : EditableTableOption_t<EggWantedRow>(
        "<b>What to breed for:</b><br>The program goes on until one hatches that fits a row, gender and nature "
        "both. <b>A shiny always counts, in every row and without any.</b> No rows: only a shiny.",
        LockMode::LOCK_WHILE_RUNNING
    )
{}
std::vector<std::string> EggWantedTable::make_header() const{
    return {"Gender", "Nature"};
}
std::vector<EggWanted> EggWantedTable::wanted() const{
    std::vector<EggWanted> ret;
    for (const std::unique_ptr<EggWantedRow>& row : copy_snapshot()){
        ret.emplace_back(row->wanted());
    }
    return ret;
}


EggBreeder_Descriptor::EggBreeder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonFRLG:EggBreeder",
        STRING_POKEMON + " FRLG", "Egg Breeder",
        "",
        "Take eggs from the Day Care on Four Island and hatch them: a few to keep, or again and again "
        "until a shiny or the right nature and gender hatches.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Multi-line OCR (what the Day-Care Man says).
            "PaddleOCRDetection",
        }
    )
{}

struct EggBreeder_Descriptor::Stats : public StatsTracker{
    Stats()
        : eggs(m_stats["Eggs"])
        , hatched(m_stats["Hatched"])
        , shinies(m_stats["Shinies"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Eggs");
        m_display_order.emplace_back("Hatched");
        m_display_order.emplace_back("Shinies");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& eggs;
    std::atomic<uint64_t>& hatched;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> EggBreeder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


EggBreeder::~EggBreeder(){
    GOAL.remove_listener(*this);
}
EggBreeder::EggBreeder()
    : SETUP_TEXT(
        "<b>Experimental:</b> this program is new and has not been tested on a console yet. Watch its first "
        "runs, and save the game by hand before you start it.<br>"
        "<b>Setup:</b> Text Speed: Fast. Button Mode: not L=A. The Running Shoes. To breed: two Pokemon that "
        "can have an egg at the Day Care on <b>Four Island</b>, and free places in the party, one per egg. "
        "A MAGMAR or SLUGMA does not help here: Flame Body does nothing for eggs in these games. "
        "An Everstone does not pass on the nature in FireRed and LeafGreen.<br>"
        "<b>Where to start:</b> on Four Island, right after coming out of the Day Care or the Pokemon Center. "
        "The program runs back and forth on the lawn below the Day Care. An egg takes 4 to 30 minutes to hatch, "
        "depending on the Pokemon.<br>"
        "<b>Nothing is ever released.</b> At the Day Care the parents gain a little experience with every step, "
        "and a new move can take the place of an old one, as always in this game."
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
    , GOAL(
        "<b>What to do:</b><br>"
        "<b>Breed and keep:</b> take eggs from the Day-Care Man and hatch them. Every Pokemon stays in the party.<br>"
        "<b>Breed until the right one hatches:</b> the program saves the game first. When none of the eggs is "
        "what you want, it resets the game to that save and starts again. The save stays as it is, so nothing "
        "fills up.<br>"
        "<b>Hatch the eggs in the party:</b> no Day Care, only the running.",
        {
            {EggGoal::BREED_AND_KEEP,       "breed-keep",   "Breed and keep"},
            {EggGoal::BREED_UNTIL_WANTED,   "breed-until",  "Breed until the right one hatches"},
            {EggGoal::HATCH_PARTY,          "hatch-party",  "Hatch the eggs in the party"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        EggGoal::BREED_AND_KEEP
    )
    , EGGS(
        "<b>Eggs:</b><br>How many eggs to take. Until the right one hatches: how many before each reset; more is "
        "faster. 0: as many as the party has room for.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 5
    )
    , MAX_RESETS(
        "<b>Stop after resets:</b><br>0: no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 1000000
    )
    , SAVE(
        "<b>Save the game at the end:</b><br>When all eggs are hatched, or the right one is found.",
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
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(GOAL);
    PA_ADD_OPTION(EGGS);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(MAX_RESETS);
    PA_ADD_OPTION(SAVE);
    PA_ADD_OPTION(RESET_PICTURES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    EggBreeder::on_config_value_changed(this);
    GOAL.add_listener(*this);
}

void EggBreeder::on_config_value_changed(void* object){
    const EggGoal goal = GOAL;
    const ConfigOptionState until = goal == EggGoal::BREED_UNTIL_WANTED
        ? ConfigOptionState::ENABLED
        : ConfigOptionState::HIDDEN;
    EGGS.set_visibility(goal == EggGoal::HATCH_PARTY ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED);
    WANTED.set_visibility(until);
    MAX_RESETS.set_visibility(until);
    RESET_PICTURES.set_visibility(until);
}



//  The console as the session plays it.
class EggBreeder::GameIO final : public EggIO{
public:
    //  "gender_matters": a row of what is wanted asks for one.
    GameIO(
        EggBreeder& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context, StoryRuntime& rt,
        bool gender_matters
    )
        : m_program(program)
        , m_env(env)
        , m_console(env.console)
        , m_context(context)
        , m_rt(rt)
        , m_language(program.LANGUAGE)
        , m_gender_matters(gender_matters)
        , m_pictures(env.console, "FRLG-EggBreeder", program.RESET_PICTURES)
    {}

    virtual void log(const std::string& text, EggLog kind) override{
        Color color = COLOR_BLACK;
        switch (kind){
        case EggLog::INFO:      break;
        case EggLog::EVENT:     color = COLOR_BLUE; break;
        case EggLog::GOOD:      color = COLOR_GREEN; break;
        case EggLog::WARNING:   color = COLOR_ORANGE; break;
        }
        m_console.log(text, color);
        if (kind == EggLog::EVENT || kind == EggLog::GOOD){
            story_note(m_rt, text, kind == EggLog::GOOD ? COLOR_GREEN : COLOR_WHITE);
        }
    }
    [[noreturn]] virtual void fail(const std::string& text) override{
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, text, m_console);
    }
    [[noreturn]] virtual void fail_setup(const std::string& text) override{
        throw UserSetupError(m_console.logger(), text);
    }

    virtual bool run(EggMove direction, int tiles) override{
        return watch([&](ProControllerContext& context){
            pbf_controller_state(context, BUTTON_B, dpad(direction), {0, 0}, {0, 0}, leg(tiles));
            pbf_wait(context, AFTER_MOVE);
        });
    }
    virtual bool step(EggMove direction) override{
        //  A turn takes 8 frames, a step 16, and a step that has begun goes on
        //  by itself. 12 frames held: with a turn before it the step has
        //  begun, without one there is no second step.
        return watch([&](ProControllerContext& context){
            pbf_press_dpad(context, dpad(direction), 200ms, 200ms);
            pbf_wait(context, AFTER_MOVE);
        });
    }
    virtual int laps(EggMove first, int tiles, int legs, bool& scene) override{
        const DpadPosition forth = dpad(first);
        const DpadPosition back = dpad(opposite(first));
        const Milliseconds duration = leg(tiles);
        m_context.wait_for_all_requests();
        const WallClock start = current_time();
        scene = watch([&](ProControllerContext& context){
            for (int i = 0; i < legs; i++){
                pbf_controller_state(context, BUTTON_B, i % 2 == 0 ? forth : back, {0, 0}, {0, 0}, duration);
                pbf_wait(context, BETWEEN_LEGS);
            }
            pbf_wait(context, AFTER_MOVE);
        });
        if (!scene){
            return legs;
        }
        //  How far it came, by the clock.
        const auto passed = std::chrono::duration_cast<Milliseconds>(current_time() - start);
        const int64_t done = passed.count() / (duration + BETWEEN_LEGS).count();
        return (int)std::min<int64_t>(done, legs);
    }

    virtual EggPlace place(int x, int y) override{
        EggPlace ret;
        AutoStoryScroll::Screen screen;
        if (!story_take_picture(m_rt, screen)){
            return ret;
        }
        const AutoStoryPlace::Place found = AutoStoryPlace::find_place(screen, "Four Island", x, y);
        ret.clear = found.known && found.clear;
        ret.dx = found.x;
        ret.dy = found.y;
        if (!ret.clear || ret.dx != 0 || ret.dy != 0){
            m_console.log("Where the player stands, from (" + std::to_string(x) + ", " + std::to_string(y) + "): " + found.summary());
        }
        return ret;
    }

    virtual EggTalk talk(std::string& text) override;
    virtual void finish_scene() override{
        //  "Huh?", the animation, "X hatched from the EGG!" and the question of
        //  a nickname (B: NO).
        pbf_mash_button(m_context, BUTTON_B, 14000ms);
        m_context.wait_for_all_requests();
        story_back_to_overworld(m_rt, "after an egg that hatches");
        m_rt.facing = DPAD_NONE;
    }

    virtual int party_count() override{
        m_party = story_party_count(m_rt);
        return m_party;
    }
    virtual EggLook look(int slot) override;

    virtual void save() override{
        const Language language = m_language;
        if (language == Language::English || language == Language::Spanish){
            //  (Not story_saved(): it can stop a program that uses too much
            //  memory, before this one has said what hatched.)
            story_save(m_rt, true);
        }else{
            //  (The AutoStory's reads that the game saves, in these two.)
            save_game_to_overworld(m_console, m_context);
        }
        story_back_to_overworld(m_rt, "after the save");
        m_rt.facing = DPAD_NONE;
        m_party_at_save = m_party;
    }
    virtual void reset() override{
        soft_reset(m_console, m_context);
        story_back_to_overworld(m_rt, "after the reset");
        m_rt.facing = DPAD_NONE;
        m_party = m_party_at_save;
        //  Here a stop costs nothing: the game stands at its save.
        story_log_memory(m_rt);
        if (story_memory_too_high(process_memory_usage())){
            throw_and_log<ProgramFinishedException>(
                m_console.logger(),
                "The program uses so much memory that it could crash soon. The game stands at its save, without a "
                "wanted one so far: close the program completely (its main window too), open it again and start again."
            );
        }
    }

    virtual void stats_changed(const EggStats& stats) override{
        EggBreeder_Descriptor::Stats& shown = m_env.current_stats<EggBreeder_Descriptor::Stats>();
        shown.eggs = stats.eggs;
        shown.hatched = stats.hatched;
        shown.shinies = stats.shinies;
        shown.resets = stats.resets;
        shown.errors = stats.errors;
        m_env.update_stats();
        send_program_status_notification(m_env, m_program.NOTIFICATION_STATUS_UPDATE);
    }
    virtual void hatched(int slot, const EggLook& look, EggVerdict verdict) override;
    //  The summary of the last one that hatched, for the message at the end.
    VideoSnapshot last_summary() const{
        return m_last_summary;
    }
    virtual void recovered(const std::string& error) override{
        send_program_recoverable_error_notification(
            m_env, m_program.NOTIFICATION_ERROR_RECOVERABLE, error, m_console.video().snapshot()
        );
    }

private:
    //  After a move: long enough for the box of "Huh?" to come up and be seen,
    //  so that no button is pressed into the scene of an egg.
    static constexpr Milliseconds AFTER_MOVE = 600ms;
    static constexpr Milliseconds BETWEEN_LEGS = 50ms;

    static DpadPosition dpad(EggMove move){
        switch (move){
        case EggMove::UP:       return DPAD_UP;
        case EggMove::DOWN:     return DPAD_DOWN;
        case EggMove::LEFT:     return DPAD_LEFT;
        case EggMove::RIGHT:    return DPAD_RIGHT;
        }
        return DPAD_NONE;
    }
    static EggMove opposite(EggMove move){
        switch (move){
        case EggMove::UP:       return EggMove::DOWN;
        case EggMove::DOWN:     return EggMove::UP;
        case EggMove::LEFT:     return EggMove::RIGHT;
        case EggMove::RIGHT:    return EggMove::LEFT;
        }
        return EggMove::UP;
    }
    //  Running: 8 frames per tile, 8 for a turn before it, and a bit more.
    static Milliseconds leg(int tiles){
        return Milliseconds((8 + 8 * (int64_t)tiles + 12) * 1000 / 60);
    }

    //  Whether a text box or a black screen came up during "commands".
    bool watch(std::function<void(ProControllerContext& context)>&& commands){
        WhiteDialogWatcher dialog(COLOR_RED);
        BlackScreenWatcher black(COLOR_RED);
        m_context.wait_for_all_requests();
        const int ret = run_until<ProControllerContext>(
            m_console, m_context, std::move(commands), { dialog, black }
        );
        m_context.wait_for_all_requests();
        m_rt.facing = DPAD_NONE;
        return ret >= 0;
    }

    //  In the party menu: the cursor on this place, and seen there. A press
    //  that was lost would show the summary of another Pokemon.
    bool select_slot(int slot);
    //  The summary of this place in the party. False: it did not open.
    bool open_summary(int slot);

private:
    EggBreeder& m_program;
    SingleSwitchProgramEnvironment& m_env;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    StoryRuntime& m_rt;
    const Language m_language;
    const bool m_gender_matters;
    AIPlaysAll::ResetPictures m_pictures;

    int m_party = 0;
    int m_party_at_save = 0;
    //  The picture of the last summary that was read.
    VideoSnapshot m_last_summary;
};


EggTalk EggBreeder::GameIO::talk(std::string& text){
    text.clear();
    const bool english = m_language == Language::English;

    bool shown = false;
    for (int attempt = 0; attempt < 2 && !shown; attempt++){
        WhiteDialogWatcher box(COLOR_RED);
        m_context.wait_for_all_requests();
        const int ret = run_until<ProControllerContext>(
            m_console, m_context,
            [](ProControllerContext& context){
                pbf_press_button(context, BUTTON_A, 160ms, 1640ms);
            },
            { box }
        );
        shown = ret == 0;
    }
    m_context.wait_for_all_requests();
    if (!shown){
        return EggTalk::NOBODY;
    }

    //  With an egg: five pages, then YES/NO ("You do want it, yes?"). Without:
    //  one to three, and the box is gone. Never a B here: on the question of
    //  the egg it is NO, and the egg is gone for good after the second one.
    int pages = 0;
    bool prompt = false;
    bool over = false;
    while (!prompt && !over && pages < 14){
        SelectionDialogWatcher question(COLOR_RED);
        WhiteDialogOverWatcher gone(COLOR_RED);
        m_context.wait_for_all_requests();
        //  (The text of a page has to be written before it is read.)
        const int ret = wait_until(m_console, m_context, 2200ms, { question, gone });
        if (ret == 0){
            prompt = true;
            break;
        }
        if (ret == 1){
            //  Gone: looked at a little longer, between two boxes it can be
            //  away for a moment.
            WhiteDialogWatcher back(COLOR_RED);
            over = wait_until(m_console, m_context, 1000ms, { back }) < 0;
            continue;
        }
        if (english){
            //  (His words are blue.)
            text += story_read_people(m_rt) + " ";
        }
        pages++;
        pbf_press_button(m_context, BUTTON_A, 160ms, 240ms);
    }
    m_rt.facing = DPAD_NONE;

    if (over){
        m_console.log("The Day Care: " + (text.empty() ? std::to_string(pages) + " pages of text" : text));
        //  More pages than he has without an egg: the press for the last page
        //  met the question, and answered it (YES).
        if (pages >= 5){
            const int before = m_party;
            if (party_count() > before){
                m_party = before;
                return EggTalk::EGG;
            }
        }
        return EggTalk::NO_EGG;
    }
    if (!prompt){
        fail("The Day-Care Man's text did not end after " + std::to_string(pages) + " pages.");
    }

    if (english){
        text += story_read_people(m_rt);
        m_console.log("The Day Care: " + text);
        if (text.find("nickname") != std::string::npos || text.find("hatched") != std::string::npos){
            //  Not the man: an egg that hatched just now, and the question of
            //  its nickname.
            return EggTalk::SCENE;
        }
    }
    //  YES. "X received the EGG from the DAY-CARE MAN." (with a tune), "Take
    //  good care of it."
    pbf_wait(m_context, 300ms);
    pbf_mash_button(m_context, BUTTON_A, 1000ms);
    m_context.wait_for_all_requests();
    WhiteDialogOverWatcher gone(COLOR_RED);
    const int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_B, 15000ms);
        },
        { gone }
    );
    m_context.wait_for_all_requests();
    if (ret < 0){
        fail("The text box of the Day-Care Man did not go away after his egg.");
    }
    return EggTalk::EGG;
}


bool EggBreeder::GameIO::select_slot(int slot){
    for (int attempt = 0; attempt < 3; attempt++){
        //  The menu opens on the first place, and LEFT goes there from any
        //  place on the right. From CANCEL it does not, but DOWN does.
        pbf_press_dpad(m_context, DPAD_LEFT, 160ms, 500ms);
        if (attempt > 0){
            pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 500ms);
            pbf_press_dpad(m_context, DPAD_LEFT, 160ms, 500ms);
        }
        for (int i = 1; i < slot; i++){
            pbf_press_dpad(m_context, DPAD_DOWN, 160ms, 340ms);
        }
        m_context.wait_for_all_requests();
        PartySlotWatcher selected(COLOR_RED, (PartySlot)(slot - 1));
        if (wait_until(m_console, m_context, 1500ms, { selected }) == 0){
            return true;
        }
        m_console.log(
            "The cursor is not seen on party slot " + std::to_string(slot) + " (its orange border). Again.",
            COLOR_ORANGE
        );
    }
    return false;
}

bool EggBreeder::GameIO::open_summary(int slot){
    open_party_menu_from_overworld(m_console, m_context);
    if (!select_slot(slot)){
        return false;
    }
    //  A: SUMMARY is the first of the actions, for an egg too. A: the summary.
    pbf_press_button(m_context, BUTTON_A, 160ms, 800ms);
    pbf_press_button(m_context, BUTTON_A, 160ms, 500ms);
    m_context.wait_for_all_requests();
    SummaryWatcher summary(COLOR_RED);
    if (wait_until(m_console, m_context, 6000ms, { summary }) != 0){
        return false;
    }
    //  The fade, and the text.
    pbf_wait(m_context, 800ms);
    m_context.wait_for_all_requests();
    return true;
}

EggLook EggBreeder::GameIO::look(int slot){
    StoryMemoryScope memory_scope("party menu");
    EggLook ret;
    for (int attempt = 0; attempt < 3 && ret.kind == EggLook::Kind::UNREADABLE; attempt++){
        ret = EggLook();
        if (open_summary(slot)){
            VideoSnapshot screen = m_console.video().snapshot();
            const SummaryKind kind = screen ? read_summary_kind(screen) : SummaryKind::UNCLEAR;
            if (kind == SummaryKind::EGG){
                ret.kind = EggLook::Kind::EGG;
            }else if (kind == SummaryKind::POKEMON){
                PokemonFRLG_Stats stats;
                StatsReader(COLOR_RED).read_page1(m_console.logger(), m_language, screen, stats);
                //  Shiny: by the star, or by the color of the frame. Either
                //  one is enough: one shiny too many costs a look, one too few
                //  is gone with the next reset.
                const bool star = ShinySymbolDetector(COLOR_YELLOW).read(m_console.logger(), screen);
                const SummaryFrame frame = read_summary_frame(screen);
                if (star != (frame == SummaryFrame::SHINY)){
                    m_console.log(
                        std::string("Shiny by the star: ") + (star ? "yes" : "no") + ", by the frame: " +
                        (frame == SummaryFrame::SHINY ? "yes" : frame == SummaryFrame::NORMAL ? "no" : "not clear") + ".",
                        COLOR_ORANGE
                    );
                }
                ret.shiny = star || frame == SummaryFrame::SHINY;
                ret.species = stats.name;
                ret.nature = stats.nature;
                std::transform(
                    ret.nature.begin(), ret.nature.end(), ret.nature.begin(),
                    [](char ch){ return ch >= 'A' && ch <= 'Z' ? (char)(ch - 'A' + 'a') : ch; }
                );
                const std::optional<SummaryGender> gender = read_summary_gender(screen, stats, ret.shiny);
                if (gender == SummaryGender::Male){
                    ret.gender = EggGender::MALE;
                }else if (gender == SummaryGender::Female){
                    ret.gender = EggGender::FEMALE;
                }
                if (stats.level.has_value()){
                    ret.level = (int)*stats.level;
                }
                m_last_summary = screen;
                ret.kind = EggLook::Kind::POKEMON;
                //  Something that was not read: once more, unless it is a shiny.
                const bool missing = ret.nature.empty() || (m_gender_matters && ret.gender == EggGender::UNKNOWN);
                if (missing && !ret.shiny && attempt < 2){
                    ret.kind = EggLook::Kind::UNREADABLE;
                }
            }
        }
        story_back_to_overworld(m_rt, "summary");
        m_rt.facing = DPAD_NONE;
    }
    m_console.log("Party slot " + std::to_string(slot) + ": " + egg_look_text(ret) + ".");
    return ret;
}

void EggBreeder::GameIO::hatched(int slot, const EggLook& look, EggVerdict){
    if (m_last_summary){
        m_pictures.add(m_last_summary);
    }
    if (!look.shiny){
        return;
    }
    //  Its summary on the screen, for the picture and the clip. An error here
    //  is no reason to stop: the shiny is in the party.
    try{
        if (!open_summary(slot)){
            m_console.log("The summary did not open for the picture of the shiny.", COLOR_ORANGE);
        }
    }catch (OperationFailedException& e){
        m_console.log("The picture of the shiny: " + e.message(), COLOR_ORANGE);
    }
    AIPlaysAll::send_shiny_found(
        m_env, m_console, m_program.NOTIFICATION_SHINY, "EggBreeder", look.species,
        {
            {"Hatched:", "Party slot " + std::to_string(slot)},
            {"Nature:", look.nature.empty() ? std::string("not read") : look.nature},
        }
    );
    try{
        story_back_to_overworld(m_rt, "summary of the shiny");
    }catch (OperationFailedException& e){
        m_console.log("After the picture of the shiny: " + e.message(), COLOR_ORANGE);
    }
    m_rt.facing = DPAD_NONE;
}



void EggBreeder::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (FRLG Egg Breeder, experimental)", COLOR_BLUE);

    EggConfig config;
    config.goal = GOAL;
    config.eggs = (int)(uint16_t)EGGS;
    if (config.goal == EggGoal::BREED_UNTIL_WANTED){
        config.wanted = WANTED.wanted();
        config.max_resets = (uint32_t)MAX_RESETS;
    }
    config.save_when_done = SAVE;

    StoryRuntime rt(env.console, context);
    rt.standalone = true;
    //  A run of the AutoStory before may have set another language.
    story_set_language(LANGUAGE);
    rt.segment_id = "Egg Breeder";
    rt.has_dex = true;
    //  (Without it there are no pictures of where the player stands.)
    rt.verify_walking = true;
    rt.party_order_final = true;
    rt.overlay_notes = true;

    story_check_memory_at_start(rt);
    story_memory_reset();
    home_black_border_check(env.console, context);

    const bool gender_matters = std::any_of(
        config.wanted.begin(), config.wanted.end(),
        [](const EggWanted& row){ return row.gender != EggGender::UNKNOWN; }
    );
    GameIO io(*this, env, context, rt, gender_matters);
    const EggResult result = run_egg_session(io, config);

    story_log_memory(rt, true);
    VideoSnapshot picture = io.last_summary();
    if (!picture){
        picture = env.console.video().snapshot();
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, result.summary, picture);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}


}
}
}
