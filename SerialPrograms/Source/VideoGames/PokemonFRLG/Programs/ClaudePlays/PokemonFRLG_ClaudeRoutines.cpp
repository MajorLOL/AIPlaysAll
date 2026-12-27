/*  Pokemon FRLG AI Plays: routines for HMs, Fly, elevators and boulders
 *
 *  AIPlaysAll's own (experimental: not tested on a console yet).
 *
 *  What the game says and when it waits for a button is from pret's
 *  pokefirered: field_move_scripts.inc (cut, rock smash, strength),
 *  surf.inc, party_menu.c, tm_case.c, pokemon_special_anim.c and the scripts
 *  of the four elevators.
 *
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedException.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Map/PokemonFRLG_MapDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMemberMenuReader.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_PartyMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_SummaryMovesReader.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_TeachScreenReader.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_GameNames.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryActions.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryTools.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_ClaudeElevator.h"
#include "PokemonFRLG_ClaudeRules.h"
#include "PokemonFRLG_ClaudeRoutines.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;


namespace{


//  The message box of the party menu (window 6 of
//  sSinglePartyMenuWindowTemplate: tiles (1,15) 28x4).
const ImageFloatBox PARTY_MESSAGE_BOX(0.040, 0.755, 0.920, 0.190);

const char* const NAME = "AI Plays";


struct FieldMove{
    const char* name;
    const char* badge;
    //  Words of which one is in the text of what it is used on, as
    //  rule_words() writes them (the name itself, in the game's language, is
    //  looked for as well).
    std::vector<const char*> words;
};
const std::vector<FieldMove>& moves(){
    static const std::vector<FieldMove> all{
        {"CUT",         "Cascade Badge (Misty)",    {" cut ", " this tree "}},
        {"FLY",         "Thunder Badge (Lt. Surge)", {}},
        {"SURF",        "Soul Badge (Koga)",        {" surf ", " deep blue "}},
        {"STRENGTH",    "Rainbow Badge (Erika)",    {" strength ", " big boulder "}},
        {"FLASH",       "Boulder Badge (Brock)",    {}},
        {"ROCK SMASH",  "Marsh Badge (Sabrina)",    {" rock smash ", " breakable ", " rugged "}},
        {"WATERFALL",   "Volcano Badge (Blaine)",   {" waterfall ", " wall of water "}},
    };
    return all;
}
const FieldMove* move_named(const std::string& name){
    for (const FieldMove& move : moves()){
        if (name == move.name){
            return &move;
        }
    }
    return nullptr;
}

//  "ROCK SMASH" -> "rock-smash"
std::string slug_of(const std::string& name){
    std::string slug;
    for (char ch : name){
        slug += ch == ' ' ? '-' : (char)std::tolower((unsigned char)ch);
    }
    return slug;
}
//  "rock-smash" -> "ROCK SMASH"
std::string name_of(const std::string& slug){
    std::string name;
    for (char ch : slug){
        name += ch == '-' ? ' ' : (char)std::toupper((unsigned char)ch);
    }
    return name;
}
//  Letters and digits only, upper case.
std::string plain(const std::string& text){
    std::string out;
    for (char ch : text){
        if (std::isalnum((unsigned char)ch)){
            out += (char)std::toupper((unsigned char)ch);
        }
    }
    return out;
}

//  Whether "text" (of the game) is about "move".
bool is_about(const FieldMove& move, const std::string& text, Language language){
    const std::string words = rule_words(text);
    for (const char* word : move.words){
        if (words.find(word) != std::string::npos){
            return true;
        }
    }
    const std::string name = game_name(language, GameNameKind::MOVE, move.name);
    return !name.empty() && words.find(rule_words(name)) != std::string::npos;
}

struct FlyPlace{
    const char* name;
    KantoFlyLocation location;
};
const std::vector<FlyPlace>& places(){
    static const std::vector<FlyPlace> all{
        {"Pallet Town",     KantoFlyLocation::pallettown},
        {"Viridian City",   KantoFlyLocation::viridiancity},
        {"Pewter City",     KantoFlyLocation::pewtercity},
        {"Route 4",         KantoFlyLocation::route4},
        {"Cerulean City",   KantoFlyLocation::ceruleancity},
        {"Vermilion City",  KantoFlyLocation::vermilioncity},
        {"Route 10",        KantoFlyLocation::route10},
        {"Lavender Town",   KantoFlyLocation::lavendertown},
        {"Celadon City",    KantoFlyLocation::celadoncity},
        {"Saffron City",    KantoFlyLocation::saffroncity},
        {"Fuchsia City",    KantoFlyLocation::fuschiacity},
        {"Cinnabar Island", KantoFlyLocation::cinnabarisland},
        {"Indigo Plateau",  KantoFlyLocation::indigoplateau},
    };
    return all;
}


ClaudeRoutineResult error(std::string text){
    ClaudeRoutineResult result;
    result.text = std::move(text);
    result.is_error = true;
    return result;
}
ClaudeRoutineResult done(std::string text){
    ClaudeRoutineResult result;
    result.text = std::move(text);
    result.worked = true;
    return result;
}

void press(ProControllerContext& context, Button button, Milliseconds after){
    pbf_press_button(context, button, 160ms, after);
}
void dpad(ProControllerContext& context, DpadPosition direction, Milliseconds after){
    pbf_press_dpad(context, direction, 160ms, after);
}
DpadPosition opposite(DpadPosition direction){
    switch (direction){
    case DPAD_UP:       return DPAD_DOWN;
    case DPAD_DOWN:     return DPAD_UP;
    case DPAD_LEFT:     return DPAD_RIGHT;
    case DPAD_RIGHT:    return DPAD_LEFT;
    default:            return DPAD_NONE;
    }
}
const char* word(DpadPosition direction){
    switch (direction){
    case DPAD_UP:       return "up";
    case DPAD_DOWN:     return "down";
    case DPAD_LEFT:     return "left";
    case DPAD_RIGHT:    return "right";
    default:            return "?";
    }
}
int letters(const std::string& text){
    return (int)std::count_if(text.begin(), text.end(), [](char ch){ return std::isalpha((unsigned char)ch) != 0; });
}
//  What the game said, page after page, without the same page twice.
void add_page(std::string& said, const std::string& page){
    if (letters(page) < 3 || said.find(page) != std::string::npos){
        return;
    }
    said += (said.empty() ? "" : " ") + page;
}
std::string as_said(const std::string& said){
    return said.empty() ? std::string("(nothing that could be read)") : "\"" + said + "\"";
}

//  Out of whatever menu is open.
void back_out(StoryRuntime& rt){
    pbf_mash_button(rt.context, BUTTON_B, 4000ms);
    rt.context.wait_for_all_requests();
    story_back_to_overworld(rt, NAME);
}


//  "1 tile right", "3 tiles up"
std::string tiles_words(int tiles, DpadPosition direction){
    return std::to_string(tiles) + (tiles == 1 ? " tile " : " tiles ") + word(direction);
}


//  What a press of the D-pad did, seen on a picture before and one after it.
//  (The game gives no other sign: with STRENGTH on, a tap that turns the
//  player pushes the boulder if the player faces it already, and on a free
//  tile it is a step.)
struct Seen{
    bool clear = false;     //  The two show the same place.
    int tiles = 0;          //  How far the player went (over a ledge: two).
    bool left = false;      //  The player did not move or turn, and what was in front is not there any more.
    bool came = false;      //  ... and something is on the tile behind that now.
    bool dark = false;      //  Nothing of that can be told: a cave without FLASH.
};

//  A cave without FLASH: a small round of light around the player (24 pixels to
//  each side), and nothing outside it. That round stays where it is on the
//  screen, so a picture of the next tile looks just like the one before.
bool is_dark(const AutoStoryScroll::Screen& screen){
    using namespace AutoStoryScroll;
    int outside = 0;
    int lit = 0;
    for (int y = 0; y < SCREEN_HEIGHT; y++){
        for (int x = 0; x < SCREEN_WIDTH; x++){
            if ((x - 120) * (x - 120) + (y - 80) * (y - 80) > 30 * 30){
                outside++;
                lit += screen.at(x, y) >= 48;
            }
        }
    }
    return lit * 50 < outside;
}

Seen see(StoryRuntime& rt, const AutoStoryScroll::Screen& before, DpadPosition direction){
    using namespace AutoStoryScroll;
    const int dx = direction == DPAD_LEFT ? -1 : (direction == DPAD_RIGHT ? 1 : 0);
    const int dy = direction == DPAD_UP ? -1 : (direction == DPAD_DOWN ? 1 : 0);
    Seen seen;
    for (int look = 0; look < 2 && !seen.clear; look++){
        if (look > 0){
            pbf_wait(rt.context, 500ms);
            rt.context.wait_for_all_requests();
        }
        Screen now;
        if (!story_take_picture(rt, now)){
            return seen;
        }
        if (is_dark(before) && is_dark(now)){
            rt.console.log(std::string(NAME) + ": " + word(direction) + ": too dark to see it.");
            seen.dark = true;
            return seen;
        }
        const TileOffset offset = tile_offset(before, now, 2);
        //  The mean difference in brightness on the "n"th tile from the player.
        //  The player's own is (112..127, 72..87).
        const auto change = [&](int n){
            double sum = 0;
            for (int y = 72 + n * dy * TILE_PIXELS; y < 72 + (n * dy + 1) * TILE_PIXELS; y++){
                for (int x = 112 + n * dx * TILE_PIXELS; x < 112 + (n * dx + 1) * TILE_PIXELS; x++){
                    sum += std::abs((int)before.at(x, y) - (int)now.at(x, y));
                }
            }
            return sum / (TILE_PIXELS * TILE_PIXELS);
        };
        const double CHANGED = 6;
        const double STILL = 3;
        seen.clear = offset.clear || offset.likely;
        seen.tiles = seen.clear ? std::abs(offset.x) + std::abs(offset.y) : 0;
        seen.left = seen.clear && seen.tiles == 0 && change(0) < CHANGED && change(1) >= CHANGED;
        seen.came = seen.left && change(2) >= CHANGED;
        rt.console.log(
            std::string(NAME) + ": " + word(direction) + ": " + offset.summary() + ", change " +
            std::to_string((int)change(0)) + ", " + std::to_string((int)change(1)) + ", " + std::to_string((int)change(2)) + "."
        );
        if (seen.left){
            //  Water changes by itself, every 16 frames (by 3 and more, worked
            //  out from the game's tiles); what a boulder left does not.
            pbf_wait(rt.context, 350ms);
            rt.context.wait_for_all_requests();
            const Screen first = now;
            if (!story_take_picture(rt, now)){
                return Seen();
            }
            double sum = 0;
            for (int y = 72 + dy * TILE_PIXELS; y < 72 + (dy + 1) * TILE_PIXELS; y++){
                for (int x = 112 + dx * TILE_PIXELS; x < 112 + (dx + 1) * TILE_PIXELS; x++){
                    sum += std::abs((int)first.at(x, y) - (int)now.at(x, y));
                }
            }
            if (sum / (TILE_PIXELS * TILE_PIXELS) >= STILL){
                rt.console.log(std::string(NAME) + ": what is there changes by itself, as water does.");
                seen.left = false;
                seen.came = false;
            }
        }
    }
    return seen;
}

//  Something may have come over the overworld ("surely": the screen went black,
//  or showed the text of a battle). A wild battle: it is fought, and how it
//  ended. Nothing: it was no battle (a door, a hole, a text, which is closed),
//  or nothing came.
std::optional<StoryBattleResult> battle_that_came(
    StoryRuntime& rt, bool surely, StoryBattleKind kind = StoryBattleKind::WILD
){
    if (!surely){
        BlackScreenWatcher black(COLOR_RED);
        AdvanceBattleDialogWatcher battle(COLOR_RED);
        rt.context.wait_for_all_requests();
        if (wait_until(rt.console, rt.context, 3000ms, { black, battle }) < 0){
            return std::nullopt;
        }
    }
    const StoryBattleResult result = story_battle(rt, kind, NAME, false);
    rt.facing = DPAD_NONE;
    return result == StoryBattleResult::NO_BATTLE ? std::nullopt : std::optional<StoryBattleResult>(result);
}

//  A text or a question is on the screen that no A asked for: a sign to the
//  north or the south opens as soon as the player faces it, a trainer who saw
//  the player talks, a REPEL wears off.
bool is_text_open(StoryRuntime& rt){
    rt.context.wait_for_all_requests();
    const VideoSnapshot screen = rt.console.video().snapshot();
    return screen && (SelectionDialogDetector(COLOR_RED).detect(screen) || WhiteDialogDetector(COLOR_RED).detect(screen));
}


//  A field move used on what is in front of the player.
enum class Asked{
    NO_TEXT,            //  Something is there, and it says nothing.
    FREE_TILE,          //  Nothing is there: the player walked onto that tile.
    PUSHED,             //  The tap that turns the player pushed the boulder.
    BATTLE,             //  A battle came before anything was asked.
    ELSEWHERE,          //  The picture is not known any more: a door, a hole, a scene.
    TEXT_ONLY,          //  A text, and no question: closed again.
    OTHER_QUESTION,     //  A question about something else: still open.
    REFUSED,            //  The rules do not allow a YES: still open.
    YES,                //  The question was answered YES.
};
struct Front{
    Asked asked = Asked::NO_TEXT;
    //  What the game said, or why there was no YES.
    std::string said;
    //  How far the player went on the way, and whether that could not be seen.
    int walked = 0;
    bool unsure = false;
    bool dark = false;
    //  PUSHED: into a hole.
    bool sank = false;
    std::optional<StoryBattleResult> battle;
};

//  A on what the player faces, and what comes.
enum class Came{
    NOTHING,
    TEXT,
    OTHER,      //  The screen went black, or the text of a battle.
};
Came press_a_and_look(StoryRuntime& rt){
    SelectionDialogWatcher question(COLOR_RED);
    WhiteDialogWatcher text_box(COLOR_RED);
    BlackScreenWatcher black(COLOR_RED);
    AdvanceBattleDialogWatcher battle(COLOR_RED);
    rt.context.wait_for_all_requests();
    const int ret = run_until<ProControllerContext>(
        rt.console, rt.context,
        [](ProControllerContext& context){
            pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
        },
        { question, text_box, black, battle }
    );
    return ret < 0 ? Came::NOTHING : ret < 2 ? Came::TEXT : Came::OTHER;
}

//  The text that came, up to its question, and YES to that.
Asked answer_in_front(
    StoryRuntime& rt, const ClaudeFieldState& state,
    const FieldMove& move, std::string& said
){
    ProControllerContext& context = rt.context;
    //  Page by page. B, and only on a page that shows the arrow for more: on
    //  the question B is a NO, and the question comes up by itself as soon as
    //  the last page is printed.
    std::string last;
    int same = 0;
    int gone = 0;
    const WallClock deadline = current_time() + 40s;
    while (current_time() < deadline){
        pbf_wait(context, 400ms);
        context.wait_for_all_requests();
        const VideoSnapshot screen = rt.console.video().snapshot();
        if (!screen){
            continue;
        }
        SelectionDialogDetector question(COLOR_RED);
        WhiteDialogDetector text_box(COLOR_RED);
        AdvanceWhiteDialogDetector more(COLOR_RED);
        if (question.detect(screen)){
            add_page(said, story_read_page(rt));
            rt.console.log(std::string(move.name) + ": the question " + as_said(said));
            if (!is_about(move, said, story_language())){
                return Asked::OTHER_QUESTION;
            }
            const std::string why = state.refusal ? state.refusal() : std::string();
            if (!why.empty()){
                said = why;
                return Asked::REFUSED;
            }
            press(context, BUTTON_A, 840ms);
            context.wait_for_all_requests();
            return Asked::YES;
        }
        if (!text_box.detect(screen)){
            if (++gone >= 4){
                return Asked::TEXT_ONLY;
            }
            continue;
        }
        gone = 0;
        const std::string page = story_read_page(rt);
        if (more.detect(screen)){
            add_page(said, page);
            press(context, BUTTON_B, 340ms);
            last.clear();
            same = 0;
            continue;
        }
        same = page == last ? same + 1 : 0;
        last = page;
        //  (A page with next to nothing on it may only have begun.)
        if (same >= (letters(page) >= 8 ? 3 : 8)){
            //  Printed to its end, and no question came.
            add_page(said, page);
            press(context, BUTTON_B, 840ms);
            context.wait_for_all_requests();
            return Asked::TEXT_ONLY;
        }
    }
    add_page(said, last);
    press(context, BUTTON_B, 840ms);
    context.wait_for_all_requests();
    return Asked::TEXT_ONLY;
}

Front ask_in_front(
    StoryRuntime& rt, const ClaudeFieldState& state,
    const FieldMove& move, DpadPosition direction
){
    const bool strength = std::string(move.name) == "STRENGTH";
    const bool waterfall = std::string(move.name) == "WATERFALL";
    const bool water = waterfall || std::string(move.name) == "SURF";
    Front front;
    //  A text is open already: read and closed, or left open where it asks
    //  something. "step": the tiles the player walked until it came.
    const auto text_came = [&](int step){
        if (!is_text_open(rt)){
            return false;
        }
        front.walked += step;
        front.asked = answer_in_front(rt, state, move, front.said);
        if (step > 0 && front.asked == Asked::TEXT_ONLY){
            //  A trainer has the battle after it.
            front.battle = battle_that_came(rt, false, StoryBattleKind::TRAINER);
            if (front.battle){
                front.asked = Asked::BATTLE;
            }
        }
        return true;
    };
    //  Something other than a text may have come ("surely": it has), or the
    //  picture is not known any more. True: that was it, and "front" says what.
    const auto something_else = [&](
        const AutoStoryScroll::Screen& before, bool picture, bool surely, int step, Seen& seen
    ){
        front.battle = battle_that_came(rt, surely);
        if (!front.battle && text_came(step)){
            return true;
        }
        seen = picture && front.battle != StoryBattleResult::LOST ? see(rt, before, direction) : Seen();
        front.walked += seen.tiles;
        if (front.battle){
            front.unsure = !seen.clear;
            front.asked = Asked::BATTLE;
            return true;
        }
        if (!seen.clear && (surely || !waterfall)){
            //  No second try: that would be one on another map.
            rt.facing = DPAD_NONE;
            front.asked = Asked::ELSEWHERE;
            return true;
        }
        if (seen.tiles > 0){
            front.asked = Asked::FREE_TILE;
            return true;
        }
        //  (Right below a waterfall most of the picture moves.)
        front.unsure = front.unsure || !seen.clear;
        return false;
    };
    //  A tap turns the player, and is missed now and then. So where nothing
    //  answers, once more: a tap toward something in the way does nothing if
    //  the player faces it already, and on a free tile it is a step, which is
    //  told, because the AI has to know where it stands. (The lowest tile of a
    //  waterfall is such a step, too: the current takes the player back, who
    //  faces down then. So one more try for that.) Not in the dark, where a
    //  step cannot be seen.
    for (int attempt = 0; attempt < (waterfall ? 3 : 2) && !front.dark; attempt++){
        AutoStoryScroll::Screen before;
        const bool picture = story_take_picture(rt, before);
        Seen seen;
        bool unclear = false;
        if (attempt > 0){
            rt.facing = DPAD_NONE;
        }
        if (rt.facing != direction){
            story_face(rt, direction);
            if (strength){
                //  A boulder that the tap pushed rolls for half a second, and
                //  only then falls into a hole.
                pbf_wait(rt.context, 900ms);
            }else if (waterfall){
                pbf_wait(rt.context, 600ms);
            }
            if (picture){
                seen = see(rt, before, direction);
            }
            const int step = seen.tiles;
            if (text_came(step)){
                return front;
            }
            if (seen.dark){
                front.dark = true;
                front.unsure = true;
            }else if (step > 0){
                //  A hole takes the player a moment later, and a trainer who
                //  saw the player comes over first.
                pbf_wait(rt.context, 1500ms);
                rt.context.wait_for_all_requests();
                seen = see(rt, before, direction);
                if (text_came(step)){
                    return front;
                }
                if (seen.tiles > 0){
                    front.walked += seen.tiles;
                    front.asked = Asked::FREE_TILE;
                    return front;
                }
                if (!seen.clear && something_else(before, picture, false, step, seen)){
                    return front;
                }
            }else if (!seen.clear && !water && something_else(before, picture, false, 0, seen)){
                //  (The game looks for a wild battle after a turn in place as
                //  well.)
                return front;
            }
            unclear = !seen.clear && !seen.dark;
        }
        const Came came = press_a_and_look(rt);
        if (came == Came::TEXT){
            front.asked = answer_in_front(rt, state, move, front.said);
            return front;
        }
        if ((came == Came::OTHER || unclear) && something_else(before, picture, came == Came::OTHER, 0, seen)){
            return front;
        }
        if (strength && seen.left){
            front.asked = Asked::PUSHED;
            front.sank = !seen.came;
            return front;
        }
    }
    front.asked = Asked::NO_TEXT;
    return front;
}

//  "STRENGTH made it possible to move boulders around.": it names the move,
//  and what the boulder says without the badge or the move does not.
bool says_strength_is_on(const std::string& said, Language language){
    const std::string words = rule_words(said);
    const std::string name = game_name(language, GameNameKind::MOVE, "STRENGTH");
    return words.find(" possible ") != std::string::npos ||
        (!name.empty() && words.find(rule_words(name)) != std::string::npos);
}


//  In the overworld: the party menu, and down the party until one has the
//  field move "slug" in its list. Found: that list is open, the cursor on the
//  move. Otherwise back in the overworld, and why.
bool open_field_move(StoryRuntime& rt, const std::string& slug, std::string& why){
    ConsoleHandle& console = rt.console;
    ProControllerContext& context = rt.context;
    open_party_menu_from_overworld(console, context, story_start_menu_kind(rt));
    pbf_wait(context, 800ms);
    context.wait_for_all_requests();
    const int count = (int)detect_last_occupied_party_slot(console) + 1;
    //  LEFT from any slot on the right goes to slot 1.
    dpad(context, DPAD_LEFT, 500ms);
    bool unread = false;
    for (int slot = 1; slot <= count; slot++){
        if (slot > 1){
            dpad(context, DPAD_DOWN, 340ms);
        }
        //  SUMMARY, the field moves, SWITCH, ITEM, CANCEL.
        press(context, BUTTON_A, 840ms);
        std::optional<PartyMemberMenu> menu;
        for (int look = 0; look < 3 && !(menu && menu->all_read()); look++){
            pbf_wait(context, 300ms);
            context.wait_for_all_requests();
            const VideoSnapshot screen = console.video().snapshot();
            if (screen){
                menu = read_party_member_menu(console.logger(), story_language(), screen);
            }
        }
        if (menu){
            if (const std::optional<size_t> row = menu->row_of(slug)){
                console.log(name_of(slug) + ": party slot " + std::to_string(slot) + ".");
                for (size_t i = 0; i < *row; i++){
                    dpad(context, DPAD_DOWN, 340ms);
                }
                context.wait_for_all_requests();
                return true;
            }
        }
        unread = unread || !menu || !menu->all_read();
        press(context, BUTTON_B, 840ms);
    }
    back_out(rt);
    why = "None of the " + std::to_string(count) + " Pokemon of the party shows " + name_of(slug) +
        " in its menu" + (unread ? " (not every menu could be read)." : ": nobody knows it.");
    return false;
}

//  A field move was picked in the party menu, and the menu stays: what it
//  says ("This can't be used until a new BADGE is obtained.").
bool still_in_party_menu(StoryRuntime& rt, std::string& said){
    rt.context.wait_for_all_requests();
    const VideoSnapshot screen = rt.console.video().snapshot();
    if (!screen){
        return false;
    }
    PartyMenuDetector party(COLOR_RED);
    const TeachScreen kind = read_teach_screen(screen);
    if (!party.detect(screen) &&
        kind != TeachScreen::PARTY_TEXT && kind != TeachScreen::PARTY_PROMPT && kind != TeachScreen::PARTY_YES_NO
    ){
        return false;
    }
    add_page(said, read_story_text(rt.console, PARTY_MESSAGE_BOX, false));
    return true;
}


ClaudeRoutineResult use_flash(StoryRuntime& rt, const FieldMove& move){
    std::string said;
    if (!open_field_move(rt, slug_of(move.name), said)){
        return error(said);
    }
    press(rt.context, BUTTON_A, 2840ms);
    if (still_in_party_menu(rt, said)){
        back_out(rt);
        return error("The game did not take FLASH: " + as_said(said) + ". It needs the " + move.badge + " and a dark cave.");
    }
    story_cutscene(rt, 2000ms, 30s, false, "FLASH");
    return done("Used FLASH: the cave is lit up.");
}


}


const std::vector<std::string>& claude_hm_moves(){
    static const std::vector<std::string> names = []{
        std::vector<std::string> list;
        for (const FieldMove& move : moves()){
            list.emplace_back(move.name);
        }
        return list;
    }();
    return names;
}
const std::vector<std::string>& claude_field_moves(){
    static const std::vector<std::string> names = []{
        std::vector<std::string> list;
        for (const FieldMove& move : moves()){
            if (std::string(move.name) != "FLY"){
                list.emplace_back(move.name);
            }
        }
        return list;
    }();
    return names;
}
const std::vector<std::string>& claude_fly_places(){
    static const std::vector<std::string> names = []{
        std::vector<std::string> list;
        for (const FlyPlace& place : places()){
            list.emplace_back(place.name);
        }
        return list;
    }();
    return names;
}



ClaudeRoutineResult claude_teach_hm(
    StoryRuntime& rt, ClaudeFieldState& state,
    const std::string& name, int party_slot, const std::string& forget
){
    ConsoleHandle& console = rt.console;
    ProControllerContext& context = rt.context;
    if (move_named(name) == nullptr){
        return error("There is no HM \"" + name + "\". Nothing was done.");
    }
    if (party_slot < 1 || party_slot > 6){
        return error("\"slot\" has to be 1 to 6. Nothing was done.");
    }
    if (state.keep_moves){
        return error("In this session no Pokemon learns a move: the team stays as it is. Nothing was done.");
    }
    const std::string wanted = plain(forget);
    if (move_named(forget) != nullptr || std::any_of(moves().begin(), moves().end(), [&](const FieldMove& move){
        return plain(move.name) == wanted;
    })){
        return error("The game does not let a Pokemon forget an HM move (" + forget + "). Nothing was done.");
    }

    switch (story_open_teach_menu(rt, name, party_slot)){
    case StoryTeachMenu::OPEN:
        break;
    case StoryTeachMenu::NO_TM_CASE:
        back_out(rt);
        return error("No TM CASE was found in the KEY ITEMS of the bag.");
    case StoryTeachMenu::NO_HM:
        back_out(rt);
        return error("The HM of " + name + " was not found in the TM CASE: the player does not have it yet, or it was not read.");
    case StoryTeachMenu::NO_PARTY_MENU:
        back_out(rt);
        return error("The party menu did not open from the TM CASE.");
    case StoryTeachMenu::NO_SUCH_SLOT:
        back_out(rt);
        return error("There is no Pokemon in party slot " + std::to_string(party_slot) + ". Nothing was taught.");
    }
    press(context, BUTTON_A, 840ms);

    const std::string who = "Party slot " + std::to_string(party_slot);
    std::string said;                       //  what the party menu said
    std::vector<std::string> known;         //  the four moves
    bool scene = false;
    bool giving_up = false;
    int picks = 0;
    int prompts = 0;
    int elsewhere = 0;
    bool closed = false;
    const WallClock deadline = current_time() + 120s;
    while (!closed && current_time() < deadline){
        pbf_wait(context, 300ms);
        context.wait_for_all_requests();
        const VideoSnapshot screen = console.video().snapshot();
        const TeachScreen kind = screen ? read_teach_screen(screen) : TeachScreen::OTHER;
        elsewhere = kind == TeachScreen::OTHER ? elsewhere + 1 : 0;
        switch (kind){
        case TeachScreen::TM_CASE:
        case TeachScreen::ITEM_MENU:
        case TeachScreen::BAG:
            //  Back where it came from.
            closed = true;
            break;
        case TeachScreen::PARTY_PROMPT:
            //  "Teach which POKEMON?": still, or the press was missed.
            if (++prompts % 8 == 0){
                press(context, BUTTON_A, 840ms);
            }
            if (prompts > 24){
                closed = true;
            }
            break;
        case TeachScreen::PARTY_TEXT:
            pbf_wait(context, 1000ms);
            context.wait_for_all_requests();
            add_page(said, read_story_text(console, PARTY_MESSAGE_BOX, false));
            press(context, BUTTON_A, 640ms);
            break;
        case TeachScreen::PARTY_YES_NO:
            //  "Should a move be deleted and replaced with X?", or after a B on
            //  the four moves "Stop trying to teach X?": YES to either. (The
            //  cursor is on YES when it opens.)
            pbf_wait(context, 300ms);
            press(context, BUTTON_A, 840ms);
            break;
        case TeachScreen::KNOWN_MOVES:{
            //  (It slides in.)
            pbf_wait(context, 700ms);
            context.wait_for_all_requests();
            const VideoSnapshot page = console.video().snapshot();
            if (!page){
                break;
            }
            int row = -1;
            known.clear();
            for (size_t i = 0; i < 4; i++){
                const std::string slug = read_summary_move_name(console.logger(), story_language(), page, i);
                known.push_back(slug.empty() ? "?" : name_of(slug));
                if (!wanted.empty() && (plain(known.back()) == wanted || std::to_string(i + 1) == wanted)){
                    row = (int)i;
                }
            }
            if (row >= 0 && move_named(known[(size_t)row]) != nullptr){
                row = -1;       //  An HM: it cannot be forgotten.
            }
            if (row < 0 || picks >= 2){
                giving_up = true;
                press(context, BUTTON_B, 1840ms);
                break;
            }
            //  The red box to it.
            bool there = false;
            for (int i = 0; i < 10 && !there; i++){
                context.wait_for_all_requests();
                const VideoSnapshot now = console.video().snapshot();
                const std::optional<size_t> cursor = now ? read_summary_move_cursor(now) : std::nullopt;
                there = cursor && *cursor == (size_t)row;
                if (!there){
                    dpad(context, DPAD_DOWN, 440ms);
                }
            }
            if (!there){
                giving_up = true;
                press(context, BUTTON_B, 1840ms);
                break;
            }
            console.log("Replacing move " + std::to_string(row + 1) + " (" + known[(size_t)row] + ") with " + name + ".");
            picks++;
            press(context, BUTTON_A, 1840ms);
            break;
        }
        case TeachScreen::TM_SCENE:
            //  A only: "Machine set!" waits for it, and a B before "X learned
            //  Y!" stops the HM from being taught.
            scene = true;
            press(context, BUTTON_A, 840ms);
            break;
        case TeachScreen::OTHER:
            if (elsewhere >= 40){
                closed = true;
            }
            break;
        }
    }
    back_out(rt);

    std::string list;
    for (const std::string& move : known){
        list += (list.empty() ? "" : ", ") + move;
    }
    if (scene && !giving_up){
        return done(
            who + " learned " + name + (picks > 0 ? ", in place of the move you named (it knew " + list + ")." : ".")
        );
    }
    if (giving_up){
        if (wanted.empty()){
            return error(
                who + " knows four moves already: " + list + ". Nothing was taught. To replace one, call teach_hm "
                "again with \"forget\": its name, or its place 1 to 4. An HM move cannot be forgotten."
            );
        }
        return error(
            "Nothing was taught: \"" + forget + "\" could not be picked among the moves of " + who + " (" + list +
            "). An HM move cannot be forgotten."
        );
    }
    return error(who + " did not learn " + name + ". The game said: " + as_said(said) + ".");
}



namespace{


//  All of use_hm but FLASH. "front": how it went, for push_boulder.
ClaudeRoutineResult use_in_front(
    StoryRuntime& rt, ClaudeFieldState& state,
    const FieldMove& move, DpadPosition direction, Front& front
){
    const std::string name = move.name;
    front = ask_in_front(rt, state, move, direction);
    const std::string& said = front.said;
    const std::string went = "The player walked " + tiles_words(front.walked, direction);
    const auto failed = [&](std::string text){
        ClaudeRoutineResult result = error(std::move(text));
        result.battle = front.battle;
        if (front.walked > 0){
            result.did = "walked " + std::to_string(front.walked) + " " + word(direction);
        }else if (front.unsure && name != "WATERFALL"){
            result.did = std::string("perhaps walked 1 ") + word(direction);
        }
        return result;
    };
    switch (front.asked){
    case Asked::FREE_TILE:
        return failed(went + ": that tile is free, so there is nothing for " + name + " there.");
    case Asked::BATTLE:
        return failed(
            "A battle came before " + name + " could be used. " + (
                front.unsure ? "Where the player stands now is not known." :
                front.walked > 0 ? went + "." : std::string("The player did not move, and what is there still is.")
            )
        );
    case Asked::ELSEWHERE:
    {
        state.new_map();
        ClaudeRoutineResult result = failed(
            "Nothing was asked, and the picture is not the one from before any more: the player may have gone through a "
            "door, into a hole or over stairs, or a scene came. Look before you go on."
        );
        result.did = std::string("onto another map or into a scene, as it looked, going ") + word(direction);
        return result;
    }
    case Asked::NO_TEXT:
        return failed(
            std::string("Nothing answered to A on the tile ") + word(direction) + " of the player: " +
            (name == "SURF"
                ? "no water there, or the player stands higher than the water (SURF starts from a low shore only: take "
                  "the stairs down), or nobody in the party knows SURF, or the " + std::string(move.badge) + " is missing."
                : "what " + name + " is for is not next to the player there. Look, and stand right in front of it.") +
            (front.dark
                ? " It is too dark to see whether the player took a step that way: use FLASH first."
                : front.unsure ? " (Whether the player moved could not be seen.)" : "")
        );
    case Asked::PUSHED:{
        state.strength = true;
        ClaudeRoutineResult result = done(
            "STRENGTH is on already on this map: the tap that turns the player pushed the boulder " +
            tiles_words(1, direction) + (front.sank
                ? ", and it is gone, as in a hole. The player did not move, two tiles away from that hole."
                : ". The player did not move, one free tile away from the boulder.")
        );
        result.did = std::string("the boulder pushed 1 ") + word(direction);
        return result;
    }
    case Asked::TEXT_ONLY:
        if (name == "STRENGTH" && says_strength_is_on(said, story_language())){
            state.strength = true;
            return done("STRENGTH is on already on this map: walking into a boulder pushes it.");
        }
        if (front.walked > 0){
            //  (Not the text of what is there: nothing is.)
            return failed(
                went + ": that tile is free, so there is nothing for " + name + " there. Then a text came: " +
                as_said(said) + "."
            );
        }
        if (name == "SURF"){
            //  (Without the badge or the move the game says nothing at all.)
            return failed("The game did not offer SURF there. It said: " + as_said(said) + ". " + (
                is_about(move, said, story_language())
                    ? "So not on that water. (In the Seafoam Islands boulders pushed into the holes stop such a current. "
                      "Around the Sevii Islands nothing does: take another way.)"
                    : "That is not the water: look, and stand right in front of it."
            ));
        }
        return failed(
            "The game did not offer " + name + " there. It said: " + as_said(said) + ". " + (
                is_about(move, said, story_language())
                    ? "Without the " + std::string(move.badge) + " and a Pokemon in the party that knows " + name + " that way is shut." +
                      (name == "WATERFALL" ? " (And it works only while surfing right below it.)" : "")
                    : "If that is not what " + name + " is for, look, and stand right in front of that. If it is, the " +
                      move.badge + " is missing, or a Pokemon in the party that knows " + name + "."
            )
        );
    case Asked::OTHER_QUESTION:
        return failed("What is there asks something else, and that question is still open: " + as_said(said) + ".");
    case Asked::REFUSED:
        return failed("Not answered YES, because " + said + ". The question is still open: B says no.");
    case Asked::YES:
        break;
    }

    const bool battle = story_cutscene(rt, 1500ms, 40s, false, name);
    //  (But for SURF and WATERFALL the player did not move. All of them still
    //  face the same way.)
    rt.facing = direction;
    ClaudeRoutineResult result;
    if (name == "SURF"){
        state.surfing = true;
        result = done("Used SURF: the player is on the water, one tile " + std::string(word(direction)) +
            ". walk works there; walking onto land ends it.");
    }else if (name == "WATERFALL"){
        state.surfing = true;
        result = done("Used WATERFALL: the player is at the other end of it, still surfing.");
    }else if (name == "STRENGTH"){
        state.strength = true;
        result = done("Used STRENGTH: until the player leaves this map, walking into a boulder pushes it (push_boulder).");
    }else{
        result = done("Used " + name + ": the tile " + word(direction) + " of the player is free.");
    }
    if (battle){
        //  Out of a rock comes a wild Pokemon. On the water a trainer can be
        //  waiting, who sees the player on the first tile of it.
        const bool wild = name == "ROCK SMASH";
        result.text += wild ? " A wild Pokemon came out of it." : " Then a battle began.";
        result.battle = story_battle(rt, wild ? StoryBattleKind::WILD : StoryBattleKind::TRAINER, NAME, false);
        rt.facing = DPAD_NONE;
    }
    return result;
}


}


ClaudeRoutineResult claude_use_hm(
    StoryRuntime& rt, ClaudeFieldState& state,
    const std::string& name, DpadPosition direction
){
    const FieldMove* const move = move_named(name);
    if (move == nullptr || name == "FLY"){
        return error("\"" + name + "\" is not a move for this tool. Nothing was done.");
    }
    if (name == "FLASH"){
        return use_flash(rt, *move);
    }
    if (direction == DPAD_NONE){
        return error(name + " needs a \"direction\": where the thing in the way is, seen from the player. Nothing was done.");
    }
    if (name == "WATERFALL" && direction != DPAD_UP){
        return error(
            "WATERFALL goes up only, from the water right below it. Down needs no HM: walk down onto it, and the water "
            "takes the player to the bottom. Nothing was done."
        );
    }
    Front front;
    return use_in_front(rt, state, *move, direction, front);
}



ClaudeRoutineResult claude_fly_to(StoryRuntime& rt, ClaudeFieldState& state, const std::string& name){
    ConsoleHandle& console = rt.console;
    ProControllerContext& context = rt.context;
    const FlyPlace* place = nullptr;
    for (const FlyPlace& one : places()){
        if (plain(one.name) == plain(name)){
            place = &one;
        }
    }
    if (place == nullptr){
        return error("FLY does not go to \"" + name + "\" with this tool. Nothing was done.");
    }
    std::string said;
    if (!open_field_move(rt, "fly", said)){
        return error(said);
    }
    press(context, BUTTON_A, 0ms);
    KantoMapWatcher map(COLOR_RED);
    context.wait_for_all_requests();
    if (wait_until(console, context, 6000ms, { map }) != 0){
        const bool refused = still_in_party_menu(rt, said);
        back_out(rt);
        return error(refused
            ? "The game did not take FLY: " + as_said(said) + ". It works outdoors only, with the " + move_named("FLY")->badge + "."
            : "The map of Kanto did not open after FLY. (On the Sevii Islands the map is another one, which this tool does not know.)"
        );
    }
    pbf_wait(context, 1000ms);
    context.wait_for_all_requests();
    try{
        //  A on a town that was not visited does nothing.
        fly_from_kanto_map(console, context, place->location, 1);
    }catch (OperationFailedException&){
        back_out(rt);
        return error(
            "The flight to " + std::string(place->name) + " did not start: only places the player has been to can be "
            "picked. The player is where it was."
        );
    }
    rt.facing = DPAD_DOWN;      //  FlyInFieldEffect_End: DIR_SOUTH.
    state.new_map();
    return done("Flew to " + std::string(place->name) + ". The player stands outside, facing down.");
}



namespace{


using ClaudeElevator::Spot;
using ClaudeElevator::FloorList;

ClaudeElevator::Picture elevator_picture(StoryRuntime& rt){
    rt.context.wait_for_all_requests();
    const VideoSnapshot screen = rt.console.video().snapshot();
    if (!screen){
        return ClaudeElevator::Picture();
    }
    const ImageViewRGB32 game = extract_box_reference(*screen.frame, GameSettings::instance().GAME_BOX);
    return ClaudeElevator::Picture(game.data(), game.width(), game.height(), game.bytes_per_row());
}
std::optional<Spot> elevator_spot(StoryRuntime& rt, int looks = 4){
    for (int look = 0; look < looks; look++){
        if (look > 0){
            pbf_wait(rt.context, 250ms);
        }
        if (const std::optional<Spot> spot = ClaudeElevator::read_spot(elevator_picture(rt))){
            return spot;
        }
    }
    return std::nullopt;
}
std::optional<FloorList> elevator_list(StoryRuntime& rt, Milliseconds patience){
    const WallClock deadline = current_time() + patience;
    do{
        if (const std::optional<FloorList> list = ClaudeElevator::read_list(elevator_picture(rt))){
            return list;
        }
        pbf_wait(rt.context, 200ms);
    }while (current_time() < deadline);
    return std::nullopt;
}

//  To a tile of the elevator, each step seen on the picture.
bool walk_in_elevator(StoryRuntime& rt, int x, int y){
    for (int step = 0; step < 24; step++){
        const std::optional<Spot> spot = elevator_spot(rt);
        if (!spot){
            return false;
        }
        if (spot->x == x && spot->y == y){
            return true;
        }
        story_single_step(rt,
            spot->x > x ? DPAD_LEFT :
            spot->x < x ? DPAD_RIGHT :
            spot->y > y ? DPAD_UP : DPAD_DOWN
        );
        pbf_wait(rt.context, 150ms);
    }
    return false;
}

//  Out of the door.
bool leave_elevator(StoryRuntime& rt){
    for (int attempt = 0; attempt < 3; attempt++){
        if (!walk_in_elevator(rt, ClaudeElevator::EXIT_X, ClaudeElevator::EXIT_Y)){
            return false;
        }
        BlackScreenWatcher black(COLOR_RED);
        rt.context.wait_for_all_requests();
        const int ret = run_until<ProControllerContext>(
            rt.console, rt.context,
            [](ProControllerContext& context){
                pbf_press_dpad(context, DPAD_DOWN, 500ms, 2500ms);
            },
            { black }
        );
        rt.facing = DPAD_NONE;
        if (ret == 0){
            pbf_wait(rt.context, 2500ms);
            rt.context.wait_for_all_requests();
            return true;
        }
    }
    return false;
}

//  One press in the list of floors, and the list after it. "changed": it is
//  another row now.
std::optional<FloorList> press_in_list(StoryRuntime& rt, DpadPosition direction, const FloorList& before, bool& changed){
    std::optional<FloorList> now;
    changed = false;
    for (int attempt = 0; attempt < 3 && !changed; attempt++){
        pbf_press_dpad(rt.context, direction, 100ms, 200ms);
        for (int look = 0; look < 3 && !changed; look++){
            now = elevator_list(rt, 1000ms);
            if (!now || now->rows != before.rows){
                return std::nullopt;
            }
            changed = !now->same_as(before);
            if (!changed){
                pbf_wait(rt.context, 150ms);
            }
        }
    }
    return now;
}


}


ClaudeRoutineResult claude_elevator(StoryRuntime& rt, ClaudeFieldState& state, const std::string& asked){
    ProControllerContext& context = rt.context;
    const std::string floor = ClaudeElevator::floor_name(asked);
    if (floor.empty()){
        return error("\"floor\" has to be a floor, such as 5F or B2F. Nothing was done.");
    }
    if (!elevator_spot(rt)){
        return error("The player does not stand in an elevator (a small room, black all around it). Walk into it first.");
    }

    //  Not worked out, with the player at the panel.
    const auto at_the_panel = [&](std::string text){
        ClaudeRoutineResult result = error(std::move(text) + " The player stands in front of the panel now, in the upper left corner.");
        result.did = "to the panel, in the upper left corner";
        return result;
    };

    //  The panel, and its list.
    std::optional<FloorList> list;
    std::string said;
    for (int attempt = 0; attempt < 3 && !list; attempt++){
        if (!walk_in_elevator(rt, ClaudeElevator::PANEL_X, ClaudeElevator::PANEL_Y)){
            return error("The player could not get to the panel of the elevator.");
        }
        rt.facing = DPAD_NONE;
        story_face(rt, DPAD_UP);
        press(context, BUTTON_A, 840ms);
        list = elevator_list(rt, 6000ms);
        if (!list){
            context.wait_for_all_requests();
            const VideoSnapshot screen = rt.console.video().snapshot();
            WhiteDialogDetector text_box(COLOR_RED);
            if (screen && text_box.detect(screen)){
                add_page(said, story_read_page(rt));
            }
            back_out(rt);
            if (!said.empty()){
                break;
            }
        }
    }
    if (!list){
        return at_the_panel(
            "The panel of the elevator did not show its list of floors. It said: " + as_said(said) +
            ". (In the Rocket Hideout it needs the LIFT KEY.)"
        );
    }
    const ClaudeElevator::Building* const building = ClaudeElevator::building_of(*list);
    const int target = building == nullptr ? -1 : ClaudeElevator::floor_index(*building, floor);
    if (target < 0){
        back_out(rt);
        return at_the_panel(building == nullptr
            ? std::string("The list of floors is not one the program knows.")
            : "This is the elevator of " + std::string(building->name) + ": it goes to " +
              ClaudeElevator::floor_words(*building) + ", not to " + floor + "."
        );
    }

    if (floor == "ROOFTOP"){
        //  TrainerTower_Elevator_EventScript_SelectRoof only closes the list.
        back_out(rt);
        return at_the_panel("The elevator of " + std::string(building->name) + " only goes down, to B1F: the game does nothing on ROOFTOP.");
    }

    //  The list opens on the floor the elevator is at. Up to its first row,
    //  counted: that is this floor. Then down to the other one.
    const std::string lost = "The list of floors was lost sight of. Nothing was chosen.";
    int at = 0;
    for (int up = 0; list->cursor != 0; up++){
        bool changed = false;
        list = press_in_list(rt, DPAD_UP, *list, changed);
        if (!list || !changed || up > (int)building->floors.size()){
            back_out(rt);
            return at_the_panel(lost);
        }
        at++;
    }
    for (int down = 0; at != target && down < target; down++){
        bool changed = false;
        list = press_in_list(rt, DPAD_DOWN, *list, changed);
        if (!list || !changed || list->cursor != ClaudeElevator::row_from_the_top(*building, down + 1)){
            back_out(rt);
            return at_the_panel(lost);
        }
    }

    std::string text;
    if (at == target){
        back_out(rt);
        text = "The elevator of " + std::string(building->name) + " was at " + floor + " already.";
    }else{
        //  (A press that the game missed leaves the list open.)
        bool open = true;
        for (int attempt = 0; attempt < 3 && open; attempt++){
            press(context, BUTTON_A, 840ms);
            open = (bool)ClaudeElevator::read_list(elevator_picture(rt));
        }
        if (open){
            back_out(rt);
            return at_the_panel("The list of floors stayed open after A. Nothing was chosen.");
        }
        //  It shakes for a while.
        story_cutscene(rt, 3000ms, 60s, false, "the elevator to " + floor);
        text = "The elevator of " + std::string(building->name) + " went to " + floor + ".";
    }
    if (!elevator_spot(rt)){
        //  (The Trainer Tower's walks the player out by itself.)
        pbf_wait(context, 1500ms);
        context.wait_for_all_requests();
        if (!elevator_spot(rt)){
            state.new_map();
            rt.facing = DPAD_NONE;
            return done(text + " The player is out of it.");
        }
    }
    if (!leave_elevator(rt)){
        ClaudeRoutineResult result = done(text + " The player did not get out of it: walk out over the mat at its lower edge.");
        return result;
    }
    state.new_map();
    return done(text + " The player walked out of it, onto that floor.");
}



namespace{


//  One press toward the boulder in front of the player, with STRENGTH on.
//  (Not story_push_boulder(), which goes on from what the AutoStory's route
//  knows: that a boulder is there, and where it has to end.)
enum class Push{
    WENT,       //  It is one tile further.
    SANK,       //  It is gone: into a hole.
    STAYS,      //  Nothing moved.
    WALKED,     //  No boulder there: the player went onto that tile.
    TEXT,       //  A text is open: a sign, a trainer who saw the player.
    DARK,       //  Too dark to see any of it.
    OTHER,      //  The picture is another one: a battle, a hole, stairs.
};
//  "before": the picture from before the press.
Push push_once(StoryRuntime& rt, DpadPosition direction, int& walked, AutoStoryScroll::Screen& before){
    for (int attempt = 0; attempt < 3; attempt++){
        if (!story_take_picture(rt, before)){
            return Push::OTHER;
        }
        //  Released long before the push is over, so that the player does not
        //  walk after the boulder.
        pbf_press_dpad(rt.context, direction, 80ms, 1400ms);
        rt.context.wait_for_all_requests();
        rt.facing = direction;
        Seen seen = see(rt, before, direction);
        const int step = seen.tiles;
        bool text = is_text_open(rt);
        if (step > 0 && !text){
            //  A hole or stairs take the player a moment later.
            pbf_wait(rt.context, 1500ms);
            rt.context.wait_for_all_requests();
            seen = see(rt, before, direction);
            text = is_text_open(rt);
        }
        if (text){
            walked += step;
            return Push::TEXT;
        }
        if (seen.dark){
            return Push::DARK;
        }
        if (!seen.clear){
            return Push::OTHER;
        }
        if (seen.tiles > 0){
            walked += seen.tiles;
            return Push::WALKED;
        }
        if (seen.left){
            return seen.came ? Push::WENT : Push::SANK;
        }
    }
    return Push::STAYS;
}


}


ClaudeRoutineResult claude_push_boulder(
    StoryRuntime& rt, ClaudeFieldState& state,
    DpadPosition direction, int tiles
){
    if (direction == DPAD_NONE){
        return error("\"direction\" has to be up, down, left or right. Nothing was done.");
    }
    int pushed = 0;
    int walked = 0;
    bool next_to_it = true;     //  no free tile between the player and the boulder
    bool sank = false;
    bool seen = false;          //  the game itself said that there is a boulder
    const auto strength = [&]() -> std::optional<ClaudeRoutineResult>{
        Front front;
        ClaudeRoutineResult result = use_in_front(rt, state, *move_named("STRENGTH"), direction, front);
        if (result.is_error || result.battle){
            return result;
        }
        seen = true;
        if (front.asked == Asked::PUSHED){
            pushed++;
            next_to_it = false;
            sank = front.sank;
        }
        return std::nullopt;
    };
    if (!state.strength){
        if (std::optional<ClaudeRoutineResult> stop = strength()){
            return *stop;
        }
    }

    const auto result = [&](const std::string& then){
        ClaudeRoutineResult out = done("Pushed the boulder " + std::to_string(pushed) + " of " + tiles_words(tiles, direction) + then);
        out.is_error = pushed == 0;
        out.worked = pushed > 0;
        if (pushed > 0 || walked > 0){
            out.did = "boulder pushed " + std::to_string(pushed) + " " + word(direction) +
                ", player walked " + std::to_string(walked);
        }
        return out;
    };
    //  Not on this map any more, as it looked.
    const auto away = [&](ClaudeRoutineResult out){
        state.new_map();
        rt.facing = DPAD_NONE;
        out.did += (out.did.empty() ? "" : ", then ") + std::string("onto another map or into a scene");
        return out;
    };
    const auto place = [&]{
        return walked == 0
            ? std::string("The player did not move")
            : "The player stands " + std::to_string(walked) + (walked == 1 ? " tile" : " tiles") + " further " + word(direction);
    };
    //  A text is open: read and closed, or left open where it asks something.
    const auto text_came = [&]{
        std::string said;
        const Asked asked = answer_in_front(rt, state, *move_named("STRENGTH"), said);
        const bool open = asked == Asked::OTHER_QUESTION || asked == Asked::REFUSED;
        ClaudeRoutineResult out = result(
            ", then a text came" + (asked == Asked::REFUSED ? std::string() : ": " + as_said(said)) + ". " + place() + "." +
            (open ? " It asks something, and that is still open." : "")
        );
        if (!open && walked > 0){
            //  A trainer has the battle after it.
            out.battle = battle_that_came(rt, false, StoryBattleKind::TRAINER);
        }
        return out;
    };
    //  A picture that is not the one from before the press any more.
    AutoStoryScroll::Screen before;
    const auto elsewhere = [&]{
        //  A battle, or the player is on another map.
        const std::optional<StoryBattleResult> battle = battle_that_came(rt, false);
        rt.facing = DPAD_NONE;
        if (!battle && is_text_open(rt)){
            return text_came();
        }
        if (!battle){
            return away(result(
                ", then the picture was another one: the player may have fallen into a hole or taken stairs, or a scene came. "
                "Look before you go on."
            ));
        }
        //  It can come at the end of a step onto a tile without a boulder.
        const Seen seen_now = battle == StoryBattleResult::LOST ? Seen() : see(rt, before, direction);
        walked += seen_now.tiles;
        ClaudeRoutineResult out = result(", then a battle came." + (
            battle == StoryBattleResult::LOST ? std::string() :
            seen_now.clear ? " " + place() + "." : std::string(" Look where the player stands.")
        ));
        if (!seen_now.clear && battle != StoryBattleResult::LOST){
            out.did += (out.did.empty() ? "perhaps walked 1 " : ", perhaps 1 more ") + std::string(word(direction));
        }
        out.battle = battle;
        return out;
    };
    while (pushed < tiles && !sank){
        if (!next_to_it){
            //  Onto the tile the boulder left.
            const uint64_t false_battles = rt.false_battles;
            bool moved = true;
            const StoryBattleResult battle = story_checked_step(
                rt, direction, false, false, StoryBattleKind::WILD, NAME, false, &moved
            );
            if (!moved){
                return result(", then the player could not follow it. " + place() + ", one free tile away from the boulder.");
            }
            walked++;
            next_to_it = true;
            if (battle != StoryBattleResult::NO_BATTLE){
                rt.facing = DPAD_NONE;
                //  (Lost: the player is back at a Pokemon Center.)
                ClaudeRoutineResult out = result(
                    ", then a battle came while the player followed it." +
                    (battle == StoryBattleResult::LOST ? std::string() : " " + place() + ", right behind the boulder.")
                );
                out.battle = battle;
                return out;
            }
            if (rt.false_battles != false_battles){
                return away(result(", then the screen went black or a text came up. Look before you go on."));
            }
        }
        switch (push_once(rt, direction, walked, before)){
        case Push::WENT:
            pushed++;
            next_to_it = false;
            break;
        case Push::SANK:
            pushed++;
            next_to_it = false;
            sank = true;
            break;
        case Push::WALKED:
            if (pushed == 0){
                return result(": there is no boulder on that tile. The player walked " + tiles_words(walked, direction) + ".");
            }
            //  The end of the step to the boulder had pushed it already.
            pushed++;
            break;
        case Push::STAYS:
            if (pushed == 0 && !seen){
                //  STRENGTH was on, as far as the program knew.
                state.strength = false;
                if (std::optional<ClaudeRoutineResult> stop = strength()){
                    return *stop;
                }
                break;
            }
            return result(pushed == 0
                ? ": it does not move that way. Something is behind it."
                : ", then it did not go any further: something is behind it. " + place() + ", right behind the boulder."
            );
        case Push::TEXT:
            return text_came();
        case Push::DARK:{
            ClaudeRoutineResult out = result(": it is too dark to see whether anything moved. Use FLASH first (use_hm).");
            out.did += (out.did.empty() ? "perhaps walked 1 " : ", perhaps 1 more ") + std::string(word(direction));
            return out;
        }
        case Push::OTHER:
            return elsewhere();
        }
    }
    if (sank){
        return result(
            ", and it is gone: it fell into the hole there. " + place() + ". The tile next to the player is free, and the one "
            "after that is the hole."
        );
    }
    return result(". " + place() + (next_to_it ? ", right behind the boulder." : ", one free tile away from the boulder."));
}



namespace{


//  A picture of the elevator as the game draws it, without the game's
//  pictures: the room in one color, the player a block on it.
ClaudeElevator::Picture drawn_elevator(int x, int y){
    ClaudeElevator::Picture picture;
    const auto fill = [&](int x0, int x1, int y0, int y1, uint32_t color){
        for (int py = std::max(0, y0); py < std::min(ClaudeElevator::Picture::HEIGHT, y1); py++){
            for (int px = std::max(0, x0); px < std::min(ClaudeElevator::Picture::WIDTH, x1); px++){
                picture.set(px, py, color);
            }
        }
    };
    const int left = 112 - 16 * x;
    const int top = 72 - 16 * (y - 3);
    fill(left, left + 80, top - 48, top, 0xffc8c8d0);           //  the back wall
    fill(left, left + 80, top, top + 48, 0xffe89850);           //  the floor
    fill(left + 32, left + 48, top + 42, top + 50, 0xff607088); //  the mat
    fill(114, 126, 64, 87, 0xffc84038);                         //  the player
    return picture;
}
void draw_list(ClaudeElevator::Picture& picture, int height, int first_y, int rows, int cursor, int shift){
    const auto fill = [&](int x0, int x1, int y0, int y1, uint32_t color){
        for (int py = y0; py < y1; py++){
            for (int px = x0; px < x1; px++){
                picture.set(px, py, color);
            }
        }
    };
    fill(3, 53, 3, 8 + height + 5, 0xff5070a0);
    fill(8, 48, 8, 8 + height, 0xffffffff);
    for (int row = 0; row < rows; row++){
        //  Strokes for letters, others for each floor.
        const int y = first_y + 14 * row + 2;
        const int bottom = std::min(y + 9, 8 + height);
        for (int stroke = 0; stroke < 4; stroke++){
            const int x = 16 + 4 * stroke + (((row + shift) >> stroke) & 1);
            fill(x, x + 1, y, bottom, 0xff626262);
        }
        if (row == cursor){
            for (int i = 0; i < 4; i++){
                fill(9 + i, 10 + i, y + i, std::min(bottom, y + 9 - i), 0xff626262);
            }
        }
    }
}


}


std::string claude_routines_test_failures(){
    std::string failed;
    const auto check = [&](bool good, const std::string& what){
        if (!good){
            failed += "AI Plays' routines: " + what + "\n";
        }
    };
    const auto number = [](int value){ return std::to_string(value); };

    //  Where the player stands in an elevator.
    for (int y = 3; y <= 5; y++){
        for (int x = 0; x <= 4; x++){
            const std::optional<Spot> spot = ClaudeElevator::read_spot(drawn_elevator(x, y));
            check(
                spot && spot->x == x && spot->y == y,
                "the player at " + number(x) + "," + number(y) + " of an elevator is read as " +
                (spot ? number(spot->x) + "," + number(spot->y) : std::string("no elevator"))
            );
            check(!ClaudeElevator::read_list(drawn_elevator(x, y)), "a list of floors where none is");
        }
    }
    check(!ClaudeElevator::read_spot(ClaudeElevator::Picture()), "a black screen is an elevator");

    //  The list of floors: the building by its rows, and the row of the cursor.
    struct Window{
        int rows;
        int height;
        int first_y;
    };
    for (const Window& window : {Window{3, 48, 10}, Window{4, 56, 10}, Window{6, 88, 10}, Window{7, 96, 8}}){
        for (int cursor = 0; cursor < window.rows; cursor++){
            ClaudeElevator::Picture picture = drawn_elevator(0, 3);
            draw_list(picture, window.height, window.first_y, window.rows, cursor, 0);
            const std::optional<FloorList> list = ClaudeElevator::read_list(picture);
            check(
                list && list->rows == window.rows && list->cursor == cursor && ClaudeElevator::building_of(*list) != nullptr,
                "a list of " + number(window.rows) + " floors, the cursor on row " + number(cursor) + ", is read as " +
                (list ? number(list->rows) + ", row " + number(list->cursor) : std::string("none"))
            );
            ClaudeElevator::Picture moved = drawn_elevator(0, 3);
            draw_list(moved, window.height, window.first_y, window.rows, cursor, 1);
            const std::optional<FloorList> after = ClaudeElevator::read_list(moved);
            check(list && after && list->same_as(*list) && !list->same_as(*after), "a list that moved under the cursor is not seen");
        }
    }
    check(
        ClaudeElevator::floor_name("5f") == "5F" && ClaudeElevator::floor_name(" b2 ") == "B2F" &&
        ClaudeElevator::floor_name("Roof") == "ROOFTOP" && ClaudeElevator::floor_name("11") == "11F" &&
        ClaudeElevator::floor_name("?").empty(),
        "the names of the floors"
    );
    //  Silph Co.'s list: 12 rows, 7 shown.
    const ClaudeElevator::Building& silph = ClaudeElevator::buildings().back();
    const std::vector<int> rows{0, 1, 2, 3, 4, 4, 4, 4, 4, 4, 5, 6};
    for (int index = 0; index < (int)rows.size(); index++){
        const int row = ClaudeElevator::row_from_the_top(silph, index);
        check(row == rows[(size_t)index], "Silph Co., row " + number(index) + " of the list is at " + number(row));
    }
    check(
        ClaudeElevator::floor_index(silph, "11F") == 0 && ClaudeElevator::floor_index(silph, "1F") == 10 &&
        ClaudeElevator::floor_index(silph, "B1F") < 0,
        "the floors of Silph Co."
    );

    //  A cave without FLASH, and an elevator: a small room, black all around.
    AutoStoryScroll::Screen cave;
    AutoStoryScroll::Screen room;
    for (int y = 0; y < AutoStoryScroll::SCREEN_HEIGHT; y++){
        for (int x = 0; x < AutoStoryScroll::SCREEN_WIDTH; x++){
            const size_t at = (size_t)y * AutoStoryScroll::SCREEN_WIDTH + (size_t)x;
            cave.pixels[at] = (x - 120) * (x - 120) + (y - 80) * (y - 80) <= 24 * 24 ? 150 : 18;
            room.pixels[at] = std::abs(x - 120) < 40 && std::abs(y - 80) < 56 ? 150 : 18;
        }
    }
    check(is_dark(cave) && !is_dark(room), "what is too dark to see a step");

    //  A YES goes only to the question of the move that was asked for.
    struct Text{
        const char* move;
        const char* text;
        Language language;
        bool about;
    };
    for (const Text& text : {
        Text{"CUT", "this tree looks like it can be cut down! would you like to cut it?", Language::English, true},
        Text{"ROCK SMASH", "this rock appears to be breakable. would you like to use rock smash?", Language::English, true},
        Text{"ROCK SMASH", "it s a rugged rook, but a pokemon may be able to smash it.", Language::English, true},
        Text{"CUT", "route 9 cerulean city - rock tunnel", Language::English, false},
        Text{"STRENGTH", "it's a big boulder, but a pokemon may be able to push it aside. would you like to use strength?", Language::English, true},
        Text{"SURF", "the water is dyed a deep blue... would you like to surf?", Language::English, true},
        Text{"WATERFALL", "it's a large waterfall. would you like to use waterfall?", Language::English, true},
        Text{"CUT", "what a cute pokemon! do you want to trade it?", Language::English, false},
        Text{"SURF", "would you like to save the game?", Language::English, false},
        Text{"STRENGTH", "this rock appears to be breakable. would you like to use rock smash?", Language::English, false},
    }){
        check(
            is_about(*move_named(text.move), text.text, text.language) == text.about,
            std::string(text.move) + (text.about ? " is not known in \"" : " is taken for the question \"") + text.text + "\""
        );
    }
    for (const FieldMove& move : moves()){
        const std::string name = game_name(Language::Spanish, GameNameKind::MOVE, move.name);
        check(
            !name.empty() && is_about(move, "xx " + name + "?", Language::Spanish),
            std::string(move.name) + " has no name in the Spanish game"
        );
    }
    const char* const boulder = "it's a big boulder, but a pokemon may be able to push it aside.";
    check(
        says_strength_is_on("strength made it possible to move boulders around.", Language::English) &&
        says_strength_is_on("xx " + game_name(Language::Spanish, GameNameKind::MOVE, "STRENGTH") + " xx", Language::Spanish) &&
        !says_strength_is_on(boulder, Language::English) && !says_strength_is_on(boulder, Language::Spanish),
        "whether STRENGTH is on already, from what the boulder says"
    );
    check(
        claude_hm_moves().size() == 7 && claude_field_moves().size() == 6 && claude_fly_places().size() == 13 &&
        name_of(slug_of("ROCK SMASH")) == "ROCK SMASH" && plain("Tail-Whip") == "TAILWHIP",
        "the names of the moves and places"
    );
    return failed;
}


}
}
}
