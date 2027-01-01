/*  AIPlaysAll Pokemon Colosseum and Pokemon XD: Auto Story
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <deque>
#include <format>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/Filesystem/FilePath.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/PersistentSettings.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Async/InferenceSession.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "Controllers/Controller.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProControllerState.h"
#include "Pokemon/Pokemon_Strings.h"
#include "ClaudePlays/ClaudePlays_Program.h"
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonColosseumHunt.h"
#include "AIPlaysAll_PokemonOrreAutoStory.h"
#include "AIPlaysAll_PokemonOrreDisc.h"
#include "AIPlaysAll_PokemonOrreMenu.h"
#include "AIPlaysAll_PokemonOrreMtBattle.h"
#include "AIPlaysAll_PokemonOrrePlayer.h"
#include "AIPlaysAll_PokemonOrreStory.h"
#include "AIPlaysAll_PokemonOrreStoryRun.h"
#include "AIPlaysAll_StoryProgress.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


namespace{

//  Red, green and blue of the picture together: less is black.
constexpr double DARK = 45;
//  After an A it takes a moment until there is a text.
constexpr auto AFTER_A = 900ms;
constexpr auto LOADING_LIMIT = 4min;
constexpr int MAP_PRESSES = 60;

//  Of one step that an AI is asked for.
constexpr uint64_t AI_ACTIONS = 200;
constexpr int64_t AI_TIME = 15 * 60 * 1000;

//  Colosseum: how fast the player walks is not known for sure.
OrreErrors errors_of(OrreGame game){
    OrreErrors ret;
    if (game == OrreGame::COLOSSEUM){
        ret.speed = 0.10;
    }
    return ret;
}

IntegerEnumDropdownDatabase parts_of(OrreGame game){
    IntegerEnumDropdownDatabase ret;
    size_t index = 0;
    for (const OrreStoryChapter& chapter : orre_story(game).chapters){
        int number = 0;
        for (const OrreStorySegment& segment : chapter.segments){
            ret.add(index++, segment.id, std::format("{}.{:02} {}", chapter.number, ++number, segment.title), true);
        }
    }
    return ret;
}

}   //  namespace


OrrePress OrreMapSearch::next(const std::string& here, const std::string& wanted){
    static constexpr OrrePress DIRECTIONS[] = {OrrePress::RIGHT, OrrePress::DOWN, OrrePress::LEFT, OrrePress::UP};
    if (m_pressed != OrrePress::NOTHING){
        m_tried.emplace(m_last, m_pressed);
        if (here != m_last){
            m_ways.emplace_back(std::pair(m_last, m_pressed), here);
        }
    }
    m_last = here;

    //  The shortest way to it, or to a place where something was not tried yet.
    auto is_new = [&](const std::string& place){
        return std::any_of(std::begin(DIRECTIONS), std::end(DIRECTIONS), [&](OrrePress press){
            return !m_tried.contains({place, press});
        });
    };
    for (const bool known : {true, false}){
        std::map<std::string, OrrePress> first{{here, OrrePress::NOTHING}};
        std::deque<std::string> places{here};
        while (!places.empty()){
            const std::string place = places.front();
            places.pop_front();
            if (known ? place == wanted : is_new(place)){
                m_pressed = first[place];
                if (m_pressed == OrrePress::NOTHING && !known){
                    m_pressed = *std::find_if(std::begin(DIRECTIONS), std::end(DIRECTIONS), [&](OrrePress press){
                        return !m_tried.contains({place, press});
                    });
                }
                return m_pressed;
            }
            for (const auto& [from, to] : m_ways){
                if (from.first == place && !first.contains(to)){
                    first[to] = place == here ? from.second : first[place];
                    places.emplace_back(to);
                }
            }
        }
    }
    m_pressed = OrrePress::NOTHING;
    return m_pressed;
}



//
//  The hands and the eyes
//

namespace{

//  Every picture, also while the program reads or walks: a door only makes the
//  screen dark for a moment.
class DarkWatch : public VisualInferenceCallback{
public:
    //  "stop": the walk ends then.
    DarkWatch(const ImageFloatBox& box, bool stop)
        : VisualInferenceCallback("DarkWatch")
        , m_box(box)
        , m_stop(stop)
    {}
    virtual void make_overlays(VideoOverlaySet&) const override{}
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock) override{
        if (image_stats(extract_box_reference(frame, m_box)).average.sum() >= DARK){
            return false;
        }
        m_dark.store(true, std::memory_order_relaxed);
        return m_stop;
    }
    bool take(){ return m_dark.exchange(false, std::memory_order_relaxed); }

private:
    const ImageFloatBox m_box;
    const bool m_stop;
    std::atomic<bool> m_dark{false};
};

}   //  namespace


struct OrreAutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : parts(m_stats["Parts"])
        , saves(m_stats["Saves"])
        , lost(m_stats["Lost"])
        , helped(m_stats["Helped"])
        , ways(m_stats["Ways learned"])
        , snagged(m_stats["Snagged"])
        , moves(m_stats["Moves learned"])
    {
        m_display_order.emplace_back("Parts");
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Lost", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Helped", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Ways learned", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Snagged", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Moves learned", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& parts;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& lost;
    std::atomic<uint64_t>& helped;
    std::atomic<uint64_t>& ways;
    std::atomic<uint64_t>& snagged;
    std::atomic<uint64_t>& moves;
};

class OrreAutoStory::Hands final : public OrreStoryHost, private AbstractController::InputSniffer{
public:
    Hands(
        OrreAutoStory& program, SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        OrreAutoStory_Descriptor::Stats& stats
    )
        : m_program(program)
        , m_env(env)
        , m_context(context)
        , m_stats(stats)
        , m_game(program.m_game)
        , m_console(program.CONSOLE)
        , m_player(env, context, m_game, m_console)
        , m_guard(program.LEARN, split_words((std::string)program.MOVES + "," + (std::string)program.KEEP))
        , m_favourites(split_words(program.MOVES))
        , m_segments(orre_story(m_game).segments())
        , m_dark(m_player.view().game(), false)
        , m_session(context, env.console, {{m_dark, 50ms}})
    {
        m_player.check_names(m_guard);
    }
    ~Hands(){
        stop_writing();
    }

    virtual WallClock now() override{ return current_time() - m_away.load(std::memory_order_relaxed); }
    virtual void log(const std::string& text, bool warning) override{
        m_env.log(text, warning ? COLOR_ORANGE : COLOR_BLUE);
    }

    virtual OrreStoryTask::Seen look(bool all, bool above) override{
        m_player.snapshot();
        OrreStoryTask::Seen seen;
        seen.dark = m_player.brightness() < DARK;
        if (seen.dark){
            return seen;
        }
        seen.look = m_player.look();
        OrreScreen screen = orre_screen(seen.look.text);
        while (screen == OrreScreen::DELETE_MOVE && m_guard.wants(seen.look.text)){
            const WallClock begin = current_time();
            if (m_player.learn_move(m_guard, seen.look.text)){
                m_stats.moves++;
                m_env.update_stats();
            }
            m_away.store(m_away.load(std::memory_order_relaxed) + (current_time() - begin), std::memory_order_relaxed);
            seen.look = m_player.look();
            screen = orre_screen(seen.look.text);
        }
        if (all){
            for (const OrreLine& line : m_player.read_lines(m_player.view().game())){
                seen.all += line.text + "\n";
            }
        }
        if (above && (screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES)){
            //  (Two looks: something can move in front of it.)
            seen.above = m_player.names_above();
            m_player.press(OrrePress::NOTHING, 300ms);
            m_player.snapshot();
            seen.above += m_player.names_above();
        }
        return seen;
    }
    virtual bool was_dark() override{ return m_dark.take(); }

    virtual void press(const OrreStep& step, const OrreLook& look, bool in_battle) override{
        //  (As in Mt. Battle: a press would close a text that is new, unread.)
        if (
            in_battle && m_not_pressed < 2 && (step.press == OrrePress::A || step.press == OrrePress::B) &&
            orre_screen(look.text) == OrreScreen::OTHER_TEXT && m_player.text_is_gone()
        ){
            m_not_pressed++;
            return;
        }
        m_not_pressed = 0;
        m_player.do_step(step, look.chosen);
    }
    virtual void walk(const OrreWayStep& step) override{
        //  From here on the player does not stand where he stopped.
        stop_writing();
        DarkWatch watch(m_player.view().game(), true);
        const Button a = m_console == OrreConsole::GAMECUBE_APP ? BUTTON_A : BUTTON_B;
        run_until<ProControllerContext>(
            m_env.console, m_context,
            [&](ProControllerContext& context){
                pbf_controller_state(
                    context, step.a ? a : BUTTON_NONE, DPAD_NONE, {step.x, step.y}, {0, 0}, Milliseconds(step.ms)
                );
            },
            {{watch, 50ms}}
        );
        m_context.wait_for_all_requests();
        if (step.a){
            m_context.wait_for(AFTER_A);
        }
    }

    virtual bool choose(const std::string& line) override{
        if (!m_player.choose_words(line)){
            m_env.log("The program could not see if " + line + " is chosen.", COLOR_ORANGE);
            return false;
        }
        m_player.press(OrrePress::A, 900ms);
        return true;
    }
    virtual bool choose_on_map(const std::string& place) override{
        const std::vector<std::string>& places = orre_map_places(m_game);
        OrreMapSearch search;
        std::string last;
        for (int presses = 0; presses < MAP_PRESSES; presses++){
            m_player.snapshot();
            const std::vector<OrreLine> lines = m_player.read_lines(m_player.view().game());
            std::set<std::string> there;
            for (const OrreLine& line : lines){
                for (const std::string& x : places){
                    if (orre_says(line.text, x)){
                        there.insert(x);
                    }
                }
            }
            if (there.size() > 1){
                //  All of them at once: a menu.
                return choose(place);
            }
            if (there.empty()){
                if (last.empty() && presses > 10){
                    return false;
                }
                m_player.press(OrrePress::NOTHING, 400ms);
                continue;
            }
            last = *there.begin();
            if (last == place){
                m_env.log("Goes to " + place + ".", COLOR_BLUE);
                m_player.press(OrrePress::A, 1200ms);
                return true;
            }
            const OrrePress press = search.next(last, place);
            if (press == OrrePress::NOTHING){
                m_env.log(place + " is not on the map, or the way to it was not found.", COLOR_ORANGE);
                return false;
            }
            m_player.press(press, 700ms);
        }
        return false;
    }
    virtual bool menu_opens() override{
        m_player.press_menu(1200ms);
        if (!field_menu_is_open()){
            return false;
        }
        for (int c = 0; c < 4; c++){
            m_player.press(OrrePress::B, 900ms);
            if (!field_menu_is_open()){
                break;
            }
        }
        return true;
    }

    virtual std::string shop(const std::vector<std::pair<std::string, int>>& items) override{
        std::string problem;
        if (!m_player.choose_words("BUY", 6)){
            problem = "BUY could not be chosen";
        }else{
            m_player.press(OrrePress::A, 1500ms);
            for (const auto& [item, count] : items){
                const std::string wrong = buy(item, count);
                if (!wrong.empty()){
                    m_env.log(item + ": " + wrong + ".", COLOR_ORANGE);
                    problem += (problem.empty() ? "" : ", ") + item;
                }
            }
        }
        //  Out of the shop.
        int quiet = 0;
        for (int c = 0; c < 20 && quiet < 2; c++){
            m_player.press(OrrePress::B, 800ms);
            m_player.snapshot();
            quiet = m_player.read_lines(m_player.view().game()).empty() ? quiet + 1 : 0;
        }
        return problem;
    }
    virtual std::string throw_ball(bool second_target, const std::string& first) override{
        std::vector<std::string> balls;
        if (!first.empty()){
            balls.emplace_back(first);
        }
        for (const DqWords& ball : split_words(m_program.BALLS)){
            balls.emplace_back(ball.typed);
        }
        std::string thrown;
        const std::string problem = m_player.throw_ball(balls, second_target, thrown);
        if (problem.empty()){
            m_env.log("Throws a ball: " + thrown + ".", COLOR_BLUE);
        }else{
            m_env.log("No ball was thrown: " + problem + ".", COLOR_ORANGE);
        }
        return problem;
    }
    virtual std::string save() override{
        m_env.log("Saves the game.", COLOR_PURPLE);
        return m_game == OrreGame::XD ? orre_save_with_menu(m_player) : orre_save_here(m_player);
    }
    virtual std::string mt_battle(int level) override;
    virtual std::string back_to_save() override{
        stop_writing();
        story_progress_note("Lost a battle: back to the last save");
        run_resets_count();
        return m_game == OrreGame::XD ? reset() : wait_after_loss();
    }
    virtual std::string ai_plays(const std::string& goal, bool& played) override;

    virtual void ask_player(const std::string& what, const std::string& how) override{
        const std::string text = what + ": " + how;
        m_env.log("Your help is needed. " + text, COLOR_RED);
        story_progress_note("Waits for the player: " + what);
        m_stats.helped++;
        m_env.update_stats();
        m_player.snapshot();
        send_program_notification(
            m_env, m_program.NOTIFICATION_HELP, COLOR_ORANGE,
            "Your help is needed", {{"Auto Story:", text}}, "", *m_player.screen().frame
        );
        m_played.store(false, std::memory_order_relaxed);
        if (m_writes){
            //  He helped just before it too: what he did since then belongs to it.
            return;
        }
        {
            std::lock_guard<std::mutex> lg(m_lock);
            m_recorder = OrreWayRecorder();
            m_recorder.input(now(), 0, 0, false);
        }
        m_writes = true;
        m_env.console.controller().add_input_sniffer(*this);
    }
    virtual bool player_played() override{
        return m_played.exchange(false, std::memory_order_relaxed);
    }
    virtual OrreWay player_is_done() override{
        story_progress_note("");
        std::lock_guard<std::mutex> lg(m_lock);
        return m_recorder.take(now());
    }
    virtual void player_was_busy(WallClock from, WallClock to) override{
        if (!m_writes){
            return;
        }
        std::lock_guard<std::mutex> lg(m_lock);
        m_recorder.busy(from, to);
    }

    virtual void step_begins(const OrreStoryPlace& place, const OrreStoryStep& step) override{
        const OrreStorySegment& segment = *m_segments[place.segment];
        if (m_segment != place.segment){
            m_segment = place.segment;
            const int chapter = chapter_of(place.segment);
            m_env.log("Chapter " + std::to_string(chapter) + ", " + segment.title + " (" + segment.id + ")", COLOR_PURPLE);
            story_progress_part(chapter, segment.id, segment.title, place.segment + 1, m_segments.size(), 0);
            send_program_status_notification(m_env, m_program.NOTIFICATION_STATUS_UPDATE);
        }
        story_progress_step(place.step + 1, segment.steps.size(), step.label);
        story_progress_note("");
        m_env.log(
            "Step " + std::to_string(place.step + 1) + " of " + std::to_string(segment.steps.size()) + ": " + step.label + ".",
            COLOR_PURPLE
        );
        m_env.console.overlay().add_log(step.label);
    }
    virtual void saved(const OrreStoryPlace& next) override{
        m_stats.saves++;
        m_env.update_stats();
        story_progress_saved(m_segment < m_segments.size() ? m_segments[m_segment]->title : "");
        if (next.segment < m_segments.size()){
            m_program.START_PART.set_value(next.segment);
            m_program.START_STEP.set((uint16_t)(next.step + 1));
            request_panel_settings_save();
        }
    }

private:
    virtual void on_command_input(WallClock, const ControllerState& state) override{
        const ProControllerState* pad = dynamic_cast<const ProControllerState*>(&state);
        if (pad == nullptr){
            return;
        }
        const Button a = m_console == OrreConsole::GAMECUBE_APP ? BUTTON_A : BUTTON_B;
        m_played.store(true, std::memory_order_relaxed);
        std::lock_guard<std::mutex> lg(m_lock);
        m_recorder.input(now(), pad->left_joystick.x, pad->left_joystick.y, (pad->buttons & a) != BUTTON_NONE);
    }
    void stop_writing(){
        if (std::exchange(m_writes, false)){
            m_env.console.controller().remove_input_sniffer(*this);
        }
    }

    int chapter_of(size_t segment) const{
        size_t index = 0;
        for (const OrreStoryChapter& chapter : orre_story(m_game).chapters){
            index += chapter.segments.size();
            if (segment < index){
                return chapter.number;
            }
        }
        return 0;
    }
    bool field_menu_is_open(){
        m_player.snapshot();
        std::string all;
        for (const OrreLine& line : m_player.read_lines(m_player.view().game())){
            all += line.text + "\n";
        }
        return orre_field_menu(all);
    }

    std::string buy(const std::string& item, int count);
    std::string reset();
    std::string wait_after_loss();
    std::string leave_mt_battle();

    OrreAutoStory& m_program;
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    OrreAutoStory_Descriptor::Stats& m_stats;
    const OrreGame m_game;
    const OrreConsole m_console;
    OrrePlayer m_player;
    OrreMoveGuard m_guard;
    const std::vector<DqWords> m_favourites;
    const std::vector<const OrreStorySegment*> m_segments;
    size_t m_segment = (size_t)0 - 1;

    //  (The thread of the controller asks for the time too.)
    std::atomic<WallClock::duration> m_away{WallClock::duration::zero()};
    int m_not_pressed = 0;
    double m_ai_cost = 0;

    std::mutex m_lock;
    OrreWayRecorder m_recorder;
    bool m_writes = false;
    std::atomic<bool> m_played{false};

    //  Last: it looks at the pictures from here on.
    DarkWatch m_dark;
    InferenceSession m_session;
};


//  How a shop of these games asks for the number is a guess: one more with up.
std::string OrreAutoStory::Hands::buy(const std::string& item, int count){
    auto pick = [&](const std::vector<OrreLine>& lines){
        for (size_t c = 0; c < lines.size(); c++){
            if (orre_line_has(lines[c], item)){
                return (int)c;
            }
        }
        return -1;
    };
    //  A list can be longer than what is on the screen.
    bool found = false;
    for (int c = 0; c < 5 && !found; c++){
        found = m_player.choose_line(pick);
        if (!found){
            for (int down = 0; down < 5; down++){
                m_player.press(OrrePress::DOWN, 250ms);
            }
        }
    }
    if (!found){
        return "it was not found in the shop";
    }
    m_player.press(OrrePress::A, 1000ms);
    for (int c = 1; c < count; c++){
        m_player.press(OrrePress::UP, 200ms);
    }
    m_player.press(OrrePress::A, 1000ms);
    for (int c = 0; c < 6; c++){
        m_player.snapshot();
        const std::string text = m_player.read(m_player.view().game());
        if (orre_says(text, "enough money") || orre_says(text, "can't afford") || orre_says(text, "no room")){
            m_player.press(OrrePress::B, 900ms);
            return "the shop says \"" + orre_one_line(text) + "\"";
        }
        if (!orre_is_question(text) && !orre_says(text, "thank")){
            break;
        }
        m_player.press(OrrePress::A, 900ms);
    }
    return "";
}


std::string OrreAutoStory::Hands::reset(){
    using Press = ColosseumStart::Press;
    //  B, X and START together: back to the title.
    const bool app = m_console == OrreConsole::GAMECUBE_APP;
    pbf_press_button(m_context, (app ? BUTTON_B | BUTTON_X : BUTTON_Y | BUTTON_A) | BUTTON_PLUS, 1500ms, 2500ms);
    m_context.wait_for_all_requests();
    ColosseumStart start(true, current_time());
    while (true){
        m_player.snapshot();
        const std::string text = m_player.read(m_player.view().game());
        const Press press = start.next(text, m_player.brightness() < DARK, current_time());
        if (!start.problem().empty()){
            return start.problem();
        }
        switch (press){
        case Press::NOTHING:    m_player.press(OrrePress::NOTHING, 400ms); break;
        case Press::A:          m_player.press(OrrePress::A, 600ms); break;
        case Press::B:          m_player.press(OrrePress::B, 600ms); break;
        case Press::START:      m_player.press_start(900ms); break;
        case Press::STORY_MODE: choose("STORY MODE"); break;
        case Press::CONTINUE:
            if (!choose("CONTINUE")){
                return "CONTINUE could not be chosen";
            }
            start.continued(current_time());
            break;
        case Press::WALK:
            m_dark.take();
            return "";
        }
    }
}

std::string OrreAutoStory::Hands::wait_after_loss(){
    //  The words about it, the dark, and the player stands somewhere else.
    const WallClock limit = current_time() + LOADING_LIMIT;
    WallClock quiet = current_time();
    std::string last;
    int same = 0;
    while (current_time() < limit){
        m_player.snapshot();
        const bool dark = m_player.brightness() < DARK;
        const std::string words = dark ? "" : m_player.read(m_player.view().text());
        const bool text = orre_screen(words) != OrreScreen::NOTHING;
        if (dark || text){
            quiet = current_time();
        }
        if (text){
            //  (What stays can be something in the scenery.)
            same = words == last ? same + 1 : 0;
            last = words;
            if (same >= 8 && same % 8 == 0 && menu_opens()){
                m_dark.take();
                return "";
            }
            m_player.press(OrrePress::B, 700ms);
            continue;
        }
        if (current_time() - quiet > 4s && menu_opens()){
            m_dark.take();
            return "";
        }
        m_player.press(OrrePress::NOTHING, 400ms);
    }
    return "the player could not walk again";
}


std::string OrreAutoStory::Hands::mt_battle(int level){
    OrreMtBattle::Goals goals;
    goals.level = level;
    goals.level_after_area = true;
    goals.losses_in_a_row = 3;
    OrreMtBattle climb(m_favourites, goals, now());
    bool asked = false;
    while (true){
        const OrreStoryTask::Seen seen = look(false, false);
        const OrreMtBattle::Next next = climb.next(seen.look, now());
        if (asked && climb.in_battle()){
            asked = false;
            story_progress_note("");
        }
        for (const std::string& remark : climb.remarks()){
            m_env.log(remark, COLOR_BLUE);
        }
        switch (next.action){
        case OrreMtBattle::Action::PRESS:
            press(next.step, seen.look, climb.in_battle());
            break;
        case OrreMtBattle::Action::WALK:
            m_player.walk(next.leg.x(), next.leg.y(), Milliseconds(next.leg.ms), 900ms);
            break;
        case OrreMtBattle::Action::SAVE:
            //  (Not asked for.)
            climb.saved("", now());
            break;
        case OrreMtBattle::Action::ASK_FOR_HELP:
            ask_player("The next trainer of Mt. Battle", "Walk to him and talk to him. When the battle begins, the program goes on.");
            asked = true;
            //  (That way is not remembered.)
            stop_writing();
            break;
        case OrreMtBattle::Action::STOP:
            m_dark.take();
            story_progress_note("");
            return climb.level_is_reached() ? leave_mt_battle() : climb.reason();
        }
    }
}

std::string OrreAutoStory::Hands::leave_mt_battle(){
    const WallClock limit = current_time() + LOADING_LIMIT;
    WallClock quiet = current_time();
    while (current_time() < limit){
        const OrreStoryTask::Seen seen = look(false, false);
        int area = 0;
        const MtBattleWords words = mt_battle_words(seen.look.text, area);
        if (seen.dark || words != MtBattleWords::NOTHING){
            quiet = current_time();
        }
        switch (words){
        case MtBattleWords::NOTHING:
            if (current_time() - quiet > 5s && menu_opens()){
                m_dark.take();
                return "";
            }
            m_player.press(OrrePress::NOTHING, 400ms);
            break;
        case MtBattleWords::NEXT_AREA:
            if (!choose("STOP")){
                m_player.press(OrrePress::B, 900ms);
            }
            break;
        case MtBattleWords::TELEPORT:
        case MtBattleWords::QUIT:
            m_player.press(OrrePress::A, 900ms);
            break;
        default:
            m_player.press(orre_is_question(seen.look.text) ? OrrePress::A : OrrePress::B, 700ms);
            break;
        }
    }
    return "the program did not get back to the counter";
}


std::string OrreAutoStory::Hands::ai_plays(const std::string& goal, bool& played){
    using ClaudePlays::GameId;
    played = false;
    if (m_game == OrreGame::COLOSSEUM && m_console == OrreConsole::GAMECUBE_APP){
        return "it does not know the buttons of this game in the GameCube app yet";
    }
    const double left = m_program.AI_MAX_COST - m_ai_cost;
    if (left <= 0){
        return "it may not cost more in this run";
    }
    stop_writing();
    const ClaudePlays::GameRescueResult result = ClaudePlays::play_game_rescue(
        m_env, m_context,
        m_game == OrreGame::COLOSSEUM ? GameId::POKEMON_COLOSSEUM :
            m_console == OrreConsole::GAMECUBE_APP ? GameId::POKEMON_XD : GameId::GAMECUBE,
        Language::English, goal, left, AI_ACTIONS, AI_TIME, "Auto Story"
    );
    played = result.actions > 0 || result.reached || result.cost_usd > 0;
    m_ai_cost += result.cost_usd;
    m_dark.take();
    return result.reached ? "" : result.note.empty() ? "it did not say why" : result.note;
}



//
//  The program
//

OrreAutoStory_Descriptor::OrreAutoStory_Descriptor(OrreGame game)
    : SingleSwitchProgramDescriptor(
        game == OrreGame::XD ? "PokemonXD:AutoStory" : "PokemonColosseum:AutoStory",
        orre_game_name(game), "Auto Story",
        "",
        "Play the story from a new game to the credits. It asks for your help where it does not know the way, and remembers it.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        //  To show it a way.
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
    , m_game(game)
{}

std::unique_ptr<StatsTracker> OrreAutoStory_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> OrreAutoStory_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<OrreAutoStory>(m_game);
}


OrreAutoStory::OrreAutoStory(OrreGame game)
    : m_game(game)
    , HOW_TO(
        "<b>Before you start:</b> the game must be in English. For a new game, wait at the title. Otherwise load your save "
        "and stand where you saved, with every menu closed.<br><br>"
        "The program walks, talks, battles, heals and saves. Where it does not know the way it looks for it, or asks you: "
        "walk there with your keyboard or controller on this computer. It remembers the way for the next time.<br><br>"
        "<b>It saves over your save.</b> After a lost battle it goes on from there. "
        "What it does in every part, and how to help it, is in "
        "<a href=\"https://github.com/MajorLOL/AIPlaysAll/blob/main/docs/ORRE-AUTOSTORY.md\">the guide</a>.<br><br>"
        "Experimental: not tried on a console yet. Stay with it."
    )
    , CONSOLE(
        "<b>What the game runs on:</b>",
        {
            {OrreConsole::GAMECUBE_APP, "gamecube-app", "Switch 2, the GameCube app of Nintendo Switch Online"},
            {OrreConsole::GAMECUBE,     "gamecube",     "GameCube, with a BlueRetro adapter"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        game == OrreGame::XD ? OrreConsole::GAMECUBE_APP : OrreConsole::GAMECUBE
    )
    , START_PART(
        "<b>Start with this part:</b><br>After every save the program sets this and the step below, so that you can stop "
        "and go on later.",
        parts_of(game), LockMode::LOCK_WHILE_RUNNING, 0
    )
    , START_STEP(
        "<b>Start with this step of it:</b><br>1 is its beginning.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 200
    )
    , END_PART(
        "<b>Stop after this part:</b>",
        parts_of(game), LockMode::LOCK_WHILE_RUNNING, orre_story(game).segments().size() - 1
    )
    , EXTRAS(
        "<b>Also what the story can do without:</b><br>Items on the way, more training and more healing. They make the "
        "battles easier.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , MOVES(
        false,
        "<b>Moves to use:</b><br>As the game writes them, the best one first, with a comma between them. A Pokemon "
        "that has none of them uses the move that is chosen already. A move without PP is left out.",
        LockMode::LOCK_WHILE_RUNNING,
        game == OrreGame::XD ? "Thunderbolt, Thunder, Psychic, Bite" : "Psychic, Psybeam, Confusion, Bite",
        "Surf, Earthquake, Psychic"
    )
    , LEARN(
        "<b>Learn new moves:</b><br>Off: a Pokemon that has four moves never learns another one. On: it forgets a move "
        "for the new one, but never one of the moves to use or to keep.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , KEEP(
        false,
        "<b>Moves to keep:</b><br>These are never forgotten either. With a comma between them.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Cut, Protect, Rain Dance"
    )
    , BALLS(
        false,
        "<b>Balls for Shadow Pokemon:</b><br>As the game writes them, with a comma between them. It throws the first one "
        "that is in the bag. (LUGIA gets the Master Ball, SUICUNE a Net Ball.) The program only snags the few Shadow Pokemon "
        "that help with the story.",
        LockMode::LOCK_WHILE_RUNNING,
        "ULTRA BALL, GREAT BALL, POKE BALL", "ULTRA BALL, GREAT BALL"
    )
    , MAX_LOSSES(
        "<b>Stop when the same battle is lost so many times:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        3, 1, 100
    )
    , DISC(
        "<b>A copy of your own disc (not needed):</b><br>An .iso, .gcm or .ciso file. The program reads the walls and doors of the "
        "rooms in it and works out ways, so that it asks you less. Nothing of it is kept or sent.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "GameCube disc (*.iso *.gcm *.ciso)", "No disc"
    )
    , AI_HELPS(
        "<b>Ask an AI before you:</b><br>Where the program does not know the way, the AI of the AI Assistant looks for it "
        "first. That can be Claude, ChatGPT, or another one that sees pictures and uses tools.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , AI_MAX_COST(
        "<b>The AI may cost (US dollars):</b><br>In one run, estimated from the public prices. A model on your own computer "
        "costs nothing.",
        LockMode::LOCK_WHILE_RUNNING,
        2.00, 0.01, 100
    )
    , NOTIFICATION_HELP("Your help is needed", true, true, ImageAttachmentMode::JPG, {"Notifs"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_HELP,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CONSOLE);
    PA_ADD_OPTION(START_PART);
    PA_ADD_OPTION(START_STEP);
    PA_ADD_OPTION(END_PART);
    PA_ADD_OPTION(EXTRAS);
    PA_ADD_OPTION(MOVES);
    PA_ADD_OPTION(LEARN);
    PA_ADD_OPTION(KEEP);
    PA_ADD_OPTION(BALLS);
    PA_ADD_OPTION(MAX_LOSSES);
    PA_ADD_OPTION(DISC);
    PA_ADD_OPTION(AI_HELPS);
    PA_ADD_OPTION(AI_MAX_COST);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void OrreAutoStory::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    OrreAutoStory_Descriptor::Stats& stats = env.current_stats<OrreAutoStory_Descriptor::Stats>();

    const OrreStory& story = orre_story(m_game);
    const std::vector<const OrreStorySegment*> segments = story.segments();
    OrreStoryPlan plan;
    plan.first = {START_PART.current_value(), (size_t)START_STEP - 1};
    plan.last_segment = END_PART.current_value();
    plan.favourites = split_words(MOVES);
    plan.optional = EXTRAS;
    plan.most_losses = MAX_LOSSES;
    if (plan.first.segment > plan.last_segment){
        throw UserSetupError(env.logger(), "The part to start with comes after the part to stop at.");
    }
    if (plan.first.step >= segments[plan.first.segment]->steps.size()){
        throw UserSetupError(
            env.logger(),
            "This part has " + std::to_string(segments[plan.first.segment]->steps.size()) + " steps. Choose step 1 for its beginning."
        );
    }

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (!context->is_ready()){
        throw UserSetupError(env.logger(), "Controller is not ready.");
    }

    std::unique_ptr<OrreDisc> disc;
    std::unique_ptr<OrreDiscWays> ways;
    const std::string path = DISC;
    if (!path.empty()){
        std::string problem;
        disc = OrreDisc::open(Filesystem::Path(path), problem);
        if (!disc){
            throw UserSetupError(env.logger(), "The copy of the disc: " + problem);
        }
        if (disc->game() != m_game){
            throw UserSetupError(env.logger(), "The copy of the disc is of the other game (" + disc->game_code() + ").");
        }
        env.log("Reads the rooms from the copy of the disc (" + disc->game_code() + ").", COLOR_BLUE);
        ways = std::make_unique<OrreDiscWays>(
            [&](const std::string& room){
                std::string wrong;
                std::shared_ptr<const OrreRoom> ret = disc->room(room, wrong);
                if (!ret){
                    env.log(room + ": " + wrong, COLOR_ORANGE);
                }
                return ret;
            },
            m_game == OrreGame::XD ? OrreMotionRules::pokemon_xd() : OrreMotionRules::colosseum(), errors_of(m_game),
            [&]{ context.throw_if_cancelled(); }
        );
    }

    plan.ai = AI_HELPS;
    if (plan.ai){
        const std::string why_not = ClaudePlays::why_no_game_rescue(context);
        if (!why_not.empty()){
            plan.ai = false;
            env.log("The AI cannot help in this run: " + why_not, COLOR_ORANGE);
        }
    }

    std::string damaged;
    OrreWayBook book(
        SETTINGS_PATH() + "OrreWays/" + (m_game == OrreGame::XD ? "PokemonXD.json" : "PokemonColosseum.json"), &damaged
    );
    if (!damaged.empty()){
        env.log(damaged, COLOR_ORANGE);
    }
    env.log("Knows " + std::to_string(book.size()) + " ways of this story.", COLOR_BLUE);

    StoryProgressScope progress(orre_game_name(m_game) + ": Auto Story", {});
    RunResetsScope resets("Auto Story", (int)MAX_LOSSES);

    Hands hands(*this, env, context, stats);
    OrreStoryRun run(story, m_game, plan, hands, book, ways.get());
    const std::string problem = run.play([&](const OrreStoryRun::Counts& counts){
        stats.parts = counts.segments;
        stats.lost = counts.losses;
        stats.ways = counts.learned;
        stats.snagged = counts.snagged;
        env.update_stats();
    });
    if (!problem.empty()){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, problem, env.console);
    }
    const std::string done = plan.last_segment + 1 == segments.size()
        ? "The story is done."
        : "Done up to and with: " + segments[plan.last_segment]->title + ".";
    env.log(done, COLOR_PURPLE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, done);
}



//
//  Tests
//

namespace{

class Test_PokemonOrre_Map : public UnitTest{
public:
    Test_PokemonOrre_Map()
        : UnitTest("AIPlaysAll::PokemonOrre - to every place on a map")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        //  Where the places are, and a press goes to the next one in that direction.
        for (OrreGame game : {OrreGame::COLOSSEUM, OrreGame::XD}){
            const std::vector<std::string>& places = orre_map_places(game);
            auto at = [](size_t index){
                return std::pair<int, int>((int)(index * 37 % 11), (int)(index * 23 % 7));
            };
            auto go = [&](size_t from, OrrePress press){
                size_t best = from;
                int best_away = 1000;
                for (size_t c = 0; c < places.size(); c++){
                    const int right = at(c).first - at(from).first;
                    const int down = at(c).second - at(from).second;
                    const int along =
                        press == OrrePress::RIGHT ? right : press == OrrePress::LEFT ? -right :
                        press == OrrePress::DOWN ? down : -down;
                    const int aside = press == OrrePress::RIGHT || press == OrrePress::LEFT ? std::abs(down) : std::abs(right);
                    if (along > 0 && aside <= along && along + 2 * aside < best_away){
                        best = c;
                        best_away = along + 2 * aside;
                    }
                }
                return best;
            };
            for (size_t to = 0; to < places.size(); to++){
                OrreMapSearch search;
                size_t here = 0;
                int presses = 0;
                while (here != to && presses < MAP_PRESSES){
                    const OrrePress press = search.next(places[here], places[to]);
                    if (press == OrrePress::NOTHING){
                        return "it gives up before it is at " + places[to];
                    }
                    here = go(here, press);
                    presses++;
                }
                if (here != to){
                    return "it does not find " + places[to];
                }
            }
            //  A place that is not there ends too.
            OrreMapSearch search;
            size_t here = 0;
            int presses = 0;
            for (; presses < 200; presses++){
                const OrrePress press = search.next(places[here], "NOWHERE");
                if (press == OrrePress::NOTHING){
                    break;
                }
                here = go(here, press);
            }
            if (presses == 200){
                return std::string("it looks for a place that is not there for ever");
            }
        }
        return true;
    }
};

}   //  namespace


void add_tests_PokemonOrreAutoStory(UnitTestDatabase& database){
    database.add<Test_PokemonOrre_Map>();
}



}
}
