/*  AIPlaysAll AI Plays: what the program does for the AI in Brilliant Diamond and Shining Pearl
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Each tool looks first whether the screen is the one it is for, and says in
 *  words where it ended. The battles go by the readers of the Battle Tower
 *  program, turn by turn, and not by a routine that presses until it is over:
 *  so the AI is asked when a Pokemon faints or wants to learn a move.
 *
 *  No reader knows the open world of this game. The sure sign that the player
 *  can walk is that X opens the main menu, and that is what the tools try.
 *
 */

#include <stdint.h>
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <QJsonArray>
#include <QJsonObject>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/InferenceCallbacks/VisualInferenceCallback.h"
#include "CommonTools/VisualDetector.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_DataTypes.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleHudReader.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_BattleMenuDetector.h"
#include "PokemonBDSP/Inference/Battles/PokemonBDSP_MoveListReader.h"
#include "PokemonBDSP/Inference/PokemonBDSP_DialogDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_MapDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_MenuCursorDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_MenuDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_ReceivePokemonDetector.h"
#include "PokemonBDSP/Inference/PokemonBDSP_SelectionArrow.h"
#include "PokemonBDSP/Inference/PokemonBDSP_TileGrid.h"
#include "PokemonBDSP/PokemonBDSP_Navigation.h"
#include "PokemonBDSP/Programs/PokemonBDSP_BasicCatcher.h"
#include "Tests/TestUtils.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_GameRules.h"
#include "ClaudePlays_RoutineHelp.h"
#include "ClaudePlays_BrilliantDiamond.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace BrilliantDiamond{

namespace{

//  Where the text box of people has its arrow, and a white part of that box to
//  compare it with.
const ImageFloatBox MORE_ARROW(0.8089, 0.9167, 0.0250, 0.0500);
const ImageFloatBox BOX_WHITE(0.7850, 0.9150, 0.0080, 0.0400);
//  Where the arrow of a list (Yes and No) can be, as the Battle Tower program
//  has it.
const ImageFloatBox LIST_ARROW(0.36, 0.10, 0.60, 0.72);

int darkest_channel(uint32_t pixel){
    return (int)std::min({(pixel >> 16) & 0xff, (pixel >> 8) & 0xff, pixel & 0xff});
}
int brightness(uint32_t pixel){
    return (int)(((pixel >> 16) & 0xff) + 2 * ((pixel >> 8) & 0xff) + (pixel & 0xff)) / 4;
}
//  In the middle of all pixels, from dark to bright.
int middle_of(const ImageViewRGB32& image){
    size_t counts[256] = {};
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            counts[darkest_channel(image.pixel(x, y))]++;
        }
    }
    const size_t half = image.width() * image.height() / 2;
    size_t seen = 0;
    for (int value = 0; value < 256; value++){
        seen += counts[value];
        if (seen > half){
            return value;
        }
    }
    return 255;
}

}

bool more_text_follows(const ImageViewRGB32& frame){
    if (!frame){
        return false;
    }
    const ImageViewRGB32 corner = extract_box_reference(frame, MORE_ARROW);
    const int ground = middle_of(corner);
    const int white = middle_of(extract_box_reference(frame, BOX_WHITE));
    if (white < ground + 40){
        return false;
    }
    const int needed = ground + (white - ground) * 6 / 10;

    //  A white triangle that stands on its tip.
    const size_t width = corner.width();
    const size_t height = corner.height();
    std::vector<size_t> rows(height, 0);
    size_t left = width;
    size_t right = 0;
    size_t top = height;
    size_t bottom = 0;
    size_t all = 0;
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            if (darkest_channel(corner.pixel(x, y)) >= needed){
                rows[y]++;
                all++;
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    }
    if (all == 0){
        return false;
    }
    const double wide = (double)(right - left + 1) / (double)width;
    const double high = (double)(bottom - top + 1) / (double)height;
    if (wide < 0.45 || wide > 0.90 || high < 0.30 || high > 0.70){
        return false;
    }
    const double filled = (double)all / (double)((right - left + 1) * (bottom - top + 1));
    if (filled < 0.35 || filled > 0.75){
        return false;
    }
    size_t upper = 0;
    for (size_t y = top; y < top + (bottom - top + 1) / 2; y++){
        upper += rows[y];
    }
    return upper * 10 >= all * 6;
}


namespace{
//  (Each of the two readers knows the menu on capture cards where the other one
//  does not.)
bool is_battle_menu(const ImageViewRGB32& frame){
    using namespace NintendoSwitch::PokemonBDSP;
    return read_battle_menu_row(frame).has_value() || BattleMenuDetector(BattleType::TRAINER).detect(frame);
}
}

bool asks_nothing(const ImageViewRGB32& frame){
    using namespace NintendoSwitch::PokemonBDSP;
    if (!frame){
        return false;
    }
    //  What a battle does with a move is never one of the things that are not
    //  allowed. (Bag there opens the bag, which is another screen.)
    if (is_move_list(frame) || is_battle_menu(frame)){
        return true;
    }
    //  The main menu has a text box too. And no question has been seen with the
    //  arrow of "more" in its box, but nobody has seen all of them.
    if (!ShortDialogDetector().detect(frame) || !more_text_follows(frame) || MenuDetector().detect(frame)){
        return false;
    }
    DummyVideoOverlay no_overlay;
    return !SelectionArrowFinder(no_overlay, LIST_ARROW, COLOR_YELLOW).detect(frame);
}


double share_changed(const ImageViewRGB32& before, const ImageViewRGB32& after){
    if (!before || !after || before.width() != after.width() || before.height() != after.height()){
        return 1;
    }
    const size_t width = before.width();
    const size_t height = before.height();
    const size_t step = std::max<size_t>(width / 240, 1);
    size_t all = 0;
    size_t changed = 0;
    for (size_t y = step / 2; y < height; y += step){
        const bool middle_row = y * 100 > height * 36 && y * 100 < height * 66;
        for (size_t x = step / 2; x < width; x += step){
            if (middle_row && x * 100 > width * 43 && x * 100 < width * 57){
                continue;
            }
            all++;
            changed += std::abs(brightness(before.pixel(x, y)) - brightness(after.pixel(x, y))) > 20;
        }
    }
    return all == 0 ? 1 : (double)changed / (double)all;
}

std::optional<int> tiles_walked(const ImageViewRGB32& before, const ImageViewRGB32& after, int dx, int dy){
    using namespace NintendoSwitch::PokemonBDSP;
    //  The camera is not everywhere as far away.
    const double SIZES[][2] = {{102, 72.5}, {110, 74.5}, {117, 76}, {124, 77}};
    for (const double* size : SIZES){
        TileGrid grid;
        grid.tile_width = size[0];
        grid.tile_height = size[1];
        const std::optional<TileOffset> walked = measure_walk(before, after, grid);
        if (!walked){
            continue;
        }
        const int along = walked->dx * dx + walked->dy * dy;
        const int aside = dx != 0 ? walked->dy : walked->dx;
        if (along >= 0 && aside == 0){
            return along;
        }
    }
    return std::nullopt;
}


bool is_about_healing(const std::string& text){
    const std::string plain = RoutineHelp::plain_letters(text);
    for (const char* word : {"full health", "rest your", "restore"}){
        if (plain.find(word) != std::string::npos){
            return true;
        }
    }
    return false;
}

const std::vector<std::string>& balls(){
    static const std::vector<std::string> BALLS = {
        "poke-ball", "great-ball", "ultra-ball", "premier-ball", "quick-ball", "timer-ball", "dusk-ball",
        "net-ball", "nest-ball", "dive-ball", "repeat-ball", "heal-ball", "luxury-ball",
    };
    return BALLS;
}

}   //  namespace BrilliantDiamond


namespace{

using namespace NintendoSwitch;
using namespace NintendoSwitch::PokemonBDSP;
using namespace BrilliantDiamond;
using namespace RoutineHelp;
using Pokemon::CatchResult;
using std::chrono::seconds;
using std::chrono::minutes;

const GameId THIS_GAME = GameId::BRILLIANT_DIAMOND_SHINING_PEARL;

//  The text in the box of people, in the long one of a battle, and at the
//  bottom of the main menu; and where the answers to a question stand.
const ImageFloatBox PEOPLE_TEXT(0.215, 0.838, 0.575, 0.118);
const ImageFloatBox LONG_TEXT(0.078, 0.838, 0.860, 0.118);
const ImageFloatBox MENU_TEXT(0.200, 0.765, 0.585, 0.130);
const ImageFloatBox ANSWERS(0.500, 0.480, 0.420, 0.330);
//  Where "use the next Pokemon?" has its arrow, as the catching routine has it.
const ImageFloatBox FAINTED_ARROW(0.18, 0.64, 0.46, 0.30);

const char* const IN_A_BATTLE = "A battle is going on: fight, run_away or catch_pokemon.";


//
//  What is on the screen.
//

enum class Seen{
    NOTHING,        //  None of these: the open world, or a screen without a reader.
    BLACK,
    MOVES,
    BATTLE_MENU,
    BATTLE_TEXT,    //  The long text box of a battle.
    QUESTION,       //  A list with an arrow in it, such as Yes and No.
    TEXT,           //  The text box of people, and of the end of a battle.
    MENU,           //  The main menu.
    CHOOSE,         //  In a battle: the own Pokemon fainted, and its plate is gone.
    WORLD,          //  Only from wait_in_battle(): the player can walk.
};
bool is_battle(Seen seen){
    return seen == Seen::MOVES || seen == Seen::BATTLE_MENU || seen == Seen::BATTLE_TEXT;
}

//  The HP bar of the own Pokemon, through a whole battle.
struct OwnBar{
    //  For how many pictures it was empty, the last times it was seen.
    size_t empty = 0;
};

//  Stops at a screen that stays for a moment.
class ScreenWatcher : public VisualInferenceCallback{
public:
    //  "battle": null outside of one. "wanted": only these. Empty: any but
    //  NOTHING.
    ScreenWatcher(VideoOverlay& overlay, OwnBar* battle, std::vector<Seen> wanted, Milliseconds hold)
        : VisualInferenceCallback("AIPlays-ScreenWatcher")
        , m_battle(battle)
        , m_wanted(std::move(wanted))
        , m_hold(hold)
        , m_list(overlay, LIST_ARROW, COLOR_YELLOW)
        , m_fainted(overlay, FAINTED_ARROW, COLOR_YELLOW)
    {}

    Seen seen() const{ return m_seen; }

    virtual void make_overlays(VideoOverlaySet& items) const override{
        m_battle_text.make_overlays(items);
        m_text.make_overlays(items);
        m_list.make_overlays(items);
    }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        //  (One more picture can come in before the wait has ended. What
        //  stopped it stays the answer.)
        if (m_stopped){
            return true;
        }
        Seen now = look_at(frame);
        if (m_battle != nullptr){
            now = with_plates(frame, timestamp, now);
        }
        if (now != m_seen){
            m_seen = now;
            m_since = timestamp;
        }
        if (now == Seen::NOTHING ||
            (!m_wanted.empty() && std::find(m_wanted.begin(), m_wanted.end(), now) == m_wanted.end())
        ){
            return false;
        }
        m_stopped = timestamp - m_since >= m_hold;
        return m_stopped;
    }

private:
    Seen look_at(const ImageViewRGB32& frame){
        if (is_move_list(frame)){
            return Seen::MOVES;
        }
        if (is_battle_menu(frame)){
            return Seen::BATTLE_MENU;
        }
        if (m_black.detect(frame)){
            return Seen::BLACK;
        }
        if (m_menu.detect(frame)){
            return Seen::MENU;
        }
        const bool battle_text = m_battle_text.detect(frame);
        const bool text = !battle_text && m_text.detect(frame);
        //  (Outside of a battle something white in the world could look like
        //  an arrow. With a text box under it it is one.)
        if ((battle_text || text || m_battle != nullptr) && m_list.detect(frame)){
            return Seen::QUESTION;
        }
        if (battle_text){
            return Seen::BATTLE_TEXT;
        }
        if (text){
            return Seen::TEXT;
        }
        if (m_battle != nullptr && m_fainted.detect(frame)){
            return Seen::QUESTION;
        }
        return Seen::NOTHING;
    }
    //  Follows the plates with the HP bars.
    Seen with_plates(const ImageViewRGB32& frame, WallClock timestamp, Seen now){
        const BattleHud hud = read_battle_hud(frame);
        if (hud.own || hud.opponent || now != Seen::NOTHING || m_plates == WallClock::min()){
            m_plates = timestamp;
        }
        if (hud.own){
            //  (A plate that slides in has no bar yet for a moment.)
            m_battle->empty = *hud.own < 0.006 ? m_battle->empty + 1 : 0;
        }
        const bool gone = now == Seen::NOTHING && timestamp - m_plates >= seconds(4);
        return gone && m_battle->empty >= 4 ? Seen::CHOOSE : now;
    }

    OwnBar* const m_battle;
    const std::vector<Seen> m_wanted;
    const Milliseconds m_hold;
    BlackScreenDetector m_black;
    MenuDetector m_menu;
    BattleDialogDetector m_battle_text;
    ShortDialogDetector m_text;
    SelectionArrowFinder m_list;
    SelectionArrowFinder m_fainted;
    WallClock m_plates = WallClock::min();
    Seen m_seen = Seen::NOTHING;
    WallClock m_since = WallClock::min();
    bool m_stopped = false;
};

//  Which screen comes up. NOTHING: none of them in that time.
Seen wait_for(
    RoutineTools& tools, Milliseconds limit, OwnBar* battle = nullptr,
    std::vector<Seen> wanted = {}, Milliseconds hold = 300ms
){
    tools.context.wait_for_all_requests();
    ScreenWatcher watcher(tools.stream.overlay(), battle, std::move(wanted), hold);
    const int ret = wait_until(tools.stream, tools.context, limit, {watcher});
    return ret == 0 ? watcher.seen() : Seen::NOTHING;
}

void press(RoutineTools& tools, Button button, Milliseconds after = 400ms){
    pbf_press_button(tools.context, button, 160ms, after);
    tools.context.wait_for_all_requests();
}


//  A text prints letter by letter. Waits until all of it is there: with the
//  arrow in its corner, or as soon as nothing in the box moves any more. What
//  comes in its place, if something does (the list of a question).
Seen let_it_print(RoutineTools& tools, Seen seen){
    const bool battle = seen == Seen::BATTLE_TEXT;
    //  (The texts of a battle go on by themselves, most of the time.)
    const Milliseconds still = battle ? 2500ms : 800ms;
    const ImageFloatBox& box = battle ? LONG_TEXT : PEOPLE_TEXT;
    const WallClock deadline = current_time() + seconds(10);
    ImageRGB32 last;
    WallClock since = current_time();
    while (current_time() < deadline){
        const Seen now = wait_for(tools, 250ms, nullptr, {}, 0ms);
        if (now != seen){
            return now;
        }
        const VideoSnapshot snapshot = tools.stream.video().snapshot();
        if (snapshot){
            if (!battle && more_text_follows(snapshot)){
                return seen;
            }
            const ImageViewRGB32 text = extract_box_reference(snapshot, box);
            if (share_changed(last, text) > 0.002){
                since = current_time();
                last = text.copy();
            }else if (current_time() - since >= still){
                return seen;
            }
        }
        tools.context.wait_for(100ms);
    }
    return seen;
}


//
//  Back to where the player walks.
//

bool close_main_menu(RoutineTools& tools){
    for (size_t c = 0; c < 4; c++){
        DetectorToFinder<MenuDetector> gone(
            "MenuGone", DetectorToFinder<MenuDetector>::FinderType::GONE, 300ms
        );
        press(tools, BUTTON_B, 0ms);
        if (wait_until(tools.stream, tools.context, seconds(2), {gone}) == 0){
            tools.context.wait_for(300ms);
            return true;
        }
    }
    return false;
}
bool open_main_menu(RoutineTools& tools){
    press(tools, BUTTON_X, 0ms);
    MenuWatcher menu;
    if (wait_until(tools.stream, tools.context, 2500ms, {menu}) != 0){
        return false;
    }
    tools.context.wait_for(400ms);
    return true;
}
//  The plates with the HP bars are on the screen.
bool battle_plates(RoutineTools& tools){
    const VideoSnapshot snapshot = tools.stream.video().snapshot();
    if (!snapshot){
        return false;
    }
    const BattleHud hud = read_battle_hud(snapshot);
    return hud.own || hud.opponent;
}
//  X opens the main menu only while the player can walk. (In a wild battle it
//  opens the list of balls, over the battle menu.)
bool can_walk(RoutineTools& tools){
    return !battle_plates(tools) && open_main_menu(tools) && close_main_menu(tools);
}

//  Empty: the player can walk. Else why not. "through": texts are skipped,
//  menus closed and questions declined, all with B.
std::string to_overworld(RoutineTools& tools, bool through){
    const WallClock deadline = current_time() + seconds(75);
    while (current_time() < deadline){
        const Seen seen = wait_for(tools, 700ms);
        switch (seen){
        case Seen::MOVES:
        case Seen::BATTLE_MENU:
        case Seen::BATTLE_TEXT:
            return IN_A_BATTLE;
        case Seen::MENU:
            if (close_main_menu(tools)){
                return "";
            }
            break;
        case Seen::QUESTION:
            if (!through){
                return "The game asks a question: answer that first (next_text reads it, close_menus declines it).";
            }
            press(tools, BUTTON_B, 700ms);
            break;
        case Seen::TEXT:
            if (!through){
                return "Somebody speaks: read that first (next_text).";
            }
            press(tools, BUTTON_B, 500ms);
            break;
        case Seen::BLACK:
            tools.context.wait_for(500ms);
            break;
        default:
            //  (X in the bag would sort it, so there B comes first.)
            if (through){
                press(tools, BUTTON_B, 900ms);
                press(tools, BUTTON_B, 900ms);
                //  (Out of the bag or the list of balls of a battle, its menu
                //  is there now, and X would open that list again.)
                if (wait_for(tools, 700ms) != Seen::NOTHING){
                    break;
                }
            }
            if (can_walk(tools)){
                return "";
            }
            if (!through){
                return "The player cannot walk now: a menu is open (close_menus), or a scene plays (next_text).";
            }
            break;
        }
    }
    return "After a minute of pressing B the player still cannot walk. Look at the screen.";
}

PlayResult close_menus(RoutineTools& tools){
    const std::string why = to_overworld(tools, true);
    return why.empty() ? says("Back in the world: the player can walk.") : refused(why);
}


//
//  Texts.
//

std::string read_question(RoutineTools& tools, PlayConsole& console, bool battle = false){
    const VideoSnapshot snapshot = tools.stream.video().snapshot();
    const bool long_box = snapshot && BattleDialogDetector().detect(snapshot);
    const std::string text = read_part(console, tools.stream, battle || long_box ? LONG_TEXT : PEOPLE_TEXT);
    const std::string answers = read_part(console, tools.stream, ANSWERS);
    return "\"" + text + "\"" + (answers.empty() ? std::string() : ", with these answers: \"" + answers + "\"");
}

//  Past a text that stands there whole. (B goes on like A does, and says no to
//  a question that comes up in that moment. It would also stop a Pokemon from
//  evolving, so there it is A, once the text does not go by itself.)
void past_text(RoutineTools& tools, const ImageFloatBox& box, const std::string& text){
    if (!is_about_evolving(text)){
        press(tools, BUTTON_B, 350ms);
        return;
    }
    const VideoSnapshot first = tools.stream.video().snapshot();
    const WallClock deadline = current_time() + seconds(12);
    while (first && current_time() < deadline){
        const VideoSnapshot snapshot = tools.stream.video().snapshot();
        if (!snapshot || share_changed(extract_box_reference(first, box), extract_box_reference(snapshot, box)) > 0.01){
            return;
        }
        if (more_text_follows(snapshot)){
            break;
        }
        tools.context.wait_for(300ms);
    }
    press(tools, BUTTON_A, 350ms);
}

PlayResult next_text(RoutineTools& tools, PlayConsole& console, int64_t most){
    std::vector<std::string> texts;
    const auto stopped = [&](const std::string& where){
        return says(
            (texts.empty()
                ? std::string("There was no text to go on from. ")
                : "Went past " + std::to_string(texts.size()) + (texts.size() == 1 ? " text:" : " texts:") + numbered(texts) + "\n") +
            where
        );
    };
    const WallClock deadline = current_time() + minutes(5);
    WallClock last_text = current_time();
    size_t same = 0;
    while (current_time() < deadline){
        const Seen seen = wait_for(tools, seconds(3));
        switch (seen){
        case Seen::MOVES:
        case Seen::BATTLE_MENU:
            return stopped("Now a battle: fight, run_away or catch_pokemon.");
        case Seen::MENU:
            return stopped("The main menu is open: close_menus closes it.");
        case Seen::QUESTION:
            tools.context.wait_for(500ms);
            return stopped(
                "Now a question, which was not answered: " + read_question(tools, console) +
                ". Answer it with UP, DOWN and A (B declines)."
            );
        case Seen::TEXT:
        case Seen::BATTLE_TEXT:
            break;
        case Seen::BLACK:
            tools.context.wait_for(300ms);
            continue;
        default:
            if (can_walk(tools)){
                return stopped("Nobody speaks any more: the player can walk.");
            }
            if (current_time() - last_text > seconds(25)){
                return stopped(
                    "No text came for 25 seconds, and the player cannot walk: a scene is playing (wait, then next_text), or "
                    "this is another screen (look)."
                );
            }
            continue;
        }

        last_text = current_time();
        if (let_it_print(tools, seen) != seen){
            continue;
        }
        const ImageFloatBox& box = seen == Seen::TEXT ? PEOPLE_TEXT : LONG_TEXT;
        const std::string text = read_part(console, tools.stream, box);
        if (!texts.empty() && text == texts.back()){
            //  The press did not come through, or it takes a moment.
            same++;
            if (same >= 5){
                return stopped("This text stays, whatever is pressed. Look at the screen.");
            }
        }else{
            if ((int64_t)texts.size() >= most){
                return stopped("The next text is on the screen now, not yet gone past: \"" + text + "\".");
            }
            same = 0;
            texts.push_back(text);
        }
        past_text(tools, box, text);
    }
    return stopped("That took 5 minutes: next_text goes on from here.");
}


//
//  Battles.
//

const char* const NO_BATTLE =
    "There is no battle menu on the screen, and none came in 20 seconds. Nothing was done.";
const char* const SPEAKS_FIRST =
    "Somebody speaks, or the game asks something: next_text first, it stops at the battle menu. Nothing was done.";
const char* const ASKS_FIRST =
    "The game asks something: look, and answer it with UP, DOWN and A (B declines). Then go on with the battle. Nothing was done.";
const char* const MANY_TEXTS =
    "One text after the other came, and no battle menu: next_text reads them, and stops when the battle goes on.";
const char* const FAINTED =
    "Your Pokemon fainted, and the game asks for the next one: pick it with UP, DOWN and A, then go on with the battle.";

const char* const CAN_WALK = "The player can walk.";

//  Waits up to 20 seconds for the battle menu, or for the list of moves with
//  "moves" (else B closes it). Empty: it is there. Else why there is no battle
//  to play.
std::string find_battle(RoutineTools& tools, OwnBar& bar, bool moves){
    const WallClock deadline = current_time() + seconds(20);
    while (current_time() < deadline){
        const Seen seen = wait_for(tools, seconds(5), &bar);
        switch (seen){
        case Seen::BATTLE_MENU:
            return "";
        case Seen::MOVES:
            if (moves){
                return "";
            }
            press(tools, BUTTON_B, 800ms);
            break;
        case Seen::QUESTION:
            //  (In a battle it can stand there without a text box.)
            if (wait_for(tools, 1500ms, &bar, {Seen::QUESTION}, 800ms) == Seen::QUESTION){
                return ASKS_FIRST;
            }
            break;
        case Seen::TEXT:
            if (let_it_print(tools, seen) == seen){
                return SPEAKS_FIRST;
            }
            break;
        case Seen::BATTLE_TEXT:
            //  ("A wild Bidoof appeared!" goes by itself.)
            if (let_it_print(tools, seen) == seen){
                press(tools, BUTTON_B, 350ms);
            }
            break;
        case Seen::MENU:
            return NO_BATTLE;
        case Seen::CHOOSE:
            return std::string(FAINTED) + " Nothing was done.";
        default:
            tools.context.wait_for(200ms);
            break;
        }
    }
    return NO_BATTLE;
}

void move_down(RoutineTools& tools, int rows){
    for (; rows > 0; rows--){
        pbf_press_dpad(tools.context, DPAD_DOWN, 80ms, 250ms);
    }
    for (; rows < 0; rows++){
        pbf_press_dpad(tools.context, DPAD_UP, 80ms, 250ms);
    }
    tools.context.wait_for_all_requests();
    tools.context.wait_for(200ms);
}
//  Puts the cursor on "row" and looks whether it is there: a press can get lost.
bool cursor_to(RoutineTools& tools, int row, std::optional<int> (*read)(const ImageViewRGB32&)){
    size_t unread = 0;
    for (size_t c = 0; c < 4;){
        const VideoSnapshot snapshot = tools.stream.video().snapshot();
        const std::optional<int> now = snapshot ? read(snapshot) : std::nullopt;
        if (!now){
            unread++;
            if (unread == 5){
                return false;
            }
            tools.context.wait_for(200ms);
            continue;
        }
        if (*now == row){
            return true;
        }
        move_down(tools, row - *now);
        c++;
    }
    return false;
}

//  The screen is black. Nothing: the battle goes on after it. Else what comes
//  now.
std::optional<std::string> after_black(RoutineTools& tools, OwnBar& bar){
    const WallClock deadline = current_time() + seconds(20);
    while (current_time() < deadline && wait_for(tools, 500ms, nullptr, {Seen::BLACK}, 0ms) == Seen::BLACK){
        tools.context.wait_for(200ms);
    }
    for (size_t c = 0; c < 2; c++){
        const Seen seen = wait_for(tools, 2500ms, &bar);
        if (is_battle(seen)){
            return std::nullopt;
        }
        if (seen == Seen::TEXT){
            return "Somebody speaks now, or the game tells something: next_text.";
        }
        if (seen == Seen::QUESTION){
            return "The game asks something now: next_text reads it.";
        }
        if (battle_plates(tools)){
            return std::nullopt;
        }
        if (can_walk(tools)){
            return CAN_WALK;
        }
    }
    return "A scene may be playing: next_text waits for what is said in it.";
}
//  What to say of a battle that ended in a black screen. With no HP left on the
//  own side it was not won, nor did anybody run away.
std::string how_it_ended(const OwnBar& bar, const std::string& if_well){
    return bar.empty >= 4
        ? "The screen went black after your Pokemon fainted: the battle is lost, or the game asks for the next one (pick it with "
            "UP, DOWN and A, then go on with the battle). "
        : if_well;
}


//  Which screen of a battle comes next. The black screen at its end can be too
//  short to be seen: with nothing of a battle left, X tells whether it is over.
Seen wait_in_battle(RoutineTools& tools, OwnBar& bar){
    for (size_t c = 0; c < 4; c++){
        const Seen seen = wait_for(tools, seconds(8), &bar);
        if (seen != Seen::NOTHING){
            return seen;
        }
        if (battle_plates(tools)){
            continue;
        }
        if (can_walk(tools)){
            return Seen::WORLD;
        }
        //  (X opens the list of balls when the battle menu comes just then.)
        press(tools, BUTTON_B, 300ms);
    }
    return Seen::NOTHING;
}


//
//  A fight, with the moves of the AI.
//

class ListOfMoves : public StaticScreenDetector{
public:
    virtual void make_overlays(VideoOverlaySet& items) const override{ add_move_list_overlays(items, COLOR_BLUE); }
    virtual bool detect(const ImageViewRGB32& screen) override{ return is_move_list(screen); }
};

enum class MoveResult{
    USED,
    MISSING,        //  There is no move in that place.
    NO_PP,
    NOT_TAKEN,      //  The list stays open.
    LOST_TRACK,
};
//  The list of moves is open.
MoveResult use_move(RoutineTools& tools, int place){
    const VideoSnapshot snapshot = tools.stream.video().snapshot();
    if (!snapshot || !is_move_list(snapshot)){
        return MoveResult::LOST_TRACK;
    }
    const MoveList list = read_move_list(tools.stream.logger(), Language::None, snapshot);
    const MoveSlot& move = list.moves[(size_t)place];
    if (!move.present){
        return MoveResult::MISSING;
    }
    if (move.out_of_pp){
        return MoveResult::NO_PP;
    }
    if (!cursor_to(tools, place, &read_move_cursor)){
        return MoveResult::LOST_TRACK;
    }
    press(tools, BUTTON_A, 0ms);
    //  A move that starts closes the list at once.
    DetectorToFinder<ListOfMoves> closed(
        "MovesClosed", DetectorToFinder<ListOfMoves>::FinderType::GONE, 200ms
    );
    return wait_until(tools.stream, tools.context, seconds(2), {closed}) == 0
        ? MoveResult::USED
        : MoveResult::NOT_TAKEN;
}

PlayResult fight(RoutineTools& tools, PlayConsole& console, const std::vector<int>& moves){
    OwnBar bar;
    const std::string why = find_battle(tools, bar, true);
    if (!why.empty()){
        return refused(why);
    }
    Seen seen = wait_for(tools, seconds(5), &bar, {Seen::MOVES, Seen::BATTLE_MENU});
    const WallClock deadline = current_time() + minutes(13);
    size_t turns = 0;
    size_t not_opened = 0;
    size_t not_taken = 0;
    size_t texts = 0;
    const auto so_far = [&]{
        return " (" + std::to_string(turns) + (turns == 1 ? " move was" : " moves were") + " used.)";
    };
    while (current_time() < deadline && turns < 80){
        switch (seen){
        case Seen::BATTLE_MENU:
            texts = 0;
            if (!cursor_to(tools, 0, &read_battle_menu_row)){
                //  (The menu can slide away in that moment.)
                not_opened++;
            }else{
                press(tools, BUTTON_A, 0ms);
                seen = wait_for(tools, seconds(3), &bar, {Seen::MOVES, Seen::BATTLE_TEXT, Seen::QUESTION, Seen::BLACK});
                if (seen != Seen::NOTHING){
                    not_opened = 0;
                    continue;
                }
                not_opened++;
            }
            if (not_opened >= 4){
                return refused("The list of moves does not open. Look at the screen." + so_far());
            }
            break;

        case Seen::MOVES:{
            const int place = moves[std::min(turns, moves.size() - 1)];
            const std::string name = "Move " + std::to_string(place + 1);
            const std::string other = " Choose others, and call fight again." + so_far();
            switch (use_move(tools, place)){
            case MoveResult::USED:
                turns++;
                not_taken = 0;
                seen = wait_for(tools, 2500ms, &bar);
                if (seen != Seen::NOTHING){
                    continue;
                }
                //  In a double battle the game asks for the target, with the
                //  cursor on a foe. (Elsewhere this press does nothing.)
                press(tools, BUTTON_A, 300ms);
                break;
            case MoveResult::MISSING:
                return refused(name + " is an empty place in the list of this Pokemon." + other);
            case MoveResult::NO_PP:
                return refused(name + " has no PP left." + other);
            case MoveResult::NOT_TAKEN:
                not_taken++;
                if (not_taken == 2){
                    return refused("The game does not take " + name + " now (blocked for some turns?)." + other);
                }
                break;
            case MoveResult::LOST_TRACK:
                not_opened++;
                if (not_opened >= 4){
                    return refused("The cursor in the list of moves cannot be read. Look at the screen." + so_far());
                }
                break;
            }
            break;
        }
        case Seen::BATTLE_TEXT:
        case Seen::TEXT:{
            const Seen now = let_it_print(tools, seen);
            if (now != seen){
                seen = now;
                if (seen != Seen::NOTHING){
                    continue;
                }
                break;
            }
            texts++;
            if (texts > 40){
                return says(MANY_TEXTS + so_far());
            }
            const ImageFloatBox& box = seen == Seen::TEXT ? PEOPLE_TEXT : LONG_TEXT;
            const std::string text = read_part(console, tools.stream, box);
            if (is_about_evolving(text)){
                //  (That comes after a battle. wait_in_battle() presses B when
                //  nothing is seen for long, and that would stop it.)
                return says("The battle is over, and now: \"" + text + "\". next_text goes on without stopping that." + so_far());
            }
            past_text(tools, box, text);
            break;
        }
        case Seen::QUESTION:{
            tools.context.wait_for(500ms);
            const std::string question = read_question(tools, console, true);
            //  "Will you switch your Pokemon?", when a trainer sends the next one.
            if (question.find("switch") != std::string::npos){
                press(tools, BUTTON_B, 600ms);
                break;
            }
            return says(
                "The game asks something, which was not answered: " + question + ". Look, and answer it with UP, DOWN and A "
                "(B declines). next_text goes on after that: it stops when the battle goes on." + so_far()
            );
        }
        case Seen::BLACK:{
            const std::optional<std::string> after = after_black(tools, bar);
            if (after){
                return says(how_it_ended(bar, "The battle is over. ") + *after + so_far());
            }
            break;
        }
        case Seen::CHOOSE:
            return says(FAINTED + so_far());
        case Seen::MENU:
            close_main_menu(tools);
            [[fallthrough]];
        case Seen::WORLD:
            return says("The battle is over. " + std::string(CAN_WALK) + so_far());
        case Seen::NOTHING:
            break;
        }

        seen = wait_in_battle(tools, bar);
        if (seen == Seen::NOTHING){
            return refused(
                "The program lost track of the battle: no menu and no text for half a minute. Look at the screen: did your Pokemon "
                "faint?" + so_far()
            );
        }
    }
    return says("The battle still goes on: fight again takes it further." + so_far());
}


//
//  Out of a battle.
//

PlayResult run_away(RoutineTools& tools, PlayConsole& console){
    OwnBar bar;
    const std::string why = find_battle(tools, bar, false);
    if (!why.empty()){
        return refused(why);
    }
    const WallClock deadline = current_time() + minutes(3);
    size_t tries = 0;
    size_t unread = 0;
    Seen seen = Seen::BATTLE_MENU;
    while (current_time() < deadline){
        //  (Only once the battle menu is back: the last try can have worked.)
        if ((seen == Seen::BATTLE_MENU || seen == Seen::MOVES) && (tries >= 8 || unread >= 4)){
            break;
        }
        switch (seen){
        case Seen::BATTLE_MENU:
            if (!cursor_to(tools, 3, &read_battle_menu_row)){
                unread++;
                break;
            }
            tries++;
            press(tools, BUTTON_A, 0ms);
            //  (Until the menu is gone, so that the next one counts.)
            wait_for(tools, seconds(2), &bar, {Seen::BATTLE_TEXT, Seen::TEXT, Seen::BLACK}, 100ms);
            break;
        case Seen::MOVES:
            unread++;
            press(tools, BUTTON_B, 800ms);
            break;
        case Seen::BATTLE_TEXT:
        case Seen::TEXT:{
            const Seen now = let_it_print(tools, seen);
            if (now == seen){
                press(tools, BUTTON_B, 350ms);
            }else if (now != Seen::NOTHING){
                seen = now;
                continue;
            }
            break;
        }
        case Seen::QUESTION:
            tools.context.wait_for(500ms);
            return says(
                "The game asks something, which was not answered: " + read_question(tools, console, true) + ". Look, and "
                "answer it with UP, DOWN and A."
            );
        case Seen::CHOOSE:
            return says(FAINTED);
        case Seen::BLACK:{
            const std::optional<std::string> after = after_black(tools, bar);
            if (after){
                return says(
                    how_it_ended(bar, "Ran away (" + std::to_string(tries) + (tries == 1 ? " try). " : " tries). ")) + *after
                );
            }
            break;
        }
        case Seen::MENU:
            close_main_menu(tools);
            [[fallthrough]];
        case Seen::WORLD:
            return says("Ran away. " + std::string(CAN_WALK));
        case Seen::NOTHING:
            return refused("The program lost track of the battle while it ran away. Look at the screen.");
        }
        seen = wait_in_battle(tools, bar);
    }
    if (tries == 0){
        return refused("The cursor of the battle menu cannot be read. Look at the screen, and press Run by hand.");
    }
    return refused(
        "It did not work in " + std::to_string(tries) + " tries: nobody can run from a trainer, and some wild Pokemon do not "
        "let go. The battle goes on."
    );
}


//
//  Catching.
//

//  Whether the picture of a new Pokemon was shown. (The detector itself stops
//  every wait from then on.)
class NewPokemonWatcher : public VisualInferenceCallback{
public:
    NewPokemonWatcher() : VisualInferenceCallback("AIPlays-NewPokemonWatcher") {}
    bool shown() const{ return m_detector.received(); }
    virtual void make_overlays(VideoOverlaySet& items) const override{ m_detector.make_overlays(items); }
    virtual bool process_frame(const ImageViewRGB32& frame, WallClock timestamp) override{
        m_detector.process_frame(frame, timestamp);
        return false;
    }

private:
    ReceivePokemonDetector m_detector;
};

//  A ball has worked, or the foe fainted: which of the two, and everything up
//  to where the player walks. (basic_catcher() presses B for that until the
//  black screen, and so says no to each new move without a word.)
PlayResult after_the_ball(RoutineTools& tools, PlayConsole& console, const std::string& thrown){
    OwnBar bar;
    NewPokemonWatcher received;
    const auto how = [&]{
        return (received.shown() ? "Caught it" : "It fainted, or was caught: look at the team") + thrown + ". ";
    };
    const WallClock deadline = current_time() + minutes(2);
    while (current_time() < deadline){
        ScreenWatcher watcher(
            tools.stream.overlay(), &bar, {Seen::QUESTION, Seen::BLACK, Seen::MENU, Seen::MOVES, Seen::BATTLE_MENU}, 300ms
        );
        tools.context.wait_for_all_requests();
        wait_until(tools.stream, tools.context, 1200ms, {watcher, received});
        switch (watcher.seen()){
        case Seen::MOVES:
        case Seen::BATTLE_MENU:
            return says("The battle goes on" + thrown + ". " + IN_A_BATTLE);
        case Seen::MENU:
            close_main_menu(tools);
            return says(how() + "The player can walk.");
        case Seen::BLACK:{
            const std::optional<std::string> after = after_black(tools, bar);
            if (after){
                //  (When one of the team evolves, the picture of the new
                //  Pokemon comes only after that.)
                const std::string end = received.shown()
                    ? "Caught it"
                    : *after == CAN_WALK ? "The battle is over without a catch: it fainted" : "The battle is over";
                return says(end + thrown + ". " + *after);
            }
            //  More text after the black screen: one of the team evolves, and
            //  B would stop that.
            return says(how() + "The game tells more now: next_text.");
        }
        case Seen::QUESTION:{
            tools.context.wait_for(500ms);
            const std::string question = read_question(tools, console);
            if (question.find("ickname") != std::string::npos){
                press(tools, BUTTON_B, 700ms);
                break;
            }
            return says(
                how() + "The game asks something, which was not answered: " + question + ". Look, and answer it with UP, "
                "DOWN and A (B declines), then next_text."
            );
        }
        default:
            press(tools, BUTTON_B, 300ms);
            break;
        }
    }
    return refused(how() + "But the end of the battle did not come in 2 minutes. Look at the screen.");
}

PlayResult catch_pokemon(RoutineTools& tools, PlayConsole& console, const std::string& ball, uint16_t most){
    OwnBar bar;
    const std::string why = find_battle(tools, bar, false);
    if (!why.empty()){
        return refused(why);
    }
    //  With the button of the balls (X): only a wild battle has it.
    BattleMenuWatcher wild(BattleType::STANDARD);
    if (wait_until(tools.stream, tools.context, seconds(3), {wild}) != 0){
        return refused(
            "No ball can be thrown here: the battle menu has no button for balls (X). It is a battle against a trainer, or a "
            "special one. Nothing was done."
        );
    }
    const CatchResults caught = throw_balls(tools.stream, tools.context, tools.language, ball, most);
    const std::string thrown =
        " (" + std::to_string(caught.balls_used) + (caught.balls_used == 1 ? " ball" : " balls") + " thrown)";
    switch (caught.result){
    case CatchResult::POKEMON_CAUGHT:
    case CatchResult::POKEMON_FAINTED:
        return after_the_ball(tools, console, thrown);
    case CatchResult::OWN_FAINTED:
        return refused("Your Pokemon fainted" + thrown + ". The game asks what to do next: read it.");
    case CatchResult::OUT_OF_BALLS:
        //  (The list of balls is still open.)
        press(tools, BUTTON_B, 800ms);
        return refused("There is no " + ball + " in the bag, or no more of them" + thrown + ". The battle goes on.");
    case CatchResult::BALL_LIMIT_REACHED:
        return refused("Not caught yet" + thrown + ". The battle goes on.");
    case CatchResult::CANNOT_THROW_BALL:
        return refused(
            "The game takes no ball now" + thrown + ": there are two foes, or it flies or dives. The battle goes on."
        );
    default:
        return refused("The catch took too long" + thrown + ". Look at the screen.");
    }
}


//
//  The main menu.
//

struct Entry{
    const char* name;
    MenuCursorPosition place;
    const char* now;
};
//  (Not the options, the gifts from the internet and the capsules; R in the
//  menu would save.)
const Entry ENTRIES[] = {
    {"pokemon", MenuCursorPosition::POKEMON, "The team is open: A on one of them opens its small menu, B goes back."},
    {"bag", MenuCursorPosition::BAG, "The bag is open: LEFT and RIGHT change the pocket, A on an item opens its small menu."},
    {"town-map", MenuCursorPosition::MAP,
        "The Town Map is open: move the cursor to a town. With Fly, A on a town the player has been to asks whether to go there."},
    {"pokedex", MenuCursorPosition::POKEDEX, "The Pokedex is open."},
    {"trainer-card", MenuCursorPosition::CARD, "The Trainer Card is open: money, badges, time."},
};
struct Pocket{
    const char* name;
    BagPocket pocket;
};
const Pocket POCKETS[] = {
    {"medicine", BagPocket::Medicine},
    {"balls", BagPocket::Balls},
    {"battle-items", BagPocket::BattleItems},
    {"berries", BagPocket::Berries},
    {"other-items", BagPocket::OtherItems},
    {"tms", BagPocket::TMs},
    {"treasures", BagPocket::Treasures},
    {"key-items", BagPocket::KeyItems},
};

//  Empty: the main menu is open. Else why not.
std::string to_main_menu(RoutineTools& tools){
    const Seen seen = wait_for(tools, 700ms);
    if (seen == Seen::MENU){
        return "";
    }
    if (is_battle(seen)){
        return IN_A_BATTLE;
    }
    if (seen == Seen::TEXT || seen == Seen::QUESTION){
        return "Somebody speaks, or asks something: next_text first.";
    }
    for (size_t c = 0; c < 2; c++){
        if (open_main_menu(tools)){
            return "";
        }
        press(tools, BUTTON_B, 900ms);
    }
    return "X does not open the main menu: the player cannot walk now. close_menus or next_text first.";
}

PlayResult open_menu_at(RoutineTools& tools, const Entry& entry, const Pocket* pocket){
    const std::string why = to_main_menu(tools);
    if (!why.empty()){
        return refused(why);
    }
    if (!move_menu_cursor_to(tools.stream, tools.context, entry.place)){
        return refused(
            "The cursor of the main menu did not come to \"" + std::string(entry.name) + "\": it is not in the menu yet, or the "
            "places in it were swapped. The menu is open: do it by hand."
        );
    }
    press(tools, BUTTON_A, 0ms);
    if (entry.place == MenuCursorPosition::MAP){
        MapWatcher map;
        if (wait_until(tools.stream, tools.context, seconds(8), {map}) != 0){
            return refused("A on the Town Map did not open it in 8 seconds. Look at the screen.");
        }
        return says(entry.now);
    }
    DetectorToFinder<MenuDetector> gone(
        "MenuGone", DetectorToFinder<MenuDetector>::FinderType::GONE, 500ms
    );
    if (wait_until(tools.stream, tools.context, seconds(5), {gone}) != 0){
        return refused("A did not open it: the main menu is still there. Look at the screen.");
    }
    tools.context.wait_for(1500ms);
    if (pocket != nullptr && !bag_navigate_to_pocket(tools.stream, tools.context, pocket->pocket)){
        return refused("The bag is open, but its pockets cannot be read. Go to the pocket by hand (LEFT and RIGHT).");
    }
    return says(pocket == nullptr ? std::string(entry.now) : std::string(entry.now) + " It is at the pocket " + pocket->name + ".");
}

PlayResult where_to_go(RoutineTools& tools, PlayConsole& console){
    const std::string why = to_main_menu(tools);
    if (!why.empty()){
        return refused(why);
    }
    const std::string text = read_part(console, tools.stream, MENU_TEXT);
    if (!close_main_menu(tools)){
        return refused("The main menu says: \"" + text + "\". But B does not close it. Look at the screen.");
    }
    if (text.empty()){
        return refused("The text at the bottom of the main menu could not be read. Open it with X, and look.");
    }
    return says("The main menu says where the story goes on: \"" + text + "\". The menu is closed again.");
}


//
//  Walking.
//

struct Direction{
    const char* name;
    int dx;
    int dy;
    DpadPosition dpad;
};
const Direction DIRECTIONS[] = {
    {"up", 0, -1, DPAD_UP},
    {"down", 0, 1, DPAD_DOWN},
    {"left", -1, 0, DPAD_LEFT},
    {"right", 1, 0, DPAD_RIGHT},
};

//  Walks until something of "stop_at" comes, and says what.
Seen walk_until(
    RoutineTools& tools, const std::vector<Seen>& stop_at,
    std::function<void(ProControllerContext&)> steps
){
    ScreenWatcher watcher(tools.stream.overlay(), nullptr, stop_at, 100ms);
    const int ret = run_until<ProControllerContext>(tools.stream, tools.context, std::move(steps), {watcher});
    return ret == 0 ? watcher.seen() : Seen::NOTHING;
}
//  Until the new place shows. False: it stays black. (Not wait_until_shown():
//  it has to see the black itself first, and a short one can be over by now.)
bool past_black(RoutineTools& tools){
    DetectorToFinder<BlackScreenDetector> shown(
        "BlackGone", DetectorToFinder<BlackScreenDetector>::FinderType::GONE, 100ms
    );
    if (wait_until(tools.stream, tools.context, seconds(15), {shown}) != 0){
        return false;
    }
    tools.context.wait_for(800ms);
    return true;
}

PlayResult walk(RoutineTools& tools, const Direction& direction, int tiles){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    const std::vector<Seen> STOP_AT = {
        Seen::BLACK, Seen::BATTLE_TEXT, Seen::BATTLE_MENU, Seen::MOVES, Seen::TEXT, Seen::QUESTION,
    };
    //  Three tiles at a time, with a look at how far that was.
    const int AT_ONCE = 3;
    int walked = 0;
    bool sure = true;
    size_t stuck = 0;
    std::string ended;
    //  (On foot without the Running Shoes a step gets less far.)
    for (int step = 0; walked < tiles && step < tiles + 6; step++){
        const int now = std::min(AT_ONCE, tiles - walked);
        const VideoSnapshot before = tools.stream.video().snapshot();
        Seen seen = walk_until(tools, STOP_AT, [&](ProControllerContext& context){
            //  The times of the Poke Radar program. The D-pad keeps the player
            //  on the tiles, and B runs.
            const Milliseconds time = 110ms + now * (direction.dx != 0 ? 130ms : 135ms);
            ssf_press_button(context, BUTTON_B, 0ms, time, 0ms);
            pbf_press_dpad(context, direction.dpad, time, 550ms);
        });
        const VideoSnapshot after = tools.stream.video().snapshot();
        if (!before || !after){
            return refused("There is no picture from the console, so nobody can tell how far the player walked.");
        }
        int came = 0;
        if (seen == Seen::NOTHING){
            const std::optional<int> measured = tiles_walked(before, after, direction.dx, direction.dy);
            const bool clear = measured.has_value();
            sure &= clear;
            came = measured ? *measured : share_changed(before, after) < 0.03 ? 0 : now;
            if (!clear && walked + came >= tiles){
                //  (A battle can begin on the last tile, and takes a moment.)
                seen = wait_for(tools, seconds(3), nullptr, STOP_AT, 100ms);
            }
        }
        if (seen == Seen::BLACK){
            if (!past_black(tools)){
                return refused("The screen went black while the player walked, and stays black. Look at it.");
            }
            //  Into a battle, or through a door.
            seen = wait_for(tools, seconds(3), nullptr, STOP_AT, 100ms);
            if (seen == Seen::NOTHING || seen == Seen::BLACK){
                ended = "The screen went dark for a moment: the player went through a door, or to another place. Look.";
                break;
            }
        }
        if (is_battle(seen)){
            ended = std::string("A battle began. ") + IN_A_BATTLE;
            break;
        }
        if (seen == Seen::TEXT || seen == Seen::QUESTION){
            ended = "Somebody speaks: next_text reads it.";
            break;
        }
        if (came == 0){
            stuck++;
            if (stuck == 2){
                ended =
                    "Then the picture no longer moved: something is in the way (or the ground looks the same everywhere). "
                    "Look, and go around it.";
                break;
            }
        }else{
            stuck = 0;
            walked += came;
        }
    }
    const std::string distance = (sure ? "" : "about ") + std::to_string(walked) + (walked == 1 ? " tile " : " tiles ") + direction.name;
    return says("Walked " + distance + "." + (ended.empty() ? std::string() : " " + ended));
}


//
//  The nurse.
//

PlayResult heal_at_pokemon_center(RoutineTools& tools, PlayConsole& console){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    //  Through the door, if the player still stands before it, and straight up
    //  to the counter.
    const std::vector<Seen> STOP_AT = {
        Seen::BLACK, Seen::BATTLE_TEXT, Seen::BATTLE_MENU, Seen::MOVES, Seen::TEXT, Seen::QUESTION,
    };
    const auto up = [&](Milliseconds time){
        return walk_until(tools, STOP_AT, [time](ProControllerContext& context){
            pbf_move_left_joystick(context, {0, +1}, time, 300ms);
        });
    };
    Seen seen = up(4000ms);
    if (seen == Seen::BLACK){
        if (!past_black(tools)){
            return refused("The screen went black at the door, and stays black. Look at it.");
        }
        seen = up(4000ms);
        if (seen == Seen::BLACK){
            past_black(tools);
            return refused("Straight up from the door there is another door, so this is no Pokemon Center. Look where the player is.");
        }
    }
    if (is_battle(seen)){
        return refused(std::string("A battle began on the way. ") + IN_A_BATTLE);
    }

    const char* const NOBODY =
        "Nobody answered at the end of the way up. The nurse stands behind the counter, straight up from the door of a "
        "Pokemon Center: stand in front of that door (outside), or below the nurse, and try again.";
    for (size_t c = 0; seen == Seen::NOTHING; c++){
        if (c == 2){
            return refused(NOBODY);
        }
        press(tools, BUTTON_A, 0ms);
        seen = wait_for(tools, seconds(3), nullptr, {Seen::TEXT, Seen::QUESTION});
    }

    std::vector<std::string> texts;
    bool said_yes = false;
    const auto told = [&](const std::string& end){
        return end + (texts.empty() ? std::string() : " This is what was said:" + numbered(texts));
    };
    const WallClock deadline = current_time() + seconds(100);
    WallClock last_text = current_time();
    while (current_time() < deadline){
        if (seen == Seen::QUESTION){
            tools.context.wait_for(500ms);
            const std::string question = read_question(tools, console);
            if (said_yes){
                return says(told("The nurse was told yes. Now there is another question, which was not answered: " + question + "."));
            }
            //  A yes to somebody else could be a trade, or more.
            std::string no = game_rule_refusal(THIS_GAME, GameRules::all(THIS_GAME), question);
            if (no.empty() && console.checks_button("A")){
                no = console.why_not("A");
            }
            if (!no.empty()){
                press(tools, BUTTON_B, 500ms);
                return refused(told("This is not the nurse's question, so it was declined: " + question + "."));
            }
            texts.push_back(question);
            press(tools, BUTTON_A, 500ms);
            said_yes = true;
            last_text = current_time();
        }else if (seen == Seen::TEXT){
            last_text = current_time();
            if (let_it_print(tools, seen) == seen){
                const std::string text = read_part(console, tools.stream, PEOPLE_TEXT);
                if (texts.empty() || texts.back() != text){
                    texts.push_back(text);
                }
                press(tools, BUTTON_B, 350ms);
            }
        }else if (is_battle(seen)){
            return refused(told(std::string("That was somebody who wants to battle. ") + IN_A_BATTLE));
        }else if (can_walk(tools)){
            if (!said_yes){
                return refused(told("Somebody spoke, but did not ask whether to heal the team: look whether this was the nurse."));
            }
            //  (A yes can also have gone to somebody else.)
            return std::any_of(texts.begin(), texts.end(), is_about_healing)
                ? says(told("The nurse healed the team, and the player can walk again (down is the way out)."))
                : says(told("The answer was yes, and the player can walk again. Look at the texts whether this was the nurse, and at the team."));
        }else if (current_time() - last_text > seconds(30)){
            break;
        }
        seen = wait_for(tools, seconds(3));
    }
    return refused(told("The talk with the nurse did not come to its end. Look at the screen (next_text goes on from here)."));
}


//
//  The expert.
//

const Direction* direction_of(const std::string& name){
    for (const Direction& direction : DIRECTIONS){
        if (name == direction.name){
            return &direction;
        }
    }
    return nullptr;
}
const Entry* entry_of(const std::string& name){
    for (const Entry& entry : ENTRIES){
        if (name == entry.name){
            return &entry;
        }
    }
    return nullptr;
}
const Pocket* pocket_of(const std::string& name){
    for (const Pocket& pocket : POCKETS){
        if (name == pocket.name){
            return &pocket;
        }
    }
    return nullptr;
}

class BrilliantDiamondExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Brilliant Diamond and Shining Pearl (the routines of its programs)";
    }

    virtual std::string instructions() const override{
        return
            "- Prefer the tools of this game to pressing buttons yourself: fight, run_away, catch_pokemon, next_text, "
            "close_menus, where_to_go, open_menu, heal_at_pokemon_center and walk watch the screen, and one call does what "
            "takes you many. They say where they stopped. They can fail: then look, and do it by hand.\n"
            "- Lost? where_to_go reads the line at the bottom of the main menu (X), which says where the story goes on. PLUS in "
            "that menu opens the Town Map. R there saves: not your job.\n"
            "- Walking: the world is made of tiles seen from above. The D-pad goes tile by tile (hold B to run), the left stick "
            "goes freely and runs once the player has the Running Shoes. A talks, reads signs and picks things up: stand right "
            "in front, facing it. Trainers battle whoever crosses their view. Ledges are jumped down only.\n"
            "- R in the world changes the Poketch: hidden, small in the corner, large. Y there is for playing with others: leave it.\n"
            "- PLUS uses the registered item, or opens a wheel of them: push the right stick toward one. Register the Bicycle "
            "(bag, key items) for long ways; it does not go into buildings.\n"
            "- Hidden moves: no Pokemon has to learn them, a wild one comes to help. Each needs its gym badge AND to be given: "
            "Rock Smash (badge 1), Cut (2), Fly (3), Defog (4), Surf (5), Strength (6), Rock Climb (7), Waterfall (8). Press A in "
            "front of the cracked rock, small tree, water, boulder or wall, and say yes; Defog is used from the Hidden Moves "
            "app of the Poketch. Fly: open_menu town-map, A on a town the player has been to, and A again.\n"
            "- Battles: fight uses your moves turn by turn; look at the moves and the foe first. The list of moves says how well each "
            "works on a foe already known. X in the battle menu shows the balls, against wild Pokemon only. After a foe "
            "faints a trainer's next Pokemon comes, and the game offers to switch (fight says no). The whole team gets "
            "experience. Be a few levels above a gym leader, with moves that work well on the type of the gym. Pokemon caught by the "
            "player obey at any level.\n"
            "- A new move, when four are known: the game asks which to forget. Decide with care, B declines. While a Pokemon "
            "evolves, press nothing: B stops it.\n"
            "- Catch some Pokemon of different types early: weaken one, then catch_pokemon. With a full team it goes to the "
            "Boxes: R in the team's screen opens them, once Jubilife City has given that.\n"
            "- Heal at each Pokemon Center (red roof): heal_at_pokemon_center goes in from in front of the door and talks to the "
            "nurse. On the way: open_menu bag, pocket medicine, A on a Potion, Use. When the whole team faints, the player is back at the last Pokemon Center, with less money.\n"
            "- THE STORY, in order, with the levels of the foes (LV):\n"
            "- 1: Twinleaf Town, Lake Verity (first Pokemon), Sandgem Town, Jubilife City (three clowns: Poketch), Route 203, "
            "Oreburgh Gate. Fetch the leader from Oreburgh Mine. Oreburgh gym, Rock, LV 12-14.\n"
            "- 2: Back to Jubilife, Route 204, Floaroma Town; two grunts in Floaroma Meadow, their key opens Valley Windworks "
            "(Mars LV 14-16); Route 205, Eterna Forest. Eterna gym, Grass, LV 19-22.\n"
            "- 3: Cynthia gives Cut in Eterna City: into Team Galactic's building (Jupiter LV 18-20), then the shop gives the "
            "Bicycle. Route 206, Mt. Coronet, Hearthome City (its leader is away), Route 209 (Strength on top of the Lost Tower), "
            "Solaceon Town, Route 210 to the south, Route 215. Veilstone gym, Fighting, LV 27-30.\n"
            "- 4: Veilstone's Galactic Warehouse (Fly). Route 214, Valor Lakefront, Route 213. Great Marsh in "
            "Pastoria City (Defog). Pastoria gym, Water, LV 27-30.\n"
            "- 5: Follow the grunt from the Great Marsh to Valor Lakefront; Cynthia gives medicine for the Psyduck that "
            "block Route 210. Celestic Town: the ruins, then Surf. Hearthome gym, Ghost, LV 32-36.\n"
            "- 6: Jubilife, Route 218 with Surf, Canalave City. Canalave gym, Steel, LV 36-39.\n"
            "- 7: The library of Canalave; Lake Valor (Saturn LV 35-37), Lake Verity (Mars LV 37-39). From Celestic Town through "
            "Mt. Coronet (Strength, Defog) to Route 216 and 217 (Rock Climb, by the hiker's house). Snowpoint gym, Ice, LV 38-42.\n"
            "- 8: Lake Acuity. Galactic HQ in Veilstone: the grunt outside gives a key for the warehouse, where the "
            "key of the HQ lies (Cyrus LV 40-43, Saturn LV 38-40). From Route 207 up Mt. Coronet (Surf, Rock Climb) to Spear "
            "Pillar (Mars and Jupiter LV 41-46, Cyrus LV 45-48). Route 222, Sunyshore City: talk to the leader in the "
            "lighthouse. Sunyshore gym, Electric, LV 46-49.\n"
            "- 9: Jasmine on Sunyshore's beach gives Waterfall. Route 223, Victory Road, the rival. League: Bug LV 53-57, Ground "
            "55-59, Fire 57-61, Psychic 59-63, Cynthia 60-66, with no Pokemon Center in between: bring medicine.\n";
    }

    virtual std::vector<PlayTool> tools() const override{
        std::vector<PlayTool> tools;
        tools.push_back(tool_of(
            "fight",
            "Fights the battle on the screen to its end, turn after turn with the moves you give, against a wild Pokemon or a "
            "trainer. Look at the moves and the foe first, and choose moves that work well on it. Stops when the "
            "battle is over, a move has no PP left, your Pokemon faints, or the game asks something (a new move). In a "
            "double battle each move goes at the first foe. Can take many minutes.",
            R"("moves":{"type":"array","items":{"type":"integer","minimum":1,"maximum":4},"description":"The places of the )"
            R"(moves in the list, from the top: one for each turn. The last one is used from then on. [1] is the first move )"
            R"(all the time."})",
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
            "(without answering it), a battle, or when nobody speaks any more and the player can walk.",
            R"("max_texts":{"type":"integer","description":"Stop after this many: 1 to 40. 15 if left out."})"
        ));
        tools.push_back(tool_of(
            "close_menus",
            "Presses B until the player can walk again: closes menus and the map, skips texts, declines questions. Not while a "
            "Pokemon evolves (B stops that): next_text then.",
            ""
        ));
        tools.push_back(tool_of(
            "where_to_go",
            "Opens the main menu, reads the line that says where the story goes on, and closes the menu again.",
            ""
        ));
        std::vector<std::string> entries;
        for (const Entry& entry : ENTRIES){
            entries.push_back(entry.name);
        }
        std::vector<std::string> pockets;
        for (const Pocket& pocket : POCKETS){
            pockets.push_back(pocket.name);
        }
        tools.push_back(tool_of(
            "open_menu",
            "Opens one of the screens of the main menu, from the world: the team, the bag (at the pocket you want), the Town "
            "Map (also to Fly), the Pokedex or the Trainer Card. What you do there is by hand; close_menus goes back.",
            R"("entry":{"type":"string","enum":)" + json_names(entries) + R"(},)"
            R"("pocket":{"type":"string","enum":)" + json_names(pockets) + R"(,"description":"With bag only. The last one if left out."})",
            R"("entry")"
        ));
        tools.push_back(tool_of(
            "heal_at_pokemon_center",
            "Heals the team at the nurse. The player has to stand in front of the door of a Pokemon Center (outside, facing up), "
            "or inside right below the nurse: it walks straight up, talks to her and says yes.",
            ""
        ));
        tools.push_back(tool_of(
            "walk",
            "Runs so many tiles in one direction of the screen, on foot (not on the Bicycle), and looks how far the player "
            "came. Stops early when a battle begins, somebody speaks, a door leads to another place or something is "
            "in the way. It finds no way around anything.",
            R"("direction":{"type":"string","enum":["up","down","left","right"]},)"
            R"("tiles":{"type":"integer","description":"1 to 20."})",
            R"("direction","tiles")"
        ));
        return tools;
    }

    //  (There is no memory to say anything from. What the screen shows, the
    //  readers say: ClaudePlays_Sees.h.)
    virtual std::string sees() override{ return ""; }

    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override{
        const QJsonObject input = input_of(call);

        if (call.name == "fight"){
            std::vector<int> moves;
            for (const QJsonValue& move : input.value("moves").toArray()){
                const int place = move.toInt(0);
                if (place < 1 || place > 4){
                    return refused("The moves are the places 1 to 4 of the list of moves. Nothing was done.");
                }
                moves.push_back(place - 1);
            }
            if (moves.empty()){
                return refused("Say which moves to use: \"moves\":[1] is the first one all the time. Nothing was done.");
            }
            return console.run_routine(
                minutes(15), [moves, &console](RoutineTools& tools){ return fight(tools, console, moves); }
            );
        }
        if (call.name == "run_away"){
            return console.run_routine(minutes(4), [&console](RoutineTools& tools){ return run_away(tools, console); });
        }
        if (call.name == "catch_pokemon"){
            const std::string ball = text_of(input, "ball");
            if (std::find(balls().begin(), balls().end(), ball) == balls().end()){
                return refused("There is no such ball for this tool. Nothing was done.");
            }
            const uint16_t most = (uint16_t)number_of(input, "max_balls", 10, 1, 50);
            return console.run_routine(
                minutes(20), [ball, most, &console](RoutineTools& tools){ return catch_pokemon(tools, console, ball, most); }
            );
        }
        if (call.name == "next_text"){
            const int64_t most = number_of(input, "max_texts", 15, 1, 40);
            return console.run_routine(minutes(6), [most, &console](RoutineTools& tools){ return next_text(tools, console, most); });
        }
        if (call.name == "close_menus"){
            return console.run_routine(minutes(2), [](RoutineTools& tools){ return close_menus(tools); });
        }
        if (call.name == "where_to_go"){
            return console.run_routine(minutes(1), [&console](RoutineTools& tools){ return where_to_go(tools, console); });
        }
        if (call.name == "open_menu"){
            const Entry* const entry = entry_of(text_of(input, "entry"));
            if (entry == nullptr){
                return refused("There is no such entry for this tool: pokemon, bag, town-map, pokedex or trainer-card. Nothing was done.");
            }
            const std::string name = text_of(input, "pocket");
            const Pocket* const pocket = pocket_of(name);
            if (!name.empty() && (pocket == nullptr || entry->place != MenuCursorPosition::BAG)){
                return refused("There is no such pocket there. Nothing was done.");
            }
            return console.run_routine(
                minutes(2), [entry, pocket](RoutineTools& tools){ return open_menu_at(tools, *entry, pocket); }
            );
        }
        if (call.name == "heal_at_pokemon_center"){
            return console.run_routine(
                minutes(4), [&console](RoutineTools& tools){ return heal_at_pokemon_center(tools, console); }
            );
        }
        if (call.name == "walk"){
            const Direction* const direction = direction_of(text_of(input, "direction"));
            if (direction == nullptr){
                return refused("There is no such direction: up, down, left or right on the screen. Nothing was done.");
            }
            const int tiles = (int)number_of(input, "tiles", 0, 0, 20);
            if (tiles < 1){
                return refused("Say how many tiles, 1 to 20. Nothing was done.");
            }
            return console.run_routine(
                minutes(4), [direction, tiles](RoutineTools& tools){ return walk(tools, *direction, tiles); }
            );
        }
        return refused("There is no such tool.");
    }
};


}   //  namespace


std::unique_ptr<GameExpert> make_brilliant_diamond_expert(){
    return std::make_unique<BrilliantDiamondExpert>();
}


}
}
}
