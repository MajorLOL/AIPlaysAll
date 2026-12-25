/*  Pokemon RSE AutoStory (Emerald)
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The story data (PokemonRSE_AutoStoryData.h) has the types of the FRLG
 *  AutoStory (PokemonFRLG_AutoStoryScript.h): legs of straight runs, and
 *  steps (walk, talk, cutscene, battle, heal, save, grind). This file plays
 *  them in Emerald, with Pokemon Automation's RSE detectors (text boxes,
 *  battle menu, start menu, YES/NO) and the FRLG AutoStory's video tracker
 *  of the walk (PokemonFRLG_AutoStoryWalkTracker.h, on the RSE game box).
 *
 *  What FRLG taught (December 2026):
 *  - The YES/NO of a save can take seconds (slow text): wait long for it.
 *  - Set the game's options (Text Speed FAST, Battle Scene OFF, Battle Style
 *    SET) also when going on from a save, not only for a new game.
 *  - After every save, log the checkpoint clearly: where to go on from.
 *
 */

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/Language.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/Images/ImageFilter.h"
#include "CommonTools/Images/SolidColorTest.h"
#include "CommonTools/OCR/OCR_Routines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll/AIPlaysAll_PartCounts.h"
#include "AIPlaysAll/AIPlaysAll_StoryProgress.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryScroll.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWalkTracker.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_BattleDialogs.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_StartMenuDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_AutoStoryData.h"
#include "PokemonRSE_AutoStory.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{

using AutoStoryData::StoryScript;
using AutoStoryData::StorySegment;
using AutoStoryData::StoryStep;
using AutoStoryData::StoryLeg;
using AutoStoryData::StoryRun;
using AutoStoryData::StepType;
using AutoStoryData::RunKind;
using AutoStoryData::LegEnd;
using PokemonFRLG::WalkTracker;
namespace AutoStoryScroll = PokemonFRLG::AutoStoryScroll;



AutoStory_Descriptor::AutoStory_Descriptor()
    : SingleSwitchProgramDescriptor(
        "PokemonRSE:AutoStory",
        Pokemon::STRING_POKEMON + " RSE", "AutoStory (Emerald)",
        "",
        "Play the Emerald story from the moving truck to the first gym (Roxanne), on routes generated "
        "from the game's map data. Experimental.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_RequiresPrecision,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS,
        {
            //  Battle text (levels, moves to learn) and text boxes.
            "PaddleOCRDetection",
        }
    )
{}

struct AutoStory_Descriptor::Stats : public StatsTracker{
    Stats()
        : segments(m_stats["Segments"])
        , steps(m_stats["Steps"])
        , battles(m_stats["Battles"])
        , saves(m_stats["Saves"])
        , resets(m_stats["Resets"])
        , errors(m_stats["Errors"])
    {
        m_display_order.emplace_back("Segments");
        m_display_order.emplace_back("Steps");
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Saves");
        m_display_order.emplace_back("Resets", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Errors", HIDDEN_IF_ZERO);
    }
    std::atomic<uint64_t>& segments;
    std::atomic<uint64_t>& steps;
    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& saves;
    std::atomic<uint64_t>& resets;
    std::atomic<uint64_t>& errors;
};
std::unique_ptr<StatsTracker> AutoStory_Descriptor::make_stats() const{
    return std::make_unique<Stats>();
}



namespace{

const StoryScript& story_for(AutoStory::Starter starter){
    switch (starter){
    case AutoStory::Starter::TREECKO:   return AutoStoryData::story_TREECKO();
    case AutoStory::Starter::TORCHIC:   return AutoStoryData::story_TORCHIC();
    case AutoStory::Starter::MUDKIP:    return AutoStoryData::story_MUDKIP();
    }
    return AutoStoryData::story_TREECKO();
}

//  The segments are the same for every starter.
const IntegerEnumDropdownDatabase& segment_database(){
    static const IntegerEnumDropdownDatabase database = [](){
        IntegerEnumDropdownDatabase ret;
        const StoryScript& script = AutoStoryData::story_TREECKO();
        for (size_t i = 0; i < script.segment_count; i++){
            const StorySegment& segment = script.segments[i];
            std::string slug;
            for (const char* p = segment.id; *p; p++){
                slug += (char)std::tolower((unsigned char)*p);
            }
            ret.add(i, slug, std::string(segment.id) + ": " + segment.title);
        }
        return ret;
    }();
    return database;
}


//  GBA frames: 59.7275 a second.
Milliseconds frames_to_ms(double frames){
    return Milliseconds((int64_t)(frames * 16.7427 + 0.5));
}
constexpr double TURN_FRAMES = 8;
constexpr double WALK_FRAMES = 16;
constexpr double RUN_FRAMES = 8;        //  Running Shoes: B held.
constexpr double JUMP_FRAMES = 32;      //  Over a ledge: two tiles.


//  A box of the GBA picture (240 x 160 pixels) as a part of the game box.
ImageFloatBox gba_box(double x, double y, double width, double height){
    return ImageFloatBox(x / 240.0, y / 160.0, width / 240.0, height / 160.0);
}
ImageViewRGB32 game_part(const ImageViewRGB32& frame, const ImageFloatBox& box){
    const ImageFloatBox outer = GameSettings::instance().GAME_BOX.inner_to_outer(box);
    return extract_box_reference(frame, outer);
}

//  The text of the text box at the bottom (the battle's and the overworld's
//  are in the same place). "bright": white letters (battle), else dark ones.
const ImageFloatBox TEXT_BOX(0.06, 0.755, 0.86, 0.20);

std::string read_text(const ImageViewRGB32& frame, bool bright){
    ImageViewRGB32 image = game_part(frame, TEXT_BOX);
    ImageRGB32 bw = bright
        ? to_blackwhite_rgb32_range(image, true, combine_rgb(180, 180, 180), combine_rgb(255, 255, 255))
        : to_blackwhite_rgb32_range(image, true, combine_rgb(0, 0, 0), combine_rgb(128, 128, 128));
    std::string text = OCR::ocr_read(Language::English, bw, OCR::PageSegMode::SINGLE_BLOCK);
    std::string lower;
    for (char c : text){
        lower += c == '\n' ? ' ' : (char)std::tolower((unsigned char)c);
    }
    return lower;
}
bool has(const std::string& text, const char* word){
    return text.find(word) != std::string::npos;
}

//  The teal battle text box (also without the arrow, while text prints or a
//  YES/NO is up): its top edge and right edge, as AdvanceBattleDialogDetector
//  looks for them.
bool battle_box_shown(const ImageViewRGB32& frame){
    const BoxOption& GAME_BOX = GameSettings::instance().GAME_BOX;
    ImageViewRGB32 top = extract_box_reference(frame, GAME_BOX.inner_to_outer({0.049224, 0.738530, 0.901359, 0.008023}));
    ImageViewRGB32 right = extract_box_reference(frame, GAME_BOX.inner_to_outer({0.943471, 0.746553, 0.007111, 0.212602}));
    return is_solid(top, {0.176, 0.357, 0.467}, 0.25, 20) && is_solid(right, {0.176, 0.357, 0.467}, 0.25, 20);
}

AutoStoryScroll::Screen sample(const ImageViewRGB32& frame){
    AutoStoryScroll::Screen screen;
    ImageViewRGB32 game = extract_box_reference(frame, GameSettings::instance().GAME_BOX);
    AutoStoryScroll::sample_screen(screen, game.data(), game.bytes_per_row(), game.width(), game.height());
    return screen;
}

//  Red letters (the chosen setting of the option menu) in a box.
size_t red_pixels(const ImageViewRGB32& frame, const ImageFloatBox& box){
    ImageViewRGB32 image = game_part(frame, box);
    size_t count = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            uint32_t p = image.pixel(x, y);
            const int r = (int)((p >> 16) & 0xff);
            const int g = (int)((p >> 8) & 0xff);
            const int b = (int)(p & 0xff);
            if (r >= 170 && g <= 130 && b <= 130 && r - g >= 80){
                count++;
            }
        }
    }
    return count;
}

const char* dpad_name(DpadPosition d){
    switch (d){
    case DPAD_UP:       return "up";
    case DPAD_DOWN:     return "down";
    case DPAD_LEFT:     return "left";
    case DPAD_RIGHT:    return "right";
    default:            return "none";
    }
}
DpadPosition opposite(DpadPosition d){
    switch (d){
    case DPAD_UP:       return DPAD_DOWN;
    case DPAD_DOWN:     return DPAD_UP;
    case DPAD_LEFT:     return DPAD_RIGHT;
    case DPAD_RIGHT:    return DPAD_LEFT;
    default:            return DPAD_NONE;
    }
}

std::string lower(const char* text){
    std::string ret;
    for (const char* p = text; *p; p++){
        ret += (char)std::tolower((unsigned char)*p);
    }
    return ret;
}



//  Where the program goes on from: the step after a save.
struct Checkpoint{
    size_t segment = 0;
    size_t step = 0;
};


struct Story{
    SingleSwitchProgramEnvironment& env;
    ConsoleHandle& console;
    ProControllerContext& context;
    AutoStory_Descriptor::Stats& stats;
    const StoryScript& script;
    AutoStory::Starter starter;
    SimpleIntegerOption<uint8_t>& level_option;
    int level;
    int extra_levels;

    DpadPosition facing = DPAD_NONE;
    //  A trainer saw the player on the way and the battle was fought: the
    //  BATTLE step of that trainer is over already.
    bool battled_on_way = false;
    //  The move that the battle text said the starter is trying to learn.
    std::string pending_move;

    void log(const std::string& text, Color color = Color()) const{
        env.log(text, color);
    }
    [[noreturn]] void fail(const std::string& text) const{
        OperationFailedExceptionWithScreenshot::fire(ErrorReportMode::NO_ERROR_REPORT, text, console);
    }
    VideoSnapshot snapshot() const{
        context.wait_for_all_requests();
        return console.video().snapshot();
    }
    void wait(Milliseconds ms) const{
        pbf_wait(context, ms);
        context.wait_for_all_requests();
    }
    void press(Button button, Milliseconds hold = 100ms, Milliseconds release = 250ms) const{
        pbf_press_button(context, button, hold, release);
        context.wait_for_all_requests();
    }
    void dpad(DpadPosition d, Milliseconds hold = 100ms, Milliseconds release = 250ms) const{
        pbf_press_dpad(context, d, hold, release);
        context.wait_for_all_requests();
    }
    void set_level(int new_level){
        if (new_level <= level || new_level > 100){
            return;
        }
        level = new_level;
        level_option.set((uint8_t)new_level);
        log("The starter is now level " + std::to_string(new_level) + ".", COLOR_BLUE);
    }

    //  Which move of the four (1-4) the starter uses now.
    int move_slot(const std::string& label) const{
        const bool rock_gym = has(lower(label.c_str()), "roxanne");
        switch (starter){
        case AutoStory::Starter::TREECKO:
            //  POUND, LEER, ABSORB (level 6), QUICK ATTACK (level 11).
            return rock_gym && level >= 6 ? 3 : 1;
        case AutoStory::Starter::TORCHIC:
            //  SCRATCH, GROWL, FOCUS ENERGY (7), EMBER (10); COMBUSKEN learns
            //  DOUBLE KICK at 16 in place of GROWL (see learn_answer()).
            if (rock_gym && level >= 16){
                return 2;
            }
            return level >= 10 ? 4 : 1;
        case AutoStory::Starter::MUDKIP:
            //  TACKLE, GROWL, MUD-SLAP (6), WATER GUN (10).
            return level >= 10 ? 4 : 1;
        }
        return 1;
    }
    //  The slot of the move to forget for "move" (0: do not learn it).
    int learn_answer(const std::string& move) const{
        if (starter == AutoStory::Starter::TORCHIC && has(move, "double")){
            return 2;   //  GROWL
        }
        return 0;
    }
};


//  The new map fades in after a warp: wait for it.
void wait_warp(Story& story, const char* leg_name){
    BlackScreenOverWatcher warp_finished(COLOR_RED);
    int ret = wait_until(story.console, story.context, 8000ms, {warp_finished});
    if (ret < 0){
        VideoSnapshot frame = story.snapshot();
        BlackScreenWatcher black(COLOR_RED);
        if (frame && !black.detect(*frame.frame)){
            story.log(std::string("The fade was over before it was watched: ") + leg_name, COLOR_ORANGE);
        }else{
            story.fail(std::string("Stepping onto the warp did not warp: ") + leg_name);
        }
    }
    story.wait(400ms);
    story.facing = DPAD_NONE;
}


void fight(Story& story, const std::string& label);


//  Something stopped a walk (the screen changed): a battle starting, or a
//  trainer's words. Handles it. Returns true if it was a battle.
bool handle_interruption(Story& story, const char* leg_name){
    BlackScreenOverWatcher fade_over(COLOR_RED);
    AdvanceBattleDialogWatcher battle_text(COLOR_RED);
    BattleMenuWatcher battle_menu(COLOR_RED);
    AdvanceDialogWatcher words(COLOR_RED);
    DialogWatcher words_end(COLOR_RED);
    int ret = wait_until(story.console, story.context, 6000ms, {battle_text, battle_menu, words, words_end});
    if (ret == 0 || ret == 1){
        story.log(std::string("A battle on the way: ") + leg_name, COLOR_BLUE);
        fight(story, leg_name);
        return true;
    }
    if (ret == 2 || ret == 3){
        //  A trainer saw the player: its words, then the battle.
        story.log(std::string("Someone talks on the way (a trainer?): ") + leg_name, COLOR_BLUE);
        for (int i = 0; i < 20; i++){
            VideoSnapshot frame = story.snapshot();
            if (!frame){
                continue;
            }
            AdvanceBattleDialogDetector battle_text_detector(COLOR_RED);
            BattleMenuDetector battle_menu_detector(COLOR_RED);
            if (battle_text_detector.detect(*frame.frame) || battle_menu_detector.detect(*frame.frame) ||
                battle_box_shown(*frame.frame)
            ){
                fight(story, leg_name);
                story.battled_on_way = true;
                return true;
            }
            AdvanceDialogDetector arrow(COLOR_RED);
            DialogDetector box(COLOR_RED);
            if (arrow.detect(*frame.frame) || box.detect(*frame.frame)){
                story.press(BUTTON_B, 100ms, 400ms);
            }else{
                story.wait(500ms);
            }
        }
        return false;
    }
    //  Neither: a fade (a warp), or nothing.
    wait_until(story.console, story.context, 3000ms, {fade_over});
    return false;
}


//  One step in "direction", watching whether it was made and whether a
//  battle starts at its end. Returns true if the player moved.
bool single_step(Story& story, DpadPosition direction, bool grass, const char* leg_name){
    const double press = story.facing == DPAD_NONE ? 12 : (story.facing == direction ? 10 : 14);
    const double total = TURN_FRAMES + WALK_FRAMES + 6;
    WalkTracker tracker(direction, WALK_FRAMES, (ImageFloatBox)GameSettings::instance().GAME_BOX);
    tracker.stop_when_lost();
    story.context.wait_for_all_requests();
    int ret = run_until<ProControllerContext>(
        story.console, story.context,
        [&](ProControllerContext& context){
            pbf_press_dpad(context, direction, frames_to_ms(press), frames_to_ms(total - press));
            //  A wild battle starts at the end of the step: the screen
            //  changes a moment later.
            pbf_wait(context, grass ? 450ms : 100ms);
        },
        {tracker}
    );
    story.facing = direction;
    const int pixels = std::abs(tracker.tracker().pixels());
    if (ret == 0 || tracker.tracker().lost()){
        //  The screen changed: a battle (the step was made: wild battles
        //  start at its end) or a trainer.
        handle_interruption(story, leg_name);
        return true;
    }
    return pixels >= AutoStoryScroll::TILE_PIXELS / 2 || !tracker.tracker().reliable();
}


//  A straight run of "count" tiles as one held input. Returns the tiles
//  the video saw walked (count if it could not tell).
int held_run(Story& story, DpadPosition direction, int count, bool run, const char* leg_name){
    const double frames = run ? RUN_FRAMES : WALK_FRAMES;
    const double turn = story.facing == direction ? 0 : (story.facing == DPAD_NONE ? TURN_FRAMES / 2 : TURN_FRAMES);
    const double hold = turn + frames * (count - 1) + frames / 2;
    WalkTracker tracker(direction, frames, (ImageFloatBox)GameSettings::instance().GAME_BOX);
    tracker.stop_when_lost();
    story.context.wait_for_all_requests();
    int ret = run_until<ProControllerContext>(
        story.console, story.context,
        [&](ProControllerContext& context){
            if (run){
                pbf_controller_state(context, BUTTON_B, direction, {0, 0}, {0, 0}, frames_to_ms(hold));
            }else{
                pbf_press_dpad(context, direction, frames_to_ms(hold), 0ms);
            }
            pbf_wait(context, frames_to_ms(frames / 2 + 8));
        },
        {tracker}
    );
    story.facing = direction;
    const int walked = (int)((std::abs(tracker.tracker().pixels()) + AutoStoryScroll::TILE_PIXELS / 2) / AutoStoryScroll::TILE_PIXELS);
    if (ret == 0 || tracker.tracker().lost()){
        story.log(std::string("The screen changed during a run of ") + leg_name + " after " +
            std::to_string(walked) + " of " + std::to_string(count) + " tiles.", COLOR_ORANGE);
        return -1 - std::min(walked, count);
    }
    if (!tracker.tracker().reliable()){
        return count;
    }
    return walked;
}


//  Walk a leg of the route.
void walk_leg(Story& story, int32_t leg_index){
    const StoryScript& script = story.script;
    const StoryLeg& leg = script.leg(leg_index);
    const StoryRun* runs = script.leg_runs(leg);
    story.log(std::string("Walk: ") + leg.name + " from " + script.leg_start(leg));
    if (leg.start_facing != DPAD_NONE){
        story.facing = leg.start_facing;
    }
    bool warped = false;
    for (uint16_t r = 0; r < leg.run_count; r++){
        const StoryRun& run = runs[r];
        const bool last = r + 1 == leg.run_count;
        int left = run.count;
        switch (run.kind){
        case RunKind::JUMP:{
            //  One input over the ledge.
            const double turn = story.facing == run.direction ? 0 : TURN_FRAMES;
            for (int i = 0; i < left; i++){
                story.dpad(run.direction, frames_to_ms(turn + 8), frames_to_ms(JUMP_FRAMES + 10));
                story.facing = run.direction;
            }
            break;
        }
        case RunKind::CHECKED:
        case RunKind::CHECKED_TRAINER:
        case RunKind::APPROACH:{
            //  One step at a time: a wild battle or a trainer may come.
            int misses = 0;
            while (left > 0){
                if (single_step(story, run.direction, run.kind == RunKind::CHECKED, leg.name)){
                    left--;
                    misses = 0;
                    continue;
                }
                if (++misses >= 4){
                    story.fail(std::string("The player does not move: ") + leg.name + " (" +
                        dpad_name(run.direction) + ", " + std::to_string(left) + " tiles to go).");
                }
                story.wait(700ms);
            }
            break;
        }
        default:{
            //  WALK (and anything else on plain ground): held.
            const bool can_run = leg.run && left >= 3 && !(last && leg.end == LegEnd::TRIGGER);
            int misses = 0;
            while (left > 0){
                int walked = held_run(story, run.direction, left, can_run, leg.name);
                if (walked < 0){
                    walked = -1 - walked;
                    left -= walked;
                    if (last && left <= 1 && leg.end == LegEnd::WARP_STEP){
                        //  The fade of the warp at the end.
                        wait_warp(story, leg.name);
                        warped = true;
                        left = 0;
                        break;
                    }
                    if (last && leg.end == LegEnd::TRIGGER){
                        //  The scene at the end started (or a text box at
                        //  the trigger): the cutscene step goes on from here.
                        left = 0;
                        break;
                    }
                    handle_interruption(story, leg.name);
                    continue;
                }
                left -= std::min(walked, left);
                if (left <= 0){
                    break;
                }
                if (last && leg.end == LegEnd::TRIGGER){
                    //  A scene that starts a tile early (or where the video
                    //  lost count): the cutscene goes on from here.
                    VideoSnapshot frame = story.snapshot();
                    AdvanceDialogDetector arrow(COLOR_RED);
                    DialogDetector box(COLOR_RED);
                    if (frame && (arrow.detect(*frame.frame) || box.detect(*frame.frame))){
                        left = 0;
                        break;
                    }
                }
                //  Someone stood in the way: wait and walk the rest.
                story.log("Short of " + std::to_string(left) + " tiles: " + leg.name + ", walking on.", COLOR_ORANGE);
                if (++misses >= 4){
                    story.fail(std::string("The player does not move: ") + leg.name + " (" +
                        dpad_name(run.direction) + ", " + std::to_string(left) + " tiles to go).");
                }
                story.wait(800ms);
            }
            break;
        }
        }
    }

    switch (leg.end){
    case LegEnd::STOP:
        break;
    case LegEnd::WARP_PUSH:{
        BlackScreenWatcher warp_starting(COLOR_RED);
        int ret = run_until<ProControllerContext>(
            story.console, story.context,
            [&](ProControllerContext& context){
                pbf_press_dpad(context, leg.push, 1500ms, 0ms);
            },
            {warp_starting}
        );
        if (ret < 0){
            VideoSnapshot frame = story.snapshot();
            BlackScreenWatcher black(COLOR_RED);
            if (!frame || !black.detect(*frame.frame)){
                story.fail(std::string("No warp at the end of ") + leg.name +
                    ": the player is probably not where the route expects (someone in the way?).");
            }
        }
        wait_warp(story, leg.name);
        break;
    }
    case LegEnd::WARP_STEP:
        if (!warped){
            wait_warp(story, leg.name);
        }
        break;
    case LegEnd::TRIGGER:
        story.wait(300ms);
        break;
    case LegEnd::INTERACT:
        //  A tap turns without a step.
        if (story.facing != leg.face){
            story.dpad(leg.face, 50ms, 300ms);
            story.facing = leg.face;
        }
        break;
    }
}



//  Battle: until the overworld is back. Fights with the starter's move of
//  the moment, keeps track of its level, declines new moves it does not
//  want. A party that is out of Pokemon stops the attempt (whited out).
void fight(Story& story, const std::string& label){
    story.log("Battle: " + label);
    story.stats.battles++;
    story.env.update_stats();
    WallClock last_battle = current_time();
    const WallClock deadline = current_time() + std::chrono::minutes(10);
    bool evolving = false;
    std::string last_text;
    WallClock last_read = WallClock::min();
    AutoStoryScroll::Screen previous;
    bool has_previous = false;
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(200ms);
            continue;
        }
        const ImageViewRGB32 image = *frame.frame;
        BattleMenuDetector menu(COLOR_RED);
        AdvanceBattleDialogDetector arrow(COLOR_RED);
        if (menu.detect(image)){
            const int slot = story.move_slot(label);
            //  FIGHT is at the top left; the move slots: 1 2 / 3 4.
            story.dpad(DPAD_UP, 80ms, 120ms);
            story.dpad(DPAD_LEFT, 80ms, 120ms);
            story.press(BUTTON_A, 100ms, 700ms);
            story.dpad(DPAD_UP, 80ms, 120ms);
            story.dpad(DPAD_LEFT, 80ms, 120ms);
            if (slot == 2 || slot == 4){
                story.dpad(DPAD_RIGHT, 80ms, 120ms);
            }
            if (slot >= 3){
                story.dpad(DPAD_DOWN, 80ms, 120ms);
            }
            story.press(BUTTON_A, 100ms, 800ms);
            last_battle = current_time();
            continue;
        }
        const bool box = battle_box_shown(image);
        const bool has_arrow = box && arrow.detect(image);
        if (has_arrow || box){
            last_battle = current_time();
            if (!has_arrow && current_time() - last_read < 1000ms){
                //  Text being printed, an animation: read it now and then
                //  (a YES/NO question has no arrow).
                story.wait(250ms);
                continue;
            }
            last_read = current_time();
            const std::string text = read_text(image, true);
            if (text != last_text && !text.empty()){
                story.log("Battle text: " + text);
            }
            last_text = text;
            if (has(text, "whited out") || has(text, "out of usable")){
                story.fail("The party is out of usable Pokemon (whited out) in: " + label);
            }
            size_t at = text.find("grew to");
            if (at != std::string::npos){
                std::string digits;
                for (size_t k = at + 7; k < text.size() && digits.size() < 3; k++){
                    if (std::isdigit((unsigned char)text[k])){
                        digits += text[k];
                    }else if (!digits.empty()){
                        break;
                    }
                }
                if (!digits.empty()){
                    story.set_level(std::atoi(digits.c_str()));
                }
            }
            at = text.find("trying to learn");
            if (at != std::string::npos){
                story.pending_move = text.substr(at + 15);
            }
            if (has(text, "is evolving")){
                evolving = true;
            }
            if (has(text, "evolved into")){
                evolving = false;
            }
            if (has(text, "make room") || has(text, "delete")){
                //  "Delete a move to make room for ...?" with YES/NO.
                const int forget = story.learn_answer(story.pending_move);
                story.wait(600ms);
                if (forget > 0){
                    story.log("Learning" + story.pending_move + ", forgetting move " + std::to_string(forget) + ".", COLOR_BLUE);
                    story.press(BUTTON_A, 100ms, 2500ms);
                    for (int k = 1; k < forget; k++){
                        story.dpad(DPAD_DOWN, 80ms, 250ms);
                    }
                    story.press(BUTTON_A, 100ms, 1500ms);
                }else{
                    story.log("Not learning" + story.pending_move + ".", COLOR_BLUE);
                    story.press(BUTTON_B, 100ms, 1200ms);
                }
                continue;
            }
            if (has(text, "stop learning") || has(text, "stop trying")){
                //  YES: stop.
                story.wait(600ms);
                story.press(BUTTON_A, 100ms, 1200ms);
                continue;
            }
            if (has_arrow){
                //  A, not B: B stops an evolution.
                story.press(BUTTON_A, 100ms, 300ms);
            }else{
                story.wait(250ms);
            }
            continue;
        }

        //  No battle box: a transition, the evolution, the move list, or
        //  the overworld again.
        AdvanceDialogDetector overworld_arrow(COLOR_RED);
        DialogDetector overworld_box(COLOR_RED);
        const bool words = overworld_arrow.detect(image) || overworld_box.detect(image);
        AutoStoryScroll::Screen now = sample(image);
        const bool still = has_previous && AutoStoryScroll::screen_mismatch(previous, now, 0, 0) <= 3.0;
        previous = std::move(now);
        has_previous = true;
        const Milliseconds quiet = evolving ? 15000ms : 3000ms;
        if (current_time() - last_battle >= quiet && (still || words)){
            if (words){
                //  Words after the battle (a whited out party is told so here).
                const std::string text = read_text(image, false);
                if (has(text, "whited out") || has(text, "out of usable")){
                    story.fail("The party is out of usable Pokemon (whited out) in: " + label);
                }
            }
            story.log("Battle over: " + label);
            story.pending_move.clear();
            return;
        }
        story.wait(250ms);
    }
    story.fail("The battle did not end in 10 minutes: " + label);
}


//  A battle that starts now (or has started): wait up to "start" for it.
void battle_step(Story& story, const StoryStep& step){
    if (story.battled_on_way){
        story.log(std::string("Already battled on the way: ") + step.label);
        story.battled_on_way = false;
        return;
    }
    const WallClock deadline = current_time() + Milliseconds(std::max<int32_t>(step.p0, 5000));
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (frame){
            BattleMenuDetector menu(COLOR_RED);
            AdvanceBattleDialogDetector arrow(COLOR_RED);
            if (menu.detect(*frame.frame) || arrow.detect(*frame.frame) || battle_box_shown(*frame.frame)){
                fight(story, step.label);
                return;
            }
            //  The trainer's words before the battle.
            AdvanceDialogDetector words(COLOR_RED);
            DialogDetector words_end(COLOR_RED);
            if (words.detect(*frame.frame) || words_end.detect(*frame.frame)){
                story.press(BUTTON_B, 100ms, 300ms);
                continue;
            }
        }
        story.wait(250ms);
    }
    story.fail(std::string("No battle started: ") + step.label);
}


//  Text boxes and questions until the player is free again: no text box and
//  a still picture for 2 seconds, and at least "min" after the start.
//  "answers": the answers to YES/NO questions in order ("NO,YES"), the last
//  one for the rest; empty: NO (B). A battle in the scene is fought, unless
//  "stop_at_battle".
//  Returns the questions that were answered, or -1 if the scene did not end
//  in time.
int cutscene(
    Story& story, const std::string& what,
    Milliseconds min_time, Milliseconds max_time,
    const std::string& answers, bool stop_at_battle, bool a_when_idle = false
){
    story.log("Cutscene: " + what);
    story.facing = DPAD_NONE;
    std::vector<std::string> list;
    {
        std::string item;
        for (char c : answers){
            if (c == ','){
                list.push_back(item);
                item.clear();
            }else{
                item += c;
            }
        }
        if (!item.empty()){
            list.push_back(item);
        }
    }
    size_t answered = 0;
    const WallClock start = current_time();
    const WallClock deadline = start + std::max(max_time, min_time + 5000ms);
    WallClock last_activity = start;
    AutoStoryScroll::Screen previous;
    bool has_previous = false;
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(200ms);
            continue;
        }
        const ImageViewRGB32 image = *frame.frame;
        BattleMenuDetector menu(COLOR_RED);
        AdvanceBattleDialogDetector battle_arrow(COLOR_RED);
        if (menu.detect(image) || battle_arrow.detect(image) || battle_box_shown(image)){
            if (stop_at_battle){
                return (int)answered;
            }
            fight(story, what);
            last_activity = current_time();
            has_previous = false;
            continue;
        }
        SelectionDialogDetector yes_no(COLOR_RED);
        if (yes_no.detect(image)){
            std::string answer = list.empty() ? "NO" : list[std::min(answered, list.size() - 1)];
            answered++;
            story.log("Question in the scene, answer: " + answer);
            story.press(answer == "YES" ? BUTTON_A : BUTTON_B, 100ms, 600ms);
            last_activity = current_time();
            continue;
        }
        AdvanceDialogDetector arrow(COLOR_RED);
        DialogDetector box(COLOR_RED);
        if (arrow.detect(image) || box.detect(image)){
            //  B reads on (and closes the last box) without talking to
            //  anyone again.
            story.press(BUTTON_B, 100ms, 300ms);
            last_activity = current_time();
            has_previous = false;
            continue;
        }
        AutoStoryScroll::Screen now = sample(image);
        const bool still = has_previous && AutoStoryScroll::screen_mismatch(previous, now, 0, 0) <= 3.0;
        previous = std::move(now);
        has_previous = true;
        if (!still){
            last_activity = current_time();
        }
        const WallClock t = current_time();
        if (a_when_idle && answered == 0 && t - last_activity >= 2000ms){
            //  A picture that waits for A (the wall clock: A sets the time
            //  it shows, then "Is this the correct time?").
            story.press(BUTTON_A, 100ms, 1000ms);
            last_activity = current_time();
            continue;
        }
        if (t - start >= min_time && t - last_activity >= 2000ms){
            return (int)answered;
        }
        story.wait(200ms);
    }
    story.log("The scene did not end in time (going on): " + what, COLOR_ORANGE);
    return -1;
}


//  Talk to the nurse in front of the player: YES, healed.
//  Only her "Would you like to rest your POKeMON?" says that she was talked
//  to. An A that got lost, or a player who does not stand in front of her,
//  must not count as healed: the story saves after this.
void heal(Story& story, const char* label){
    story.log(std::string("Heal: ") + label);
    for (int attempt = 0; attempt < 4; attempt++){
        story.press(BUTTON_A, 100ms, 500ms);
        if (cutscene(story, label, 4000ms, 30000ms, "YES", true) > 0){
            return;
        }
        story.log("The nurse was not seen to heal the party, trying again.", COLOR_ORANGE);
    }
    story.fail(std::string("The nurse did not heal the party: ") + label +
        " (the player is probably not in front of her).");
}


//  The rows of the start menu by what the player has.
StartMenuState menu_state(const StoryStep& step){
    if (step.p1 == 0){
        return StartMenuState::PRE_POKEMON;
    }
    if (step.p0 == 0){
        return StartMenuState::PRE_POKEDEX;
    }
    return StartMenuState::PRE_POKENAV;
}

//  Save the game from the start menu.
void save_game(Story& story, StartMenuState state){
    for (int attempt = 0; attempt < 3; attempt++){
        StartMenuWatcher start_menu(COLOR_RED, state);
        story.press(BUTTON_PLUS, 100ms, 300ms);
        if (wait_until(story.console, story.context, 3000ms, {start_menu}) < 0){
            story.log("No start menu, trying again.", COLOR_ORANGE);
            story.press(BUTTON_B, 100ms, 800ms);
            continue;
        }
        bool on_save = false;
        for (int k = 0; k < 9 && !on_save; k++){
            VideoSnapshot frame = story.snapshot();
            StartMenuSlotDetector save_slot(COLOR_RED, StartMenuSlot::SAVE, state);
            if (frame && save_slot.detect(*frame.frame)){
                on_save = true;
                break;
            }
            story.dpad(DPAD_DOWN, 80ms, 300ms);
        }
        if (!on_save){
            story.log("SAVE not found in the start menu, trying again.", COLOR_ORANGE);
            story.press(BUTTON_B, 100ms, 800ms);
            continue;
        }
        story.press(BUTTON_A, 100ms, 300ms);

        //  "Would you like to save the game?", maybe "There is already a
        //  saved file. Is it okay to overwrite it?": YES. The question can
        //  take seconds to come (slow text): wait long for it.
        int yes = 0;
        bool saved = false;
        const WallClock deadline = current_time() + 25000ms;
        WallClock quiet_since = current_time();
        while (current_time() < deadline){
            VideoSnapshot frame = story.snapshot();
            if (!frame){
                story.wait(200ms);
                continue;
            }
            SelectionDialogDetector yes_no(COLOR_RED);
            if (yes_no.detect(*frame.frame)){
                story.press(BUTTON_A, 100ms, 800ms);
                yes++;
                quiet_since = current_time();
                continue;
            }
            AdvanceDialogDetector arrow(COLOR_RED);
            DialogDetector box(COLOR_RED);
            if (arrow.detect(*frame.frame) || box.detect(*frame.frame)){
                const std::string text = read_text(*frame.frame, false);
                if (has(text, "saved the game") || has(text, "saved the")){
                    saved = true;
                    story.press(BUTTON_B, 100ms, 600ms);
                }else{
                    story.wait(300ms);
                }
                quiet_since = current_time();
                continue;
            }
            if (yes > 0 && current_time() - quiet_since >= 2500ms){
                saved = true;
                break;
            }
            story.wait(250ms);
        }
        if (yes > 0 && saved){
            story.stats.saves++;
            story.env.update_stats();
            return;
        }
        story.log("The save was not seen to finish, trying again.", COLOR_ORANGE);
        story.press(BUTTON_B, 100ms, 800ms);
        story.press(BUTTON_B, 100ms, 800ms);
    }
    story.fail("Could not save the game.");
}


//  The option menu is open, the cursor on TEXT SPEED. Sets TEXT SPEED FAST,
//  BATTLE SCENE OFF, BATTLE STYLE SET by reading which choice is red, then
//  closes it with B (which keeps the options).
//  The menu (src/option_menu.c): rows of 16 pixels from y = 40, the first
//  choice at x = 120, the last one right-aligned at x = 214.
bool set_options(Story& story){
    struct Row{
        const char* name;
        double y;
    };
    const Row rows[3] = {{"TEXT SPEED", 40}, {"BATTLE SCENE", 56}, {"BATTLE STYLE", 72}};
    bool all = true;
    for (int r = 0; r < 3; r++){
        bool done = false;
        for (int tries = 0; tries < 4 && !done; tries++){
            story.wait(300ms);
            VideoSnapshot frame = story.snapshot();
            if (!frame){
                continue;
            }
            const size_t first = red_pixels(*frame.frame, gba_box(118, rows[r].y + 2, 30, 12));
            const size_t last = red_pixels(*frame.frame, gba_box(186, rows[r].y + 2, 30, 12));
            if (first == 0 && last == 0 && tries == 0 && r == 0){
                //  Text speed MID is red in the middle: try further.
                const size_t mid = red_pixels(*frame.frame, gba_box(150, rows[r].y + 2, 32, 12));
                if (mid == 0){
                    story.log("The option menu was not read (no red choice).", COLOR_ORANGE);
                    story.press(BUTTON_B, 100ms, 1500ms);
                    return false;
                }
            }
            if (last > first && last > 10){
                done = true;
                break;
            }
            story.dpad(DPAD_RIGHT, 80ms, 250ms);
        }
        story.log(std::string("Option ") + rows[r].name + (done ? ": set." : ": not read."), done ? COLOR_BLUE : COLOR_ORANGE);
        all = all && done;
        story.dpad(DPAD_DOWN, 80ms, 250ms);
    }
    story.press(BUTTON_B, 100ms, 1500ms);
    return all;
}


//  From the title screen ("PRESS START") after a reset.
void to_title(Story& story){
    story.press(BUTTON_A | BUTTON_B | BUTTON_MINUS | BUTTON_PLUS, 360ms, 1500ms);
    pbf_mash_button(story.context, BUTTON_MINUS, GameSettings::instance().SELECT_BUTTON_MASH0);
    story.context.wait_for_all_requests();
    story.wait(1500ms);
}

//  Reset and go on from the save: the options are set first (OPTION is the
//  third row of CONTINUE, NEW GAME, OPTION).
void load_save(Story& story, bool options){
    for (int attempt = 0; attempt < 5; attempt++){
        to_title(story);
        if (!enter_load_menu(story.console, story.context)){
            story.log("No load menu after the reset, trying again.", COLOR_ORANGE);
            continue;
        }
        story.wait(300ms);
        if (options){
            story.dpad(DPAD_DOWN, 80ms, 300ms);
            story.dpad(DPAD_DOWN, 80ms, 300ms);
            story.press(BUTTON_A, 100ms, 1500ms);
            if (!set_options(story)){
                story.log(
                    "Could not set the options: set TEXT SPEED FAST, BATTLE SCENE OFF and BATTLE STYLE SET "
                    "in the game's OPTION menu yourself.",
                    COLOR_RED
                );
                //  Not again after another reset.
                options = false;
            }
            //  Back to CONTINUE, past the message of a dry battery, which
            //  comes again here.
            if (!return_to_load_menu(story.console, story.context)){
                story.log("No load menu after the options, trying again.", COLOR_ORANGE);
                continue;
            }
        }
        story.press(BUTTON_A, 100ms, 300ms);
        BlackScreenOverWatcher entered(COLOR_RED);
        if (wait_until(story.console, story.context, GameSettings::instance().ENTER_GAME_WAIT0, {entered}) < 0){
            story.log("Did not see the game start, trying again.", COLOR_ORANGE);
            continue;
        }
        //  "Previously on your quest..." and the map fading in.
        story.wait(2500ms);
        story.facing = DPAD_NONE;
        return;
    }
    story.fail("Could not load the save after 5 resets.");
}


//  A new game: delete the save on the cartridge (title screen: B + SELECT +
//  UP, then YES), set the options, NEW GAME, PROF. BIRCH's speech: BOY, the
//  name the game suggests, YES. Ends in the moving truck.
void new_game(Story& story){
    story.log("New game: deleting the save on the cartridge.", COLOR_BLUE);
    to_title(story);
    pbf_controller_state(story.context, BUTTON_B | BUTTON_MINUS, DPAD_UP, {0, 0}, {0, 0}, 600ms);
    story.wait(2500ms);
    //  "Clear all save data areas?" NO is chosen: UP to YES.
    story.dpad(DPAD_UP, 80ms, 400ms);
    story.press(BUTTON_A, 100ms, 300ms);
    //  "Clearing data... Please wait.", then the game starts over.
    story.wait(8000ms);

    to_title(story);
    //  Without a save the menu is NEW GAME, OPTION.
    if (!enter_load_menu(story.console, story.context)){
        story.log("The menu with NEW GAME was not seen (going on).", COLOR_ORANGE);
    }
    story.dpad(DPAD_DOWN, 80ms, 300ms);
    story.press(BUTTON_A, 100ms, 1500ms);
    if (!set_options(story)){
        story.log(
            "Could not set the options: set TEXT SPEED FAST, BATTLE SCENE OFF and BATTLE STYLE SET "
            "in the game's OPTION menu yourself.",
            COLOR_RED
        );
    }
    //  Back to NEW GAME, past the message of a dry battery, which comes
    //  again here.
    if (!return_to_load_menu(story.console, story.context)){
        story.log("The menu with NEW GAME was not seen after the options (going on).", COLOR_ORANGE);
    }
    story.press(BUTTON_A, 100ms, 2000ms);

    //  PROF. BIRCH's speech.
    bool gender = false;
    bool named = false;
    bool confirmed = false;
    WallClock quiet_since = current_time();
    const WallClock deadline = current_time() + std::chrono::minutes(4);
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(200ms);
            continue;
        }
        const ImageViewRGB32 image = *frame.frame;
        SelectionDialogDetector yes_no(COLOR_RED);
        AdvanceDialogDetector arrow(COLOR_RED);
        DialogDetector box(COLOR_RED);
        const bool question = yes_no.detect(image);
        const bool words = arrow.detect(image) || box.detect(image);
        if (question && named){
            //  "So it's BRENDAN?" YES.
            story.log("The name: YES.");
            story.press(BUTTON_A, 100ms, 800ms);
            confirmed = true;
            quiet_since = current_time();
            continue;
        }
        if (words){
            const std::string text = read_text(image, false);
            if (!gender && has(text, "boy") && has(text, "girl")){
                //  "Are you a boy or a girl?": BOY is chosen.
                story.wait(800ms);
                story.log("BOY.");
                story.press(BUTTON_A, 100ms, 1200ms);
                gender = true;
            }else if (arrow.detect(image)){
                story.press(BUTTON_A, 100ms, 300ms);
            }else{
                story.wait(300ms);
            }
            quiet_since = current_time();
            continue;
        }
        //  No text box: the naming screen (after BOY), or the truck at the end.
        if (gender && !named && current_time() - quiet_since >= 2500ms){
            //  The game suggests a name: START goes to OK.
            story.log("Naming screen: the suggested name, OK.");
            story.press(BUTTON_PLUS, 100ms, 500ms);
            story.press(BUTTON_A, 100ms, 2000ms);
            named = true;
            quiet_since = current_time();
            continue;
        }
        if (confirmed && current_time() - quiet_since >= 4000ms){
            story.log("In the moving truck.");
            return;
        }
        story.wait(250ms);
    }
    story.fail("The new game did not reach the truck in 4 minutes.");
}


//  The starter from PROF. BIRCH's bag: the cursor starts on the middle one.
void pick_starter(Story& story){
    story.wait(2000ms);
    switch (story.starter){
    case AutoStory::Starter::TREECKO:
        story.dpad(DPAD_LEFT, 80ms, 500ms);
        break;
    case AutoStory::Starter::TORCHIC:
        break;
    case AutoStory::Starter::MUDKIP:
        story.dpad(DPAD_RIGHT, 80ms, 500ms);
        break;
    }
    story.press(BUTTON_A, 100ms, 1500ms);
    //  "Do you choose this POKeMON?" YES.
    story.press(BUTTON_A, 100ms, 1000ms);
}


//  Train in the grass: back and forth along the line until the starter is
//  at the level, healing (and saving) every few battles.
void grind(
    Story& story, const StoryStep& step, const Checkpoint& here, StartMenuState state,
    const std::function<void(const Checkpoint&)>& saved
){
    const int target = step.p0 + story.extra_levels;
    const int line = std::max(2, step.p4 & 0xff);
    const int every = std::max<int32_t>(1, step.p1);
    const std::vector<int32_t> to_grass = story.script.leg_list(step.legs_a);
    const std::vector<int32_t> to_nurse = story.script.leg_list(step.legs_b);
    const std::vector<int32_t> back = story.script.leg_list(step.legs_c);
    story.log(std::string("Training: ") + step.label + ", up to level " + std::to_string(target) +
        " (now " + std::to_string(story.level) + ").");
    if (story.level >= target){
        return;
    }
    for (int32_t leg : to_grass){
        walk_leg(story, leg);
    }
    int at = 0;
    DpadPosition dir = step.dir;
    int battles = 0;
    const WallClock deadline = current_time() + std::chrono::minutes(90);
    while (current_time() < deadline){
        const uint64_t before = story.stats.battles.load();
        //  The next step along the line.
        if (at == line - 1){
            dir = opposite(step.dir);
        }else if (at == 0){
            dir = step.dir;
        }
        if (single_step(story, dir, true, step.label)){
            at += dir == step.dir ? 1 : -1;
        }else{
            story.wait(500ms);
        }
        if (story.stats.battles.load() == before){
            continue;
        }
        battles++;
        const bool done = story.level >= target;
        if (!done && battles % every != 0){
            continue;
        }
        //  Back to the start of the line, then to the nurse.
        while (at > 0){
            if (single_step(story, opposite(step.dir), true, step.label)){
                at--;
            }
        }
        for (int32_t leg : to_nurse){
            walk_leg(story, leg);
        }
        heal(story, step.label);
        if (done){
            story.log("Trained to level " + std::to_string(story.level) + ".", COLOR_BLUE);
            return;
        }
        //  Saved at the nurse: a reset goes on training from here.
        save_game(story, state);
        saved(here);
        for (int32_t leg : back){
            walk_leg(story, leg);
        }
    }
    story.fail(std::string("Training took more than 90 minutes: ") + step.label);
}


std::string segment_name(const StorySegment& segment){
    return std::string(segment.id) + " (" + segment.title + ")";
}



}   //  namespace



AutoStory::AutoStory()
    : SETUP_TEXT(
        "<b>Before you start:</b> Pokemon Emerald (English) on the Switch's Game Boy Advance app (or the "
        "device chosen in the RSE settings), the game's sound and picture on the capture card. With "
        "\"Start a new game\" the program deletes the save on the cartridge and starts over; otherwise "
        "the game must be saved where the segment and step below start (the program sets them after each "
        "save). The program plays a boy and takes the name the game suggests.<br><br>"
        "Experimental: not tried on a console yet. The story goes from the moving truck to Roxanne's "
        "Stone Badge for now."
    )
    , STARTER(
        "<b>Starter:</b>",
        {
            {Starter::TREECKO, "treecko", "Treecko"},
            {Starter::TORCHIC, "torchic", "Torchic"},
            {Starter::MUDKIP,  "mudkip",  "Mudkip"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Starter::MUDKIP
    )
    , NEW_GAME(
        "<b>Start a new game (deletes the save on the cartridge):</b><br>"
        "Deletes the save of the game (title screen: B + SELECT + UP, YES) and starts from the moving truck. "
        "The segment and step below are then ignored.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , START_SEGMENT(
        "<b>Start at segment:</b><br>The game must be saved at the start of this segment (or at the step "
        "below). After each save the program sets this and the step to that save: to go on from the last "
        "save, leave both as they are.",
        segment_database(),
        LockMode::LOCK_WHILE_RUNNING,
        0
    )
    , START_STEP(
        "<b>Start at step:</b><br>1 for the start of the segment. Set by the program after each save "
        "(the log says \"Saved. Checkpoint: ...\").",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 999
    )
    , END_SEGMENT(
        "<b>End after segment:</b>",
        segment_database(),
        LockMode::LOCK_WHILE_RUNNING,
        AutoStoryData::story_TREECKO().segment_count - 1
    )
    , STARTER_LEVEL(
        "<b>Level of the starter now:</b><br>The program keeps this up to date from the battle text "
        "(\"grew to Lv. ...\"). Set it by hand when you go on from a save of your own.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1, 100
    )
    , EXTRA_LEVELS(
        "<b>Extra levels when training:</b><br>Train this many levels above what the story plans "
        "(safer battles, longer training).",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 20
    )
    , RETRIES(
        "<b>Tries per checkpoint:</b><br>When something goes wrong, reset and go on from the last save "
        "this many times before stopping.",
        LockMode::LOCK_WHILE_RUNNING,
        3, 0, 20
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(SETUP_TEXT);
    PA_ADD_OPTION(STARTER);
    PA_ADD_OPTION(NEW_GAME);
    PA_ADD_OPTION(START_SEGMENT);
    PA_ADD_OPTION(START_STEP);
    PA_ADD_OPTION(END_SEGMENT);
    PA_ADD_OPTION(STARTER_LEVEL);
    PA_ADD_OPTION(EXTRA_LEVELS);
    PA_ADD_OPTION(RETRIES);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}



void AutoStory::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    AutoStory_Descriptor::Stats& stats = env.current_stats<AutoStory_Descriptor::Stats>();
    AIPlaysAll::PartCounts::tells_its_parts();
    const Starter starter = STARTER;
    const StoryScript& script = story_for(starter);
    env.log(std::string("Emerald AutoStory, story data ") + AutoStoryData::DATA_ID + ".");
    //  The resets back to the save and the option "Retries", next to "Copy
    //  for Claude" on the programs page (AIPlaysAll_StoryProgress.h).
    AIPlaysAll::RunResetsScope resets_scope("AutoStory", (int)(uint16_t)RETRIES);

    home_black_border_check(env.console, context);

    const bool new_run = NEW_GAME;
    if (new_run){
        STARTER_LEVEL.set(5);
    }
    Story story{
        env, env.console, context, stats, script, starter, STARTER_LEVEL,
        (int)(uint8_t)STARTER_LEVEL, (int)(uint8_t)EXTRA_LEVELS,
    };

    Checkpoint at;
    if (!new_run){
        at.segment = std::min<size_t>(START_SEGMENT.current_value(), script.segment_count - 1);
        at.step = (size_t)(uint16_t)START_STEP - 1;
        if (at.step >= script.segments[at.segment].step_count){
            at.step = 0;
        }
    }
    const size_t last_segment = std::max<size_t>(at.segment, std::min<size_t>(END_SEGMENT.current_value(), script.segment_count - 1));

    //  After a save: the step after it is where to go on from.
    auto saved = [&](const Checkpoint& checkpoint){
        Checkpoint next = checkpoint;
        const StorySegment& segment = script.segments[next.segment];
        if (script.step(segment, next.step).type == StepType::SAVE){
            next.step++;
        }
        if (next.step >= segment.step_count){
            next.segment++;
            next.step = 0;
        }
        if (next.segment >= script.segment_count){
            env.log("Saved. Checkpoint: the end of the story so far.", COLOR_BLUE);
            return;
        }
        START_SEGMENT.set_value(next.segment);
        START_STEP.set((uint16_t)(next.step + 1));
        NEW_GAME = false;
        env.log(
            "Saved. Checkpoint: segment " + segment_name(script.segments[next.segment]) +
            ", step " + std::to_string(next.step + 1) + ". To go on from this save later: Start at segment " +
            script.segments[next.segment].id + ", Start at step " + std::to_string(next.step + 1) + ".",
            COLOR_BLUE
        );
    };

    if (new_run){
        new_game(story);
    }else{
        env.log("Going on from the save: segment " + segment_name(script.segments[at.segment]) +
            ", step " + std::to_string(at.step + 1) + ".", COLOR_BLUE);
        //  Also from a save: the options (text speed FAST) first.
        load_save(story, true);
    }

    uint16_t tries_left = RETRIES;
    Checkpoint checkpoint = at;
    //  A new game has no save until its first one.
    bool has_save = !new_run;
    int checkpoint_level = story.level;
    WallClock saved_when = WallClock::min();
    while (at.segment <= last_segment){
        const StorySegment& segment = script.segments[at.segment];
        const WallClock segment_start = current_time();
        if (at.step == 0){
            env.log("Segment " + segment_name(segment), COLOR_PURPLE);
        }
        try{
            for (; at.step < segment.step_count; at.step++){
                const StoryStep& step = script.step(segment, at.step);
                const StoryStep* next = at.step + 1 < segment.step_count ? &script.step(segment, at.step + 1) : nullptr;
                stats.steps++;
                env.update_stats();
                switch (step.type){
                case StepType::WALK:
                    walk_leg(story, step.leg);
                    if (script.leg(step.leg).end == LegEnd::INTERACT && next != nullptr &&
                        next->type != StepType::TALK && next->type != StepType::TALK_YES &&
                        next->type != StepType::TALK_NO && next->type != StepType::HEAL &&
                        next->type != StepType::WALK
                    ){
                        //  A plain talk (a thing to look at, the bag): A now,
                        //  the scene after it reads on.
                        story.press(BUTTON_A, 100ms, 500ms);
                    }
                    break;
                case StepType::TALK:
                case StepType::TALK_YES:
                case StepType::TALK_NO:{
                    const bool battle_next = next != nullptr && next->type == StepType::BATTLE;
                    if (battle_next && story.battled_on_way){
                        env.log(std::string("Already battled on the way: ") + step.label);
                        break;
                    }
                    story.press(BUTTON_A, 100ms, 400ms);
                    cutscene(
                        story, step.label, 1000ms, 60000ms,
                        step.type == StepType::TALK_YES ? "YES" : "NO", battle_next
                    );
                    break;
                }
                case StepType::CUTSCENE:
                    //  The wall clock is a picture of its own that waits for A.
                    cutscene(story, step.label, Milliseconds(step.p0), Milliseconds(step.p1),
                        step.text != nullptr ? step.text : "", false, has(lower(step.label), "set the clock"));
                    break;
                case StepType::BATTLE:
                case StepType::SCRIPTED_BATTLE:
                    battle_step(story, step);
                    break;
                case StepType::HEAL:
                    heal(story, step.label);
                    break;
                case StepType::SAVE:
                    save_game(story, menu_state(step));
                    checkpoint = at;
                    saved_when = current_time();
                    has_save = true;
                    checkpoint_level = story.level;
                    saved(checkpoint);
                    tries_left = RETRIES;
                    break;
                case StepType::GRIND:{
                    Checkpoint here = at;
                    const StoryStep* save = nullptr;
                    for (size_t k = at.step + 1; k < segment.step_count; k++){
                        if (script.step(segment, k).type == StepType::SAVE){
                            save = &script.step(segment, k);
                            break;
                        }
                    }
                    const StartMenuState state = save != nullptr ? menu_state(*save) : StartMenuState::PRE_POKEDEX;
                    //  A save at the nurse while training: a reset goes on
                    //  training from it (the grind starts at the nurse).
                    grind(story, step, here, state, [&](const Checkpoint&){
                        checkpoint = here;
                        saved_when = current_time();
                        has_save = true;
                        checkpoint_level = story.level;
                        START_SEGMENT.set_value(here.segment);
                        START_STEP.set((uint16_t)(here.step + 1));
                        env.log("Saved while training. Checkpoint: segment " + segment_name(segment) +
                            ", step " + std::to_string(here.step + 1) + ".", COLOR_BLUE);
                    });
                    break;
                }
                case StepType::WAIT:
                    story.wait(Milliseconds(step.p0));
                    break;
                case StepType::PRESS:{
                    const std::string what = step.text != nullptr ? step.text : "";
                    if (what == "STARTER"){
                        pick_starter(story);
                        break;
                    }
                    DpadPosition d = DPAD_NONE;
                    if (what == "UP") d = DPAD_UP;
                    if (what == "DOWN") d = DPAD_DOWN;
                    if (what == "LEFT") d = DPAD_LEFT;
                    if (what == "RIGHT") d = DPAD_RIGHT;
                    for (int32_t i = 0; i < std::max<int32_t>(1, step.p0); i++){
                        if (d != DPAD_NONE){
                            story.dpad(d, 100ms, Milliseconds(std::max<int32_t>(step.p1, 200)));
                            story.facing = d;
                        }else if (what == "B"){
                            story.press(BUTTON_B, 100ms, Milliseconds(std::max<int32_t>(step.p1, 200)));
                        }else{
                            story.press(BUTTON_A, 100ms, Milliseconds(std::max<int32_t>(step.p1, 200)));
                        }
                    }
                    break;
                }
                default:
                    env.log(std::string("Step type not played in Emerald yet, skipped: ") + step.label, COLOR_RED);
                    break;
                }
            }
        }catch (OperationFailedException& e){
            stats.errors++;
            env.update_stats();
            AIPlaysAll::PartCounts::note(
                segment.title, AIPlaysAll::PartCounts::Outcome::FAILED, e.message(),
                std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - std::max(segment_start, saved_when)).count()
            );
            if (tries_left == 0){
                throw;
            }
            tries_left--;
            env.log(
                "Something went wrong (" + e.message() + "). Going back to the last save: segment " +
                segment_name(script.segments[checkpoint.segment]) + ", step " + std::to_string(checkpoint.step + 1) +
                " (" + std::to_string(tries_left) + " tries left).",
                COLOR_RED
            );
            story.battled_on_way = false;
            //  The counter "Resets" counts these, as "Resets" on the
            //  programs page does; not the load of the save at the start.
            stats.resets++;
            env.update_stats();
            AIPlaysAll::run_resets_count();
            //  The levels gained since the save are gone with the reset.
            story.level = checkpoint_level;
            STARTER_LEVEL.set((uint8_t)checkpoint_level);
            if (!has_save){
                env.log("No save yet: starting the new game again.", COLOR_RED);
                new_game(story);
                at = Checkpoint();
                continue;
            }
            load_save(story, false);
            at = checkpoint;
            const StorySegment& saved_segment = script.segments[at.segment];
            if (at.step < saved_segment.step_count && script.step(saved_segment, at.step).type == StepType::SAVE){
                at.step++;
            }
            if (at.step >= saved_segment.step_count){
                at.segment++;
                at.step = 0;
            }
            continue;
        }
        stats.segments++;
        env.update_stats();
        AIPlaysAll::PartCounts::note(
            segment.title, AIPlaysAll::PartCounts::Outcome::WORKED, std::string(),
            std::chrono::duration_cast<std::chrono::milliseconds>(current_time() - segment_start).count()
        );
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE, "Done: " + segment_name(segment));
        at.segment++;
        at.step = 0;
    }

    env.log("The story is done up to " + segment_name(script.segments[last_segment]) + ".", COLOR_BLUE);
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
    GO_HOME_WHEN_DONE.run_end_of_program(context);
}



}
}
}
