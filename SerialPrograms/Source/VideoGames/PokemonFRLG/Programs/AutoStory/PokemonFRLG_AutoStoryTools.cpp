/*  Pokemon FRLG Autostory Tools
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Filesystem/Filesystem.h"
#include "Common/Cpp/PrettyPrint.h"
#include "Common/Cpp/Time.h"
#include "Common/Cpp/MemoryUtilization/MemoryUtilization.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/Exceptions/ProgramFinishedException.h"
#include "CommonFramework/GlobalAutoPaths.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonFramework/VideoPipeline/VideoOverlay.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_BattleDialogs.h"
#include "VideoGames/PokemonFRLG/Inference/Dialogs/PokemonFRLG_DialogDetector.h"
#include "VideoGames/PokemonFRLG/Inference/Menus/PokemonFRLG_StartMenuDetector.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_BattlePokemonDetector.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_BattleFaintCheck.h"
#include "VideoGames/PokemonFRLG/Inference/PokemonFRLG_SelectionArrowDetector.h"
#include "VideoGames/PokemonFRLG/Programs/PokemonFRLG_StartMenuNavigation.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Navigation.h"
#include "VideoGames/PokemonFRLG/PokemonFRLG_Settings.h"
#include "AIPlaysAll/AIPlaysAll_CollectionImport.h"
#include "AIPlaysAll/AIPlaysAll_Commentary.h"
#include "AIPlaysAll/AIPlaysAll_ShinyClip.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "PokemonFRLG_AutoStoryWalkTracker.h"
#include "PokemonFRLG_AutoStoryXItems.h"
#include "PokemonFRLG_AutoStoryBirds.h"
#include "PokemonFRLG_AutoStoryBump.h"
#include "PokemonFRLG_AutoStoryMemory.h"
#include "PokemonFRLG_AutoStoryCollection.h"
#include "PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_AutoStoryNewGame.h"
#include "PokemonFRLG_AutoStoryPlace.h"
#include "PokemonFRLG_AutoStoryQuestion.h"
#include "PokemonFRLG_AutoStorySceneText.h"
#include "PokemonFRLG_AutoStorySlowSteps.h"
#include "PokemonFRLG_AutoStorySmallRoom.h"
#include "PokemonFRLG_AutoStoryTools.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{

using namespace std::chrono_literals;


namespace{


//  Gen 3 movement (pokefirered decomp, field_player_avatar.c and
//  event_object_movement.c):
//    - Pressing a direction the player is not moving in, from a standstill,
//      first turns them in place (8 frames). If the direction is still held
//      when the turn is over, they move.
//    - A walking step takes 16 frames, a ledge jump 32 frames (2 tiles), a
//      step while surfing 8 frames (same speed as running), a tile on a
//      spinner 8 frames.
//    - A step up from rock stairs, or down onto them, takes 23 frames
//      (PlayerWalkSlow()): the route marks those, see AutoStorySlowSteps.
//    - The game reads the d-pad when a step finishes. If a direction is
//      held then, the player keeps going that way without stopping.
constexpr double FRAME_MS = 16.74;
constexpr double TURN_FRAMES = 8;
constexpr double WALK_FRAMES = 16;
constexpr double RUN_FRAMES = 8;        //  With the Running Shoes (B held).
constexpr double JUMP_FRAMES = 32;
constexpr double SURF_FRAMES = 8;
constexpr double SPIN_FRAMES = 8;

//  The text of the overworld text box: the inside of its frame, with a
//  margin around the text. (It was 0.080, 0.765, 0.840, 0.175: the first
//  letter and the top of the first line cut off, "WARNING!" not read. The
//  text starts at GBA x = 16, y = 121 of 240 x 160.)
const ImageFloatBox DIALOG_TEXT_BOX(0.040, 0.745, 0.910, 0.205);

//  Something was printed there between two pictures of it, of the same size:
//  one pixel in a thousand is another color (a letter is five of them), by
//  more than the noise of a capture card.
bool text_box_changed(const ImageViewRGB32& before, const ImageViewRGB32& after){
    const size_t width = after.width();
    const size_t height = after.height();
    size_t others = 0;
    for (size_t y = 0; y < height; y++){
        for (size_t x = 0; x < width; x++){
            const Color was(before.pixel(x, y));
            const Color is(after.pixel(x, y));
            const int apart = std::max({
                std::abs((int)was.red() - (int)is.red()),
                std::abs((int)was.green() - (int)is.green()),
                std::abs((int)was.blue() - (int)is.blue()),
            });
            others += apart > 60 ? 1 : 0;
        }
    }
    return others * 1000 > width * height;
}


Milliseconds frames_to_ms(double frames){
    if (frames < 0){
        frames = 0;
    }
    return Milliseconds((int64_t)std::lround(frames * FRAME_MS));
}

const char* dpad_name(DpadPosition direction){
    switch (direction){
    case DPAD_UP:       return "up";
    case DPAD_DOWN:     return "down";
    case DPAD_LEFT:     return "left";
    case DPAD_RIGHT:    return "right";
    default:            return "none";
    }
}


//  One move (a step, a jump, a step on the water) from a standstill,
//  whichever way the player faces.
//
//  Walking (16-frame steps, 32-frame jumps):
//    - Facing that way: the move starts at once. The press is 10 frames,
//      over well before the move ends (frame 16), so the player stops
//      after one move.
//    - Facing another way: the turn ends at frame 8 and the input must
//      still be held then for a move to start. The press is 14 frames;
//      a second move could only start at frame 24.
//    - Not known: 12 frames, which works both ways.
//  Surfing (8-frame steps): already facing that way, 4 frames; otherwise
//  12 (turn, then one step).
void single_move(
    ProControllerContext& context, DpadPosition& facing,
    DpadPosition direction, double move_frames, bool surf
){
    double press;
    if (surf){
        press = facing == direction ? 4 : 12;
    }else if (facing == DPAD_NONE){
        press = 12;
    }else{
        press = facing == direction ? 10 : 14;
    }
    double total = TURN_FRAMES + move_frames + 6;
    pbf_press_dpad(context, direction, frames_to_ms(press), frames_to_ms(total - press));
    facing = direction;
}


//  The new map is fading in: wait until the player can move.
void wait_after_warp(StoryRuntime& rt, MapPreview preview, const char* leg_name){
    switch (preview){
    case MapPreview::FOREST:
        //  The area picture is drawn over the new map: a fade in, 40 to 120
        //  frames, a cross-fade of about 50 frames. The player cannot move
        //  until it is gone (Task_RunMapPreviewScreenForest).
        rt.console.log(std::string("Area picture, waiting for it to go away: ") + leg_name);
        pbf_wait(rt.context, 5000ms);
        break;
    case MapPreview::CAVE:
        //  A full screen picture comes first. Holding B ends it
        //  (Task_MapPreviewScreen_0), then a flash and the map fades in.
        rt.console.log(std::string("Area picture, skipping it with B: ") + leg_name);
        pbf_press_button(rt.context, BUTTON_B, 1500ms, 3500ms);
        break;
    case MapPreview::NONE:
        //  Coming out of a door, the game opens the door, walks the player
        //  one step out and closes it again (Task_ExitDoor), and input is
        //  ignored until that is done.
        pbf_wait(rt.context, 2000ms);
        break;
    }
    rt.context.wait_for_all_requests();
}

//  No warp came at the end of a leg: a text that is up is closed, the map says
//  whether the player stands beside the door, and the tiles back are walked.
//  Returns whether the door is worth another try. "onto": for a warp that is
//  stepped on, which way the step goes from where the player is now. (Below,
//  with the walks.)
bool back_to_the_door(
    StoryRuntime& rt, DpadPosition push, const char* leg_name, DpadPosition* onto = nullptr
);

//  A fade was taken for a warp. A wild battle starts the same way (black,
//  then a new picture), and the step onto the warp tile never brings one
//  (the warp comes first): a battle means the player did not reach the
//  warp. Then it is fought, and the caller tries the warp again.
//  (Victory Road 1F: a battle on the step to the ladder passed for the
//  warp, and the route went on as if on 2F.)
bool battle_instead_of_warp(StoryRuntime& rt, bool dark, const char* leg_name){
    if (dark){
        return false;
    }
    //  (Build 62) Navel Rock and Birth Island have no wild Pokemon in the
    //  game's data (src/data/wild_encounters.json): no battle can take the
    //  place of a warp there. The picture of their stairs passed for a
    //  battle's text box after the fade seven times in the run of build 59
    //  (24 November, LUGIA's way home), each time 3 s to see nothing and 6 s
    //  more to wait for text that did not come.
    if (rt.no_wild_here){
        return false;
    }
    AdvanceBattleDialogWatcher battle_text(COLOR_RED);
    BattleMenuWatcher battle_menu(COLOR_RED);
    rt.context.wait_for_all_requests();
    if (wait_until(rt.console, rt.context, 3000ms, { battle_text, battle_menu }) < 0){
        //  The first text of a wild battle can come later than that: the
        //  Pokemon slides in and cries first. (Icefall Cave, the step onto
        //  the ice that breaks: the text came 3.4 s after the black was
        //  over. The battle passed for the fall, the route went on as if on
        //  the floor below, and it took a load of the save.) The battle's
        //  text box is up from the start, with nothing in it yet: with it
        //  on the screen, wait for the text. A map has no such box, so a
        //  warp does not wait longer than before.
        VideoSnapshot screen = rt.console.video().snapshot();
        BattleDialogDetector battle_box(COLOR_RED);
        if (!screen || !battle_box.detect(screen)){
            return false;
        }
        rt.console.log(
            std::string("The text box of a battle is up after the fade: waiting for its text. ") + leg_name,
            COLOR_ORANGE
        );
        if (wait_until(rt.console, rt.context, 6000ms, { battle_text, battle_menu }) < 0){
            return false;
        }
    }
    rt.console.log(std::string("A wild battle, not the warp: ") + leg_name + ". The warp again after it.", COLOR_ORANGE);
    story_battle(rt, StoryBattleKind::WILD, std::string(leg_name) + " (before the warp)");
    rt.facing = DPAD_NONE;
    return true;
}

//  Hold "direction" from a standstill until the warp starts, then wait
//  until it has finished. Doors, mats and stairs all warp while the
//  direction is held:
//    door:   facing the door, holding toward it      (TryDoorWarp)
//    mat:    standing on it, holding the arrow       (TryArrowWarp)
//    stairs: standing on them, holding sideways      (TryArrowWarp)
//  Released when the screen turns black: a direction still held when the
//  new map comes up can take the player straight back. Stairs are quick,
//  and the player arrives standing on the other stairs (Task_ExitStairs):
//  holding sideways there goes back down.
void take_warp_push(
    StoryRuntime& rt, DpadPosition direction, bool dark, MapPreview preview, const char* leg_name
){
    int ret = -1;
    bool looked = false;
    for (int attempt = 0; attempt < 3; attempt++){
        BlackScreenOverWatcher warp_finished(COLOR_RED);
        BlackScreenWatcher warp_starting(COLOR_RED);
        std::vector<PeriodicInferenceCallback> callbacks;
        callbacks.emplace_back(warp_finished);
        if (!dark){
            //  (Without Flash the screen is black anyway.)
            callbacks.emplace_back(warp_starting);
        }
        rt.context.wait_for_all_requests();
        ret = run_until<ProControllerContext>(
            rt.console, rt.context,
            [&](ProControllerContext& context){
                pbf_press_dpad(context, direction, dark ? 700ms : 1500ms, 0ms);
            },
            callbacks
        );
        if (ret != 0){
            ret = wait_until(rt.console, rt.context, 10000ms, { warp_finished });
        }
        if (ret < 0 && !dark && !looked){
            //  (Once. From the right tile, with nothing that held the player,
            //  a second push does not go either.)
            looked = true;
            if (back_to_the_door(rt, direction, leg_name)){
                attempt--;
                continue;
            }
        }
        if (ret < 0 || !battle_instead_of_warp(rt, dark, leg_name)){
            break;
        }
        ret = -1;
    }
    if (ret < 0){
        if (dark){
            //  Without Flash most of the screen is black, so the end of the
            //  fade may not be seen. Carry on.
            rt.console.log(std::string("Warp not seen on a dark map: ") + leg_name, COLOR_ORANGE);
        }else{
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                std::string("take_warp(): No warp at the end of ") + leg_name +
                ". The player is probably not where the route expects (blocked by an NPC?).",
                rt.console
            );
        }
    }
    wait_after_warp(rt, preview, leg_name);
}

//  The last step landed on a warp tile (ladder, hole, warp pad, cave), or
//  a spinner carries the player onto one.
//  "text": set when no warp came because a text box held the player up (a
//  Pokemon that poison wore out, a sign): it is closed, and the player still
//  stands in front of the warp.
void wait_warp_step(StoryRuntime& rt, bool dark, MapPreview preview, const char* leg_name, bool* text = nullptr){
    BlackScreenOverWatcher warp_finished(COLOR_RED);
    int ret = wait_until(rt.console, rt.context, 10000ms, { warp_finished });
    if (ret < 0 && !dark){
        //  The fade can be over before this looks for it: the watchers of
        //  the run saw the screen change, and by the time they let go, the
        //  black was gone (a short fade, a gate). Then the new map is up.
        VideoSnapshot frame = rt.console.video().snapshot();
        BlackScreenDetector black(COLOR_RED);
        WhiteDialogDetector text_box(COLOR_RED);
        if (text != nullptr && frame && text_box.detect(frame) && story_close_text_on_the_way(rt)){
            rt.console.log(std::string("It was a text box, not the warp: ") + leg_name, COLOR_ORANGE);
            *text = true;
            return;
        }
        if (frame && !black.detect(frame)){
            rt.console.log(std::string("The fade was over before it was watched: ") + leg_name, COLOR_ORANGE);
            ret = 0;
        }
    }
    if (ret < 0){
        if (dark){
            rt.console.log(std::string("Warp not seen on a dark map: ") + leg_name, COLOR_ORANGE);
        }else{
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                std::string("walk_leg(): Stepping onto the warp did not warp: ") + leg_name,
                rt.console
            );
        }
    }
    wait_after_warp(rt, preview, leg_name);
}

//  Take the last step, onto a warp tile. If the step did not happen (the
//  game ignored the input), take it again.
void step_onto_warp(
    StoryRuntime& rt, DpadPosition direction, double frames, bool surf,
    bool dark, MapPreview preview, const char* leg_name
){
    int battles = 0;
    for (int attempt = 0; attempt < 3; attempt++){
        BlackScreenOverWatcher warp_finished(COLOR_RED);
        rt.context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            rt.console, rt.context,
            [&](ProControllerContext& context){
                single_move(context, rt.facing, direction, frames, surf);
                pbf_wait(context, 5000ms);
            },
            { warp_finished }
        );
        rt.facing = direction;
        rt.steps++;
        if (ret == 0){
            if (battle_instead_of_warp(rt, dark, leg_name)){
                //  Not one of the three tries: the step did not go.
                if (battles++ < 3){
                    attempt--;
                }
                continue;
            }
            wait_after_warp(rt, preview, leg_name);
            return;
        }
        if (dark){
            rt.console.log(std::string("Warp not seen on a dark map: ") + leg_name, COLOR_ORANGE);
            wait_after_warp(rt, preview, leg_name);
            return;
        }
        {
            //  A text box keeps the player where they are: no step goes
            //  while it is up. (Tanoby Ruins, 20 December 2026: in front of
            //  the Monean Chamber's door, "A mystic POKeMON is said to
            //  sleep inside here." stayed up through the three steps, then
            //  the failure.) B closes it before the step again.
            VideoSnapshot screen = rt.console.video().snapshot();
            WhiteDialogDetector text_box(COLOR_RED);
            if (screen && text_box.detect(screen)){
                rt.console.log(std::string("A text box is up after the last step of ") + leg_name + ": closing it with B.", COLOR_ORANGE);
                pbf_mash_button(rt.context, BUTTON_B, 1500ms);
                pbf_wait(rt.context, 500ms);
                rt.context.wait_for_all_requests();
            }
        }
        rt.console.log(std::string("No warp after the last step of ") + leg_name + ". Taking the step again.", COLOR_ORANGE);
        if (attempt == 1 && !surf){
            //  Twice: the step may have gone, and led nowhere.
            back_to_the_door(rt, direction, leg_name, &direction);
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        std::string("walk_leg(): Stepping onto the warp did not warp: ") + leg_name +
        ". The player is probably not where the route expects.",
        rt.console
    );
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


//  Wait (a moment at most) until the screen stops changing: menus closed,
//  fades over. A move is measured against the first picture, which must
//  show the map as it is.
void wait_for_still_screen(StoryRuntime& rt){
    StableScreenWatcher stable(100ms);
    rt.context.wait_for_all_requests();
    wait_until(rt.console, rt.context, 1000ms, { stable });
}

//  A computer that stands still for a moment gives no new pictures, and the
//  player walks on: the board holds the button by itself. After the time of
//  two tiles between two pictures (half a second walking, a quarter running),
//  the video can take one tile for another on ground that repeats itself (a
//  forest, a cave).
Milliseconds video_gap(double frames_per_tile){
    return frames_to_ms(2 * frames_per_tile);
}

//  Walks one right after the other: the video of the walk before saw the
//  player stand still at its end (150 ms without the map moving), and the
//  program has done nothing since. Then there is nothing to wait for: the
//  wait for a still screen (at least 100 ms of still pictures, 200 to 250
//  ms with the inference period) only made the gap between the two walks
//  longer. (The logs of 8 to 13 November 2026: between two walks the
//  program took 0.8 seconds, the game needs up to a quarter of that; the
//  pauses added up to 87 minutes of a story.)
//  "Nothing since" is told by the time: any input waited for here lasted
//  longer than STILL_REUSE (the shortest, a turn in place, is 4 frames held
//  and 14 let go), and so did a battle, a menu or a text box. Used up once
//  asked: only the walk right after it profits.
const Milliseconds STILL_REUSE(60);
void story_still_seen(StoryRuntime& rt){
    rt.context.wait_for_all_requests();
    rt.still_seen = current_time();
}
bool story_still_known(StoryRuntime& rt){
    rt.context.wait_for_all_requests();
    const WallClock seen = rt.still_seen;
    rt.still_seen = WallClock::min();
    if (seen == WallClock::min() || current_time() - seen > STILL_REUSE){
        return false;
    }
    rt.still_reused++;
    return true;
}

//  What ended an attempt to walk part of a run.
enum class RunEvent{
    NONE,               //  The input was done.
    SCREEN_CHANGED,     //  The video no longer shows the map (battle, fade, menu).
    BATTLE_START,       //  The screen went black: a battle transition.
    BATTLE_TEXT,        //  Battle text with the advance arrow.
    DIALOG,             //  A text box: a trainer saw the player, or a sign.
};

struct RunAttempt{
    int moves = 0;          //  Moves made.
    int video_moves = 0;    //  Moves the video saw (up to a change of screen).
    int pixels = 0;         //  How far the video saw the map scroll.
    size_t frames = 0;      //  Video frames looked at, and how many of them
    size_t unsure = 0;      //  did not tell the offset well.
    bool measured = false;  //  "moves" was measured on the video.
    bool lost = false;      //  The video lost the map on the way.
    bool lost_early = false;    //  ... so early that no step can have been made then.
    bool on_turn = false;       //  ... on the turn in place before the step.
    bool gap = false;       //  The video missed a part of the run (video_gap()).
    bool black = false;     //  The video lost the map, and then went black.
    RunEvent event = RunEvent::NONE;
    std::string video;      //  What the video tracker saw.
    //  The screen before the run (with the video check), to measure later
    //  how far the run got when something stopped it.
    bool has_start = false;
    AutoStoryScroll::Screen start;
};

//  How many letters a text has.
size_t letters_in(const std::string& text){
    return (size_t)std::count_if(text.begin(), text.end(), [](char c){ return std::isalpha((unsigned char)c) != 0; });
}

//  From a standstill, try to make "moves" moves (steps, jumps) in
//  "direction" as one held input. Stops early if a battle or a text box
//  shows up. With "track", the video tells how many moves were made.
//  "trainer_watch": in the dark, how long to watch after a step where a
//  trainer may see the player.
//  "on_stairs": how many of the moves are walking steps on rock stairs,
//  23 frames each (see AutoStorySlowSteps).
//  "at_a_door": the last move ends in front of a door, or a step before a
//  warp. When the video lost the map on the way, a text box is waited for, or
//  the black of the warp.
RunAttempt attempt_moves(
    StoryRuntime& rt, DpadPosition direction, int moves,
    double frames, int tiles_per_move, bool surf, bool dark, bool track,
    bool battles = false, Milliseconds trainer_watch = Milliseconds(0),
    bool run = false, int on_stairs = 0, bool at_a_door = false
){
    //  Running: B held with the d-pad, 8-frame steps. Single moves walk
    //  (their presses are timed for walking).
    const bool running = run && moves > 1 && !surf && tiles_per_move == 1;
    if (running){
        frames = RUN_FRAMES;
    }
    //  (Legs with rock stairs are not run: the generator's can_run().)
    if (running || surf || tiles_per_move != 1){
        on_stairs = 0;
    }
    BlackScreenWatcher battle_starting(COLOR_RED);
    WalkTracker tracker(direction, frames / tiles_per_move);
    tracker.plan(moves * tiles_per_move * AutoStoryScroll::TILE_PIXELS);
    const Milliseconds gap_from = video_gap(frames / tiles_per_move);
    //  Text boxes count when they appear with the player standing, not when
    //  the place looks like one (the white bottom of the S.S. Anne
    //  corridors), all the time or as it comes into view.
    const WalkTracker* motion = track ? &tracker : nullptr;
    AdvanceBattleDialogDetector battle_text_detector(COLOR_RED);
    TurnsOnWatcher battle_text("BattleTextAppears", battle_text_detector, 250ms, motion);
    WhiteDialogDetector dialog_detector(COLOR_RED);
    TurnsOnWatcher dialog("DialogAppears", dialog_detector, 250ms, motion);

    std::vector<PeriodicInferenceCallback> callbacks;
    std::vector<RunEvent> events;
    if (track){
        //  At the usual 50 ms: every video frame that is looked at has to be
        //  converted first, and doing that for every frame keeps the CPU
        //  busy enough for the video recording to fall behind and use up
        //  the memory. 3 pixels walking between two looks is plenty.
        //  (It never stops the run itself.)
        callbacks.emplace_back(tracker);
        events.push_back(RunEvent::NONE);
    }
    if (!dark){
        //  Without Flash the screen is mostly black anyway.
        callbacks.emplace_back(battle_starting);
        events.push_back(RunEvent::BATTLE_START);
    }else{
        //  In the dark, the battle text is what shows a battle. Elsewhere
        //  the screen goes black first.
        callbacks.emplace_back(battle_text);
        events.push_back(RunEvent::BATTLE_TEXT);
    }
    callbacks.emplace_back(dialog);
    events.push_back(RunEvent::DIALOG);

    DpadPosition facing = rt.facing;
    RunAttempt result;
    if (track){
        if (!story_still_known(rt)){
            wait_for_still_screen(rt);
        }
        VideoSnapshot frame = rt.console.video().snapshot();
        if (frame){
            ImageViewRGB32 game = extract_box_reference(*frame.frame, GameSettings::instance().GAME_BOX);
            AutoStoryScroll::sample_screen(result.start, game.data(), game.bytes_per_row(), game.width(), game.height());
            result.has_start = true;
        }
    }
    rt.context.wait_for_all_requests();
    if (battles && dark && track && moves == 1 && !surf &&
        facing != DPAD_NONE && facing != direction
    ){
        //  Gen 3 also looks for a wild battle when a turn in place is over
        //  (FieldGetPlayerInput(): the player is at a tile center then), not
        //  only at the end of a step. In the dark both look the same on the
        //  video. So turn first, on its own (released before the 8-frame
        //  turn is over), and watch: a battle now means no step.
        WalkTracker turn_tracker(direction, frames / tiles_per_move);
        turn_tracker.stop_when_lost();
        int turned = run_until<ProControllerContext>(
            rt.console, rt.context,
            [&](ProControllerContext& context){
                pbf_press_dpad(context, direction, frames_to_ms(4), frames_to_ms(TURN_FRAMES + 6 - 4));
                pbf_wait(context, 1000ms);
            },
            { turn_tracker }
        );
        rt.facing = direction;
        facing = direction;
        if (turned >= 0 || turn_tracker.tracker().lost()){
            result.video = turn_tracker.tracker().summary();
            result.lost = true;
            result.lost_early = true;
            result.on_turn = true;
            return result;
        }
    }
    //  (single_move() updates "facing" as it presses.)
    const DpadPosition facing_before = facing;
    int ret = run_until<ProControllerContext>(
        rt.console, rt.context,
        [&](ProControllerContext& context){
            if (moves == 1){
                single_move(
                    context, facing, direction,
                    frames + AutoStorySlowSteps::EXTRA_FRAMES * on_stairs, surf
                );
            }else{
                //  Released halfway through the last move: the player stops
                //  at the end of it. Not knowing which way the player faces,
                //  half a turn: within the last move either way. (Steps on
                //  rock stairs take 7 frames more each: 15 frames into a
                //  slow last step then, with 8 to go.)
                double turn = direction == facing ? 0 : (facing == DPAD_NONE ? TURN_FRAMES / 2 : TURN_FRAMES);
                double hold = AutoStorySlowSteps::hold_frames(turn, frames, moves, on_stairs);
                if (running){
                    pbf_controller_state(context, BUTTON_B, direction, {0, 0}, {0, 0}, frames_to_ms(hold));
                    pbf_wait(context, frames_to_ms(frames / 2 + 6));
                }else{
                    pbf_press_dpad(context, direction, frames_to_ms(hold), frames_to_ms(frames / 2 + 6));
                }
            }
        },
        callbacks
    );
    rt.facing = direction;
    //  The player turned first (or may have: facing not known).
    const bool turned = facing_before != direction;

    result.event = ret < 0 ? RunEvent::NONE : events[(size_t)ret];
    if (ret < 0 && battles && track && dark && !tracker.tracker().lost()){
        //  In the dark only a battle starting shows on the video (the whole
        //  screen changes). It must be seen now, at the end of the step
        //  that started it, not in the next try: watch a little longer.
        tracker.stop_when_lost();
        if (trainer_watch > 800ms){
            //  A trainer that saw the player at the end of the step comes
            //  later: the "!", maybe a walk, then its words (a text box
            //  without the advance arrow). Until they show, the player
            //  cannot move, and in the dark a step taken then would look
            //  made.
            if (wait_until(rt.console, rt.context, trainer_watch, { tracker, dialog }) == 1){
                result.event = RunEvent::DIALOG;
            }
        }else{
            wait_until(rt.console, rt.context, 800ms, { tracker });
        }
    }
    //  The picture changed before the video saw any step.
    const bool no_step = tracker.tracker().lost() &&
        std::abs(tracker.tracker().pixels()) < AutoStoryScroll::TILE_PIXELS / 2;
    if (ret < 0 && track && !dark && tracker.tracker().lost() && (battles || (turned && no_step))){
        //  The whole picture changed on the way, where wild battles start:
        //  a battle. It started at the end of a step, and the screen only
        //  goes black after the input is over. The video counted the steps
        //  up to the change.
        //  Or a trainer saw the player: its words come up (a text box
        //  without the advance arrow), and the rest of the run did not
        //  happen.
        //  Or, on a run without grass: the player turned on the grass tile
        //  the run starts from, and Gen 3 also looks for a wild battle when
        //  a turn in place is over (FieldGetPlayerInput()). Then no step
        //  was made.
        BlackScreenWatcher black(COLOR_RED);
        AdvanceBattleDialogWatcher text(COLOR_RED);
        WhiteDialogWatcher words(COLOR_RED);
        if (battles){
            int late = wait_until(rt.console, rt.context, 2500ms, { black, text, words });
            if (late >= 0){
                result.event = late == 0 ? RunEvent::BATTLE_START : (late == 1 ? RunEvent::BATTLE_TEXT : RunEvent::DIALOG);
            }
        }else{
            //  Only the battle text or menu tells: a warp's fade looks like a
            //  battle starting. (5 seconds of looking for the text were not
            //  enough on Route 1: the battle came in the next run.)
            BattleMenuWatcher menu(COLOR_RED);
            if (wait_until(rt.console, rt.context, 8000ms, { text, menu }) >= 0){
                rt.console.log("A wild battle after the turn, before the first step.", COLOR_ORANGE);
                result.event = RunEvent::BATTLE_TEXT;
            }
        }
    }
    if (!track){
        result.moves = moves;
        return result;
    }
    if (ret < 0 && !tracker.tracker().lost()){
        //  The video lags behind the game: keep watching until the player
        //  is seen standing still.
        tracker.stop_when_still(150ms);
        if (at_a_door){
            //  The map lost only now: the look for a text or the black below
            //  starts at once, or the black of a flight of stairs goes by.
            tracker.stop_when_lost();
        }
        int still = wait_until(rt.console, rt.context, 700ms, { tracker });
        if (still < 0 && tracker.tracker().tiles() != moves * tiles_per_move &&
            tracker.last_picture_age() >= gap_from
        ){
            //  No new picture since the middle of the run: the next one
            //  tells where it ended.
            still = wait_until(rt.console, rt.context, 3000ms, { tracker });
        }
        if (still == 0 && !dark && !tracker.tracker().lost() &&
            tracker.tracker().reliable() &&
            tracker.tracker().pixels() % AutoStoryScroll::TILE_PIXELS == 0
        ){
            //  Seen standing, on a whole tile, with every look at the map
            //  clear (a still taken from pictures that did not tell is not
            //  one to build on): the next walk can start at once.
            story_still_seen(rt);
        }
    }
    const AutoStoryScroll::Tracker& t = tracker.tracker();
    //  (In the dark the video does not count the steps anyway.)
    result.gap = !dark && tracker.longest_gap() >= gap_from;
    if (result.gap && result.event == RunEvent::NONE && !dialog.on_at_start()){
        //  A text box may have stopped the player while there was no picture
        //  (a trainer's words, a REPEL that wore off). One that is there
        //  right after the gap is no proof on its own ("dialog" takes it for
        //  scenery that came into view), but with the player standing, one
        //  that stays is asked about.
        WhiteDialogWatcher words(COLOR_RED);
        if (wait_until(rt.console, rt.context, 600ms, { words }) == 0){
            result.event = RunEvent::DIALOG;
        }
    }else if (result.event == RunEvent::NONE && !dark && !dialog.on_at_start() &&
        (t.lost() || std::abs(t.tiles()) < moves * tiles_per_move)
    ){
        //  Or the picture blurred right before the box came, as it does at
        //  every fifth step with a poisoned Pokemon: the map seemed to move
        //  then, and "dialog" took the box for scenery. With words in it, on
        //  a run that came short or that the video lost, it is a text box.
        //  (Fuchsia City, 2 January 2027: FLAREON fainted three steps into
        //  the 14 to the door of the Pokemon Center. The screen that had
        //  changed was taken for the warp, the route went on as from inside,
        //  which was up into the house beside the player, and there it
        //  talked to someone for the nurse and saved the game: no way on
        //  from that save.)
        bool box = false;
        if (at_a_door && t.lost()){
            //  On the last tile the input is over before the box is there.
            BlackScreenWatcher black(COLOR_RED);
            WhiteDialogWatcher words(COLOR_RED);
            const int ret_box = wait_until(rt.console, rt.context, 600ms, { words, black });
            box = ret_box == 0;
            result.black = ret_box == 1;
        }else{
            VideoSnapshot screen = rt.console.video().snapshot();
            box = screen && dialog_detector.detect(screen);
        }
        for (int looks = 0; box && looks < 3; looks++){
            if (looks > 0){
                //  The first letters are still to come.
                rt.context.wait_for(150ms);
            }
            if (letters_in(story_read_page(rt)) >= 4){
                result.event = RunEvent::DIALOG;
                break;
            }
        }
    }
    result.video = t.summary();
    if (result.gap){
        result.video += ", no picture for " + std::to_string(tracker.longest_gap().count()) + " ms";
    }
    result.pixels = t.pixels();
    result.frames = t.frames();
    result.unsure = t.unsure_frames();
    result.lost = t.lost();
    //  A step takes 16 frames (267 ms) from the press, running 8.
    result.lost_early = t.lost() && tracker.lost_at_ms() >= 0 &&
        tracker.lost_at_ms() < (running ? 100 : 200);
    int tiles = t.tiles();
    if (t.lost()){
        //  A battle or a trainer starts after a whole step, but the frames
        //  of its first flash read as half a tile more ("264 px (17 tiles)"
        //  after 16 steps; 35 px after 2, 132 after 8): there, a tile is
        //  counted from 10 px on. And when the last look at the map came a
        //  while before the change, the step it was in was finished (see
        //  AutoStoryScroll::Tracker::tiles_up_to_change()).
        const int counted = t.tiles_up_to_change();
        if (counted != tiles){
            result.video += ", counted as " + std::to_string(counted) + " tiles (screen changed)";
            tiles = counted;
        }
    }
    result.video_moves = std::max(0, (tiles + tiles_per_move / 2) / tiles_per_move);
    if (result.event != RunEvent::NONE){
        //  A battle or a trainer stopped the player. The video saw up to
        //  that moment: the best guess there is, even unsure.
        result.moves = std::max(0, (tiles + tiles_per_move / 2) / tiles_per_move);
        result.measured = t.reliable() && !result.gap;
    }else if (AutoStoryScroll::counts_run(t.lost(), t.reliable(), t.flashes())){
        result.moves = std::max(0, (tiles + tiles_per_move / 2) / tiles_per_move);
        result.measured = true;
        if (result.gap && result.moves != moves){
            //  The video missed a part of it, and nothing stopped the run:
            //  it went on as timed.
            result.moves = moves;
            result.measured = false;
        }
    }else{
        //  The picture changed on the way without a battle (a fade, a text
        //  box), or has too little detail (open water, darkness), or was
        //  lost for a moment and found again (the flash of a poisoned
        //  Pokemon, the name of a place sliding in over a path between
        //  water): the run went on as timed.
        result.moves = moves;
    }
    return result;
}


}   //  namespace



std::string story_shiny_where(){
    const AIPlaysAll::StoryProgress progress = AIPlaysAll::story_progress();
    if (!progress.running || progress.part.empty()){
        return std::string();
    }
    std::string where = progress.chapter > 0
        ? "Chapter " + std::to_string(progress.chapter) + ": " + progress.part
        : progress.part;
    if (progress.step > 0 && progress.step_count > 0){
        where += " (step " + std::to_string(progress.step) + " of " + std::to_string(progress.step_count) + ")";
    }
    return where;
}

void story_shiny_messages(
    StoryRuntime& rt, ProgramEnvironment& env,
    EventNotificationOption& option, const std::string& program
){
    ConsoleHandle& console = rt.console;
    rt.battle.shiny_seen = [&env, &option, &console, program](const std::string& species, const std::string& plan){
        AIPlaysAll::send_shiny_found(
            env, console, option, program, species,
            {{"Where:", story_shiny_where()}, {"What happens:", plan}}
        );
    };
    rt.on_shiny_result = [&env, &option](const std::string& species, bool caught){
        send_program_notification(
            env, option,
            caught ? COLOR_YELLOW : COLOR_ORANGE,
            caught ? "Shiny caught!" : "Shiny not caught",
            AIPlaysAll::shiny_found_fields(species, {{"Where:", story_shiny_where()}}),
            ""
        );
    };
}

void story_note(StoryRuntime& rt, const std::string& text, Color color){
    if (!rt.overlay_notes){
        return;
    }
    rt.console.overlay().add_log(text, color);
}

std::string story_fast_end_summary(const StoryRuntime& rt){
    const uint64_t battles = rt.wild_battles + rt.trainer_battles;
    const uint64_t found = rt.memory.fast_ends;
    std::string line = "Faster battles (experimental): the end of " + std::to_string(found) + " of " +
        std::to_string(battles) + " battles was found by the fade to black";
    if (found > 0){
        line += ", " + std::to_string(rt.memory.fast_end_ms / found) + " ms after it on average";
    }
    line += ". Fades after which the player was not free to move: " +
        std::to_string(rt.memory.fast_end_misses) + ".";
    const uint64_t exp_ends = rt.memory.exp_ends;
    line += " Battles whose end was found right after their last text (EXP of a wild battle, the money of a trainer battle): " + std::to_string(exp_ends);
    if (exp_ends > 0){
        line += ", " + std::to_string(rt.memory.exp_end_ms / exp_ends) + " ms after the last A on average";
    }
    line += "; looks after which the start menu did not open: " + std::to_string(rt.memory.exp_end_misses) + ".";
    return line;
}

std::string story_grass_look_summary(const StoryRuntime& rt){
    std::string line = "Shorter looks in the grass (experimental): " + std::to_string(rt.grass_looks_short) + " of " +
        std::to_string(rt.grass_looks) + " looks after a run along the grass ended early";
    if (rt.grass_looks_short > 0){
        line += ", after " + std::to_string(rt.grass_looks_short_ms / rt.grass_looks_short) + " ms on average";
    }
    line += " (the others took up to " + std::to_string(rt.encounter_check.count()) + " ms).";
    return line;
}

std::string story_scene_end_summary(const StoryRuntime& rt){
    std::string line = "Healed by what is on the screen: " + std::to_string(rt.quick_heals);
    if (rt.quick_heals > 0){
        line += " times, " + std::to_string(rt.quick_heal_ms / rt.quick_heals) + " ms each on average (by the clock: about 16 s)";
    }
    line += "; her YES/NO box not seen: " + std::to_string(rt.quick_heal_misses);
    line += ". Saves ended by the start menu: " + std::to_string(rt.quick_saves);
    if (rt.quick_saves > 0){
        line += ", " + std::to_string(rt.quick_save_ms / rt.quick_saves) + " ms after the YES on average (by the clock: 6 to 7 s)";
    }
    line += ". Scenes whose end was found right after their last text: " + std::to_string(rt.scene_quick_ends);
    if (rt.scene_quick_ends > 0){
        line += ", " + std::to_string(rt.scene_quick_ms / rt.scene_quick_ends) + " ms after the last press on average";
    }
    line += "; looks after which the start menu did not open (the scene went on): " +
        std::to_string(rt.scene_quick_misses) + ".";
    return line;
}

std::string story_still_reuse_summary(const StoryRuntime& rt){
    return "Walks started right after the walk before (no second wait for a still screen, about 0.2 s each): " +
        std::to_string(rt.still_reused) + ".";
}



namespace{

//  A battle ended without its win being read: was it lost? A text of the
//  loss may have been read wrong, but the game then has the player in front
//  of the nurse of the last Pokemon Center, and no battle ends there. (Build
//  0.3.19.5, 23 December 2026: AGATHA won. The program took it for a win,
//  saved in front of the nurse as if it were AGATHA's room, and every start
//  from that save failed on the way to LANCE.)
bool lost_unnoticed(StoryRuntime& rt, StoryBattleKind kind, StoryBattleResult result){
    if (result != StoryBattleResult::WON && result != StoryBattleResult::RAN &&
        result != StoryBattleResult::LEAD_FAINTED
    ){
        return false;
    }
    //  (In the Safari Zone nothing of the player's can faint.)
    if (!rt.memory.menu_seen || rt.memory.win_read || rt.in_safari){
        return false;
    }
    AutoStoryScroll::Screen picture;
    if (!story_take_picture(rt, picture)){
        return false;
    }
    //  (The next walk needs no other wait for a still screen.)
    story_still_seen(rt);
    std::string texts;
    for (const std::string& text : rt.memory.last_texts){
        texts += (texts.empty() ? "\"" : ", \"") + text + "\"";
    }
    AutoStoryPlace::Place place;
    const AutoStoryPlace::Nurse nurse = AutoStoryPlace::nurse_after_loss(picture, &place);
    if (nurse == AutoStoryPlace::Nurse::NONE){
        if (kind == StoryBattleKind::TRAINER){
            rt.console.log("The end of this battle was not read. Its last texts: " + (texts.empty() ? "none" : texts) + ".");
        }
        return false;
    }
    rt.console.log(
        "The battle was lost: the player stands in front of the nurse in " +
        std::string(AutoStoryPlace::nurse_name(nurse)) + " (" + place.summary() +
        "). The text did not tell, the last ones read: " + (texts.empty() ? "none" : texts) + ".",
        COLOR_RED
    );
    return true;
}

//  The battle, for the overview of it on the stream (AIPlaysAll_FightRecap.h).
//  Not one that was run from, and not one whose end was not read: only what
//  was seen is told.
void tell_fight(
    StoryRuntime& rt, StoryBattleKind kind, StoryBattleResult result,
    const std::string& where, size_t faints
){
    using AIPlaysAll::FightRecap::End;
    const StoryBattleMemory& memory = rt.memory;
    End end = End::NONE;
    if (result == StoryBattleResult::LOST){
        end = End::LOST;
    }else if (result == StoryBattleResult::CAUGHT || memory.shiny_caught){
        end = End::CAUGHT;
    }else if ((result == StoryBattleResult::WON || result == StoryBattleResult::LEAD_FAINTED) &&
        memory.win_read && !rt.battle.catch_legendary && !memory.shiny
    ){
        //  (A legendary or shiny one that fainted was meant to be caught: that
        //  is no win.)
        end = End::WON;
    }
    if (end == End::NONE){
        if (result == StoryBattleResult::RAN && memory.menu_seen && kind != StoryBattleKind::TRAINER){
            AIPlaysAll::FightTalk::Moment left;
            left.kind = AIPlaysAll::FightTalk::Kind::LEFT;
            left.wild = true;
            left.foe = memory.fight.foe_out();
            AIPlaysAll::Commentary::fight_talk(std::move(left));
        }
        return;
    }
    AIPlaysAll::FightRecap::Fight fight = memory.fight.finish(end, kind != StoryBattleKind::TRAINER, where);
    fight.own_down = memory.team_fainted.empty() ? std::min<size_t>(faints, 6) : memory.team_fainted.size();
    fight.hp = memory.player_hp;
    if (end == End::CAUGHT){
        const std::string& slug = memory.caught.empty() ? memory.shiny_species : memory.caught;
        for (const AutoStoryDex::SpeciesInfo& info : AutoStoryDex::species()){
            if (slug == info.slug){
                fight.caught = AIPlaysAll::FightRecap::plain_name(info.name);
            }
        }
        if (fight.lost < 0){
            //  (auto_catch() does not read it on the way.)
            fight.hp = -1;
        }
        fight.shiny = memory.shiny;
        fight.big = fight.big || rt.battle.catch_legendary;
        fight.balls = memory.legendary_balls > 0 ? (size_t)memory.legendary_balls : 0;
    }
    AIPlaysAll::Commentary::fight_over(fight);
}

//  The whole party fainted: the player is back at the last Pokemon Center,
//  healed.
void back_at_the_nurse(StoryRuntime& rt){
    rt.lead_fainted = false;
    rt.memory.pp_restored();
    rt.memory.team_down.clear();
    for (double& hp : rt.memory.team_hp){
        hp = -1;
    }
    story_flee_over(rt);
    rt.facing = DPAD_UP;
    rt.whited_out = true;
}

//  Worn out on the way (low on HP, the lead fainted, or no move that
//  does damage has PP left): no more wild fights until the next Pokemon
//  Center. Each one only costs what the trainers ahead need. (Mt. Moon,
//  5 December 2026: the party fainted to a wild PARAS after a long walk
//  of wild fights without PP for VINE WHIP.)
//  (From the POKeDEX chapters on it runs anyway: it is still noted then, as no
//  save is made on the way with a team that is worn out.)
void spare_until_heal(StoryRuntime& rt){
    if (rt.flee_until_heal || (rt.battle.wild_run && !rt.sparing_hp && !rt.always_wild_run) ||
        !(rt.lead_fainted || (rt.memory.player_hp >= 0 && rt.memory.player_hp < 0.35) || low_on_damage_pp(rt.memory))
    ){
        return;
    }
    int left = 0;
    int total = 0;
    const bool few = low_on_damage_pp(rt.memory, &left, &total);
    rt.flee_until_heal = true;
    rt.sparing_hp = false;
    rt.battle.wild_run = true;
    rt.console.log(
        (rt.lead_fainted ? std::string("The lead fainted")
            : few ? "Few attacks left (" + std::to_string(left) + " of " + std::to_string(total) + " PP)"
            : std::string("Low on HP")) +
        ": until the next Pokemon Center, running from wild battles.",
        COLOR_ORANGE
    );
}

}   //  namespace

StoryBattleResult story_battle(
    StoryRuntime& rt, StoryBattleKind kind, const std::string& where,
    bool throw_on_loss
){
    rt.console.log("Battle: " + where);
    if (kind != StoryBattleKind::TRAINER){
        //  The avatar on the stream jumps (AIPlaysAll_Commentary.h).
        AIPlaysAll::Commentary::startle();
    }
    {
        //  And the commentator says that it comes.
        AIPlaysAll::FightTalk::Moment begins;
        begins.kind = AIPlaysAll::FightTalk::Kind::BEGINS;
        begins.wild = kind != StoryBattleKind::TRAINER;
        begins.label = where;
        AIPlaysAll::Commentary::fight_talk(std::move(begins));
    }
    rt.whited_out = false;
    rt.poisoned_out = false;
    rt.battle.shiny_watch = rt.shiny_watch.get();
    //  A shiny takes the next free party slot. Until the whole team is in,
    //  keep the slots the team still needs.
    //  (And the ones ZAPDOS and ARTICUNO will take before the Elite Four.)
    const int keep_for_birds = rt.birds_to_come ? story_bird_places_to_keep(rt.starter, (int)rt.team.size()) : 0;
    rt.battle.shiny_catch = rt.catch_shinies && (
        (rt.party_order_final && keep_for_birds == 0) || (int)rt.team.size() + keep_for_birds + rt.party_extras < 6
    );
    //  The SAFARI BALLs left of the 30 of a Safari Game: what to do in a
    //  battle there goes by them.
    rt.battle.safari_balls_left = rt.in_safari ? std::max(1, 30 - rt.safari_balls_used) : 30;
    const uint64_t lead_faints_before = rt.memory.lead_faints;
    //  "X items instead of training": the plan for this big fight (none for
    //  the others). Cleared after it, also when it throws.
    struct XItems{
        StoryRuntime& rt;
        XItems(StoryRuntime& p_rt, const StoryXItemPlan* plan) : rt(p_rt){
            rt.battle.x_items = plan != nullptr ? plan->items : "";
            rt.battle.x_species = plan != nullptr ? plan->species : "";
        }
        ~XItems(){
            rt.battle.x_items.clear();
            rt.battle.x_species.clear();
        }
    } x_items(rt, kind == StoryBattleKind::TRAINER && rt.x_items ? story_x_item_plan(rt.starter, where) : nullptr);
    if (!rt.battle.x_items.empty()){
        rt.console.log(
            "\"X items instead of training\": " + story_x_item_list(rt.battle.x_items) + " against " +
            rt.battle.x_species + ", while the lead is out and its HP above half.",
            COLOR_BLUE
        );
    }
    StoryBattleResult result = run_story_battle(rt.console, rt.context, kind, rt.battle, rt.memory);
    if (lost_unnoticed(rt, kind, result)){
        result = StoryBattleResult::LOST;
    }
    tell_fight(rt, kind, result, where, (size_t)(rt.memory.lead_faints - lead_faints_before));
    //  The program's count of the bag: the FULL RESTOREs and MAX POTIONs
    //  the battle used.
    if (rt.bag_restores > 0){
        rt.bag_restores = std::max(0, rt.bag_restores - rt.memory.restores_used);
    }
    if (rt.memory.no_heal_items){
        rt.bag_restores = 0;
    }
    if (rt.shiny_watch){
        StoryShinyWatch& watch = *rt.shiny_watch;
        watch.consume();
        if (!rt.warned_no_sound && kind != StoryBattleKind::TRAINER &&
            current_time() - watch.started() > 60s && !watch.has_sound()
        ){
            rt.warned_no_sound = true;
            rt.console.log(
                std::string("No sound comes in from the capture card: shiny Pokemon ") + (
                    GameSettings::instance().SHINY_COLORS
                        ? "are noticed by their colors only. "
                        : "cannot be noticed. "
                ) + "Set the audio input (and turn the game's sound on) to have them caught.",
                COLOR_RED
            );
        }
        if (current_time() - watch.detector_started() > 20min){
            watch.restart();
        }
    }
    if (rt.memory.shiny){
        rt.shinies++;
        const std::string name = rt.memory.shiny_species.empty() ? std::string("Pokemon") : rt.memory.shiny_species;
        if (rt.memory.shiny_caught){
            rt.shinies_caught++;
            rt.shiny_unsaved = true;
            if (rt.collection != nullptr && rt.memory.caught.empty() && !rt.memory.shiny_species.empty()){
                //  Not one the step wanted: the table counts it all the same.
                rt.collection->add_caught(rt.memory.shiny_species, rt.memory.foe_mark == 1, true);
            }
            if (!rt.memory.caught.empty()){
                rt.console.log("The shiny " + name + " is the team member to catch here.", COLOR_BLUE);
            }else if (rt.memory.shiny_to_pc){
                rt.console.log("The shiny " + name + " went to the PC (the party is full).", COLOR_BLUE);
            }else{
                rt.party_extras++;
                rt.console.log(
                    "The shiny " + name + " is in the party, behind the team (" +
                    std::to_string(rt.party_extras) + " besides the team).",
                    COLOR_BLUE
                );
            }
        }else{
            rt.console.log("The shiny " + name + " was not caught. Going on.", COLOR_ORANGE);
        }
        if (rt.on_shiny_result){
            rt.on_shiny_result(rt.memory.shiny_species, rt.memory.shiny_caught);
        }
    }
    //  New to the POKeDEX: the foe's box had no ball mark (the game's
    //  word), or, the mark not read, the POKeDEX page came up.
    const bool new_to_dex = rt.memory.foe_mark == 0 || (rt.memory.foe_mark < 0 && rt.memory.dex_registered);
    if (!rt.memory.owned_by_mark.empty()){
        //  The game had it caught already: wanted no more.
        rt.caught.insert(rt.memory.owned_by_mark);
        if (rt.collection != nullptr){
            rt.collection->at_least(rt.memory.owned_by_mark, 1);
        }
        if (rt.battle.dex_species.erase(rt.memory.owned_by_mark) != 0){
            rt.dex_owned_by_mark++;
        }
    }
    if (result == StoryBattleResult::CAUGHT && !rt.memory.caught.empty() &&
        !rt.memory.nidoran_told && rt.memory.caught.rfind("nidoran", 0) == 0 &&
        (rt.battle.dex_species.count("nidoran-f") != 0 || rt.battle.dex_species.count("nidoran-m") != 0)
    ){
        //  The mark at the end of the name did not tell which of the two
        //  NIDORANs it was, and they read alike: only the ball mark (or the
        //  POKeDEX page) tells that the one caught was a wanted one (not
        //  the other, caught before).
        std::string other = rt.memory.caught == "nidoran-f" ? "nidoran-m" : "nidoran-f";
        if (!new_to_dex){
            rt.console.log("Caught a NIDORAN that was in the POKeDEX already: the other one is still wanted.", COLOR_ORANGE);
            rt.memory.caught.clear();
            if (!rt.memory.shiny_to_pc && !rt.memory.shiny){
                rt.party_extras++;
            }
        }else if (rt.battle.dex_species.count(rt.memory.caught) == 0){
            rt.memory.caught = other;
        }
    }
    if (result == StoryBattleResult::CAUGHT && !rt.memory.caught.empty()){
        if (new_to_dex){
            rt.dex_new_since_load.insert(rt.memory.caught);
        }
        rt.caught.insert(rt.memory.caught);
        const bool for_dex = rt.battle.dex_species.erase(rt.memory.caught) != 0 ||
            rt.memory.caught == rt.memory.dex_by_mark;
        std::string table;
        if (rt.collection != nullptr){
            //  The game's ball mark: one was caught before.
            rt.collection->add_caught(rt.memory.caught, rt.memory.foe_mark == 1, rt.memory.shiny);
            const int needed = rt.collection->needed(rt.memory.caught);
            if (needed > 0){
                table = " The POKeDEX table: " + std::to_string(rt.collection->have(rt.memory.caught)) +
                    " of " + std::to_string(needed) + (rt.collection->shiny_only() ? " shiny." : ".");
            }
            if (for_dex && rt.collecting){
                if (rt.collection->wants(rt.memory.caught)){
                    //  More of it wanted (to evolve): on the list again.
                    rt.battle.dex_species.insert(rt.memory.caught);
                }else{
                    rt.battle.dex_extra.erase(rt.memory.caught);
                }
            }
        }
        if (for_dex){
            rt.dex_catches++;
            if (new_to_dex){
                rt.dex_new++;
            }
            rt.console.log(
                "Caught for the POKeDEX: " + rt.memory.caught +
                (new_to_dex ? " (new)." : " (it was in the POKeDEX already).") + table,
                COLOR_BLUE
            );
            if (!rt.memory.shiny_to_pc && !rt.memory.shiny){
                rt.party_extras++;
            }
        }else{
            rt.console.log("Caught for the team: " + rt.memory.caught + table, COLOR_BLUE);
            //  Wanted no more on the way.
            rt.battle.catch_species.clear();
        }
    }
    rt.safari_balls_used += rt.memory.safari_balls;
    if (rt.memory.safari_over || (rt.in_safari && rt.safari_balls_used >= 30)){
        //  The last SAFARI BALL: the game is over, whether it caught or
        //  not (SafariZone_EventScript_OutOfBalls after the battle).
        rt.safari_over = true;
    }
    if (rt.memory.no_balls){
        rt.no_balls = true;
    }
    if (result == StoryBattleResult::NO_BATTLE){
        rt.console.log("No battle started: " + where, COLOR_ORANGE);
        rt.false_battles++;
        return result;
    }
    if (kind == StoryBattleKind::TRAINER){
        rt.trainer_battles++;
    }else{
        rt.wild_battles++;
    }
    if (rt.overlay_notes){
        const char* outcome = "won";
        Color color = COLOR_WHITE;
        switch (result){
        case StoryBattleResult::WON:            break;
        case StoryBattleResult::RAN:            outcome = "ran away"; break;
        case StoryBattleResult::CAUGHT:         outcome = "caught"; color = COLOR_GREEN; break;
        case StoryBattleResult::LEAD_FAINTED:   outcome = "the lead fainted"; color = COLOR_ORANGE; break;
        case StoryBattleResult::LOST:           outcome = "lost, the party fainted"; color = COLOR_RED; break;
        case StoryBattleResult::NO_BATTLE:      break;
        case StoryBattleResult::OUT_OF_BALLS:   outcome = "no balls left"; color = COLOR_ORANGE; break;
        }
        std::string line = kind == StoryBattleKind::TRAINER
            ? "Trainer battle " + std::to_string(rt.trainer_battles)
            : "Wild battle " + std::to_string(rt.wild_battles);
        line += std::string(": ") + outcome;
        if (result == StoryBattleResult::CAUGHT && !rt.memory.caught.empty()){
            line += " " + rt.memory.caught;
        }
        if (rt.memory.player_hp >= 0 && result != StoryBattleResult::LOST){
            line += ", HP " + std::to_string((int)(rt.memory.player_hp * 100 + 0.5)) + "%";
        }
        story_note(rt, line, color);
        if (rt.memory.shiny){
            story_note(
                rt,
                "A shiny " + (rt.memory.shiny_species.empty() ? std::string("Pokemon") : rt.memory.shiny_species) +
                (rt.memory.shiny_caught ? ": caught!" : ": not caught."),
                COLOR_YELLOW
            );
        }
    }
    if (rt.on_battle){
        rt.on_battle();
    }
    switch (result){
    case StoryBattleResult::LEAD_FAINTED:
        rt.lead_fainted = true;
        break;
    case StoryBattleResult::LOST:
        back_at_the_nurse(rt);
        if (rt.battle.catch_legendary){
            //  The team fainted against the legendary Pokemon: one more try
            //  at it (the save is in front of it), not an error of the
            //  route (Mewtwo: 13 of 29 tries ended so, and the program
            //  stopped after too many "errors").
            rt.legendary_missed = true;
        }
        if (throw_on_loss){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The party fainted (" + where + "). Reloading the last save. "
                "Train the team more (\"Extra levels\") if this keeps happening.",
                rt.console
            );
        }
        break;
    default:
        //  The lead fainted and the battle went on with the next one, to
        //  another end (run from, caught, won): fainted all the same. (17
        //  November: QWILFISH and TENTACRUEL brought the lead down while the
        //  balls flew, the battle ended "ran away", and the visit went on
        //  with whoever was second in the party.)
        if (rt.memory.lead_faints > lead_faints_before){
            rt.console.log("The lead fainted in this battle (it went on with the next of the party).", COLOR_ORANGE);
            rt.lead_fainted = true;
        }
        break;
    }
    if (result != StoryBattleResult::LOST &&
        (kind == StoryBattleKind::WILD || kind == StoryBattleKind::TRAINER)
    ){
        spare_until_heal(rt);
    }
    return result;
}



void story_single_step(StoryRuntime& rt, DpadPosition direction, bool surf){
    single_move(rt.context, rt.facing, direction, surf ? SURF_FRAMES : WALK_FRAMES, surf);
    rt.steps++;
    rt.context.wait_for_all_requests();
}

StoryBattleResult story_grass_run(
    StoryRuntime& rt, DpadPosition direction, int moves,
    StoryBattleKind wild_kind, const std::string& where, bool throw_on_loss,
    int& made, bool& sure, bool run
){
    StoryMemoryScope memory_scope("grass runs");
    const std::string label = where + " (going " + dpad_name(direction) + ")";
    //  Walking, not running: the video counts the tiles, and a battle on
    //  the way stops the player at the end of the step that started it.
    RunAttempt a = attempt_moves(
        rt, direction, moves, WALK_FRAMES, 1, false, false, rt.verify_walking, true,
        Milliseconds(0), run && rt.running && rt.verify_walking
    );
    rt.facing = direction;
    made = a.moves;
    sure = rt.verify_walking && a.measured && !a.lost && a.event == RunEvent::NONE;
    rt.steps += (uint64_t)std::max(0, made);
    if (rt.verify_walking){
        rt.console.log(
            "Grass " + std::string(dpad_name(direction)) + ": " + std::to_string(a.moves) + " of " +
            std::to_string(moves) + (a.measured ? "" : " (video unsure)") + " - " + a.video
        );
    }

    RunEvent event = a.event;
    if (event == RunEvent::NONE && !a.lost){
        //  A battle that starts at the end of the last step shows a moment
        //  later, as after a single step.
        BlackScreenWatcher battle_starting(COLOR_RED);
        AdvanceBattleDialogWatcher battle_started(COLOR_RED);
        WhiteDialogWatcher trainer_talking(COLOR_RED);
        std::vector<PeriodicInferenceCallback> signs{battle_starting, battle_started, trainer_talking};
        //  "Shorter looks in the grass" (experimental). A wild battle is
        //  decided in the frame the step ends, and its transition starts
        //  with the whole picture fading to gray and back twice, a step of
        //  the fade every frame, and goes on changing until the screen is
        //  black (battle_transition.c: CreateIntroTask(0, 0, 2, 2, 2), then
        //  the transition itself). So a screen that does not change for 300
        //  ms has no battle starting. Only after a run the video saw end as
        //  asked, with the player standing still: that is when the picture
        //  can be still at all. (Still: StableScreenWatcher allows the
        //  video's noise and a little movement, a person or a few animated
        //  tiles.) Where much on the screen moves, the look takes as long
        //  as it did.
        //  (Measured over 1,614 runs of the League training: 1,266 ended
        //  without a battle and each waited the whole 1.5 seconds; of the
        //  348 battles, 343 were seen during the run and 5 by this look,
        //  1.3 seconds after the run.)
        StableScreenWatcher nothing_starts(300ms);
        const bool short_look = rt.short_grass_look && sure;
        if (short_look){
            signs.emplace_back(nothing_starts);
            rt.grass_looks++;
        }
        rt.context.wait_for_all_requests();
        const WallClock look_start = current_time();
        int ret = wait_until(rt.console, rt.context, rt.encounter_check, signs);
        if (ret == 0){
            event = RunEvent::BATTLE_START;
        }else if (ret == 1){
            event = RunEvent::BATTLE_TEXT;
        }else if (ret == 2){
            event = RunEvent::DIALOG;
        }else if (ret == 3){
            rt.grass_looks_short++;
            rt.grass_looks_short_ms += (uint64_t)std::chrono::duration_cast<Milliseconds>(current_time() - look_start).count();
            //  300 ms of a still screen: the next run along the grass can
            //  start at once.
            story_still_seen(rt);
        }
    }else if (event == RunEvent::NONE && a.lost){
        event = RunEvent::SCREEN_CHANGED;
    }

    StoryBattleResult result = StoryBattleResult::NO_BATTLE;
    switch (event){
    case RunEvent::BATTLE_START:
    case RunEvent::BATTLE_TEXT:
        result = story_battle(rt, wild_kind, label, throw_on_loss);
        break;
    case RunEvent::DIALOG:{
        bool lost = false;
        if (story_close_text_on_the_way(rt, nullptr, throw_on_loss ? nullptr : &lost)){
            if (lost){
                result = StoryBattleResult::LOST;
            }
            break;
        }
        if (rt.in_safari){
            //  No trainers there: the PA, the Safari Game is over.
            rt.console.log("Text in the Safari Zone: the Safari Game is over.", COLOR_BLUE);
            rt.safari_over = true;
            break;
        }
        result = story_battle(rt, StoryBattleKind::TRAINER, label, throw_on_loss);
        break;
    }
    case RunEvent::SCREEN_CHANGED:{
        //  Maybe a battle is starting (some transitions do not go all black).
        BlackScreenWatcher battle_starting(COLOR_RED);
        AdvanceBattleDialogWatcher battle_text(COLOR_RED);
        BattleMenuWatcher battle_menu(COLOR_RED);
        int ret = wait_until(rt.console, rt.context, 3000ms, { battle_text, battle_menu, battle_starting });
        if (ret >= 0){
            result = story_battle(rt, wild_kind, label, throw_on_loss);
        }else{
            rt.console.log("The screen changed in the grass but no battle came.", COLOR_ORANGE);
        }
        break;
    }
    case RunEvent::NONE:
        break;
    }
    if (result != StoryBattleResult::NO_BATTLE){
        sure = false;
    }
    return result;
}

StoryBattleResult story_checked_step(
    StoryRuntime& rt, DpadPosition direction, bool surf, bool trainer,
    StoryBattleKind wild_kind, const std::string& where,
    bool throw_on_loss, bool* moved
){
    StoryMemoryScope memory_scope("single steps");
    Milliseconds check = trainer ? rt.trainer_check : rt.encounter_check;
    double frames = surf ? SURF_FRAMES : WALK_FRAMES;
    if (moved != nullptr){
        *moved = true;
    }
    const int attempts = moved == nullptr ? 6 : 3;
    for (int attempt = 0; attempt < attempts; attempt++){
        BlackScreenWatcher battle_starting(COLOR_RED);
        AdvanceBattleDialogWatcher battle_started(COLOR_RED);
        WhiteDialogWatcher trainer_talking(COLOR_RED);
        WalkTracker tracker(direction, frames);
        std::vector<PeriodicInferenceCallback> callbacks{battle_starting, battle_started, trainer_talking};
        if (rt.verify_walking){
            callbacks.emplace_back(tracker);
        }
        DpadPosition& facing = rt.facing;
        if (rt.verify_walking){
            wait_for_still_screen(rt);
        }
        rt.context.wait_for_all_requests();
        int ret = run_until<ProControllerContext>(
            rt.console, rt.context,
            [&](ProControllerContext& context){
                single_move(context, facing, direction, frames, surf);
                pbf_wait(context, check);
            },
            callbacks
        );
        rt.facing = direction;
        const AutoStoryScroll::Tracker& t = tracker.tracker();
        if (rt.verify_walking && ret < 0 && (t.lost() || !t.reliable() || t.tiles() != 1)){
            rt.console.log(
                "Step " + std::string(dpad_name(direction)) + " (" + where + "): " + t.summary() +
                (t.reliable() ? "" : ", unsure"),
                COLOR_ORANGE
            );
        }
        //  Not moved: the map did not scroll. (Animated water or flowers,
        //  or someone walking around, do not make it look scrolled.)
        if (ret < 0 && rt.verify_walking && !t.lost() && t.reliable() && t.tiles() == 0){
            //  The step did not happen (the game ignored the input, or
            //  something is in the way). Take it again, so the caller's
            //  idea of where the player is stays right.
            rt.console.log("The step " + std::string(dpad_name(direction)) + " did not happen: " + where + ". Again.", COLOR_ORANGE);
            pbf_wait(rt.context, attempt < 2 ? 300ms : 1500ms);
            continue;
        }
        rt.steps++;
        //  Two steps for one press (the press lasted too long): one back,
        //  after the battle if one started.
        const int extra = rt.verify_walking && t.reliable() && !t.lost() ? t.tiles() - 1 : 0;
        auto step_back = [&](){
            for (int i = 0; i < extra; i++){
                rt.console.log("The step " + std::string(dpad_name(direction)) + " went one tile too far: " + where + ". Stepping back.", COLOR_ORANGE);
                attempt_moves(rt, opposite(direction), 1, frames, 1, surf, false, false);
            }
        };
        if (ret < 0){
            step_back();
            return StoryBattleResult::NO_BATTLE;
        }
        if (ret == 2 && rt.in_safari){
            rt.console.log("Text in the Safari Zone: the Safari Game is over.", COLOR_BLUE);
            rt.safari_over = true;
            return StoryBattleResult::NO_BATTLE;
        }
        bool sign = false;
        bool lost = false;
        if (ret == 2 && story_close_text_on_the_way(rt, &sign, throw_on_loss ? nullptr : &lost)){
            if (lost){
                return StoryBattleResult::LOST;
            }
            if (sign && moved != nullptr && rt.verify_walking && !t.lost() && t.reliable() && t.tiles() == 0){
                //  Against the sign: no step. (AI Plays walks on for the
                //  steps it asked for, and has to hear of it.)
                *moved = false;
                return StoryBattleResult::NO_BATTLE;
            }
            if (sign){
                //  The caller looks where the player is.
                rt.false_battles++;
            }
            step_back();
            return StoryBattleResult::NO_BATTLE;
        }
        StoryBattleKind kind = (ret == 2 || trainer) ? StoryBattleKind::TRAINER : wild_kind;
        StoryBattleResult result = story_battle(
            rt, kind,
            where + " (going " + dpad_name(direction) + ")",
            throw_on_loss
        );
        if (result != StoryBattleResult::LOST){
            step_back();
        }
        return result;
    }
    if (moved != nullptr){
        *moved = false;
        return StoryBattleResult::NO_BATTLE;
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "The player does not move " + std::string(dpad_name(direction)) + ": " + where +
        ". Something is in the way, or the player is not where the route expects.",
        rt.console
    );
}

void story_face(StoryRuntime& rt, DpadPosition direction){
    if (direction == DPAD_NONE || rt.facing == direction){
        return;
    }
    //  Release before the 8-frame turn is over: the player turns without
    //  stepping. (If they already faced that way, the press would start a
    //  step - but what they face is in the way, so they stay.)
    pbf_press_dpad(rt.context, direction, frames_to_ms(4), frames_to_ms(14));
    rt.context.wait_for_all_requests();
    rt.facing = direction;
}



bool story_take_picture(StoryRuntime& rt, AutoStoryScroll::Screen& picture){
    if (!rt.verify_walking){
        return false;
    }
    if (!story_still_known(rt)){
        wait_for_still_screen(rt);
    }
    VideoSnapshot frame = rt.console.video().snapshot();
    if (!frame){
        return false;
    }
    ImageViewRGB32 game = extract_box_reference(*frame.frame, GameSettings::instance().GAME_BOX);
    AutoStoryScroll::sample_screen(
        picture,
        game.data(), game.bytes_per_row(),
        game.width(), game.height()
    );
    return true;
}

bool story_offset_from(
    StoryRuntime& rt, const AutoStoryScroll::Screen& picture, const std::string& where,
    int& dx, int& dy, AutoStoryScroll::Screen& now, int max_tiles
){
    if (!story_take_picture(rt, now)){
        return false;
    }
    AutoStoryScroll::TileOffset offset = AutoStoryScroll::tile_offset(picture, now, max_tiles);
    rt.console.log("Position check (" + where + "): " + offset.summary());
    if (!offset.clear){
        return false;
    }
    dx = offset.x;
    dy = offset.y;
    return true;
}


bool story_detour_point(StoryRuntime& rt, const std::string& where, const std::string& place){
    if (!rt.chat_detour_inline || !rt.chat_detour_here || !rt.chat_detour_waiting){
        return false;
    }
    //  The Safari Zone counts the steps, and its game ends where it ends.
    if (rt.in_safari || !rt.verify_walking){
        return false;
    }
    if (!rt.chat_detour_waiting()){
        return false;
    }
    const WallClock start = current_time();
    if (!rt.chat_detour_here(where, place)){
        return false;
    }
    //  (For "What failed": the part that is under way did not lose this time.)
    const std::chrono::milliseconds took = std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - start);
    rt.part_from += took;
    rt.detour_time += took;
    return true;
}

bool story_back_to_spot(
    StoryRuntime& rt, const AutoStoryScroll::Screen& spot, DpadPosition facing, const std::string& where
){
    const std::string label = where + " (back from the detour)";
    try{
        story_back_to_overworld(rt, label);
        //  What Claude's last move left is not known here.
        rt.facing = DPAD_NONE;
        bool turned = false;
        for (int attempt = 0; attempt < 8; attempt++){
            int dx = 0;
            int dy = 0;
            AutoStoryScroll::Screen now;
            if (!story_offset_from(rt, spot, label, dx, dy, now, 6)){
                rt.console.log(label + ": the spot is not on the screen (or the video does not tell).", COLOR_ORANGE);
                return false;
            }
            if (dx == 0 && dy == 0){
                if (facing == DPAD_NONE || turned){
                    rt.facing = facing;
                    rt.console.log(label + ": the player stands where the detour started.", COLOR_BLUE);
                    return true;
                }
                //  A short press turns the player; if they faced that way
                //  already, it may take a step instead: the next look sees
                //  it, a step back, and the press is a turn then.
                story_face(rt, facing);
                turned = true;
                continue;
            }
            turned = false;
            //  The player stands (dx, dy) tiles from the spot: walk the
            //  other way, the longer way first; the other way first if that
            //  does not move.
            const DpadPosition across = dx > 0 ? DPAD_LEFT : DPAD_RIGHT;
            const DpadPosition along = dy > 0 ? DPAD_UP : DPAD_DOWN;
            DpadPosition order[2] = {
                std::abs(dx) >= std::abs(dy) ? across : along,
                std::abs(dx) >= std::abs(dy) ? along : across,
            };
            bool moved_any = false;
            for (DpadPosition direction : order){
                const int tiles = (direction == across) ? std::abs(dx) : std::abs(dy);
                for (int k = 0; k < tiles; k++){
                    bool moved = true;
                    const StoryBattleResult result = story_checked_step(
                        rt, direction, false, false, StoryBattleKind::WILD, label, false, &moved
                    );
                    if (result == StoryBattleResult::LOST){
                        return false;   //  At a Pokemon Center now.
                    }
                    if (!moved){
                        break;
                    }
                    moved_any = true;
                    if (result != StoryBattleResult::NO_BATTLE){
                        break;          //  Look again after the battle.
                    }
                }
                if (moved_any){
                    break;
                }
            }
            if (!moved_any){
                rt.console.log(label + ": something is in the way back to the spot.", COLOR_ORANGE);
                return false;
            }
        }
    }catch (OperationFailedException& e){
        rt.console.log(label + ": " + e.message(), COLOR_ORANGE);
        return false;
    }
    return false;
}



namespace{

//  Walk one run of a leg, making sure all its moves happen: missing moves
//  (the game ignored the input, an NPC was in the way, a battle stopped the
//  player) are made again, moves too many are walked back.
//  "scene_at_end": the last move lands on a script trigger, so a text box
//  or a change of screen right at the end is the scene starting (the next
//  step takes care of it), not a battle.
//  "warp_at_end": the leg ends by pushing into a door or onto a mat. If the
//  screen fades right at the end, the warp already started (the input
//  lasted a little long). Returns true then.
//  "warp_step_next": after this run, one more step goes onto a warp tile
//  (LegEnd::WARP_STEP). If the run already went that one tile further and
//  the screen changed at its end, the warp came during the run: returns
//  true then, and that step is not taken.
//  A trainer that came up to the player stays where it stopped and no
//  longer wanders (trainer_see.c: SetTrainerMovementType()), and it may
//  stand in the way: a picnicker or bird keeper on the walkways of Route 13.
//  Walk around it: a step aside, past it, and back into line. With one move
//  left (the trainer stands on the tile where the route turns), only a step
//  aside the way the route turns next gets past: then that next run is one
//  shorter ("next_reduce"). Is that side shut too, then around the outside of
//  the corner, to that same tile. Returns the moves of this run made that way
//  (0: no way around).
int walk_around(
    StoryRuntime& rt, DpadPosition direction, int remaining,
    DpadPosition next_direction, uint16_t& next_reduce
){
    const bool across = direction == DPAD_LEFT || direction == DPAD_RIGHT;
    DpadPosition sides[2] = {across ? DPAD_UP : DPAD_LEFT, across ? DPAD_DOWN : DPAD_RIGHT};
    if (next_direction == sides[1]){
        std::swap(sides[0], sides[1]);
    }
    auto moved = [](const RunAttempt& a, int moves){
        return a.event == RunEvent::NONE && !a.lost && a.measured && a.moves == moves;
    };
    for (DpadPosition side : sides){
        if (remaining < 2 && side != next_direction){
            continue;
        }
        RunAttempt aside = attempt_moves(rt, side, 1, WALK_FRAMES, 1, false, false, true);
        if (!moved(aside, 1)){
            if (aside.event != RunEvent::NONE || aside.lost){
                return 0;   //  Something else came up: back to the usual way.
            }
            continue;
        }
        const int ahead = std::min(remaining, 2);
        rt.console.log(
            std::string("Trying to walk around: one step ") + dpad_name(side) + ", then " + dpad_name(direction) + ".",
            COLOR_ORANGE
        );
        RunAttempt past = attempt_moves(rt, direction, ahead, WALK_FRAMES, 1, false, false, true);
        if (moved(past, ahead)){
            if (remaining < 2){
                rt.console.log(
                    std::string("Walked around someone in the way: ") + dpad_name(side) + ", then " +
                    dpad_name(direction) + ". The next run is one shorter.",
                    COLOR_ORANGE
                );
                next_reduce = 1;
                return 1;
            }
            RunAttempt back = attempt_moves(rt, opposite(side), 1, WALK_FRAMES, 1, false, false, true);
            if (moved(back, 1)){
                rt.console.log(
                    std::string("Walked around someone in the way: ") + dpad_name(side) + ", " +
                    dpad_name(direction) + " 2, back.",
                    COLOR_ORANGE
                );
                return 2;
            }
            if (back.event != RunEvent::NONE || back.lost){
                return 0;
            }
            //  The way back onto the route is shut: not someone in the way
            //  but a wall, and the player is not where the route thinks.
            //  Back to where this started, so that stays known.
            rt.console.log("No way back onto the route there. Back to where the player was.", COLOR_ORANGE);
            attempt_moves(rt, opposite(direction), ahead, WALK_FRAMES, 1, false, false, true);
            attempt_moves(rt, opposite(side), 1, WALK_FRAMES, 1, false, false, true);
            return 0;
        }
        //  Not that way: back to where it started.
        if (past.event != RunEvent::NONE || past.lost){
            return 0;
        }
        if (past.moves > 0){
            attempt_moves(rt, opposite(direction), past.moves, WALK_FRAMES, 1, false, false, true);
        }
        attempt_moves(rt, opposite(side), 1, WALK_FRAMES, 1, false, false, true);
    }

    //  The trainer stands on the corner, and a fence is on its inside: past
    //  the trainer on the outside, up beside them, and onto the first tile
    //  of the next run. (The pier of Route 13, 30 December 2026: SEBASTIAN on
    //  the corner, the railing above the player. 10 tries, three recoveries,
    //  and back to the save.)
    if (remaining != 1 || (next_direction != sides[0] && next_direction != sides[1])){
        return 0;
    }
    const std::pair<DpadPosition, int> outside[] = {
        {opposite(next_direction), 1},
        {direction, 2},
        {next_direction, 2},
        {opposite(direction), 1},
    };
    rt.console.log("Trying to walk around: past the outside of the corner.", COLOR_ORANGE);
    std::vector<std::pair<DpadPosition, int>> made;
    for (const auto& [way, tiles] : outside){
        RunAttempt part = attempt_moves(rt, way, tiles, WALK_FRAMES, 1, false, false, true);
        if (moved(part, tiles)){
            made.emplace_back(way, tiles);
            continue;
        }
        if (part.event != RunEvent::NONE || part.lost){
            return 0;
        }
        //  Shut there too: back the way the player came.
        if (part.moves > 0){
            made.emplace_back(way, part.moves);
        }
        for (auto iter = made.rbegin(); iter != made.rend(); ++iter){
            attempt_moves(rt, opposite(iter->first), iter->second, WALK_FRAMES, 1, false, false, true);
        }
        return 0;
    }
    rt.console.log(
        "Walked around someone in the way: past the outside of the corner. The next run is one shorter.",
        COLOR_ORANGE
    );
    next_reduce = 1;
    return 1;
}

//  The end of a leg's last run is in front of its door (or on its mat or
//  stairs), and there was no warp. Where does the player stand, by the map?
//  Beside that tile: back onto it. Returns whether the door is worth another
//  try: the player went back onto the tile, or stands there and a text box or
//  a battle had been in the way.
//  (A count that is a tile off is mostly put right on the next run, which
//  does not go then. Not where that run goes as well, a column further.
//  Fuchsia City, 29 December 2026: "Ran right: 16 of 16 (video unsure) - 240
//  px (15 tiles)", one up, and the push up at the Pokemon Center was against
//  its sign beside the door. Five Island, 1 January 2027: the same out of the
//  water. Both took a load of the save.)
bool back_to_the_door(StoryRuntime& rt, DpadPosition push, const char* leg_name, DpadPosition* onto){
    const int warp_x = push == DPAD_LEFT ? -1 : (push == DPAD_RIGHT ? 1 : 0);
    const int warp_y = push == DPAD_UP ? -1 : (push == DPAD_DOWN ? 1 : 0);
    auto nearer = [](int tiles){ return tiles > 0 ? tiles - 1 : (tiles < 0 ? tiles + 1 : 0); };

    bool disturbed = false;
    for (int look = 0; look < 3; look++){
        //  The sign's text is over the map.
        {
            VideoSnapshot screen = rt.console.video().snapshot();
            WhiteDialogDetector text_box(COLOR_RED);
            if (screen && text_box.detect(screen)){
                rt.console.log(std::string("No warp, and a text box is up: closing it with B. ") + leg_name, COLOR_ORANGE);
                pbf_mash_button(rt.context, BUTTON_B, 1500ms);
                pbf_wait(rt.context, 500ms);
                rt.context.wait_for_all_requests();
                disturbed = true;
            }
        }
        AutoStoryScroll::Screen now;
        if (rt.run_end_map.empty() || !story_take_picture(rt, now)){
            return disturbed;
        }
        const AutoStoryPlace::Place place = AutoStoryPlace::find_place(now, rt.run_end_map, rt.run_end_x, rt.run_end_y);
        rt.console.log(
            "No warp. Place on the map: expected " + rt.run_end_map + " (" + std::to_string(rt.run_end_x) + ", " +
            std::to_string(rt.run_end_y) + "), the player is " + place.summary(),
            COLOR_ORANGE
        );
        if (!place.clear || (place.x == 0 && place.y == 0)){
            return disturbed;
        }
        int x = place.x;
        int y = place.y;
        if (x == warp_x && y == warp_y){
            //  On the warp itself, and no one stays on that tile of this map:
            //  it is the same tile of the next one, which looks alike, and
            //  the fade was not seen. (Navel Rock's stairs.) Off it and onto
            //  it again is the way back.
            return false;
        }
        //  Along the wall first, then toward it. Where that is shut, or the
        //  warp itself is in between, the other way around. A ladder or a
        //  hole takes the player from any side: no need to go around it.
        const int along = push == DPAD_LEFT || push == DPAD_RIGHT ? 1 : 0;
        bool shut[2] = {false, false};
        bool look_again = false;
        while (x != 0 || y != 0){
            int axis = -1;
            bool last_step = false;
            for (int way : {along, 1 - along}){
                const int next_x = way == 0 ? nearer(x) : x;
                const int next_y = way == 1 ? nearer(y) : y;
                const bool on_warp = next_x == warp_x && next_y == warp_y;
                if ((next_x == x && next_y == y) || shut[way] || (on_warp && onto == nullptr)){
                    continue;
                }
                axis = way;
                last_step = on_warp;
                break;
            }
            if (axis < 0){
                rt.console.log(std::string("The way back to the door is shut: ") + leg_name, COLOR_ORANGE);
                return false;
            }
            const DpadPosition direction = axis == 0
                ? (x > 0 ? DPAD_LEFT : DPAD_RIGHT)
                : (y > 0 ? DPAD_UP : DPAD_DOWN);
            if (last_step){
                *onto = direction;
                return true;
            }
            const RunAttempt step = attempt_moves(
                rt, direction, 1, WALK_FRAMES, 1, false, false, true, !rt.no_wild_here
            );
            if (step.event != RunEvent::NONE){
                //  A battle, a trainer or a sign. The step may have gone or
                //  not: look again after it.
                if (step.event == RunEvent::BATTLE_START || step.event == RunEvent::BATTLE_TEXT){
                    story_battle(rt, StoryBattleKind::WILD, std::string(leg_name) + " (on the way back to the door)");
                }else if (!story_close_text_on_the_way(rt)){
                    story_battle(rt, StoryBattleKind::TRAINER, std::string(leg_name) + " (on the way back to the door)");
                }
                rt.facing = DPAD_NONE;
                disturbed = true;
                look_again = true;
                break;
            }
            if (step.lost){
                rt.console.log(std::string("The way back to the door does not go: ") + leg_name, COLOR_ORANGE);
                return false;
            }
            if (step.moves != 1){
                shut[axis] = true;
                continue;
            }
            (axis == 0 ? x : y) = nearer(axis == 0 ? x : y);
            shut[0] = false;
            shut[1] = false;
        }
        if (!look_again){
            return true;
        }
    }
    rt.console.log(std::string("The way back to the door was stopped three times: ") + leg_name, COLOR_ORANGE);
    return false;
}

//  The run before stopped by a battle where the video could not tell how far
//  it got, and this one does not move from its first tile: the player is
//  likely one tile off along the run before (Pokemon Tower 6F, in the fog:
//  "2 of 5" counted when a GASTLY came, one more taken after it, and the run
//  down hit a grave). A step back along it, or one more, and this run's way:
//  the one that moves puts the player back on the route. Returns whether it
//  did (one move of this run made). "short_first": more along the run
//  before is tried first (it likely ended short), up to "short_tiles" tiles,
//  a tile at a time. (Route 10, out of the water after Zapdos, 13 December
//  2026: "Ran left: 13 of 13 (video unsure) - 176 px (11 tiles), screen
//  changed"; the player stood 2 tiles short, above the fence, and one step
//  more did not reach the gap. 3 times from the same save.)
bool step_back_onto_route(StoryRuntime& rt, DpadPosition direction, bool short_first, int short_tiles){
    const DpadPosition before = rt.last_run_direction;
    auto went = [](const RunAttempt& a){
        return a.event == RunEvent::NONE && !a.lost && a.moves == 1;
    };
    const DpadPosition ways[2] = {
        short_first ? before : opposite(before),
        short_first ? opposite(before) : before,
    };
    for (DpadPosition way : ways){
        const int reach = way == before && short_first ? std::clamp(short_tiles, 1, 3) : 1;
        int aside_made = 0;
        for (int tile = 1; tile <= reach; tile++){
            RunAttempt aside = attempt_moves(rt, way, 1, WALK_FRAMES, 1, false, false, true);
            if (!went(aside)){
                if (aside.event != RunEvent::NONE || aside.lost){
                    return false;
                }
                break;
            }
            aside_made++;
            RunAttempt on = attempt_moves(rt, direction, 1, WALK_FRAMES, 1, false, false, true);
            if (went(on)){
                rt.console.log(
                    std::string("The run before was ") + std::to_string(tile) +
                    (tile == 1 ? " tile" : " tiles") + " off: " + std::to_string(tile) +
                    (tile == 1 ? " step " : " steps ") + dpad_name(way) +
                    ", and now " + dpad_name(direction) + " goes.",
                    COLOR_ORANGE
                );
                rt.steps++;
                return true;
            }
            if (on.event != RunEvent::NONE || on.lost){
                return false;
            }
        }
        if (aside_made > 0){
            attempt_moves(rt, opposite(way), (uint16_t)aside_made, WALK_FRAMES, 1, false, false, true);
        }
    }
    return false;
}

//  Walks "count" steps of "run", from its step "first" on (the ones before
//  it are made already: a walk around someone took them).
bool walk_run(
    StoryRuntime& rt, const StoryLeg& leg, const StoryRun& run, uint16_t count,
    bool track, bool scene_at_end, bool warp_at_end, const std::string& where,
    DpadPosition next_direction, uint16_t& next_reduce, uint16_t first = 0,
    bool warp_step_next = false
){
    //  For the next run: this one, and whether it may have ended one tile
    //  off (see StoryRuntime::last_run_off).
    const int off_before = rt.last_run_off;
    const DpadPosition direction_before = rt.last_run_direction;
    int off = 0;
    struct LastRun{
        StoryRuntime& rt;
        DpadPosition direction;
        int& off;
        ~LastRun(){
            rt.last_run_direction = direction;
            rt.last_run_off = off;
        }
    } last_run{rt, run.direction, off};
    bool stepped_back = false;
    bool taken_as_made = false;
    //  The last try of this run that moved: how often the video was unsure.
    size_t moved_unsure = 0;
    size_t moved_frames = 0;
    const bool surf = run.kind == RunKind::SURF || run.kind == RunKind::SURF_CHECKED;
    const double frames = run.kind == RunKind::JUMP ? JUMP_FRAMES : (surf ? SURF_FRAMES : WALK_FRAMES);
    const int tiles_per_move = run.kind == RunKind::JUMP ? 2 : 1;
    const bool approach = run.kind == RunKind::APPROACH;
    const bool trainer = run.kind == RunKind::CHECKED_TRAINER || approach;
    const bool encounters = run.kind == RunKind::CHECKED || run.kind == RunKind::SURF_CHECKED || trainer;
    const StoryBattleKind battle_kind = trainer ? StoryBattleKind::TRAINER : StoryBattleKind::WILD;
    const std::string label = where + " (going " + dpad_name(run.direction) + ")";

    //  On an approach, a battle is the trainer to talk to: it saw the
    //  player, walked up, and now stands in the way of the rest of the leg.
    auto trainer_came = [&](StoryBattleResult result){
        if (!approach || result == StoryBattleResult::NO_BATTLE){
            return false;
        }
        rt.console.log("The trainer came to the player. The leg ends here: " + label, COLOR_BLUE);
        rt.trainer_came = true;
        rt.facing = leg.face;
        return true;
    };
    if (!track && encounters){
        //  No video check: one step at a time, watching for a battle after each.
        for (uint16_t i = 0; i < count; i++){
            StoryBattleResult result = story_checked_step(
                rt, run.direction, surf, trainer, StoryBattleKind::WILD,
                where + " step " + std::to_string(i + 1) + "/" + std::to_string(count)
            );
            if (approach){
                rt.approach_made++;
            }
            if (trainer_came(result)){
                return false;
            }
        }
        return false;
    }

    //  In the dark (no Flash) the video cannot see the steps, only that the
    //  screen changes when a battle starts, and the battle text comes long
    //  after the input is over. Where battles can start, one step at a
    //  time then: a battle starts at the end of a step, so the count stays
    //  right.
    const bool one_by_one = leg.dark && encounters && track;

    int remaining = count;
    int not_moving = 0;
    const uint64_t battles_at_start = rt.trainer_battles + rt.wild_battles;
    bool walked_around = false;
    int recoveries = 0;     //  the recoveries below, before the player does not move is given up
    std::string recovered;  //  what they did, for the failure
    int box_talks = 0;      //  text boxes without the arrow taken for someone talking
    int no_progress = 0;    //  tries in a row that did not move, whatever stopped them
    //  The look after a stop that was not clear, but whose best offset was
    //  further than the count: how many moves more it said (0: none).
    int look_more = 0;

    //  (22 December 2026) Where the player really stands, by the map (see
    //  AutoStoryPlace), when the count of this run or of one before it may
    //  be off: the video says how far the player went, and a tile it gets
    //  wrong stays wrong until something is in the way. A place that is off
    //  is put right here: tiles along the run change what is left of it,
    //  tiles beside it are walked back.
    enum class Looked{
        UNCLEAR,    //  The picture does not tell: go on as before.
        RIGHT,      //  The player is where the route expects.
        CORRECTED,  //  The player was somewhere else, and no longer is.
    };
    int corrections = 0;
    //  Stopped at the right place: someone or something is in the way.
    bool place_right = false;
    //  Steps to put the place right. Returns how many went. "disturbed":
    //  something else came up on the way.
    bool disturbed = false;
    auto correct_by = [&](DpadPosition direction, int tiles){
        for (int i = 0; i < tiles; i++){
            RunAttempt step = attempt_moves(
                rt, direction, 1, surf ? SURF_FRAMES : WALK_FRAMES, 1, surf, false, true, encounters
            );
            if (step.event == RunEvent::BATTLE_START || step.event == RunEvent::BATTLE_TEXT){
                story_battle(rt, battle_kind, label);
            }else if (step.event == RunEvent::DIALOG && !story_close_text_on_the_way(rt)){
                story_battle(rt, StoryBattleKind::TRAINER, label);
                rt.facing = DPAD_NONE;
            }
            if (step.event != RunEvent::NONE || step.lost){
                disturbed = true;
                return i;
            }
            if (step.moves != 1){
                return i;
            }
        }
        return tiles;
    };
    //  "reach": how many tiles around the run are looked at.
    auto look_at_place = [&](int reach = AutoStoryPlace::DEFAULT_REACH){
        //  (On the water too since 30 December 2026: with a shore or a rock in
        //  view the map tells there as well. Surfing around Route 21 in the
        //  real game: 815 of 825 looks clear, none of them wrong. Open water
        //  all around does not tell.)
        if (!track || leg.dark || approach || run.kind == RunKind::JUMP ||
            rt.run_end_map.empty() || corrections >= 3
        ){
            return Looked::UNCLEAR;
        }
        auto step_x = [](DpadPosition d){ return d == DPAD_LEFT ? -1 : (d == DPAD_RIGHT ? 1 : 0); };
        auto step_y = [](DpadPosition d){ return d == DPAD_UP ? -1 : (d == DPAD_DOWN ? 1 : 0); };
        const int dx = step_x(run.direction);
        const int dy = step_y(run.direction);
        //  (A walk around someone made the first steps of the next run.)
        const int x = rt.run_end_x - dx * remaining + step_x(next_direction) * (int)next_reduce;
        const int y = rt.run_end_y - dy * remaining + step_y(next_direction) * (int)next_reduce;
        AutoStoryScroll::Screen now;
        if (!story_take_picture(rt, now)){
            return Looked::UNCLEAR;
        }
        //  Anywhere on this run and up to "reach" tiles around it, not only near the
        //  expected tile: when the computer missed a part of the run, the
        //  count is off by all of that. (Indigo Plateau, 27 December 2026: the
        //  player stood at the end of a run of 9 that was counted as 0. Up to
        //  4 tiles from its start nothing fitted better than 0.191; on that
        //  tile the map fits exactly.)
        const AutoStoryPlace::Place place = AutoStoryPlace::find_place_on_run(
            now, rt.run_end_map, x, y, dx, dy, (int)count - remaining, remaining, reach
        );
        rt.console.log(
            "Place on the map: expected " + rt.run_end_map + " (" + std::to_string(x) + ", " + std::to_string(y) +
            "), the player is " + place.summary()
        );
        if (!place.clear){
            return Looked::UNCLEAR;
        }
        if (place.x == 0 && place.y == 0){
            return Looked::RIGHT;
        }
        const int along = place.x * dx + place.y * dy;
        const int left = remaining - along;
        if (scene_at_end && left <= 0){
            //  On or past the trigger, and no scene came: that is not so.
            return Looked::UNCLEAR;
        }
        corrections++;
        disturbed = false;
        const int aside = dx != 0 ? place.y : place.x;
        if (aside != 0){
            const DpadPosition way = dx != 0
                ? (aside > 0 ? DPAD_UP : DPAD_DOWN)
                : (aside > 0 ? DPAD_LEFT : DPAD_RIGHT);
            const int tiles = std::abs(aside);
            rt.console.log(
                "The player is " + std::to_string(tiles) + (tiles == 1 ? " tile" : " tiles") +
                " beside the route. Going back onto it: " + dpad_name(way) + ".",
                COLOR_ORANGE
            );
            const int went = correct_by(way, tiles);
            if (went < tiles){
                rt.console.log(
                    "Only " + std::to_string(went) + " of " + std::to_string(tiles) + " went.",
                    COLOR_ORANGE
                );
                //  (Looked at again when the run does not go.)
                if (went == 0 && !disturbed){
                    return Looked::UNCLEAR;
                }
            }
        }
        if (along != 0){
            rt.console.log(
                "The player is " + std::to_string(std::abs(along)) + (std::abs(along) == 1 ? " tile " : " tiles ") +
                (along > 0 ? "further" : "less far") + " than counted: " + std::to_string(std::max(0, left)) +
                " to go, not " + std::to_string(remaining) + ".",
                COLOR_ORANGE
            );
            remaining = std::max(0, left);
            if (left < 0){
                //  Past the end of the run.
                const int went = correct_by(opposite(run.direction), -left);
                if (went < -left){
                    rt.console.log(
                        "Only " + std::to_string(went) + " of " + std::to_string(-left) + " steps back went.",
                        COLOR_ORANGE
                    );
                }
            }
        }
        return Looked::CORRECTED;
    };

    while (remaining > 0){
        //  After a try that did not move at all, one move at a time: if the
        //  video is wrong about it, little harm is done.
        const int moves = not_moving > 0 || one_by_one ? 1 : remaining;
        //  Running: only with the video check (it measures the run), on the
        //  plain and the encounter tiles of a leg that allows it.
        const bool running = rt.running && track && leg.run && moves > 1 &&
            (run.kind == RunKind::WALK || run.kind == RunKind::CHECKED);
        //  The steps of this try on rock stairs (23 frames each, not 16).
        const int on_stairs = surf || run.kind == RunKind::JUMP
            ? 0
            : AutoStorySlowSteps::slow_steps(run.slow, std::max(0, (int)first + ((int)count - remaining)), moves);
        RunAttempt a = attempt_moves(
            rt, run.direction, moves, frames, tiles_per_move, surf, leg.dark, track, encounters,
            trainer ? rt.trainer_check : Milliseconds(0), running, on_stairs,
            (warp_at_end || (warp_step_next && rt.no_wild_here)) && moves == remaining
        );
        if (track){
            rt.console.log(
                std::string(running ? "Ran " : "Walked ") + dpad_name(run.direction) + ": " +
                std::to_string(a.moves) + " of " + std::to_string(moves) +
                (a.measured ? "" : " (video unsure)") +
                (on_stairs > 0 ? " (" + std::to_string(on_stairs) + " on stairs)" : std::string()) +
                " - " + a.video
            );
        }
        int made = a.moves;
        if (scene_at_end && a.gap && a.event == RunEvent::DIALOG && moves == remaining){
            //  The video missed a part of the way to the trigger, and there
            //  is a text box: the scene's.
            made = moves;
        }
        if (leg.dark && !a.measured && (a.event != RunEvent::NONE || a.lost)){
            //  The step was made: battles and trainers start at its end.
            //  Unless the screen changed before it could be over: then it
            //  was the step before.
            made = a.lost_early ? 0 : moves;
            if (a.on_turn){
                rt.console.log("The screen changed on the turn (a battle can start after a turn too): no step.", COLOR_ORANGE);
            }else if (a.lost_early){
                rt.console.log("The screen changed right away: this step did not happen.", COLOR_ORANGE);
            }
        }
        //  The video saw no move at all and could not tell (the picture
        //  fading), yet the run was taken as timed: where wild Pokemon are,
        //  that is a battle starting. On the water its first fades to gray
        //  do not go black for a while, and a battle starts on the turn in
        //  place too: no step then. (Five Island's Water Labyrinth, 20
        //  December 2026: "Walked down: 2 of 2 (video unsure) - 0 px, 10
        //  unsure", the battle seen only on the next run; the route went
        //  on 2 tiles too high and never reached the TOGEPI egg's
        //  gentleman.) A look for the battle before the run counts.
        if (a.event == RunEvent::NONE && !a.lost && !a.measured && made > 0 &&
            encounters && track && !leg.dark && a.video_moves == 0 &&
            std::abs(a.pixels) < AutoStoryScroll::TILE_PIXELS / 2 &&
            !(warp_at_end && remaining == made) && !(scene_at_end && remaining == made)
        ){
            BlackScreenWatcher battle_starting(COLOR_RED);
            AdvanceBattleDialogWatcher battle_text(COLOR_RED);
            BattleMenuWatcher battle_menu(COLOR_RED);
            WhiteDialogWatcher dialog(COLOR_RED);
            rt.context.wait_for_all_requests();
            const int ret = wait_until(
                rt.console, rt.context, 3000ms,
                { battle_starting, battle_text, battle_menu, dialog }
            );
            if (ret >= 0){
                rt.console.log(
                    "No move seen, and a battle (or text) came: the run did not get its " +
                    std::to_string(made) + (made == 1 ? " move." : " moves."),
                    COLOR_ORANGE
                );
                made = 0;
                a.event = ret == 3 ? RunEvent::DIALOG : RunEvent::BATTLE_START;
            }
        }
        const bool too_far =
            made > moves && a.measured && !scene_at_end &&
            a.pixels >= (moves * tiles_per_move) * AutoStoryScroll::TILE_PIXELS + AutoStoryScroll::TILE_PIXELS * 3 / 4;
        //  The video counted more than the run has, and that is not believed
        //  as it is: the map is asked at the end of the run. (Five Island, 30
        //  December 2026: "Walked right: 2 of 1 - 27 px", one short of the 28
        //  for a step back. It was a second step, the way down from there ended
        //  at a roof 25 tiles too early, and it took a load of the save.)
        bool maybe_too_far = made > moves && a.measured && !scene_at_end;
        if (too_far && a.unsure * 10 > a.frames){
            //  A whole tile more, seen on a picture that often did not
            //  tell: a repeating ground fooling the video, not a step too
            //  many (Cinnabar, on the way to the Pokemon Center: 8 of 7 with
            //  11 frames of 52 unsure, and the step back left the player
            //  beside the door).
            rt.console.log("The video says one too far, but it was often unsure on the way. Not stepping back.", COLOR_ORANGE);
            made = moves;
        }else if (too_far && made - moves > 1){
            //  More than one tile too many cannot come from an input held a
            //  little too long (a tile is a quarter of a second): the video
            //  is off (Route 7 into Celadon City: "22 of 18", and four steps
            //  back put the player beside the Pokemon Center's door).
            rt.console.log(
                "The video says " + std::to_string(made - moves) + " too far, more than an input held too long can "
                "make: the video is off. Not stepping back.",
                COLOR_ORANGE
            );
            made = moves;
        }else if (too_far){
            //  One too many (the input lasted too long): step back. Only
            //  when the video saw most of that extra step: 89 px for a run
            //  of 5 (80 px) rounds to 6, but on a floor with little detail
            //  (Koga's gym) that is the video being off, and stepping back
            //  then puts the player beside the route.
            int back = made - moves;
            rt.console.log("Walked " + std::to_string(back) + " too far. Stepping back.", COLOR_ORANGE);
            for (int i = 0; i < back; i++){
                attempt_moves(rt, opposite(run.direction), 1, frames, tiles_per_move, surf, leg.dark, false);
            }
            made = moves;
            //  If the video was wrong (172 px for 10 on Pokemon Tower 3F,
            //  and the run after it hit a wall), that left the player one
            //  short.
            off = 1;
            maybe_too_far = false;
        }
        if (made > 0){
            moved_unsure = a.unsure;
            moved_frames = a.frames;
        }
        made = std::min(made, moves);
        remaining -= made;
        rt.steps += (uint64_t)made * (uint64_t)tiles_per_move;

        if (scene_at_end && remaining == 0){
            if (a.event != RunEvent::NONE){
                rt.console.log("On the trigger: the scene starts.");
            }
            return false;
        }
        //  Lost without a battle, a text or the black of the warp.
        const bool lost_at_door = warp_at_end && remaining == 0 && a.lost && !a.black && a.event == RunEvent::NONE;
        //  The name of a place that slides in covers the map's corner for two
        //  seconds (Route 15, 2 January 2027: on the right tile, fit 0.731):
        //  a second look when it is gone, if no black of a warp comes first.
        auto black_comes = [&](){
            BlackScreenWatcher black(COLOR_RED);
            return wait_until(rt.console, rt.context, 2500ms, { black }) >= 0;
        };
        auto still_at_door = [&](){
            return look_at_place() != Looked::UNCLEAR || (!black_comes() && look_at_place() != Looked::UNCLEAR);
        };
        if (lost_at_door && (a.gap || !encounters) && still_at_door()){
            //  The video missed the run, or the picture changed on the way (a
            //  poisoned Pokemon), and the map of before is still there: no
            //  warp yet. (Until 2 January 2027 only after a part without a
            //  picture. All 15 warps "started" at the end of a run in the
            //  logs of five stories were none, and took 10 seconds each.)
            continue;
        }
        if (warp_at_end && remaining == 0 && a.event != RunEvent::DIALOG &&
            (a.event == RunEvent::BATTLE_START || a.lost)
        ){
            if (encounters){
                //  A wild battle on the last step looks the same as the
                //  warp: see whether battle text comes.
                AdvanceBattleDialogWatcher battle_text(COLOR_RED);
                BattleMenuWatcher battle_menu(COLOR_RED);
                if (wait_until(rt.console, rt.context, 4000ms, { battle_text, battle_menu }) >= 0){
                    rt.console.log("A battle on the last step before the warp.", COLOR_ORANGE);
                    story_battle(rt, battle_kind, label);
                    return false;
                }
                if (lost_at_door && !a.gap && still_at_door()){
                    continue;
                }
            }
            rt.console.log("The warp started at the end of the run.");
            return true;
        }
        //  The run went one tile further than timed, onto the warp tile the
        //  leg's last step was to go onto, and the screen changed at its
        //  end without a battle: that was the warp. Taking the step then
        //  walks on in the new map, and no warp comes. (Route 16, the way
        //  to the HM02 house, 14 December 2026: "Ran up: 7 of 7 (video
        //  unsure) - 128 px (8 tiles), screen changed", then three steps up
        //  out of the gate on the other side, "Stepping onto the warp did
        //  not warp".)
        //  Where no wild Pokemon can come (Navel Rock), nothing but the
        //  warp changes the screen at the end of a whole run: the run seen
        //  to its end is enough. (HO-OH, 20 December 2026: "Ran up: 18 of
        //  18 (video unsure) - 290 px, screen changed", the warp the step
        //  after; three more steps up in the room beyond, and "Stepping
        //  onto the warp did not warp" twice, the segment left out.)
        const int warp_min_pixels = rt.no_wild_here
            ? moves * AutoStoryScroll::TILE_PIXELS - AutoStoryScroll::TILE_PIXELS / 4
            : (moves + 1) * AutoStoryScroll::TILE_PIXELS - AutoStoryScroll::TILE_PIXELS / 4;
        if (warp_step_next && remaining == 0 && made == moves && a.event == RunEvent::NONE &&
            a.lost && !a.measured && !leg.dark && !surf && tiles_per_move == 1 &&
            std::abs(a.pixels) >= warp_min_pixels &&
            std::abs(a.pixels) < (moves + 2) * AutoStoryScroll::TILE_PIXELS - AutoStoryScroll::TILE_PIXELS / 4
        ){
            //  The picture also changes for a moment at every fifth step with a
            //  poisoned Pokemon. After a real warp nobody stands on the very
            //  tile before it.
            AutoStoryScroll::Screen now;
            for (int look = 0; look < 2 && !a.black && !rt.run_end_map.empty(); look++){
                if ((look > 0 && black_comes()) || !story_take_picture(rt, now)){
                    break;
                }
                const AutoStoryPlace::Place place = AutoStoryPlace::find_place(
                    now, rt.run_end_map, rt.run_end_x, rt.run_end_y
                );
                if (place.clear && place.x == 0 && place.y == 0){
                    rt.console.log("The picture changed, and the player still stands a step before the warp.", COLOR_ORANGE);
                    return false;
                }
                if (place.clear){
                    break;
                }
            }
            rt.console.log(
                "The run went one tile further, onto the warp, and the screen changed: the warp came during the run.",
                COLOR_ORANGE
            );
            rt.steps++;
            return true;
        }

        if (one_by_one && a.lost && a.event == RunEvent::NONE){
            //  The dark screen changed: a battle is starting.
            rt.console.log("The screen changed in the dark: a battle?", COLOR_ORANGE);
            a.event = RunEvent::BATTLE_START;
        }
        //  The picture changed before the video saw any move (on frames that
        //  showed the map well): no step was made, on a run without grass
        //  too. A battle or a trainer only starts at a tile's center, after
        //  a whole step or after the turn in place (Gen 3 looks for a wild
        //  battle then too, FieldGetPlayerInput()), and a step scrolls the
        //  map from its first frames. (Route 1: "left: 1 of 1 (video
        //  unsure) - 0 px, 7 frames, screen changed" counted as made, then
        //  a battle; a tile off from there, the route went up the wrong
        //  column into a wall in Viridian City. Earlier logs: the same 17
        //  times, each time a battle or a trainer right after.)
        const bool no_step_at_all = a.lost && a.video_moves == 0 &&
            std::abs(a.pixels) < AutoStoryScroll::TILE_PIXELS / 2 &&
            a.unsure * 2 < a.frames;
        int not_seen = 0;       //  moves that were timed, and taken as not made here
        if (a.event == RunEvent::NONE && a.lost && (encounters || no_step_at_all) && track && !leg.dark &&
            !(warp_at_end && remaining == 0) && !(scene_at_end && remaining == 0)
        ){
            //  The picture changed where wild battles start, but no battle
            //  showed yet: some battle transitions do not go all black, and
            //  the battle text comes seconds later. The run did not go on
            //  as timed then: the video counted the moves up to the change
            //  (the Mansion: 5 counted as 6, and the route went up the
            //  wrong column).
            const int seen = std::min(a.video_moves, moves);
            if (seen != made){
                rt.console.log(
                    "The screen changed on the way: " + std::to_string(seen) + " moves seen, not " +
                    std::to_string(made) + " as timed.",
                    COLOR_ORANGE
                );
                not_seen = made - seen;
                remaining += not_seen;
                rt.steps -= (uint64_t)not_seen * (uint64_t)tiles_per_move;
                made = seen;
            }
            a.event = RunEvent::SCREEN_CHANGED;
        }

        StoryBattleResult battle = StoryBattleResult::NO_BATTLE;
        //  The text of a sign: that is what the player walked against. (Or
        //  the REPEL's: then the same move goes the next time.)
        bool sign_closed = false;
        switch (a.event){
        case RunEvent::BATTLE_START:
        case RunEvent::BATTLE_TEXT:
            battle = story_battle(rt, battle_kind, label);
            break;
        case RunEvent::DIALOG:
            //  The REPEL wore off, or a sign: the walk goes on.
            if (story_close_text_on_the_way(rt)){
                sign_closed = true;
                break;
            }
            if (scene_at_end && a.lost && !a.measured && remaining == 1){
                //  The picture changed on the last step onto the trigger: a
                //  few pixels of it were not seen any more.
                rt.console.log("On the trigger: the scene starts.");
                rt.steps += (uint64_t)tiles_per_move;
                return false;
            }
            //  A trainer saw the player (or a sign or person talks). In
            //  FRLG the player does not turn to the trainer
            //  (TrainerSeeFunc_PrepareToEngage()).
            battle = story_battle(rt, StoryBattleKind::TRAINER, label);
            break;
        case RunEvent::SCREEN_CHANGED:{
            //  Maybe a battle is starting. Give it a moment to show.
            BlackScreenWatcher battle_starting(COLOR_RED);
            AdvanceBattleDialogWatcher battle_text(COLOR_RED);
            BattleMenuWatcher battle_menu(COLOR_RED);
            WhiteDialogWatcher dialog(COLOR_RED);
            std::vector<PeriodicInferenceCallback> callbacks{battle_text, battle_menu, dialog};
            if (!leg.dark){
                callbacks.emplace_back(battle_starting);
            }
            int ret = wait_until(rt.console, rt.context, 3000ms, callbacks);
            if (ret == 2 && story_close_text_on_the_way(rt)){
                sign_closed = true;
            }else if (ret == 2){
                battle = story_battle(rt, StoryBattleKind::TRAINER, label);
            }else if (ret >= 0){
                battle = story_battle(rt, battle_kind, label);
            }else if (not_seen > 0 && !surf && run.kind != RunKind::JUMP){
                //  Nothing in the game stopped the run then: it was the video
                //  that missed it. The board holds the button by itself, so
                //  the run went on as timed. The looks below check that.
                //  (Indigo Plateau, 27 December 2026: the computer stood still
                //  for a second, "Walked down: 9 of 9 (video unsure) - 0 px, 5
                //  frames, screen changed" was counted as 0, and from the end
                //  of the run the player was sent 9 tiles further, against a
                //  pillar, until the failure. Route 10, 13 December 2026: the
                //  same with a run of 2, and the route went on 2 tiles beside
                //  the gap in the fence.)
                rt.console.log(
                    "The screen changed but no battle came: nothing stopped the run. Counting " +
                    std::to_string(not_seen) + (not_seen == 1 ? " move" : " moves") + " that the video did not show.",
                    COLOR_ORANGE
                );
                made += not_seen;
                remaining -= not_seen;
                rt.steps += (uint64_t)not_seen * (uint64_t)tiles_per_move;
                a.event = RunEvent::NONE;
            }else{
                rt.console.log("The screen changed but no battle came. Walking on.", COLOR_ORANGE);
            }
            break;
        }
        case RunEvent::NONE:
            break;
        }

        //  Something stopped the run. The video saw up to that moment, but
        //  the step under way then was still finished. Now that the player
        //  stands still again, compare with the screen before the run.
        //  (Also when the video was sure of its count: a battle's first
        //  frames can pass for a step. Pokemon Tower 5F, 29 December 2026: two
        //  trainers on one run, "1 of 7" counted at the second one and no
        //  step made, both looks after the battle unclear. The run ended a
        //  tile short, the way down was shut there, and the next trainer had
        //  come to stand on the tile of the route itself: no way back to it,
        //  and it took a load of the save.)
        bool unsure_stop = a.event != RunEvent::NONE;
        //  Or the picture changed on the way and nothing came of it (a
        //  place's name sliding in after a door, a fade): the run was taken
        //  as timed, and a timed run often comes up a tile short. Look the
        //  same way. (Cinnabar Island, 11 December 2026: out of the Pokemon
        //  Center "Ran right: 7 of 7 (video unsure) - 107 px, screen
        //  changed" where every other time it was 6 of 7 and one more step;
        //  the run up then hit the Mart, 3 times from the same save.)
        //  Or the video missed a part of the run (see video_gap()).
        const bool timed_after_change = a.event == RunEvent::NONE && (a.lost || a.gap) && !a.measured &&
            made == moves && track && !leg.dark && !surf && run.kind != RunKind::JUMP;
        if (timed_after_change){
            unsure_stop = true;
        }
        if ((a.event != RunEvent::NONE || timed_after_change) && a.has_start && !leg.dark){
            const int dx = run.direction == DPAD_LEFT ? -1 : (run.direction == DPAD_RIGHT ? 1 : 0);
            const int dy = run.direction == DPAD_UP ? -1 : (run.direction == DPAD_DOWN ? 1 : 0);
            //  The run stopped after "made" moves as seen: the real count
            //  is at most one more, so the check looks only that far. (A
            //  long run stopped early, up or down, was never checked: "2 of
            //  14" on Cerulean Cave B1F was really 1, and the route went on
            //  a row too low into a wall.) Unless the video missed a part of
            //  it: anywhere on the run then.
            const int reach = ((a.gap ? moves : std::min(moves, made + 1)) + 1) * tiles_per_move;
            AutoStoryScroll::Screen now;
            AutoStoryScroll::TileOffset offset;
            bool looked = false;
            for (int look = 0; look < 2 && reach <= (dx != 0 ? 10 : 6); look++){
                //  Unclear: a second look a little later. (Victory Road: a
                //  battle on a one-step walk after a turn, the video unsure,
                //  the look after the battle unclear; the walk went on a
                //  tile too far and the STRENGTH boulder was not there.)
                if (look > 0){
                    if (offset.clear){
                        break;
                    }
                    rt.context.wait_for(700ms);
                }
                if (!story_take_picture(rt, now)){
                    break;
                }
                offset = AutoStoryScroll::tile_offset_along(a.start, now, dx, dy, reach);
                rt.console.log(std::string("After the stop, the run got: ") + offset.summary() + (look > 0 ? " (second look)" : ""));
                looked = true;
            }
            if (looked){
                const int tiles = offset.x * dx + offset.y * dy;
                //  Not clear, but the best offset stands far out: a part of
                //  the screen differs from before the run (whatever changed
                //  the screen on the way may still show), the rest tells.
                //  (Route 10 after Zapdos, 13 December 2026: "Ran left: 2 of
                //  2 (video unsure) - 6 px, screen changed", taken as no
                //  step; the look said "(-2, 0) tiles, mismatch 15.0, margin
                //  30.4 - unclear" twice, the 2 tiles were walked again, and
                //  2 tiles too far the run down missed the gap in the fence.)
                if (offset.likely){
                    unsure_stop = false;
                }
                look_more = 0;
                if (!offset.likely && tiles > 0 && tiles % tiles_per_move == 0 &&
                    tiles / tiles_per_move > made && tiles / tiles_per_move <= moves
                ){
                    look_more = tiles / tiles_per_move - made;
                }
                if (offset.likely && tiles >= 0 && tiles % tiles_per_move == 0 && tiles / tiles_per_move <= moves){
                    const int real = tiles / tiles_per_move;
                    if (real != made){
                        rt.console.log(
                            "Walked " + std::to_string(real) + " instead of " + std::to_string(made) +
                            (offset.clear ? "." : " (the look after the stop was not clear, but it stood out)."),
                            COLOR_ORANGE
                        );
                        remaining += made - real;
                        made = real;
                    }
                }
            }
        }
        if (unsure_stop && timed_after_change){
            //  Still not known: a timed run likely ended a tile short. The
            //  next run, if it does not move from its first tile, tries more
            //  along this one first (step_back_onto_route()): as many as the
            //  video saw fewer whole tiles than timed, 1 at least. (Route 10:
            //  13 timed, 176 px = 11 seen, and the player was 2 short.)
            const int seen_tiles = (std::abs(a.pixels) + AutoStoryScroll::TILE_PIXELS / 2) /
                AutoStoryScroll::TILE_PIXELS / tiles_per_move;
            off = std::clamp(made - seen_tiles, 1, 3);
            rt.console.log(
                std::string(a.lost ? "The screen changed" : "The video stood still") +
                " on the way and the look after it did not tell: maybe " +
                std::to_string(off) + (off == 1 ? " tile" : " tiles") + " short.",
                COLOR_ORANGE
            );
        }else if (unsure_stop){
            //  The rest of the run went on from where the player really
            //  was. A stop the video was not sure of was finished by one more
            //  step: likely one too far. One it was sure of and yet wrong
            //  about counted a step that was not made (above): one short.
            off = a.measured ? 1 : -1;
        }

        if (approach){
            rt.approach_made = (uint16_t)(rt.approach_made + made);
        }
        if (trainer_came(battle)){
            return false;
        }
        //  The look after a stop did not tell, and there is more to go: the map
        //  now, before the rest of the run starts from a tile that is a guess.
        //  Where the map does not tell either (the fog of the Tower over an even
        //  floor), "off" stays, and it is asked again at the end of the run.
        const bool stop_not_known = unsure_stop && !timed_after_change && remaining > 0;
        //  Over water the waves mostly keep the video from counting, and the run
        //  went by the clock: whether the player is at its end is asked every
        //  time. A trainer that saw the player on the way stops them there, and
        //  nothing of it shows before the "!" and the few tiles up to the player
        //  are over. (Route 21, 29 December 2026: the swimmer JACK saw the player
        //  after 6 of 18 tiles down, and his words came in the next run. That one
        //  ended against him, and there was no water to SURF on where the route
        //  had it: a load of the save.)
        bool timed_on_water = surf && track && !leg.dark && remaining == 0 && made > 0 &&
            a.event == RunEvent::NONE && !a.measured;
        if (timed_on_water){
            //  (A wild battle from the last tile shows late: two fades to gray,
            //  and the black screen up to two seconds after the step. That is
            //  its only sign for the step onto the shore below, so it must not
            //  go by unseen in the wait for a still picture.)
            StableScreenWatcher stable(100ms);
            BlackScreenWatcher battle_starting(COLOR_RED);
            rt.context.wait_for_all_requests();
            const int ret = wait_until(rt.console, rt.context, 1000ms, { stable, battle_starting });
            bool words = false;
            if (ret != 1 && !scene_at_end){
                //  A text box is a still picture as well, and with one on it the
                //  map does not tell. The words of someone who stopped the player
                //  on the way can come up just as the run ends, too late for the
                //  look during the run.
                WhiteDialogDetector text_box(COLOR_RED);
                VideoSnapshot screen = rt.console.video().snapshot();
                if (screen && text_box.detect(screen)){
                    WhiteDialogWatcher dialog(COLOR_RED);
                    words = wait_until(rt.console, rt.context, 600ms, { dialog }) == 0;
                }
            }
            StoryBattleResult at_end = StoryBattleResult::NO_BATTLE;
            if (ret == 1){
                rt.console.log("A battle at the end of the run on the water.", COLOR_ORANGE);
                at_end = story_battle(rt, battle_kind, label);
            }else if (words){
                rt.console.log("Someone talks at the end of the run on the water.", COLOR_ORANGE);
                if (!story_close_text_on_the_way(rt)){
                    at_end = story_battle(rt, StoryBattleKind::TRAINER, label);
                }
            }else if (ret == 0){
                story_still_seen(rt);
            }else{
                timed_on_water = false;
            }
            if (trainer_came(at_end)){
                return false;
            }
        }
        if (timed_on_water || maybe_too_far || (off != 0 && (remaining == 0 || a.gap || stop_not_known))){
            //  The end of the run by a count that may be off: the map tells,
            //  before the next run starts from the wrong tile. (Route 10
            //  after Zapdos: 2 tiles too far left, and the run down missed
            //  the gap in the fence.)
            //  Also halfway, when the video missed a part of what was walked
            //  before something stopped the run: the count can be off by all
            //  of that part.
            Looked looked;
            do{
                looked = look_at_place();
            }while (looked == Looked::CORRECTED);
            if (looked == Looked::RIGHT){
                off = 0;
            }
        }
        if (made == 0){
            no_progress++;
            if (no_progress >= 15){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "walk_leg(): The player does not get any further: " + label +
                    ", " + std::to_string(remaining) + " of " + std::to_string(count) + " moves left.",
                    rt.console
                );
            }
        }else{
            no_progress = 0;
            if (a.event == RunEvent::NONE && !a.lost){
                look_more = 0;
            }
        }

        if (made == 0 && (a.event == RunEvent::NONE || sign_closed)){
            //  Someone talking stops the player too. A text box that was
            //  there from the start is not noticed while walking.
            VideoSnapshot screen = rt.console.video().snapshot();
            BattleMenuDetector battle_menu(COLOR_RED);
            AdvanceBattleDialogDetector battle_text(COLOR_RED);
            if (screen && (battle_menu.detect(screen) || battle_text.detect(screen))){
                //  A battle that started unseen (in the dark).
                rt.console.log("A battle is on.", COLOR_ORANGE);
                if (trainer_came(story_battle(rt, battle_kind, label))){
                    return false;
                }
                continue;
            }
            AdvanceWhiteDialogDetector talking(COLOR_RED);
            WhiteDialogDetector text_box(COLOR_RED);
            const bool arrow = screen && talking.detect(screen);
            //  A trainer's first words have no advance arrow. (A few tries:
            //  some places look like a text box, like the white bottom of
            //  the S.S. Anne corridors.)
            const bool box = !arrow && box_talks < 3 && screen && text_box.detect(screen);
            if ((arrow || box) && story_close_text_on_the_way(rt)){
                rt.facing = DPAD_NONE;
            }else if (arrow || box){
                if (box){
                    box_talks++;
                }
                rt.console.log("Someone is talking.", COLOR_ORANGE);
                StoryBattleResult talked = story_battle(rt, StoryBattleKind::TRAINER, label);
                //  The last input came while the player could not move: it
                //  may not have turned them.
                rt.facing = DPAD_NONE;
                if (trainer_came(talked)){
                    return false;
                }
                continue;
            }
            not_moving++;
            if (not_moving == 2 || not_moving == 4 || not_moving == 7){
                //  Before any guess: does the player stand where the route
                //  expects? (Mt. Moon, 5 December 2026: a tile beside the
                //  ladder, and "The player does not move".)
                Looked looked = look_at_place();
                if (looked == Looked::UNCLEAR && not_moving > 2){
                    //  Not near there, and still not moving: further away.
                    //  (Route 12, 2 January 2027: 5 tiles below the run, one
                    //  more than were looked at.)
                    looked = look_at_place(2 * AutoStoryPlace::DEFAULT_REACH);
                }
                if (looked == Looked::CORRECTED){
                    off = 0;
                    place_right = false;
                    not_moving = 0;
                    no_progress = 0;
                    look_more = 0;
                    continue;
                }
                place_right = looked == Looked::RIGHT;
                if (place_right){
                    rt.console.log("The player is on the route: something is in the way.", COLOR_ORANGE);
                }
            }
            if (!place_right && !taken_as_made && run.wall_end && not_moving >= 2 && remaining == 1 && remaining < (int)count &&
                track && !leg.dark && !surf && run.kind != RunKind::JUMP &&
                !warp_at_end && !scene_at_end
            ){
                //  The run ends against a wall, and its last move does not go
                //  (twice): the player stands at its end already, the video
                //  counted one short. No way around: that is for someone in
                //  the way, and here it would put the route a tile off. (Mt.
                //  Moon, 5 December 2026, a computer at 100% load: "Ran left: 6
                //  of 7" with the player against the rock at the end of the
                //  run; the walk around went up a row, and the leg ended one
                //  tile from the ladder. And "4 of 5" up into the rocks in
                //  front of the Super Nerd: 1 of 24 moves left, the failure.)
                taken_as_made = true;
                rt.console.log(
                    "The last move does not go, and the run ends against a wall: the player is at its end. "
                    "Taking it as made (the video counted one short).",
                    COLOR_ORANGE
                );
                remaining = 0;
                rt.steps += (uint64_t)tiles_per_move;
                continue;
            }
            if (!place_right && !taken_as_made && look_more > 0 && not_moving >= 2 && remaining == look_more &&
                track && !leg.dark && !surf && run.kind != RunKind::JUMP &&
                !warp_at_end && !scene_at_end
            ){
                //  The screen changed on the way, the moves were counted as
                //  not made, and the look after it was not clear but put the
                //  player at the end of the run: now the moves left do not go
                //  (twice). The look was right. (Six Island, 20 and 21
                //  December 2026: the step off the water, then "left: 1 of 1
                //  (video unsure) - 5 px, screen changed, counted as 0", the
                //  look "(-1, 0) tiles, mismatch 17, margin 21 - unclear"
                //  twice; then left into the cliff 20 times, three
                //  recoveries, and the failure, both times.)
                taken_as_made = true;
                rt.console.log(
                    "The moves left do not go, and the look after the stop (not clear) said they were made: "
                    "taking them as made.",
                    COLOR_ORANGE
                );
                rt.steps += (uint64_t)remaining * (uint64_t)tiles_per_move;
                remaining = 0;
                look_more = 0;
                continue;
            }
            if (!place_right && !taken_as_made && not_moving >= 2 && remaining == 1 && remaining < (int)count &&
                moved_frames > 0 && moved_unsure * 10 >= moved_frames &&
                track && !leg.dark && !surf && run.kind != RunKind::JUMP &&
                !warp_at_end && !scene_at_end
            ){
                //  The last move of the run does not go, and the video was
                //  often unsure on the way: it likely counted one short
                //  (Pokemon Tower 3F: "10 of 11" with 14 of 66 frames unsure,
                //  the player at the end, and the last move into a grave).
                taken_as_made = true;
                rt.console.log(
                    "The last move does not go, and the video was often unsure on the way: taking it as made.",
                    COLOR_ORANGE
                );
                remaining = 0;
                rt.steps += (uint64_t)tiles_per_move;
                off = 1;
                continue;
            }
            if (!place_right && !stepped_back && not_moving >= 2 && remaining == count && off_before != 0 &&
                direction_before != DPAD_NONE && direction_before != run.direction &&
                direction_before != opposite(run.direction) &&
                track && !leg.dark && !surf && run.kind != RunKind::JUMP
            ){
                stepped_back = true;
                if (step_back_onto_route(rt, run.direction, off_before > 0, off_before)){
                    remaining--;
                    rt.steps++;
                    not_moving = 0;
                    no_progress = 0;
                    continue;
                }
            }
            if (!walked_around && not_moving >= 2 &&
                rt.trainer_battles + rt.wild_battles > battles_at_start &&
                track && !leg.dark && !surf && run.kind != RunKind::JUMP
            ){
                //  A battle on this run, and now the way is shut: maybe the
                //  trainer stands in it.
                walked_around = true;
                const int around = walk_around(rt, run.direction, remaining, next_direction, next_reduce);
                if (around > 0){
                    remaining -= around;
                    rt.steps += (uint64_t)around;
                    not_moving = 0;
                    no_progress = 0;
                    continue;
                }
            }
            if (not_moving == 5){
                //  (Build 63) Halfway to the failure: the picture, and a look
                //  whether a text or menu the video did not see keeps the
                //  inputs (the build 61 run: seven taps "up" on the water of
                //  Kindle Road, nothing moved, then the failure).
                story_save_picture(rt, "PlayerDoesNotMove-" + label);
                story_back_to_overworld(rt, "the player does not move: " + label);
            }
            if (not_moving >= 10 && recoveries < 3){
                //  Before giving up: three ways out of a stop that the tries
                //  above did not get past. The failure resets the game to the
                //  last save, and that often comes back to the same stop (a
                //  start menu or text the video did not see, someone that
                //  stepped into the way and stays, a press the game lost).
                //  Each one, then three more tries of the run.
                recoveries++;
                const bool plain = track && !leg.dark && !surf && !approach && !scene_at_end &&
                    (run.kind == RunKind::WALK || run.kind == RunKind::CHECKED);
                const std::string head = "Recovery " + std::to_string(recoveries) + " of 3 (" + label + "): ";
                auto went = [](const RunAttempt& r){
                    return r.event == RunEvent::NONE && !r.lost && r.moves == 1;
                };
                if (recoveries == 1){
                    rt.console.log(head + "B to close a menu or text, turning anew, and a wait for someone in the way.", COLOR_ORANGE);
                    pbf_mash_button(rt.context, BUTTON_B, 1500ms);
                    rt.context.wait_for_all_requests();
                    story_back_to_overworld(rt, "recovery: " + label);
                    rt.facing = DPAD_NONE;
                    pbf_wait(rt.context, 3000ms);
                    rt.context.wait_for_all_requests();
                    recovered += "B and a wait";
                }else if (recoveries == 2 && plain){
                    rt.console.log(head + "one step back, and " + dpad_name(run.direction) + " again.", COLOR_ORANGE);
                    recovered += ", a step back";
                    RunAttempt back = attempt_moves(rt, opposite(run.direction), 1, WALK_FRAMES, 1, false, false, true);
                    if (went(back)){
                        RunAttempt again = attempt_moves(rt, run.direction, 1, WALK_FRAMES, 1, false, false, true);
                        if (went(again)){
                            rt.console.log(head + "the step back and the step forward went: the player is where they were.", COLOR_ORANGE);
                        }else{
                            //  One tile further from the end of the run now.
                            remaining++;
                            rt.console.log(head + "the step back went, the step forward did not: one move more to go.", COLOR_ORANGE);
                        }
                    }else{
                        rt.console.log(head + "the step back does not go either.", COLOR_ORANGE);
                    }
                    rt.facing = DPAD_NONE;
                }else if (recoveries == 2){
                    rt.console.log(head + "no step back here (not a plain walk). A wait.", COLOR_ORANGE);
                    recovered += ", a wait";
                    pbf_wait(rt.context, 3000ms);
                    rt.context.wait_for_all_requests();
                }else if (plain && !walked_around){
                    //  Someone in the way that stays (a trainer that came,
                    //  someone that wandered into the line).
                    walked_around = true;
                    recovered += ", a way around";
                    rt.console.log(head + "a way around.", COLOR_ORANGE);
                    const int around = walk_around(rt, run.direction, remaining, next_direction, next_reduce);
                    rt.facing = DPAD_NONE;
                    if (around > 0){
                        rt.console.log(head + "walked around: the run goes on.", COLOR_ORANGE);
                        remaining -= around;
                        rt.steps += (uint64_t)around;
                        not_moving = 0;
                        no_progress = 0;
                        continue;
                    }
                }else if (plain && !stepped_back && direction_before != DPAD_NONE &&
                    direction_before != run.direction && direction_before != opposite(run.direction)
                ){
                    //  The run before may have ended a tile off.
                    stepped_back = true;
                    recovered += ", a tile along the run before";
                    rt.console.log(head + "a tile along the run before, either way.", COLOR_ORANGE);
                    rt.facing = DPAD_NONE;
                    if (step_back_onto_route(rt, run.direction, off_before > 0, off_before)){
                        rt.console.log(head + "back on the route: the run goes on.", COLOR_ORANGE);
                        remaining--;
                        not_moving = 0;
                        no_progress = 0;
                        continue;
                    }
                }else{
                    recovered += ", a wait";
                    rt.console.log(head + "a wait.", COLOR_ORANGE);
                    pbf_wait(rt.context, 3000ms);
                    rt.context.wait_for_all_requests();
                }
                //  Three more tries of the run.
                not_moving = 7;
                no_progress = std::min(no_progress, 7);
                continue;
            }
            if (not_moving >= 10){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::SEND_ERROR_REPORT,
                    "walk_leg(): The player does not move: " + label +
                    ", " + std::to_string(remaining) + " of " + std::to_string(count) + " moves left" +
                    (recovered.empty() ? std::string() : " (also after " + recovered + ")") + ". "
                    "Something is in the way, or the player is not where the route expects.",
                    rt.console
                );
            }
            rt.console.log("Not moving (in the way, or the game is busy). Trying again.", COLOR_ORANGE);
            pbf_wait(rt.context, not_moving <= 2 ? 500ms : 1500ms);
            rt.context.wait_for_all_requests();
        }else{
            not_moving = 0;
            place_right = false;
        }
    }
    return false;
}


//  A run that ends where the way is shut (RunKind::SURF_BUMP, see
//  AutoStoryBump): from the water on, over the shore and the land behind it
//  if they come first, until the video sees nothing move any more. The
//  tiles are not counted: over open water the video cannot, and the timing
//  alone came out a tile short.
void bump_run(StoryRuntime& rt, const StoryLeg& leg, const StoryRun& run, const std::string& where){
    using AutoStoryBump::Act;
    using AutoStoryBump::Seen;
    const std::string label = where + " (going " + dpad_name(run.direction) + ")";
    const int planned = std::max(1, (int)run.count);
    rt.console.log(
        std::string("Going ") + dpad_name(run.direction) + " until the way is shut, about " +
        std::to_string(planned) + " tiles: " + where,
        COLOR_BLUE
    );
    if (!rt.verify_walking){
        //  Without the video check nothing tells when the player stands:
        //  one input for the whole run and a few tiles more (it ends
        //  against what shuts the way), again after each battle.
        for (int tries = 0; tries < 10; tries++){
            RunAttempt blind = attempt_moves(
                rt, run.direction, planned + 4, SURF_FRAMES, 1, true, leg.dark, false, true
            );
            if (blind.event == RunEvent::NONE){
                break;
            }
            if (blind.event != RunEvent::DIALOG || !story_close_text_on_the_way(rt)){
                story_battle(
                    rt, blind.event == RunEvent::DIALOG ? StoryBattleKind::TRAINER : StoryBattleKind::WILD, label
                );
            }
        }
        rt.steps += (uint64_t)planned;
        rt.last_run_direction = run.direction;
        rt.last_run_off = 0;
        return;
    }

    AutoStoryBump::Run state;
    Act act = AutoStoryBump::first(state, planned);
    int box_talks = 0;      //  text boxes without the arrow taken for someone talking
    while (act != Act::DONE){
        if (act == Act::SHUT){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "walk_leg(): The way is shut from the start: " + label +
                ". The player is not where the route expects (not on the water?).",
                rt.console
            );
        }
        if (act == Act::ENDLESS){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "walk_leg(): The player does not come to a stop: " + label + ", after " +
                std::to_string(state.tries) + " tries.",
                rt.console
            );
        }
        const int moves = act == Act::WHOLE ? planned : AutoStoryBump::MORE_TILES;
        //  Timed for the water, the faster of the two: on land the same
        //  input gets half as far, and the next try goes on from there.
        RunAttempt a = attempt_moves(rt, run.direction, moves, SURF_FRAMES, 1, true, leg.dark, true, true);
        //  No movement: nothing stopped the input, and the video followed
        //  the map during it and saw it stay where it was. It is sure of
        //  that or not (the waves next to the player can keep it from it).
        const bool still = a.event == RunEvent::NONE && !a.lost && a.frames >= 6 && std::abs(a.pixels) <= 2;
        const bool stood = still && a.measured && a.moves == 0;
        rt.console.log(
            std::string("Went ") + dpad_name(run.direction) + " (an input for " + std::to_string(moves) +
            (stood ? "): the player stands. " :
             still ? "): no movement seen. " :
             a.measured ? "): " : "; the video cannot count here): ") + a.video
        );

        bool stopped = false;
        switch (a.event){
        case RunEvent::BATTLE_START:
        case RunEvent::BATTLE_TEXT:
            story_battle(rt, StoryBattleKind::WILD, label);
            stopped = true;
            break;
        case RunEvent::DIALOG:
            //  The REPEL wore off, a sign, or a trainer saw the player.
            if (!story_close_text_on_the_way(rt)){
                story_battle(rt, StoryBattleKind::TRAINER, label);
                rt.facing = DPAD_NONE;
            }
            stopped = true;
            break;
        case RunEvent::SCREEN_CHANGED:
        case RunEvent::NONE:
            break;
        }
        if (!stopped && a.lost){
            //  The picture changed on the way and nothing showed right
            //  after: the next map coming up, or a battle whose text comes
            //  late. A moment for it to show.
            BlackScreenWatcher battle_starting(COLOR_RED);
            AdvanceBattleDialogWatcher battle_text(COLOR_RED);
            BattleMenuWatcher battle_menu(COLOR_RED);
            std::vector<PeriodicInferenceCallback> callbacks{battle_text, battle_menu};
            if (!leg.dark){
                callbacks.emplace_back(battle_starting);
            }
            rt.context.wait_for_all_requests();
            if (wait_until(rt.console, rt.context, 3000ms, callbacks) >= 0){
                story_battle(rt, StoryBattleKind::WILD, label);
                stopped = true;
            }
        }
        if (!stopped && (still || AutoStoryBump::last_by_time(state))){
            //  A battle that started unseen, or someone talking, also stops
            //  the player.
            VideoSnapshot screen = rt.console.video().snapshot();
            BattleMenuDetector battle_menu(COLOR_RED);
            AdvanceBattleDialogDetector battle_text(COLOR_RED);
            AdvanceWhiteDialogDetector talking(COLOR_RED);
            WhiteDialogDetector text_box(COLOR_RED);
            if (screen && (battle_menu.detect(screen) || battle_text.detect(screen))){
                rt.console.log("A battle is on.", COLOR_ORANGE);
                story_battle(rt, StoryBattleKind::WILD, label);
                stopped = true;
            }else if (screen && box_talks < 2 && (talking.detect(screen) || text_box.detect(screen))){
                //  (A few tries only: some places look like a text box.)
                box_talks++;
                if (!story_close_text_on_the_way(rt)){
                    rt.console.log("Someone is talking.", COLOR_ORANGE);
                    story_battle(rt, StoryBattleKind::TRAINER, label);
                    rt.facing = DPAD_NONE;
                }
                stopped = true;
            }
        }
        act = AutoStoryBump::next(
            state,
            stopped ? Seen::STOPPED : (stood ? Seen::STOOD : (still ? Seen::STILL : Seen::MOVED))
        );
    }
    rt.console.log(
        "The way is shut: there, after " + std::to_string(state.tries) + " inputs" +
        (state.by_time ? " (long enough for the way twice; the video takes the waves for movement)" : "") +
        ". " + where,
        COLOR_BLUE
    );
    rt.steps += (uint64_t)planned;
    rt.last_run_direction = run.direction;
    rt.last_run_off = 0;
}


//  A run of "count" steps ended on a spinner, which carries the player off
//  without input. The video does not follow that: a trainer who saw the player
//  before the last of those steps was noticed only on the run after it, which
//  then started from the wrong place. (Rocket Warehouse, 30 December 2026: the
//  grunt beside the spinner turned to the player just before the step onto it.
//  After the battle the route went on from where the spinner would have ended,
//  over other spinners into a corner, and it took a load of the save.)
//  "before": the screen at the start of the run. Returns how many of its steps
//  are still to be made: 0 when the player was carried off (or the screen does
//  not tell).
int steps_left_before_spinner(
    StoryRuntime& rt, const StoryRun& run, int count,
    const AutoStoryScroll::Screen& before, const std::string& where
){
    const int dx = run.direction == DPAD_LEFT ? -1 : (run.direction == DPAD_RIGHT ? 1 : 0);
    const int dy = run.direction == DPAD_UP ? -1 : (run.direction == DPAD_DOWN ? 1 : 0);
    auto steps_left = [&](int looks){
        for (int look = 0; look < looks; look++){
            if (look > 0){
                rt.context.wait_for(700ms);
            }
            AutoStoryScroll::Screen now;
            if (!story_take_picture(rt, now)){
                break;
            }
            const AutoStoryScroll::TileOffset offset =
                AutoStoryScroll::tile_offset_along(before, now, dx, dy, std::min(count, dx != 0 ? 10 : 6));
            const int made = offset.x * dx + offset.y * dy;
            if (offset.likely && made >= 0 && made < count){
                rt.console.log(
                    "Not on the spinner: " + std::to_string(made) + " of " + std::to_string(count) +
                    " steps to it were made, " + offset.summary() + ": " + where,
                    COLOR_ORANGE
                );
                return count - made;
            }
        }
        return 0;
    };
    auto talks = [&](){
        VideoSnapshot screen = rt.console.video().snapshot();
        AdvanceWhiteDialogDetector arrow(COLOR_RED);
        WhiteDialogDetector text_box(COLOR_RED);
        return screen && (arrow.detect(screen) || text_box.detect(screen));
    };
    int left = 0;
    if (!talks()){
        left = steps_left(1);
        if (left == 0){
            return 0;
        }
        //  The trainer is still on the way to the player.
        AdvanceBattleDialogWatcher battle_text(COLOR_RED);
        BattleMenuWatcher battle_menu(COLOR_RED);
        WhiteDialogWatcher dialog(COLOR_RED);
        rt.context.wait_for_all_requests();
        if (wait_until(rt.console, rt.context, 4000ms, { battle_text, battle_menu, dialog }) < 0){
            return left;
        }
    }
    if (!story_close_text_on_the_way(rt)){
        rt.console.log("Someone is talking.", COLOR_ORANGE);
        story_battle(rt, StoryBattleKind::TRAINER, where);
        rt.facing = DPAD_NONE;
    }
    return steps_left(2);
}


//  With the video check, runs one after the other in the same direction
//  are walked as one (walking onto grass and on through it), without a stop
//  in between. Each kind keeps its own handling otherwise.
std::vector<StoryRun> merge_runs(const StoryRun* runs, uint16_t count, bool merge){
    std::vector<StoryRun> result;
    auto mergeable = [](RunKind a, RunKind b){
        auto walk = [](RunKind k){ return k == RunKind::WALK || k == RunKind::CHECKED; };
        auto surf = [](RunKind k){ return k == RunKind::SURF || k == RunKind::SURF_CHECKED; };
        return (walk(a) && walk(b)) || (surf(a) && surf(b));
    };
    for (uint16_t r = 0; r < count; r++){
        const StoryRun& run = runs[r];
        //  (The steps on rock stairs keep their place in the whole. If
        //  the marks do not fit, the two are walked one after the other.)
        uint64_t slow = 0;
        if (merge && !result.empty() &&
            result.back().direction == run.direction &&
            mergeable(result.back().kind, run.kind) &&
            AutoStorySlowSteps::join(result.back().slow, result.back().count, run.slow, run.count, slow)
        ){
            StoryRun& back = result.back();
            back.count = (uint16_t)(back.count + run.count);
            back.slow = slow;
            if (run.kind == RunKind::CHECKED || run.kind == RunKind::SURF_CHECKED){
                back.kind = run.kind;
            }
            continue;
        }
        result.push_back(run);
    }
    return result;
}

}


void walk_leg(StoryRuntime& rt, const StoryScript& script, int32_t leg_index){
    StoryMemoryScope memory_scope("walking");
    const StoryLeg& leg = script.leg(leg_index);
    rt.console.log(std::string("Walking: ") + leg.name);
    //  (Build 62) Where no wild Pokemon can come (see battle_instead_of_warp()).
    rt.no_wild_here = false;
    const std::vector<StoryRun> runs = merge_runs(script.leg_runs(leg), leg.run_count, rt.verify_walking);
    if (leg.start_map < script.map_name_count){
        const std::string here = script.map_names[leg.start_map];
        rt.no_wild_here = here.compare(0, 10, "Navel Rock") == 0 || here.compare(0, 12, "Birth Island") == 0;
        //  (Build 0.3.0.43) A leg in a building without wild Pokemon, or in a
        //  town, that is only plain walking (no tile the generator marked
        //  for encounters, no water): the fade at its warp cannot be a wild
        //  battle. Each door took the look of battle_instead_of_warp()
        //  before: 3 s times the wait factor (7 s at x2.29), and 21 s at
        //  the door of Celadon Gym, where the picture outside passed for a
        //  battle's text box (report of 7 December, 20:14).
        bool plain = true;
        for (const StoryRun& run : runs){
            if (run.kind != RunKind::WALK && run.kind != RunKind::JUMP){
                plain = false;
                break;
            }
        }
        if (plain && (story_building_without_wild(here) || story_town(here))){
            rt.no_wild_here = true;
        }
    }

    //  Which way the player faces is what our own last move left. The
    //  route only guesses it (a scene may have turned the player), so it is
    //  used only on the water, where a wrong guess costs a step either way.
    //  Walking, an unknown facing is allowed for (half a turn).
    if (rt.facing == DPAD_NONE && leg.start_facing != DPAD_NONE && !runs.empty() &&
        (runs[0].kind == RunKind::SURF || runs[0].kind == RunKind::SURF_CHECKED ||
         runs[0].kind == RunKind::SURF_BUMP)
    ){
        rt.facing = leg.start_facing;
    }
    //  In the dark a turn has to be known to be one (see attempt_moves()).
    //  After a warp the game sets the facing (GetAdjustedInitialDirection():
    //  on a ladder, the way the player went), and the route has it.
    if (rt.facing == DPAD_NONE && rt.arrived_by_warp && leg.dark && leg.start_facing != DPAD_NONE){
        rt.facing = leg.start_facing;
    }
    rt.arrived_by_warp = false;
    rt.last_leg_dark = leg.dark;
    rt.trainer_battles_before_leg = rt.trainer_battles;
    rt.wild_before_talk = false;
    rt.trainer_before_talk = false;
    rt.wild_at_stop = false;

    rt.trainer_came = false;
    rt.last_run_direction = DPAD_NONE;
    rt.last_run_off = 0;
    uint16_t approach_total = 0;
    for (const StoryRun& run : runs){
        if (run.kind == RunKind::APPROACH){
            approach_total = (uint16_t)(approach_total + run.count);
        }
    }
    if (approach_total > 0){
        rt.approach_total = approach_total;
        rt.approach_made = 0;
    }
    bool warped = false;
    bool warped_early = false;
    uint16_t reduce_next = 0;   //  a walk around someone made part of the next run
    //  The screen before a run that ends on a spinner, and the steps of it.
    AutoStoryScroll::Screen before_spinner;
    uint16_t steps_to_spinner = 0;
    //  Where the player is along the leg, for Claude if the chat's detour
    //  stops it in the middle (from the route's map data).
    int at_x = leg.start_x;
    int at_y = leg.start_y;
    //  The same for AutoStoryPlace: as long as each run's tiles are known.
    //  Not after a spinner (it carries the player around corners: its count
    //  is a time) and a run until the way is shut.
    bool place_known = leg.start_map < script.map_name_count;
    auto plain_run = [](RunKind kind){
        return kind == RunKind::WALK || kind == RunKind::CHECKED || kind == RunKind::JUMP;
    };
    for (size_t r = 0; r < runs.size() && !rt.trainer_came; r++){
        const StoryRun& run = runs[r];
        const bool last = r + 1 == runs.size();
        const RunKind next = last ? RunKind::WALK : runs[r + 1].kind;

        //  The chat's detour waits: it starts here, between two runs on
        //  land, and the player is brought back to this tile afterwards
        //  (story_detour_point()). Not on the water, in the dark, at a
        //  trainer that is walked up to or after a walk around someone.
        if (r > 0 && !warped && reduce_next == 0 && !leg.dark &&
            plain_run(runs[r - 1].kind) && plain_run(run.kind)
        ){
            bool trainer_ahead = false;
            for (size_t k = r; k < runs.size(); k++){
                if (runs[k].kind == RunKind::APPROACH || runs[k].kind == RunKind::BACK ||
                    runs[k].kind == RunKind::CHECKED_TRAINER
                ){
                    trainer_ahead = true;
                }
            }
            if (!trainer_ahead){
                const std::string map = leg.start_map < script.map_name_count
                    ? script.map_names[leg.start_map]
                    : std::string("?");
                const std::string place = std::string(STORY_WHERE_NOW) +
                    ", from the game's own map data (trust it over your memory of the game): about " +
                    map + " (" + std::to_string(at_x) + ", " + std::to_string(at_y) +
                    ") (x, y: tiles from the top left corner of that map), in the middle of the walk from " +
                    script.leg_start(leg) + ": " + story_leg_moves(script, leg) + ".\n";
                story_detour_point(rt, leg.name, place);
            }
        }
        {
            const int tiles = run.kind == RunKind::JUMP ? 2 * (int)run.count : (int)run.count;
            switch (run.direction){
            case DPAD_UP:       at_y -= tiles; break;
            case DPAD_DOWN:     at_y += tiles; break;
            case DPAD_LEFT:     at_x -= tiles; break;
            case DPAD_RIGHT:    at_x += tiles; break;
            default:            break;
            }
        }
        if (run.kind == RunKind::SPIN || run.kind == RunKind::SURF_BUMP){
            place_known = false;
        }
        rt.run_end_map = place_known ? script.map_names[leg.start_map] : "";
        rt.run_end_x = at_x;
        rt.run_end_y = at_y;
        switch (run.kind){
        case RunKind::WALK:
        case RunKind::JUMP:
        case RunKind::SURF:
        case RunKind::CHECKED:
        case RunKind::CHECKED_TRAINER:
        case RunKind::APPROACH:
        case RunKind::SURF_CHECKED:{
            //  A spinner after this run carries the player on: the video
            //  would see that too.
            const bool track = rt.verify_walking && next != RunKind::SPIN;
            const bool onto_warp = last && leg.end == LegEnd::WARP_STEP && run.kind != RunKind::JUMP;
            const uint16_t whole = onto_warp ? (uint16_t)(run.count - 1) : run.count;
            //  (A walk around someone made the first steps of this run.)
            const uint16_t made_before = std::min(whole, reduce_next);
            const uint16_t count = (uint16_t)(whole - made_before);
            reduce_next = 0;
            const bool scene_at_end = last && leg.end == LegEnd::TRIGGER;
            const bool warp_at_end = last && leg.end == LegEnd::WARP_PUSH;
            const DpadPosition next_direction = last ? DPAD_NONE : runs[r + 1].direction;
            if (onto_warp){
                //  (walk_run() ends one tile before the warp.)
                rt.run_end_x -= run.direction == DPAD_RIGHT ? 1 : (run.direction == DPAD_LEFT ? -1 : 0);
                rt.run_end_y -= run.direction == DPAD_DOWN ? 1 : (run.direction == DPAD_UP ? -1 : 0);
            }
            steps_to_spinner = 0;
            if (next == RunKind::SPIN && count > 0 && !leg.dark && run.kind != RunKind::JUMP &&
                story_take_picture(rt, before_spinner)
            ){
                steps_to_spinner = count;
            }
            if (count > 0){
                warped_early = walk_run(
                    rt, leg, run, count, track, scene_at_end, warp_at_end, leg.name,
                    next_direction, reduce_next, made_before, onto_warp
                );
            }
            if (onto_warp && warped_early){
                //  The run already went onto the warp (see walk_run()).
                bool text = false;
                wait_warp_step(rt, leg.dark || leg.dest_dark, leg.preview, leg.name, &text);
                warped_early = false;
                warped = true;
                if (!text && !battle_instead_of_warp(rt, leg.dark || leg.dest_dark, leg.name)){
                    break;
                }
                //  It was a battle after all: the step onto the warp again.
                warped = false;
            }
            if (onto_warp){
                const bool surf = run.kind == RunKind::SURF || run.kind == RunKind::SURF_CHECKED;
                const double step_frames = surf
                    ? SURF_FRAMES
                    : WALK_FRAMES + (AutoStorySlowSteps::is_slow(run.slow, (int)run.count - 1)
                        ? AutoStorySlowSteps::EXTRA_FRAMES : 0);
                step_onto_warp(
                    rt, run.direction, step_frames, surf,
                    leg.dark || leg.dest_dark, leg.preview, leg.name
                );
                warped = true;
            }
            break;
        }
        case RunKind::BACK:{
            //  Out of the line of the trainer just talked to, back to where
            //  the approach entered it. If the trainer came up to the
            //  player, the approach got that much less far. (The first move
            //  of the approach only went into the line.) Not known (the
            //  program started here): all of it.
            const int into_line = (int)rt.approach_total - (int)run.count;
            const int back = std::max(0, std::min((int)run.count, (int)rt.approach_made - into_line));
            if (back != run.count){
                rt.console.log(
                    "The trainer came " + std::to_string(run.count - back) + " tile(s) closer: walking back " +
                    std::to_string(back) + " of " + std::to_string(run.count) + ".",
                    COLOR_BLUE
                );
            }
            if (back > 0){
                //  (The last "back" steps of the way back as planned.)
                StoryRun plain{
                    run.direction, (uint16_t)back, RunKind::WALK,
                    AutoStorySlowSteps::from_step(run.slow, (int)run.count - back)
                };
                uint16_t no_reduce = 0;
                walk_run(rt, leg, plain, (uint16_t)back, rt.verify_walking, false, false, leg.name, DPAD_NONE, no_reduce);
            }
            rt.approach_total = 0;
            rt.approach_made = 0;
            break;
        }
        case RunKind::SURF_BUMP:
            bump_run(rt, leg, run, leg.name);
            break;
        case RunKind::SPIN:
            for (int again = 0;; again++){
                //  The step onto the spinner was the end of the last run. The
                //  player is carried without input, then stops.
                pbf_wait(rt.context, frames_to_ms(SPIN_FRAMES * run.count + 20) + 300ms);
                rt.context.wait_for_all_requests();
                rt.facing = run.direction;
                if (steps_to_spinner == 0 || again == 3){
                    break;
                }
                //  Unless a trainer stopped them before it.
                const StoryRun& to_spinner = runs[r - 1];
                const uint16_t left = (uint16_t)steps_left_before_spinner(
                    rt, to_spinner, steps_to_spinner, before_spinner, leg.name
                );
                if (left == 0){
                    break;
                }
                steps_to_spinner = story_take_picture(rt, before_spinner) ? left : (uint16_t)0;
                uint16_t no_reduce = 0;
                walk_run(
                    rt, leg, to_spinner, left, false, false, false, leg.name,
                    run.direction, no_reduce, (uint16_t)(to_spinner.count - left)
                );
            }
            steps_to_spinner = 0;
            break;
        case RunKind::DISMOUNT:{
            //  A wild battle set off by the last tile on the water shows
            //  only later (two fades to gray, then the transition to
            //  black): the run on the water was over without a sign of it,
            //  the press below was lost in it, and after the battle the
            //  route went on from the water as if the player stood on the
            //  shore. (Kindle Road and Berry Forest: the battle was noticed
            //  1.9 s after the run on the water, at "0 of 20" of the run
            //  after this one; then a walk along the wrong column and "The
            //  player does not move".) So after water with wild Pokemon: a
            //  look for that battle first. One that starts after the press
            //  comes from the tile on the shore: the run after this one
            //  sees it, with the player on land.
            //  The sign is the black screen, as on a run: the detector of
            //  the battle's text takes some places of the map for a text
            //  box (see attempt_moves()). Not without Flash, where the
            //  screen is mostly black anyway (no such water in the story).
            if (r > 0 && runs[r - 1].kind == RunKind::SURF_CHECKED && !leg.dark){
                BlackScreenWatcher battle_starting(COLOR_RED);
                rt.context.wait_for_all_requests();
                if (wait_until(rt.console, rt.context, 3000ms, { battle_starting }) >= 0){
                    rt.console.log(
                        "A battle from the last tile on the water: the step onto the shore comes after it.",
                        COLOR_ORANGE
                    );
                    story_battle(
                        rt, StoryBattleKind::WILD,
                        std::string(leg.name) + " (getting off the water, going " + dpad_name(run.direction) + ")"
                    );
                    //  The map is back before the press.
                    wait_for_still_screen(rt);
                }
            }
            //  Jump from the water onto the shore (Task_StopSurfingInit).
            //  12 frames works whichever way the player faces, and is over
            //  before the player can move again.
            pbf_press_dpad(rt.context, run.direction, frames_to_ms(12), 1200ms);
            rt.context.wait_for_all_requests();
            rt.facing = run.direction;
            rt.steps++;
            break;
        }
        }
    }

    switch (leg.end){
    case LegEnd::STOP:
        rt.wild_at_stop = !leg.dark && !runs.empty() &&
            (runs.back().kind == RunKind::CHECKED || runs.back().kind == RunKind::SURF_CHECKED);
        break;
    case LegEnd::WARP_PUSH:
        if (warped_early){
            bool text = false;
            wait_warp_step(rt, leg.dark || leg.dest_dark, leg.preview, leg.name, &text);
            //  The change of screen at the end of the run was a battle whose
            //  text came late (Victory Road's way out: a Marowak, and the
            //  route went on as if on Route 23). The player still stands
            //  at the warp: push again.
            if (text || battle_instead_of_warp(rt, leg.dark || leg.dest_dark, leg.name)){
                take_warp_push(rt, leg.push, leg.dark || leg.dest_dark, leg.preview, leg.name);
            }
        }else{
            take_warp_push(rt, leg.push, leg.dark || leg.dest_dark, leg.preview, leg.name);
        }
        rt.facing = DPAD_NONE;
        rt.arrived_by_warp = true;
        break;
    case LegEnd::WARP_STEP:
        if (!warped){
            wait_warp_step(rt, leg.dark || leg.dest_dark, leg.preview, leg.name);
        }
        rt.facing = DPAD_NONE;
        rt.arrived_by_warp = true;
        break;
    case LegEnd::TRIGGER:
        pbf_wait(rt.context, 300ms);
        rt.context.wait_for_all_requests();
        break;
    case LegEnd::INTERACT:
        if (rt.trainer_came){
            //  The player already faces the trainer, who stands next to them.
            break;
        }
        story_face(rt, leg.face);
        if (leg.dark){
            break;
        }
        if (runs.empty()){
            //  Only a turn, and a turn in place can start a battle too (ZAPDOS
            //  and ARTICUNO, after the save in front of them). Where no wild
            //  Pokemon are this does no harm: nothing goes black there
            //  before the text.
            rt.wild_before_talk = leg.face != leg.start_facing;
            break;
        }
        rt.trainer_before_talk =
            runs.back().kind == RunKind::CHECKED_TRAINER || runs.back().kind == RunKind::APPROACH;
        rt.wild_before_talk = rt.trainer_before_talk ||
            runs.back().kind == RunKind::CHECKED || runs.back().kind == RunKind::SURF_CHECKED;
        break;
    }
}



namespace{
//  Whether the player is free to move: then the start menu opens on +. As
//  in_overworld(), without its B's between the tries: they would press away
//  the text of a scene that goes on. Ends as soon as one comes.
bool start_menu_opens(StoryRuntime& rt){
    StartMenuWatcher start_menu(COLOR_RED);
    SelectionDialogWatcher yes_no(COLOR_RED);
    WhiteDialogWatcher dialog(COLOR_RED);
    BattleMenuWatcher battle_menu(COLOR_RED);
    AdvanceBattleDialogWatcher battle_text(COLOR_RED);
    rt.context.wait_for_all_requests();
    const int seen = run_until<ProControllerContext>(
        rt.console, rt.context,
        [](ProControllerContext& context){
            pbf_press_button(context, BUTTON_PLUS, 200ms, 1800ms);
        },
        { start_menu, yes_no, dialog, battle_menu, battle_text }
    );
    if (seen != 0){
        return false;
    }
    pbf_mash_button(rt.context, BUTTON_B, 500ms);
    rt.context.wait_for_all_requests();
    return true;
}
}

bool story_cutscene(
    StoryRuntime& rt,
    Milliseconds min_time, Milliseconds max_time,
    bool answer_yes, const std::string& what
){
    rt.console.log("Cutscene: " + what);
    //  A scene can turn or move the player.
    rt.facing = DPAD_NONE;
    WallClock start = current_time();
    WallClock deadline = start + max_time;
    //  Some places look like a text box all the time (the white bottom of
    //  the S.S. Anne corridors): after a few presses on one, check whether
    //  the player is free to move.
    int dialog_in_row = 0;
    //  Answering YES: since when a text box without the advance arrow is up,
    //  and how many times such a box stayed (A pressed on it).
    WallClock no_arrow_since = WallClock::max();
    int no_arrow_times = 0;
    //  How many times in a row nothing came up (StoryRuntime::scene_text).
    int nothing_in_row = 0;
    //  "Faster battles": when a page of text was pressed away, the time of
    //  that press. Most scenes end with their last text: the player is free
    //  the moment the box closes. So once the minimum time is over and
    //  nothing new comes within half a second (not the usual second, times
    //  the wait factor), + alone tells (the start menu opens only when the
    //  player is free; in a scene it does nothing). Where the scene goes
    //  on (someone walks off, a battle starts), the menu stays shut and the
    //  scene is followed as before.
    WallClock text_pressed = WallClock::min();
    while (current_time() < deadline){
        const bool quick_look = rt.battle.fast_end && text_pressed != WallClock::min() &&
            current_time() - start >= min_time;
        SelectionDialogWatcher yes_no(COLOR_RED);
        WhiteDialogWatcher dialog(COLOR_RED);
        BattleMenuWatcher battle_menu(COLOR_RED);
        AdvanceBattleDialogWatcher battle_text(COLOR_RED);
        //  Also the battle text box without the advance arrow (a trainer's
        //  last words in battle): the battle logic handles it.
        BattleDialogWatcher battle_box(COLOR_RED);
        rt.context.wait_for_all_requests();
        int ret = quick_look
            ? wait_until(rt.console, rt.context, current_time() + 500ms, { yes_no, dialog, battle_menu, battle_text, battle_box })
            : wait_until(rt.console, rt.context, 1000ms, { yes_no, dialog, battle_menu, battle_text, battle_box });
        if (ret < 0 && quick_look){
            const WallClock last = text_pressed;
            text_pressed = WallClock::min();
            StartMenuWatcher start_menu(COLOR_RED);
            BattleMenuWatcher battle_menu_now(COLOR_RED);
            AdvanceBattleDialogWatcher battle_text_now(COLOR_RED);
            const int seen = run_until<ProControllerContext>(
                rt.console, rt.context,
                [](ProControllerContext& context){
                    pbf_press_button(context, BUTTON_PLUS, 200ms, 1300ms);
                },
                { start_menu, battle_menu_now, battle_text_now }
            );
            if (seen == 0){
                pbf_mash_button(rt.context, BUTTON_B, 500ms);
                rt.context.wait_for_all_requests();
                rt.scene_quick_ends++;
                rt.scene_quick_ms += (uint64_t)std::chrono::duration_cast<Milliseconds>(current_time() - last).count();
                rt.console.log("Cutscene over (the start menu opened right after the last text): " + what);
                return false;
            }
            rt.scene_quick_misses++;
            rt.console.log(
                seen < 0
                    ? "The start menu did not open after the last text: the scene goes on."
                    : "More of the scene came while looking for its end.",
                COLOR_ORANGE
            );
            continue;
        }
        if (ret >= 0){
            nothing_in_row = 0;
        }
        switch (ret){
        case 0:{
            bool yes = answer_yes;
            if (yes){
                std::string question = story_read_dialog(rt);
                rt.console.log("Question: " + question);
                if (story_says(question, "nickname")){
                    yes = false;
                }
            }
            if (rt.scene_text != nullptr){
                rt.scene_text->question(story_read_page(rt), yes);
            }
            if (rt.gift_watch && !rt.gift_seen && !answer_yes){
                //  The scene of a gift: its one question is the nickname.
                rt.gift_seen = true;
                rt.console.log("A YES/NO box in the scene of a gift (the nickname): the Pokemon was handed over.", COLOR_BLUE);
            }
            pbf_wait(rt.context, 300ms);
            pbf_press_button(rt.context, yes ? BUTTON_A : BUTTON_B, 160ms, 840ms);
            break;
        }
        case 1:{
            if (rt.gift_watch && !rt.gift_seen){
                //  "<player> received the HITMONLEE from the KARATE MASTER.",
                //  "Do you want to give a nickname to this KABUTO?",
                //  "KABUTO was transferred to BILL'S PC."
                const std::string text = story_read_dialog(rt);
                if (story_says(text, "received") || story_says(text, "nickname") ||
                    story_says(text, "transferred") || story_says(text, "was sent")
                ){
                    rt.gift_seen = true;
                    rt.console.log("The Pokemon was handed over: \"" + text + "\"", COLOR_BLUE);
                }
            }
            if (rt.scene_text != nullptr && !answer_yes){
                //  Somebody wants to know what the scene says: the page is
                //  read before it is pressed away.
                if (story_wait_for_page(rt, 5000ms, true) == StoryPage::QUESTION){
                    break;
                }
                (void)rt.scene_text->page(story_read_page(rt));
                if (!rt.scene_text->was_new() &&
                    ++dialog_in_row % 5 == 0 && current_time() - start >= min_time
                ){
                    //  Nothing new to read, again and again: a place that only
                    //  looks like a text box? (The check presses B, also when
                    //  there is a text after all: look anew then.)
                    if (in_overworld(rt.console, rt.context)){
                        rt.console.log("Cutscene over: " + what);
                        return false;
                    }
                    break;
                }
                pbf_press_button(rt.context, BUTTON_B, 160ms, 340ms);
                rt.context.wait_for_all_requests();
                text_pressed = current_time();
                break;
            }
            //  Answering YES, not this check: it presses START and then B,
            //  and B goes to the text (Oak's aide on Route 15: five pages,
            //  the B's of the check went through them and said NO).
            if (!answer_yes &&
                ++dialog_in_row % 5 == 0 && current_time() - start >= min_time &&
                in_overworld(rt.console, rt.context)
            ){
                rt.console.log("Cutscene over: " + what);
                return false;
            }
            if (!answer_yes){
                //  B advances the text (and never says YES to anything).
                pbf_press_button(rt.context, BUTTON_B, 160ms, 340ms);
                rt.context.wait_for_all_requests();
                text_pressed = current_time();
                break;
            }
            //  A question to say YES to may come: B on its YES/NO box is a NO
            //  (the bikers on Three Island: no battles, and they stay). The
            //  box comes up the moment the text is printed, so B only goes
            //  to a page that waits with its advance arrow.
            VideoSnapshot screen = rt.console.video().snapshot();
            SelectionDialogDetector yes_no_now(COLOR_RED);
            AdvanceWhiteDialogDetector arrow(COLOR_RED);
            if (screen && yes_no_now.detect(screen)){
                //  The YES/NO box: the next round answers it.
                pbf_wait(rt.context, 100ms);
                break;
            }
            if (screen && arrow.detect(screen)){
                no_arrow_since = WallClock::max();
                if (rt.scene_text != nullptr){
                    rt.scene_text->page(story_read_page(rt));
                }
                pbf_press_button(rt.context, BUTTON_B, 160ms, 340ms);
                rt.context.wait_for_all_requests();
                text_pressed = current_time();
                break;
            }
            WallClock now = current_time();
            if (no_arrow_since == WallClock::max()){
                no_arrow_since = now;
            }
            if (now - no_arrow_since >= 2500ms && now - no_arrow_since < 8s){
                //  The last page of a message has no advance arrow (only
                //  the pages before it do): it waits for A all the same.
                //  Real text there (not a floor that looks like a text
                //  box): A now, not after 8 seconds. (The Safari Zone's
                //  desk: three such pages, the 40 seconds of the scene ran
                //  out.) A YES/NO box is answered in its own round.
                const std::string text = rt.scene_text == nullptr ? story_read_dialog(rt) : story_read_page(rt);
                int letters = 0;
                for (char ch : text){
                    letters += std::isalpha((unsigned char)ch) ? 1 : 0;
                }
                if (rt.scene_text != nullptr){
                    rt.scene_text->page(text);
                }
                if (letters >= 8){
                    rt.console.log("Last page of a text (no advance arrow): A. \"" + text + "\"");
                    no_arrow_since = WallClock::max();
                    pbf_press_button(rt.context, BUTTON_A, 160ms, 340ms);
                    rt.context.wait_for_all_requests();
                    text_pressed = current_time();
                    break;
                }
            }
            if (now - no_arrow_since >= 8s){
                //  A box that never shows the arrow: A advances it too (and
                //  says YES to a box the detector does not see). One that
                //  stays after a few A's may be a place that only looks
                //  like a text box: is the player free?
                if (++no_arrow_times >= 3 && current_time() - start >= min_time &&
                    in_overworld(rt.console, rt.context)
                ){
                    rt.console.log("Cutscene over: " + what);
                    return false;
                }
                rt.console.log("Text without the advance arrow: A.", COLOR_ORANGE);
                no_arrow_since = WallClock::max();
                pbf_press_button(rt.context, BUTTON_A, 160ms, 340ms);
                break;
            }
            //  The text is still printing.
            pbf_wait(rt.context, 200ms);
            break;
        }
        case 3:
        case 4:
            //  The battle text detectors also take some overworld places
            //  for a text box.
            if (in_overworld(rt.console, rt.context)){
                if (current_time() - start >= min_time){
                    rt.console.log("Cutscene over: " + what);
                    return false;
                }
                break;
            }
            rt.console.log("A battle is on screen: " + what);
            return true;
        case 2:
            rt.console.log("A battle is on screen: " + what);
            return true;
        default:
            if (current_time() - start >= min_time){
                //  The start menu only opens when the player is free to move.
                //  (Somebody walks up between two texts: the B's of
                //  in_overworld() would press the next one away. They have
                //  their turn for a text without the usual box.)
                const bool with_b = rt.scene_text == nullptr || ++nothing_in_row % 3 == 0;
                if (with_b ? in_overworld(rt.console, rt.context) : start_menu_opens(rt)){
                    rt.console.log("Cutscene over: " + what);
                    return false;
                }
            }else if (!answer_yes){
                //  Texts without the usual box ("received X!" fanfares).
                pbf_press_button(rt.context, BUTTON_B, 160ms, 340ms);
            }
        }
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "story_cutscene(): Still not back in the overworld after: " + what,
        rt.console
    );
}


namespace{
//  Nothing came up on A: the player may not face what to talk to. The tap
//  that turns them can be missed by the game (the Mansion statues, now and
//  then, with the same inputs that work other times). Turn again, with a
//  moment of standing still first. (Facing it already, the tap only
//  bumps into it.)
void face_again(StoryRuntime& rt, const std::string& what){
    if (rt.facing == DPAD_NONE){
        return;
    }
    rt.console.log(
        "No text at " + what + ". Turning " + std::string(dpad_name(rt.facing)) + " again.",
        COLOR_ORANGE
    );
    pbf_wait(rt.context, 500ms);
    pbf_press_dpad(rt.context, rt.facing, frames_to_ms(4), frames_to_ms(14));
    rt.context.wait_for_all_requests();
}

//  A wild battle that began on the last tile of the walk (or on the turn at
//  its end) came up instead of the text. It is fought like any other on the
//  way. The turn may be lost in it: once more. (Pokemon Mansion, 29 December
//  2026: a RATICATE on the last tile in front of a statue. A was pressed
//  three times for the switch's question, then B for the overworld in front
//  of the battle menu, and it took a load of the save.)
//  "may_be_gone": no turn toward an item that may not be there. Facing that
//  way already, it is a step onto its tile, and the next walk starts from
//  there. (Where the walk ended another way, the player does not face it yet:
//  the Moon Stone in a wall of Pokemon Mansion 1F.)
//  False: it was no battle, only a place that looks like one's text.
bool wild_battle_before_talk(StoryRuntime& rt, const std::string& what, bool may_be_gone = false){
    rt.console.log("A wild battle from the end of the walk, before the text at " + what + ".", COLOR_ORANGE);
    const DpadPosition toward = rt.facing;
    if (story_battle(rt, StoryBattleKind::WILD, what + " (before the text)") == StoryBattleResult::NO_BATTLE){
        return false;
    }
    rt.facing = DPAD_NONE;
    if (toward != DPAD_NONE && (!may_be_gone || toward != rt.last_run_direction)){
        wait_for_still_screen(rt);
        story_face(rt, toward);
    }
    return true;
}

//  The battle of wild_battle_before_talk(), should its black screen have been
//  missed: its menu, with B through its texts.
bool wild_battle_menu(StoryRuntime& rt){
    BattleMenuWatcher battle_menu(COLOR_RED);
    rt.context.wait_for_all_requests();
    return run_until<ProControllerContext>(
        rt.console, rt.context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_B, 5000ms);
            pbf_wait(context, 1000ms);
        },
        { battle_menu }
    ) >= 0;
}
}

//  A wild battle from the last tile only shows after the walk, and the start
//  menu does not open in it: + and B went into the battle of a KADABRA, and it
//  took a load of the save (Cerulean Cave, 2 January 2027: the MAX REPEL on the
//  way to MEWTWO). The game starts a battle before it looks at the buttons, so
//  where the start menu opens there is none.
void story_battle_before_menu(StoryRuntime& rt, const std::string& what){
    if (!rt.wild_at_stop){
        return;
    }
    rt.wild_at_stop = false;
    StartMenuWatcher start_menu(COLOR_RED);
    BlackScreenWatcher battle_starting(COLOR_RED);
    AdvanceBattleDialogWatcher battle_text(COLOR_RED);
    rt.context.wait_for_all_requests();
    const int seen = run_until<ProControllerContext>(
        rt.console, rt.context,
        [](ProControllerContext& context){
            pbf_press_button(context, BUTTON_PLUS, 200ms, 3300ms);
        },
        { start_menu, battle_starting, battle_text }
    );
    if (seen == 1 || seen == 2){
        rt.console.log("A wild battle from the end of the walk, before the start menu: " + what + ".", COLOR_ORANGE);
        story_battle(rt, StoryBattleKind::WILD, what + " (before the start menu)");
        wait_for_still_screen(rt);
        return;
    }
    pbf_mash_button(rt.context, BUTTON_B, 500ms);
    rt.context.wait_for_all_requests();
}

namespace{

//  To where the one talked to may stand instead: one step, then turn.
void go_to_talk_alt(StoryRuntime& rt, const StoryTalkAlt& alt, const std::string& what){
    rt.console.log("No text box at " + what + ": trying where it may stand instead.", COLOR_ORANGE);
    if (alt.move != DPAD_NONE){
        bool moved = false;
        story_checked_step(
            rt, alt.move, false, false, StoryBattleKind::WILD, what + " (the other spot)", true, &moved
        );
        if (moved){
            rt.talk_alt_back =
                alt.move == DPAD_UP ? DPAD_DOWN :
                alt.move == DPAD_DOWN ? DPAD_UP :
                alt.move == DPAD_LEFT ? DPAD_RIGHT : DPAD_LEFT;
        }
    }
    story_face(rt, alt.face);
}

}

bool story_talk_start(
    StoryRuntime& rt, const std::string& what, const StoryTalkAlt& alt, bool may_be_gone, int patience
){
    rt.console.log("Talking: " + what);
    int ret = -1;
    int battles = 0;    //  wild ones, before the text
    if (patience > 0){
        //  The one to talk to walks around (the doctor of the Cinnabar Lab:
        //  one tile each way from where he starts, a step every second or
        //  two). The player faces a tile he comes by, from outside his
        //  tiles: A there until he is on it. No turning again: toward a
        //  free tile that is a step.
        const WallClock deadline = current_time() + std::chrono::seconds(patience);
        int presses = 0;
        while (ret < 0 && current_time() < deadline){
            WhiteDialogWatcher dialog(COLOR_RED);
            AdvanceBattleDialogWatcher battle_text(COLOR_RED);
            rt.context.wait_for_all_requests();
            ret = run_until<ProControllerContext>(
                rt.console, rt.context,
                [](ProControllerContext& context){
                    pbf_press_button(context, BUTTON_A, 160ms, 1340ms);
                },
                { dialog, battle_text }
            );
            presses++;
        }
        if (ret < 0){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "story_talk_start(): The one to talk to walks around and did not come by in " +
                std::to_string(patience) + " seconds (" + std::to_string(presses) + " presses of A): " + what +
                ". The player is probably not where the route expects.",
                rt.console
            );
        }
        rt.console.log(what + ": came by at press " + std::to_string(presses) + " of A.");
        return true;
    }
    for (int spot = 0; spot < (alt.on ? 2 : 1) && ret < 0; spot++){
        if (spot == 1){
            go_to_talk_alt(rt, alt, what);
        }
        //  With another spot, one try here: turning again is a step when
        //  no one is there (Celio: two steps down, then the other spot
        //  was tried from the wrong tile).
        //  An item that may be gone: one try (turning again would be a
        //  step onto its tile).
        const int attempts = (alt.on && spot == 0) || may_be_gone ? 1 : 3;
        for (int attempt = 0; attempt < attempts && ret < 0; attempt++){
            if (attempt > 0){
                face_again(rt, what);
            }
            WhiteDialogWatcher dialog(COLOR_RED);
            AdvanceBattleDialogWatcher battle_text(COLOR_RED);
            BlackScreenWatcher battle_starting(COLOR_RED);
            std::vector<PeriodicInferenceCallback> callbacks{dialog, battle_text};
            const bool wild = rt.wild_before_talk && battles < STORY_MAX_BATTLES_AFTER_WALK;
            if (wild){
                callbacks.emplace_back(battle_starting);
            }
            rt.context.wait_for_all_requests();
            ret = run_until<ProControllerContext>(
                rt.console, rt.context,
                [](ProControllerContext& context){
                    for (int i = 0; i < 2; i++){
                        pbf_press_button(context, BUTTON_A, 160ms, 1840ms);
                    }
                },
                callbacks
            );
            //  (The text of a battle, and no black screen before it: the video
            //  missed that. What is talked to says something first. Where a
            //  trainer may have come, the step after this one sees to it.)
            if (ret == 2 || (ret == 1 && wild && !rt.trainer_before_talk)){
                battles++;
                if (wild_battle_before_talk(rt, what, may_be_gone) || ret == 2){
                    //  (Not one of the tries.)
                    ret = -1;
                    attempt = -1;
                }
            }
        }
    }
    rt.wild_before_talk = false;
    if (ret < 0 && may_be_gone){
        rt.console.log("No text: the item is not there (picked up before). Walking on.", COLOR_ORANGE);
        return false;
    }
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "story_talk_start(): No text box after pressing A at: " + what +
            ". The player is probably not where the route expects.",
            rt.console
        );
    }
    return true;
}


namespace{

//  (Build 63) Three times A and no text: before the step fails, a look at
//  what the game is doing. A text or menu the video did not see keeps the
//  inputs (B closes it, and the picture of it is saved), and for a Rock
//  Smash rock a step toward it shows whether it is still there (the build
//  61 run: "No text at Rock Smash" three times at the second rock of
//  Kindle Road, then the failure that cost the trip its Slugma).
//  Returns 0: look for the text once more; 1: nothing to talk to (the rock
//  is gone), go on.
int talk_unstick(StoryRuntime& rt, const std::string& what){
    rt.console.log(
        "No text at " + what + " after three tries: looking at what the game is doing.",
        COLOR_ORANGE
    );
    story_save_picture(rt, "NoText-" + what);
    if (rt.wild_before_talk && wild_battle_menu(rt)){
        wild_battle_before_talk(rt, what);
        return 0;
    }
    story_back_to_overworld(rt, "no text at " + what);
    if (what == "Rock Smash" && rt.facing != DPAD_NONE){
        const DpadPosition toward = rt.facing;
        bool moved = true;
        story_checked_step(
            rt, toward, false, false, StoryBattleKind::WILD,
            what + " (is the rock there?)", false, &moved
        );
        if (moved){
            rt.console.log(
                "The player stepped " + std::string(dpad_name(toward)) + ": no rock there (smashed before). "
                "Stepping back and going on.",
                COLOR_ORANGE
            );
            story_checked_step(
                rt, opposite(toward), false, false, StoryBattleKind::WILD,
                what + " (back)", false, &moved
            );
            return 1;
        }
        rt.console.log("The rock is there (the step bumps into it): looking for the text once more.", COLOR_ORANGE);
        story_face(rt, toward);
    }
    return 0;
}

}

bool story_talk_answer(
    StoryRuntime& rt, bool yes, const std::string& what, const StoryTalkAlt& alt,
    bool may_be_given, int patience
){
    rt.console.log(std::string(yes ? "Talking and answering YES: " : "Talking and answering NO: ") + what);
    //  One A starts the conversation, more A advance the text. They are
    //  spaced out so the YES/NO box is seen before an A answers it. If no
    //  text comes up at all, the player is turned again.
    int ret = -1;
    int battles = 0;    //  wild ones, before the text
    //  The one talked to walks around (see story_talk_start()): A until it
    //  comes by, without turning again.
    const WallClock patient_until = current_time() + std::chrono::seconds(std::max(0, patience));
    for (int pass = 0; pass < 2 && ret < 0; pass++){
        if (pass == 1){
            //  (Build 63) Another look, once, for what talks (not for the
            //  ones that walk around or stand at another spot).
            if (alt.on || patience > 0){
                break;
            }
            if (talk_unstick(rt, what) == 1){
                return false;
            }
        }
        for (int spot = 0; spot < (alt.on ? 2 : 1) && ret < 0; spot++){
            if (spot == 1){
                go_to_talk_alt(rt, alt, what);
            }
            //  With another spot, one try here (turning again is a step when
            //  no one is there).
            const int attempts = patience > 0 ? 1000000 : (alt.on && spot == 0 ? 1 : 3);
            for (int attempt = 0; attempt < attempts; attempt++){
                if (patience > 0 && attempt > 0 && current_time() >= patient_until){
                    break;
                }
                if ((attempt > 0 || pass > 0) && patience <= 0){
                    face_again(rt, what);
                }
                SelectionDialogWatcher yes_no(COLOR_RED);
                WhiteDialogWatcher text(COLOR_RED);
                BlackScreenWatcher battle_starting(COLOR_RED);
                std::vector<PeriodicInferenceCallback> callbacks{yes_no, text};
                if (rt.wild_before_talk && battles < STORY_MAX_BATTLES_AFTER_WALK){
                    callbacks.emplace_back(battle_starting);
                }
                rt.context.wait_for_all_requests();
                ret = run_until<ProControllerContext>(
                    rt.console, rt.context,
                    [](ProControllerContext& context){
                        pbf_press_button(context, BUTTON_A, 160ms, 2840ms);
                    },
                    callbacks
                );
                if (ret == 2){
                    battles++;
                    wild_battle_before_talk(rt, what);
                    //  (Not one of the tries.)
                    ret = -1;
                    attempt = -1;
                    continue;
                }
                if (ret >= 0){
                    break;
                }
            }
        }
    }
    rt.wild_before_talk = false;
    const bool text_seen = ret == 1;
    if (ret == 1){
        //  The text is up: on to the question, the A presses still spaced
        //  out from the first one (the box may come up on its own once the
        //  text is printed). Blaine's fourth question has a page more in
        //  Spanish than in English, and others do as well: with five times A
        //  a tester's game stood one page before the box (30 December 2026).
        //  Five where the question often does not come (STRENGTH).
        const int pages = what == "Use Strength" ? 5 : 9;
        SelectionDialogWatcher yes_no(COLOR_RED);
        ret = run_until<ProControllerContext>(
            rt.console, rt.context,
            [pages](ProControllerContext& context){
                for (int i = 0; i < pages; i++){
                    pbf_wait(context, 2700ms);
                    pbf_press_button(context, BUTTON_A, 160ms, 140ms);
                }
                pbf_wait(context, 2700ms);
            },
            { yes_no }
        );
    }
    if (ret < 0 && text_seen && what == "Use Strength"){
        //  Strength is on already (used on this map before, no warp since):
        //  the boulder only says "STRENGTH made it possible to move boulders
        //  around." (EventScript_AlreadyUsedStrength). Close it and go on.
        rt.console.log("Strength is on already: no question. Going on.", COLOR_ORANGE);
        pbf_mash_button(rt.context, BUTTON_B, 2000ms);
        rt.context.wait_for_all_requests();
        return false;
    }
    if (ret < 0 && text_seen && may_be_given){
        //  What the question gives was given before (a fishing rod: "How are
        //  the fish biting?"): a line of text and no question. The A's that
        //  looked for it closed that text and may have opened it again: B
        //  closes it, and the scene after this step sees to the rest.
        rt.console.log(what + ": text, but no question: given before. Going on.", COLOR_ORANGE);
        pbf_mash_button(rt.context, BUTTON_B, 2500ms);
        rt.context.wait_for_all_requests();
        return false;
    }
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "story_talk_answer(): No YES/NO box at: " + what,
            rt.console
        );
    }
    //  The cursor starts on YES. B answers NO.
    pbf_wait(rt.context, 300ms);
    pbf_press_button(rt.context, yes ? BUTTON_A : BUTTON_B, 160ms, 840ms);
    rt.context.wait_for_all_requests();
    return true;
}


namespace{
//  "Faster battles": the nurse by what is on the screen instead of by the
//  clock. heal_at_pokecenter() presses A for 8 seconds and B for 5, then
//  the scene after it waits for the end (some 16 seconds in all, in the
//  logs of December 2026); the game needs about half of that. Here: A to
//  her YES/NO box, YES, then B for the texts and + now and then: the start
//  menu opens the moment she is done. (Never A after the YES: on a free
//  player it talks to her again.)
//  0: no text came (the caller heals the usual way), 1: no YES/NO box
//  seen (her texts were pressed through all the same, as before: the
//  caller waits for the end of the scene), 2: healed, the player free.
int story_heal_quick(StoryRuntime& rt, const std::string& where){
    const WallClock begin = current_time();
    {
        WhiteDialogWatcher dialog(COLOR_RED);
        rt.context.wait_for_all_requests();
        const int ret = run_until<ProControllerContext>(
            rt.console, rt.context,
            [](ProControllerContext& context){
                ssf_press_left_joystick(context, {0, +1}, 0ms, 10000ms);
                ssf_mash1_button(context, BUTTON_A, 10000ms);
            },
            { dialog }
        );
        if (ret < 0){
            rt.console.log("Healing: no text from the nurse; the usual way.", COLOR_ORANGE);
            pbf_mash_button(rt.context, BUTTON_B, 2000ms);
            rt.context.wait_for_all_requests();
            return 0;
        }
    }
    {
        //  Her question is the second page. A only where a page waits for
        //  it (the red arrow), and then the time to print the question and
        //  see its box: with an A every half second the next A answers the
        //  box before it has been there for the 250 ms that tell it. Without
        //  an arrow an A all the same, after the time that the question
        //  needs. (Until 23 December 2026 the box was seen in none of 19
        //  heals: it was looked for where the other questions have theirs,
        //  and her red letters were taken for the arrow.)
        bool asked = false;
        for (int looks = 0; looks < 4 && !asked; looks++){
            NurseQuestionWatcher yes_no(COLOR_RED);
            AdvanceWhiteDialogWatcher arrow(COLOR_RED);
            rt.context.wait_for_all_requests();
            asked = wait_until(rt.console, rt.context, current_time() + 2700ms, { yes_no, arrow }) == 0;
            if (!asked){
                pbf_press_button(rt.context, BUTTON_A, 160ms, 140ms);
            }
        }
        if (!asked){
            rt.quick_heal_misses++;
            rt.console.log("Healing: her YES/NO box was not seen; B for the rest, as before.", COLOR_ORANGE);
            pbf_mash_button(rt.context, BUTTON_B, 5000ms);
            rt.context.wait_for_all_requests();
            return 1;
        }
    }
    pbf_wait(rt.context, 300ms);
    pbf_press_button(rt.context, BUTTON_A, 160ms, 340ms);
    Milliseconds menu_after(0);
    {
        StartMenuWatcher start_menu(COLOR_RED);
        rt.context.wait_for_all_requests();
        const WallClock answered = current_time();
        const int ret = run_until<ProControllerContext>(
            rt.console, rt.context,
            [](ProControllerContext& context){
                for (int i = 0; i < 25; i++){
                    pbf_press_button(context, BUTTON_B, 80ms, 320ms);
                    pbf_press_button(context, BUTTON_PLUS, 80ms, 520ms);
                }
            },
            { start_menu }
        );
        if (ret < 0){
            rt.console.log("Healing: the start menu did not open after her texts; the usual end of the scene.", COLOR_ORANGE);
            return 1;
        }
        menu_after = std::chrono::duration_cast<Milliseconds>(current_time() - answered);
    }
    pbf_mash_button(rt.context, BUTTON_B, 500ms);
    rt.context.wait_for_all_requests();
    //  Her machine alone takes 3.2 (one Pokemon) to 5.3 seconds (six), and
    //  she talks before and after it. A menu that opens sooner opened after
    //  "We hope to see you again!", the answer to a NO: a YES that was lost.
    if (menu_after < 4000ms){
        rt.quick_heal_misses++;
        rt.console.log(
            "Healing: the start menu opened after " + std::to_string(menu_after.count()) +
            " ms, too soon for a heal; the usual way.",
            COLOR_ORANGE
        );
        return 0;
    }
    rt.quick_heals++;
    rt.quick_heal_ms += (uint64_t)std::chrono::duration_cast<Milliseconds>(current_time() - begin).count();
    rt.console.log("Healed at " + where + " (the start menu opened after her texts).");
    return 2;
}
}

void story_flee_over(StoryRuntime& rt){
    //  Also where the flag is off already: a visit for the POKeDEX puts the
    //  battle settings back that it started with, and the fleeing of then with
    //  them.
    rt.flee_until_heal = false;
    rt.sparing_hp = false;
    rt.battle.wild_run = rt.laps.on || rt.always_wild_run;
    rt.laps.saved.wild_run = rt.always_wild_run;
}

namespace{
//  After a heal the player stands in front of a nurse. Anywhere else, someone
//  else was talked to, in a house beside the Pokemon Center: nobody is
//  healed, and a save here has no way on (Fuchsia City, 2 January 2027: the
//  story stopped after four tries from such a save). The last save has.
//  Only where this video showed it right at a heal before.
void check_at_nurse(StoryRuntime& rt, const std::string& where){
    double fit = -1;
    for (int look = 0; look < 2; look++){
        if (look > 0){
            pbf_mash_button(rt.context, BUTTON_B, 1000ms);
            rt.context.wait_for_all_requests();
        }
        AutoStoryScroll::Screen picture;
        if (!story_take_picture(rt, picture)){
            return;
        }
        fit = AutoStoryPlace::nurse_fit(picture);
        if (fit >= AutoStoryPlace::MIN_NURSE_FIT){
            rt.nurses_seen++;
            return;
        }
    }
    char text[16];
    snprintf(text, sizeof(text), "%.3f", fit);
    rt.console.log(
        "Healing: the player does not stand in front of a nurse (fit " + std::string(text) + ").",
        COLOR_ORANGE
    );
    if (rt.nurses_seen > 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "story_heal(): This is no Pokemon Center: " + where +
            ". The route came out somewhere else.",
            rt.console
        );
    }
}
}

void story_heal(StoryRuntime& rt, const std::string& where, bool mid_step){
    StoryMemoryScope memory_scope("healing");
    rt.console.log("Healing: " + where);
    story_note(rt, "Healing at the Pokemon Center");
    //  (Not again and again where it does not work: it takes longer then.)
    const bool try_quick = rt.battle.fast_end && (rt.quick_heals > 0 || rt.quick_heal_misses < 3);
    const int quick = try_quick ? story_heal_quick(rt, where) : 0;
    if (quick == 0){
        heal_at_pokecenter(rt.console, rt.context);
    }
    if (quick < 2){
        story_cutscene(rt, 0ms, 30s, false, "Nurse at " + where);
    }
    check_at_nurse(rt, where);
    rt.lead_fainted = false;
    rt.memory.pp_restored();
    //  Everyone is up again, at full HP.
    rt.memory.team_down.clear();
    for (double& hp : rt.memory.team_hp){
        hp = -1;
    }
    story_flee_over(rt);
    rt.facing = DPAD_UP;
    if (!rt.save_after_heal || (!mid_step && rt.next_is_save)){
        return;
    }
    //  In front of the nurse: a good place to come back to.
    story_save_and_note(rt, mid_step ? rt.step_index : rt.step_index + 1, rt.has_dex);
    rt.facing = DPAD_UP;
}

namespace{
std::string gigabytes(size_t bytes){
    char buffer[32];
    snprintf(buffer, sizeof(buffer), "%.2f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
    return buffer;
}
}

void story_log_memory(StoryRuntime& rt, bool force){
    WallClock now = current_time();
    if (!force && rt.last_memory_log != WallClock::min() && now - rt.last_memory_log < std::chrono::minutes(5)){
        return;
    }
    rt.last_memory_log = now;
    MemoryUsage memory = process_memory_usage();
    rt.console.log(
        "Memory: program " + gigabytes(memory.process_physical_memory) +
        " (virtual " + gigabytes(memory.process_virtual_memory) + "), system " +
        gigabytes(memory.total_used_system_memory) + " of " + gigabytes(memory.total_system_memory) + " in use."
    );
    rt.console.log(story_memory_summary());
}

std::set<std::string> story_species_list(const char* text){
    std::set<std::string> species;
    std::string list = text == nullptr ? "" : text;
    size_t start = 0;
    while (start <= list.size()){
        size_t comma = list.find(',', start);
        std::string slug = list.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        //  A place's list has how often each comes behind its name.
        slug = slug.substr(0, slug.find(':'));
        if (!slug.empty()){
            species.insert(slug);
        }
        if (comma == std::string::npos){
            break;
        }
        start = comma + 1;
    }
    return species;
}

static std::string story_label_slug(const char* label){
    std::string slug;
    for (const char* p = label; *p; p++){
        slug += (char)std::tolower((unsigned char)*p);
    }
    return slug;
}

std::set<std::string> story_dex_step_species(
    const StoryStep& step, const std::set<std::string>& left, bool short_team
){
    std::set<std::string> species = story_species_list(step.text);
    if (short_team){
        species.erase("electrode");     //  VOLTORB is not trained to 30.
    }
    for (const std::string& label : left){
        species.erase(story_label_slug(label.c_str()));
    }
    return species;
}

std::set<std::string> story_caught_before(
    const StoryScript& script, size_t segment, size_t step,
    const std::set<std::string>& left, bool short_team
){
    std::set<std::string> caught;
    for (size_t s = 0; s <= segment && s < script.segment_count; s++){
        const StorySegment& part = script.segments[s];
        const size_t end = s == segment ? std::min<size_t>(step, part.step_count) : part.step_count;
        //  The steps of a Pokemon that is there once and is gone for only when
        //  the table has it (SKIP_IF_OWNED): the table alone says whether it was
        //  caught. A start after them does not (a segment of the collection
        //  started by hand, with the SNORLAX of the segment before still asleep).
        //  Before the collection: only what an option catches early. The story
        //  itself comes by it later (ZAPDOS, chapter 11), and does not go on
        //  without it.
        size_t by_the_table_until = 0;
        for (size_t k = 0; k < end; k++){
            const StoryStep& each = script.step(part, k);
            if ((each.type == StepType::SKIP_IF_OWNED && part.chapter >= 20) || each.type == StepType::SKIP_UNLESS_BIRD){
                by_the_table_until = std::max(by_the_table_until, k + (size_t)std::max(0, (int)each.p0) + 1);
            }
            if (each.type == StepType::CATCH || each.type == StepType::SKIP_IF_DEX || each.type == StepType::ROAM){
                const std::set<std::string> species = each.type == StepType::SKIP_IF_DEX
                    ? story_dex_step_species(each, left, short_team)
                    : story_species_list(each.text);
                caught.insert(species.begin(), species.end());
            }else if (each.type == StepType::BATTLE && each.p1 == 2 && k >= by_the_table_until &&
                left.count(each.label) == 0
            ){
                //  (Not one that was left for later.)
                caught.insert(story_label_slug(each.label));
            }
        }
    }
    return caught;
}

StoryPlaceWanted story_place_wanted(const StoryRuntime& rt, const StoryStep& step){
    StoryPlaceWanted place;
    if (rt.collection == nullptr){
        return place;
    }
    for (const auto& item : story_place_species(step.text, rt.collection->game())){
        if (rt.collection->needed(item.first) > 0){
            place.here.insert(item);
        }
    }
    for (const auto& item : place.here){
        if (!rt.collection->wants(item.first)){
            continue;
        }
        place.wanted.insert(item.first);
        auto best = rt.collect_best.find(item.first);
        const bool worth = story_place_worth(item.second, best == rt.collect_best.end() ? 0 : best->second);
        (worth ? place.looked_for : place.in_passing).insert(item.first);
    }
    return place;
}


void story_tell_collection(StoryRuntime& rt, const std::map<std::string, StoryCollectionCount>& now){
    auto tallies = [](const std::map<std::string, StoryCollectionCount>& counts){
        std::map<std::string, AIPlaysAll::Collection::Tally> ret;
        for (const auto& item : counts){
            ret[item.first] = {item.second.caught, item.second.shiny};
        }
        return ret;
    };
    AIPlaysAll::Collection::table_saved(
        "PokemonFRLG", rt.collection != nullptr && rt.collection->game() == 1 ? "leafgreen" : "firered",
        tallies(rt.collection_at_save), tallies(now)
    );
}

void story_saved(StoryRuntime& rt, size_t resume_at){
    rt.save_unnoted = false;
    rt.resume_at = resume_at;
    rt.steps_since_save = 0;
    //  No reset comes back any more to the steps before this save.
    std::erase_if(rt.rescue_steps, [&](const std::pair<std::string, size_t>& step){
        return step.first != rt.segment_id || step.second < resume_at;
    });
    rt.caught_at_save = rt.caught;
    if (rt.collection != nullptr){
        const std::map<std::string, StoryCollectionCount> now = rt.collection->snapshot();
        story_tell_collection(rt, now);
        rt.collection_at_save = now;
    }
    rt.boxes_at_save = rt.boxes;
    rt.friend_at_save = rt.friend_records;
    rt.party_extras_at_save = rt.party_extras;
    rt.party_order_final_at_save = rt.party_order_final;
    rt.party_looks_left_at_save = rt.party_looks_left;
    rt.helper_last_at_save = rt.helper_last;
    rt.helper_known_at_save = rt.helper_known;
    rt.bag_revives_at_save = rt.bag_revives;
    rt.bag_restores_at_save = rt.bag_restores;
    rt.rods_in_bag_at_save = rt.rods_in_bag;
    rt.trip_wins_at_save = rt.trip_wins;
    rt.money_seen_at_save = rt.money_seen;
    rt.team_down_at_save = rt.memory.team_down;
    for (int i = 0; i < 6; i++){
        rt.team_hp_at_save[i] = rt.memory.team_hp[i];
    }
    if (rt.shiny_unsaved){
        rt.console.log("The shiny Pokemon caught is saved.", COLOR_BLUE);
    }
    rt.shiny_unsaved = false;
    //  Game options changed in this run are in the save now.
    rt.options_unsaved = false;
    story_note(rt, "The game is saved");
    if (rt.battle.fast_end){
        rt.console.log(story_fast_end_summary(rt));
    }
    if (rt.short_grass_look){
        rt.console.log(story_grass_look_summary(rt));
    }
    if (rt.standalone){
        //  No story to go on with: only the memory check below.
        rt.console.log("Saved.", COLOR_BLUE);
        story_log_memory(rt, true);
        MemoryUsage used = process_memory_usage();
        if (story_memory_too_high(used)){
            throw ProgramFinishedException(
                "The program uses " + gigabytes(used.process_virtual_memory) + " of the " +
                gigabytes(used.total_system_memory) + " of memory and could crash soon. The game was "
                "just saved: close the program completely (its main window too), open it again "
                "and start again from this save."
            );
        }
        return;
    }
    //  Saved at the end of the segment: the next one starts there.
    const bool next = resume_at >= rt.segment_steps && !rt.next_segment_id.empty();
    const std::string resume_segment = next ? rt.next_segment_id : rt.segment_id;
    const size_t resume_step = next ? 1 : resume_at + 1;
    const std::string where = resume_segment + ", step " + std::to_string(resume_step);
    rt.console.log(
        "Saved. To go on from this save later: start at segment " + where + ".",
        COLOR_BLUE
    );
    if (rt.on_saved){
        rt.on_saved(resume_segment, resume_step);
    }
    story_log_memory(rt, true);

    //  The program's memory use keeps growing on some computers (video
    //  pipeline) until it crashes after some hours. Stop here, right after
    //  a save, before that happens.
    //  (The two crashes seen happened with 6.4 and 7.9 GB committed on a
    //  12 GB computer, while it starts with about 2 GB.)
    MemoryUsage memory = process_memory_usage();
    if (story_memory_too_high(memory)){
        throw ProgramFinishedException(
            "Pokemon Automation uses " + gigabytes(memory.process_virtual_memory) + " of the " +
            gigabytes(memory.total_system_memory) + " of memory and could crash soon. The game was "
            "just saved: close Pokemon Automation completely (its main window too), open it again "
            "and start at segment " + where + "."
        );
    }
}

bool story_memory_too_high(const MemoryUsage& memory){
    return memory.total_system_memory > 0 && (
        memory.process_virtual_memory > memory.total_system_memory / 5 * 2 ||
        memory.process_physical_memory > memory.total_system_memory / 2
    );
}

void story_check_memory_at_start(StoryRuntime& rt){
    //  The memory use only goes down when Pokemon Automation is closed:
    //  starting the program again in the same window stops at the first
    //  save. Say so now instead.
    MemoryUsage memory = process_memory_usage();
    if (story_memory_too_high(memory)){
        throw UserSetupError(
            rt.console.logger(),
            "Pokemon Automation already uses " + gigabytes(memory.process_virtual_memory) + " of the " +
            gigabytes(memory.total_system_memory) + " of memory (it starts with less than 1 GB), and "
            "would stop again at the first save. Close Pokemon Automation completely (its main window "
            "too), open it again, then start this program."
        );
    }
}


namespace{

//  After YES to "Would you like to save the game?" (start_menu.c): the game
//  asks to overwrite the save there is, "There is already a saved file. Is
//  it okay to overwrite it?" with YES first, or, the first time after NEW
//  GAME over another game's save (new_game.c: gDifferentSaveFile), "WARNING!
//  There is a different game file that is already saved. ... Are you sure
//  you want to save now and overwrite the other save file?" over four pages
//  and then YES/NO with NO first. B there is NO: nothing saved. Then
//  "SAVING... DON'T TURN OFF THE POWER." and "{PLAYER} saved the game."
//  Returns whether the game saves.
bool story_confirm_save(StoryRuntime& rt){
    ConsoleHandle& console = rt.console;
    ProControllerContext& context = rt.context;
    auto has = [](const std::string& text, const char* part){
        return story_says(text, part);
    };
    const WallClock deadline = current_time() + 25s;
    bool warned = false;
    int idle = 0;
    while (current_time() < deadline){
        context.wait_for_all_requests();
        const std::string text = story_read_dialog(rt);
        if (has(text, "saving") || has(text, "turn off") || has(text, "the power") || has(text, "saved the")){
            return true;
        }
        SelectionArrowWatcher yes_arrow(COLOR_RED, &console.overlay(), SelectionArrowPositionConfirmationMenu::YES);
        SelectionArrowWatcher no_arrow(COLOR_RED, &console.overlay(), SelectionArrowPositionConfirmationMenu::NO);
        const int ret = wait_until(console, context, 500ms, { yes_arrow, no_arrow });
        if (ret == 0){
            //  Overwrite: YES.
            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
            continue;
        }
        if (ret == 1){
            //  NO first: the question after the WARNING. Up to YES.
            console.log("Overwriting the other game's save (the old game is lost): YES.", COLOR_ORANGE);
            pbf_press_dpad(context, DPAD_UP, 160ms, 340ms);
            continue;
        }
        //  Never A on the last question: NO is first there.
        const bool question = has(text, "sure") || has(text, "overwrite");
        const bool file = has(text, "different") || has(text, "game file");
        //  (In Spanish the question over the own save starts with a sentence of
        //  the warning, "Ya hay una partida guardada.", so that alone is none:
        //  the log told of a warning at every save.)
        const bool warning =
            has(text, "arning") || has(text, "other file") || has(text, "adventure") ||
            has(text, "entirely") || has(text, "will be") ||
            (file && story_language() == Language::English);
        if (!question && (file || warning)){
            if (warning && !warned){
                console.log("The game warns of another game's save (the first save after NEW GAME).", COLOR_ORANGE);
                warned = true;
            }
            //  The next page.
            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
            idle = 0;
            continue;
        }
        //  Text not read (as "WARNING!" before): after some time without a
        //  YES/NO box, the next page.
        if (++idle >= 3 && !question){
            console.log("Save text not read (\"" + text + "\"): A for the next page.", COLOR_ORANGE);
            pbf_press_button(context, BUTTON_A, 160ms, 640ms);
            idle = 0;
        }
    }
    return false;
}

}

std::string story_keep_picture(
    StoryRuntime& rt, const std::string& folder, const std::string& name, const ImageViewRGB32* image
){
    std::string file;
    for (char c : name){
        const bool plain = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_' || c == '.';
        file += plain ? c : '_';
    }
    if (file.empty()){
        file = now_to_filestring();
    }
    const std::string directory = SCREENSHOTS_PATH() + "AutoStory/" + folder + "/";
    const std::string path = directory + file.substr(0, 120) + ".jpg";
    try{
        bool saved = false;
        if (image != nullptr && *image){
            saved = image->save(path);
        }else{
            VideoSnapshot frame = rt.console.video().snapshot();
            saved = frame && frame.frame->save(path);
        }
        if (!saved){
            rt.console.log("Could not keep a picture at " + path + ".", COLOR_ORANGE);
            return "";
        }
        if (folder == "failures"){
            //  The names start with the time: the oldest come first.
            std::vector<std::string> kept;
            for (const Filesystem::Path& entry : Filesystem::list_directory(directory)){
                if (entry.extension().string() == ".jpg"){
                    kept.push_back(entry.string());
                }
            }
            std::sort(kept.begin(), kept.end());
            for (size_t c = 0; c + 100 < kept.size(); c++){
                Filesystem::remove(kept[c]);
            }
        }
    }catch (const std::exception& e){
        //  A picture for the user is never worth stopping the story for.
        rt.console.log("Could not keep a picture at " + path + ": " + e.what(), COLOR_ORANGE);
        return "";
    }
    return path;
}

void story_save(StoryRuntime& rt, bool has_pokedex, bool has_pokemon){
    StoryMemoryScope memory_scope("saving");
    ConsoleHandle& console = rt.console;
    ProControllerContext& context = rt.context;
    console.log(
        has_pokedex ? "Saving the game." :
        has_pokemon ? "Saving the game (no Pokedex yet)." :
        "Saving the game (no Pokemon yet)."
    );
    //  The start menu without POKeDEX: POKeMON, BAG, the player, SAVE, OPTION,
    //  EXIT. Before the first Pokemon also without POKeMON: BAG, the player,
    //  SAVE, ... where SAVE is the third entry (the player's place in the
    //  menu with POKeMON; moving to the fourth opened OPTION).
    const SelectionArrowPositionNoDexMenu save_entry = has_pokemon
        ? SelectionArrowPositionNoDexMenu::SAVE
        : SelectionArrowPositionNoDexMenu::TRAINER;
    //  As save_game_to_overworld(), with both start menus, the game's
    //  questions after YES answered (story_confirm_save()), and only done
    //  once the game saves: "SAVING..." or "saved the game" seen. (Before,
    //  a save that did not happen went on as saved: after NEW GAME over
    //  another game's save not one of a whole night's saves happened.)
    WallClock deadline = current_time() + 150s;
    int tries = 0;
    while (true){
        context.wait_for_all_requests();
        if (current_time() > deadline){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::SEND_ERROR_REPORT,
                "story_save(): The game did not save (tried for 2 minutes, " + std::to_string(tries) + " times).",
                console
            );
        }
        StartMenuWatcher start_menu(COLOR_RED);
        //  An open start menu shows within a frame or two: with "Faster
        //  battles" 0.6 seconds are enough to tell (not a second times the
        //  wait factor). Not less: the watcher only answers once it has
        //  seen the menu for 250 ms, so the 200 ms of before never saw it,
        //  every + closed or opened the menu again, and no save happened
        //  for 2 minutes (test log of 21 December 2026, build 0.3.17.2).
        const int menu = rt.battle.fast_end
            ? wait_until(console, context, current_time() + 600ms, { start_menu })
            : wait_until(console, context, 1000ms, { start_menu });
        if (menu != 0){
            pbf_press_button(context, BUTTON_PLUS, 200ms, 800ms);
            continue;
        }
        const bool at_save = has_pokedex
            ? move_cursor_to_position(console, context, SelectionArrowPositionStartMenu::SAVE)
            : move_cursor_to_position(console, context, save_entry);
        if (!at_save){
            pbf_mash_button(context, BUTTON_B, 500ms);
            continue;
        }
        pbf_press_button(context, BUTTON_A, 320ms, 400ms);
        context.wait_for_all_requests();

        //  "Would you like to save the game?" The YES/NO comes once the
        //  text is out: with Text Speed Slow that is about 4 seconds (a
        //  report of 3 December 2026: with 2 seconds here B closed the
        //  question each time and the save never happened).
        SelectionArrowWatcher save_arrow(COLOR_RED, &console.overlay(), SelectionArrowPositionConfirmationMenu::YES);
        if (wait_until(console, context, 7000ms, { save_arrow }) != 0){
            console.log("Unable to detect Save Arrow. Attempting to open start menu again.");
            pbf_mash_button(context, BUTTON_B, 500ms);
            continue;
        }
        console.log("Detected Save Arrow. Saving game.");
        //  The save card (place, badges, play time) for the user, one per
        //  segment: the latest save of it.
        if (tries == 0){
            const std::string kept = story_keep_picture(rt, "saves", rt.segment_id.empty() ? std::string("save") : rt.segment_id);
            if (!kept.empty()){
                console.log("The save card is kept at " + kept + ".");
                rt.last_save_picture = kept;
            }
        }
        pbf_press_button(context, BUTTON_A, 320ms, 200ms);
        tries++;
        if (story_confirm_save(rt)){
            break;
        }
        console.log("The game did not save (no \"SAVING...\" seen). Again.", COLOR_ORANGE);
        pbf_mash_button(context, BUTTON_B, 1500ms);
    }
    //  The game is saving: from here on its save is this one.
    rt.save_unnoted = true;
    if (rt.battle.fast_end){
        //  "Faster battles": B for "saved the game" and + now and then,
        //  until the start menu opens (the game takes no input while it
        //  writes). By the clock below, the end of a save took 6 to 7
        //  seconds in the logs of December 2026. Only where the start menu
        //  is gone while the game saves, as it should be: seen now, the
        //  menu would tell nothing.
        const WallClock begin = current_time();
        StartMenuWatcher menu_now(COLOR_RED);
        context.wait_for_all_requests();
        //  (0.5 s: the watcher needs 250 ms of the menu to answer.)
        if (wait_until(console, context, current_time() + 500ms, { menu_now }) != 0){
            StartMenuWatcher start_menu(COLOR_RED);
            const int ret = run_until<ProControllerContext>(
                console, context,
                [](ProControllerContext& context){
                    pbf_wait(context, 1000ms);
                    for (int i = 0; i < 20; i++){
                        pbf_press_button(context, BUTTON_B, 80ms, 320ms);
                        pbf_press_button(context, BUTTON_PLUS, 80ms, 520ms);
                    }
                },
                { start_menu }
            );
            if (ret == 0){
                pbf_mash_button(context, BUTTON_B, 500ms);
                context.wait_for_all_requests();
                rt.quick_saves++;
                rt.quick_save_ms += (uint64_t)std::chrono::duration_cast<Milliseconds>(current_time() - begin).count();
                console.log("Saved: the start menu opened after the game's texts.");
                return;
            }
            console.log("After saving: the start menu did not open; the usual way.", COLOR_ORANGE);
        }else{
            console.log("After saving: the start menu is still on the screen; the usual way.", COLOR_ORANGE);
        }
    }
    //  Let "SAVING... DON'T TURN OFF THE POWER." finish, then close the
    //  "saved the game" text.
    pbf_wait(context, 4000ms);
    pbf_mash_button(context, BUTTON_B, 1500ms);
    context.wait_for_all_requests();
    story_back_to_overworld(rt, "after saving");
}

void story_save_or_note_at_stop(const bool& saved, const std::function<void()>& save, const std::function<void()>& note){
    const auto stopped = [&]{
        if (saved){
            try{
                note();
            }catch (...){}
        }
    };
    try{
        save();
    }catch (ProgramCancelledException&){        //  The Stop button.
        stopped();
        throw;
    }catch (OperationCancelledException&){      //  A scope around it that ended.
        stopped();
        throw;
    }
}

void story_save_and_note(StoryRuntime& rt, size_t resume_at, bool has_pokedex, bool has_pokemon){
    //  (Not one from before: a save in the bedroom, or one whose texts did not
    //  close.)
    rt.save_unnoted = false;
    story_save_or_note_at_stop(
        rt.save_unnoted,
        [&]{ story_save(rt, has_pokedex, has_pokemon); },
        [&]{
            rt.console.log("Stopped right after the game saved: the save is noted all the same.", COLOR_BLUE);
            story_saved(rt, resume_at);
        }
    );
    story_saved(rt, resume_at);
}


namespace{

//  The digits of the game's normal font (FONT_NORMAL, latin_normal.png):
//  the main color of glyph rows 2 to 10, 5 pixels (bit 4 = the left one).
//  A digit takes 6 pixels.
const uint8_t LOAD_MENU_DIGITS[10][9] = {
    {14, 17, 17, 17, 17, 17, 17, 17, 14},
    { 4, 12,  4,  4,  4,  4,  4,  4, 14},
    {14, 17, 17,  1,  2,  4,  8, 16, 31},
    {14, 17,  1,  1,  6,  1,  1, 17, 14},
    { 6, 10, 10, 18, 18, 18, 31,  2,  2},
    {31, 16, 16, 16, 30,  1,  1, 17, 14},
    {14, 17, 16, 16, 30, 17, 17, 17, 14},
    {31,  1,  1,  1,  2,  2,  4,  4,  4},
    {14, 17, 17, 17, 14, 17, 17, 17, 14},
    {14, 17, 17, 17, 15,  1,  1, 17, 14},
};

}

int read_load_menu_dex_count(const ImageViewRGB32& screen){
    //  The load menu (main_menu.c): the CONTINUE window at tile (3, 1).
    //  PrintDexCount prints "POKeDEX" at (2, 50) in it and the number at
    //  (62, 50): on the game screen from x = 86, y = 58. Blue text (a boy's
    //  save: RGB(4, 16, 31)) or pink text (a girl's: RGB(31, 3, 21)) with a
    //  light gray shadow on white; the main color of the glyphs is matched
    //  pixel by pixel (at the centers of the game's pixels).
    ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
    const size_t width = game.width();
    const size_t height = game.height();
    if (width < 240 || height < 160){
        return -1;
    }
    const double sx = (double)width / 240.0;
    const double sy = (double)height / 160.0;
    auto pixel = [&](int x, int y){
        const size_t px = std::min(width - 1, (size_t)((x + 0.5) * sx));
        const size_t py = std::min(height - 1, (size_t)((y + 0.5) * sy));
        return game.pixel(px, py);
    };
    auto ink = [&](int x, int y){
        const uint32_t p = pixel(x, y);
        const int r = (p >> 16) & 0xff;
        const int g = (p >> 8) & 0xff;
        const int b = p & 0xff;
        const bool blue = r < 160 && b > r + 50;
        const bool pink = r > 160 && g < 140 && b > g + 50;
        return blue || pink;
    };
    auto white = [&](int x, int y){
        const uint32_t p = pixel(x, y);
        return ((p >> 16) & 0xff) > 200 && ((p >> 8) & 0xff) > 200 && (p & 0xff) > 200;
    };

    //  The window: white right above and below the line.
    int white_count = 0;
    for (int x = 24; x < 120; x += 2){
        white_count += white(x, 57) ? 1 : 0;
        white_count += white(x, 71) ? 1 : 0;
    }
    if (white_count < 90){
        return -1;
    }
    //  The label "POKeDEX" is there (it shows only with a POKeDEX).
    int label_ink = 0;
    for (int y = 60; y <= 68; y++){
        for (int x = 26; x < 70; x++){
            label_ink += ink(x, y) ? 1 : 0;
        }
    }
    if (label_ink < 40){
        return -1;
    }

    int value = 0;
    int digits = 0;
    for (int k = 0; k < 3; k++){
        const int x0 = 86 + 6 * k;
        int cell_ink = 0;
        for (int y = 58; y < 72; y++){
            for (int x = x0; x < x0 + 6; x++){
                cell_ink += ink(x, y) ? 1 : 0;
            }
        }
        if (cell_ink <= 1){
            break;      //  The end of the number.
        }
        int best = -1;
        int best_miss = 1000;
        int second_miss = 1000;
        for (int d = 0; d < 10; d++){
            int miss = 0;
            for (int y = 58; y < 72; y++){
                const int row = y - 60;
                const uint8_t bits = row >= 0 && row < 9 ? LOAD_MENU_DIGITS[d][row] : 0;
                for (int c = 0; c < 6; c++){
                    const bool on = c < 5 && ((bits >> (4 - c)) & 1) != 0;
                    miss += on != ink(x0 + c, y) ? 1 : 0;
                }
            }
            if (miss < best_miss){
                second_miss = best_miss;
                best_miss = miss;
                best = d;
            }else if (miss < second_miss){
                second_miss = miss;
            }
        }
        if (best < 0 || best_miss > 4 || second_miss - best_miss < 3){
            return -1;
        }
        value = value * 10 + best;
        digits++;
    }
    return digits == 0 ? -1 : value;
}

void story_soft_reset(StoryRuntime& rt){
    StoryMemoryScope memory_scope("soft reset");
    int count = -1;
    soft_reset(
        rt.console, rt.context,
        [&](ConsoleHandle& console, ProControllerContext& context){
            //  The menu may still be fading in: a few looks.
            for (int attempt = 0; attempt < 6 && count < 0; attempt++){
                if (attempt > 0){
                    pbf_wait(context, 100ms);
                    context.wait_for_all_requests();
                }
                VideoSnapshot screen = console.video().snapshot();
                if (screen){
                    count = read_load_menu_dex_count(screen);
                }
            }
            //  "Game language": Automatic, and not found yet: the load menu
            //  has CONTINUE, NEW GAME and OPTION in the game's language.
            if (rt.find_language){
                story_find_language(rt, "the load menu");
            }
        }
    );
    rt.dex_count_at_load = count;
    rt.dex_new_since_load.clear();
    //  The words of the English game that had none in the game's language
    //  (Spanish) so far: the checks that read them as English.
    {
        const std::vector<std::string> missing = story_words_missing();
        if (!missing.empty()){
            std::string list;
            for (const std::string& word : missing){
                list += (list.empty() ? "\"" : ", \"") + word + "\"";
            }
            rt.console.log("Game language: looked for with the English words (none in the table): " + list + ".", COLOR_ORANGE);
        }
    }
    //  The COINS of the case are the save's again (build 61: after the second try of the slot machine the
    //  reading of the first try was taken for what the case held before a pack, and the pack looked refused).
    rt.coins_seen = -1;
    rt.coins_games = 0;
    if (count >= 0){
        rt.console.log("The game's POKeDEX in this save: " + std::to_string(count) + " species caught.", COLOR_BLUE);
        //  The program's table far behind the game's own count: it is not
        //  the table of this save. (15 November: 13 species where the game
        //  had 72, after a new build in a new folder.) A few fewer is as it
        //  should be: the game also counts what evolved.
        if (rt.collection != nullptr && !rt.warned_table_behind){
            int with_one = 0;
            for (const auto& item : rt.collection->snapshot()){
                if (item.second.caught > 0){
                    with_one++;
                }
            }
            if (count - with_one >= 25){
                rt.warned_table_behind = true;
                rt.console.log(
                    "The POKeDEX table has " + std::to_string(with_one) + " species with at least one, the game "
                    "counts " + std::to_string(count) + ": the table is not that of this save (the settings of "
                    "another folder, or from before the last runs?). What the game has already is found again "
                    "by the ball mark as it comes, which takes longer: the collection looks for it once more.",
                    COLOR_ORANGE
                );
            }
        }
    }else{
        rt.console.log("The POKeDEX number of the load menu was not read (no POKeDEX yet?).");
    }
}


bool story_scripted_battle(StoryRuntime& rt, const std::string& opponent){
    ConsoleHandle& console = rt.console;
    ProControllerContext& context = rt.context;
    console.log("Battle: " + opponent);

    //  Through the pre-battle text and the battle intro.
    BattleMenuWatcher battle_menu(COLOR_RED);
    context.wait_for_all_requests();
    int ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_B, 90000ms);
        },
        { battle_menu }
    );
    if (ret < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "story_scripted_battle(): The battle menu never appeared against " + opponent,
            console
        );
    }

    //  First turn: FIGHT, first move. In the first rival battle Prof. Oak
    //  explains the battle and dims the screen, which confuses most
    //  detectors, so get through that with B until the menu is back.
    pbf_mash_button(context, BUTTON_A, 1000ms);
    context.wait_for_all_requests();
    ret = run_until<ProControllerContext>(
        console, context,
        [](ProControllerContext& context){
            pbf_mash_button(context, BUTTON_B, 30000ms);
        },
        { battle_menu }
    );
    if (ret < 0){
        console.log("Battle menu not seen after the first turn. Continuing with A.", COLOR_RED);
    }

    //  A on the battle menu picks FIGHT, A on the move list picks the move
    //  under the cursor (the first move), A also advances battle text.
    //  A box out of sight is not always a faint (Fly, Dig, a box not
    //  recognised for a moment): each one is checked, and the battle goes
    //  on if nobody fainted. Five minutes in all, as before.
    const WallClock battle_end = current_time() + std::chrono::minutes(5);
    ret = -1;
    while (ret < 0 && current_time() < battle_end){
        BattleOpponentFaintWatcher opponent_fainted(COLOR_RED);
        BattleFaintWatcher player_fainted(COLOR_RED);
        context.wait_for_all_requests();
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(battle_end - current_time());
        const int seen = run_until<ProControllerContext>(
            console, context,
            [left](ProControllerContext& context){
                pbf_mash_button(context, BUTTON_A, left);
            },
            { opponent_fainted, player_fainted }
        );
        if (seen < 0){
            break;
        }
        switch (confirm_battle_faint(
            console, context,
            seen == 0 ? BattleFaintSide::OPPONENT : BattleFaintSide::PLAYER
        )){
        case BattleFaintCheck::OPPONENT_FAINTED:
            ret = 0;
            break;
        case BattleFaintCheck::PLAYER_FAINTED:
            ret = 1;
            break;
        case BattleFaintCheck::NOBODY_FAINTED:
            console.log("Nobody fainted against " + opponent + " yet. The battle goes on.");
            break;
        }
    }
    rt.trainer_battles++;
    switch (ret){
    case 0:
        console.log("Won against " + opponent + ".");
        return true;
    case 1:
        console.log("Lost against " + opponent + ". (The story goes on.)", COLOR_ORANGE);
        return false;
    default:
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::SEND_ERROR_REPORT,
            "story_scripted_battle(): Nobody fainted within 5 minutes against " + opponent,
            console
        );
    }
}


std::string story_read_dialog(StoryRuntime& rt){
    return read_story_text(rt.console, DIALOG_TEXT_BOX, false);
}

std::string story_read_people(StoryRuntime& rt){
    return read_people_text(rt.console, DIALOG_TEXT_BOX);
}

std::string story_read_page(StoryRuntime& rt){
    auto letters = [](const std::string& text){
        return std::count_if(text.begin(), text.end(), [](char ch){ return std::isalpha((unsigned char)ch) != 0; });
    };
    std::string text = story_read_dialog(rt);
    //  What someone says is blue or red: hardly a letter of that is dark
    //  enough for the reading above.
    if (letters(text) < 8){
        std::string people = story_read_people(rt);
        if (letters(people) > letters(text)){
            return people;
        }
    }
    return text;
}

StoryPage story_wait_for_page(StoryRuntime& rt, Milliseconds longest, bool speed_up){
    //  The box is still for this long: longer than the slowest text of the
    //  game takes for two letters (8 frames each).
    const Milliseconds STILL = 500ms;
    //  A page at the game's fast text is printed by then.
    const Milliseconds SLOW = 1500ms;

    rt.context.wait_for_all_requests();
    const WallClock start = current_time();
    const ImageFloatBox box = GameSettings::instance().GAME_BOX.inner_to_outer(DIALOG_TEXT_BOX);
    ImageRGB32 last;
    WallClock last_frame = WallClock::min();
    WallClock changed = start;
    while (true){
        const VideoSnapshot screen = rt.console.video().snapshot();
        if (!screen){
            return StoryPage::WHOLE;
        }
        SelectionDialogDetector yes_no(COLOR_RED);
        if (yes_no.detect(screen)){
            return StoryPage::QUESTION;
        }
        AdvanceWhiteDialogDetector arrow(COLOR_RED);
        if (arrow.detect(screen)){
            return StoryPage::WHOLE;
        }
        const WallClock now = current_time();
        if (screen.timestamp != last_frame){
            last_frame = screen.timestamp;
            const ImageViewRGB32 text = extract_box_reference(screen, box);
            if (last.width() != text.width() || last.height() != text.height() || text_box_changed(last, text)){
                last = text.copy();
                changed = now;
            }
        }
        if (now - changed >= STILL){
            return StoryPage::WHOLE;
        }
        if (now - start >= longest){
            return StoryPage::PRINTING;
        }
        if (rt.scene_text != nullptr && speed_up && now - start >= SLOW && now - changed < 200ms){
            //  The game's slow text. B while a page prints makes it print a
            //  letter per frame as long as B is held, and a B that is held
            //  already does not press the page away (pokefirered, text.c).
            //  One that comes just after the last letter does: so the page is
            //  read first, and B only goes to one that still prints then.
            (void)rt.scene_text->page(story_read_page(rt));
            const VideoSnapshot first = rt.console.video().snapshot();
            pbf_wait(rt.context, 150ms);
            rt.context.wait_for_all_requests();
            const VideoSnapshot second = rt.console.video().snapshot();
            if (first && second && !yes_no.detect(second) && !arrow.detect(second)){
                const ImageViewRGB32 was = extract_box_reference(first, box);
                const ImageViewRGB32 is = extract_box_reference(second, box);
                if (was.width() == is.width() && was.height() == is.height() && text_box_changed(was, is)){
                    speed_up = false;
                    pbf_press_button(rt.context, BUTTON_B, 1200ms, 100ms);
                }
            }
        }else{
            pbf_wait(rt.context, 100ms);
        }
        rt.context.wait_for_all_requests();
    }
}

namespace{
//  The text of a sign: closed, page by page. False when it is no sign.
bool close_sign_text(StoryRuntime& rt){
    SignTextDetector sign(COLOR_RED);
    VideoSnapshot screen = rt.console.video().snapshot();
    if (!screen || !sign.detect(screen)){
        return false;
    }
    rt.console.log("The player walked against a sign, and its text came up: no one is talking. Closing it.", COLOR_BLUE);
    for (int press = 0; press < 12; press++){
        pbf_press_button(rt.context, BUTTON_B, 160ms, 340ms);
        rt.context.wait_for_all_requests();
        screen = rt.console.video().snapshot();
        if (!screen || !sign.detect(screen)){
            break;
        }
    }
    return true;
}

//  "RED is out of usable POKeMON!" on the way: poison took the last one. Past
//  the texts, to where the nurse has healed the party, and then as after a
//  lost battle: "lost" is set, or (nullptr) the last save is asked for.
void poisoned_out(StoryRuntime& rt, const std::string& text, bool* lost){
    rt.console.log("The party fainted from poison on the way: " + text, COLOR_RED);
    (void)story_cutscene(rt, 8000ms, 60s, false, "The party fainted from poison");
    back_at_the_nurse(rt);
    rt.poisoned_out = true;
    if (lost != nullptr){
        *lost = true;
        return;
    }
    //  (With the place: the same one three times in a row is a failure that
    //  trying again does not get past.)
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::NO_ERROR_REPORT,
        "The party fainted from poison on the way" +
        (rt.segment_id.empty() ? std::string() : " (" + rt.segment_id + ", step " + std::to_string(rt.step_index + 1) + ")") +
        (rt.standalone ? ". " : ". Reloading the last save. ") +
        "Train the team more (\"Extra levels\") if this keeps happening.",
        rt.console
    );
}

//  "FLAREON fainted...": poison took the last HP of a Pokemon on the way, one
//  text for each that it did. Closed. False when it is another text. "lost":
//  see poisoned_out().
bool close_faint_text(StoryRuntime& rt, std::string text, bool* lost){
    std::string name;
    if (!story_says_fainted_walking(text, &name)){
        return false;
    }
    for (int texts = 0; texts < 6; texts++){
        //  Which member of the team it was.
        int member = -1;
        for (size_t i = 0; i < rt.team.size() && member < 0; i++){
            for (const std::string& slug : rt.team[i].line){
                if (story_same_name(name, slug)){
                    member = (int)i;
                    name = slug;
                    break;
                }
            }
        }
        const bool lead = story_front_wore_out(
            name, member, rt.lead_species == nullptr ? "" : rt.lead_species->slug,
            rt.battle.lead_species == nullptr ? "" : rt.battle.lead_species->slug, rt.battle.share_members
        );
        if (member >= 0){
            rt.memory.team_down.insert(member);
        }
        rt.lead_fainted |= lead;
        rt.console.log("Poison: " + name + " fainted on the way" + (lead ? ", the lead." : "."), COLOR_ORANGE);
        pbf_press_button(rt.context, BUTTON_B, 160ms, 1040ms);
        rt.context.wait_for_all_requests();
        WhiteDialogDetector dialog(COLOR_RED);
        VideoSnapshot screen = rt.console.video().snapshot();
        if (!screen || !dialog.detect(screen)){
            break;
        }
        story_wait_for_page(rt, 2500ms, false);
        const std::string next = story_read_dialog(rt);
        if (story_says_lost(next)){
            poisoned_out(rt, next, lost);
            return true;
        }
        if (!story_says_fainted_walking(next, &name)){
            break;
        }
    }
    spare_until_heal(rt);
    return true;
}
}

bool story_close_text_on_the_way(StoryRuntime& rt, bool* sign, bool* lost){
    const bool closed = close_sign_text(rt);
    if (sign != nullptr){
        *sign = closed;
    }
    if (closed){
        return true;
    }
    auto wore_off = [](const std::string& text){
        return story_says(text, "wore off") || story_says(text, "effect wore");
    };
    std::string text = story_read_dialog(rt);
    if (!wore_off(text) && story_fold(text).find("repel") != std::string::npos){
        //  The line is still being printed. (30 December 2026 to 1 January
        //  2027: "REPEL's effect" without its end was someone talking, twice
        //  in each of three stories, 15 seconds each time.)
        story_wait_for_page(rt, 2500ms, false);
        text = story_read_dialog(rt);
    }
    //  The same for a Pokemon that poison wore out: "FLAREON fai". What
    //  someone says is blue or red, and hardly a letter of it is read here.
    for (int looks = 0; looks < 10 && !story_says_fainted_walking(text) &&
        story_may_say_fainted_walking(text) && (looks == 0 || letters_in(text) >= 4); looks++
    ){
        pbf_wait(rt.context, 200ms);
        rt.context.wait_for_all_requests();
        text = story_read_dialog(rt);
    }
    if (close_faint_text(rt, text, lost)){
        return true;
    }
    if (story_says(text, "usable")){
        poisoned_out(rt, text, lost);
        return true;
    }
    if (!wore_off(text)){
        return false;
    }
    rt.console.log("\"REPEL's effect wore off...\": wild Pokemon again from here.", COLOR_BLUE);
    pbf_press_button(rt.context, BUTTON_B, 160ms, 800ms);
    rt.context.wait_for_all_requests();
    return true;
}


void story_save_picture(StoryRuntime& rt, const std::string& label){
    constexpr int MAX_PICTURES = 40;
    if (rt.pictures_saved >= MAX_PICTURES){
        return;
    }
    VideoSnapshot screen = rt.console.video().snapshot();
    if (!screen){
        rt.console.log("No picture on the video to save (" + label + ").", COLOR_ORANGE);
        return;
    }
    std::string clean;
    for (char c : label){
        clean += std::isalnum((unsigned char)c) ? c : '_';
        if (clean.size() >= 48){
            break;
        }
    }
    const std::string name = ERROR_PATH() + now_to_filestring() + "-AIPlaysAll-" + clean + ".png";
    if (screen->save(name)){
        rt.pictures_saved++;
        rt.console.log("Picture of the video saved: " + name, COLOR_ORANGE);
    }else{
        rt.console.log("The picture of the video could not be saved: " + name, COLOR_RED);
    }
}


void story_back_to_overworld(StoryRuntime& rt, const std::string& where){
    for (int attempt = 0; attempt < 4; attempt++){
        if (in_overworld(rt.console, rt.context)){
            return;
        }
        //  (Build 62) What the screen shows at the first miss: the error that
        //  follows has the picture of the last one only.
        if (attempt == 0){
            story_save_picture(rt, "NotInTheOverworld-" + where);
        }
        pbf_mash_button(rt.context, BUTTON_B, 3000ms);
        rt.context.wait_for_all_requests();
    }
    OperationFailedExceptionWithScreenshot::fire(
        ErrorReportMode::SEND_ERROR_REPORT,
        "Not back in the overworld: " + where,
        rt.console
    );
}

bool story_still_in_small_room(StoryRuntime& rt, const std::string& what){
    using AutoStorySmallRoom::Sides;
    //  The check that the scene is over opened the start menu, which
    //  covers the right side of the picture: closed by now, but a moment
    //  for it. A few looks: outdoors no picture has black at both sides,
    //  so one that has it settles it.
    pbf_wait(rt.context, 700ms);
    rt.context.wait_for_all_requests();
    int open_looks = 0;
    int black_looks = 0;
    int dark_looks = 0;
    for (int look = 0; look < 4; look++){
        if (look > 0){
            rt.context.wait_for(300ms);
        }
        VideoSnapshot screen = rt.console.video().snapshot();
        if (!screen){
            continue;
        }
        ImageViewRGB32 game = extract_box_reference(screen, GameSettings::instance().GAME_BOX);
        if (!game){
            continue;
        }
        switch (AutoStorySmallRoom::black_sides(game.data(), game.width(), game.height(), game.bytes_per_row())){
        case Sides::OPEN:
            open_looks++;
            break;
        case Sides::BLACK:
            black_looks++;
            break;
        case Sides::DARK:
            dark_looks++;
            break;
        }
    }
    rt.console.log(
        "After \"" + what + "\": black at both sides of the picture in " + std::to_string(black_looks) +
        " of " + std::to_string(open_looks + black_looks + dark_looks) + " looks (the small room)" +
        (dark_looks > 0 ? ", " + std::to_string(dark_looks) + " dark all over" : std::string()) + "."
    );
    return black_looks > 0;
}



}
}
}
