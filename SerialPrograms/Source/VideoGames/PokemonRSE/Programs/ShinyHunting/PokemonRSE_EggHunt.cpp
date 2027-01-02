/*  Shiny Hunt - Eggs
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <optional>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/MgbaLink/NintendoSwitch_MgbaLink_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_FrlgMemory.h"
#include "AIPlaysAll/AIPlaysAll_Gen3Wild.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_PartyMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_EggSummaryReader.h"
#include "VideoGames/PokemonRSE/Inference/PokemonRSE_ShinyNumberDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryRuntime.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryScenes.h"
#include "VideoGames/PokemonRSE/Programs/AutoStory/PokemonRSE_AutoStoryWalk.h"
#include "PokemonRSE_EggHuntRoute.h"
#include "PokemonRSE_EggHunt.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using AIPlaysAll::FrlgMemory::PartyMon;


EggHunt_Descriptor::EggHunt_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:EggHunt",
        Pokemon::STRING_POKEMON + " RSE", "Shiny Hunt - Eggs",
        "",
        "Hatch eggs until one is shiny: from the Day Care, or the Wynaut egg of Lavaridge Town. (Emerald only)",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct EggHunt_Descriptor::Stats : public StatsTracker{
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
        m_display_order.emplace_back("Resets");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& eggs;
    std::atomic<uint64_t>& hatched;
    std::atomic<uint64_t>& shinies;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> EggHunt_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}


EggHunt::~EggHunt(){
    PLACE.remove_listener(*this);
}
EggHunt::EggHunt()
    : HOW_TO(
        "<b>Before you start:</b> Emerald, text speed Fast, the Running Shoes, a free place in the party for each egg, "
        "and no other eggs in the party. A Slugma, Magcargo, Magmar, Magby or Camerupt in the party halves the "
        "walking.<br>"
        "<b>Day Care:</b> leave two Pokémon there that can have an egg. Take an egg that waits already: it would be "
        "the same one after every reset. Then save on Route 117, right in front of the door of the Day Care.<br>"
        "<b>Wynaut egg:</b> save in Lavaridge Town right below the old woman with the egg, facing her. There is one "
        "for each save.<br>"
        "The program starts with a reset, so what is not saved is lost. It never saves and never releases anything. "
        "When a shiny is there it stops: save the game yourself.<br>"
        "<b>It takes long:</b> an egg shows only when it hatches whether it is shiny. That is about 10 eggs an hour "
        "from the Day Care and 4 of the old woman (estimates), and one in 8192 is shiny. On mGBA the program sees it "
        "in the memory as soon as it has the egg, which is much faster.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , PLACE(
        "<b>Which eggs:</b>",
        {
            {EggHuntPlace::DAY_CARE,    "day-care",     "Day Care on Route 117"},
            {EggHuntPlace::LAVARIDGE,   "lavaridge",    "Wynaut egg of Lavaridge Town"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        EggHuntPlace::DAY_CARE
    )
    , EGGS(
        "<b>Eggs before each reset:</b><br>0: as many as the party has room for, which is the fastest.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 5
    )
    , MAX_RESETS(
        "<b>Stop after resets:</b><br>0: no limit.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 1000000
    )
    , GO_HOME_WHEN_DONE(true)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATION_SHINY("Shiny found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_SHINY,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_RECOVERABLE,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PLACE);
    PA_ADD_OPTION(EGGS);
    PA_ADD_OPTION(MAX_RESETS);
    PA_ADD_OPTION(RESET_WAIT);
    PA_ADD_OPTION(RESET_PICTURES);
    PA_ADD_OPTION(PACE);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);

    EggHunt::on_config_value_changed(this);
    PLACE.add_listener(*this);
}
void EggHunt::on_config_value_changed(void*){
    EGGS.set_visibility(PLACE == EggHuntPlace::DAY_CARE ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
}



namespace{


//  A text box, a battle's text box (an egg that hatches has one) or a black
//  picture: the walk is over.
class WalkEndWatcher : public VisualInferenceCallback{
public:
    WalkEndWatcher()
        : VisualInferenceCallback("WalkEndWatcher")
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    using VisualInferenceCallback::process_frame;
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock) override{
        return words_shown(frame, StoryGame::EMERALD) || battle_shown(frame, StoryGame::EMERALD) || faded(sample_game(frame));
    }
};


//  The party of Emerald on mGBA (gPlayerParty and gPlayerPartyCount in the
//  symbol file of pokeemerald). Nothing: a console, another game, or mGBA does
//  not answer.
std::optional<std::vector<PartyMon>> read_emerald_party(Logger& logger, ProControllerContext& context){
    const auto* mgba = dynamic_cast<ProController_MgbaLink*>(&context.controller());
    if (mgba == nullptr){
        return std::nullopt;
    }
    try{
        const std::vector<uint8_t> code = mgba->read_memory(0x080000AC, 4);
        if (code.size() != 4 || code[0] != 'B' || code[1] != 'P' || code[2] != 'E' || code[3] == 'J'){
            return std::nullopt;
        }
        //  Not while the game moves the party around in its memory.
        for (int attempt = 0; attempt < 5; attempt++){
            const std::vector<uint8_t> count = mgba->read_memory(0x020244E9, 1);
            std::vector<PartyMon> party = AIPlaysAll::FrlgMemory::decode_party(
                mgba->read_memory(0x020244EC, AIPlaysAll::FrlgMemory::PARTY_BYTES)
            );
            if (count.size() == 1 && count[0] >= 1 && party.size() == count[0]){
                return party;
            }
            context.wait_for(200ms);
        }
        logger.log("The party in the game's memory is not clear.", COLOR_ORANGE);
    }catch (ConnectionException& e){
        logger.log("The game's memory could not be read on mGBA: " + e.message(), COLOR_ORANGE);
    }
    return std::nullopt;
}


}   //  namespace



//  The console as the session plays it.
class EggHunt::GameIO final : public EggHuntIO{
public:
    GameIO(EggHunt& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context, AIPlaysAll::HuntPace& pace)
        : m_program(program)
        , m_env(env)
        , m_console(env.console)
        , m_context(context)
        , m_pace(pace)
        , m_place(program.PLACE)
        //  (The starter is for the battles of the AutoStory, not fought here.)
        , m_story{env.console, context, StoryGame::EMERALD, egg_hunt_script(), AutoStory::Starter::MUDKIP, 5, 0}
        , m_pictures(env.console, "RSE-EggHunt", program.RESET_PICTURES)
    {
        //  There are no wild Pokemon and no trainers on these walks: what looks
        //  like a battle is an egg that hatches.
        m_story.fight = [this](const std::string&, bool){ hatching(); };
        m_story.watch_battle = [this](const std::string&){ hatching(); };
    }

    virtual void log(const std::string& text, EggHuntLog kind) override{
        Color color = COLOR_BLACK;
        switch (kind){
        case EggHuntLog::INFO:      break;
        case EggHuntLog::EVENT:     color = COLOR_BLUE; break;
        case EggHuntLog::GOOD:      color = COLOR_GREEN; break;
        case EggHuntLog::WARNING:   color = COLOR_ORANGE; break;
        }
        m_console.log(text, color);
    }
    [[noreturn]] virtual void fail(const std::string& text) override{
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, text, m_console);
    }
    [[noreturn]] virtual void fail_setup(const std::string& text) override{
        throw UserSetupError(m_console.logger(), text);
    }

    virtual void reset() override{
        soft_reset(m_console, m_context, &m_program.RESET_WAIT);
        m_story.place_unknown();
        m_story.planned = StoryTile();
        m_at = At::SAVE;
        m_party_seen = 1;
    }

    virtual bool go_to_giver() override;
    virtual bool go_to_line() override;
    virtual bool walk(int steps, int& made) override;
    virtual EggHuntTalk talk(std::string& text) override;

    virtual int party_count() override;
    virtual EggHuntLook look(int slot) override;
    virtual void back_to_field() override{
        for (int k = 0; k < 15; k++){
            m_story.press(BUTTON_B, 100ms, 700ms);
            if (k >= 2 && player_is_free(m_story)){
                return;
            }
        }
        fail("Unable to get back to the field.");
    }

    virtual void stats_changed(const EggHuntStats& stats) override{
        EggHunt_Descriptor::Stats& shown = m_env.current_stats<EggHunt_Descriptor::Stats>();
        shown.eggs = stats.eggs;
        shown.hatched = stats.hatched;
        shown.shinies = stats.shinies;
        shown.resets = stats.resets;
        shown.errors = stats.errors;
        m_env.update_stats();
        send_program_status_notification(m_env, m_program.NOTIFICATION_STATUS_UPDATE);
    }
    virtual void looked(int, const EggHuntLook& look) override{
        m_pace.looked(look.shiny == EggHuntLook::Shiny::YES, m_species);
        m_species.clear();
    }
    virtual void recovered(const std::string& error) override{
        log("Back to the save after an error: " + error, EggHuntLog::WARNING);
        send_program_recoverable_error_notification(
            m_env, m_program.NOTIFICATION_ERROR_RECOVERABLE, error, m_console.video().snapshot()
        );
    }

private:
    enum class At{
        SAVE,           //  In front of the door of the Day Care, or of the old woman.
        PATH,           //  Beside the Day-Care Man on the path.
        FENCE,          //  In front of the Day-Care Man behind the fence.
        LINE,           //  The left end of the line.
    };

    void walk_the(EggHuntLeg leg, At end){
        walk_leg(m_story, (int32_t)leg);
        m_at = end;
    }
    //  The left end of the line.
    StoryTile line_end() const{
        return m_place == EggHuntPlace::DAY_CARE ? StoryTile{0, 47, 13} : StoryTile{1, 3, 17};
    }

    void hatching();
    void through_scene();

    bool open_party();
    int cursor(const ImageViewRGB32& screen, int places) const;
    bool select_slot(int slot);
    bool open_summary(int slot);
    EggHuntLook read_summary();

private:
    EggHunt& m_program;
    SingleSwitchProgramEnvironment& m_env;
    ConsoleHandle& m_console;
    ProControllerContext& m_context;
    AIPlaysAll::HuntPace& m_pace;
    const EggHuntPlace m_place;
    Story m_story;
    AIPlaysAll::ResetPictures m_pictures;

    At m_at = At::SAVE;
    //  Where the Day-Care Man stands: not known, on the path, behind the fence.
    std::optional<At> m_man;
    //  Something came up on the way: a hatching egg, or a call.
    bool m_scene = false;
    //  So many places of the party are taken, at least.
    int m_party_seen = 1;
    //  On mGBA: of the last one that was looked at.
    std::string m_species;
};


//  "... hatched from the EGG!" and the question of a nickname (B is NO), in the
//  text box of a battle. It is there from the first picture of the scene on.
void EggHunt::GameIO::hatching(){
    log("An egg hatches.", EggHuntLog::EVENT);
    m_scene = true;
    const WallClock deadline = current_time() + std::chrono::seconds(60);
    WallClock last_seen = current_time();
    while (current_time() < deadline){
        VideoSnapshot frame = m_story.snapshot();
        if (!frame){
            m_story.wait(200ms);
            continue;
        }
        BattleMenuDetector menu(COLOR_RED);
        if (menu.detect(*frame.frame) && battle_shown(*frame.frame, StoryGame::EMERALD)){
            fail("This is a battle and not an egg that hatches.");
        }
        if (battle_shown(*frame.frame, StoryGame::EMERALD)){
            last_seen = current_time();
            m_story.press(BUTTON_B, 100ms, 400ms);
            continue;
        }
        if (current_time() - last_seen >= 1500ms && !faded(sample_game(*frame.frame))){
            m_story.just_seen = false;
            m_story.seen_clearly = false;
            return;
        }
        m_story.wait(100ms);
    }
    fail("The scene of the hatching egg did not end.");
}

//  Something came up while walking on the line: read it to its end.
void EggHunt::GameIO::through_scene(){
    m_scene = true;
    SceneOptions options;
    options.max_time = std::chrono::seconds(90);
    if (!play_scene(m_story, "on the line", options).ended){
        fail("What came up while walking did not end.");
    }
}


bool EggHunt::GameIO::go_to_giver(){
    m_scene = false;
    if (m_at == At::SAVE){
        walk_the(EggHuntLeg::DOOR_TO_PATH, At::PATH);
    }else if (m_at == At::LINE){
        walk_the(EggHuntLeg::LINE_TO_PATH, At::PATH);
    }
    if (m_at == At::PATH && m_man == At::FENCE){
        walk_the(EggHuntLeg::PATH_TO_FENCE, At::FENCE);
    }
    return m_scene;
}

bool EggHunt::GameIO::go_to_line(){
    m_scene = false;
    switch (m_at){
    case At::SAVE:
        walk_the(m_place == EggHuntPlace::DAY_CARE ? EggHuntLeg::DOOR_TO_LINE : EggHuntLeg::WOMAN_TO_LINE, At::LINE);
        break;
    case At::PATH:
        walk_the(EggHuntLeg::PATH_TO_LINE, At::LINE);
        break;
    case At::FENCE:
        walk_the(EggHuntLeg::FENCE_TO_LINE, At::LINE);
        break;
    case At::LINE:
        break;
    }
    return m_scene;
}


bool EggHunt::GameIO::walk(int steps, int& made){
    m_scene = false;
    const int line = egg_hunt_line_steps(m_place);
    const int laps = std::max(1, (steps + 2 * line - 1) / (2 * line));
    //  8 frames to turn, 8 for each step (running), and a bit more: the wall
    //  puts right what was too much.
    const Milliseconds way = frames_to_ms(8 + 8 * line + 10);

    m_context.wait_for_all_requests();
    const WallClock start = current_time();
    WalkEndWatcher watcher;
    int ret = run_until<ProControllerContext>(
        m_console, m_context,
        [&](ProControllerContext& context){
            for (int k = 0; k < laps; k++){
                pbf_controller_state(context, BUTTON_B, DPAD_RIGHT, {0, 0}, {0, 0}, way);
                pbf_controller_state(context, BUTTON_B, DPAD_LEFT, {0, 0}, {0, 0}, way);
            }
            pbf_wait(context, 500ms);
        },
        {watcher}
    );
    m_context.wait_for_all_requests();
    if (ret < 0){
        made = 2 * line * laps;
    }else{
        const auto passed = std::chrono::duration_cast<Milliseconds>(current_time() - start);
        made = std::min(2 * line * laps, (int)(passed.count() * line / way.count()));
        through_scene();
    }

    //  At the left end of the line again.
    for (int attempt = 0; ret >= 0 && attempt < 5; attempt++){
        m_context.wait_for_all_requests();
        WalkEndWatcher again;
        ret = run_until<ProControllerContext>(
            m_console, m_context,
            [&](ProControllerContext& context){
                pbf_controller_state(context, BUTTON_B, DPAD_LEFT, {0, 0}, {0, 0}, way);
                pbf_wait(context, 500ms);
            },
            {again}
        );
        if (ret >= 0){
            through_scene();
        }
    }
    //  The picture tells whether that is so, and the walk puts it right.
    m_story.place_unknown();
    m_story.planned = line_end();
    walk_line_to(m_story, line_end(), "the line");
    return m_scene;
}


EggHuntTalk EggHunt::GameIO::talk(std::string& text){
    text.clear();
    //  A call on the PokeNav is not the one to talk to.
    if (VideoSnapshot before = m_story.snapshot()){
        if (words_shown(*before.frame, StoryGame::EMERALD)){
            through_scene();
        }
    }

    //  (Three presses: one can get lost.)
    bool shown = false;
    for (int attempt = 0; attempt < 3 && !shown; attempt++){
        m_story.press(BUTTON_A, 100ms, 200ms);
        const WallClock until = current_time() + 1300ms;
        while (!shown && current_time() < until){
            VideoSnapshot frame = m_story.snapshot();
            shown = frame && words_shown(*frame.frame, StoryGame::EMERALD);
            m_story.wait(50ms);
        }
    }
    if (!shown){
        if (m_at == At::PATH && !m_man){
            log("Nobody on the path: the Day-Care Man stands behind the fence.", EggHuntLog::INFO);
            m_man = At::FENCE;
        }
        return EggHuntTalk::NOBODY;
    }
    if (m_at == At::PATH && !m_man){
        m_man = At::PATH;
    }

    //  To the end of the talk. B reads on, but it is also the NO of a question,
    //  and the Day-Care Man keeps an egg for good after two of those: B only
    //  when the words are complete and no question came (words_wait()).
    bool yes = false;
    WallClock last_words = current_time();
    const WallClock deadline = current_time() + std::chrono::seconds(60);
    while (current_time() < deadline){
        VideoSnapshot frame = m_story.snapshot();
        if (!frame){
            m_story.wait(100ms);
            continue;
        }
        if (question_shown(*frame.frame, StoryGame::EMERALD)){
            log("The question of the egg: YES.", EggHuntLog::INFO);
            answer_question(m_story, true);
            yes = true;
            last_words = current_time();
            continue;
        }
        if (words_shown(*frame.frame, StoryGame::EMERALD)){
            if (words_wait(m_story)){
                if (m_place == EggHuntPlace::DAY_CARE && !yes){
                    if (VideoSnapshot page = m_story.snapshot()){
                        text += read_text_box(*page.frame, false) + " ";
                    }
                }
                m_story.press(BUTTON_B, 100ms, 250ms);
            }
            last_words = current_time();
            continue;
        }
        if (current_time() - last_words >= 1000ms && player_is_free(m_story)){
            if (!text.empty()){
                log("They said: " + text, EggHuntLog::INFO);
            }
            return yes ? EggHuntTalk::EGG : EggHuntTalk::NO_EGG;
        }
        m_story.wait(100ms);
    }
    OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::SEND_ERROR_REPORT, "The talk did not end.", m_console);
}


//  ------------------------------------------------------------------ the party

bool EggHunt::GameIO::open_party(){
    StartMenuWatcher start_menu(COLOR_RED, StartMenuState::FULL);
    m_story.press(BUTTON_PLUS, 100ms, 300ms);
    if (wait_until(m_console, m_context, 3000ms, {start_menu}) < 0){
        log("The start menu did not open.", EggHuntLog::WARNING);
        return false;
    }
    bool there = false;
    for (int k = 0; k < 10 && !there; k++){
        StartMenuSlotDetector pokemon(COLOR_RED, StartMenuSlot::POKEMON, StartMenuState::FULL);
        VideoSnapshot frame = m_story.snapshot();
        there = frame && pokemon.detect(*frame.frame);
        if (!there){
            m_story.dpad(DPAD_DOWN, 80ms, 300ms);
        }
    }
    if (!there){
        log("POKEMON was not found in the start menu.", EggHuntLog::WARNING);
        return false;
    }
    PartyMenuWatcher party(COLOR_RED);
    m_story.press(BUTTON_A, 100ms, 300ms);
    if (wait_until(m_console, m_context, 5000ms, {party}) < 0){
        log("The party did not open.", EggHuntLog::WARNING);
        return false;
    }
    m_story.wait(500ms);
    return true;
}

//  The place that the cursor is on, of the first "places" ones: its orange
//  border. 0: none, or more than one.
int EggHunt::GameIO::cursor(const ImageViewRGB32& screen, int places) const{
    int ret = 0;
    for (int slot = 1; slot <= places; slot++){
        PartySlotDetector border(COLOR_RED, (PartySlot)(slot - 1));
        if (border.detect(screen)){
            if (ret != 0){
                return 0;
            }
            ret = slot;
        }
    }
    return ret;
}

bool EggHunt::GameIO::select_slot(int slot){
    const int places = std::max(slot, m_party_seen);
    int seen = 0;
    int nowhere = 0;
    for (int k = 0; k < 24; k++){
        VideoSnapshot frame = m_story.snapshot();
        const int at = frame ? cursor(*frame.frame, places) : 0;
        if (at == slot){
            if (++seen >= 2){
                return true;
            }
            m_story.wait(150ms);
            continue;
        }
        seen = 0;
        if (at == 0){
            //  On CANCEL: DOWN goes to the first place. (The first look can
            //  be too early.)
            if (++nowhere % 3 == 0){
                m_story.dpad(DPAD_DOWN, 80ms, 300ms);
            }else{
                m_story.wait(200ms);
            }
            continue;
        }
        m_story.dpad(at < slot ? DPAD_DOWN : DPAD_UP, 80ms, 300ms);
    }
    log("The cursor is not seen on party slot " + std::to_string(slot) + ".", EggHuntLog::WARNING);
    return false;
}

bool EggHunt::GameIO::open_summary(int slot){
    if (!open_party() || !select_slot(slot)){
        return false;
    }
    //  SUMMARY is the first of the actions, of an egg too.
    m_story.press(BUTTON_A, 100ms, 700ms);
    m_story.press(BUTTON_A, 100ms, 500ms);
    const WallClock deadline = current_time() + 7000ms;
    int seen = 0;
    while (current_time() < deadline){
        VideoSnapshot frame = m_story.snapshot();
        seen = frame && read_summary_of(*frame.frame) != SummaryOf::NOT_SHOWN ? seen + 1 : 0;
        if (seen >= 3){
            return true;
        }
        m_story.wait(150ms);
    }
    log("The summary did not open.", EggHuntLog::WARNING);
    return false;
}

//  The summary that is open.
EggHuntLook EggHunt::GameIO::read_summary(){
    using Kind = EggHuntLook::Kind;
    using Shiny = EggHuntLook::Shiny;
    EggHuntLook ret;
    VideoSnapshot frame = m_story.snapshot();
    const SummaryOf first = frame ? read_summary_of(*frame.frame) : SummaryOf::NOT_SHOWN;
    if (first == SummaryOf::NOT_SHOWN){
        return ret;
    }
    if (first == SummaryOf::EGG){
        ret.kind = Kind::EGG;
        return ret;
    }

    //  The Pokemon jumps when the page opens, some of them in front of the
    //  number. Three times the same color in a row.
    m_story.wait(2000ms);
    SummaryNumber last = SummaryNumber::UNCLEAR;
    int same = 0;
    for (int k = 0; k < 15 && same < 3; k++){
        m_story.wait(250ms);
        frame = m_story.snapshot();
        if (!frame || read_summary_of(*frame.frame) != SummaryOf::POKEMON){
            same = 0;
            continue;
        }
        const SummaryNumber number = read_summary_number(*frame.frame);
        same = number == SummaryNumber::UNCLEAR ? 0 : number == last ? same + 1 : 1;
        last = number;
    }
    if (!frame){
        return ret;
    }
    m_pictures.add(*frame.frame);
    ret.kind = Kind::POKEMON;
    if (same < 3){
        return ret;
    }
    //  Pokemon Automation's own reader of that number may only add doubt.
    const bool detector = ShinyNumberDetector(COLOR_RED).read(m_console.logger(), *frame.frame);
    if (last == SummaryNumber::YELLOW){
        ret.shiny = Shiny::YES;
    }else if (!detector){
        ret.shiny = Shiny::NO;
    }
    return ret;
}


int EggHunt::GameIO::party_count(){
    if (const auto party = read_emerald_party(m_console.logger(), m_context)){
        m_party_seen = (int)party->size();
        return m_party_seen;
    }
    for (int attempt = 0; attempt < 3; attempt++){
        int count = 0;
        if (open_party()){
            //  UP from the first place is CANCEL, and UP again the last
            //  Pokemon. What looks like the cursor before that is an empty
            //  place.
            bool before[7] = {};
            if (VideoSnapshot frame = m_story.snapshot()){
                for (int slot = 1; slot <= 6; slot++){
                    before[slot] = PartySlotDetector(COLOR_RED, (PartySlot)(slot - 1)).detect(*frame.frame);
                }
            }
            m_story.dpad(DPAD_UP, 80ms, 400ms);
            m_story.dpad(DPAD_UP, 80ms, 600ms);
            VideoSnapshot frame = m_story.snapshot();
            if (frame && before[1]){
                int seen = 0;
                for (int slot = 2; slot <= 6; slot++){
                    if (!before[slot] && PartySlotDetector(COLOR_RED, (PartySlot)(slot - 1)).detect(*frame.frame)){
                        count = slot;
                        seen++;
                    }
                }
                if (seen == 0 && PartySlotDetector(COLOR_RED, PartySlot::ONE).detect(*frame.frame)){
                    count = 1;
                    seen = 1;
                }
                count = seen == 1 ? count : 0;
            }
        }
        back_to_field();
        if (count > 0){
            m_party_seen = count;
            return count;
        }
    }
    return 0;
}


EggHuntLook EggHunt::GameIO::look(int slot){
    using Kind = EggHuntLook::Kind;
    using Shiny = EggHuntLook::Shiny;
    EggHuntLook ret;
    if (const auto party = read_emerald_party(m_console.logger(), m_context)){
        if (slot >= 1 && slot <= (int)party->size()){
            const PartyMon& mon = (*party)[(size_t)slot - 1];
            ret.kind = mon.is_egg() ? Kind::EGG : Kind::POKEMON;
            ret.shiny = mon.is_shiny() ? Shiny::YES : Shiny::NO;
            m_species = AIPlaysAll::FrlgMemory::species_slug(mon.national);
            log(
                "In the game's memory, party slot " + std::to_string(slot) + ": " + m_species +
                (mon.is_egg() ? " (egg), " : ", ") + AIPlaysAll::gen3_details(mon) + ".",
                EggHuntLog::INFO
            );
        }
        return ret;
    }

    if (open_summary(slot)){
        ret = read_summary();
        m_party_seen = std::max(m_party_seen, slot);
        log(
            "Party slot " + std::to_string(slot) + ": " +
            (ret.kind == Kind::EGG ? "an egg" : ret.kind == Kind::UNCLEAR ? "not clear" :
                ret.shiny == Shiny::YES ? "shiny" : ret.shiny == Shiny::NO ? "not shiny" : "a Pokemon, its number was not read") + ".",
            EggHuntLog::INFO
        );
        if (ret.shiny == Shiny::YES){
            //  Its summary stays open, for the picture and the clip.
            return ret;
        }
    }
    back_to_field();
    return ret;
}



void EggHunt::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    //  AIPlaysAll: enough pictures a second for the clip of a shiny.
    AIPlaysAll::ShinyClipScope shiny_clip(env.console);

    home_black_border_check(env.console, context);
    //  AIPlaysAll: the pace and the odds, on the page and in the messages.
    AIPlaysAll::HuntPace pace(env, PACE, NOTIFICATION_STATUS_UPDATE);

    EggHuntConfig config;
    config.place = PLACE;
    config.eggs = (int)(uint16_t)EGGS;
    config.max_resets = (uint32_t)MAX_RESETS;

    GameIO io(*this, env, context, pace);
    const EggHuntResult result = run_egg_hunt(io, config);

    const std::string slot = "Party slot " + std::to_string(result.slot);
    switch (result.end){
    case EggHuntResult::End::SHINY:
        AIPlaysAll::send_shiny_found(
            env, env.console, NOTIFICATION_SHINY, "RSE-EggHunt", "",
            {
                {"Where:", slot + (result.egg ? " (still an egg)" : "")},
                {"Hunt:", pace.result()},
            }
        );
        break;
    case EggHuntResult::End::UNCLEAR:
        //  Never reset away.
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "A Pokemon hatched, but the program cannot see whether it is shiny (" + slot +
            "). Look at it yourself, before you reset the game.",
            env.console
        );
    case EggHuntResult::End::RESET_LIMIT:
        env.log("The resets asked for are done.", COLOR_BLUE);
        break;
    }

    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
