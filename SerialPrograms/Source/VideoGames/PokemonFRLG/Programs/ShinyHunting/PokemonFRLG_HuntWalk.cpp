/*  Hunt Walk
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include <utility>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_ShinyColorReader.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.h"
#include "PokemonFRLG_WildHunt.h"
#include "PokemonFRLG_HuntWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;


HuntTile HuntTile::next(DpadPosition direction) const{
    switch (direction){
    case DPAD_UP:       return {x, y - 1};
    case DPAD_DOWN:     return {x, y + 1};
    case DPAD_LEFT:     return {x - 1, y};
    case DPAD_RIGHT:    return {x + 1, y};
    default:            return *this;
    }
}

const char* hunt_direction_name(DpadPosition direction){
    switch (direction){
    case DPAD_UP:       return "up";
    case DPAD_DOWN:     return "down";
    case DPAD_LEFT:     return "left";
    case DPAD_RIGHT:    return "right";
    default:            return "none";
    }
}
DpadPosition hunt_opposite(DpadPosition direction){
    switch (direction){
    case DPAD_UP:       return DPAD_DOWN;
    case DPAD_DOWN:     return DPAD_UP;
    case DPAD_LEFT:     return DPAD_RIGHT;
    case DPAD_RIGHT:    return DPAD_LEFT;
    default:            return DPAD_NONE;
    }
}


char HuntMap::at(HuntTile tile) const{
    const int row = tile.y - top;
    const int column = tile.x - left;
    if (row < 0 || row >= (int)rows.size() || column < 0 || column >= (int)rows[row].size()){
        return '#';
    }
    return rows[row][column];
}
bool HuntMap::free(HuntTile tile) const{
    const char letter = at(tile);
    return letter == '.' || letter == 'E';
}
HuntTile HuntMap::exit() const{
    for (int row = 0; row < (int)rows.size(); row++){
        const size_t column = rows[row].find('E');
        if (column != std::string::npos){
            return {left + (int)column, top + row};
        }
    }
    throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "This piece of " + map + " has no exit.");
}
std::set<HuntTile> HuntMap::rocks() const{
    std::set<HuntTile> ret;
    for (int row = 0; row < (int)rows.size(); row++){
        for (int column = 0; column < (int)rows[row].size(); column++){
            if (rows[row][column] == 'o'){
                ret.insert({left + column, top + row});
            }
        }
    }
    return ret;
}
HuntTile HuntMap::middle() const{
    return {left + (rows.empty() ? 0 : (int)rows[0].size() / 2), top + (int)rows.size() / 2};
}


std::optional<std::vector<DpadPosition>> hunt_path(
    const HuntMap& map, HuntTile from, const std::set<HuntTile>& blocked,
    const std::function<bool(HuntTile tile)>& there
){
    //  Each tile, and the move that leads to it.
    std::map<HuntTile, DpadPosition> seen{{from, DPAD_NONE}};
    std::vector<HuntTile> queue{from};
    for (size_t c = 0; c < queue.size(); c++){
        const HuntTile tile = queue[c];
        if (there(tile)){
            std::vector<DpadPosition> path;
            for (HuntTile back = tile; !(back == from);){
                const DpadPosition move = seen[back];
                path.push_back(move);
                back = back.next(hunt_opposite(move));
            }
            std::reverse(path.begin(), path.end());
            return path;
        }
        for (DpadPosition move : {DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT}){
            const HuntTile next = tile.next(move);
            //  (A rock that is gone is floor: the caller says what blocks.)
            if (map.at(next) == '#' || blocked.contains(next) || seen.contains(next)){
                continue;
            }
            seen[next] = move;
            queue.push_back(next);
        }
    }
    return std::nullopt;
}



HuntMove hunt_watch(
    ConsoleHandle& console, ProControllerContext& context,
    std::function<void(ProControllerContext& context)> buttons
){
    {
        BlackScreenWatcher black(COLOR_RED);
        WhiteDialogWatcher text(COLOR_RED);
        context.wait_for_all_requests();
        const int ret = run_until<ProControllerContext>(console, context, std::move(buttons), {black, text});
        if (ret >= 0){
            context.wait_for_all_requests();
            return ret == 0 ? HuntMove::BATTLE : HuntMove::TEXT;
        }
    }
    //  A battle is decided the moment a step or a turn ends, and the picture
    //  changes from then on until it is black (battle_transition.c). So one
    //  that stands still has no battle coming.
    BlackScreenWatcher black(COLOR_RED);
    WhiteDialogWatcher text(COLOR_RED);
    StableScreenWatcher still(300ms);
    context.wait_for_all_requests();
    switch (wait_until(console, context, 1800ms, {black, text, still})){
    case 0:     return HuntMove::BATTLE;
    case 1:     return HuntMove::TEXT;
    default:    return HuntMove::DONE;
    }
}
HuntMove hunt_step(ConsoleHandle& console, ProControllerContext& context, DpadPosition direction){
    //  A turn takes 8 frames and a step 16. 12 frames held: with a turn before
    //  it the step has begun, and without one there is no second step.
    return hunt_watch(console, context, [=](ProControllerContext& subcontext){
        pbf_press_dpad(subcontext, direction, 200ms, 250ms);
    });
}
HuntMove hunt_turn(ConsoleHandle& console, ProControllerContext& context, DpadPosition direction){
    //  Let go before the 8 frames of the turn are over.
    return hunt_watch(console, context, [=](ProControllerContext& subcontext){
        pbf_press_dpad(subcontext, direction, 67ms, 233ms);
    });
}


std::optional<HuntTile> hunt_look(
    ConsoleHandle& console, ProControllerContext& context,
    const std::string& map, HuntTile expected, int reach, int tries
){
    for (int c = 0; c < tries; c++){
        if (c > 0){
            pbf_wait(context, 500ms);
        }
        context.wait_for_all_requests();
        StableScreenWatcher still(100ms);
        wait_until(console, context, 1000ms, {still});

        VideoSnapshot frame = console.video().snapshot();
        if (!frame){
            continue;
        }
        const ImageViewRGB32 game = extract_box_reference(*frame.frame, GameSettings::instance().GAME_BOX);
        AutoStoryScroll::Screen screen;
        AutoStoryScroll::sample_screen(screen, game.data(), game.bytes_per_row(), game.width(), game.height());
        const AutoStoryPlace::Place place = AutoStoryPlace::find_place(screen, map, expected.x, expected.y, reach);
        if (place.known && place.clear){
            return HuntTile{expected.x + place.x, expected.y + place.y};
        }
        if (c == 0 || c + 1 == tries){
            console.log("Not sure where the player is on " + map + ", from " + expected.words() + ": " + place.summary());
        }
    }
    return std::nullopt;
}



HuntBattle hunt_count_and_run(
    ConsoleHandle& console, ProControllerContext& context, WildHunt& hunt, const HuntCounters& counters, bool shiny
){
    if (shiny){
        counters.shinies++;
    }else{
        counters.encounters++;
    }
    if (hunt.met(shiny)){
        return HuntBattle::SHINY;
    }
    flee_battle(console, context);
    context.wait_for_all_requests();
    return HuntBattle::OVER;
}

HuntBattle hunt_battle(
    ConsoleHandle& console, ProControllerContext& context, WildHunt& hunt, const HuntCounters& counters
){
    bool shiny;
    try{
        shiny = handle_encounter(console, context, true);
    }catch (OperationFailedException&){
        if (!in_overworld(console, context)){
            throw;
        }
        console.log("No battle started. Still on the map.", COLOR_RED);
        counters.errors++;
        return HuntBattle::NONE;
    }
    return hunt_count_and_run(console, context, hunt, counters, shiny);
}

HuntBattle hunt_unclear(
    ConsoleHandle& console, ProControllerContext& context, WildHunt& hunt, const HuntCounters& counters
){
    int seen;
    {
        BattleMenuWatcher menu(COLOR_RED);
        AdvanceBattleDialogWatcher battle_text(COLOR_RED);
        BlackScreenWatcher black(COLOR_RED);
        WhiteDialogWatcher text(COLOR_RED);
        context.wait_for_all_requests();
        seen = wait_until(console, context, 3000ms, {menu, battle_text, black, text});
    }
    switch (seen){
    case 0:
        break;
    case 1:
    case 2:
        console.log("A battle whose start was not seen.", COLOR_ORANGE);
        return hunt_battle(console, context, hunt, counters);
    case 3:
        console.log("A text is on the screen: closing it with B.", COLOR_ORANGE);
        pbf_press_button(context, BUTTON_B, 160ms, 840ms);
        context.wait_for_all_requests();
        return HuntBattle::NONE;
    default:
        return HuntBattle::NONE;
    }

    const ShinyColors colors = look_at_shiny_colors(console, context);
    console.log("At the menu of a battle whose start was not seen. Its colors: " + colors.to_str(), COLOR_ORANGE);
    switch (colors.answer){
    case ShinyColors::Answer::SHINY:
        return hunt_count_and_run(console, context, hunt, counters, true);
    case ShinyColors::Answer::NORMAL:
        return hunt_count_and_run(console, context, hunt, counters, false);
    default:
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "A battle started that the program did not see, and it cannot tell whether this Pokémon is shiny. "
            "The battle is left as it is: look for yourself.",
            console
        );
    }
}



}
}
}
