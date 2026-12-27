/*  Pokemon RSE AutoStory Menus
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <string>
#include <vector>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/ImageTools/ImageDiff.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "CommonTools/VisualDetectors/BlackScreenDetector.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "NintendoSwitch/NintendoSwitch_ConsoleHandle.h"
#include "VideoGames/PokemonRSE/Inference/Dialogs/PokemonRSE_DialogDetector.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_AutoStoryMenus.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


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


//  Ruby and Sapphire: the start menu has the player's frame around it and a
//  red outline for a cursor, and some of the frames are red too. So it is read
//  by the outline itself. The line of BAG or SAVE (start_menu.c, BuildStartMenu...()):
int ruby_menu_row(StartMenuState state, StartMenuSlot slot){
    const int bag = (state == StartMenuState::PRE_POKEMON ? 0 : 1) +
        (state == StartMenuState::PRE_POKENAV || state == StartMenuState::FULL ? 1 : 0);
    if (slot == StartMenuSlot::BAG){
        return bag;
    }
    if (slot != StartMenuSlot::SAVE || state == StartMenuState::SAFARI){
        throw InternalProgramError(nullptr, PA_CURRENT_FUNCTION, "Not a line of the start menu that is known here.");
    }
    return bag + (state == StartMenuState::FULL ? 3 : 2);
}
bool wait_for_ruby_menu(Story& story){
    const WallClock deadline = current_time() + 3000ms;
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (frame && start_menu_shown(*frame.frame, story.game) && StoryBattleScreen::read_start_menu_row(*frame.frame) >= 0){
            return true;
        }
        story.wait(50ms);
    }
    return false;
}

//  Open the start menu and put the cursor on "slot". False: not seen (all
//  menus are closed again).
bool open_start_menu(Story& story, StartMenuState state, StartMenuSlot slot, const char* name){
    const bool ruby = story.game == StoryGame::RUBY_SAPPHIRE;
    StartMenuWatcher start_menu(COLOR_RED, state);
    story.press(BUTTON_PLUS, 100ms, 300ms);
    if (ruby ? !wait_for_ruby_menu(story) : wait_until(story.console, story.context, 3000ms, {start_menu}) < 0){
        VideoSnapshot frame = story.snapshot();
        if (frame && words_shown(*frame.frame, story.game)){
            //  Someone calls on the PokeNav.
            for (int i = 0; i < 30 && frame && words_shown(*frame.frame, story.game); i++){
                story.press(BUTTON_B, 100ms, 400ms);
                frame = story.snapshot();
            }
        }
        story.log("No start menu, trying again.", COLOR_ORANGE);
        story.press(BUTTON_B, 100ms, 800ms);
        return false;
    }
    for (int k = 0; k < 10; k++){
        VideoSnapshot frame = story.snapshot();
        StartMenuSlotDetector detector(COLOR_RED, slot, state);
        if (frame && (ruby
            ? StoryBattleScreen::read_start_menu_row(*frame.frame) == ruby_menu_row(state, slot)
            : detector.detect(*frame.frame)
        )){
            return true;
        }
        story.dpad(DPAD_DOWN, 80ms, 300ms);
    }
    story.log(std::string(name) + " not found in the start menu, trying again.", COLOR_ORANGE);
    story.press(BUTTON_B, 100ms, 800ms);
    return false;
}


//  ------------------------------------------------------------------ the bag

//  item_menu.c: the pocket's name at tiles (4, 1), the list from tile
//  (14, 2): eight rows of 16 pixels, the cursor's black arrow at their left.
//  Dark letters.
constexpr int BAG_ROWS = 8;
const ImageFloatBox POCKET_NAME = gba_box(28, 9, 74, 14);
ImageFloatBox bag_row(int row){
    return gba_box(121, 17 + 16 * row, 104, 15);
}
ImageFloatBox bag_arrow(int row){
    return gba_box(112, 18 + 16 * row, 7, 12);
}
//  The row that the cursor is on; -1: none (no bag on the screen).
int bag_cursor(const ImageViewRGB32& frame){
    int best = -1;
    double most = 0.12;
    for (int row = 0; row < BAG_ROWS; row++){
        const double dark = dark_part(frame, bag_arrow(row));
        if (dark > most){
            most = dark;
            best = row;
        }
    }
    return best;
}

//  Letters only: OCR adds and drops spaces and marks.
std::string letters(const std::string& text){
    std::string ret;
    for (char c : text){
        if (c >= 'a' && c <= 'z'){
            ret += c;
        }else if (c >= 'A' && c <= 'Z'){
            ret += (char)(c - 'A' + 'a');
        }
    }
    return ret;
}
//  "text" has "name", with a wrong letter or two in a long one (the text is
//  small: "ROCK SMASH" may read as "rock smasii").
bool reads_as(const std::string& text, const std::string& name){
    const std::string have = letters(text);
    const std::string want = letters(name);
    if (want.empty() || have.size() + 1 < want.size()){
        return false;
    }
    const size_t allowed = want.size() / 5;
    //  The best place of "want" in "have" (edit distance, any start and end).
    std::vector<size_t> row(have.size() + 1, 0);
    for (size_t i = 1; i <= want.size(); i++){
        std::vector<size_t> next(have.size() + 1, i);
        for (size_t j = 1; j <= have.size(); j++){
            next[j] = std::min({
                row[j - 1] + (want[i - 1] == have[j - 1] ? 0 : 1),
                row[j] + 1,
                next[j - 1] + 1,
            });
        }
        row = std::move(next);
    }
    return *std::min_element(row.begin(), row.end()) <= allowed;
}

//  In the bag: the pocket with the TMs and HMs, the cursor on "move".
bool find_in_bag(Story& story, const std::string& move){
    for (int pocket = 0; pocket < 6; pocket++){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            continue;
        }
        const std::string name = letters(read_dark_text(*frame.frame, POCKET_NAME, true));
        //  "TMs & HMs"
        const bool machines = has(name, "tms") || has(name, "hms");
        story.log("The bag's pocket: " + name + (machines ? " (TMs and HMs)" : ""));
        //  Down to the end of the list and, as the bag opens where it was
        //  left, up to its start.
        int still = 0;
        bool up = false;
        std::string last;
        for (int step = 0; step < 120; step++){
            if (still >= 2){
                if (up){
                    break;
                }
                up = true;
                still = 0;
            }
            frame = story.snapshot();
            if (!frame){
                continue;
            }
            const int cursor = bag_cursor(*frame.frame);
            if (cursor < 0){
                story.wait(300ms);
                still++;
                continue;
            }
            int found = -1;
            for (int row = 0; row < BAG_ROWS; row++){
                if (reads_as(read_dark_text(*frame.frame, bag_row(row), true), move)){
                    found = row;
                    break;
                }
            }
            if (found == cursor){
                return true;
            }
            if (found >= 0){
                story.dpad(found > cursor ? DPAD_DOWN : DPAD_UP, 80ms, 250ms);
                continue;
            }
            if (!machines){
                break;
            }
            //  Further along the list.
            const std::string now = read_dark_text(*frame.frame, bag_row(cursor), true);
            still = now == last ? still + 1 : 0;
            last = now;
            story.dpad(up ? DPAD_UP : DPAD_DOWN, 80ms, 250ms);
        }
        story.dpad(DPAD_RIGHT, 100ms, 900ms);
    }
    return false;
}


//  From USE on a TM or HM up to the party: "Booted up an HM. It contained ROCK
//  SMASH. Teach ROCK SMASH to a POKeMON?" YES (item_use.c). False: the party
//  did not come.
bool boot_up_machine(Story& story){
    bool asked = false;
    WallClock last_words = current_time();
    const WallClock deadline = current_time() + 30000ms;
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(200ms);
            continue;
        }
        if (question_shown(*frame.frame, story.game)){
            answer_question(story, true);
            asked = true;
            last_words = current_time();
        }else if (words_shown(*frame.frame, story.game)){
            story.press(BUTTON_A, 100ms, 500ms);
            last_words = current_time();
        }else if (current_time() - last_words >= (asked ? 2500ms : 5000ms)){
            return asked;
        }else{
            story.wait(200ms);
        }
    }
    return false;
}


//  --------------------------------------------------------- the title screen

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

void options_not_set(Story& story){
    story.log(
        "Could not set the options: set TEXT SPEED FAST, BATTLE SCENE OFF and BATTLE STYLE SET "
        "in the game's OPTION menu yourself.",
        COLOR_RED
    );
}

//  From the title screen ("PRESS START") after a reset.
void to_title(Story& story){
    story.place_unknown();
    story.press(BUTTON_A | BUTTON_B | BUTTON_MINUS | BUTTON_PLUS, 360ms, 1500ms);
    pbf_mash_button(story.context, BUTTON_MINUS, GameSettings::instance().SELECT_BUTTON_MASH0);
    story.context.wait_for_all_requests();
    story.wait(1500ms);
}


}   //  namespace



StartMenuState start_menu_state(bool party, bool pokedex, bool pokenav){
    if (!party){
        return StartMenuState::PRE_POKEMON;
    }
    if (!pokedex){
        return StartMenuState::PRE_POKEDEX;
    }
    return pokenav ? StartMenuState::FULL : StartMenuState::PRE_POKENAV;
}


namespace{

//  "written": the game said that it saves. That comes after the last YES, and
//  needs no more buttons (start_menu.c, SaveSavingMessageCallback).
void save_from_menu(Story& story, StartMenuState state, bool& written){
    for (int attempt = 0; attempt < 4; attempt++){
        if (!open_start_menu(story, state, StartMenuSlot::SAVE, "SAVE")){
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
            if (question_shown(*frame.frame, story.game)){
                answer_question(story, true);
                yes++;
                quiet_since = current_time();
                continue;
            }
            if (words_shown(*frame.frame, story.game)){
                const std::string text = read_text_box(*frame.frame, false);
                if (has(text, "saved the")){
                    saved = true;
                    written = true;
                    story.press(BUTTON_B, 100ms, 600ms);
                }else{
                    written = written || (yes > 0 && has(text, "saving"));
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
            return;
        }
        story.log("The save was not seen to finish, trying again.", COLOR_ORANGE);
        story.press(BUTTON_B, 100ms, 800ms);
        story.press(BUTTON_B, 100ms, 800ms);
    }
    story.fail("Could not save the game.");
}

}

void save_game(Story& story, StartMenuState state, const std::function<void()>& saved){
    bool written = false;
    try{
        save_from_menu(story, state, written);
    }catch (...){
        //  Stop, or the board is gone. Without the note the next start would
        //  begin at an older save, which is gone, or even delete this one
        //  ("Start a new game" is still on).
        if (written){
            story.log("It ended while the game saved: the save is noted all the same.", COLOR_BLUE);
            try{
                saved();
            }catch (...){}
        }
        throw;
    }
    saved();
}


void teach_move(Story& story, StoryBattleMemory& memory, StartMenuState state, const std::string& text, bool needed){
    const std::string starter = lead_family(story.starter);
    //  "MOVE|OLD MOVE|...": what to forget is in StoryFight::learns().
    const std::string move = text.substr(0, text.find('|'));
    story.log("Teaching " + move + ".", COLOR_BLUE);
    for (int attempt = 0; attempt < 3; attempt++){
        if (!open_start_menu(story, state, StartMenuSlot::BAG, "BAG")){
            continue;
        }
        story.press(BUTTON_A, 100ms, 2000ms);
        bool learned = false;
        if (find_in_bag(story, move)){
            //  USE is the first choice.
            story.press(BUTTON_A, 100ms, 600ms);
            story.press(BUTTON_A, 100ms, 800ms);
            if (boot_up_machine(story)){
                //  "Teach which POKeMON?" The cursor is on the lead.
                story.press(BUTTON_A, 100ms, 500ms);
                learned = run_story_learn(story.console, story.context, starter, memory, move) == StoryLearnEnd::LEARNED;
            }
        }else{
            story.log(move + " was not found in the bag.", COLOR_ORANGE);
        }
        //  Out of the party, the bag and the start menu.
        for (int i = 0; i < 6; i++){
            story.press(BUTTON_B, 100ms, 900ms);
        }
        if (learned){
            story.log("The starter knows " + move + ".", COLOR_BLUE);
            return;
        }
        for (const std::string& known : memory.moves){
            if (memory.moves_read && known == move){
                story.log("The starter knows " + move + " already.", COLOR_BLUE);
                return;
            }
        }
    }
    if (!needed){
        story.log("Could not teach " + move + ". Going on without it.", COLOR_RED);
        return;
    }
    story.fail("Could not teach " + move + ".");
}


void load_save(Story& story, bool options){
    for (int attempt = 0; attempt < 5; attempt++){
        to_title(story);
        if (!enter_load_menu(story.console, story.context)){
            story.log("No load menu after the reset, trying again.", COLOR_ORANGE);
            continue;
        }
        story.wait(300ms);
        if (options){
            //  CONTINUE, NEW GAME, OPTION.
            story.dpad(DPAD_DOWN, 80ms, 300ms);
            story.dpad(DPAD_DOWN, 80ms, 300ms);
            story.press(BUTTON_A, 100ms, 1500ms);
            if (!set_options(story)){
                options_not_set(story);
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
        //  The map fades in.
        story.wait(2500ms);
        story.place_unknown();
        return;
    }
    story.fail("Could not load the save after 5 resets.");
}


void new_game(Story& story){
    story.log("New game: deleting the save on the cartridge.", COLOR_BLUE);
    //  "Clear all save data areas?" (clear_save_data_screen.c) and "So it's
    //  BRENDAN?" (main_menu.c) have YES/NO at the top left.
    ConfirmSlotDetector yes(COLOR_RED, ConfirmSlot::YES, ConfirmPosition::TOP_LEFT);
    ConfirmSlotDetector no(COLOR_RED, ConfirmSlot::NO, ConfirmPosition::TOP_LEFT);
    for (int attempt = 0; attempt < 4; attempt++){
        to_title(story);
        //  Title screen: B + SELECT + UP.
        pbf_controller_state(story.context, BUTTON_B | BUTTON_MINUS, DPAD_UP, {0, 0}, {0, 0}, 600ms);
        story.wait(2500ms);
        VideoSnapshot frame = story.snapshot();
        const bool asked = frame && (yes.detect(*frame.frame) || no.detect(*frame.frame));
        if (!asked && attempt < 3){
            story.log("The question to clear the save was not seen, trying again.", COLOR_ORANGE);
            continue;
        }
        //  NO is chosen: UP to YES.
        for (int i = 0; i < 4; i++){
            story.dpad(DPAD_UP, 80ms, 400ms);
            frame = story.snapshot();
            if (!frame || !no.detect(*frame.frame)){
                break;
            }
        }
        story.press(BUTTON_A, 100ms, 300ms);
        //  "Clearing data... Please wait.", then the game starts over.
        story.wait(8000ms);
        break;
    }

    to_title(story);
    //  Without a save the menu is NEW GAME, OPTION.
    if (!enter_load_menu(story.console, story.context)){
        story.log("The menu with NEW GAME was not seen (going on).", COLOR_ORANGE);
    }
    story.dpad(DPAD_DOWN, 80ms, 300ms);
    story.press(BUTTON_A, 100ms, 1500ms);
    if (!set_options(story)){
        options_not_set(story);
    }
    //  Back to NEW GAME, past the message of a dry battery, which comes
    //  again here.
    if (!return_to_load_menu(story.console, story.context)){
        story.log("The menu with NEW GAME was not seen after the options (going on).", COLOR_ORANGE);
    }
    story.press(BUTTON_A, 100ms, 2000ms);

    //  PROF. BIRCH's speech (main_menu.c). A text with a red arrow goes on with
    //  A. One without waits for A too, once it stands: "Are you a boy? Or are
    //  you a girl?" (BOY is chosen), "What's your name?" and "So it's BRENDAN?"
    //  (YES is chosen).
    const ImageFloatBox TEXT_BOX = gba_box(20, 118, 200, 36);
    ImageRGB32 text_before;
    WallClock text_since = current_time();
    bool gender = false;
    bool named = false;
    bool confirmed = false;
    WallClock quiet_since = current_time();
    const WallClock deadline = current_time() + std::chrono::minutes(5);
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(200ms);
            continue;
        }
        const ImageViewRGB32 image = *frame.frame;
        if (words_shown(image, story.game)){
            quiet_since = current_time();
            AdvanceDialogDetector arrow(COLOR_RED);
            if (arrow.detect(image)){
                story.press(BUTTON_A, 100ms, 300ms);
                text_since = current_time();
                continue;
            }
            ImageRGB32 text_now = game_part(image, TEXT_BOX).copy();
            const bool same = text_now.width() == text_before.width() && text_now.height() == text_before.height() &&
                ImageMatch::pixel_RMSD(text_now, text_before) <= 15;
            text_before = std::move(text_now);
            if (!same){
                text_since = current_time();
            }
            if (current_time() - text_since < 1500ms){
                story.wait(250ms);
                continue;
            }
            const std::string text = read_text_box(image, false);
            story.log("Waits for A: \"" + text + "\"");
            if (named){
                confirmed = true;
            }else if (has(text, "girl") || has(text, "name")){
                gender = true;
            }
            story.press(BUTTON_A, 100ms, 800ms);
            text_since = current_time();
            quiet_since = current_time();
            continue;
        }
        //  No text box: the naming screen (after BOY), or the truck at the end.
        if (gender && !confirmed && current_time() - quiet_since >= 2500ms){
            //  START goes to OK. No name typed: the game's own suggestion.
            story.log("Naming screen: no name, so the suggested one. OK.");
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
    story.fail("The new game did not reach the truck in 5 minutes.");
}


}
}
}
