/*  Pokemon RSE AutoStory Scenes
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <vector>
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "PokemonRSE_AutoStoryScenes.h"
#include "PokemonRSE_AutoStoryWalk.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{

std::vector<std::string> split(const std::string& text){
    std::vector<std::string> list;
    std::string item;
    for (char c : text){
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
    return list;
}

}



SceneResult play_scene(Story& story, const std::string& what, const SceneOptions& options){
    SceneResult ret;
    story.log("Scene: " + what);
    const std::vector<std::string> list = split(options.answers);
    const WallClock start = current_time();
    const WallClock deadline = start + std::max(options.max_time, options.min_time + 5000ms);
    WallClock last_activity = start;
    //  When START did not open the menu for the last time.
    WallClock not_free = start;
    AutoStoryScroll::Screen previous;
    bool has_previous = false;
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(200ms);
            continue;
        }
        const ImageViewRGB32 image = *frame.frame;
        if (options.stop_at_menu && start_menu_shown(image, story.game)){
            //  Not the player's own one: that is only open in player_is_free().
            ret.ended = true;
            return ret;
        }
        if (battle_shown(image, story.game)){
            ret.battle = true;
            if (options.stop_at_battle){
                ret.ended = true;
                return ret;
            }
            story.watch_battle(what);
            last_activity = current_time();
            has_previous = false;
            continue;
        }
        if (question_shown(image, story.game)){
            const std::string answer = list.empty()
                ? "NO"
                : list[std::min<size_t>(ret.answered, list.size() - 1)];
            ret.answered++;
            ret.words = true;
            story.log("Question in the scene, answer: " + answer);
            answer_question(story, answer == "YES");
            last_activity = current_time();
            has_previous = false;
            continue;
        }
        if (words_shown(image, story.game)){
            //  B reads on (and closes the last box) without talking to
            //  anyone again.
            ret.words = true;
            //  (Quickly where no YES is to come: B is NO.)
            const auto next = list.begin() + (ptrdiff_t)std::min<size_t>(ret.answered, list.size());
            if (std::find(next, list.end(), "YES") == list.end()){
                story.press(BUTTON_B, 100ms, 300ms);
            }else if (words_wait(story)){
                story.press(BUTTON_B, 100ms, 200ms);
            }
            last_activity = current_time();
            has_previous = false;
            continue;
        }
        AutoStoryScroll::Screen now = sample_game(image);
        //  (A black picture is a pause of the scene, not its end: the party is
        //  healed for a moment, or a new map comes.)
        const bool still = !faded(now) && (!has_previous || AutoStoryScroll::screen_mismatch(previous, now, 0, 0) <= 3.0);
        previous = std::move(now);
        has_previous = true;
        if (!still){
            last_activity = current_time();
        }
        const WallClock t = current_time();
        if (options.wall_clock && ret.answered == 0 && t - last_activity >= 2000ms){
            //  Its question is in a window without the frame of a text box, so
            //  not known as one here. UP goes from NO to YES there, and does
            //  nothing while the clock is set (wallclock.c).
            story.dpad(DPAD_UP, 80ms, 250ms);
            story.press(BUTTON_A, 100ms, 1000ms);
            last_activity = current_time();
            continue;
        }
        if (t - last_activity >= 1000ms && t - not_free >= 1000ms){
            if (player_is_free(story)){
                ret.ended = true;
                return ret;
            }
            not_free = current_time();
            if (t - start >= options.min_time && t - last_activity >= 15000ms){
                story.log("Nothing moves for 15 seconds, but the start menu does not open (going on): " + what, COLOR_ORANGE);
                ret.ended = true;
                return ret;
            }
            continue;
        }
        story.wait(200ms);
    }
    story.log("The scene did not end in time (going on): " + what, COLOR_ORANGE);
    return ret;
}


bool talk(Story& story, const char* label, const char* answer, bool battle_next, int patience){
    if (battle_next && story.battled_on_approach){
        //  The trainer saw the player come and had their battle.
        story.log(std::string("Already battled on the way: ") + label);
        return true;
    }
    const DpadPosition facing = story.facing;
    SceneOptions options;
    options.answers = answer;
    options.stop_at_battle = battle_next;
    if (patience > 0){
        const WallClock deadline = current_time() + Milliseconds((int64_t)patience * 1000);
        while (current_time() < deadline){
            story.press(BUTTON_A, 80ms, 220ms);
            VideoSnapshot frame = story.snapshot();
            if (!frame || !words_shown(*frame.frame, story.game)){
                continue;
            }
            //  (Someone else may come by first, without a question.)
            if (play_scene(story, label, options).answered > 0){
                return false;
            }
        }
        story.fail(std::string("They did not come by: ") + label);
    }
    const bool wants_yes = options.answers == "YES";
    for (int attempt = 0; attempt < 4; attempt++){
        //  A trainer who calls on the last step before the talk, or who saw the
        //  player, is not the one to talk to.
        story.wait(200ms);
        VideoSnapshot before = story.snapshot();
        if (before && words_shown(*before.frame, story.game) && !read_words(story, label)){
            if (battle_next){
                return false;
            }
            story.fight(label, true);
        }
        story.press(BUTTON_A, 100ms, 400ms);
        const SceneResult result = play_scene(story, label, options);
        if (result.battle){
            return false;
        }
        if (result.words){
            if (battle_next && story.battled_on_way){
                //  They talk, and do not battle: it was their battle on the
                //  way here.
                story.log(std::string("No battle after the talk, it was fought on the way: ") + label, COLOR_BLUE);
                return true;
            }
            if (attempt == 3 || !(battle_next || (wants_yes && result.answered == 0))){
                return false;
            }
            story.log(std::string("Those were other words (a call?), talking again: ") + label, COLOR_ORANGE);
            continue;
        }
        story.log(std::string("Nobody answers, trying again: ") + label, COLOR_ORANGE);
        if (facing != DPAD_NONE){
            //  Turned away, or the one to talk to just came back.
            story.dpad(facing, frames_to_ms(3), 400ms);
        }
    }
    story.fail(std::string("Nobody answers: ") + label + " (the player probably does not stand in front of them).");
}


void wait_and_fight(Story& story, const char* label, Milliseconds longest){
    const WallClock start = current_time();
    const WallClock deadline = start + std::max(longest, Milliseconds(5000));
    bool words = false;
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (frame){
            if (battle_shown(*frame.frame, story.game)){
                story.fight(label, true);
                return;
            }
            //  The trainer's words before the battle.
            if (words_shown(*frame.frame, story.game)){
                words = true;
                story.press(BUTTON_B, 100ms, 300ms);
                continue;
            }
        }
        if (story.battled_on_way && !words && current_time() - start >= 6000ms){
            //  Nobody comes: this trainer saw the player earlier on the way.
            story.log(std::string("Already battled on the way: ") + label);
            return;
        }
        story.wait(150ms);
    }
    if (story.battled_on_way){
        story.log(std::string("No battle, it was probably fought on the way: ") + label, COLOR_ORANGE);
        return;
    }
    story.fail(std::string("No battle started: ") + label);
}


//  Only her "Would you like to rest your POKeMON?" says that she was talked
//  to. An A that got lost, or a player who does not stand in front of her,
//  must not count as healed: the story saves after this.
void heal(Story& story, const char* label){
    story.log(std::string("Heal: ") + label);
    SceneOptions options;
    options.min_time = 4000ms;
    options.max_time = 30000ms;
    options.answers = "YES";
    options.stop_at_battle = true;
    for (int attempt = 0; attempt < 4; attempt++){
        if (attempt > 0 || story.facing != DPAD_UP){
            //  She is always above the player, and the last steps to her may
            //  have been sideways.
            story.dpad(DPAD_UP, frames_to_ms(3), 400ms);
            story.facing = DPAD_UP;
        }
        story.press(BUTTON_A, 100ms, 500ms);
        if (play_scene(story, label, options).answered > 0){
            return;
        }
        story.log("The nurse was not seen to heal the party, trying again.", COLOR_ORANGE);
    }
    story.fail(std::string("The nurse did not heal the party: ") + label +
        " (the player is probably not in front of her).");
}


void pick_starter(Story& story){
    story.wait(2000ms);
    //  The hand stops at both ends (starter_choose.c), so more presses than
    //  needed do nothing, and one that gets lost does no harm.
    if (story.starter != AutoStory::Starter::TORCHIC){
        const DpadPosition d = story.starter == AutoStory::Starter::TREECKO ? DPAD_LEFT : DPAD_RIGHT;
        for (int i = 0; i < 4; i++){
            story.dpad(d, 80ms, 350ms);
        }
    }
    //  A, then "Do you choose this POKeMON?", which starts on YES.
    ConfirmSlotDetector yes(COLOR_RED, ConfirmSlot::YES, ConfirmPosition::STARTER);
    bool asked = false;
    for (int attempt = 0; attempt < 8; attempt++){
        story.press(BUTTON_A, 100ms, 1500ms);
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            continue;
        }
        if (yes.detect(*frame.frame)){
            asked = true;
        }else if (asked || battle_shown(*frame.frame, story.game)){
            return;
        }
    }
}


//  field_special_scene.c, Task_HandleTruckSequence(): 14.5 seconds from the new
//  map to the open door, without buttons.
void leave_truck(Story& story){
    story.log("Riding in the moving truck.");
    const WallClock deadline = current_time() + 60000ms;
    while (!player_is_free(story)){
        if (current_time() >= deadline){
            story.fail("The moving truck did not stop.");
        }
        story.wait(500ms);
    }
    //  The player looks down: RIGHT turns, two steps to the light of the door,
    //  and once more goes out.
    for (int i = 0; i < 12; i++){
        story.dpad(DPAD_RIGHT, 100ms, 50ms);
        if (wait_fade(story, 900ms)){
            return;
        }
    }
    story.fail("The player did not get out of the moving truck.");
}


}
}
}
