/*  AIPlaysAll Pokemon Colosseum and Pokemon XD
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_DragonQuestMonsters.h"
#include "AIPlaysAll_PokemonAgetoCelebi.h"
#include "AIPlaysAll_PokemonXdEevee.h"
#include "AIPlaysAll_PokemonOrre.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


namespace{

//  These games run at 30 pictures a second: shorter presses can get lost.
constexpr Milliseconds PRESS(120);

//  This many tries in a row that do not get to the Eevee: stop.
constexpr int MAX_FAILED_TRIES = 5;
//  And this many that get there, but do not help to calculate it. (The first
//  three or four are needed to learn where the game is.)
constexpr int MAX_USELESS_TRIES = 10;

//  The longest wait on the question "Is ... OK?", in seconds. One in 8192
//  states of the generator gives a shiny Eevee: at 120 a second, one comes
//  every 70 seconds, and with four steps for each picture every five minutes.
//  With a nature 25 times as long.
constexpr double MAX_WAIT = 180 * 60;

//  The film after the name cannot be skipped: about a minute.
constexpr auto FILM = 45s;


const std::string& game_name(OrreGame game){
    static const std::string XD = STRING_POKEMON + " XD";
    static const std::string COLOSSEUM = STRING_POKEMON + " Colosseum";
    return game == OrreGame::XD ? XD : COLOSSEUM;
}

std::string one_line(std::string text){
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

std::string minutes(double seconds){
    return std::to_string((int)(seconds / 60)) + ":" + (((int)seconds % 60) < 10 ? "0" : "") + std::to_string((int)seconds % 60);
}


//  Looks at the game and presses its buttons.
class OrrePlayer{
public:
    OrrePlayer(
        SingleSwitchProgramEnvironment& env, ProControllerContext& context,
        OrreGame game, OrreConsole console
    )
        : m_env(env)
        , m_context(context)
        , m_console(console)
        , m_view(game, console)
    {
        if (!snapshot()){
            throw UserSetupError(env.logger(), "There is no picture of the console: check the capture card.");
        }
        //  The first text takes the longest: the model is loaded.
        OCR::ensure_ocr_instances(Language::English, 1);
        read(m_view.text());
    }

    const OrreView& view() const{ return m_view; }
    const VideoSnapshot& screen() const{ return m_screen; }

    //  Takes a new picture.
    bool snapshot(){
        VideoSnapshot now = m_env.console.video().snapshot();
        if (!now){
            return false;
        }
        m_screen = std::move(now);
        m_view.look_for_borders(*m_screen.frame);
        return true;
    }
    //  The text in a part of the last picture.
    std::string read(const ImageFloatBox& box, OCR::PageSegMode mode = OCR::PageSegMode::AUTO) const{
        return OCR::ocr_read(Language::English, extract_box_reference(*m_screen.frame, box), mode);
    }

    OrreLook look(){
        snapshot();
        OrreLook ret;
        ret.text = read(m_view.text());
        const OrreScreen screen = orre_screen(ret.text);
        if (screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES){
            ret.chosen = m_view.chosen(*m_screen.frame);
        }
        if (screen == OrreScreen::MOVES){
            for (size_t c = 0; c < ret.moves.size(); c++){
                ret.moves[c] = one_line(read(m_view.move(c), OCR::PageSegMode::SINGLE_LINE));
            }
            ret.pp = read_orre_pp(read(m_view.pp(), OCR::PageSegMode::SINGLE_LINE));
            if (ret.pp < 0){
                ret.pp = read_orre_pp(ret.text);
            }
        }
        if (screen != OrreScreen::NOTHING && ret.text != m_last_text){
            m_last_text = ret.text;
            m_env.log("On the screen: " + one_line(ret.text));
        }
        return ret;
    }

    void do_step(const OrreStep& step, int chosen_before){
        press(step.press, Milliseconds(step.wait_ms));
        //  The mark did not move: some games only take one of the two.
        const bool direction =
            step.press == OrrePress::UP || step.press == OrrePress::DOWN ||
            step.press == OrrePress::LEFT || step.press == OrrePress::RIGHT;
        if (direction && chosen_before >= 0 && snapshot() && m_view.chosen(*m_screen.frame) == chosen_before){
            m_stick = !m_stick;
        }
    }

    //  Presses it, and is back after "wait" from the moment it is released.
    void press(OrrePress button, Milliseconds wait){
        const bool app = m_console == OrreConsole::GAMECUBE_APP;
        switch (button){
        case OrrePress::NOTHING:    m_context.wait_for(wait); return;
        //  A BlueRetro adapter goes by the places of the buttons.
        case OrrePress::A:          press(app ? BUTTON_A : BUTTON_B, wait); return;
        case OrrePress::B:          press(app ? BUTTON_B : BUTTON_Y, wait); return;
        case OrrePress::UP:         direction(DPAD_UP, 0, +1, wait); return;
        case OrrePress::DOWN:       direction(DPAD_DOWN, 0, -1, wait); return;
        case OrrePress::LEFT:       direction(DPAD_LEFT, -1, 0, wait); return;
        case OrrePress::RIGHT:      direction(DPAD_RIGHT, +1, 0, wait); return;
        }
    }
    void press(Button button, Milliseconds wait){
        pbf_press_button(m_context, button, PRESS, wait);
        m_context.wait_for_all_requests();
    }
    void use_other_direction(){
        m_stick = !m_stick;
    }

private:
    void direction(DpadPosition dpad, double x, double y, Milliseconds wait){
        if (m_stick){
            pbf_move_left_joystick(m_context, {x, y}, PRESS, wait);
        }else{
            pbf_press_dpad(m_context, dpad, PRESS, wait);
        }
        m_context.wait_for_all_requests();
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    OrreConsole m_console;
    OrreView m_view;
    VideoSnapshot m_screen;
    std::string m_last_text;
    bool m_stick = false;
};

}   //  namespace


void add_pokemon_xd_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- " + STRING_POKEMON + " XD ----");
    list.emplace_back(std::make_unique<PokemonXdShinyEevee_Descriptor>());
    list.emplace_back(std::make_unique<OrreColosseumRounds_Descriptor>(OrreGame::XD));
}
void add_pokemon_colosseum_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- " + STRING_POKEMON + " Colosseum ----");
    list.emplace_back(std::make_unique<OrreColosseumRounds_Descriptor>(OrreGame::COLOSSEUM));
    add_ageto_celebi_programs(list);
}



//
//  Colosseum Rounds
//

OrreColosseumRounds_Descriptor::OrreColosseumRounds_Descriptor(OrreGame game)
    : SingleSwitchProgramDescriptor(
        game == OrreGame::XD ? "PokemonXD:ColosseumRounds" : "PokemonColosseum:ColosseumRounds",
        game_name(game), "Colosseum Rounds",
        "",
        "Play rounds of a colosseum one after the other, for money and levels.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
    , m_game(game)
{}

struct OrreColosseumRounds_Descriptor::Stats : public StatsTracker{
    Stats()
        : won(m_stats["Won"])
        , lost(m_stats["Lost"])
    {
        m_display_order.emplace_back("Won");
        m_display_order.emplace_back("Lost", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& won;
    std::atomic<uint64_t>& lost;
};
std::unique_ptr<StatsTracker> OrreColosseumRounds_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> OrreColosseumRounds_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<OrreColosseumRounds>(m_game);
}


OrreColosseumRounds::OrreColosseumRounds(OrreGame game)
    : m_game(game)
    , HOW_TO(
        "<b>Before you start:</b> the game must be in English. Save, stand in front of the desk of a colosseum, look at "
        "the person behind it, and close every text. In Pokemon XD that is the colosseum of Pyrite Town or of Realgam "
        "Tower; in Pokemon Colosseum it is Phenac Stadium, or the colosseum of Pyrite Town, The Under or Deep. Bring a "
        "strong party: it goes in as it is. Phenac Stadium does not take Shadow Pokemon.<br><br>"
        "The program enters, plays the four battles of the round and begins again. It never saves, and it never "
        "forgets a move for a new one. <b>In Pokemon Colosseum a lost round can cost half of your money.</b><br><br>"
        "Experimental: made after videos of the games, not tried on a console yet. Watch the first round."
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
    , ROUNDS(
        "<b>Rounds:</b><br>How many rounds to play.",
        LockMode::UNLOCK_WHILE_RUNNING,
        10, 1, 9999
    )
    , MOVES(
        false,
        "<b>Moves to use:</b><br>As the game writes them, the best one first, with a comma between them. A Pokemon "
        "that has none of them uses the move that is chosen already. A move without PP is left out.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "Surf, Earthquake, Psychic"
    )
    , MAX_LOSSES(
        "<b>Stop after this many lost rounds in a row:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 100
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CONSOLE);
    PA_ADD_OPTION(ROUNDS);
    PA_ADD_OPTION(MOVES);
    PA_ADD_OPTION(MAX_LOSSES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void OrreColosseumRounds::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    OrreColosseumRounds_Descriptor::Stats& stats = env.current_stats<OrreColosseumRounds_Descriptor::Stats>();

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (!context->is_ready()){
        throw UserSetupError(env.logger(), "Controller is not ready.");
    }
    OrrePlayer player(env, context, m_game, CONSOLE);
    const std::vector<DqWords> favourites = split_words(MOVES);

    uint16_t lost_in_a_row = 0;
    for (uint32_t number = 1; number <= ROUNDS; number++){
        env.log("Round " + std::to_string(number), COLOR_PURPLE);
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        OrreRound round(favourites, current_time());
        while (round.state() == OrreRound::State::AT_THE_DESK || round.state() == OrreRound::State::FIGHTING){
            const OrreLook look = player.look();
            player.do_step(round.step(look, current_time()), look.chosen);
        }
        if (round.state() == OrreRound::State::STUCK){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT, round.problem(), env.console
            );
        }
        if (round.state() == OrreRound::State::WON){
            stats.won++;
            lost_in_a_row = 0;
            env.log("Won, after " + std::to_string(round.commands()) + " commands.", COLOR_GREEN);
        }else{
            stats.lost++;
            lost_in_a_row++;
            env.log("The round ended without a win.", COLOR_ORANGE);
        }
        env.update_stats();
        if (lost_in_a_row >= MAX_LOSSES){
            env.log("Lost " + std::to_string(lost_in_a_row) + " rounds in a row: it stops here.", COLOR_RED);
            break;
        }
    }

    //  The last words of the desk, with B: A would talk to it again.
    const WallClock limit = current_time() + 60s;
    for (int quiet = 0; quiet < 4 && current_time() < limit;){
        const bool text = orre_screen(player.look().text) != OrreScreen::NOTHING;
        quiet = text ? 0 : quiet + 1;
        player.press(text ? OrrePress::B : OrrePress::NOTHING, 700ms);
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//
//  Shiny Eevee
//

PokemonXdShinyEevee_Descriptor::PokemonXdShinyEevee_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonXD:ShinyEevee",
        game_name(OrreGame::XD), "Shiny Eevee",
        "",
        "Begin a new game with a shiny Eevee. The program calculates the moment on which to confirm your name.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct PokemonXdShinyEevee_Descriptor::Stats : public StatsTracker{
    Stats()
        : tries(m_stats["Tries"])
        , shiny(m_stats["Shiny"])
        , failed(m_stats["Errors"])
    {
        m_display_order.emplace_back("Tries");
        m_display_order.emplace_back("Shiny");
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& tries;
    std::atomic<uint64_t>& shiny;
    std::atomic<uint64_t>& failed;
};
std::unique_ptr<StatsTracker> PokemonXdShinyEevee_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PokemonXdShinyEevee_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PokemonXdShinyEevee>();
}


namespace{

const IntegerEnumDropdownDatabase& nature_database(){
    static const IntegerEnumDropdownDatabase database = [](){
        IntegerEnumDropdownDatabase ret;
        ret.add(0, "any", "Any");
        for (size_t c = 0; c < xd_nature_names().size(); c++){
            std::string slug = xd_nature_names()[c];
            slug[0] = (char)(slug[0] - 'A' + 'a');
            ret.add(c + 1, slug, xd_nature_names()[c]);
        }
        return ret;
    }();
    return database;
}

//  One try of Shiny Eevee: from the suspend point to the summary of the Eevee.
class XdEeveeTry{
public:
    XdEeveeTry(SingleSwitchProgramEnvironment& env, ProControllerContext& context, OrrePlayer& player)
        : m_env(env)
        , m_context(context)
        , m_player(player)
    {}

    //  What went wrong, or nothing.
    std::string run(double wait, XdEeveeSeen& seen, ResetPictures& pictures){
        std::string failed = load_and_confirm(wait);
        if (failed.empty()) failed = play_to_the_lab();
        if (failed.empty()) failed = open_summary();
        if (failed.empty()) failed = read_summary(seen, pictures);
        return failed;
    }

private:
    int suspend_row(){
        return m_player.snapshot() ? suspend_menu_row(*m_player.screen().frame) : -1;
    }

    std::string load_and_confirm(double wait){
        //  Never A before the right row and the right suspend point are seen:
        //  the row below it saves over one.
        int row = -1;
        for (int c = 0; c < 4 && row < 0; c++){
            m_player.press(BUTTON_MINUS, 1500ms);
            row = suspend_row();
            if (row < 0){
                m_context.wait_for(1000ms);
                row = suspend_row();
            }
        }
        if (row < 0){
            return "the Suspend Menu did not open";
        }
        for (int c = 0; c < 10 && row != 1; c++){
            m_player.press(row < 1 ? OrrePress::DOWN : OrrePress::UP, 400ms);
            row = suspend_row();
        }
        if (row != 1){
            return "\"Load Suspend Point\" could not be chosen";
        }
        m_player.press(BUTTON_A, 1200ms);
        bool first = false;
        for (int c = 0; c < 5 && !first; c++){
            first = m_player.snapshot() && suspend_menu_first_slot(*m_player.screen().frame);
            if (!first){
                m_player.press(OrrePress::UP, 500ms);
            }
        }
        if (!first){
            m_player.press(BUTTON_B, 500ms);
            return "the first suspend point could not be chosen";
        }

        //  Both presses go to the board at once: it keeps the time between
        //  them better than the computer does.
        const Milliseconds time((int64_t)std::llround(wait * 1000));
        const WallClock loaded = current_time();
        ProControllerContext timed(m_context, m_env.console.controller<ProController>());
        pbf_press_button(timed, BUTTON_A, PRESS, time - PRESS);
        pbf_press_button(timed, BUTTON_A, PRESS, 200ms);

        //  In the meantime: is it the right suspend point?
        m_context.wait_until(loaded + 2500ms);
        bool asked = false;
        do{
            if (m_player.snapshot()){
                const std::string text = m_player.read(m_player.view().game());
                asked = orre_says(text, "YES") && orre_says(text, "OK");
            }
        }while (!asked && current_time() < loaded + 3500ms);
        if (!asked){
            timed.cancel_now();
            return "the first suspend point is not on the question if your name is OK";
        }
        timed.wait_for_all_requests();
        return "";
    }

    //  The film, the battle that the game begins with, and the words after it.
    std::string play_to_the_lab(){
        m_context.wait_for(FILM);

        OrreRound battle(split_words("Earthquake"), current_time());
        battle.begin_fighting(current_time());
        bool over = false;
        int give_ins = 0;
        int quiet = 0;
        const WallClock limit = current_time() + 6min;
        WallClock last_battle = current_time() + 60s;
        while (current_time() < limit){
            const OrreLook look = m_player.look();
            const OrreScreen screen = orre_screen(look.text);
            if (screen == OrreScreen::COMMAND || screen == OrreScreen::MOVES){
                last_battle = current_time();
                quiet = 0;
                if (screen == OrreScreen::COMMAND && give_ins < 2){
                    //  GIVE IN is at the bottom right.
                    if (look.chosen == 3){
                        give_ins++;
                        m_player.press(OrrePress::A, 1500ms);
                    }else{
                        const OrrePress press = look.chosen == 1 ? OrrePress::DOWN : OrrePress::RIGHT;
                        m_player.do_step({press, 300}, look.chosen);
                        if (++m_moves > 8){
                            give_ins = 2;
                        }
                    }
                    continue;
                }
                m_player.do_step(battle.step(look, current_time()), look.chosen);
                continue;
            }
            if (screen != OrreScreen::NOTHING){
                quiet = 0;
                for (const char* words : {"This will do for today", "well-played battle", "raising other POKEMON"}){
                    over |= orre_says(look.text, words);
                }
                m_player.press(over ? OrrePress::B : OrrePress::A, 600ms);
                continue;
            }
            quiet++;
            over |= current_time() - last_battle > 40s;
            if (over && quiet >= 3){
                quiet = 0;
                if (open_menu()){
                    return "";
                }
                continue;
            }
            m_context.wait_for(500ms);
        }
        return "the game did not get to the lab";
    }

    //  The menu of X: only when the player can walk.
    bool open_menu(){
        m_player.press(BUTTON_X, 1000ms);
        return menu_is_open();
    }
    bool menu_is_open(){
        if (!m_player.snapshot()){
            return false;
        }
        const std::string text = m_player.read(m_player.view().field_menu());
        return orre_says(text, "SAVE") && orre_says(text, "EXIT");
    }

    std::string open_summary(){
        for (int tries = 0; tries < 3; tries++){
            //  POKEMON is the first one of the menu, Eevee the only one of the
            //  party, SUMMARY the first one of what to do with it.
            for (int c = 0; c < 6; c++){
                m_player.press(OrrePress::A, 1500ms);
                if (m_player.snapshot() && has_id(m_player.read(m_player.view().game()))){
                    return "";
                }
            }
            for (int c = 0; c < 6; c++){
                m_player.press(OrrePress::B, 700ms);
            }
            for (int c = 0; c < 4 && !open_menu(); c++){}
        }
        return "the summary of the Eevee did not open";
    }
    static bool has_id(const std::string& text){
        XdEeveeSeen seen;
        read_xd_summary(text, seen);
        return seen.trainer_id >= 0;
    }

    std::string read_summary(XdEeveeSeen& seen, ResetPictures& pictures){
        //  Until two looks in a row say the same.
        XdEeveeSeen last;
        for (int c = 0; c < 6; c++){
            m_player.snapshot();
            seen = XdEeveeSeen();
            read_xd_summary(m_player.read(m_player.view().game()), seen);
            if (seen.trainer_id >= 0 && seen.nature >= 0 && seen.trainer_id == last.trainer_id && seen.nature == last.nature){
                break;
            }
            last = seen;
            m_context.wait_for(300ms);
        }
        if (seen.trainer_id < 0){
            return "the ID of the Eevee could not be read";
        }
        pictures.add(*m_player.screen().frame);

        XdStats stats{};
        for (int c = 0; c < 8; c++){
            if (c == 0 || c == 3){
                m_player.press(OrrePress::RIGHT, 1000ms);
            }
            m_player.snapshot();
            const std::string text = m_player.read(m_player.view().game());
            if (has_id(text)){
                //  Still the first page.
                m_player.use_other_direction();
                m_player.press(OrrePress::RIGHT, 1000ms);
                continue;
            }
            XdEeveeSeen page;
            read_xd_summary(text, page);
            const bool complete = std::none_of(page.stats.begin(), page.stats.end(), [](int stat){ return stat < 0; });
            if (complete && page.stats == stats){
                seen.stats = stats;
                break;
            }
            stats = page.stats;
        }
        //  (Without the stats it takes a try more.)
        return "";
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    OrrePlayer& m_player;
    int m_moves = 0;
};

}   //  namespace


PokemonXdShinyEevee::PokemonXdShinyEevee()
    : HOW_TO(
        "For the GameCube app of Nintendo Switch Online on the Switch 2, because the program needs its suspend "
        "points. <b>Use the American version of the game</b>, in English: in the European one the moment makes no "
        "difference.<br><br>"
        "<b>Before you start:</b> begin a new game and type your name. When the game asks if the name is OK, with YES "
        "chosen, open the Suspend Menu (the minus button) and make a suspend point in <b>the first slot</b>. "
        "<b>What is in that slot now is replaced by it.</b> Then start this program. It only loads that suspend "
        "point and never makes or changes one.<br><br>"
        "Your Trainer ID and your Eevee are decided when the name is confirmed. The first tries tell the program how "
        "that works out on your console. After that it aims at a shiny Eevee every time, and is often just too early "
        "or too late. A try takes two to six minutes and now and then up to twenty, most of it waiting on the "
        "question about the name. In a test on the computer it took half an hour on average, and with a nature some "
        "hours.<br><br>"
        "When it is there, the program stops on its summary: save the game yourself.<br><br>"
        "Experimental: the calculation was checked with shiny Eevees in videos of players, the program was not tried "
        "on a console yet. Watch the first tries."
    )
    , NATURE(
        "<b>Nature:</b><br>With a nature it takes much longer: only one in 25 shiny Eevees has it. One try can wait "
        "for up to three hours on the question if the name is OK: in the Sleep Mode settings of the Switch, set "
        "Auto-Sleep for the TV to Never first.",
        nature_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , MAX_TRIES(
        "<b>Stop after this many tries:</b><br>0 goes on until the Eevee is shiny.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 60000
    )
    , NOTIFICATION_FOUND("Found", true, true, ImageAttachmentMode::JPG, {"Notifs", "Showcase"})
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(NATURE);
    PA_ADD_OPTION(MAX_TRIES);
    PA_ADD_OPTION(KEEP_PICTURES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void PokemonXdShinyEevee::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    PokemonXdShinyEevee_Descriptor::Stats& stats = env.current_stats<PokemonXdShinyEevee_Descriptor::Stats>();

    ProControllerContext context(scope, env.console.controller<ProController>());
    if (!context->is_ready()){
        throw UserSetupError(env.logger(), "Controller is not ready.");
    }
    OrrePlayer player(env, context, OrreGame::XD, OrreConsole::GAMECUBE_APP);
    ResetPictures pictures(env.console, "XD-ShinyEevee", KEEP_PICTURES);

    const int nature = (int)NATURE.current_value() - 1;
    XdEeveeHunt hunt(nature, MAX_WAIT);
    int failed_tries = 0;
    int useless_tries = 0;
    for (uint32_t number = 1;; number++){
        const uint32_t max_tries = MAX_TRIES;
        if (max_tries != 0 && number > max_tries){
            env.log("No shiny Eevee in " + std::to_string(max_tries) + " tries.", COLOR_ORANGE);
            break;
        }
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        const XdEeveeHunt::Plan plan = hunt.next();
        if (plan.out_of_reach){
            throw UserSetupError(
                env.logger(),
                "From this suspend point no such Eevee comes in the next hours. Make the suspend point again, and start "
                "the program again."
            );
        }
        std::string text = "Try " + std::to_string(number) + ": YES after " + minutes(plan.wait);
        if (plan.target){
            text += ", for a shiny one with ID " + std::to_string(plan.target->trainer_id) + " ("
                + xd_nature_names()[(size_t)plan.target->nature] + ", " + (plan.target->male ? "male" : "female") + ")";
        }
        env.log(text, COLOR_PURPLE);

        XdEeveeSeen seen;
        const std::string failed = XdEeveeTry(env, context, player).run(plan.wait, seen, pictures);
        stats.tries++;
        if (!failed.empty()){
            stats.failed++;
            env.update_stats();
            env.log("This try did not get to the Eevee: " + failed + ".", COLOR_RED);
            if (++failed_tries >= MAX_FAILED_TRIES){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    std::to_string(MAX_FAILED_TRIES) + " tries in a row did not get to the Eevee. The last one: "
                        + failed + ".",
                    env.console
                );
            }
            continue;
        }
        failed_tries = 0;

        env.log("The Eevee: " + seen.to_str());
        const XdEeveeHunt::Result result = hunt.add(plan.wait, seen);
        switch (result.outcome){
        case XdEeveeHunt::Outcome::SHINY:{
            stats.shiny++;
            env.update_stats();
            const XdEevee& eevee = *result.eevee;
            std::string found = xd_nature_names()[(size_t)eevee.nature] + (eevee.male ? ", male" : ", female") + ", ID "
                + std::to_string(eevee.trainer_id) + ", IVs ";
            for (size_t c = 0; c < eevee.ivs.size(); c++){
                found += (c == 0 ? "" : "/") + std::to_string(eevee.ivs[c]);
            }
            found += ". The game waits on its summary. It is not saved yet.";
            if (result.read_differently){
                found += " One thing on the summary was read differently (" + seen.to_str() + "): look at it before you save.";
            }
            env.log("Shiny: " + found, COLOR_GREEN);
            send_program_notification(
                env, NOTIFICATION_FOUND, COLOR_GREEN,
                "Found", {{"Shiny Eevee:", found}}, "", *player.screen().frame, true
            );
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        }
        case XdEeveeHunt::Outcome::FITS:
            env.log(
                result.steps_off
                ? std::to_string(std::abs(*result.steps_off)) + (std::abs(*result.steps_off) == 1 ? " step too " : " steps too ")
                    + (*result.steps_off < 0 ? "early" : "late")
                    + " (about " + std::to_string((int)std::llround(hunt.steps_per_second())) + " steps a second)."
                : "It fits with the tries before it."
            );
            break;
        case XdEeveeHunt::Outcome::LEARNING:
            env.log("Another try is needed to know where the game is.");
            break;
        case XdEeveeHunt::Outcome::IMPOSSIBLE:
            env.log("No Eevee looks like that: something was read wrong. This try does not count.", COLOR_ORANGE);
            break;
        case XdEeveeHunt::Outcome::DOES_NOT_FIT:
            env.log("It does not fit with the tries before it. This try does not count.", COLOR_ORANGE);
            break;
        case XdEeveeHunt::Outcome::STARTED_AGAIN:
            env.log("It does not fit with the tries before it: the calculation begins again.", COLOR_ORANGE);
            break;
        case XdEeveeHunt::Outcome::STANDS_STILL:
            throw UserSetupError(
                env.logger(),
                "A longer wait gives the same Eevee. That is the European version of the game: choose the American one in "
                "the settings of the GameCube app, and make the suspend point there."
            );
        }
        env.update_stats();
        useless_tries = result.outcome == XdEeveeHunt::Outcome::FITS ? 0 : useless_tries + 1;
        if (useless_tries >= MAX_USELESS_TRIES){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                std::to_string(MAX_USELESS_TRIES) + " tries in a row do not fit together. The summary is read wrong, or "
                    "the time that this console needs differs too much. The last one: " + seen.to_str() + ".",
                env.console
            );
        }
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



}
}
