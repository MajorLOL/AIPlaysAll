/*  AIPlaysAll AI Plays: what the program does for the AI in Scarlet and Violet
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Each tool looks first whether the screen is the one it is for, runs one or
 *  two routines of Pokemon Automation's programs, and says in words where that
 *  ended. What a routine throws, and what takes too long, is told to the AI by
 *  PlayConsole::run_routine().
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Time.h"
#include "CommonFramework/Globals.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/ImageManip.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "VideoGames/PokemonSV/Inference/Battles/PokemonSV_NormalBattleMenus.h"
#include "VideoGames/PokemonSV/Inference/Dialogs/PokemonSV_DialogDetector.h"
#include "VideoGames/PokemonSV/Inference/Map/PokemonSV_DestinationMarkerDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_DirectionDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_OverworldDetector.h"
#include "VideoGames/PokemonSV/Inference/Overworld/PokemonSV_StationaryOverworldWatcher.h"
#include "VideoGames/PokemonSV/Inference/PokemonSV_TutorialDetector.h"
#include "VideoGames/PokemonSV/Options/PokemonSV_SinglesMoveTable.h"
#include "VideoGames/PokemonSV/Programs/AutoStory/PokemonSV_AutoStoryTools.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_BasicCatcher.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_Battles.h"
#include "VideoGames/PokemonSV/Programs/Battles/PokemonSV_SinglesBattler.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_MenuNavigation.h"
#include "VideoGames/PokemonSV/Programs/PokemonSV_WorldNavigation.h"
#include "AIPlaysAll/AIPlaysAll_TwitchStream.h"
#include "ClaudePlays_AnyGame.h"
#include "ClaudePlays_ScarletViolet.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace ClaudePlays{


namespace ScarletViolet{

namespace{
const char* const DIRECTIONS[] = {
    "north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west",
};
}

int direction_index(const std::string& name){
    int index = 0;
    for (const char* direction : DIRECTIONS){
        if (name == direction){
            return index;
        }
        index++;
    }
    return -1;
}

double north_on_minimap(double heading_degrees){
    return std::fmod(360. - heading_degrees, 360.) * NintendoSwitch::PokemonSV::PI / 180.;
}

double turned_away(double radians, double from){
    const double turn = 2 * NintendoSwitch::PokemonSV::PI;
    const double between = std::fmod(std::abs(radians - from), turn);
    return std::min(between, turn - between);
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

std::string numbered(const std::vector<std::string>& texts){
    std::string list;
    for (size_t c = 0; c < texts.size(); c++){
        list += "\n" + std::to_string(c + 1) + ". " + texts[c];
    }
    return list;
}

}   //  namespace ScarletViolet


namespace{

using namespace NintendoSwitch;
using namespace NintendoSwitch::PokemonSV;
using namespace ScarletViolet;
using std::chrono::seconds;
using std::chrono::minutes;

//  The dialog box with the name of who speaks, and the answers over it.
const ImageFloatBox DIALOG_TEXT(0.20, 0.68, 0.60, 0.21);
const ImageFloatBox QUESTION_TEXT(0.20, 0.38, 0.72, 0.51);
//  Where the game says that the destination is reached, as Auto Story reads it.
const ImageFloatBox ARRIVED_NOTICE(0.717, 0.165, 0.03, 0.061);


PlayResult says(std::string text){
    PlayResult result;
    result.text = std::move(text);
    return result;
}
PlayResult refused(std::string why){
    PlayResult result;
    result.is_error = true;
    result.text = std::move(why);
    return result;
}

int64_t number_of(const QJsonObject& input, const char* name, int64_t if_missing, int64_t low, int64_t high){
    const QJsonValue value = input.value(name);
    const double number = value.isDouble() ? value.toDouble() : (double)if_missing;
    return (int64_t)std::min(std::max(number, (double)low), (double)high);
}
std::string text_of(const QJsonObject& input, const char* name){
    return input.value(name).toString().trimmed().toLower().toStdString();
}

//  One line of what was read.
std::string on_one_line(const std::string& text){
    std::string line;
    for (const char c : text){
        const bool space = c == '\n' || c == '\r' || c == ' ';
        if (!space){
            line += c;
        }else if (!line.empty() && line.back() != ' '){
            line += ' ';
        }
    }
    while (!line.empty() && line.back() == ' '){
        line.pop_back();
    }
    return line;
}
std::string read_part(PlayConsole& console, VideoStream& stream, const ImageFloatBox& box){
    const VideoSnapshot snapshot = stream.video().snapshot();
    if (!snapshot){
        return "";
    }
    return on_one_line(console.read_text(extract_box_reference(snapshot, box)));
}

const char* const IN_A_BATTLE = "A battle is going on: fight, run_away or catch_pokemon.";


//
//  Back to where the player walks.
//

//  Empty: the player can walk. Else why not. "through": texts are skipped and
//  questions declined, both with B.
std::string to_overworld(RoutineTools& tools, bool through){
    const WallClock deadline = current_time() + seconds(60);
    while (current_time() < deadline){
        OverworldWatcher overworld(tools.stream.logger(), COLOR_CYAN);
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        MoveSelectWatcher moves(COLOR_PURPLE);
        PromptDialogWatcher prompt(COLOR_YELLOW);
        AdvanceDialogWatcher dialog(COLOR_RED);
        tools.context.wait_for_all_requests();
        const int ret = wait_until(
            tools.stream, tools.context, seconds(6),
            {overworld, battle, moves, prompt, dialog}
        );
        switch (ret){
        case 0:
            return "";
        case 1:
        case 2:
            return IN_A_BATTLE;
        case 3:
            if (!through){
                return "The game asks a question: answer that first (read_text, or close_menus to decline).";
            }
            break;
        case 4:
            if (!through){
                return "Somebody speaks: read that first (next_text).";
            }
            break;
        default:
            break;
        }
        pbf_press_button(tools.context, BUTTON_B, 160ms, 840ms);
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
    size_t same = 0;
    while (true){
        PromptDialogWatcher prompt(COLOR_YELLOW);
        AdvanceDialogWatcher dialog(COLOR_RED);
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        MoveSelectWatcher moves(COLOR_PURPLE);
        TutorialWatcher tutorial(COLOR_BLUE);
        OverworldWatcher overworld(tools.stream.logger(), COLOR_CYAN);
        tools.context.wait_for_all_requests();
        const int ret = wait_until(
            tools.stream, tools.context, seconds(12),
            {prompt, dialog, battle, moves, tutorial, overworld}
        );
        switch (ret){
        case 0:
            tools.context.wait_for(400ms);
            return stopped(
                "Now a question, which was not answered: \"" + read_part(console, tools.stream, QUESTION_TEXT) +
                "\". Answer it with UP, DOWN and A (B declines)."
            );
        case 1:
            break;
        case 2:
        case 3:
            return stopped("Now a battle: fight, run_away or catch_pokemon.");
        case 4:
            return stopped("Now a page that explains something: A closes it.");
        case 5:
            return stopped("Nobody speaks any more: the player can walk.");
        default:
            return stopped(
                "No text came for 12 seconds: a scene may be playing (wait until it is still, then next_text), or this is "
                "another screen (look)."
            );
        }

        const std::string text = read_part(console, tools.stream, DIALOG_TEXT);
        if (!texts.empty() && text == texts.back()){
            //  The press did not come through, or it takes a moment.
            same++;
            if (same >= 4){
                return stopped("This text stays, whatever is pressed. Look at the screen.");
            }
        }else{
            if ((int64_t)texts.size() >= most){
                return stopped("The next text is on the screen now, not yet gone past: \"" + text + "\".");
            }
            same = 0;
            texts.push_back(text);
        }
        //  (B goes on like A does. When a question comes up in that moment, it
        //  says no.)
        pbf_press_button(tools.context, BUTTON_B, 160ms, 500ms);
    }
}


//
//  Battles.
//

//  The battle menu is on the screen, or comes within 20 seconds.
bool at_battle_menu(RoutineTools& tools){
    for (size_t c = 0; c < 3; c++){
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        MoveSelectWatcher moves(COLOR_YELLOW);
        tools.context.wait_for_all_requests();
        const int ret = wait_until(tools.stream, tools.context, seconds(20), {battle, moves});
        if (ret == 0){
            return true;
        }
        if (ret < 0){
            return false;
        }
        pbf_press_button(tools.context, BUTTON_B, 160ms, 840ms);
    }
    return false;
}
const char* const NO_BATTLE =
    "There is no battle menu on the screen, and none came in 20 seconds. Nothing was done.";

std::string fainted_text(size_t fainted){
    return fainted == 0 ? std::string() : " " + std::to_string(fainted) + " of your Pokemon fainted.";
}

struct Fight{
    std::vector<SinglesMoveEntry> moves;
    bool trainer = false;
    bool next = true;
};

PlayResult fight(RoutineTools& tools, const Fight& how){
    if (!at_battle_menu(tools)){
        return refused(NO_BATTLE);
    }
    bool terastallized = false;
    size_t fainted = 0;
    while (!run_pokemon(tools.stream, tools.context, how.moves, how.trainer, terastallized)){
        fainted++;
        if (!how.next){
            return says(
                "Your Pokemon fainted, and the game asks for the next one: pick it with UP, DOWN and A, then call fight again."
            );
        }
        if (fainted >= 6){
            return refused("Six times the game asked for another Pokemon. Look at the screen.");
        }
        send_out_next_pokemon(tools.stream, tools.context);
    }
    const std::string lost = fainted_text(fainted);

    //  Which of the two it was that ended it.
    OverworldWatcher overworld(tools.stream.logger(), COLOR_CYAN);
    if (wait_until(tools.stream, tools.context, seconds(2), {overworld}) == 0){
        return says("The battle is over, and the player is back in the world." + lost);
    }
    return says(
        "A text came up: the battle is won or lost, or somebody speaks in the middle of it. next_text reads it; call "
        "fight again when the battle goes on after it." + lost
    );
}

PlayResult run_away(RoutineTools& tools){
    if (!at_battle_menu(tools)){
        return refused(NO_BATTLE);
    }
    size_t tries = 0;
    size_t fainted = 0;
    while (tries < 10 && fainted < 6){
        OverworldWatcher overworld(tools.stream.logger(), COLOR_CYAN);
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        //  "Use the next Pokemon?", as run_from_battle() looks for it.
        GradientArrowWatcher next_pokemon(COLOR_YELLOW, GradientArrowType::RIGHT, {0.50, 0.51, 0.30, 0.10});
        tools.context.wait_for_all_requests();
        const int ret = wait_until(
            tools.stream, tools.context, seconds(60),
            {overworld, battle, next_pokemon}
        );
        switch (ret){
        case 0:
            return says(
                "Ran away (" + std::to_string(tries) + (tries == 1 ? " try)." : " tries).") + fainted_text(fainted)
            );
        case 1:
            tries++;
            battle.move_to_slot(tools.stream, tools.context, 3);
            pbf_press_button(tools.context, BUTTON_A, 160ms, 840ms);
            pbf_press_button(tools.context, BUTTON_B, 160ms, 1000ms);
            break;
        case 2:
            fainted++;
            send_out_next_pokemon(tools.stream, tools.context);
            break;
        default:
            return refused("The program lost track of the battle while it ran away. Look at the screen.");
        }
    }
    return refused(
        "It did not work in " + std::to_string(tries) + " tries: nobody can run from a trainer, and some wild Pokemon do not "
        "let go." + fainted_text(fainted)
    );
}

PlayResult catch_pokemon(RoutineTools& tools, const std::string& ball, uint16_t most){
    if (!at_battle_menu(tools)){
        return refused(NO_BATTLE);
    }
    const CatchResults caught = basic_catcher(
        tools.stream, tools.context, tools.language, ball, most, false
    );
    const std::string thrown =
        " (" + std::to_string(caught.balls_used) + (caught.balls_used == 1 ? " ball" : " balls") + " thrown)";
    switch (caught.result){
    case CatchResult::POKEMON_CAUGHT:
        return says("Caught it" + thrown + ". The game's questions after that were answered with no.");
    case CatchResult::POKEMON_FAINTED:
        return says("The battle is over without a catch: it fainted or got away" + thrown + ".");
    case CatchResult::OWN_FAINTED:
        return refused("Your Pokemon fainted" + thrown + ". The game asks what to do next: read it.");
    case CatchResult::OUT_OF_BALLS:
        return refused("There is no " + ball + " in the bag, or no more of them" + thrown + ". The battle goes on.");
    case CatchResult::BALL_LIMIT_REACHED:
        return refused("Not caught yet" + thrown + ". The battle goes on.");
    case CatchResult::CANNOT_THROW_BALL:
        return refused(
            "The game takes no ball now" + thrown + ": it flies or dives, its Tera crystal is not broken yet, or it "
            "belongs to a trainer. The battle goes on."
        );
    default:
        return refused("The catch took too long" + thrown + ". Look at the screen.");
    }
}


//
//  Healing, and the ride.
//

//  Runs "routine" for at most "limit". False: it took longer, and was stopped.
template <typename Routine>
bool within(ProControllerContext& context, std::chrono::milliseconds limit, Routine&& routine){
    {
        ProControllerContext sub(context);
        Twitch::DeviationWatch watch(sub, limit.count(), []{ return false; }, limit.count());
        try{
            routine(sub);
            sub.wait_for_all_requests();
        }catch (OperationCancelledException&){
            if (context.cancelled()){
                throw;
            }
            context.wait_for_all_requests();
            return false;
        }
    }
    return true;
}

PlayResult fly_to_pokemon_center(RoutineTools& tools, bool heal){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    open_map_from_overworld(tools.info, tools.stream, tools.context);
    fly_to_closest_pokecenter_on_map(tools.info, tools.stream, tools.context);
    if (!heal){
        return says("Flew to the nearest Pokemon Center. The player stands in front of it.");
    }
    //  (That routine presses A until the nurse asks: with somebody else in
    //  front, for ever.)
    if (!within(tools.context, seconds(90), [&](ProControllerContext& context){
        heal_at_pokecenter(tools.info, tools.stream, context);
    })){
        return refused(
            "Flew to the nearest Pokemon Center, but the team was not healed in 90 seconds. Look: the nurse stands behind "
            "the counter in the middle."
        );
    }
    return says("Flew to the nearest Pokemon Center, and the team is healed there.");
}

PlayResult heal_with_items(RoutineTools& tools, uint8_t slot){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    auto_heal_from_menu_or_overworld(tools.info, tools.stream, tools.context, slot, true);
    return says(
        "Used the main menu's own healing on Pokemon " + std::to_string((int)slot + 1) + " of the team. It takes medicine "
        "out of the bag, as far as there is any, and does nothing for one that fainted."
    );
}

PlayResult ride(RoutineTools& tools, bool on){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    if (on){
        get_on_ride(tools.info, tools.stream, tools.context);
    }else{
        get_off_ride(tools.info, tools.stream, tools.context);
    }
    return says(on ? "On the ride Pokemon." : "On foot.");
}


//
//  Walking.
//

struct Walk{
    //  Of DIRECTIONS, or -1: the way the camera looks.
    int direction = -1;
    int64_t seconds = 10;
    //  Send the first Pokemon out against what stands in the way.
    bool clear = false;
};

void walk_ahead(RoutineTools& tools, ProControllerContext& context, seconds duration, bool clear){
    if (clear){
        walk_forward_while_clear_front_path(tools.info, tools.stream, context, duration);
    }else{
        pbf_move_left_joystick(context, {0, +1}, duration, 0ms);
    }
    context.wait_for_all_requests();
}

const char* const STUCK =
    "The player came no further for 5 seconds: something is in the way. Look, then go around it, jump, or climb.";

PlayResult walk(RoutineTools& tools, const Walk& how){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    const std::string where = how.direction < 0 ? std::string("ahead") : std::string(DIRECTIONS[how.direction]);
    if (how.direction >= 0){
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        const int ret = run_until<ProControllerContext>(
            tools.stream, tools.context,
            [&](ProControllerContext& context){
                DirectionDetector().change_direction(
                    tools.info, tools.stream, context, north_on_minimap(how.direction * 45.), true
                );
            },
            {battle}
        );
        if (ret == 0){
            return says("A battle began while the camera turned. " + std::string(IN_A_BATTLE));
        }
        //  (It gives up after some tries without a word.)
        const VideoSnapshot snapshot = tools.stream.video().snapshot();
        const double north = snapshot ? DirectionDetector().get_current_direction(tools.stream, snapshot) : -1;
        if (north < 0 || turned_away(north, north_on_minimap(how.direction * 45.)) > 0.2){
            return refused(
                "The camera does not turn to the " + where + ", so the player did not walk. Look: is something open, or is "
                "the player in a narrow place? Go a little further with ahead, and try again."
            );
        }
    }
    if (how.seconds == 0){
        return says("The camera looks " + where + " now: the left stick up walks that way.");
    }

    NormalBattleMenuWatcher battle(COLOR_PURPLE);
    AdvanceDialogWatcher dialog(COLOR_RED);
    StationaryOverworldWatcher stuck(COLOR_YELLOW);
    const WallClock start = current_time();
    const int ret = run_until<ProControllerContext>(
        tools.stream, tools.context,
        [&](ProControllerContext& context){
            walk_ahead(tools, context, seconds(how.seconds), how.clear);
        },
        {battle, dialog, stuck}
    );
    const std::string after =
        " after " + std::to_string(std::chrono::duration_cast<seconds>(current_time() - start).count()) + " seconds";
    switch (ret){
    case 0:
        return says("A battle began" + after + " of walking " + where + ". " + IN_A_BATTLE);
    case 1:
        return says("Somebody spoke" + after + " of walking " + where + ": next_text reads it.");
    case 2:
        return says("Walked " + where + ", and stopped" + after + ". " + STUCK);
    default:
        return says("Walked " + where + " for " + std::to_string(how.seconds) + " seconds.");
    }
}

PlayResult go_to_marker(RoutineTools& tools, int64_t most, bool clear){
    const std::string why = to_overworld(tools, false);
    if (!why.empty()){
        return refused(why);
    }
    //  (The notice of the last destination can come back when the map is
    //  opened at once.)
    tools.context.wait_for(seconds(2));

    const WallClock deadline = current_time() + seconds(most);
    bool walked = false;
    while (true){
        //  Closing the map leaves the player looking at the destination.
        realign_player(tools.info, tools.stream, tools.context, PlayerRealignMode::REALIGN_OLD_MARKER);
        if (!confirm_marker_present(tools.info, tools.stream, tools.context)){
            return walked
                ? says("The destination is gone from the minimap: the player is there, or right beside it.")
                : refused(
                    "There is no destination on the minimap. Set one first: Y opens the map, ZR zooms in, the left stick "
                    "moves the cursor, A on the place, \"Set as destination\"."
                );
        }
        const int64_t left = std::chrono::duration_cast<seconds>(deadline - current_time()).count();
        if (left <= 0){
            return says(
                "Walked toward the destination for as long as you said, and is not there yet: call it again, or look what "
                "is in the way."
            );
        }

        DestinationMarkerWatcher arrived(COLOR_CYAN, ARRIVED_NOTICE);
        NormalBattleMenuWatcher battle(COLOR_PURPLE);
        AdvanceDialogWatcher dialog(COLOR_RED);
        StationaryOverworldWatcher stuck(COLOR_YELLOW);
        const int ret = run_until<ProControllerContext>(
            tools.stream, tools.context,
            [&](ProControllerContext& context){
                walk_ahead(tools, context, seconds(std::min<int64_t>(left, 15)), clear);
            },
            {arrived, battle, dialog, stuck}
        );
        walked = true;
        switch (ret){
        case 0:
            return says("The destination is reached.");
        case 1:
            return says("A battle began on the way. " + std::string(IN_A_BATTLE) + " Then call go_to_marker again.");
        case 2:
            return says("Somebody spoke on the way: next_text reads it.");
        case 3:
            return says("On the way to the destination. " + std::string(STUCK));
        default:
            break;
        }
    }
}


//
//  The expert.
//

std::string json_names(const std::vector<std::string>& names){
    std::string list = "[";
    for (const std::string& name : names){
        list += (list.size() == 1 ? "\"" : ",\"") + name + "\"";
    }
    return list + "]";
}

PlayTool tool_of(const char* name, const char* description, const std::string& properties, const char* required = ""){
    PlayTool tool;
    tool.name = name;
    tool.description = description;
    tool.input_schema = "{\"type\":\"object\",\"properties\":{" + properties + "}" +
        (*required == '\0' ? std::string() : ",\"required\":[" + std::string(required) + "]") + "}";
    return tool;
}


class ScarletVioletExpert : public GameExpert{
public:
    virtual std::string name() const override{
        return "Pokemon Scarlet and Violet (the routines of its programs)";
    }

    virtual std::string instructions() const override{
        return
            "- Prefer the tools of this game to pressing buttons yourself: fight, run_away, catch_pokemon, next_text, "
            "close_menus, fly_to_pokemon_center, heal_with_items, ride, walk and go_to_marker are routines that watch the "
            "screen, and one call does what takes you many. They say where they stopped. They can fail: then look, and do "
            "it by hand.\n"
            "- The map (Y): the left stick moves the cursor, ZR zooms in, ZL out. A on a place opens a small menu: \"Fly here\" "
            "(Pokemon Centers and other places the player has been to, not from inside a building) or \"Set as "
            "destination\". Zoomed out all the way, A does nothing: press ZR first. go_to_marker walks straight at the "
            "destination, and does not know of cliffs, water or walls: with something in the way, walk around it "
            "first, or set a nearer destination.\n"
            "- The ride Pokemon: PLUS gets on and off. The left stick pressed in is a dash, B a jump; swimming, higher "
            "jumps, gliding (B in the air) and climbing (at a wall) come with the Titans, in that order.\n"
            "- The main menu (X): the team on the left; Bag, Boxes, Picnic, Poke Portal, Options and Save on the "
            "right. MINUS on a Pokemon of the team there heals it with medicine from the bag.\n"
            "- Battles: A on Battle shows the moves with how well each one works on this foe, once it is known. R there "
            "turns on Terastallizing, once in a battle; a Pokemon Center makes the Tera Orb ready again. X in the battle menu shows "
            "the balls, in a wild battle only. A wild Pokemon that glitters like a crystal can be caught only once its "
            "crystal is broken. When the whole team faints, the player wakes up at the last Pokemon Center with less money.\n"
            "- Wild Pokemon are seen on the field and can be walked around. With R the first Pokemon of the team fights "
            "one by itself, for a little experience and materials.\n"
            "- A Pokemon Center stands in the open, like a petrol station. The nurse in the middle heals for free, and "
            "tells where the story goes on when asked; the shop is on the right, the machine for TMs on the left.\n"
            "- Pokemon that were caught at a high level only obey with enough badges: up to level 20 without a badge, 25 "
            "with one, and 5 more for each badge after that; all of them with eight. (The level at which it was "
            "caught counts.)\n"
            "- The story: after the first days at the school in Mesagoza there are three paths, open to any order: "
            "eight gyms, five Titans, five bases of Team Star. Nobody scales to the team, so go by level (about): "
            "Cortondo gym (Bug) 15, Titan Klawf 16, Artazon gym (Grass) 17, Titan Bombirdier 20, Dark base 21, Levincia "
            "gym (Electric) 24, Fire base 27, Titan Orthworm 29, Cascarrafa gym (Water) 30, Poison base 33, Medali gym "
            "(Normal) 36, Montenevera gym (Ghost, double battles) 42, Titan Great Tusk or Iron Treads 45, Alfornada gym (Psychic) "
            "45, Glaseado gym (Ice) 48, Fairy base 51, Fighting base 56, Titan Dondozo with Tatsugiri 57. Then the League, and the "
            "end of each path.\n"
            "- A gym has a test first (ask at the counter inside), and only then its leader. At a base of Team Star the "
            "first three of the team fight by themselves: R sends them at the 30 Pokemon there, within 10 minutes; a "
            "machine at the gate heals them.\n";
    }

    virtual std::vector<PlayTool> tools() const override{
        std::vector<PlayTool> tools;
        tools.push_back(tool_of(
            "fight",
            "Fights the battle on the screen to its end, against one foe at a time (not a double battle): turn after "
            "turn with the moves you give. Look at the moves and the foe first, and choose moves that work well on it. "
            "Stops when the battle is over or somebody speaks. Can take many minutes.",
            R"("moves":{"type":"array","items":{"type":"integer","minimum":1,"maximum":4},"description":"The places of the )"
            R"(moves in the list, from the top: one for each turn. The last one is used from then on. [1] is the first move )"
            R"(all the time."},)"
            R"("trainer":{"type":"boolean","description":"true: against a trainer. false: a wild Pokemon."},)"
            R"("terastallize":{"type":"boolean","description":"Terastallize on the first turn, when the Tera Orb is ready. false if left out."},)"
            R"("send_next":{"type":"boolean","description":"When your Pokemon faints, send out the next one of the team and )"
            R"(go on with the same places. true if left out."})",
            R"("moves","trainer")"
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
            "(without answering it), a battle, a page that explains something, or when nobody speaks any more.",
            R"("max_texts":{"type":"integer","description":"Stop after this many: 1 to 40. 15 if left out."})"
        ));
        tools.push_back(tool_of(
            "close_menus",
            "Presses B until the player can walk again: closes menus and the map, skips texts, declines questions.",
            ""
        ));
        tools.push_back(tool_of(
            "fly_to_pokemon_center",
            "Flies to the nearest Pokemon Center the player has been to, and heals the team there. From outside, "
            "not in a battle.",
            R"("heal":{"type":"boolean","description":"true if left out."})"
        ));
        tools.push_back(tool_of(
            "heal_with_items",
            "Heals one Pokemon of the team through the main menu, with medicine out of the bag. Not in a battle.",
            R"("slot":{"type":"integer","description":"Its place in the team, 1 to 6. 1 if left out."})"
        ));
        tools.push_back(tool_of(
            "ride",
            "Gets on or off the ride Pokemon, and checks that it worked. Outside only.",
            R"("on":{"type":"boolean"})",
            R"("on")"
        ));
        tools.push_back(tool_of(
            "walk",
            "Turns the camera to a direction of the map and walks that way, on foot or on the ride. Stops "
            "early when a battle begins, somebody speaks or something is in the way.",
            R"("direction":{"type":"string","enum":["ahead","north","north-east","east","south-east","south","south-west","west","north-west"],)"
            R"("description":"ahead: the way the camera looks now, without turning."},)"
            R"("seconds":{"type":"integer","description":"0 to 60. 0 only turns the camera. 10 if left out."},)"
            R"("clear_the_way":{"type":"boolean","description":"On foot: send the first Pokemon out (R) all the time against wild )"
            R"(Pokemon in the way. Slower. false if left out."})",
            R"("direction")"
        ));
        tools.push_back(tool_of(
            "go_to_marker",
            "Walks straight toward the destination that is set on the map, and turns to it again every 15 seconds. "
            "It finds no way around anything.",
            R"("seconds":{"type":"integer","description":"At most this long, 10 to 180. 60 if left out."},)"
            R"("clear_the_way":{"type":"boolean","description":"As with walk. false if left out."})"
        ));
        return tools;
    }

    //  (There is no memory to say anything from. What the screen shows, the
    //  readers say: ClaudePlays_Sees.h.)
    virtual std::string sees() override{ return ""; }

    virtual PlayResult run(const PlayCall& call, PlayConsole& console) override{
        const QJsonObject input =
            QJsonDocument::fromJson(QByteArray(call.input.data(), (qsizetype)call.input.size())).object();

        if (call.name == "fight"){
            Fight how;
            const QJsonArray moves = input.value("moves").toArray();
            for (const QJsonValue& move : moves){
                const int place = move.toInt(0);
                if (place < 1 || place > 4){
                    return refused("The moves are the places 1 to 4 of the list of moves. Nothing was done.");
                }
                how.moves.push_back(SinglesMoveEntry{(SinglesMoveType)((int)SinglesMoveType::Move1 + place - 1), false});
            }
            if (how.moves.empty()){
                return refused("Say which moves to use: \"moves\":[1] is the first one all the time. Nothing was done.");
            }
            if (how.moves.size() > 50){
                how.moves.resize(50);
            }
            how.moves[0].terastallize = input.value("terastallize").toBool(false);
            how.trainer = input.value("trainer").toBool(false);
            how.next = input.value("send_next").toBool(true);
            return console.run_routine(minutes(15), [how](RoutineTools& tools){ return fight(tools, how); });
        }
        if (call.name == "run_away"){
            return console.run_routine(minutes(4), [](RoutineTools& tools){ return run_away(tools); });
        }
        if (call.name == "catch_pokemon"){
            const std::string ball = text_of(input, "ball");
            if (std::find(balls().begin(), balls().end(), ball) == balls().end()){
                return refused("There is no such ball for this tool. Nothing was done.");
            }
            const uint16_t most = (uint16_t)number_of(input, "max_balls", 10, 1, 50);
            return console.run_routine(minutes(20), [ball, most](RoutineTools& tools){ return catch_pokemon(tools, ball, most); });
        }
        if (call.name == "next_text"){
            const int64_t most = number_of(input, "max_texts", 15, 1, 40);
            return console.run_routine(minutes(5), [most, &console](RoutineTools& tools){ return next_text(tools, console, most); });
        }
        if (call.name == "close_menus"){
            return console.run_routine(seconds(90), [](RoutineTools& tools){ return close_menus(tools); });
        }
        if (call.name == "fly_to_pokemon_center"){
            const bool heal = input.value("heal").toBool(true);
            return console.run_routine(minutes(6), [heal](RoutineTools& tools){ return fly_to_pokemon_center(tools, heal); });
        }
        if (call.name == "heal_with_items"){
            const uint8_t slot = (uint8_t)(number_of(input, "slot", 1, 1, 6) - 1);
            return console.run_routine(minutes(3), [slot](RoutineTools& tools){ return heal_with_items(tools, slot); });
        }
        if (call.name == "ride"){
            const bool on = input.value("on").toBool(true);
            return console.run_routine(minutes(4), [on](RoutineTools& tools){ return ride(tools, on); });
        }
        if (call.name == "walk"){
            const std::string direction = text_of(input, "direction");
            Walk how;
            how.direction = direction_index(direction);
            if (how.direction < 0 && !direction.empty() && direction != "ahead"){
                return refused("There is no such direction: north, north-east and so on, or ahead. Nothing was done.");
            }
            how.seconds = number_of(input, "seconds", 10, 0, 60);
            how.clear = input.value("clear_the_way").toBool(false);
            return console.run_routine(minutes(4), [how](RoutineTools& tools){ return walk(tools, how); });
        }
        if (call.name == "go_to_marker"){
            const int64_t most = number_of(input, "seconds", 60, 10, 180);
            const bool clear = input.value("clear_the_way").toBool(false);
            return console.run_routine(
                minutes(6), [most, clear](RoutineTools& tools){ return go_to_marker(tools, most, clear); }
            );
        }
        return refused("There is no such tool.");
    }
};


}   //  namespace


std::unique_ptr<GameExpert> make_scarlet_violet_expert(){
    return std::make_unique<ScarletVioletExpert>();
}


}
}
}
