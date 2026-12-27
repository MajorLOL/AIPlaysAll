/*  Battle Tower
 *
 *  From: https://github.com/MajorLOL/AIPlaysAll
 *
 *  Nobody could look up what the attendants of the Battle Tower say, or in which order they ask. So
 *  outside the battles this goes by what is on the screen: A for a dialogue box or a list (the first answer
 *  is the one that goes on), and the list of Pokemon where the team is picked is found by the HP on its rows.
 *
 *  The way through the menus of a battle is that of dayfine/GamePilot (MIT, battle_catch_steps.ml): the list
 *  of Pokemon follows the order of the battle, and a move that does not start leaves the list of moves open.
 *
 */

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/PrettyPrint.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Programs/NintendoSwitch_GameEntry.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_SelectionArrow.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleHudReader.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_MoveListReader.h"
#include "PokemonBDSP_BattleTower.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using namespace Pokemon;
using namespace BattleTowerLogic;
using namespace std::chrono_literals;


BattleTower_Descriptor::BattleTower_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonBDSP:BattleTower",
        STRING_POKEMON + " BDSP", "Battle Tower",
        "",
        "Win BP in the Battle Tower: single battles against the game's own Trainers, with your team. "
        "Experimental: not tried on a Switch yet.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}
class BattleTower_Descriptor::Stats : public StatsTracker{
public:
    Stats()
        : m_battles(m_stats["Battles"])
        , m_wins(m_stats["Wins"])
        , m_losses(m_stats["Losses"])
        , m_unclear(m_stats["Unclear"])
        , m_sets(m_stats["Sets"])
        , m_errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Wins");
        m_display_order.emplace_back("Losses");
        m_display_order.emplace_back("Unclear", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Sets");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    void set(const TowerRecord& record){
        m_battles = record.battles();
        m_wins = record.wins();
        m_losses = record.losses();
        m_unclear = record.unclear();
        m_sets = record.sets();
    }
    std::atomic<uint64_t>& m_battles;
    std::atomic<uint64_t>& m_wins;
    std::atomic<uint64_t>& m_losses;
    std::atomic<uint64_t>& m_unclear;
    std::atomic<uint64_t>& m_sets;
    std::atomic<uint64_t>& m_errors;
};
std::unique_ptr<StatsTracker> BattleTower_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}


static const IntegerEnumDropdownDatabase& move_order_database(){
    static const IntegerEnumDropdownDatabase database = []{
        IntegerEnumDropdownDatabase ret;
        const std::vector<MoveOrder> orders = all_move_orders();
        for (size_t c = 0; c < orders.size(); c++){
            std::string slug;
            for (size_t move : orders[c]){
                slug += std::to_string(move + 1);
            }
            ret.add(c, slug, to_string(orders[c]), true);
        }
        return ret;
    }();
    return database;
}


BattleTower::BattleTower()
    : HOW_TO(
        "<b>How it works:</b><br>1. Put the three Pok\u00e9mon that you want to use first in your party: healthy, at level 50 or "
        "higher, and not Legendary."
        "<br>2. In the Battle Tower, stand in front of the attendant behind the middle counter (single battles) and face "
        "her. Then start this program."
        "<br>It prefers super effective moves, and otherwise follows your order of moves below. The game only shows what is "
        "super effective against Pok\u00e9mon that your Pok\u00e9dex knows. The program never switches by choice, so a strong team "
        "matters most."
        "<br><b>What is a guess:</b> what the attendants ask, and who won a battle, which follows from the HP bars. If the "
        "program gets stuck at the counter, play on to your first battle yourself and start it there."
    )
    , GO_HOME_WHEN_DONE(false)
    , LANGUAGE(
        "<b>Game Language:</b><br>To read what the game says about each move, such as \"Super effective\". "
        "With \"None\" the program only follows your order of moves.",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , START(
        "<b>Start:</b><br>Where you are in the game when you start the program.",
        {
            {Start::AT_THE_COUNTER, "counter", "At the counter"},
            {Start::IN_A_BATTLE, "battle", "In a battle"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Start::AT_THE_COUNTER
    )
    , WON_IN_SET(
        "<b>Already Won in This Set:</b><br>Only for a start in a battle: how many of the seven battles you have already won.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 6
    )
    , MOVE_ORDER0(
        "<b>Order of Moves, First Pok\u00e9mon:</b><br>Which move to use first when several are equally good. "
        "1 is the top one. Put moves that do no damage last.",
        move_order_database(), LockMode::UNLOCK_WHILE_RUNNING, 0
    )
    , MOVE_ORDER1(
        "<b>Order of Moves, Second Pok\u00e9mon:</b>",
        move_order_database(), LockMode::UNLOCK_WHILE_RUNNING, 0
    )
    , MOVE_ORDER2(
        "<b>Order of Moves, Third Pok\u00e9mon:</b>",
        move_order_database(), LockMode::UNLOCK_WHILE_RUNNING, 0
    )
    , SETS(
        "<b>Sets:</b><br>Stop after this many sets of seven won battles. 0 = no limit.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0
    )
    , STOP_AT_LOSS(
        "<b>Stop When the Streak Ends:</b><br>Stop after a lost battle. Otherwise the program starts over at the counter.",
        LockMode::UNLOCK_WHILE_RUNNING,
        true
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(LANGUAGE);
    PA_ADD_OPTION(START);
    PA_ADD_OPTION(WON_IN_SET);
    PA_ADD_OPTION(MOVE_ORDER0);
    PA_ADD_OPTION(MOVE_ORDER1);
    PA_ADD_OPTION(MOVE_ORDER2);
    PA_ADD_OPTION(SETS);
    PA_ADD_OPTION(STOP_AT_LOSS);
    PA_ADD_OPTION(NOTIFICATIONS);
}




namespace{

enum class TowerScreen{
    NOTHING,        //  Nothing that this program knows.
    BATTLE_MENU,
    MOVE_LIST,
    BATTLE_TEXT,    //  The long text box of a battle.
    TEXT,           //  The short one, of people.
    ARROW,          //  A list with the arrow in it, such as Yes/No.
    BLACK,
};

//  The last thing that was seen of an HP bar.
class SeenBar{
public:
    void add(const std::optional<double>& hp, WallClock timestamp){
        if (!hp){
            return;
        }
        m_seen = timestamp;
        //  A plate that slides in has no bar yet for a moment.
        m_empty_frames = *hp < EMPTY ? m_empty_frames + 1 : 0;
        if (m_empty_frames == 0 || m_empty_frames >= 4){
            m_hp = *hp;
        }
    }
    bool is_empty() const{ return m_hp && *m_hp < EMPTY; }  //  The last time it was seen.
    bool shown_after(WallClock timestamp) const{ return m_seen > timestamp; }

private:
    static constexpr double EMPTY = 0.006;  //  Two pixels of the bar.

    std::optional<double> m_hp;
    size_t m_empty_frames = 0;
    WallClock m_seen = WallClock::min();
};
struct SeenBars{
    SeenBar own;
    SeenBar opponent;
};

//  Follows the HP bars and stops when one of the known screens stays for a moment.
class TowerWatcher : public VisualInferenceCallback{
public:
    TowerWatcher(VideoOverlay& overlay, SeenBars& bars, std::set<TowerScreen> wanted = {})
        : VisualInferenceCallback("TowerWatcher")
        , m_arrow(overlay, {0.36, 0.10, 0.60, 0.72}, COLOR_YELLOW)
        , m_bars(bars)
        , m_wanted(std::move(wanted))
    {}

    TowerScreen screen() const{ return m_screen; }

    virtual void make_overlays(VideoOverlaySet& items) const override{
        add_battle_hud_overlays(items, COLOR_RED);
        add_move_list_overlays(items, COLOR_BLUE);
        m_battle_text.make_overlays(items);
        m_text.make_overlays(items);
        m_arrow.make_overlays(items);
    }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        const BattleHud hud = read_battle_hud(frame);
        m_bars.own.add(hud.own, timestamp);
        m_bars.opponent.add(hud.opponent, timestamp);

        const TowerScreen now = read_screen(frame);
        if (now != m_screen){
            m_screen = now;
            m_since = timestamp;
        }
        if (now == TowerScreen::NOTHING || (!m_wanted.empty() && !m_wanted.contains(now))){
            return false;
        }
        return timestamp - m_since >= 250ms;
    }

private:
    TowerScreen read_screen(const ImageViewRGB32& frame){
        if (is_move_list(frame)){
            return TowerScreen::MOVE_LIST;
        }
        if (read_battle_menu_row(frame)){
            return TowerScreen::BATTLE_MENU;
        }
        if (m_black.detect(frame)){
            return TowerScreen::BLACK;
        }
        if (m_battle_text.detect(frame)){
            return TowerScreen::BATTLE_TEXT;
        }
        if (m_arrow.detect(frame)){
            return TowerScreen::ARROW;
        }
        if (m_text.detect(frame)){
            return TowerScreen::TEXT;
        }
        return TowerScreen::NOTHING;
    }

    BlackScreenDetector m_black;
    BattleDialogDetector m_battle_text;
    ShortDialogDetector m_text;
    SelectionArrowFinder m_arrow;
    SeenBars& m_bars;
    const std::set<TowerScreen> m_wanted;
    TowerScreen m_screen = TowerScreen::NOTHING;
    WallClock m_since = WallClock::min();
};

bool is_same_hp(const std::optional<double>& hp0, const std::optional<double>& hp1){
    return hp0.has_value() == hp1.has_value() && (!hp0 || std::abs(*hp0 - *hp1) < 0.005);
}

const char* const HOW_TO_GO_ON =
    " Play on to the menu of your next battle yourself, and start this program there with \"In a battle\".";

}




//  One run of the program.
class BattleTower::Run{
public:
    Run(BattleTower& options, SingleSwitchProgramEnvironment& env, ProControllerContext& context)
        : m_options(options)
        , m_env(env)
        , m_context(context)
        , m_stats(env.current_stats<BattleTower_Descriptor::Stats>())
        , m_record(options.START == Start::IN_A_BATTLE ? (size_t)options.WON_IN_SET : 0)
        , m_at_counter(options.START == Start::AT_THE_COUNTER)
    {}

    void play(){
        while (go_to_battle()){
            m_record.battle_started();
            const BattleResult result = battle();
            m_record.battle_ended(result);
            m_env.log(
                "Battle " + std::to_string(m_record.battles()) + ": " + to_string(result) + ". Streak: " +
                std::to_string(m_record.streak()) + ". Won in this set: " + std::to_string(m_record.won_in_set()) + ".",
                result == BattleResult::WON ? COLOR_BLUE : COLOR_ORANGE
            );
            show_stats();
            m_at_counter = true;
            if (should_stop()){
                finish_talking();
                return;
            }
        }
    }

private:
    bool should_stop() const{
        return m_record.should_stop(m_options.SETS, m_options.STOP_AT_LOSS);
    }
    void show_stats(){
        m_stats.set(m_record);
        m_env.update_stats();
        send_program_status_notification(m_env, m_options.NOTIFICATION_STATUS_UPDATE);
    }

    [[noreturn]] void fail(const std::string& message){
        m_stats.m_errors++;
        m_env.update_stats();
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, message, m_env.console);
    }

    void press_a(){
        pbf_press_button(m_context, BUTTON_A, 120ms, 400ms);
        m_context.wait_for_all_requests();
    }
    void press_b(){
        pbf_press_button(m_context, BUTTON_B, 120ms, 400ms);
        m_context.wait_for_all_requests();
    }
    //  Through the texts of a battle, with an eye on the HP bars all the time.
    void pass_battle_text(){
        TowerWatcher watcher(m_env.console.overlay(), m_bars, {
            TowerScreen::BATTLE_MENU, TowerScreen::MOVE_LIST, TowerScreen::TEXT, TowerScreen::ARROW, TowerScreen::BLACK
        });
        run_until<ProControllerContext>(
            m_env.console, m_context,
            [](ProControllerContext& context){
                for (int c = 0; c < 6; c++){
                    pbf_press_button(context, BUTTON_B, 80ms, 420ms);
                }
            },
            {watcher}
        );
        m_context.wait_for_all_requests();
    }
    void move_down(int rows){
        for (; rows > 0; rows--){
            pbf_press_dpad(m_context, DPAD_DOWN, 80ms, 250ms);
        }
        for (; rows < 0; rows++){
            pbf_press_dpad(m_context, DPAD_UP, 80ms, 250ms);
        }
        m_context.wait_for_all_requests();
    }

    //  Which known screen comes up. "wanted" empty = any.
    TowerScreen wait_for_screen(Milliseconds timeout, std::set<TowerScreen> wanted = {}){
        m_context.wait_for_all_requests();
        TowerWatcher watcher(m_env.console.overlay(), m_bars, std::move(wanted));
        const int ret = wait_until(m_env.console, m_context, timeout, {watcher});
        return ret == 0 ? watcher.screen() : TowerScreen::NOTHING;
    }

    //  The HP of the Pokemon in the list, if there is one on the screen. It reads all text there is, so this is
    //  slow (some tenths of a second).
    std::vector<HpNumbers> read_pokemon_list(){
        m_context.wait_for_all_requests();
        const VideoSnapshot frame = m_env.console.video().snapshot();
        if (!frame){
            return {};
        }
        const std::string text = OCR::ocr_read(Language::English, frame, OCR::PageSegMode::SINGLE_BLOCK);
        const std::vector<HpNumbers> rows = parse_hp_numbers(text);
        if (rows.size() < 2){
            return {};
        }
        std::string line;
        for (const HpNumbers& row : rows){
            line += " " + std::to_string(row.now) + "/" + std::to_string(row.full);
        }
        m_env.log("The list of Pokemon is open. HP:" + line);
        return rows;
    }


    //  ---- Between the battles ----

    //  Goes on until the next battle. Returns false if the program should stop instead.
    bool go_to_battle(){
        const size_t MAX_TRIES = 12;
        const WallClock start = current_time();
        size_t tries = 0;
        size_t picked = 0;
        while (true){
            const WallClock before = current_time();
            const TowerScreen screen = wait_for_screen(3s);
            if (current_time() - start > 8min){
                fail(std::string("No battle started within 8 minutes.") + HOW_TO_GO_ON);
            }
            switch (screen){
            case TowerScreen::BATTLE_MENU:
            case TowerScreen::MOVE_LIST:
                return true;
            case TowerScreen::BATTLE_TEXT:
                tries = 0;
                pass_battle_text();
                continue;
            case TowerScreen::BLACK:
                m_context.wait_for(500ms);
                continue;
            default:;
            }

            //  The last battle can still be on the screen, or the next one already.
            if (m_bars.own.shown_after(before) || m_bars.opponent.shown_after(before)){
                if (screen != TowerScreen::NOTHING){
                    press_b();
                }
                continue;
            }

            const std::vector<HpNumbers> rows = read_pokemon_list();
            if (!m_at_counter && rows.size() >= 2){
                //  Started in a battle where one of ours has to be sent in.
                return true;
            }
            if (rows.size() >= TEAM_SIZE){
                if (!m_record.team_picked()){
                    m_env.log("The team is asked for again, so the last set is over. Counting from here.", COLOR_ORANGE);
                }
                show_stats();
                if (should_stop()){
                    pbf_mash_button(m_context, BUTTON_B, 5s);
                    m_context.wait_for_all_requests();
                    return false;
                }
                if (picked++ == 2){
                    fail(std::string("The Battle Tower keeps asking for the team.") + HOW_TO_GO_ON);
                }
                pick_team(rows.size());
                tries = 0;
                continue;
            }

            if (screen != TowerScreen::NOTHING){
                tries = 0;
                press_a();
                continue;
            }

            if (++tries > MAX_TRIES){
                if (!m_at_counter){
                    fail("There is no battle on the screen. To start at the counter, set \"Start\" to \"At the counter\".");
                }
                if (m_record.battles() > 0){
                    fail(std::string("Nothing on the screen that this program knows, and pressing A does not help.") + HOW_TO_GO_ON);
                }
                fail(
                    "Nothing on the screen that this program knows, and pressing A does not help. Stand in front of the attendant "
                    "behind the middle counter and face her."
                );
            }
            if (m_at_counter){
                press_a();
            }
        }
    }

    //  In front of the list where the Pokemon for the next set are picked, with the cursor on the first one.
    //  "rows": how many Pokemon are in it.
    void pick_team(size_t rows){
        m_env.log("Picking the first three of the party.");
        const bool has_text = is_text_shown();
        bool has_options = false;
        for (size_t c = 0; c < TEAM_SIZE; c++){
            if (c > 0){
                move_down(1);
            }
            press_a();
            if (wait_for_screen(1500ms, {TowerScreen::ARROW}) == TowerScreen::ARROW){
                has_options = true;
                press_a();
            }
            m_context.wait_for(500ms);
        }

        //  Now the cursor may have gone to the button that confirms by itself.
        if (confirm_team(has_text)){
            return;
        }
        //  Or it stayed, and without a list of options that A has taken the third one out again.
        if (!has_options && confirm_team(has_text)){
            return;
        }
        pbf_press_button(m_context, BUTTON_PLUS, 120ms, 1000ms);
        if (is_team_accepted(has_text)){
            return;
        }
        //  Or the button is below the list.
        move_down((int)(rows - TEAM_SIZE + 1));
        for (int c = 0; c < 3; c++){
            if (confirm_team(has_text)){
                return;
            }
            move_down(1);
        }
        fail(std::string("Could not confirm the three Pokemon.") + HOW_TO_GO_ON);
    }
    bool confirm_team(bool has_text){
        press_a();
        return is_team_accepted(has_text);
    }
    bool is_text_shown(){
        const VideoSnapshot frame = m_env.console.video().snapshot();
        return frame && ShortDialogDetector().detect(frame);
    }
    //  Whether the list has gone away. Answers what is asked about the team, and closes the options of a Pokemon.
    //  "has_text": the list had a text below it from the start.
    bool is_team_accepted(bool has_text){
        for (int c = 0; c < 4; c++){
            const TowerScreen screen = wait_for_screen(1500ms);
            if (screen == TowerScreen::BLACK || screen == TowerScreen::BATTLE_TEXT){
                return true;
            }
            const bool arrow = screen == TowerScreen::ARROW;
            if (is_text_shown() && (arrow || !has_text)){
                press_a();
                continue;
            }
            if (arrow){
                press_b();
                return false;
            }
            break;
        }
        return read_pokemon_list().size() < TEAM_SIZE;
    }

    //  After the last battle: answer what is still asked, until nobody says anything.
    void finish_talking(){
        const WallClock deadline = current_time() + 3min;
        while (current_time() < deadline){
            const WallClock before = current_time();
            switch (wait_for_screen(8s)){
            case TowerScreen::NOTHING:
                if (m_bars.own.shown_after(before) || m_bars.opponent.shown_after(before)){
                    continue;
                }
                return;
            case TowerScreen::BATTLE_MENU:
            case TowerScreen::MOVE_LIST:
                m_env.log("The next battle has already started. It is yours.", COLOR_ORANGE);
                return;
            case TowerScreen::BATTLE_TEXT:
                pass_battle_text();
                break;
            case TowerScreen::BLACK:
                m_context.wait_for(500ms);
                break;
            default:
                if (read_pokemon_list().size() >= TEAM_SIZE){
                    pbf_mash_button(m_context, BUTTON_B, 5s);
                    m_context.wait_for_all_requests();
                    return;
                }
                press_a();
            }
        }
    }


    //  ---- In a battle ----

    BattleResult battle(){
        m_bars = SeenBars();
        m_team.clear();
        m_memory.clear();
        m_opponent_name = ImageRGB32();
        m_last_active.reset();
        m_turn = Turn();
        m_replacement = Replacement();
        m_fainted = 0;
        for (size_t& row : m_cursors){
            row = 0;
        }

        size_t turns = 0;
        size_t doubts = 0;
        WallClock last_sign = current_time();   //  When something of the battle was last on the screen.
        while (true){
            const WallClock before = current_time();
            const TowerScreen screen = wait_for_screen(1500ms);
            const bool own_plate = m_bars.own.shown_after(before);
            const bool is_menu = screen == TowerScreen::BATTLE_MENU || screen == TowerScreen::MOVE_LIST;
            if (own_plate || is_menu){
                replacement_done();
            }
            if (own_plate || is_menu || screen == TowerScreen::BATTLE_TEXT){
                last_sign = current_time();
                doubts = 0;
            }

            switch (screen){
            case TowerScreen::BATTLE_MENU:
                if (++turns > 300){
                    fail("This battle does not end: 300 turns.");
                }
                start_turn();
                continue;
            case TowerScreen::MOVE_LIST:
                //  A move that was refused with a message.
                if (m_turn.move){
                    m_turn.refused.insert(*m_turn.move);
                }
                use_move();
                continue;
            case TowerScreen::BATTLE_TEXT:
                pass_battle_text();
                continue;
            case TowerScreen::BLACK:
                m_context.wait_for(300ms);
                continue;
            case TowerScreen::TEXT:
            case TowerScreen::ARROW:
                if (own_plate || m_bars.opponent.shown_after(before)){
                    //  Such as whether to switch, now that the opponent sends in the next one.
                    press_b();
                    continue;
                }
                break;
            case TowerScreen::NOTHING:
                if (own_plate || m_bars.opponent.shown_after(before)){
                    continue;
                }
                break;
            }

            //  Nothing of the battle is on the screen. Either one of ours has to be sent in, or the battle is over.
            const std::vector<HpNumbers> rows = read_pokemon_list();
            if (rows.size() >= 2){
                m_replacement.fainted_rows = (size_t)std::count_if(
                    rows.begin(), rows.end(), [](const HpNumbers& row){ return row.now == 0; }
                );
                send_in(rows);
                last_sign = current_time();
                continue;
            }
            const bool own_empty = m_bars.own.is_empty() || m_replacement.fainted;
            const bool opponent_empty = m_bars.opponent.is_empty();
            const bool all_fainted = own_empty && m_fainted + 1 >= TEAM_SIZE;
            const auto quiet = current_time() - last_sign;
            if (screen != TowerScreen::NOTHING){
                //  People do not talk like this in the middle of a battle. Without an empty bar, look again: one can have
                //  been missed, and an answer that is not meant for the lobby can end the streak.
                if (opponent_empty || all_fainted || ++doubts >= 3){
                    return infer_result(own_empty, opponent_empty, m_fainted);
                }
                m_context.wait_for(1s);
                continue;
            }
            if (own_empty && !all_fainted && quiet > 8s){
                m_env.log("One of ours has fainted, but the list of Pokemon can't be read. Trying the next row.", COLOR_ORANGE);
                send_in({{0, 1}, {1, 1}, {1, 1}});
                last_sign = current_time();
                continue;
            }
            if (quiet > ((opponent_empty || all_fainted) ? 15s : 60s)){
                return infer_result(own_empty, opponent_empty, m_fainted);
            }
        }
    }

    const MoveOrder& move_order() const{
        static const std::vector<MoveOrder> ORDERS = all_move_orders();
        const IntegerEnumDropdownOption* const options[TEAM_SIZE] = {
            &m_options.MOVE_ORDER0, &m_options.MOVE_ORDER1, &m_options.MOVE_ORDER2
        };
        return ORDERS[std::min(options[m_team.active()]->current_value(), ORDERS.size() - 1)];
    }

    //  The menu with Battle is open.
    void start_turn(){
        const VideoSnapshot frame = m_env.console.video().snapshot();
        if (!frame){
            return;
        }
        const BattleHud hud = read_battle_hud(frame);
        const ImageViewRGB32 name = extract_box_reference(frame, opponent_name_box());

        //  A refused move leaves both HP bars as they were and is over at once. A real turn takes longer.
        const bool refused = m_turn.move
            && current_time() - m_turn.pressed < 4s
            && is_same_hp(hud.own, m_turn.hud.own) && is_same_hp(hud.opponent, m_turn.hud.opponent);
        if (refused){
            m_turn.refused.insert(*m_turn.move);
        }else{
            const bool same = m_last_active == m_team.active() && m_opponent_name && is_same_name(m_opponent_name, name);
            m_memory.new_turn(same, hud.opponent);
            m_turn = Turn();
            if (!same){
                log_opponent(name);
            }
        }
        m_turn.move.reset();
        m_turn.hud = hud;
        m_opponent_name = name.copy();
        m_last_active = m_team.active();

        const std::optional<int> row = read_battle_menu_row(frame);
        if (row){
            move_down(-*row);
        }
        press_a();
        if (wait_for_screen(3s, {TowerScreen::MOVE_LIST}) != TowerScreen::MOVE_LIST){
            //  Without any PP left, the game uses Struggle right away.
            m_env.log("The list of moves did not open.", COLOR_ORANGE);
            return;
        }
        use_move();
    }

    void log_opponent(const ImageViewRGB32& name){
        if (m_options.LANGUAGE == Language::None){
            return;
        }
        const OCR::StringMatchResult result = PokemonNameReader::instance().read_substring(
            m_env.console, m_options.LANGUAGE, name, OCR::BLACK_TEXT_FILTERS()
        );
        if (!result.results.empty()){
            m_env.log("Opponent: " + result.results.begin()->second.token, COLOR_PURPLE);
        }
    }

    //  The list of moves is open.
    void use_move(){
        while (true){
            VideoSnapshot frame = m_env.console.video().snapshot();
            if (!frame || !is_move_list(frame)){
                return;
            }
            const MoveList list = read_move_list(m_env.console, m_options.LANGUAGE, frame);
            const std::optional<size_t> best = choose_move(list, move_order(), m_memory, m_turn.refused);
            if (!best && !m_turn.refused.empty()){
                if (++m_turn.rounds == 3){
                    fail("None of the moves can be used.");
                }
                //  Better again than never: one of them can have been refused for another reason.
                m_turn.refused.clear();
            }
            const size_t move = best ? *best : 0;

            size_t& last = m_cursors[m_team.active()];
            move_down((int)move - (list.cursor ? *list.cursor : (int)last));
            if (list.cursor){
                //  A press can get lost.
                frame = m_env.console.video().snapshot();
                const std::optional<int> now = frame ? read_move_cursor(frame) : std::nullopt;
                if (now && *now != (int)move){
                    move_down((int)move - *now);
                }
            }
            last = move;

            m_env.log(
                "Using move " + std::to_string(move + 1) + " (" + to_string(list.moves[move].label) + ") with "
                + STRING_POKEMON + " " + std::to_string(m_team.active() + 1) + ".", COLOR_BLUE
            );
            m_turn.move = move;
            m_turn.pressed = current_time();
            press_a();

            //  A move that starts closes the list at once.
            const WallClock deadline = current_time() + 2s;
            bool closed = false;
            while (!closed && current_time() < deadline){
                m_context.wait_for(100ms);
                frame = m_env.console.video().snapshot();
                closed = frame && !is_move_list(frame);
            }
            if (closed){
                m_memory.used(move);
                return;
            }
            m_env.log("Move " + std::to_string(move + 1) + " did not start.", COLOR_ORANGE);
            m_turn.refused.insert(move);
            m_turn.move.reset();
        }
    }

    //  The list of Pokemon is open and one has to be sent in.
    void send_in(const std::vector<HpNumbers>& rows){
        const std::optional<size_t> row = next_fighter(rows, m_replacement.tried);
        if (!row){
            if (++m_replacement.rounds == 3){
                fail(std::string("Could not send in the next Pokemon.") + HOW_TO_GO_ON);
            }
            m_replacement.tried.clear();
            press_b();
            return;
        }
        m_replacement.fainted |= m_bars.own.is_empty();
        m_bars.own = SeenBar();
        if (!m_replacement.tried.empty()){
            //  Close what the last try left open.
            press_b();
        }
        m_env.log("Sending in the one on row " + std::to_string(*row + 1) + ".", COLOR_BLUE);
        move_down((int)*row - (int)m_replacement.cursor);
        m_replacement.cursor = *row;
        m_replacement.tried.insert(*row);
        m_replacement.sent = *row;
        press_a();
        m_context.wait_for(500ms);
        press_a();
        //  Long enough for the list to go away.
        wait_for_screen(3s, {TowerScreen::BATTLE_TEXT, TowerScreen::BATTLE_MENU});
    }
    //  Something of the battle is on the screen again.
    void replacement_done(){
        if (!m_replacement.sent){
            return;
        }
        m_fainted = std::max(m_fainted + (m_replacement.fainted ? 1 : 0), m_replacement.fainted_rows);
        m_team.sent_in(*m_replacement.sent);
        m_replacement = Replacement();
    }


private:
    struct Turn{
        std::optional<size_t> move;     //  What was pressed last.
        WallClock pressed = WallClock::min();
        BattleHud hud;
        std::set<size_t> refused;
        size_t rounds = 0;
    };
    struct Replacement{
        size_t cursor = 0;
        std::optional<size_t> sent;
        bool fainted = false;           //  And not switched out by a move like U-turn.
        size_t fainted_rows = 0;        //  In the whole team, as far as the list could be read.
        std::set<size_t> tried;
        size_t rounds = 0;
    };

    BattleTower& m_options;
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    BattleTower_Descriptor::Stats& m_stats;

    TowerRecord m_record;
    bool m_at_counter;

    SeenBars m_bars;
    TeamOrder m_team;
    MoveMemory m_memory;
    ImageRGB32 m_opponent_name;
    std::optional<size_t> m_last_active;
    std::array<size_t, TEAM_SIZE> m_cursors{};
    Turn m_turn;
    Replacement m_replacement;
    size_t m_fainted = 0;
};


void BattleTower::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    env.update_stats();

    //  Connect the controller.
    require_player(env.console, context, BUTTON_B);

    Run(*this, env, context).play();

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
