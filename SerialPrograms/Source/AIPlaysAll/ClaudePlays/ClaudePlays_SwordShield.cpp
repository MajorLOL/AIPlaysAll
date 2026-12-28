/*  AIPlaysAll AI Plays: what the program does for the AI in Sword and Shield
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Each tool looks first whether the screen is the one it is for, and looks
 *  again before each press. The readers, the battles and the walks are those of
 *  the Story, Battle Tower and catching programs. Where the game asks something
 *  that a tool does not know, it stops and leaves the answer to the AI.
 *
 *  The game is left the way the Story program expects it: nothing open that a
 *  tool opened, no answer pressed that nobody read, no options changed.
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>
#include <vector>
#include <QJsonArray>
#include <QJsonObject>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/Inference/NintendoSwitch_HomeMenuDetector.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Pokemon_DataTypes.h"
#include "Tests/TestUtils.h"    //  DummyVideoOverlay
#include "VideoGames/PokemonSwSh/Inference/PokemonSwSh_DialogBoxDetector.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryConsoleBackend.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryMenus.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryMotion.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryScreens.h"
#include "VideoGames/PokemonSwSh/Programs/AutoStory/PokemonSwSh_AutoStoryWalks.h"
#include "VideoGames/PokemonSwSh/Programs/Battles/PokemonSwSh_BattleRunner.h"
#include "VideoGames/PokemonSwSh/Programs/Battles/PokemonSwSh_BattleScreens.h"
#include "VideoGames/PokemonSwSh/Programs/PokemonSwSh_BasicCatcher.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_SwordShield.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace SwordShield{

namespace{

namespace SwSh = NintendoSwitch::PokemonSwSh;

//  The eight directions, clockwise from up.
const char* const DIRECTIONS[] = {
    "up", "up-right", "right", "down-right", "down", "down-left", "left", "up-left",
};

//  In small letters. The OCR leaves the accent of "Pokemon" or not.
std::string small_letters(const std::string& text){
    std::string ret;
    for (const char c : text){
        ret += (char)std::tolower((unsigned char)c);
    }
    return ret;
}
bool has(const std::string& text, const char* part){
    return text.find(part) != std::string::npos;
}

struct Look{
    Shows shows = Shows::OTHER;
    SwSh::BattleView battle;
};

Look look_at(VideoOverlay& overlay, const ImageViewRGB32& frame){
    Look ret;
    //  The choices of a new game first: the grey bar below them can look like a
    //  text box, and all of it like a white fade on a card with a high contrast.
    const SwSh::StoryNewGameScreen new_game = SwSh::read_new_game_screen(frame);
    if (new_game.language || new_game.look || new_game.confirm_yes){
        return ret;
    }
    //  Before the battles: the main menu can look like a list of Pokemon to
    //  their reader, and white ground around the player like a text box.
    const SwSh::StoryScreen screen = SwSh::read_story_screen(frame);
    if (screen.fade != SwSh::StoryFade::NONE){
        ret.shows = Shows::FADE;
        return ret;
    }
    if (screen.main_menu){
        ret.shows = Shows::MAIN_MENU;
        return ret;
    }
    if (screen.y_comm){
        ret.shows = Shows::WALKS;
        return ret;
    }
    if (screen.options || screen.save != SwSh::StorySaveScreen::NOT_SHOWN){
        return ret;
    }
    ret.battle = SwSh::read_battle_view(overlay, frame);
    switch (ret.battle.scene){
    case SwSh::BattleScene::OTHER:
        break;
    case SwSh::BattleScene::FADE:
        ret.shows = Shows::FADE;
        break;
    case SwSh::BattleScene::TEXT:
        ret.shows = Shows::TEXT;
        break;
    case SwSh::BattleScene::QUESTION:
        ret.shows = Shows::QUESTION;
        break;
    case SwSh::BattleScene::CHOICE:
        ret.shows = Shows::LIST;
        break;
    case SwSh::BattleScene::MENU:
        ret.shows = Shows::BATTLE_MENU;
        break;
    case SwSh::BattleScene::MOVES:
        ret.shows = Shows::MOVES;
        break;
    case SwSh::BattleScene::PARTY:
        ret.shows = Shows::PARTY;
        break;
    case SwSh::BattleScene::LOBBY:
        ret.shows = Shows::WALKS;
        break;
    }
    return ret;
}

}   //  namespace


Shows what_shows(const ImageViewRGB32& frame){
    DummyVideoOverlay overlay;
    return look_at(overlay, frame).shows;
}

bool asks_nothing(const ImageViewRGB32& frame){
    switch (what_shows(frame)){
    case Shows::WALKS:
    case Shows::BATTLE_MENU:
        return true;
    case Shows::TEXT:
        //  Only the white box with the black triangle: a text that waits, and
        //  asks nothing. The dark box shows its triangle under a question too
        //  ("Would you like to save your adventure so far?").
        return SwSh::WhiteDialogBoxDetector().detect(frame);
    default:
        return false;
    }
}

std::optional<double> degrees_of(const std::string& direction){
    double degrees = 0;
    for (const char* name : DIRECTIONS){
        if (direction == name){
            return degrees;
        }
        degrees += 45;
    }
    return std::nullopt;
}

const std::vector<std::string>& balls(){
    static const std::vector<std::string> BALLS = {
        "poke-ball", "great-ball", "ultra-ball", "premier-ball", "quick-ball", "timer-ball", "dusk-ball",
        "net-ball", "nest-ball", "dive-ball", "repeat-ball", "heal-ball", "luxury-ball", "level-ball",
        "lure-ball", "moon-ball", "friend-ball", "love-ball", "heavy-ball", "fast-ball", "dream-ball",
        "safari-ball", "sport-ball", "beast-ball",
    };
    return BALLS;
}

BattleQuestion battle_question(const std::string& text){
    const std::string read = small_letters(text);
    //  The first one: "... is about to send in ... Will you switch your Pokemon?"
    if (has(read, "will you switch")){
        return BattleQuestion::CHANGE;
    }
    if (has(read, "use next pok") || has(read, "use the next pok")){
        return BattleQuestion::NEXT;
    }
    return BattleQuestion::OTHER;
}

bool asks_to_heal(const std::string& text){
    const std::string read = " " + small_letters(text);
    return has(read, "heal") || has(read, " rest ") || has(read, "restore");
}

bool says_no_running(const std::string& text){
    return has(small_letters(text), "no running");
}

}   //  namespace SwordShield


namespace{

using namespace NintendoSwitch;
using namespace NintendoSwitch::PokemonSwSh;
using namespace SwordShield;
using namespace RoutineHelp;
using namespace std::chrono_literals;
using std::chrono::minutes;

//  The text box, as read_battle_text() reads it.
const ImageFloatBox TEXT_BOX(0.211, 0.819, 0.532, 0.135);

const char* const IN_A_BATTLE = "A battle is going on: fight, run_away or catch_pokemon.";

//  What the AI is told of where the game is now.
std::string where_now(Shows shows){
    switch (shows){
    case Shows::WALKS:
        return "The player can walk.";
    case Shows::MAIN_MENU:
        return "The main menu is open (B closes it).";
    case Shows::TEXT:
        return "Somebody speaks, or a text is on the screen: next_text reads it.";
    case Shows::QUESTION:
        return "The game asks a question: read it, and answer with UP, DOWN and A (B declines).";
    case Shows::LIST:
        return "A list of answers is on the screen: look, and choose with UP, DOWN and A (B goes back).";
    case Shows::BATTLE_MENU:
    case Shows::MOVES:
        return IN_A_BATTLE;
    case Shows::PARTY:
        return "The list of the Pokemon is on the screen: look.";
    case Shows::FADE:
    case Shows::OTHER:
        break;
    }
    return "The program does not know the screen that shows now: look.";
}


//
//  The eyes and hands of the tools.
//

class Game{
public:
    Game(RoutineTools& tools, ConsoleHandle& handle, PlayConsole& play)
        : m_tools(tools)
        , m_play(play)
        , m_backend(handle, tools.context, tools.language == Language::English)
        , m_home(handle, COLOR_RED)
    {}

    RoutineTools& tools(){ return m_tools; }
    SwShConsoleBackend& backend(){ return m_backend; }
    Language language() const{
        return m_tools.language == Language::None ? Language::English : m_tools.language;
    }

    //  What is on the screen, once all presses are done.
    Look look(){
        m_frame = m_backend.read_frame();
        //  One frame of the game can look like it.
        for (size_t c = 0; m_frame && m_home.detect(m_frame); c++){
            if (c >= 3){
                throw OperationFailedException(
                    ErrorReportMode::NO_ERROR_REPORT, "HOME of the console shows instead of the game."
                );
            }
            wait(250ms);
            m_frame = m_backend.read_frame();
        }
        return m_frame ? look_at(m_tools.stream.overlay(), m_frame) : Look();
    }
    //  What the text box says in the picture that look() saw last.
    std::string text(){
        if (!m_frame){
            return "";
        }
        std::string ret;
        if (language() == Language::English){
            ret = on_one_line(read_battle_text(m_frame));
        }
        if (ret.empty()){
            ret = on_one_line(m_play.read_text(extract_box_reference(m_frame, TEXT_BOX)));
        }
        return ret;
    }
    //  The same, once all of its letters are there.
    std::string whole_text(){
        std::string ret = text();
        for (size_t c = 0; c < 5; c++){
            wait(250ms);
            const Shows shows = look().shows;
            if (shows != Shows::TEXT && shows != Shows::QUESTION){
                break;
            }
            const std::string now_there = text();
            if (now_there == ret){
                break;
            }
            ret = now_there;
        }
        return ret;
    }
    const VideoSnapshot& frame() const{ return m_frame; }

    void press(Button button, Milliseconds release){
        m_backend.press(button, 80ms, release);
    }
    void press(DpadPosition direction, Milliseconds release){
        m_backend.dpad(direction, 80ms, release);
    }
    void wait(Milliseconds duration){
        m_backend.wait(duration);
    }
    WallClock now(){
        return m_backend.now();
    }

    //  The same known screen twice, or whatever shows at the end of the time.
    Shows settle(Milliseconds timeout){
        const WallClock deadline = now() + m_backend.fitted_timeout(timeout);
        Shows last = Shows::OTHER;
        while (true){
            const Shows shows = look().shows;
            if (shows == last && shows != Shows::OTHER && shows != Shows::FADE){
                return shows;
            }
            last = shows;
            if (now() >= deadline){
                return shows;
            }
            wait(400ms);
        }
    }

    //  X opens the main menu, and it is closed again: the player can walk. For
    //  where the Y-Comm icon does not show, such as in a Gym mission. Not where
    //  a list is open: X can move things there.
    bool walks_by_menu(){
        StoryResult failure;
        return story_control_is_free(m_backend, failure);
    }

    //  Empty: the player can walk. Else why not, and nothing was done.
    std::string no_control(){
        const Shows shows = settle(2s);
        if (shows == Shows::WALKS || (shows == Shows::OTHER && walks_by_menu())){
            return "";
        }
        return where_now(shows) + " Nothing was done.";
    }

    //  Empty: the battle menu is on the screen, or came within 20 seconds. Else
    //  why not.
    std::string no_battle_menu(){
        const WallClock deadline = now() + 20s;
        size_t steady = 0;
        size_t lists = 0;
        Shows last = Shows::OTHER;
        while (now() < deadline){
            const Look seen = look();
            const Shows shows = seen.shows;
            steady = shows == last ? steady + 1 : 0;
            last = shows;
            switch (shows){
            case Shows::BATTLE_MENU:
                if (steady >= 1){
                    return "";
                }
                wait(300ms);
                break;
            case Shows::MOVES:
            case Shows::PARTY:
            case Shows::LIST:
                //  Opened from the battle menu, most likely.
                if (++lists > 5){
                    return where_now(shows) + " B does not lead back to the battle menu.";
                }
                press(BUTTON_B, 1000ms);
                break;
            case Shows::TEXT:
                //  (In the white box people speak outside of a battle.)
                if (!seen.battle.talk){
                    press(BUTTON_B, 500ms);
                }else if (steady >= 2){
                    return where_now(shows) + " Nothing was done.";
                }else{
                    wait(300ms);
                }
                break;
            case Shows::QUESTION:
                if (steady < 1){
                    wait(400ms);
                    break;
                }
                if (battle_question(whole_text()) != BattleQuestion::CHANGE){
                    return where_now(shows) + " Nothing was done.";
                }
                press(BUTTON_B, 1000ms);
                break;
            case Shows::WALKS:
            case Shows::MAIN_MENU:
                if (steady >= 3){
                    return "There is no battle. " + where_now(shows) + " Nothing was done.";
                }
                wait(300ms);
                break;
            case Shows::FADE:
            case Shows::OTHER:
                wait(300ms);
                break;
            }
        }
        return "There is no battle menu on the screen, and none came in 20 seconds. Nothing was done.";
    }

private:
    RoutineTools& m_tools;
    PlayConsole& m_play;
    SwShConsoleBackend m_backend;
    HomeMenuDetector m_home;
    VideoSnapshot m_frame;
};


//
//  Texts and menus.
//

PlayResult close_menus(Game& game){
    const WallClock deadline = game.now() + 60s;
    size_t walks = 0;
    size_t unknown = 0;
    while (game.now() < deadline){
        const Look look = game.look();
        if (look.shows != Shows::WALKS){
            walks = 0;
        }
        if (look.shows != Shows::OTHER){
            unknown = 0;
        }
        switch (look.shows){
        case Shows::WALKS:
            //  The icon can show a moment before the player can walk.
            if (++walks >= 2){
                return says("Back in the world: the player can walk.");
            }
            game.wait(500ms);
            break;
        case Shows::BATTLE_MENU:
            return says("There is no menu to close but the battle's. " + std::string(IN_A_BATTLE));
        case Shows::FADE:
            game.wait(300ms);
            break;
        case Shows::OTHER:
            //  No menu is that deep: a scene, or a place without the icon.
            if (++unknown > 5){
                unknown = 0;
                if (game.walks_by_menu()){
                    return says("Back in the world: the main menu opened and closed, so the player can walk.");
                }
                game.wait(1000ms);
                break;
            }
            game.press(BUTTON_B, 900ms);
            break;
        default:
            game.press(BUTTON_B, 900ms);
            break;
        }
    }
    return refused("After a minute of pressing B the player still cannot walk. " + where_now(game.look().shows));
}

PlayResult next_text(Game& game, size_t most){
    std::vector<std::string> texts;
    const auto stopped = [&](const std::string& where){
        return says(
            (texts.empty()
                ? std::string("There was no text to go on from. ")
                : "Went past " + std::to_string(texts.size()) + (texts.size() == 1 ? " text:" : " texts:") + numbered(texts) + "\n") +
            where
        );
    };
    size_t same = 0;
    size_t steady = 0;
    Shows last = Shows::OTHER;
    WallClock known = game.now();
    while (true){
        const Shows shows = game.look().shows;
        const WallClock now = game.now();
        steady = shows == last ? steady + 1 : 0;
        last = shows;
        if (shows != Shows::OTHER){
            known = now;
        }
        switch (shows){
        case Shows::TEXT:
            break;
        case Shows::FADE:
            game.wait(200ms);
            continue;
        case Shows::OTHER:
            if (now - known < game.backend().fitted_timeout(12s)){
                game.wait(200ms);
                continue;
            }
            if (!texts.empty() && game.walks_by_menu()){
                return stopped("Nobody speaks any more: the player can walk.");
            }
            return stopped(
                "No text came for 12 seconds: a scene may be playing (wait until it is still, then next_text), or this is "
                "another screen (look)."
            );
        default:
            //  The icon shows for a moment between two texts, and a list can
            //  still be on its way in.
            if (steady < 2){
                game.wait(300ms);
                continue;
            }
            switch (shows){
            case Shows::WALKS:
                return stopped("Nobody speaks any more: the player can walk.");
            case Shows::QUESTION:
                return stopped(
                    "Now a question, which was not answered: \"" + game.whole_text() +
                    "\". Look at the answers, and answer it with UP, DOWN and A (B declines)."
                );
            case Shows::BATTLE_MENU:
            case Shows::MOVES:
                return stopped("Now a battle: fight, run_away or catch_pokemon.");
            default:
                return stopped(where_now(shows));
            }
        }

        const std::string text = game.whole_text();
        if (!texts.empty() && text == texts.back()){
            //  The press did not come through, or it takes a moment.
            same++;
            if (same >= 5){
                return stopped("This text stays, whatever is pressed. Look at the screen.");
            }
        }else{
            if (texts.size() >= most){
                return stopped("The next text is on the screen now, not yet gone past: \"" + text + "\".");
            }
            same = 0;
            texts.push_back(text);
        }
        //  (B goes on like A does. When a question comes up in that moment, it
        //  says no; and at the end it does not speak to the same person again.
        //  But it would stop a Pokemon from evolving.)
        if (game.look().shows == Shows::TEXT){
            game.press(is_about_evolving(text) ? BUTTON_A : BUTTON_B, 400ms);
        }
        known = game.now();
    }
}


//
//  Battles.
//

struct Fight{
    //  The places in the list of moves, the best one first.
    std::vector<size_t> moves;
    bool dynamax = false;
    bool next = true;
    size_t turns = 40;
};

//  The screen between BattleRunner and the console. That one plays battle after
//  battle in a tower where nothing is lost. In the story it may neither answer
//  for the AI, nor guess on a screen that it does not know, nor hold up an
//  evolution with B: here is what it gets to see and what comes of its presses.
class StoryBattle : public BattleDriver, public BattleListener{
public:
    //  Out of the battle, with what the AI is told.
    struct Stopped{
        PlayResult result;
    };

    StoryBattle(Game& game, bool next)
        : m_game(game)
        , m_next(next)
        , m_known(game.now())
    {}

    const std::optional<BattleEnd>& end() const{ return m_end; }

    virtual BattleView look() override{
        while (true){
            const Look seen = m_game.look();
            const WallClock when = m_game.now();
            m_shows = seen.shows;
            if (seen.shows == Shows::OTHER || seen.shows == Shows::FADE){
                if (when - m_known >= m_game.backend().fitted_timeout(5s)){
                    on_unknown(seen.battle);
                    continue;
                }
                if (seen.shows == Shows::OTHER){
                    return seen.battle;
                }
                //  The runner is not told of the dark: in the story it is no
                //  sign that the menu after it belongs to the next battle.
                m_dark = true;
                m_game.wait(100ms);
                continue;
            }
            m_known = when;
            m_nudges = 0;
            if (seen.shows != Shows::QUESTION){
                m_questions = 0;
            }
            BattleView view = seen.battle;
            const bool bars = view.own_hp >= 0 || view.opponent_hp >= 0;
            switch (seen.shows){
            case Shows::BATTLE_MENU:
                m_bars = bars;
                m_dark = false;
                return view;
            case Shows::MOVES:
                //  The battle had HP bars, it went dark, and here is a list
                //  without them: another one than that of the moves.
                if (m_dark && m_bars && !bars){
                    if (!is_still(seen)){
                        continue;
                    }
                    stop("The battle looks over. " + where_now(Shows::LIST));
                }
                return view;
            case Shows::WALKS:
                view.scene = BattleScene::LOBBY;
                return view;
            case Shows::MAIN_MENU:
                if (!is_still(seen)){
                    continue;
                }
                over(true);
            case Shows::TEXT:
                //  People outside of a battle speak in the white box. (The flash
                //  of an attack can look like it for a frame.)
                if (view.talk){
                    if (!is_still(seen)){
                        continue;
                    }
                    over(false);
                }
                return view;
            case Shows::QUESTION:
                if (!is_still(seen)){
                    continue;
                }
                on_question();
                return view;
            case Shows::LIST:
                if (m_on_dynamax){
                    return view;
                }
                if (!is_still(seen)){
                    continue;
                }
                stop(where_now(Shows::LIST) + " Call fight again when the battle goes on after it.");
            case Shows::PARTY:
                if (!m_next && is_still(seen)){
                    stop(
                        "Your Pokemon fainted, and the game asks for the next one: pick it with UP, DOWN and A, then call "
                        "fight again."
                    );
                }
                return view;
            default:
                return view;
            }
        }
    }
    virtual BattleMoves read_moves() override{
        //  The list slides in.
        m_game.wait(200ms);
        m_game.look();
        return m_game.frame() ? read_battle_moves(m_game.tools().stream.logger(), m_game.frame()) : BattleMoves{};
    }
    virtual std::string read_text() override{
        const std::string text = m_game.text();
        m_lost |= says_battle_lost(text);
        return text;
    }

    virtual void press(Button button, Milliseconds release) override{
        const bool dynamax = std::exchange(m_on_dynamax, false) && button == BUTTON_A;
        switch (m_shows){
        case Shows::OTHER:
        case Shows::FADE:
            if (dynamax){
                break;
            }
            //  Its nudges and guesses: on_unknown() does that here.
            m_game.wait(release);
            return;
        case Shows::TEXT:
            //  A question came up meanwhile: A would say yes.
            if (m_game.look().shows != Shows::TEXT){
                return;
            }
            button = BUTTON_A;
            break;
        case Shows::QUESTION:
            button = m_answer;
            break;
        default:
            break;
        }
        m_game.press(button, release);
    }
    virtual void dpad(DpadPosition direction, Milliseconds release) override{
        //  The runner goes left for the Dynamax button only. No reader knows the
        //  list of moves with the cursor there, and the next A has to come through.
        m_on_dynamax = direction == DPAD_LEFT;
        m_game.press(direction, release);
    }
    virtual void step_to_desk() override{}
    virtual void wait(Milliseconds duration) override{ m_game.wait(duration); }
    virtual WallClock now() override{ return m_game.now(); }
    virtual Milliseconds fitted(Milliseconds timeout) override{ return m_game.backend().fitted_timeout(timeout); }
    virtual void log(std::string_view line) override{ m_game.backend().log(line); }

    //  One battle only.
    virtual bool on_battle_end(BattleEnd how, bool) override{
        m_end = m_lost ? BattleEnd::LOST : how;
        return false;
    }

private:
    [[noreturn]] void stop(std::string where){
        throw Stopped{says(std::move(where))};
    }
    //  "menu": the main menu opened, so the player can walk. Else somebody speaks.
    [[noreturn]] void over(bool menu){
        std::string where = m_lost ? "The battle is over, and you lost it. " : "The battle is over. ";
        if (menu){
            StoryResult failure = close_story_menu(m_game.backend());
            stop(where + (failure ? "The main menu is open now (B closes it)." : "The player can walk."));
        }
        stop(where + "Somebody speaks: next_text reads it.");
    }

    bool is_still(const Look& seen){
        for (size_t c = 0; c < 2; c++){
            m_game.wait(400ms);
            const Look later = m_game.look();
            if (later.shows != seen.shows || later.battle.talk != seen.battle.talk){
                return false;
            }
        }
        return true;
    }

    void on_question(){
        const std::string text = m_game.whole_text();
        m_questions++;
        const BattleQuestion asks = battle_question(text);
        if (m_questions <= 4 && asks == BattleQuestion::CHANGE){
            m_answer = BUTTON_B;
            return;
        }
        if (m_questions <= 4 && asks == BattleQuestion::NEXT && m_next){
            m_answer = BUTTON_A;
            return;
        }
        stop(
            "The game asks something in the battle, which was not answered: \"" + text + "\". Answer it with UP, DOWN and "
            "A (B declines), then call fight again if the battle goes on."
        );
    }

    //  Nothing that is known for 5 seconds. With an HP bar it is a long
    //  animation, or the choice of a target. Without one the battle can be over
    //  where the Y-Comm icon does not show: X opens the main menu there, and
    //  does nothing to a scene or an evolution.
    void on_unknown(const BattleView& view){
        if (++m_nudges > 30){
            throw Stopped{refused(
                "The program lost track of the battle: for a long time the screen showed nothing it knows. " +
                where_now(Shows::OTHER)
            )};
        }
        const bool bars = view.own_hp >= 0 || view.opponent_hp >= 0;
        if (m_nudges % 4 == 0){
            m_game.press(BUTTON_A, 1500ms);
        }else if (bars){
            m_game.wait(3000ms);
        }else{
            m_game.press(BUTTON_X, 2000ms);
        }
    }

private:
    Game& m_game;
    const bool m_next;
    //  What look() saw last, and when it last was something known.
    Shows m_shows = Shows::OTHER;
    WallClock m_known;
    size_t m_nudges = 0;
    //  In a row, and the button for the one that shows.
    size_t m_questions = 0;
    Button m_answer = BUTTON_B;
    //  Whether the last battle menu had HP bars, and whether it went dark since.
    bool m_bars = false;
    bool m_dark = false;
    //  The cursor went from the list of moves to the Dynamax button.
    bool m_on_dynamax = false;
    bool m_lost = false;
    std::optional<BattleEnd> m_end;
};

PlayResult fight(Game& game, const Fight& how){
    const std::string why = game.no_battle_menu();
    if (!why.empty()){
        return refused(why);
    }
    BattlePlan plan;
    //  Those who come in later use whatever works best: their moves are others.
    plan.team.assign(6, BattlePokemonPlan());
    plan.team[0].attacks = how.moves;
    plan.team[0].dynamax = how.dynamax ? BattleDynamax::AT_ONCE : BattleDynamax::NEVER;
    //  (It reads the texts for the prize money then, and for who lost.)
    plan.read_money = true;
    plan.gives_exp = true;
    plan.most_turns = how.turns;

    StoryBattle battle(game, how.next);
    std::optional<std::string> failure;
    try{
        failure = BattleRunner(battle, battle, plan).run();
    }catch (const StoryBattle::Stopped& stopped){
        return stopped.result;
    }
    const Shows shows = game.settle(10s);
    if (failure){
        if (shows == Shows::BATTLE_MENU && failure->starts_with("The battle takes more than")){
            return says(
                "Fought for " + std::to_string(how.turns) + (how.turns == 1 ? " turn" : " turns") +
                ", and the battle goes on: the battle menu is on the screen."
            );
        }
        return refused(*failure + " " + where_now(shows));
    }
    std::string over = "The battle is over. ";
    //  (The runner says WON when nothing says otherwise, and it knows what the
    //  game says to the loser in English only.)
    if (battle.end() == BattleEnd::WON && game.language() == Language::English){
        over = "The battle is over: won, as far as the program saw. ";
    }else if (battle.end() == BattleEnd::LOST){
        over = "The battle is over, and it looks lost: then the player is back at a Pokemon Center, with the team healed. ";
    }
    return says(over + where_now(shows));
}


PlayResult run_away(Game& game){
    const std::string why = game.no_battle_menu();
    if (!why.empty()){
        return refused(why);
    }
    constexpr size_t MOST_TRIES = 10;
    size_t tries = 0;
    std::string said;
    WallClock known = game.now();
    const auto away = [&](const std::string& where){
        return says(
            "The battle is over after " + std::to_string(tries) + (tries == 1 ? " try to run. " : " tries to run. ") + where
        );
    };
    while (true){
        const Look seen = game.look();
        const WallClock now = game.now();
        if (seen.shows != Shows::OTHER){
            known = now;
        }
        switch (seen.shows){
        case Shows::BATTLE_MENU:{
            if (tries >= MOST_TRIES){
                return refused(
                    "It did not work in " + std::to_string(tries) + " tries, and the battle goes on." +
                    (said.empty() ? std::string() : " The game said: \"" + said + "\".")
                );
            }
            //  Run is the last one, and up from the first goes there.
            BattleView view = seen.battle;
            for (size_t c = 0; c < 8 && view.scene == BattleScene::MENU && view.row + 1 != view.rows; c++){
                game.press(view.row == 0 ? DPAD_UP : DPAD_DOWN, 300ms);
                view = game.look().battle;
            }
            if (view.scene != BattleScene::MENU || view.row + 1 != view.rows){
                game.wait(500ms);
                tries++;
                break;
            }
            tries++;
            game.press(BUTTON_A, 200ms);
            //  What the game says to it can be gone soon.
            for (size_t c = 0; c < 8 && game.look().shows == Shows::BATTLE_MENU; c++){
                game.wait(200ms);
            }
            break;
        }
        case Shows::TEXT:
            if (seen.battle.talk){
                //  (The flash of an attack can look like the white box for a frame.)
                game.wait(400ms);
                const Look later = game.look();
                if (later.shows != Shows::TEXT || !later.battle.talk){
                    break;
                }
                return away(where_now(Shows::TEXT));
            }
            said = game.text();
            if (says_no_running(said)){
                game.press(BUTTON_B, 1000ms);
                return refused("Nobody can run from a trainer: the battle goes on. Use fight.");
            }
            game.press(BUTTON_B, 400ms);
            break;
        case Shows::QUESTION:{
            const std::string text = game.whole_text();
            if (game.look().shows != Shows::QUESTION){
                break;
            }
            if (battle_question(text) != BattleQuestion::NEXT){
                return refused(
                    "The game asks something, which was not answered: \"" + text + "\". Answer it with UP, DOWN and A "
                    "(B declines)."
                );
            }
            //  Your Pokemon fainted. No: run instead.
            game.press(BUTTON_B, 1000ms);
            break;
        }
        case Shows::WALKS:
        case Shows::MAIN_MENU:
            return away(where_now(game.settle(3s)));
        case Shows::PARTY:
        case Shows::LIST:
            if (game.settle(2s) == seen.shows){
                return refused("Stopped after " + std::to_string(tries) + " tries to run. " + where_now(seen.shows));
            }
            break;
        case Shows::MOVES:
            game.press(BUTTON_B, 1000ms);
            break;
        case Shows::FADE:
            game.wait(200ms);
            break;
        case Shows::OTHER:
            if (now - known < game.backend().fitted_timeout(8s)){
                game.wait(200ms);
                break;
            }
            if (seen.battle.own_hp < 0 && seen.battle.opponent_hp < 0 && game.walks_by_menu()){
                return away(where_now(Shows::WALKS));
            }
            if (now - known > 60s){
                return refused("The program lost track of the battle while it ran away. " + where_now(Shows::OTHER));
            }
            game.wait(1500ms);
            break;
        }
    }
}


PlayResult catch_pokemon(Game& game, const std::string& ball, uint16_t most){
    const std::string why = game.no_battle_menu();
    if (!why.empty()){
        return refused(why);
    }
    const CatchResults caught = basic_catcher(
        game.tools().stream, game.tools().context, game.language(), ball, most
    );
    const std::string thrown =
        " (" + std::to_string(caught.balls_used) + (caught.balls_used == 1 ? " ball" : " balls") + " thrown). ";
    switch (caught.result){
    case CatchResult::POKEMON_CAUGHT:
        return says("Caught it" + thrown + "No nickname was given. " + where_now(game.settle(15s)));
    case CatchResult::POKEMON_FAINTED:{
        const Shows shows = game.settle(15s);
        if (shows == Shows::QUESTION){
            //  The catcher only presses B then, which does not get past whether
            //  to forget a move. What comes after it was not seen.
            return says(
                "The battle ends, and the game asks something first: whether the Pokemon was caught was not seen yet" +
                thrown + where_now(shows)
            );
        }
        return says(
            "The battle is over, and the program saw no catch: it fainted or got away" + thrown + where_now(shows)
        );
    }
    case CatchResult::OUT_OF_BALLS:{
        //  It leaves the list of the balls open, which no reader here knows.
        if (game.look().shows != Shows::BATTLE_MENU){
            game.press(BUTTON_B, 1000ms);
        }
        const bool back = game.no_battle_menu().empty();
        return refused(
            "There is no " + ball + " in the bag, or no more of them, or this battle takes no balls" + thrown +
            (back ? std::string("The battle goes on.") : where_now(game.settle(3s)))
        );
    }
    case CatchResult::BALL_LIMIT_REACHED:
        return refused("Not caught yet" + thrown + "The battle goes on.");
    case CatchResult::CANNOT_THROW_BALL:
        return refused(
            "The game took the ball at once or not at all" + thrown + "It belongs to a trainer, it is out of reach for this "
            "turn, or its level is too high for your badges. The battle goes on."
        );
    default:
        return refused(
            "No battle menu came for a minute after a ball" + thrown + "Your Pokemon may have fainted. " +
            where_now(game.settle(5s))
        );
    }
}


//
//  Healing, and walking.
//

PlayResult heal_at_pokemon_center(Game& game){
    const std::string why = game.no_control();
    if (!why.empty()){
        return refused(why);
    }
    game.press(BUTTON_A, 600ms);
    const WallClock start = game.now();
    std::vector<std::string> texts;
    const auto heard = [&]{
        return texts.empty() ? std::string() : " What was said:" + numbered(texts);
    };
    size_t healed = 0;
    size_t walks = 0;
    WallClock known = start;
    while (game.now() - start < 90s){
        const Shows shows = game.look().shows;
        if (shows != Shows::OTHER){
            known = game.now();
        }
        walks = shows == Shows::WALKS ? walks + 1 : 0;
        switch (shows){
        case Shows::WALKS:
            if (texts.empty() && game.now() - start < 3s){
                game.wait(200ms);
                break;
            }
            if (walks < 3){
                game.wait(400ms);
                break;
            }
            if (texts.empty()){
                return refused(
                    "Nobody answered. In a Pokemon Center the nurse stands behind the counter in the middle: walk up to the "
                    "counter until it stops the player, look up at her, and call this again."
                );
            }
            if (healed == 0){
                return refused("This was not the nurse: nobody asked whether to heal." + heard());
            }
            return says("The nurse healed the whole team, and the player can walk.");
        case Shows::TEXT:{
            const std::string text = game.whole_text();
            if (texts.empty() || texts.back() != text){
                texts.push_back(text);
            }
            if (game.look().shows == Shows::TEXT){
                game.press(BUTTON_B, 400ms);
            }
            break;
        }
        case Shows::QUESTION:{
            const std::string text = game.whole_text();
            if (game.look().shows != Shows::QUESTION){
                break;
            }
            //  In a game in another language the AI has to read it.
            if (!asks_to_heal(text) || healed >= 2){
                return refused(
                    "A question, which was not answered: \"" + text + "\". If it is the nurse, A says yes and next_text goes "
                    "on; B declines."
                );
            }
            healed++;
            texts.push_back(text);
            game.press(BUTTON_A, 1000ms);
            break;
        }
        case Shows::OTHER:
            if (game.now() - known > game.backend().fitted_timeout(15s)){
                return refused("The screen shows nothing the program knows for 15 seconds." + heard());
            }
            game.wait(300ms);
            break;
        case Shows::FADE:
            game.wait(300ms);
            break;
        default:
            return refused(where_now(shows) + heard());
        }
    }
    return refused("This took more than 90 seconds. " + where_now(game.look().shows) + heard());
}


struct Walk{
    std::string direction;
    double degrees = 0;
    int64_t seconds = 3;
    //  Of the camera, to the right, before the walk.
    int64_t turn = 0;
    bool wild_area = false;
};

//  How far the camera turns with the stick held to the side, as the Story
//  program turns it: a full turn in 3.9 seconds.
constexpr double CAMERA_MS_PER_DEGREE = 10.8;

std::string in_seconds(double ms){
    const int64_t tenths = std::max<int64_t>(0, (int64_t)std::llround(ms / 100));
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " seconds";
}

//  What took over from the player on the way.
std::string what_came(Game& game){
    const WallClock deadline = game.now() + 30s;
    Shows last = Shows::OTHER;
    size_t steady = 0;
    bool dark = false;
    while (true){
        const Look seen = game.look();
        steady = seen.shows == last ? steady + 1 : 0;
        last = seen.shows;
        switch (seen.shows){
        case Shows::BATTLE_MENU:
        case Shows::MOVES:
            return "a battle began. " + std::string(IN_A_BATTLE);
        case Shows::TEXT:
            //  The dark box is the start of a battle too: the menu comes by itself.
            if (seen.battle.talk ? steady >= 1 : steady >= 25){
                return "a text came up: next_text reads it.";
            }
            break;
        case Shows::WALKS:
            if (steady >= 2){
                return dark
                    ? "the screen went dark and light again: the player went through a door or into another area, and can walk."
                    : "something came up for a moment. The player can walk.";
            }
            break;
        case Shows::FADE:
            dark = true;
            break;
        case Shows::OTHER:
            break;
        default:
            if (steady >= 2){
                return "something came up. " + where_now(seen.shows);
            }
            break;
        }
        if (game.now() >= deadline){
            return "something came up. " + where_now(seen.shows);
        }
        game.wait(300ms);
    }
}

PlayResult walk(Game& game, const Walk& how){
    const std::string why = game.no_control();
    if (!why.empty()){
        return refused(why);
    }
    if (how.turn != 0){
        game.backend().turn_camera(
            how.turn > 0 ? 1 : -1, Milliseconds((int64_t)std::llround(std::abs((double)how.turn) * CAMERA_MS_PER_DEGREE)), 200ms
        );
        const Shows shows = game.settle(2s);
        if (shows != Shows::WALKS && shows != Shows::OTHER){
            return says("While the camera turned " + what_came(game));
        }
    }
    if (how.seconds == 0){
        return how.turn != 0
            ? says("The camera turned, and the player did not walk.")
            : refused("With 0 seconds and no turn_camera there is nothing to do. Nothing was done.");
    }

    WalkMonitor monitor(how.degrees, true, how.wild_area);
    const Milliseconds duration = std::chrono::seconds(how.seconds);
    std::optional<double> first;
    bool left = false;
    //  The white light of a way out along the bottom of the screen looks like a
    //  text box, but the icon only shows while the player can walk.
    const auto icon_shows = [&]{
        const VideoSnapshot snapshot = game.tools().stream.video().snapshot();
        return snapshot && read_story_screen(snapshot).y_comm;
    };
    bool stuck = game.backend().hold_stick(how.degrees, duration, [&](const StoryWalkFrame& frame){
        if (!first){
            first = frame.at_ms;
        }
        //  (Not the last of a menu that closed.)
        if (frame.left_overworld && frame.at_ms - *first >= 500 && !icon_shows()){
            left = true;
            return true;
        }
        return monitor.add(frame.at_ms, frame.motion);
    });
    if (!stuck){
        stuck = monitor.finish((double)duration.count());
    }
    if (left){
        return says("After " + in_seconds(monitor.elapsed_ms()) + " of walking " + how.direction + " " + what_came(game));
    }

    std::string slid;
    if (monitor.slide_heading()){
        slid = " For a while the player slid along something, to the " +
            std::string(DIRECTIONS[(size_t)std::llround(*monitor.slide_heading() / 45) % 8]) + ".";
    }
    if (stuck){
        return says(
            "Walked " + how.direction + " for " + in_seconds(monitor.ridden_ms()) + ", then the player came no further: "
            "something is in the way, or it takes no steps now. Look, and go around it." + slid
        );
    }
    //  What comes at the end of a walk: a trainer who saw the player, a door.
    const Shows shows = game.settle(1500ms);
    if (shows != Shows::WALKS && shows != Shows::OTHER){
        return says("Walked " + how.direction + " for " + std::to_string(how.seconds) + " seconds, then " + what_came(game));
    }
    return says("Walked " + how.direction + " for " + std::to_string(how.seconds) + " seconds." + slid);
}


//
//  The expert.
//

class SwordShieldExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Sword and Shield (the routines of its programs)";
    }

    virtual std::string instructions() const override{
        return
            "- Prefer the tools of this game to pressing buttons yourself: fight, run_away, catch_pokemon, next_text, "
            "close_menus, heal_at_pokemon_center and walk are routines that watch the screen, and one call does what takes "
            "you many. They say where they stopped. They can fail: then look, and do it by hand.\n"
            "- Controls: the left stick walks, A talks and picks up, X opens the main menu, B goes back. PLUS gets on and off "
            "the Rotom Bike (from Route 5 on, after the first badge; outside only), B on it is a boost. Only in the Wild Area "
            "the right stick turns the camera, and L puts it behind the player; everywhere else the camera is fixed, and up is up on "
            "the screen. Leave Y alone: it opens the Y-Comm, which is for playing with others.\n"
            "- The main menu (X): Pokedex, Pokemon, Bag, League Card, Save, Town Map, Pokemon Camp, Mystery Gift, VS, Options; some "
            "come later in the story. R in this menu saves, so do not press it there. In Pokemon, R opens the Boxes.\n"
            "- Flying Taxi: once the opening ceremony in Motostoke is over, open the Town Map from outside, move "
            "the cursor with the left stick onto a place the player has been to, press A and say yes. It mostly lands at a Pokemon "
            "Center.\n"
            "- Pokemon Center: go up from the door to the counter in the middle, until it stops the player, and call "
            "heal_at_pokemon_center: it is free. The shop is on the right; on the left moves are remembered and forgotten.\n"
            "- Battles: once you have met a foe, the list of moves says how well each one works on it. X in the battle "
            "menu shows the balls, in a wild battle only. All of the team get experience, the ones who did not fight too. When the "
            "whole team faints, the player wakes up at the last Pokemon Center with less money. A new move for a Pokemon that knows "
            "four is a question: with yes you choose the one to forget; with no the game asks once more whether to give it up. While "
            "a Pokemon evolves, press nothing: B stops it.\n"
            "- Dynamax: only in a Gym's stadium, the Champion Cup, Max Raid Battles and a few battles of the story; once in "
            "a battle, for 3 turns, with more HP. It ends early when that Pokemon is called back. Gym Leaders do it with their last "
            "Pokemon (Piers never does): fight with max_turns stops in between, so keep yours for that moment, "
            "and call fight with dynamax then. A move that does no damage is Max Guard while it lasts.\n"
            "- Wild Pokemon can be caught up to level 20 without a badge, and 5 levels more with each badge (25 with one, 55 with "
            "seven); all of them with eight. Those of others obey up to level 20 without a badge, 30 with one, 10 more with each "
            "badge after that.\n"
            "- The Wild Area: some Pokemon that walk around there are far too strong for the team: look at the level, and "
            "run_away. Its glowing dens are Max Raid Battles, which the story does not need. For the story walk through it from "
            "south to north. What is seen on the field can be walked around.\n"
            "- A Gym has a mission first (in the uniform; the main menu still opens there), and then its leader. Turffield: herd "
            "the Wooloo into the pens, around the Yamper. Hulbury: a maze of falling water, that switches turn on and off. Motostoke: "
            "beat or catch wild Pokemon for 5 points (a catch gives more). Stow-on-Side: a ride down past obstacles. "
            "Ballonlea: questions in the middle of battles; right answers help. Circhester: find the way around the pits. "
            "Spikemuth has no stadium: walk through the town and beat Team Yell. Hammerlocke: double battles in changing weather.\n"
            "- The story, with the levels of the leaders: Postwick, Route 1, Wedgehurst, Slumbering Weald, Route 2, by train to the "
            "Wild Area, Motostoke (ceremony), Route 3, Galar Mine, Route 4, Turffield (Milo, Grass, 19-20), Route 5, Hulbury (Nessa, "
            "Water, 22-24), Galar Mine No. 2, Motostoke (Kabu, Fire, 25-27), north through the Wild Area, Hammerlocke, Route 6, "
            "Stow-on-Side (Sword: Bea, Fighting; Shield: Allister, Ghost; 34-36), Glimwood Tangle, Ballonlea (Opal, Fairy, 36-38), "
            "back to Hammerlocke, Routes 7 and 8, Circhester (Sword: Gordie, Rock; Shield: Melony, Ice; 40-42), Route 9 (there "
            "the bike learns to ride on water), Spikemuth (Piers, Dark, 44-46), Hammerlocke (Raihan, Dragon, 46-48), Route 10, "
            "Wyndon: the Champion Cup (47-49 in the semifinals, 51-55 in the finals), then the Slumbering Weald again, Rose in "
            "Hammerlocke (55-57), Eternatus (60) right after him, and the Champion Leon (62-65), a big step up: train before him, and "
            "bring Rock or Water against his Charizard.\n"
            "- Eternatus is fought twice. The second time nothing you do works in the first turns: go on, until the battle turns. At "
            "the end throw any ball: it always catches.\n";
    }

    virtual std::vector<PlayTool> tools() const override{
        std::vector<PlayTool> tools;
        tools.push_back(tool_of(
            "fight",
            "Fights the battle on the screen to its end, one against one (not a double battle). Look at the moves and the "
            "foe first, and name the moves worth using. Where the game says how well a move works, it takes the best one of "
            "them in each turn. Stops when the battle is over, when somebody speaks, and at a question it does not know, such "
            "as whether to forget a move. Can take many minutes.",
            R"("moves":{"type":"array","items":{"type":"integer","minimum":1,"maximum":4},"description":"The places in the list )"
            R"(of moves, from the top, the best one first, for the Pokemon that fights now: [2,1]. The others are only used when )"
            R"(nothing else is left. Those who come in later use whatever works best."},)"
            R"("dynamax":{"type":"boolean","description":"Dynamax the Pokemon that fights now, if the game offers it. false if left out."},)"
            R"("send_next":{"type":"boolean","description":"When your Pokemon faints, send in the next one of the team. true if )"
            R"(left out. false: stop, and you choose."},)"
            R"("max_turns":{"type":"integer","description":"Stop at the battle menu after this many turns, 1 to 60. 40 if left out."})",
            R"("moves")"
        ));
        tools.push_back(tool_of(
            "run_away",
            "Runs from the wild battle on the screen, trying again until it works. Not from a trainer.",
            ""
        ));
        tools.push_back(tool_of(
            "catch_pokemon",
            "Throws balls at the wild Pokemon of the battle on the screen until it is caught. Make it weak first, without "
            "making it faint. The Master Ball is not among them. No nickname is given.",
            R"("ball":{"type":"string","enum":)" + json_names(balls()) + R"(},)"
            R"("max_balls":{"type":"integer","description":"1 to 50. 10 if left out."})",
            R"("ball")"
        ));
        tools.push_back(tool_of(
            "next_text",
            "Reads what somebody says and goes on, text after text, and gives you all of it. Stops at a question "
            "(without answering it), a battle, or when nobody speaks any more.",
            R"("max_texts":{"type":"integer","description":"Stop after this many: 1 to 40. 15 if left out."})"
        ));
        tools.push_back(tool_of(
            "close_menus",
            "Presses B until the player can walk again: closes menus and the map, skips texts, declines questions. Not while a "
            "Pokemon evolves (B stops that): next_text then.",
            ""
        ));
        tools.push_back(tool_of(
            "heal_at_pokemon_center",
            "Talks to the nurse of a Pokemon Center and heals the team. The player has to stand at the counter in the middle and "
            "look at her: it does not walk there.",
            ""
        ));
        tools.push_back(tool_of(
            "walk",
            "Walks one way, on foot or on the bike, and watches the ground: it stops early when a battle begins, somebody "
            "speaks, the player goes through a door, or something is in the way.",
            R"("direction":{"type":"string","enum":["up","up-right","right","down-right","down","down-left","left","up-left"],)"
            R"("description":"On the screen: up is away from the camera."},)"
            R"("seconds":{"type":"integer","description":"0 to 30. 3 if left out. 0 only turns the camera."},)"
            R"("wild_area":{"type":"boolean","description":"true in the Wild Area, where the camera turns with the player. false if left out."},)"
            R"("turn_camera":{"type":"integer","description":"In the Wild Area: first turn the camera by so many degrees, to the )"
            R"(right, or to the left with a minus: -180 to 180."})",
            R"("direction")"
        ));
        return tools;
    }

    //  (There is no memory to say anything from. What the screen shows, the
    //  readers say: ClaudePlays_Sees.h.)
    virtual std::string sees() override{ return ""; }

    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override{
        const QJsonObject input = input_of(call);

        if (call.name == "fight"){
            Fight how;
            const QJsonArray moves = input.value("moves").toArray();
            for (const QJsonValue& move : moves){
                const int place = move.toInt(0);
                if (place < 1 || place > 4){
                    return refused("The moves are the places 1 to 4 of the list of moves. Nothing was done.");
                }
                const size_t index = (size_t)place - 1;
                if (std::find(how.moves.begin(), how.moves.end(), index) == how.moves.end()){
                    how.moves.push_back(index);
                }
            }
            if (how.moves.empty()){
                return refused("Say which moves to use: \"moves\":[1] is the first one. Nothing was done.");
            }
            how.dynamax = input.value("dynamax").toBool(false);
            how.next = input.value("send_next").toBool(true);
            how.turns = (size_t)number_of(input, "max_turns", 40, 1, 60);
            return routine(console, minutes(18), [how](Game& game){ return fight(game, how); });
        }
        if (call.name == "run_away"){
            return routine(console, minutes(4), [](Game& game){ return run_away(game); });
        }
        if (call.name == "catch_pokemon"){
            const std::string ball = text_of(input, "ball");
            if (std::find(balls().begin(), balls().end(), ball) == balls().end()){
                return refused("There is no such ball for this tool. Nothing was done.");
            }
            const uint16_t most = (uint16_t)number_of(input, "max_balls", 10, 1, 50);
            return routine(console, minutes(20), [ball, most](Game& game){ return catch_pokemon(game, ball, most); });
        }
        if (call.name == "next_text"){
            const size_t most = (size_t)number_of(input, "max_texts", 15, 1, 40);
            return routine(console, minutes(6), [most](Game& game){ return next_text(game, most); });
        }
        if (call.name == "close_menus"){
            return routine(console, minutes(2), [](Game& game){ return close_menus(game); });
        }
        if (call.name == "heal_at_pokemon_center"){
            return routine(console, minutes(3), [](Game& game){ return heal_at_pokemon_center(game); });
        }
        if (call.name == "walk"){
            Walk how;
            how.direction = text_of(input, "direction");
            const std::optional<double> degrees = degrees_of(how.direction);
            if (!degrees){
                return refused("There is no such direction: up, up-right, right and so on. Nothing was done.");
            }
            how.degrees = *degrees;
            how.seconds = number_of(input, "seconds", 3, 0, 30);
            how.turn = number_of(input, "turn_camera", 0, -180, 180);
            how.wild_area = input.value("wild_area").toBool(false);
            return routine(console, minutes(3), [how](Game& game){ return walk(game, how); });
        }
        return refused("There is no such tool.");
    }

private:
    template <typename Routine>
    static PlayResult routine(PlayConsole& console, minutes limit, Routine&& steps){
        return console.run_routine(limit, [steps, &console](RoutineTools& tools){
            //  The readers of the HOME menu need to know which console it is.
            ConsoleHandle* handle = dynamic_cast<ConsoleHandle*>(&tools.stream);
            if (handle == nullptr){
                return refused("This tool only works with a game on a Switch. Nothing was done.");
            }
            Game game(tools, *handle, console);
            return steps(game);
        });
    }
};


}   //  namespace


std::unique_ptr<GameExpert> make_sword_shield_expert(){
    return std::make_unique<SwordShieldExpert>();
}


}
}
}
