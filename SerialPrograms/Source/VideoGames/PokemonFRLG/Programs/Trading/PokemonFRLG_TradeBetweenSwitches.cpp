/*  Pokemon FRLG Trade Between Two Switches
 *
 *  AIPlaysAll's own program (experimental: not tested on a console yet).
 *  The steps, the places and the times come from the game's own code
 *  (cable_club.inc, union_room.c, trade.c, trade_scene.c of the Switch
 *  version); the readers were checked on drawn screens.
 *
 *  The way of a trade:
 *
 *    - Both players talk to the lady of the DIRECT CORNER: TRADE CENTER,
 *      YES to trade, YES to save, up to JOIN GROUP / BECOME LEADER.
 *    - Console 0 becomes the leader. Then console 1 joins the group: its
 *      list shows the leader, A asks. Console 0 says YES to "accept".
 *    - Both stand in the TRADE CENTER, the leader at (5, 8) and the other at
 *      (6, 8). The leader sits down at (4, 5), the other at (7, 5): the
 *      trade screen opens when both sit.
 *    - The cursor on the Pokemon, A, TRADE. When both did, each screen shows the
 *      two Pokemon and asks YES / NO.
 *    - The trade and the save after it need no button. The texts of an
 *      evolution do: each one with the red arrow waits for A or B (B does
 *      not stop an evolution by trade), and see MoveQuestion. Then the
 *      trade screen is back, with the Pokemon that came in the slot of the
 *      one that went.
 *
 *  What keeps this safe, because a trade is saved by the game at once:
 *
 *    - A friend can be a stranger: anyone near who is at a DIRECT CORNER
 *      too. Before every trade, the names on the right of each screen must
 *      be the ones on the left of the other, slot by slot.
 *    - YES is pressed only while both screens show the two names that were
 *      meant, and both are ready for it.
 *    - After every trade the two screens are compared again, and must show
 *      what was traded.
 *    - The save of a different game is never written over: that question
 *      starts on NO, and there the program stops.
 *
 */

#include <atomic>
#include <exception>
#include "Common/Cpp/Concurrency/AsyncTask.h"
#include "Common/Cpp/Concurrency/SpinLock.h"
#include "Common/Cpp/Concurrency/ThreadPool.h"
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/GlobalThreadPools.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Inference/Pokemon_NameReader.h"
#include "Pokemon/Pokemon_Strings.h"
#include "Pokemon/Pokemon_TradeGuide.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TradeScreenReader.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "AIPlaysAll/AIPlaysAll_InstancePaths.h"
#include "AIPlaysAll/AIPlaysAll_TradeCollection.h"
#include "PokemonFRLG_DirectCornerReader.h"
#include "PokemonFRLG_TradePlan.h"
#include "PokemonFRLG_TradeBetweenSwitches.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;
using namespace Pokemon;
using TradePlan::CornerAct;
using TradePlan::CornerLook;


TradeBetweenSwitches_Descriptor::TradeBetweenSwitches_Descriptor()
    : MultiSwitchProgramDescriptor(
        "PokemonFRLG:TradeBetweenSwitches",
        STRING_POKEMON + " FRLG", "Trade Between Two Switches",
        "",
        "Trade between two Switches that are both connected to this computer, each with its own board and "
        "capture card: for the " + STRING_POKEMON + " that only evolve in a trade, and for those of the other version.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        2, 2, 2
    )
{}

struct TradeBetweenSwitches_Descriptor::Stats : public StatsTracker{
    Stats()
        : trades(m_stats["Trades"])
        , evolved(m_stats["Evolved"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Trades");
        m_display_order.emplace_back("Evolved");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& trades;
    std::atomic<uint64_t>& evolved;
    std::atomic<uint64_t>& errors;
};

std::unique_ptr<StatsTracker> TradeBetweenSwitches_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}



TradeBetweenSwitches::Slots::Slots()
    : GroupOption(
        "Slots to Trade (each goes to the same slot of the other game)",
        LockMode::LOCK_WHILE_RUNNING
    )
    , SLOT_1("<b>Slot 1:</b>", LockMode::LOCK_WHILE_RUNNING, false)
    , SLOT_2("<b>Slot 2:</b>", LockMode::LOCK_WHILE_RUNNING, false)
    , SLOT_3("<b>Slot 3:</b>", LockMode::LOCK_WHILE_RUNNING, false)
    , SLOT_4("<b>Slot 4:</b>", LockMode::LOCK_WHILE_RUNNING, false)
    , SLOT_5("<b>Slot 5:</b>", LockMode::LOCK_WHILE_RUNNING, false)
    , SLOT_6("<b>Slot 6:</b>", LockMode::LOCK_WHILE_RUNNING, false)
{
    PA_ADD_OPTION(SLOT_1);
    PA_ADD_OPTION(SLOT_2);
    PA_ADD_OPTION(SLOT_3);
    PA_ADD_OPTION(SLOT_4);
    PA_ADD_OPTION(SLOT_5);
    PA_ADD_OPTION(SLOT_6);
}
std::array<bool, 6> TradeBetweenSwitches::Slots::ticked() const{
    return {SLOT_1, SLOT_2, SLOT_3, SLOT_4, SLOT_5, SLOT_6};
}
void TradeBetweenSwitches::Slots::tick(int slot, bool on){
    BooleanCheckBoxOption* const options[6] = {&SLOT_1, &SLOT_2, &SLOT_3, &SLOT_4, &SLOT_5, &SLOT_6};
    *options[slot] = on;
}


TradeBetweenSwitches::~TradeBetweenSwitches(){
    MODE.remove_listener(*this);
}
TradeBetweenSwitches::TradeBetweenSwitches()
    : SETUP_TEXT(
        "<b>You need:</b> two Switches with FireRed or LeafGreen, and for each a board and a capture card of its own. "
        "Console 0 starts with the ones of the setup page: choose the other two at Console 1.<br>"
        "<b>Start:</b> in both games, put the " + STRING_POKEMON + " to trade in the party (two or more in each party, and healed), go "
        "to the second floor of a " + STRING_POKEMON + " Center, and stand right in front of the lady of the DIRECT CORNER, "
        "on the right. Go there once by hand if the game has not explained that floor yet. Keep the Switches close together, and "
        "leave the HOME button alone: it breaks the connection.<br>"
        "<b>What it trades:</b> with the first choice below, all in the two parties that the other game can only get by trading: "
        "what evolves in a trade, what only one of the versions has, the other starters and the other fossil. It all comes back, "
        "and stays in the Pokédex of both games. What the collection has for a game already is skipped, and what is new is added to it.<br>"
        "<b>The games save before and after every trade:</b> a trade for good cannot be undone. The happiness of a "
        "traded " + STRING_POKEMON + " starts at 70 again, also of one that comes back.<br>"
        "<b>One goes along:</b> for each that evolves, a " + STRING_POKEMON + " of the other party that does not evolve in a "
        "trade goes the other way and comes back, the last one if there are more. Put one there that you do not mind.<br>"
        "<b>New moves:</b> a " + STRING_POKEMON + " that knows four moves does not learn a new one when it evolves.<br>"
        "<b>Experimental:</b> not tried on two Switches yet. Stay with it the first time, and tell us how it goes."
    )
    , MODE(
        "<b>What to Trade:</b>",
        {
            {Mode::POKEDEX,         "pokedex",          "Find what the other game can only get by trading, trade it and trade back"},
            {Mode::EVOLVE,          "evolve",           "Find the ones that evolve by their names, trade them and trade back"},
            {Mode::BACK_AND_FORTH,  "back-and-forth",   "The ticked slots: trade them and trade back"},
            {Mode::FOR_GOOD,        "for-good",         "The ticked slots: trade them for good"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Mode::POKEDEX
    )
    , LANGUAGE_0(
        "<b>Game Language of Console 0:</b>",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , LANGUAGE_1(
        "<b>Game Language of Console 1:</b>",
        PokemonNameReader::instance().languages(),
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , WITH_ITEMS(
        "<b>Also Those That Need an Item:</b><br>"
        "Poliwhirl, Slowpoke, Onix, Scyther, Seadra, Porygon and Clamperl evolve in a trade only while they hold "
        "their item. Both games need the National Dex: without it they do not evolve, or cannot come back.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , NATIONAL_DEX(
        "<b>Both Games Have the National Dex:</b><br>"
        "Also trade " + STRING_POKEMON + " that are not from Kanto, such as Murkrow and Misdreavus. Without the National Dex in "
        "both games they stay where they are: the game refuses them.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_OPTION(MODE);
    PA_ADD_OPTION(LANGUAGE_0);
    PA_ADD_OPTION(LANGUAGE_1);
    PA_ADD_OPTION(WITH_ITEMS);
    PA_ADD_OPTION(NATIONAL_DEX);
    PA_ADD_OPTION(SLOTS);
    PA_ADD_OPTION(NOTIFICATIONS);

    TradeBetweenSwitches::on_config_value_changed(this);
    MODE.add_listener(*this);
}
void TradeBetweenSwitches::on_config_value_changed(void* object){
    //  (The languages in every mode: what is traded goes into the collection.)
    const Mode mode = MODE;
    const bool by_name = mode == Mode::POKEDEX || mode == Mode::EVOLVE;
    WITH_ITEMS.set_visibility(by_name ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    NATIONAL_DEX.set_visibility(mode == Mode::POKEDEX ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN);
    SLOTS.set_visibility(by_name ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED);
}



namespace{

using Stats = TradeBetweenSwitches_Descriptor::Stats;

//  How often the screen is looked at while the program waits.
const Milliseconds LOOK = 250ms;

std::string console_text(size_t index){
    return "Console " + std::to_string(index);
}
std::string slot_text(int slot){
    return "slot " + std::to_string(slot + 1);
}


//  The two consoles, each in a thread of its own. When one of them ends with
//  an error, the other one is stopped too, and that first error is the one
//  to tell.
class Partners{
public:
    //  What the player has to know when the program ends here, and when a
    //  trade does not start at all.
    std::string note;
    std::string note_not_started;

    [[noreturn]] void fail(ConsoleHandle& console, const std::string& message){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            with_note(message),
            console
        );
    }

    [[noreturn]] void fail_not_started(ConsoleHandle& console, const std::string& message){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            add_note(message, note_not_started),
            console
        );
    }

    //  Before the threads start.
    void start(){
        WriteSpinLock lg(m_lock);
        m_message.clear();
        m_error = nullptr;
    }

    //  A board that is unplugged gives no error: its console waits for the
    //  end of the last button for ever. So a third thread looks after both.
    //  It stops too when the board answers but its Switch does not listen any
    //  more, where ButtonWatch only sends a message: the other game does not
    //  wait. A Switch that never listened is ButtonWatch's (up to a minute).
    void board_starts(size_t index){
        m_waits[index].fetch_add(1, std::memory_order_acq_rel);     //  odd: it waits
    }
    void board_is_done(size_t index){
        m_waits[index].fetch_add(1, std::memory_order_acq_rel);
    }
    void watch_boards(CancellableScope& two){
        const int SECONDS = 75;
        uint64_t last[2] = {0, 0};
        int seconds[2] = {0, 0};
        while (true){
            //  Counted, not taken from the clock: that one jumps when the
            //  computer slept.
            two.wait_for(1000ms);
            for (size_t c = 0; c < 2; c++){
                const uint64_t now = m_waits[c].load(std::memory_order_acquire);
                seconds[c] = now % 2 == 1 && now == last[c] ? seconds[c] + 1 : 0;
                last[c] = now;
                if (seconds[c] >= SECONDS){
                    set_error(
                        nullptr, with_note(
                            console_text(c) + " has not pressed a button for more than a minute. Check the USB cable of its board, and that "
                            "its Switch is on and connected to the board. Then press Reset Ctrl. at " + console_text(c) + "."
                        )
                    );
                    two.cancel(nullptr);
                    return;
                }
            }
        }
    }

    //  In a console's thread, with the exception that ends it: its own
    //  error, or something else, such as a connection that was lost.
    void ended(ConsoleHandle& console){
        std::exception_ptr error = std::current_exception();
        std::string message;
        try{
            std::rethrow_exception(error);
        }catch (OperationFailedException& e){
            message = e.message();
        }catch (OperationCancelledException&){
            error = nullptr;
            message = with_note(console_text(console.index()) + ": the connection to its board was lost.");
        }catch (Exception& e){
            error = nullptr;
            message = e.message();
            message = with_note(console_text(console.index()) + ": " + (message.empty() ? e.name() : message));
        }catch (...){
            error = nullptr;
            message = with_note(console_text(console.index()) + " stopped with an unknown error.");
        }
        set_error(std::move(error), std::move(message));
    }
    //  After both threads: the first error, if there was one.
    void rethrow(){
        std::string message;
        {
            ReadSpinLock lg(m_lock);
            if (m_error){
                std::rethrow_exception(m_error);
            }
            message = m_message;
        }
        if (!message.empty()){
            throw OperationFailedException(ErrorReportMode::NO_ERROR_REPORT, message);
        }
    }

private:
    void set_error(std::exception_ptr error, std::string message){
        WriteSpinLock lg(m_lock);
        if (m_message.empty()){
            m_message = std::move(message);
            m_error = std::move(error);
        }
    }
    static std::string add_note(const std::string& message, const std::string& text){
        return text.empty() ? message : message + "\n\n" + text;
    }
    std::string with_note(const std::string& message) const{
        return add_note(message, note);
    }

private:
    std::atomic<uint64_t> m_waits[2]{};

    SpinLock m_lock;
    std::string m_message;
    std::exception_ptr m_error;
};


//  One console of the two, with its context.
struct Player{
    ConsoleHandle& console;
    ProControllerContext& context;
    Partners& partners;

    size_t index() const{ return console.index(); }
    bool leader() const{ return console.index() == 0; }
    std::string name() const{ return console_text(console.index()); }

    void log(const std::string& message, Color color = COLOR_BLACK) const{
        console.log(message, color);
    }
    [[noreturn]] void fail(const std::string& message) const{
        partners.fail(console, message);
    }

    void wait_for_board() const{
        partners.board_starts(index());
        try{
            context.wait_for_all_requests();
        }catch (...){
            partners.board_is_done(index());
            throw;
        }
        partners.board_is_done(index());
    }
    void press(Button button, Milliseconds after = 250ms) const{
        pbf_press_button(context, button, 120ms, after);
        wait_for_board();
    }
    void press(DpadPosition direction, Milliseconds hold, Milliseconds after) const{
        pbf_press_dpad(context, direction, hold, after);
        wait_for_board();
    }
    void pause(Milliseconds time) const{
        pbf_wait(context, time);
        wait_for_board();
    }

    VideoSnapshot look() const{
        wait_for_board();
        VideoSnapshot screen = console.video().snapshot();
        if (!screen){
            fail(name() + " has no picture. Choose its capture card under Video Input.");
        }
        return screen;
    }

    //  Looks until "done" says so. False: not within "timeout".
    template <typename Done>
    bool wait_until(Milliseconds timeout, Done&& done) const{
        const WallClock deadline = current_time() + timeout;
        while (true){
            if (done(look())){
                return true;
            }
            if (current_time() >= deadline){
                return false;
            }
            pause(LOOK);
        }
    }
};



//  ---- To the chairs --------------------------------------------------------

//  Talks to the lady up to JOIN GROUP / BECOME LEADER.
void talk_to_lady(const Player& player){
    TradePlan::CornerTalk talk;
    const WallClock deadline = current_time() + 180s;
    while (current_time() < deadline){
        switch (talk.next(read_corner_look(player.look()))){
        case CornerAct::PRESS_A:
            player.press(BUTTON_A);
            break;
        case CornerAct::WAIT:
            break;
        case CornerAct::ROLE_MENU:
            player.log("JOIN GROUP / BECOME LEADER is on the screen.");
            return;
        case CornerAct::TRADE_SCREEN:
            player.fail(player.name() + " went to the trade screen by itself. Start again.");
        case CornerAct::OTHER_SAVE:
            player.fail(
                player.name() + ": the console has the save of a different game than the one that is running. "
                "The program does not write over it. Save by hand if that is what you want, and start again."
            );
        case CornerAct::GIVE_UP:
            player.fail(
                player.name() + ": the lady of the DIRECT CORNER does not come to JOIN GROUP / BECOME LEADER. "
                "Stand right in front of her, with two or more Pokemon in the party, and talk to her once by hand."
            );
        }
        player.pause(LOOK * 2);
    }
    player.fail(player.name() + ": the talk at the DIRECT CORNER did not end within 3 minutes.");
}

//  Chooses JOIN GROUP or BECOME LEADER. False if the menu is not there.
bool choose_role(const Player& player, int wanted){
    for (int c = 0; c < 12; c++){
        const int row = read_corner_role_row(player.look());
        if (row < 0){
            return c != 0;
        }
        if (row == wanted){
            player.press(BUTTON_A, 500ms);
        }else{
            player.press(row < wanted ? DPAD_DOWN : DPAD_UP, 80ms, 300ms);
        }
    }
    player.fail(player.name() + ": JOIN GROUP / BECOME LEADER does not react to the buttons.");
}

//  From the role to the room behind the counter.
void link_up(const Player& player){
    const WallClock deadline = current_time() + 180s;
    WallClock last_press = WallClock::min();
    bool faded = false;
    int quiet = 0;
    int roles = 0;
    while (current_time() < deadline){
        VideoSnapshot screen = player.look();
        const WallClock now = current_time();
        const bool ready = now >= last_press + 1500ms;
        if (read_corner_fade(screen)){
            faded = true;
            quiet = 0;
            player.pause(100ms);
            continue;
        }
        const CornerLook look = read_corner_look(screen);
        quiet = look == CornerLook::NOTHING ? quiet + 1 : 0;
        if (faded){
            if (quiet >= 12){
                player.log("In the TRADE CENTER.");
                return;
            }
        }else if (look == CornerLook::ROLE_MENU){
            //  Turned down, or the other one left: once more.
            if (++roles >= 5){
                roles = 0;
                player.log("Back at JOIN GROUP / BECOME LEADER: trying again.", COLOR_ORANGE);
                choose_role(player, player.leader() ? CORNER_BECOME_LEADER : CORNER_JOIN_GROUP);
            }
        }else if (ready && player.leader() && look == CornerLook::YES){
            player.log("Someone asks to join. Accepting: who it is, is checked on the trade screen.");
            player.press(BUTTON_A);
            last_press = now;
        }else if (ready && (look == CornerLook::TEXT_ARROW || (!player.leader() && look == CornerLook::TEXT))){
            //  The joining player: A on the leader's name, once it is in the
            //  list. On an empty list, A does nothing.
            player.press(BUTTON_A);
            last_press = now;
        }else if (quiet >= 80){
            player.fail(player.name() + " is out of the talk at the DIRECT CORNER, without a connection.");
        }
        player.pause(100ms);
    }
    player.fail(
        player.name() + " did not get a connection within 3 minutes. Are the two Switches close together, "
        "and is nobody else at a DIRECT CORNER near you?"
    );
}

//  Sitting: "Please wait", the trade screen, or the fade to it.
bool sits(const Player& player){
    return player.wait_until(3s, [](const VideoSnapshot& screen){
        return read_corner_fade(screen) || read_corner_look(screen) != CornerLook::NOTHING;
    });
}

//  Every press of the D-pad in this room is a step, there is no turning on
//  the spot: 16 frames for a tile.
void walk_to_chair(const Player& player){
    const DpadPosition outside = player.leader() ? DPAD_LEFT : DPAD_RIGHT;
    const DpadPosition inside = player.leader() ? DPAD_RIGHT : DPAD_LEFT;
    auto step = [&](DpadPosition direction){
        player.press(direction, 120ms, 400ms);
    };
    auto walk = [&](DpadPosition direction, Milliseconds time){
        player.press(direction, time, 400ms);
    };

    //  From the door: up to the table, one step aside, up onto the chair.
    walk(DPAD_UP, 1000ms);
    step(outside);
    walk(DPAD_UP, 500ms);
    if (sits(player)){
        return;
    }
    //  Not there: from the corner of the room, wherever this is. The row of
    //  the chair runs from the wall to the table.
    for (int c = 0; c < 4; c++){
        player.log("Not on the chair. Walking there from the corner of the room.", COLOR_ORANGE);
        step(DPAD_UP);
        walk(outside, 2000ms);
        walk(DPAD_DOWN, 1500ms);
        walk(outside, 2000ms);
        step(DPAD_UP);
        step(DPAD_UP);
        walk(inside, 1500ms);
        if (sits(player)){
            return;
        }
    }
    player.fail(player.name() + " could not find the chair in the TRADE CENTER.");
}



//  ---- The trade screen -----------------------------------------------------

//  Everything a trade screen tells.
struct Side{
    std::array<bool, TRADE_SLOTS> there{};
    std::array<TradeNameLook, TRADE_SLOTS> names;
};

//  Waits until the party screen stands still with nothing in front of it.
void wait_for_parties(const Player& player, Milliseconds timeout, const std::string& what){
    int quiet = 0;
    const bool there = player.wait_until(timeout, [&](const VideoSnapshot& screen){
        quiet = read_trade_screen(screen).free() ? quiet + 1 : 0;
        return quiet >= 4;
    });
    if (!there){
        player.fail(player.name() + ": the trade screen did not come " + what + ".");
    }
}

Side read_side(const Player& player){
    VideoSnapshot screen = player.look();
    Side side;
    side.there = read_trade_slots(screen);
    for (int slot = 0; slot < TRADE_SLOTS; slot++){
        side.names[(size_t)slot] = read_trade_name_look(screen, slot);
    }
    return side;
}

//  Whether each console's friend is the other console. Empty: yes.
std::string compare_sides(const Side& side0, const Side& side1){
    const Side* sides[2] = {&side0, &side1};
    for (int c = 0; c < 2; c++){
        const Side& own = *sides[c];
        const Side& other = *sides[1 - c];
        for (int slot = 0; slot < TRADE_PARTY_SIZE; slot++){
            const size_t left = (size_t)slot;
            const size_t right = (size_t)(slot + TRADE_PARTY_SIZE);
            if (own.there[left] != other.there[right] || !own.names[left].same_as(other.names[right])){
                return console_text((size_t)c) + "'s " + slot_text(slot) + " is not what " +
                    console_text((size_t)(1 - c)) + " shows for its friend";
            }
        }
    }
    return "";
}

void move_cursor(const Player& player, int target){
    int unclear = 0;
    int moves = 0;
    while (moves < 30){
        const int cursor = read_trade_cursor(player.look());
        if (cursor < 0){
            if (++unclear > 20){
                break;
            }
            player.pause(LOOK);
            continue;
        }
        switch (TradePlan::next_move(cursor, target)){
        case TradePlan::Move::NONE:
            return;
        case TradePlan::Move::UP:       player.press(DPAD_UP, 80ms, 300ms);     break;
        case TradePlan::Move::DOWN:     player.press(DPAD_DOWN, 80ms, 300ms);   break;
        case TradePlan::Move::LEFT:     player.press(DPAD_LEFT, 80ms, 300ms);   break;
        case TradePlan::Move::RIGHT:    player.press(DPAD_RIGHT, 80ms, 300ms);  break;
        }
        moves++;
    }
    player.fail(player.name() + ": the cursor of the trade screen does not get to its place.");
}

//  The cursor on the Pokemon, A, TRADE.
void choose_pokemon(const Player& player, int slot){
    for (int c = 0; c < 3; c++){
        move_cursor(player, slot);
        player.press(BUTTON_A, 400ms);
        const bool menu = player.wait_until(3s, [](const VideoSnapshot& screen){
            return read_trade_screen(screen).action_menu;
        });
        if (!menu){
            continue;
        }
        for (int d = 0; d < 12; d++){
            VideoSnapshot screen = player.look();
            const TradeScreen look = read_trade_screen(screen);
            //  TRADE leaves the menu on the screen, with a message over it:
            //  it waits for the other game, or says why it refuses (and that
            //  one goes away with A).
            if (look.message){
                return;
            }
            if (!look.action_menu){
                if (d != 0){
                    return;
                }
                break;
            }
            switch (read_trade_action_arrow(screen)){
            case 0:
                player.press(DPAD_DOWN, 80ms, 300ms);
                break;
            case 1:
                player.press(BUTTON_A, 500ms);
                break;
            default:
                player.pause(LOOK);
            }
        }
    }
    player.fail(player.name() + ": SUMMARY / TRADE of " + slot_text(slot) + " did not react to the buttons.");
}

//  Until both Pokemon are on the screen with YES / NO, and are the right ones.
void wait_for_question(
    const Player& player, const Side& side,
    int own_slot, int friend_slot
){
    const bool both = player.wait_until(60s, [](const VideoSnapshot& screen){
        return read_trade_screen(screen).confirm;
    });
    if (!both){
        player.fail(
            "The game does not make this trade (" + console_text(0) + ", " +
            slot_text(player.leader() ? own_slot : friend_slot) + ", for " + console_text(1) + ", " +
            slot_text(player.leader() ? friend_slot : own_slot) + "): the message on one of the two screens says why. "
            "Each party needs another Pokemon that can battle, an Egg cannot be traded, and one that is not "
            "from Kanto needs the National Dex in both games."
        );
    }
    const TradeNameLook& own_name = side.names[(size_t)own_slot];
    const TradeNameLook& friend_name = side.names[(size_t)(friend_slot + TRADE_PARTY_SIZE)];
    const bool right = player.wait_until(5s, [&](const VideoSnapshot& screen){
        return read_trade_screen(screen).confirm &&
            read_trade_confirm_look(screen, 0).same_as(own_name) &&
            read_trade_confirm_look(screen, 1).same_as(friend_name);
    });
    const bool asked = player.wait_until(15s, [](const VideoSnapshot& screen){
        return read_trade_screen(screen).yes_no;
    });
    if (!right){
        if (asked){
            player.press(BUTTON_B);
        }
        player.fail(player.name() + " shows other Pokemon than the two to trade. The answer was NO: nothing was traded.");
    }
    if (!asked){
        player.fail(player.name() + ": YES / NO did not come after \"Is this trade okay?\".");
    }
}

//  How long the text box at the bottom has not changed. An arrow that bobs up
//  and down does not count, letters that are printed do.
class StillText{
public:
    WallDuration still(const ImageViewRGB32& screen){
        ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
        std::vector<FloatPixel> now;
        double change = m_last.empty() ? 1000 : 0;
        for (int y = 0; y < ROWS; y++){
            for (int x = 0; x < COLUMNS; x++){
                now.emplace_back(image_average(extract_box_reference(game, ImageFloatBox(
                    (double)x / COLUMNS, (120. + 8 * y) / 160, 1. / COLUMNS, 8. / 160
                ))));
                if (!m_last.empty()){
                    const FloatPixel& before = m_last[now.size() - 1];
                    change += std::abs(now.back().r - before.r) + std::abs(now.back().g - before.g) + std::abs(now.back().b - before.b);
                }
            }
        }
        if (change / (3 * ROWS * COLUMNS) > 3){
            m_last = std::move(now);
            m_since = current_time();
        }
        return current_time() - m_since;
    }
    void restart(){
        m_since = current_time();
    }

private:
    static constexpr int ROWS = 4;
    static constexpr int COLUMNS = 16;
    std::vector<FloatPixel> m_last;
    WallClock m_since = current_time();
};

//  YES, and the whole trade up to the trade screen after it.
void trade(const Player& player){
    for (int c = 0; c < 20; c++){
        VideoSnapshot screen = player.look();
        const TradeScreen look = read_trade_screen(screen);
        if (!look.confirm || !look.yes_no){
            break;
        }
        switch (read_trade_yes_no_arrow(screen)){
        case 0:
            player.press(BUTTON_A, 500ms);
            break;
        case 1:
            player.press(DPAD_UP, 80ms, 300ms);
            break;
        default:
            player.pause(LOOK);
        }
    }

    const bool started = player.wait_until(60s, [](const VideoSnapshot& screen){
        return !read_trade_screen(screen);
    });
    if (!started){
        player.partners.fail_not_started(
            player.console,
            player.name() + ": the trade did not start. A party's only Pokemon that can battle cannot be traded: heal both "
            "parties. Or the other game lost the connection."
        );
    }

    //  About a minute, and half a minute more for an evolution.
    StillText text;
    TradePlan::MoveQuestion question;
    int quiet = 0;
    const bool done = player.wait_until(8min, [&](const VideoSnapshot& screen){
        quiet = read_trade_screen(screen).free() ? quiet + 1 : 0;
        if (quiet != 0){
            return quiet >= 4;
        }
        const CornerLook look = read_corner_look(screen);
        const bool asked = look == CornerLook::YES || look == CornerLook::NO;
        //  The texts of an evolution wait for a button. During the rest of the
        //  trade B does nothing, and it does not stop the evolution.
        const bool still = text.still(screen) >= 3s;
        if (still && !asked){
            player.press(BUTTON_B, 0ms);
        }
        if (still || asked){
            text.restart();
        }
        switch (question.next(asked)){
        case TradePlan::MoveQuestion::Answer::PRESS_B:
            player.log("It wants to learn a move and knows four: not learned.", COLOR_BLUE);
            player.press(BUTTON_B, 0ms);
            break;
        case TradePlan::MoveQuestion::Answer::PRESS_A:
            player.press(BUTTON_A, 0ms);
            break;
        case TradePlan::MoveQuestion::Answer::NONE:
            break;
        }
        return false;
    });
    if (!done){
        player.fail(player.name() + ": the trade screen did not come back within 8 minutes after the trade.");
    }
}


//  ---- Home again -----------------------------------------------------------

//  CANCEL on both sides, back to the chairs.
void close_trade_screen(const Player& player){
    wait_for_parties(player, 60s, "before CANCEL");
    for (int c = 0; c < 3; c++){
        move_cursor(player, TRADE_CANCEL);
        player.press(BUTTON_A, 400ms);
        if (player.wait_until(3s, [](const VideoSnapshot& screen){ return read_trade_screen(screen).yes_no; })){
            break;
        }
    }
    const bool closed = player.wait_until(60s, [&](const VideoSnapshot& screen){
        const TradeScreen look = read_trade_screen(screen);
        if (look.yes_no && read_trade_yes_no_arrow(screen) == 0){
            player.press(BUTTON_A, 500ms);
        }
        return !look;
    });
    if (!closed){
        player.fail(player.name() + ": the trade screen did not close.");
    }
    player.pause(3000ms);
}

//  One player leaves the room, which ends it for both.
bool leave_room(const Player& player){
    auto asked = [&]{
        return player.wait_until(3s, [](const VideoSnapshot& screen){
            return read_corner_look(screen) != CornerLook::NOTHING;
        });
    };
    //  From the chair at (4, 5): down to the wall, right to the door.
    player.press(DPAD_DOWN, 1200ms, 400ms);
    player.press(DPAD_RIGHT, 120ms, 400ms);
    player.press(DPAD_DOWN, 1000ms, 400ms);
    if (!asked()){
        //  From the other chair, at (7, 5): it is next to the door now.
        //  (The player can have linked the games by hand.)
        player.press(DPAD_LEFT, 120ms, 400ms);
        player.press(DPAD_LEFT, 120ms, 400ms);
        player.press(DPAD_DOWN, 1000ms, 400ms);
        if (!asked()){
            return false;
        }
    }
    //  With slow text the question takes 9 seconds.
    return player.wait_until(20s, [&](const VideoSnapshot& screen){
        const CornerLook look = read_corner_look(screen);
        if (look == CornerLook::YES){
            player.press(BUTTON_A, 500ms);
            return true;
        }
        if (look == CornerLook::TEXT_ARROW){
            player.press(BUTTON_A);
        }
        return false;
    });
}

}



void TradeBetweenSwitches::start_program_feedback_check(
    const GameConsole::MultiConsoleProgramDescriptor& descriptor,
    size_t console_index, VideoStream& stream
){
    try{
        MultiSwitchProgramInstance::start_program_feedback_check(descriptor, console_index, stream);
    }catch (UserSetupError& e){
        throw UserSetupError(
            stream.logger(),
            console_text(console_index) + ": " + e.message() + "\n\nEach console needs a capture card of its own: choose it "
            "under Video Input at " + console_text(console_index) + "."
        );
    }
}

void TradeBetweenSwitches::program(MultiSwitchProgramEnvironment& env, CancellableScope& scope){
    Stats& stats = env.current_stats<Stats>();
    env.log(PROGRAM_NAME + " build " + PROGRAM_BUILD + " (FRLG Trade Between Two Switches, experimental)", COLOR_BLUE);

    const Mode mode = MODE;
    const std::array<bool, 6> ticked = SLOTS.ticked();
    const bool by_name = mode == Mode::POKEDEX || mode == Mode::EVOLVE;
    if (!by_name && ticked == std::array<bool, 6>{}){
        throw UserSetupError(env.logger(), "No slot to trade is ticked.");
    }

    Partners partners;
    auto both = [&](const std::function<void(const Player&)>& func){
        CancellableHolder<CancellableScope> two(scope);
        partners.start();
        AsyncTask watch = GlobalThreadPools::unlimited_normal().dispatch_now_blocking([&]{
            try{
                partners.watch_boards(two);
            }catch (...){}      //  the two are done, or the program stops
        });
        try{
            env.run_in_parallel(two, [&](CancellableScope& thread_scope, ConsoleHandle& console){
                try{
                    ProControllerContext context(thread_scope, console.controller<ProController>());
                    func(Player{console, context, partners});
                }catch (...){
                    //  (Not when the user presses Stop.)
                    if (!scope.cancelled()){
                        partners.ended(console);
                    }
                    two.cancel(nullptr);
                    throw;
                }
            });
        }catch (...){
            two.cancel(nullptr);
            partners.rethrow();
            throw;
        }
        two.cancel(nullptr);
    };
    auto only = [&](size_t index, const std::function<void(const Player&)>& func){
        both([&](const Player& player){
            if (player.index() == index){
                func(player);
            }
        });
    };

    std::string result;
    try{
        for (size_t c = 0; c < 2; c++){
            try{
                env.console(c).controller<ProController>();
            }catch (UserSetupError& e){
                throw UserSetupError(env.logger(), console_text(c) + ": " + e.message());
            }
        }

        //  Whose Pokedex each of them fills.
        AIPlaysAll::TradeCollection::TwoSaves collection(
            env.logger(), "PokemonFRLG",
            AIPlaysAll::TradeCollection::installations_of(
                AIPlaysAll::current_instance(),
                {
                    AIPlaysAll::TradeCollection::board_port(env.console(0)),
                    AIPlaysAll::TradeCollection::board_port(env.console(1))
                },
                AIPlaysAll::TradeCollection::installation_boards()
            )
        );

        //  Where are they? On the trade screen already, or at the counter.
        bool trading[2] = {false, false};
        both([&](const Player& player){
            pbf_press_button(player.context, BUTTON_LCLICK, 120ms, 500ms);
            trading[player.index()] = (bool)read_trade_screen(player.look());
        });
        if (trading[0] != trading[1]){
            throw UserSetupError(
                env.logger(),
                "Only " + console_text(trading[0] ? 0 : 1) + " shows the trade screen. Start with both games at the "
                "DIRECT CORNER, or with both at the trade screen."
            );
        }
        if (!trading[0]){
            env.log("At the DIRECT CORNER: both games go to JOIN GROUP / BECOME LEADER.", COLOR_BLUE);
            both(talk_to_lady);
            env.log(console_text(0) + " becomes the leader, " + console_text(1) + " joins it.", COLOR_BLUE);
            only(0, [](const Player& player){
                choose_role(player, CORNER_BECOME_LEADER);
                player.pause(3000ms);
            });
            only(1, [](const Player& player){ choose_role(player, CORNER_JOIN_GROUP); });
            both(link_up);
            env.log("Connected. To the chairs.", COLOR_BLUE);
            both(walk_to_chair);
        }

        //  Both screens at once, and that they are each other's friend.
        Side sides[2];
        auto read_sides = [&](const std::string& what, const std::string& traded){
            std::string wrong;
            for (int c = 0; c < 3; c++){
                both([&](const Player& player){
                    wait_for_parties(player, 90s, what);
                    sides[player.index()] = read_side(player);
                });
                wrong = compare_sides(sides[0], sides[1]);
                if (wrong.empty()){
                    return;
                }
                env.log("Looking again: " + wrong + ".", COLOR_ORANGE);
            }
            only(0, [&](const Player& player){
                player.fail(
                    "The two games do not show the same Pokemon (" + wrong + "). Another player near you may have joined. "
                    "Or there is an Egg in a party while the games are in two languages: leave it in a box." + traded
                );
            });
        };
        read_sides("with both players on their chairs", " Nothing was traded.");
        env.log("The two games are connected to each other.", COLOR_BLUE);

        //  What to trade.
        TradePlan::Party parties[2];
        both([&](const Player& player){
            VideoSnapshot screen = player.look();
            const Language language = player.leader() ? LANGUAGE_0 : LANGUAGE_1;
            for (int slot = 0; slot < TRADE_PARTY_SIZE; slot++){
                TradePlan::Member& member = parties[player.index()][(size_t)slot];
                member.there = sides[player.index()].there[(size_t)slot];
                if (member.there){
                    member.slug = read_trade_species(player.console, language, screen, slot);
                    player.log(slot_text(slot) + ": " + (member.slug.empty() ? "(not a species' name)" : member.slug));
                }
            }
        });
        if (TradePlan::members(parties[0]) < 2 || TradePlan::members(parties[1]) < 2){
            throw UserSetupError(env.logger(), "Each party needs two Pokemon or more.");
        }
        std::vector<TradePlan::Pair> plan;
        if (mode == Mode::POKEDEX){
            TradePlan::PokedexPlan found = TradePlan::plan_pokedex(
                parties[0], parties[1], collection.read(), WITH_ITEMS, NATIONAL_DEX
            );
            for (const std::string& line : found.lines){
                env.log(line);
            }
            plan = std::move(found.pairs);
            if (plan.empty()){
                env.log(
                    "Neither party has a Pokemon that the other game misses and can only get by trading. Is the game language "
                    "right at both consoles? One with a nickname is not recognized: tick its slot and choose \"The ticked slots\".",
                    COLOR_RED
                );
            }
        }else if (mode == Mode::EVOLVE){
            plan = TradePlan::plan_evolutions(parties[0], parties[1], WITH_ITEMS);
            if (plan.empty()){
                env.log(
                    "No Pokemon was found that evolves in a trade. Is the game language right at both consoles? One with a "
                    "nickname is not recognized: tick its slot and choose \"The ticked slots\".",
                    COLOR_RED
                );
            }
        }else{
            std::vector<int> left_out;
            plan = TradePlan::plan_slots(parties[0], parties[1], ticked, left_out);
            for (int slot : left_out){
                env.log("Not traded: " + slot_text(slot) + " is empty in one of the two games.", COLOR_ORANGE);
            }
        }

        //  The species in the slots now.
        std::array<std::string, TRADE_PARTY_SIZE> species[2];
        for (size_t side = 0; side < 2; side++){
            for (size_t slot = 0; slot < TRADE_PARTY_SIZE; slot++){
                species[side][slot] = parties[side][slot].slug;
            }
        }
        //  What stands in a slot after it evolved: read, and one of those that
        //  it can become.
        auto read_evolved = [&](size_t side, size_t slot, const std::string& from) -> std::string{
            const Pokemon::TradeGuide::Game* game = Pokemon::TradeGuide::find_game("PokemonFRLG");
            if (game == nullptr || from.empty()){
                return "";
            }
            const std::vector<Pokemon::TradeGuide::Evolution> can = Pokemon::TradeGuide::evolutions_of(*game, from);
            if (can.size() == 1){
                return can[0].to;
            }
            std::string read;
            only(side, [&](const Player& player){
                read = read_trade_species(player.console, player.leader() ? LANGUAGE_0 : LANGUAGE_1, player.look(), (int)slot);
            });
            for (const Pokemon::TradeGuide::Evolution& evolution : can){
                if (evolution.to == read){
                    return read;
                }
            }
            return "";
        };

        const int rounds = mode == Mode::FOR_GOOD ? 1 : 2;
        std::string for_good;
        auto set_note = [&](const std::string& text){
            partners.note = text;
            if (!for_good.empty()){
                partners.note += (text.empty() ? "" : "\n") + ("Traded for good, and no longer ticked: " + for_good + ".");
            }
        };
        for (size_t c = 0; c < plan.size(); c++){
            const TradePlan::Pair& pair = plan[c];
            const std::string pair_text =
                console_text(0) + ", " + slot_text(pair.slot[0]) + ", and " +
                console_text(1) + ", " + slot_text(pair.slot[1]);
            const std::string away_text =
                "Not traded back yet: " + pair_text + " still have each other's Pokemon. Trade them back by hand, or put "
                "them in the same slot and choose \"The ticked slots: trade them for good\".";
            env.update_stats();
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

            for (int round = 0; round < rounds; round++){
                env.log(
                    "Pair " + std::to_string(c + 1) + " of " + std::to_string(plan.size()) +
                    (round == 0 ? ": trading " : ": trading back ") + pair_text + ".",
                    COLOR_BLUE
                );
                both([&](const Player& player){
                    const size_t own = player.index();
                    choose_pokemon(player, pair.slot[own]);
                    wait_for_question(player, sides[own], pair.slot[own], pair.slot[1 - own]);
                });
                partners.note_not_started = partners.note;
                //  Both are at YES / NO, with the right Pokemon: nobody is asked before that.
                //  From YES on, the games finish a trade without this program.
                set_note(
                    "It ended in the middle of a trade of " + pair_text + ". The games can have finished and saved it: "
                    "look in both games who has which Pokemon." + (
                        mode == Mode::FOR_GOOD
                            ? " If they are traded, untick the slot, or the next run trades them back."
                            : ""
                    )
                );
                both(trade);
                if (mode == Mode::FOR_GOOD){
                    //  Ticked, the next run would trade them back.
                    SLOTS.tick(pair.slot[0], false);
                }
                set_note(round + 1 < rounds ? away_text : "The last trade was made and saved: " + pair_text + ".");

                const Side before[2] = {sides[0], sides[1]};
                read_sides("after the trade", "");
                bool evolved[2] = {false, false};   //  what came to this side

                //  What came is what the other one gave, or what it evolved into.
                for (size_t own = 0; own < 2; own++){
                    const size_t slot = (size_t)pair.slot[own];
                    const TradeNameLook& gave = before[own].names[slot];
                    const TradeNameLook& should_come = before[own].names[(size_t)(pair.slot[1 - own] + TRADE_PARTY_SIZE)];
                    const TradeNameLook& came = sides[own].names[slot];
                    if (came.same_as(should_come)){
                        if (round == 0 && pair.evolves[1 - own]){
                            env.log(
                                console_text(1 - own) + ", " + slot_text(pair.slot[1 - own]) + ", has the same name as before. "
                                "It did not evolve (does it hold an Everstone, or not the item it needs?), or the two games "
                                "are in different languages: then a Pokemon keeps its name when it evolves.",
                                COLOR_ORANGE
                            );
                        }
                    }else if (came.same_as(gave)){
                        set_note(round == 0 ? "" : away_text);
                        if (mode == Mode::FOR_GOOD){
                            SLOTS.tick(pair.slot[0], true);
                        }
                        only(own, [&](const Player& player){
                            player.fail(player.name() + " still has the Pokemon it traded: the trade was not made.");
                        });
                    }else{
                        env.log(console_text(1 - own) + ", " + slot_text(pair.slot[1 - own]) + ", evolved.", COLOR_BLUE);
                        stats.evolved++;
                        evolved[own] = true;
                    }
                }

                //  Both trades of it are made: into the collection.
                std::swap(species[0][(size_t)pair.slot[0]], species[1][(size_t)pair.slot[1]]);
                for (size_t own = 0; own < 2; own++){
                    std::string& here = species[own][(size_t)pair.slot[own]];
                    const std::string came = here;
                    collection.registered(own, came);
                    if (mode == Mode::FOR_GOOD){
                        collection.moved(1 - own, came);
                    }
                    if (evolved[own]){
                        here = read_evolved(own, (size_t)pair.slot[own], came);
                        collection.registered(own, here);
                        if (mode == Mode::FOR_GOOD){
                            collection.evolved(own, came, here);
                        }
                    }
                    if (round == 1){
                        //  Home again, as another species maybe.
                        const std::string& left_as = parties[own][(size_t)pair.slot[own]].slug;
                        if (here != left_as){
                            collection.evolved(own, left_as, here);
                            parties[own][(size_t)pair.slot[own]].slug = here;
                        }
                    }
                }
                stats.trades++;
                env.update_stats();
            }
            if (mode == Mode::FOR_GOOD){
                for_good += (for_good.empty() ? "" : ", ") + slot_text(pair.slot[0]);
            }
            set_note("");
        }

        result = plan.empty()
            ? "Nothing was traded: the log says why."
            : std::string(mode == Mode::FOR_GOOD ? "Everything is traded." : "Everything is traded, and traded back.");
        env.log(result + " Leaving the TRADE CENTER.", COLOR_BLUE);
        both(close_trade_screen);
        bool left = false;
        only(0, [&](const Player& player){ left = leave_room(player); });
        if (left){
            env.log(
                "Both players stand one step to the left of the lady now. For another run, put them in front of her again.",
                COLOR_BLUE
            );
        }else{
            env.log(
                "The way out of the TRADE CENTER was not found. All trades are saved: walk out of the room by hand.",
                COLOR_ORANGE
            );
        }
    }catch (OperationFailedException&){
        //  (Its message has the note.)
        stats.errors++;
        env.update_stats();
        throw;
    }catch (...){
        if (!partners.note.empty()){
            env.log(partners.note, COLOR_RED);
        }
        throw;
    }

    env.update_stats();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH, result);
}


}
}
}
