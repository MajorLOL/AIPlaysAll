/*  AIPlaysAll Pokemon Colosseum: the programs around the seed
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <sstream>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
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
#include "AIPlaysAll_PokemonColosseumSeed.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;
using namespace Pokemon;
using namespace std::chrono_literals;


namespace{

//  This game runs at 30 pictures a second: shorter presses can get lost.
constexpr Milliseconds PRESS(120);

//  To get from A to a team that is read, and back with B.
constexpr auto TEAM_LIMIT = 20s;
constexpr auto BACK_LIMIT = 15s;
//  A press that did nothing is done again after this time.
constexpr auto PRESS_AGAIN = 5s;

//  So many teams in a row that cannot be read: stop.
constexpr int MOST_UNREAD = 3;
//  No state fits after this many teams: stop.
constexpr size_t MOST_TEAMS = 28;
//  When nothing fits, look at this many more before the next calculation.
constexpr size_t MORE_TEAMS = 4;
//  Of all teams, these are calculated with.
constexpr size_t LAST_TEAMS = 12;

//  How long the name screen has to be open: the name has to be typed in it.
//  Not much longer than needed: the shorter, the more exact.
constexpr uint32_t NAME_SHORTEST = 25 * 60;
constexpr uint32_t OWN_NAME_SHORTEST = 60 * 60;
constexpr uint32_t NAME_ROOM = 90 * 60;
//  And this much time has to be left on the question if the name is OK.
constexpr auto NAME_MARGIN = 1500ms;

//  The player goes to NEW GAME himself, and leaves the controller there for this
//  long.
constexpr auto PLAYER_LIMIT = 15min;
constexpr auto PLAYER_REST = 10s;
//  A question after NEW GAME has come after this time.
constexpr auto NEXT_QUESTION = 4s;

constexpr const char* NEW_GAME_TARGET = "new-game";


const std::string& game_name(){
    static const std::string NAME = STRING_POKEMON + " Colosseum";
    return NAME;
}

std::string one_line(std::string text){
    std::replace(text.begin(), text.end(), '\n', ' ');
    return text;
}

std::string hex(uint32_t state){
    return tostr_hex_padded(8, state);
}

std::string five_digits(uint16_t id){
    return tostr_padded(5, id);
}

std::string trim(const std::string& text){
    const size_t first = text.find_first_not_of(" \t\r\n");
    return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

std::string about_time(double seconds){
    return seconds < 90
        ? "about " + std::to_string((int)std::ceil(seconds / 5) * 5) + " seconds"
        : "about " + std::to_string((int)std::lround(seconds / 60)) + " minutes";
}

//  The words of a text without signs, in small letters, with a space around
//  each of them.
std::string plain_words(const std::string& text){
    std::string ret = " ";
    for (char ch : text){
        if (ch >= 'A' && ch <= 'Z'){
            ch = (char)(ch - 'A' + 'a');
        }
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')){
            ret += ch;
        }else if (ret.back() != ' '){
            ret += ' ';
        }
    }
    if (ret.back() != ' '){
        ret += ' ';
    }
    return ret;
}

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

//  Not the ones of the Japanese e-cards: the game has to be in English.
const std::vector<ColosseumTarget>& offered_targets(){
    static const std::vector<ColosseumTarget> TARGETS = []{
        std::vector<ColosseumTarget> ret;
        for (const ColosseumTarget& target : colosseum_targets()){
            if (!target.japanese_only){
                ret.emplace_back(target);
            }
        }
        return ret;
    }();
    return TARGETS;
}
const IntegerEnumDropdownDatabase& target_database(){
    static const IntegerEnumDropdownDatabase database = [](){
        IntegerEnumDropdownDatabase ret;
        for (size_t c = 0; c < offered_targets().size(); c++){
            ret.add(c, offered_targets()[c].slug, offered_targets()[c].name);
        }
        return ret;
    }();
    return database;
}

EnumDropdownDatabase<OrreConsole> console_database(){
    return {
        {OrreConsole::GAMECUBE_APP, "gamecube-app", "Switch 2, the GameCube app of Nintendo Switch Online"},
        {OrreConsole::GAMECUBE,     "gamecube",     "GameCube, with a BlueRetro adapter"},
    };
}

}   //  namespace


//
//  What is on the screen
//

ColosseumMenu colosseum_menu(const std::string& text){
    if (colosseum_look(text)){
        return ColosseumMenu::TEAM;
    }
    const int ranks = orre_says(text, "Hard") + orre_says(text, "Normal") + orre_says(text, "Easy");
    if (orre_says(text, "Ultimate") && ranks >= 1){
        return ColosseumMenu::RANKS;
    }
    if (orre_says(text, "Single Battle") && orre_says(text, "Double Battle")){
        return ColosseumMenu::RULES;
    }
    if (orre_says(text, "Battle Now") && (orre_says(text, "Colosseum Battle") || orre_says(text, "Gang Battle") || orre_says(text, "Solo Battle"))){
        return ColosseumMenu::BATTLE_MODE;
    }
    if (orre_says(text, "Story Mode") && orre_says(text, "Battle Mode")){
        return ColosseumMenu::MAIN;
    }
    const std::string words = plain_words(text);
    if (words.find(" yes ") != std::string::npos && words.find(" no ") != std::string::npos){
        return ColosseumMenu::QUESTION;
    }
    if (orre_says(text, "New Game")){
        return ColosseumMenu::NEW_GAME;
    }
    return ColosseumMenu::OTHER;
}

std::optional<ColosseumLook> colosseum_look(const std::string& text){
    std::optional<ColosseumLook> ret;
    int most = 0;
    bool certain = false;
    for (size_t c = 0; c < COLOSSEUM_RANKS; c++){
        const ColosseumTeamRead read = colosseum_read_team(text, (ColosseumRank)c);
        if (read.names > most){
            most = read.names;
            certain = read.certain();
            ret = ColosseumLook{(ColosseumRank)c, {read.trainer, read.team}};
        }else if (read.names == most){
            //  Two lists have as many of these names: it can be both.
            certain = false;
        }
    }
    if (!certain){
        return std::nullopt;
    }
    return ret;
}


//
//  The last try
//

std::string ColosseumLastTry::to_str() const{
    if (target.empty()){
        return "";
    }
    return target + " " + std::to_string(state) + " " + std::to_string(steps) + " " + std::to_string(even) + " " + std::to_string(odd);
}
ColosseumLastTry ColosseumLastTry::from_str(const std::string& text){
    ColosseumLastTry ret;
    std::istringstream stream(text);
    if (!(stream >> ret.target >> ret.state >> ret.steps >> ret.even >> ret.odd)){
        return {};
    }
    return ret;
}
int ColosseumLastTry::parity() const{
    constexpr uint32_t ENOUGH = 3;
    if (even >= ENOUGH && odd == 0){
        return 0;
    }
    if (odd >= ENOUGH && even == 0){
        return 1;
    }
    return -1;
}


namespace{

//
//  Playing
//

//  Looks at the menus and presses the buttons of the GameCube.
class MenuPlayer{
public:
    MenuPlayer(SingleSwitchProgramEnvironment& env, ProControllerContext& context, OrreConsole console)
        : m_env(env)
        , m_context(context)
        , m_app(console == OrreConsole::GAMECUBE_APP)
        , m_view(OrreGame::COLOSSEUM, console)
    {
        if (!context->is_ready()){
            throw UserSetupError(env.logger(), "Controller is not ready.");
        }
        if (!snapshot()){
            throw UserSetupError(env.logger(), "There is no picture of the console: check the capture card.");
        }
        //  The first text takes the longest: the model is loaded.
        OCR::ensure_ocr_instances(Language::English, 1);
        read();
    }

    SingleSwitchProgramEnvironment& env(){ return m_env; }
    ProControllerContext& context(){ return m_context; }

    bool snapshot(){
        VideoSnapshot now = m_env.console.video().snapshot();
        if (!now){
            return false;
        }
        m_screen = std::move(now);
        m_view.look_for_borders(*m_screen.frame);
        return true;
    }
    const VideoSnapshot& screen() const{ return m_screen; }

    //  A new picture, and all the text in it. Every second time it is read in
    //  another way: what one of them misses, the other one often has.
    std::string read(){
        m_context.throw_if_cancelled();
        snapshot();
        m_reads++;
        const std::string text = OCR::ocr_read(
            Language::English, extract_box_reference(*m_screen.frame, m_view.game()),
            m_reads % 2 == 0 ? OCR::PageSegMode::AUTO : OCR::PageSegMode::SINGLE_BLOCK
        );
        if (text != m_last_text){
            m_last_text = text;
            if (!trim(text).empty()){
                m_env.log("On the screen: " + one_line(text));
            }
        }
        return text;
    }

    //  A BlueRetro adapter goes by the places of the buttons.
    void a(Milliseconds wait){ press(m_app ? BUTTON_A : BUTTON_B, wait); }
    void b(Milliseconds wait){ press(m_app ? BUTTON_B : BUTTON_Y, wait); }
    void start(Milliseconds wait){ press(BUTTON_PLUS, wait); }
    void up_or_down(bool up, Milliseconds wait){
        pbf_press_dpad(m_context, up ? DPAD_UP : DPAD_DOWN, PRESS, wait);
        m_context.wait_for_all_requests();
    }

    //  Waits until one of these screens has not changed for some time: the
    //  player has left the controller.
    bool wait_for_rest(std::initializer_list<ColosseumMenu> menus, WallDuration rest, WallDuration limit){
        const WallClock deadline = current_time() + limit;
        ColosseumMenu last = ColosseumMenu::OTHER;
        WallClock since = current_time();
        while (current_time() < deadline){
            const WallClock looked = current_time();
            const ColosseumMenu menu = colosseum_menu(read());
            if (menu != last || std::find(menus.begin(), menus.end(), menu) == menus.end()){
                last = menu;
                since = looked;
            }else if (looked - since > rest){
                return true;
            }
            m_context.wait_for(100ms);
        }
        return false;
    }

    //  Waits until the text is one of these screens, seen twice in a row.
    ColosseumMenu wait_for(std::initializer_list<ColosseumMenu> menus, WallDuration limit){
        const WallClock deadline = current_time() + limit;
        ColosseumMenu last = ColosseumMenu::OTHER;
        while (true){
            const ColosseumMenu menu = colosseum_menu(read());
            if (menu == last && std::find(menus.begin(), menus.end(), menu) != menus.end()){
                return menu;
            }
            last = menu;
            if (current_time() > deadline){
                return ColosseumMenu::OTHER;
            }
            m_context.wait_for(100ms);
        }
    }

    [[noreturn]] void fail(const std::string& text){
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, text, m_env.console);
    }

private:
    void press(Button button, Milliseconds wait){
        pbf_press_button(m_context, button, PRESS, wait);
        m_context.wait_for_all_requests();
    }

private:
    SingleSwitchProgramEnvironment& m_env;
    ProControllerContext& m_context;
    bool m_app;
    OrreView m_view;
    VideoSnapshot m_screen;
    std::string m_last_text;
    size_t m_reads = 0;
};


//  Looks at teams of Battle Now, and knows where the generator is.
class BattleNow{
public:
    BattleNow(MenuPlayer& player, std::atomic<uint64_t>& teams, std::atomic<uint64_t>& found)
        : m_player(player)
        , m_env(player.env())
        , m_teams(teams)
        , m_found(found)
    {
        if (m_player.wait_for({ColosseumMenu::RANKS}, 8s) != ColosseumMenu::RANKS){
            m_player.fail(
                "This is not the list with Ultimate, Hard, Normal and Easy. In the main menu choose BATTLE MODE, BATTLE NOW "
                "and SINGLE BATTLE, stop on that list, and start the program again. The game must be in English."
            );
        }
    }

    //  Looks at teams until it is certain where the generator is.
    void find(){
        std::vector<ColosseumTeam> teams;
        std::vector<ColosseumFound> candidates;
        size_t calculate_at = COLOSSEUM_ENOUGH_TEAMS;
        int unread = 0;
        for (size_t looks = 0;; looks++){
            if (looks >= MOST_TEAMS){
                m_player.fail(
                    "No state of the generator gives the teams that were read. Something else takes numbers in between, or "
                    "teams were read wrong: compare the log with the screen."
                );
            }
            const std::optional<ColosseumLook> look = look_at(ColosseumRank::ULTIMATE);
            if (!look){
                unread++;
                if (unread >= MOST_UNREAD){
                    m_player.fail("The names of the teams cannot be read. The game must be in English.");
                }
                teams.clear();
                candidates.clear();
                calculate_at = COLOSSEUM_ENOUGH_TEAMS;
                continue;
            }
            unread = 0;
            if (look->rank != ColosseumRank::ULTIMATE){
                //  The mark was somewhere else: now it is known where.
                teams.clear();
                candidates.clear();
                calculate_at = COLOSSEUM_ENOUGH_TEAMS;
                continue;
            }
            teams.emplace_back(look->team);
            m_env.log("Team " + std::to_string(teams.size()) + ": " + colosseum_team_text(look->rank, look->team));

            if (!candidates.empty()){
                std::vector<ColosseumFound> left;
                for (const ColosseumFound& candidate : candidates){
                    const ColosseumRoll roll = colosseum_roll(candidate.state);
                    //  (Two of them can end on the same state: then they are one.)
                    if (roll.seen == look->team && std::none_of(left.begin(), left.end(), [&](const ColosseumFound& other){
                        return other.state == roll.end;
                    })){
                        left.emplace_back(ColosseumFound{roll.end, candidate.fits + 1});
                    }
                }
                candidates = std::move(left);
                if (candidates.size() == 1){
                    m_state = candidates[0].state;
                    m_found++;
                    m_env.update_stats();
                    m_env.log("This team was expected. The seed is now " + hex(m_state) + ".", COLOR_GREEN);
                    return;
                }
                if (!candidates.empty()){
                    continue;
                }
                m_env.log("This team was not expected: a team was read wrong, or it was chance.", COLOR_ORANGE);
                calculate_at = teams.size() + MORE_TEAMS;
            }
            if (teams.size() < calculate_at){
                continue;
            }

            candidates = calculate(teams);
            if (candidates.empty()){
                m_env.log("No state gives these teams: one was read wrong. Looking at more.", COLOR_ORANGE);
                calculate_at = teams.size() + MORE_TEAMS;
            }else{
                m_env.log(
                    candidates.size() == 1
                        ? "One state fits: " + hex(candidates[0].state) + ". One more team to check it."
                        : std::to_string(candidates.size()) + " states fit. More teams say which one it is."
                );
            }
        }
    }

    uint32_t state() const{ return m_state; }

    //  Seconds for one team, measured.
    double seconds_per_look() const{
        return m_timed_looks == 0 ? 5 : std::max(m_look_seconds / (double)m_timed_looks, 0.5);
    }

    //  Looks at one team of this list and goes along with the generator. False:
    //  it was another list than this one ("rank" says which). When the team was
    //  not the expected one, the state is searched again, and it is false too.
    bool follow(ColosseumRank rank){
        const std::optional<ColosseumLook> look = look_at(rank);
        if (look){
            const ColosseumRoll roll = colosseum_roll(m_state, look->rank);
            if (roll.seen == look->team){
                m_state = roll.end;
                m_env.log(colosseum_rank_name(look->rank) + ": " + colosseum_team_short(look->rank, look->team) + ", as expected.");
                return look->rank == rank;
            }
        }
        m_env.log("That is not the team that was expected. Looking for the seed again.", COLOR_ORANGE);
        m_lost++;
        if (m_lost >= 4){
            m_player.fail("The generator went somewhere else than calculated, again and again. Compare the log with the screen.");
        }
        find();
        return false;
    }

    //  After the first team of another list than Ultimate: does the mark stay
    //  there, or go back to the top? Two looks at teams say so.
    void learn_mark(){
        if (!m_stays){
            follow(ColosseumRank::HARD);
            follow(ColosseumRank::HARD);
        }
    }

private:
    std::vector<ColosseumFound> calculate(const std::vector<ColosseumTeam>& teams){
        const size_t count = std::min(teams.size(), LAST_TEAMS);
        m_env.log("Calculating which of the 4,294,967,296 states gives these teams...", COLOR_BLUE);
        const WallClock start = current_time();
        int told = 0;
        const ColosseumStates found = colosseum_find_state(
            std::vector<ColosseumTeam>(teams.end() - (std::ptrdiff_t)count, teams.end()),
            [&](double part){
                m_player.context().throw_if_cancelled();
                const int quarter = (int)(part * 4);
                if (quarter > told && quarter < 4){
                    told = quarter;
                    m_env.log(std::to_string(quarter * 25) + "%");
                }
                return true;
            }
        );
        m_env.log("Calculated in " + tostr_fixed(std::chrono::duration<double>(current_time() - start).count(), 1) + " seconds.");
        //  Only the ones that fit best.
        std::vector<ColosseumFound> ret;
        for (const ColosseumFound& state : found.states){
            if (state.fits == found.states[0].fits){
                ret.emplace_back(state);
            }
        }
        return ret;
    }

    //  From the list to a team and back. Nothing: it could not be read.
    std::optional<ColosseumLook> look_at(ColosseumRank wanted){
        const WallClock start = current_time();
        if (m_mark){
            for (int c = *m_mark; c < (int)wanted; c++){
                m_player.up_or_down(false, 250ms);
            }
            for (int c = *m_mark; c > (int)wanted; c--){
                m_player.up_or_down(true, 250ms);
            }
        }
        const std::optional<ColosseumLook> ret = open_and_read();
        go_back();
        m_teams++;
        m_env.update_stats();
        //  (When it could not be read, it is taken for the wanted one.)
        const int rank = (int)(ret ? ret->rank : wanted);
        if (ret && !m_mark && m_probe != 0 && (rank == 0 || rank == m_probe)){
            m_stays = rank != 0;
            m_env.log(*m_stays ? "The mark stays where it was." : "The mark goes back to Ultimate every time.");
        }
        if (rank == 0){
            m_mark = 0;
        }else if (m_stays){
            m_mark = *m_stays ? rank : 0;
        }else{
            m_mark.reset();
            m_probe = rank;
        }
        m_look_seconds += std::chrono::duration<double>(current_time() - start).count();
        m_timed_looks++;
        return ret;
    }

    std::optional<ColosseumLook> open_and_read(){
        m_player.a(300ms);
        WallClock pressed = current_time();
        const WallClock deadline = pressed + TEAM_LIMIT;
        std::map<int, int> seen;
        std::string all;
        int texts = 0;
        while (current_time() < deadline){
            const std::string text = m_player.read();
            const std::optional<ColosseumLook> look = colosseum_look(text);
            if (look){
                //  Read twice the same: that is it.
                if (++seen[number_of(*look)] >= 2){
                    return look;
                }
                continue;
            }
            switch (colosseum_menu(text)){
            case ColosseumMenu::RANKS:
                //  Never A on anything else: on the team it begins the battle.
                if (current_time() - pressed > PRESS_AGAIN){
                    m_player.a(300ms);
                    pressed = current_time();
                }
                break;
            case ColosseumMenu::RULES:
            case ColosseumMenu::BATTLE_MODE:
            case ColosseumMenu::MAIN:
                m_player.fail("The game left the list with Ultimate, Hard, Normal and Easy.");
            case ColosseumMenu::TEAM:
            case ColosseumMenu::QUESTION:
            case ColosseumMenu::NEW_GAME:
            case ColosseumMenu::OTHER:
                //  All that was read together, when one look is not enough.
                all += text + "\n";
                if (++texts >= 6){
                    const std::optional<ColosseumLook> together = colosseum_look(all);
                    if (together && seen.size() <= 1 && (seen.empty() || seen.begin()->first == number_of(*together))){
                        return together;
                    }
                }
            }
            m_player.context().wait_for(100ms);
        }
        return std::nullopt;
    }
    static int number_of(const ColosseumLook& look){
        return (int)look.rank * 100 + look.team.trainer * 10 + look.team.team;
    }

    void go_back(){
        m_player.b(500ms);
        WallClock pressed = current_time();
        const WallClock deadline = pressed + BACK_LIMIT;
        while (current_time() < deadline){
            const ColosseumMenu menu = colosseum_menu(m_player.read());
            if (menu == ColosseumMenu::RANKS){
                return;
            }
            if (menu == ColosseumMenu::TEAM && current_time() - pressed > 2s){
                m_player.b(500ms);
                pressed = current_time();
            }
            m_player.context().wait_for(50ms);
        }
        m_player.fail("The game did not go back to the list with Ultimate, Hard, Normal and Easy.");
    }

private:
    MenuPlayer& m_player;
    SingleSwitchProgramEnvironment& m_env;
    std::atomic<uint64_t>& m_teams;
    std::atomic<uint64_t>& m_found;

    uint32_t m_state = 0;
    int m_lost = 0;

    //  Where the mark is in the list, if that is known.
    std::optional<int> m_mark = 0;
    int m_probe = 0;
    //  Does it stay where it was after a team?
    std::optional<bool> m_stays;

    double m_look_seconds = 0;
    size_t m_timed_looks = 0;
};

//  From the list back to the main menu, with B only.
void go_to_main_menu(MenuPlayer& player){
    for (int c = 0; c < 8; c++){
        const ColosseumMenu menu = player.wait_for({
            ColosseumMenu::RANKS, ColosseumMenu::RULES, ColosseumMenu::BATTLE_MODE, ColosseumMenu::MAIN
        }, 6s);
        if (menu == ColosseumMenu::MAIN){
            return;
        }
        player.b(1000ms);
    }
    player.fail("The main menu did not come. Go there with B yourself: the seed is right.");
}

std::string next_teams(uint32_t state, size_t count){
    std::string ret;
    for (size_t c = 0; c < count; c++){
        const ColosseumRoll roll = colosseum_roll(state);
        ret += (c == 0 ? "" : ", ") + colosseum_team_short(ColosseumRank::ULTIMATE, roll.seen);
        state = roll.end;
    }
    return ret;
}

//  Six numbers from an option.
constexpr int MOST_IV = 31;
XdStats numbers_of(Logger& logger, const std::string& typed, int empty, const std::string& what, bool ivs){
    XdStats ret;
    if (!colosseum_typed_numbers(ret, typed, empty)){
        throw UserSetupError(
            logger, what + ": type six numbers with a / between them, in the order HP/Attack/Defense/Sp. Atk/Sp. Def/Speed."
        );
    }
    if (ivs && std::any_of(ret.begin(), ret.end(), [](int number){ return number > MOST_IV; })){
        throw UserSetupError(logger, what + ": an IV is a number from 0 to " + std::to_string(MOST_IV) + ".");
    }
    return ret;
}

//  The numbers in a text, 0 to 65535, and with "ranges" also "100-199". False:
//  there is something else in it.
bool ids_of(std::vector<uint16_t>& ids, const std::string& text, bool ranges = false){
    ids.clear();
    uint32_t number = 0;
    bool in_number = false;
    std::optional<uint32_t> from;
    for (char ch : text + ","){
        if (ch >= '0' && ch <= '9'){
            number = number * 10 + (uint32_t)(ch - '0');
            if (number > 0xffff){
                return false;
            }
            in_number = true;
            continue;
        }
        if (ch == '-' && ranges && in_number && !from){
            from = number;
            number = 0;
            in_number = false;
            continue;
        }
        if (ch != ' ' && ch != ',' && ch != ';' && ch != '/' && ch != '\n'){
            return false;
        }
        if (!in_number){
            if (from){
                return false;
            }
            continue;
        }
        if (from && *from > number){
            return false;
        }
        for (uint32_t id = from ? *from : number; id <= number; id++){
            ids.emplace_back((uint16_t)id);
        }
        from.reset();
        number = 0;
        in_number = false;
    }
    return true;
}

}   //  namespace



//
//  Seed Finder
//

PokemonColosseumSeedFinder_Descriptor::PokemonColosseumSeedFinder_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonColosseum:SeedFinder",
        game_name(), "Seed Finder",
        "",
        "Find out where the game is in its random numbers, from the teams of Battle Now.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct PokemonColosseumSeedFinder_Descriptor::Stats : public StatsTracker{
    Stats()
        : teams(m_stats["Teams"])
        , found(m_stats["Seeds Found"])
    {
        m_display_order.emplace_back("Teams");
        m_display_order.emplace_back("Seeds Found");
    }

    std::atomic<uint64_t>& teams;
    std::atomic<uint64_t>& found;
};
std::unique_ptr<StatsTracker> PokemonColosseumSeedFinder_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PokemonColosseumSeedFinder_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PokemonColosseumSeedFinder>();
}

PokemonColosseumSeedFinder::PokemonColosseumSeedFinder()
    : HOW_TO(
        "<b>Before you start:</b> the game must be in English. In the main menu choose BATTLE MODE, BATTLE NOW and SINGLE "
        "BATTLE, and stop on the list with Ultimate, Hard, Normal and Easy, with Ultimate chosen.<br><br>"
        "Everything random in this game comes from one long row of numbers. The place in it is called the seed. It is "
        "another one every time the game starts, and nobody can say it beforehand. But eight random teams of Battle Now "
        "in a row tell the seed. The program looks at them with A and B, calculates for half a minute to two minutes, and "
        "checks the answer with one more team. It begins no battle and never saves.<br><br>"
        "The seed stays right until you do something else in the game. RNG Target finds it by itself: this program is for "
        "players who want to go on by hand.<br><br>"
        "Experimental: the calculation was checked against other tools, the program was not tried on a console yet."
    )
    , RESULT("<b>Result:</b>", LockMode::READ_ONLY, "-", "")
    , CONSOLE(
        "<b>What the game runs on:</b>",
        console_database(),
        LockMode::LOCK_WHILE_RUNNING,
        OrreConsole::GAMECUBE
    )
    , TEAMS(
        false,
        "<b>Teams you wrote down:</b><br>Only when the program cannot read your screen. Look at 8 or more teams of "
        "Ultimate yourself, with nothing in between, and type for each one the trainer and the first Pokemon, with a "
        "comma between them. The program then only calculates.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "Wes Metagross, Seth Entei, Thomas Suicune"
    )
    , NOTIFICATION_FOUND("Found", true, false)
    , NOTIFICATIONS({
        &NOTIFICATION_FOUND,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_STATIC(RESULT);
    PA_ADD_OPTION(CONSOLE);
    PA_ADD_OPTION(TEAMS);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void PokemonColosseumSeedFinder::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    PokemonColosseumSeedFinder_Descriptor::Stats& stats = env.current_stats<PokemonColosseumSeedFinder_Descriptor::Stats>();
    RESULT.set("-");

    std::string result;
    std::vector<ColosseumTeam> typed;
    const std::string wrong = colosseum_typed_teams(typed, TEAMS);
    if (!wrong.empty()){
        throw UserSetupError(env.logger(), "Teams you wrote down: " + wrong);
    }
    if (!typed.empty()){
        if (typed.size() < COLOSSEUM_FEWEST_TEAMS){
            throw UserSetupError(
                env.logger(),
                "Teams you wrote down: " + std::to_string(typed.size()) + " are too few. 8 are needed."
            );
        }
        if (typed.size() > LAST_TEAMS){
            typed.erase(typed.begin(), typed.end() - (std::ptrdiff_t)LAST_TEAMS);
        }
        env.log("Calculating with " + std::to_string(typed.size()) + " teams that were typed...", COLOR_BLUE);
        const ColosseumStates found = colosseum_find_state(typed, [&](double){
            scope.throw_if_cancelled();
            return true;
        });
        if (found.states.empty()){
            result = "No seed gives these teams. One of them is wrong or missing, or it was not the list Ultimate.";
        }else{
            stats.found++;
            result = found.states.size() == 1
                ? "One seed fits.\n"
                : std::to_string(found.states.size()) + " seeds fit. The next team says which one it is.\n";
            for (size_t c = 0; c < std::min<size_t>(found.states.size(), 10); c++){
                const ColosseumFound& state = found.states[c];
                result += "Seed " + hex(state.state) + " (the last " + std::to_string(state.fits) + " teams fit). Next on Ultimate: "
                    + next_teams(state.state, 3) + "\n";
            }
        }
    }else{
        ProControllerContext context(scope, env.console.controller<ProController>());
        MenuPlayer player(env, context, CONSOLE);
        BattleNow battle_now(player, stats.teams, stats.found);
        battle_now.find();
        result = "Seed " + hex(battle_now.state()) + ", after the last team.\nNext on Ultimate: " + next_teams(battle_now.state(), 5);
    }
    env.update_stats();
    RESULT.set(result);
    env.log(one_line(result), COLOR_GREEN);
    send_program_notification(env, NOTIFICATION_FOUND, COLOR_GREEN, "Found", {{"Seed:", result}}, "");
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//
//  RNG Target
//

PokemonColosseumRngTarget_Descriptor::PokemonColosseumRngTarget_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonColosseum:RngTarget",
        game_name(), "RNG Target",
        "",
        "A new game with the Trainer ID you want, or a Shadow Pokemon that is shiny.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        //  The player goes to NEW GAME himself.
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}

struct PokemonColosseumRngTarget_Descriptor::Stats : public StatsTracker{
    Stats()
        : teams(m_stats["Teams"])
        , found(m_stats["Seeds Found"])
        , ready(m_stats["Times Ready"])
    {
        m_display_order.emplace_back("Teams");
        m_display_order.emplace_back("Seeds Found");
        m_display_order.emplace_back("Times Ready");
    }

    std::atomic<uint64_t>& teams;
    std::atomic<uint64_t>& found;
    std::atomic<uint64_t>& ready;
};
std::unique_ptr<StatsTracker> PokemonColosseumRngTarget_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PokemonColosseumRngTarget_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PokemonColosseumRngTarget>();
}

PokemonColosseumRngTarget::~PokemonColosseumRngTarget(){
    WANTED.remove_listener(*this);
}
PokemonColosseumRngTarget::PokemonColosseumRngTarget()
    : HOW_TO(
        "<b>Before you start:</b> the game must be in English. If it asks for 50 or 60 Hz, choose 60. For a Shadow Pokemon, "
        "save as close to its trainer as you can. In the main menu choose BATTLE MODE, BATTLE NOW and SINGLE BATTLE, and stop "
        "on the list with Ultimate, Hard, Normal and Easy, with Ultimate chosen.<br><br>"
        "The program finds the seed as Seed Finder does. Then it looks at just the right teams: each one moves the game on "
        "by a number of steps that can be calculated, until what you want is close. <b>What to do now</b> then says what to "
        "press. The program never saves.<br><br>"
        "<b>A new game:</b> put the mark on NEW GAME. The program takes a name and confirms it after the calculated time. A "
        "sixtieth of a second counts there, and nobody has measured it on a console yet, so the first try will probably give "
        "another Trainer ID. Type that one below, and the next try is corrected. A new game replaces your old save as soon as "
        "you save in it.<br><br>"
        "<b>A Shadow Pokemon:</b> load your save, open the Snag List as often as the program says, walk straight to the "
        "trainer and press A. Another one came? Type its stats below, and the next try is corrected. Every Shadow Pokemon of "
        "this game can be shiny. Umbreon, Espeon, the traded Plusle and the Ho-Oh of Mt. Battle can not.<br><br>"
        "<b>This game has no buttons to reset it.</b> For another try press the reset button of the GameCube yourself, or start "
        "the game again in the app of the Switch 2. Then go to the list of Battle Now and start the program again.<br><br>"
        "Experimental: the calculation was checked against other tools, the program was not tried on a console yet."
    )
    , NOW("<b>What to do now:</b>", LockMode::READ_ONLY, "-", "")
    , CONSOLE(
        "<b>What the game runs on:</b>",
        console_database(),
        LockMode::LOCK_WHILE_RUNNING,
        OrreConsole::GAMECUBE
    )
    , WANTED(
        "<b>What you want:</b>",
        {
            {Wanted::NEW_GAME,  "new-game", "A new game with a Trainer ID, Umbreon and Espeon"},
            {Wanted::POKEMON,   "pokemon",  "A Shadow Pokemon, or the traded Plusle"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Wanted::NEW_GAME
    )
    , TRAINER_IDS(
        false,
        "<b>Trainer IDs:</b><br>One or more, with a comma between them, or a range: any of them is good. Not every ID can "
        "be reached every time, so with more of them it goes faster. Empty: any ID.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "12345, 777, 10000-10099"
    )
    , UMBREON_NATURE("<b>Umbreon's nature:</b>", nature_database(), LockMode::LOCK_WHILE_RUNNING, 0)
    , UMBREON_IVS(
        false,
        "<b>Umbreon's lowest IVs:</b><br>HP/Attack/Defense/Sp. Atk/Sp. Def/Speed. Empty: any.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "0/0/20/0/20/0"
    )
    , ESPEON_NATURE("<b>Espeon's nature:</b>", nature_database(), LockMode::LOCK_WHILE_RUNNING, 0)
    , ESPEON_IVS(
        false,
        "<b>Espeon's lowest IVs:</b><br>HP/Attack/Defense/Sp. Atk/Sp. Def/Speed. Empty: any.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "0/0/0/20/0/20"
    )
    , OWN_NAME(
        "<b>I type the name myself:</b><br>You then have 50 seconds for it. Stop at the question if the name is OK: the "
        "program answers it. Without this, the program takes the first name that the game offers.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , CAME_ID(
        false,
        "<b>After a try: the Trainer ID that came</b><br>It is in your P*DA. Not the one you wanted? Type it here before "
        "the next try: the program then calculates how many steps it was off, and corrects that.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "12345"
    )
    , POKEMON("<b>Pokemon:</b>", target_database(), LockMode::LOCK_WHILE_RUNNING, 0)
    , SHINY("<b>Shiny:</b>", LockMode::LOCK_WHILE_RUNNING, true)
    , MY_IDS(
        false,
        "<b>Your Trainer ID and Secret ID:</b><br>Needed for a shiny one. The game does not show the Secret ID: Secret "
        "ID Finder calculates it, and RNG Target says it with a new game.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "12345/54321"
    )
    , NATURE("<b>Nature:</b><br>With a nature it takes 25 times as long.", nature_database(), LockMode::LOCK_WHILE_RUNNING, 0)
    , MIN_IVS(
        false,
        "<b>Lowest IVs:</b><br>HP/Attack/Defense/Sp. Atk/Sp. Def/Speed. Empty: any.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "0/20/0/0/0/20"
    )
    , CAME_STATS(
        false,
        "<b>After a try: the stats that came</b><br>Not the one you wanted? Snag it, and type its six stats here before the "
        "next try (HP/Attack/Defense/Sp. Atk/Sp. Def/Speed, at the level it came with): the program then calculates how "
        "many steps it was off, and corrects that.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "95/60/55/50/60/70"
    )
    , LONGEST(
        "<b>Longest way, in minutes:</b><br>If what you want is further away than this, the program says so as soon as it "
        "knows the seed. Then start the game again: the next seed may be closer.",
        LockMode::LOCK_WHILE_RUNNING,
        30, 1, 600
    )
    , CORRECTION(
        "<b>Correction, in steps:</b><br>How many steps later than calculated the game is on your console. The program "
        "changes this from what you type after a try, and it begins at 0 again for something else.",
        LockMode::LOCK_WHILE_RUNNING,
        0, -100000, 100000
    )
    , LAST_TRY(false, "", LockMode::LOCK_WHILE_RUNNING, "", "")
    , NOTIFICATION_YOUR_TURN("Your Turn", true, true)
    , NOTIFICATIONS({
        &NOTIFICATION_YOUR_TURN,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_STATIC(NOW);
    PA_ADD_OPTION(CONSOLE);
    PA_ADD_OPTION(WANTED);
    PA_ADD_OPTION(TRAINER_IDS);
    PA_ADD_OPTION(UMBREON_NATURE);
    PA_ADD_OPTION(UMBREON_IVS);
    PA_ADD_OPTION(ESPEON_NATURE);
    PA_ADD_OPTION(ESPEON_IVS);
    PA_ADD_OPTION(OWN_NAME);
    PA_ADD_OPTION(CAME_ID);
    PA_ADD_OPTION(POKEMON);
    PA_ADD_OPTION(SHINY);
    PA_ADD_OPTION(MY_IDS);
    PA_ADD_OPTION(NATURE);
    PA_ADD_OPTION(MIN_IVS);
    PA_ADD_OPTION(CAME_STATS);
    PA_ADD_OPTION(LONGEST);
    PA_ADD_OPTION(CORRECTION);
    PA_ADD_OPTION(LAST_TRY);
    PA_ADD_OPTION(NOTIFICATIONS);

    LAST_TRY.set_visibility(ConfigOptionState::HIDDEN);
    PokemonColosseumRngTarget::on_config_value_changed(this);
    WANTED.add_listener(*this);
}

void PokemonColosseumRngTarget::on_config_value_changed(void*){
    const bool new_game = WANTED == Wanted::NEW_GAME;
    const ConfigOptionState game = new_game ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    const ConfigOptionState pokemon = new_game ? ConfigOptionState::HIDDEN : ConfigOptionState::ENABLED;
    for (ConfigOption* option : std::initializer_list<ConfigOption*>{
        &TRAINER_IDS, &UMBREON_NATURE, &UMBREON_IVS, &ESPEON_NATURE, &ESPEON_IVS, &OWN_NAME, &CAME_ID,
    }){
        option->set_visibility(game);
    }
    for (ConfigOption* option : std::initializer_list<ConfigOption*>{
        &POKEMON, &SHINY, &MY_IDS, &NATURE, &MIN_IVS, &CAME_STATS,
    }){
        option->set_visibility(pokemon);
    }
}

ColosseumNewGameWish PokemonColosseumRngTarget::new_game_wish(Logger& logger) const{
    ColosseumNewGameWish ret;
    if (!ids_of(ret.trainer_ids, TRAINER_IDS, true)){
        throw UserSetupError(
            logger,
            "Trainer IDs: type numbers from 0 to 65535 with a comma between them, or a range like 10000-10099."
        );
    }
    ret.umbreon.nature = (int)UMBREON_NATURE.current_value() - 1;
    ret.umbreon.min_ivs = numbers_of(logger, UMBREON_IVS, 0, "Umbreon's lowest IVs", true);
    ret.espeon.nature = (int)ESPEON_NATURE.current_value() - 1;
    ret.espeon.min_ivs = numbers_of(logger, ESPEON_IVS, 0, "Espeon's lowest IVs", true);
    return ret;
}

ColosseumTargetWish PokemonColosseumRngTarget::pokemon_wish(Logger& logger) const{
    const ColosseumTarget& target = offered_targets()[std::min<size_t>(POKEMON.current_value(), offered_targets().size() - 1)];
    ColosseumTargetWish ret;
    ret.slug = target.slug;
    ret.shiny = SHINY;
    ret.wish.nature = (int)NATURE.current_value() - 1;
    ret.wish.min_ivs = numbers_of(logger, MIN_IVS, 0, "Lowest IVs", true);
    if (ret.shiny && !target.can_be_shiny()){
        throw UserSetupError(logger, "The traded Plusle can never be shiny. Turn off Shiny, and choose a nature or IVs.");
    }
    if (target.place == ColosseumPlace::AFTER_BATTLES){
        throw UserSetupError(
            logger,
            target.name + " comes after other battles in a row, and nobody can count the steps that those take. The program "
            "cannot aim at it."
        );
    }
    std::vector<uint16_t> ids;
    if (!ids_of(ids, MY_IDS) || (ids.size() != 2 && (ret.shiny || !ids.empty()))){
        throw UserSetupError(
            logger,
            "Your Trainer ID and Secret ID: type both, like 12345/54321. Secret ID Finder calculates the Secret ID."
        );
    }
    if (ids.size() == 2){
        ret.trainer_id = ids[0];
        ret.secret_id = ids[1];
    }
    return ret;
}

void PokemonColosseumRngTarget::learn_from_last_try(Logger& logger, const std::string& target){
    ColosseumLastTry last = ColosseumLastTry::from_str(LAST_TRY);
    const std::string came = trim(target == NEW_GAME_TARGET ? (std::string)CAME_ID : (std::string)CAME_STATS);
    if (last.target != target){
        if (!last.target.empty() && CORRECTION != 0){
            logger.log("Something else than the last time: the correction begins at 0 again.");
            CORRECTION.set(0);
        }
        LAST_TRY.set("");
        return;
    }
    if (came.empty()){
        return;
    }
    if (last.state == 0){
        logger.log(
            "What came is not used: there was no try to compare it with since the last correction.",
            COLOR_ORANGE
        );
        return;
    }

    std::vector<int> off;
    if (target == NEW_GAME_TARGET){
        std::vector<uint16_t> ids;
        if (!ids_of(ids, came) || ids.size() != 1){
            throw UserSetupError(logger, "The Trainer ID that came: type one number from 0 to 65535, or nothing.");
        }
        off = colosseum_new_game_off(last.state, last.steps, ids[0]);
    }else{
        off = colosseum_pokemon_off(target, last.state, numbers_of(logger, came, -1, "The stats that came", false));
    }
    if (off.empty()){
        logger.log(
            "What came in the last try does not fit anywhere near it. It was typed wrong, or something else took numbers. "
            "The correction stays as it is.",
            COLOR_ORANGE
        );
        //  The try stays, for when it was typed wrong.
        (target == NEW_GAME_TARGET ? CAME_ID : CAME_STATS).set("");
        return;
    }else{
        const int steps = off[0];
        logger.log(
            steps == 0
                ? "The last try was exactly right."
                : "The last try was " + std::to_string(std::abs(steps)) + (std::abs(steps) == 1 ? " step" : " steps")
                    + (steps < 0 ? " too early." : " too late."),
            COLOR_BLUE
        );
        CORRECTION.set(CORRECTION + steps);
        logger.log("Correction: " + std::to_string((int32_t)CORRECTION) + " steps.");
        if (target == NEW_GAME_TARGET){
            ((last.steps + (uint32_t)steps) % 2 == 0 ? last.even : last.odd)++;
        }
    }
    //  Once only: it does not count for the next try.
    last.state = 0;
    LAST_TRY.set(last.to_str());
    (target == NEW_GAME_TARGET ? CAME_ID : CAME_STATS).set("");
}

void PokemonColosseumRngTarget::tell(Logger& logger, const std::string& text){
    NOW.set(text);
    logger.log(one_line(text), COLOR_PURPLE);
}

void PokemonColosseumRngTarget::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    PokemonColosseumRngTarget_Descriptor::Stats& stats = env.current_stats<PokemonColosseumRngTarget_Descriptor::Stats>();
    NOW.set("-");

    const bool is_new_game = WANTED == Wanted::NEW_GAME;
    const ColosseumNewGameWish game_wish = is_new_game ? new_game_wish(env.logger()) : ColosseumNewGameWish();
    const ColosseumTargetWish target_wish = is_new_game ? ColosseumTargetWish() : pokemon_wish(env.logger());
    const std::string target_name = is_new_game ? NEW_GAME_TARGET : target_wish.slug;
    learn_from_last_try(env.logger(), target_name);
    ColosseumLastTry last = ColosseumLastTry::from_str(LAST_TRY);
    const int64_t correction = (int32_t)CORRECTION;

    ProControllerContext context(scope, env.console.controller<ProController>());
    MenuPlayer player(env, context, CONSOLE);
    BattleNow battle_now(player, stats.teams, stats.found);
    tell(env.logger(), "Nothing yet: the program looks for the seed.");
    battle_now.find();

    //  YES is pressed "correction" steps earlier than calculated, so the shortest
    //  way has that many more.
    const uint32_t shortest = (uint32_t)std::max<int64_t>(
        (int64_t)(OWN_NAME ? OWN_NAME_SHORTEST : NAME_SHORTEST) + correction, 0
    );
    const int parity = last.parity();
    if (is_new_game && parity >= 0){
        env.log(std::string("Only ") + (parity == 0 ? "even" : "odd") + " steps came until now: those are chosen.");
    }
    auto make_plan = [&]() -> ColosseumPlan{
        const double seconds = battle_now.seconds_per_look();
        const ColosseumPlanner planner((size_t)std::max(LONGEST * 60 / seconds, 1.), seconds);
        const ColosseumPlanner::Alive alive = [&]{ context.throw_if_cancelled(); return true; };
        const std::optional<ColosseumPlan> plan = is_new_game
            ? planner.new_game(battle_now.state(), game_wish, shortest, shortest + NAME_ROOM, parity, alive)
            : planner.pokemon(battle_now.state(), target_wish, colosseum_target(target_wish.slug).steps + correction, alive);
        if (!plan){
            throw UserSetupError(
                env.logger(),
                "What you want does not come within the longest way that you allow (" + std::to_string((int)LONGEST) + " min). "
                "Start the game again for another seed, or ask for less, or allow a longer way."
            );
        }
        env.log(
            "Teams to go: " + std::to_string(plan->looks.size()) + ", " + about_time((double)plan->looks.size() * seconds) + ", for "
            + (is_new_game
                ? "Trainer ID " + five_digits(plan->new_game.trainer_id)
                : colosseum_target(target_wish.slug).name + ", " + plan->pokemon.to_str()),
            COLOR_BLUE
        );
        return *plan;
    };

    //  To the right state.
    ColosseumPlan plan = make_plan();
    if (std::any_of(plan.looks.begin(), plan.looks.end(), [](ColosseumRank rank){ return rank != ColosseumRank::ULTIMATE; })){
        battle_now.learn_mark();
        plan = make_plan();
    }
    std::deque<ColosseumRank> looks(plan.looks.begin(), plan.looks.end());
    while (!looks.empty()){
        tell(env.logger(), "Nothing yet. Teams to go: " + std::to_string(looks.size()) + ", " + about_time((double)looks.size() * battle_now.seconds_per_look()) + ".");
        if (battle_now.follow(looks.front())){
            looks.pop_front();
        }else{
            plan = make_plan();
            looks.assign(plan.looks.begin(), plan.looks.end());
        }
    }
    if (battle_now.state() != plan.menu){
        throw InternalProgramError(&env.logger(), PA_CURRENT_FUNCTION, "The teams did not lead to the planned state.");
    }
    go_to_main_menu(player);
    stats.ready++;
    env.update_stats();

    last.target = target_name;
    auto your_turn = [&](const std::string& text){
        tell(env.logger(), text);
        player.snapshot();
        send_program_notification(
            env, NOTIFICATION_YOUR_TURN, COLOR_GREEN, "Your Turn", {{"What to do now:", text}}, "", *player.screen().frame
        );
    };

    if (!is_new_game){
        const ColosseumTarget& target = colosseum_target(target_wish.slug);
        std::string text = "The game is at the right place. Do not look at a team again.\n1. Choose STORY MODE and CONTINUE.\n";
        if (plan.snag_list > 0){
            text += "2. Open the Snag List in your P*DA and close it again, " + std::to_string(plan.snag_list)
                + (plan.snag_list == 1 ? " time" : " times") + ". Do not choose a name in it.\n";
        }else{
            text += "2. Do not open the Snag List.\n";
        }
        text += target.trade
            ? "3. Go straight to Duking and trade.\n"
            : "3. Go straight to the trainer, press A and go on until " + target.name + " is sent out.\n";
        text += "Expected: " + target.name + (target_wish.shiny ? ", shiny, " : ", ") + plan.pokemon.to_str() + ". Its stats: ";
        for (size_t c = 0; c < plan.pokemon.stats.size(); c++){
            text += (c == 0 ? "" : "/") + std::to_string(plan.pokemon.stats[c]);
        }
        text += ".\n";
        if (target.place == ColosseumPlace::NOISY){
            text += "There is much going on in this place, and that takes numbers too: a hit is luck here. Take the shortest way.\n";
        }
        if (target.slug == "tyranitar"){
            text += "This only works when Evice has beaten you once before, without sending out Tyranitar: then he waits for "
                "you without the battles before him.\n";
        }
        if (!target.steps_known && correction == 0){
            text += "Nobody has written down how many steps the game takes here by itself. " + std::to_string(target.steps)
                + " is a guess, so the first try will probably be another one.\n";
        }
        if (!target.trade){
            text += "It is decided when it is sent out for the first time, also if you lose after that. So do not save after a wrong one.\n";
        }
        text += "Another one came? Type its stats below, start the game again, and start this program again.";

        last.state = plan.target;
        last.steps = 0;
        LAST_TRY.set(last.to_str());
        your_turn(text);
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
        return;
    }

    //  The new game.
    const std::string game_text = "Trainer ID " + five_digits(plan.new_game.trainer_id) + ", Secret ID "
        + five_digits(plan.new_game.secret_id) + ". Umbreon: " + plan.new_game.umbreon.to_str() + ". Espeon: "
        + plan.new_game.espeon.to_str();
    your_turn(
        "Choose STORY MODE, with the keyboard or the controller on the screen. Then put the mark on NEW GAME right away and "
        "leave it there: after ten seconds the program presses A. (Expected: " + game_text + ".)"
    );
    if (!player.wait_for_rest({ColosseumMenu::NEW_GAME, ColosseumMenu::QUESTION}, PLAYER_REST, PLAYER_LIMIT)){
        player.fail("NEW GAME was not chosen.");
    }

    //  The last press before the name screen starts the clock. Whether the game
    //  asks something after NEW GAME is not known: then it was not the last one.
    const double seconds = ((double)plan.name_steps - (double)correction) / COLOSSEUM_NAME_STEPS_PER_SECOND;
    WallClock opened;
    for (int presses = 0;; presses++){
        if (presses >= 4){
            player.fail("The screen for the name did not open. Start the game again, and then this program.");
        }
        opened = current_time();
        player.a(2000ms);
        if (player.wait_for({ColosseumMenu::NEW_GAME, ColosseumMenu::QUESTION}, NEXT_QUESTION) == ColosseumMenu::OTHER){
            break;
        }
    }
    const WallClock confirm = opened + std::chrono::duration_cast<WallDuration>(std::chrono::duration<double>(seconds));
    tell(env.logger(), "Nothing: the name is confirmed " + tostr_fixed(seconds, 2) + " seconds after the name screen opened.");
    if (OWN_NAME){
        your_turn("Type your name now, and stop on the question if it is OK. Leave YES to the program.");
    }
    bool asked = false;
    bool with_a = true;
    while (!asked && current_time() < confirm - NAME_MARGIN){
        //  Both ways to read a text get two chances. Seen once: perhaps it is the
        //  question, and then a press would answer it too early.
        int seen = 0;
        for (int c = 0; c < 4 && seen < 2 && (c < 2 || seen > 0); c++){
            seen += colosseum_menu(player.read()) == ColosseumMenu::QUESTION;
        }
        asked = seen >= 2;
        if (seen > 0 || OWN_NAME || current_time() > confirm - NAME_MARGIN - 2500ms){
            context.wait_for(100ms);
            continue;
        }
        //  A: the first name, or the first letter. START: the name is ready.
        if (with_a){
            player.a(1800ms);
        }else{
            player.start(1800ms);
        }
        with_a = !with_a;
    }
    if (!asked){
        player.fail("The question if the name is OK did not come in time. Start the game again, and then this program.");
    }

    context.wait_until(confirm);
    player.a(500ms);
    bool gone = false;
    for (int c = 0; !gone && c < 10; c++){
        gone = colosseum_menu(player.read()) != ColosseumMenu::QUESTION;
        context.wait_for(300ms);
    }
    last.state = plan.menu;
    last.steps = plan.name_steps;
    LAST_TRY.set(last.to_str());
    your_turn(
        std::string(
            gone ? "The new game begins. "
                : "There is still a question with YES and NO on the screen. Is it the one about the name? Then the press got lost: "
                    "start the game again. Is it another one? Then answer it. "
        ) + "Look at your Trainer ID in the P*DA as soon as you can walk. Expected: " + game_text
        + ".\nIs the Trainer ID right? Then the rest is right too: write down the Secret ID, it is needed for shiny Shadow "
        "Pokemon. Is it another one? Type it below, start the game again, and start this program again."
    );
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//
//  Secret ID Finder
//

PokemonColosseumSecretId_Descriptor::PokemonColosseumSecretId_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonColosseum:SecretIdFinder",
        game_name(), "Secret ID Finder",
        "",
        "Calculate the Secret ID of your save from Umbreon and Espeon. RNG Target needs it for a shiny one.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}
std::unique_ptr<GameConsole::ConsoleProgramInstance> PokemonColosseumSecretId_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<PokemonColosseumSecretId>();
}

PokemonColosseumSecretId::PokemonColosseumSecretId()
    : HOW_TO(
        "The Trainer ID, the Secret ID, Umbreon and Espeon of a save are made in one go when the new game begins. So the "
        "first two Pokemon tell the Secret ID, which the game never shows.<br><br>"
        "Fill in what you know. The natures alone leave about a hundred Secret IDs. With the six stats that both had at "
        "the beginning of the game (Umbreon at level 26, Espeon at level 25), or with their IVs, there is nearly always "
        "one left. Stats after a battle or a level do not count.<br><br>"
        "The program only calculates: it does not look at the game and presses nothing."
    )
    , RESULT("<b>Result:</b>", LockMode::READ_ONLY, "-", "")
    , TRAINER_ID(
        false,
        "<b>Trainer ID:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        "", "12345"
    )
    , NUMBERS(
        "<b>The numbers below are:</b>",
        {
            {Numbers::STATS,    "stats",    "Their stats at the beginning of the game"},
            {Numbers::IVS,      "ivs",      "Their IVs"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Numbers::STATS
    )
    , UMBREON_NATURE("<b>Umbreon's nature:</b>", nature_database(), LockMode::LOCK_WHILE_RUNNING, 0)
    , UMBREON_NUMBERS(
        false,
        "<b>Umbreon's numbers:</b><br>HP/Attack/Defense/Sp. Atk/Sp. Def/Speed. Empty: not known.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "92/43/66/41/79/42"
    )
    , ESPEON_NATURE("<b>Espeon's nature:</b>", nature_database(), LockMode::LOCK_WHILE_RUNNING, 0)
    , ESPEON_NUMBERS(
        false,
        "<b>Espeon's numbers:</b><br>HP/Attack/Defense/Sp. Atk/Sp. Def/Speed. Empty: not known.",
        LockMode::LOCK_WHILE_RUNNING,
        "", "71/40/38/76/55/63"
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_STATIC(RESULT);
    PA_ADD_OPTION(TRAINER_ID);
    PA_ADD_OPTION(NUMBERS);
    PA_ADD_OPTION(UMBREON_NATURE);
    PA_ADD_OPTION(UMBREON_NUMBERS);
    PA_ADD_OPTION(ESPEON_NATURE);
    PA_ADD_OPTION(ESPEON_NUMBERS);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void PokemonColosseumSecretId::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    RESULT.set("-");
    std::vector<uint16_t> ids;
    if (!ids_of(ids, TRAINER_ID) || ids.size() != 1){
        throw UserSetupError(env.logger(), "Trainer ID: type one number from 0 to 65535.");
    }
    ColosseumStarterSeen umbreon;
    ColosseumStarterSeen espeon;
    umbreon.nature = (int)UMBREON_NATURE.current_value() - 1;
    umbreon.numbers = numbers_of(env.logger(), UMBREON_NUMBERS, -1, "Umbreon's numbers", NUMBERS == Numbers::IVS);
    umbreon.numbers_are_ivs = NUMBERS == Numbers::IVS;
    espeon.nature = (int)ESPEON_NATURE.current_value() - 1;
    espeon.numbers = numbers_of(env.logger(), ESPEON_NUMBERS, -1, "Espeon's numbers", NUMBERS == Numbers::IVS);
    espeon.numbers_are_ivs = NUMBERS == Numbers::IVS;
    if (!umbreon.known() && !espeon.known()){
        throw UserSetupError(env.logger(), "Fill in a nature or numbers of Umbreon or Espeon first.");
    }

    const std::vector<ColosseumNewGame> games = colosseum_secret_ids(ids[0], umbreon, espeon);
    scope.throw_if_cancelled();

    constexpr size_t MOST = 200;
    std::string result;
    if (games.empty()){
        result = "No new game with this Trainer ID has these two. Check what you typed: the order of the numbers is "
            "HP/Attack/Defense/Sp. Atk/Sp. Def/Speed.";
    }else if (games.size() == 1){
        result = "Secret ID " + five_digits(games[0].secret_id) + ".\nUmbreon: " + games[0].umbreon.to_str() + ". Espeon: "
            + games[0].espeon.to_str() + ".";
    }else{
        result = std::to_string(games.size()) + " Secret IDs are possible"
            + (games.size() > MOST ? ". These are the first " + std::to_string(MOST) : std::string()) + ":\n";
        for (size_t c = 0; c < std::min(games.size(), MOST); c++){
            result += (c == 0 ? "" : ", ") + five_digits(games[c].secret_id);
        }
    }
    RESULT.set(result);
    env.log(one_line(result), COLOR_GREEN);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



//
//  Tests
//

namespace{

class Test_PokemonColosseumSeed_Screens : public UnitTest{
public:
    Test_PokemonColosseumSeed_Screens()
        : UnitTest("AIPlaysAll::PokemonColosseumSeed - the menus")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool condition, const std::string& what){
            if (!condition){
                failures += (failures.empty() ? "" : "\n") + what;
            }
        };

        check(colosseum_menu("STORY MODE\nBATTLE MODE\nOPTIONS") == ColosseumMenu::MAIN, "main menu");
        check(
            colosseum_menu("COLOSSEUM BATTLE\nSOLO BATTLE GANG BATTLE\nBATTLE NOW") == ColosseumMenu::BATTLE_MODE,
            "Battle Mode"
        );
        check(colosseum_menu("BATTLE NOW\nSINGLE BATTLE DOUBLE BATTLE") == ColosseumMenu::RULES, "the rules");
        check(colosseum_menu("BATTLE NOW\nUltimate\nHard\nNormal\nEasy\nCancel") == ColosseumMenu::RANKS, "the list");
        check(colosseum_menu("Uitimate\nHand\nNormal") == ColosseumMenu::RANKS, "the list, read badly");
        check(
            colosseum_menu("WES\nHERACROSS WOBBUFFET\nMILOTIC DODRIO\nCACTURNE SABLEYE\nIs this team OK?\nYES NO") == ColosseumMenu::TEAM,
            "a team"
        );
        check(colosseum_menu("Begin a new game?\nYES\nNO") == ColosseumMenu::QUESTION, "a question");
        check(colosseum_menu("STORY MODE\nCONTINUE\nNEW GAME") == ColosseumMenu::NEW_GAME, "the menu of the story");
        check(colosseum_menu("There is nothing in the notes of yesterday") == ColosseumMenu::OTHER, "words with yes and no in them");
        check(colosseum_menu("") == ColosseumMenu::OTHER, "nothing");

        //  Which list a team is from.
        for (size_t rank = 0; rank < COLOSSEUM_RANKS; rank++){
            for (int team = 0; team < 8; team++){
                std::string text = "THOMAS\n";
                for (const std::string& name : colosseum_team((ColosseumRank)rank, team)){
                    text += name + "\n";
                }
                const ColosseumLook expected{(ColosseumRank)rank, {2, team}};
                check(colosseum_look(text) == expected, "the list of a team: " + one_line(text));
            }
        }

        //  The last try.
        const ColosseumLastTry last{"new-game", 0xFEDCBA98, 1803, 4, 0};
        const ColosseumLastTry same = ColosseumLastTry::from_str(last.to_str());
        check(same.target == "new-game" && same.state == 0xFEDCBA98 && same.steps == 1803, "the last try");
        check(same.parity() == 0, "only even steps");
        check(ColosseumLastTry{"new-game", 1, 1, 4, 1}.parity() == -1, "both");
        check(ColosseumLastTry{"new-game", 1, 1, 0, 3}.parity() == 1, "only odd steps");
        check(ColosseumLastTry::from_str("").target.empty() && ColosseumLastTry::from_str("new-game 12").target.empty(), "no last try");

        std::vector<uint16_t> ids;
        check(ids_of(ids, " 00001, 65535;7 ") && ids == std::vector<uint16_t>{1, 65535, 7}, "three IDs");
        check(ids_of(ids, "") && ids.empty(), "no ID");
        check(ids_of(ids, "7, 65533-65535", true) && ids == std::vector<uint16_t>{7, 65533, 65534, 65535}, "a range");
        check(!ids_of(ids, "1-3") && !ids_of(ids, "3-1", true) && !ids_of(ids, "3-", true) && !ids_of(ids, "1-2-3", true), "no range");
        check(!ids_of(ids, "65536") && !ids_of(ids, "abc"), "no IDs");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}   //  namespace

void add_tests_PokemonColosseumSeed(UnitTestDatabase& database){
    database.add<Test_PokemonColosseumSeed_Screens>();
}



}
}
