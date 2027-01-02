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
#include "VideoGames/PokemonRSE/Inference/Menus/PokemonRSE_BerryPocketReader.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Navigation.h"
#include "VideoGames/PokemonRSE/PokemonRSE_Settings.h"
#include "PokemonRSE_AutoStoryMenus.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonRSE{


namespace{


//  Red letters (the chosen setting of the option menu) in a box: how much of
//  the box is red, 0 to 1. They are (255, 139, 131) with a shadow of
//  (255, 49, 24), the settings that are not chosen (255, 180, 82) and
//  (197, 123, 0).
double red_part(const ImageViewRGB32& frame, const ImageFloatBox& box){
    ImageViewRGB32 image = game_part(frame, box);
    size_t count = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            uint32_t p = image.pixel(x, y);
            const int r = (int)((p >> 16) & 0xff);
            const int g = (int)((p >> 8) & 0xff);
            const int b = (int)(p & 0xff);
            if (r >= 150 && r - g >= 95 && r - b >= 60){
                count++;
            }
        }
    }
    return (double)count / (double)std::max<size_t>(image.width() * image.height(), 1);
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
int bag_cursor(const ImageViewRGB32& frame, StoryGame game){
    if (game == StoryGame::RUBY_SAPPHIRE){
        return RubyMenus::read_bag_line(frame);
    }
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

//  The pocket with the TMs and HMs is open. "name": what the log says.
bool machines_shown(const ImageViewRGB32& frame, StoryGame game, std::string& name){
    if (game == StoryGame::RUBY_SAPPHIRE){
        const int pocket = RubyMenus::read_bag_pocket(frame);
        name = pocket < 0 ? "not seen" : std::to_string(pocket + 1) + " of 5";
        return pocket == RubyMenus::MACHINES_POCKET;
    }
    name = only_letters(read_dark_text(frame, POCKET_NAME, true));
    //  "TMs & HMs"
    return has(name, "tms") || has(name, "hms");
}
//  The letters of a line of the list.
std::string read_bag_row(const ImageViewRGB32& frame, StoryGame game, int row){
    return read_dark_text(
        frame, game == StoryGame::RUBY_SAPPHIRE ? RubyMenus::bag_machine_name(row) : bag_row(row), true
    );
}

//  In the bag: the pocket with the TMs and HMs, the cursor on "move".
bool find_in_bag(Story& story, const std::string& move){
    for (int pocket = 0; pocket < 6; pocket++){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            continue;
        }
        std::string name;
        const bool machines = machines_shown(*frame.frame, story.game, name);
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
            const int cursor = bag_cursor(*frame.frame, story.game);
            if (cursor < 0){
                story.wait(300ms);
                still++;
                continue;
            }
            int found = -1;
            for (int row = 0; row < BAG_ROWS; row++){
                if (reads_as(read_bag_row(*frame.frame, story.game, row), move)){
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
            const std::string now = read_bag_row(*frame.frame, story.game, cursor);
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
    const bool ruby = story.game == StoryGame::RUBY_SAPPHIRE;
    bool asked = false;
    WallClock last_words = current_time();
    const WallClock deadline = current_time() + 30000ms;
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(200ms);
            continue;
        }
        if (ruby){
            if (RubyMenus::teach_whom_shown(*frame.frame)){
                //  (Also when an A for the words was the YES, because the
                //  question came just then.)
                story.wait(300ms);
                return true;
            }
            const int line = RubyMenus::read_teach_question(*frame.frame);
            if (line >= 0){
                if (line > 0){
                    story.dpad(DPAD_UP, 80ms, 200ms);
                }else{
                    story.press(BUTTON_A, 100ms, 500ms);
                    asked = true;
                }
                last_words = current_time();
                continue;
            }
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
    const char* const ROWS[3] = {"TEXT SPEED", "BATTLE SCENE", "BATTLE STYLE"};
    bool all = true;
    for (int r = 0; r < 3; r++){
        bool done = false;
        for (int tries = 0; tries < 4 && !done; tries++){
            story.wait(300ms);
            VideoSnapshot frame = story.snapshot();
            if (!frame){
                continue;
            }
            const int choice = read_option_choice(*frame.frame, r);
            if (choice < 0 && tries == 0 && r == 0){
                story.log("The option menu was not read (no red choice).", COLOR_ORANGE);
                story.press(BUTTON_B, 100ms, 1500ms);
                return false;
            }
            if (choice == 2){
                done = true;
                break;
            }
            story.dpad(DPAD_RIGHT, 80ms, 250ms);
        }
        story.log(std::string("Option ") + ROWS[r] + (done ? ": set." : ": not read."), done ? COLOR_BLUE : COLOR_ORANGE);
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



int read_option_choice(const ImageViewRGB32& frame, int row){
    const double y = 42 + 16 * row;
    const double parts[3] = {
        red_part(frame, gba_box(118, y, 30, 12)),
        red_part(frame, gba_box(150, y, 32, 12)),
        red_part(frame, gba_box(186, y, 30, 12)),
    };
    const int best = (int)(std::max_element(parts, parts + 3) - parts);
    for (int c = 0; c < 3; c++){
        if (c != best && 2 * parts[c] > parts[best]){
            return -1;
        }
    }
    return parts[best] >= 0.05 ? best : -1;
}


namespace RubyMenus{

int read_bag_pocket(const ImageViewRGB32& frame){
    if (!bag_list_shown(frame)){
        return -1;
    }
    //  DrawPocketIndicatorDots(): five tiles from (5, 9) on. The dot of the open
    //  pocket has 4 x 4 pixels, red (255,0,0) in the boy's bag and blue
    //  (106,180,213) in the girl's (graphics/interface/bag_screen_male.pal and
    //  _female.pal), the others 2 x 2 yellow ones. Around them is that blue, and
    //  a darker one, in the boy's bag, and pink in the girl's.
    int found = -1;
    for (int pocket = 0; pocket < 5; pocket++){
        const ImageViewRGB32 dot = game_part(frame, gba_box(42.5 + 8 * pocket, 75.5, 3, 3));
        size_t red = 0;
        size_t blue = 0;
        for (size_t y = 0; y < dot.height(); y++){
            for (size_t x = 0; x < dot.width(); x++){
                const uint32_t p = dot.pixel(x, y);
                const int r = (int)((p >> 16) & 0xff);
                const int g = (int)((p >> 8) & 0xff);
                const int b = (int)(p & 0xff);
                red += r >= 170 && r - g >= 90 && r - b >= 90 ? 1 : 0;
                blue += r >= 75 && g >= 150 && b - r >= 60 && g - r >= 40 ? 1 : 0;
            }
        }
        if (2 * std::max(red, blue) < dot.width() * dot.height()){
            continue;
        }
        if (found >= 0){
            return -1;
        }
        found = pocket;
    }
    return found;
}
int read_bag_line(const ImageViewRGB32& frame){
    return bag_list_shown(frame) ? StoryBattleScreen::read_outline_line(frame, 112, 16, 120, BAG_ROWS) : -1;
}
ImageFloatBox bag_machine_name(int row){
    //  sub_80A4548(): the name from x 136 on, "x 1" up to 232. Without the lines
    //  of the outline: its first and last row, and the column at x 232.
    return gba_box(135, 17 + 16 * row, 96, 14);
}
int read_teach_question(const ImageViewRGB32& frame){
    return StoryBattleScreen::read_outline_line(frame, 64, 64, 40, 2);
}
bool teach_whom_shown(const ImageViewRGB32& frame){
    //  (Not the text box of the bag, which is white there too.)
    return !words_shown(frame, StoryGame::RUBY_SAPPHIRE) &&
        StoryBattleScreen::read_window_words(frame, 0, 16, 23, 19).shown;
}

BirchScreen read_birch(const ImageViewRGB32& frame, int& line){
    using StoryBattleScreen::read_outline_line;
    line = -1;
    const StoryBattleScreen::WindowWords words = StoryBattleScreen::read_window_words(frame, 2, 13, 27, 18);
    if (!words.shown){
        return BirchScreen::NONE;
    }
    line = read_outline_line(frame, 24, 40, 40, 2);
    if (line >= 0){
        return BirchScreen::BOY_GIRL;
    }
    line = read_outline_line(frame, 24, 16, 72, 5);
    if (line >= 0){
        return BirchScreen::NAMES;
    }
    line = read_outline_line(frame, 24, 16, 40, 2);
    if (line >= 0){
        return BirchScreen::YES_NO;
    }
    return words.arrow ? BirchScreen::WORDS_WAIT : BirchScreen::WORDS;
}

}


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
                learned = run_story_learn(
                    story.console, story.context, starter, memory, move, story.game
                ) == StoryLearnEnd::LEARNED;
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
            //  CONTINUE, NEW GAME, OPTION. A save that has had them also has
            //  MYSTERY EVENTS (Ruby and Sapphire, main_menu.c) or MYSTERY GIFT
            //  and MYSTERY EVENTS (Emerald) before OPTION, which is always the
            //  last row. The cursor stops there: DOWN once too often is no harm.
            for (int i = 0; i < 4; i++){
                story.dpad(DPAD_DOWN, 80ms, 300ms);
            }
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


namespace{

//  PROF. BIRCH's speech in Emerald (main_menu.c). A text with a red arrow goes
//  on with A. One without waits for A too, once it stands: "Are you a boy? Or
//  are you a girl?" (BOY is chosen), "What's your name?" and "So it's BRENDAN?"
//  (YES is chosen).
void emerald_birch(Story& story){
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
        if (words_shown(image, StoryGame::EMERALD)){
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

//  Ruby and Sapphire: his words are in a window in the player's frame, and his
//  questions are lists with the red outline: BOY / GIRL, NEW NAME and four
//  names, YES / NO. A text that waits for a button shows the red arrow; the
//  others go on, or open their list, by themselves (main_menu.c,
//  Task_NewGameSpeech1() to 33). B reads on: it does nothing in BOY / GIRL, and
//  where it comes just as another list opens, he asks BOY / GIRL once more.
void ruby_birch(Story& story){
    using RubyMenus::BirchScreen;
    bool spoken = false;
    bool confirmed = false;
    BirchScreen last = BirchScreen::NONE;
    WallClock screen_since = current_time();
    const WallClock deadline = screen_since + std::chrono::minutes(5);
    while (current_time() < deadline){
        VideoSnapshot frame = story.snapshot();
        if (!frame){
            story.wait(200ms);
            continue;
        }
        int line = -1;
        const BirchScreen screen = RubyMenus::read_birch(*frame.frame, line);
        const WallClock now = current_time();
        if (screen != last){
            last = screen;
            screen_since = now;
        }
        switch (screen){
        case BirchScreen::NONE:
            if (confirmed && now - screen_since >= 4000ms){
                story.log("In the moving truck.");
                return;
            }
            if (spoken && !confirmed && now - screen_since >= 2500ms){
                //  NEW NAME was chosen after all: START goes to OK, and no
                //  name typed keeps the first one of the list.
                story.log("Naming screen: no name, so the suggested one. OK.");
                story.press(BUTTON_PLUS, 100ms, 500ms);
                story.press(BUTTON_A, 100ms, 2000ms);
                screen_since = current_time();
            }
            break;
        case BirchScreen::WORDS:
            //  They are printed, or the cry of AZURILL is awaited: 5 seconds
            //  at most.
            spoken = true;
            if (now - screen_since >= 8000ms){
                //  A list whose cursor is not seen. A takes its first line.
                story.log("PROF. BIRCH waits for something that was not read: A.", COLOR_ORANGE);
                story.press(BUTTON_A, 100ms, 500ms);
                screen_since = current_time();
            }
            break;
        case BirchScreen::WORDS_WAIT:
            spoken = true;
            story.press(BUTTON_B, 100ms, 200ms);
            break;
        case BirchScreen::BOY_GIRL:
            confirmed = false;
            if (line > 0){
                story.dpad(DPAD_UP, 80ms, 1000ms);      //  (MAY goes, BRENDAN comes.)
                break;
            }
            story.log("PROF. BIRCH: BOY.");
            story.press(BUTTON_A, 100ms, 500ms);
            break;
        case BirchScreen::NAMES:
            if (line == 0){
                story.dpad(DPAD_DOWN, 80ms, 200ms);
                break;
            }
            story.log("PROF. BIRCH: name " + std::to_string(line) + " of the list.");
            story.press(BUTTON_A, 100ms, 500ms);
            break;
        case BirchScreen::YES_NO:
            if (line > 0){
                story.dpad(DPAD_UP, 80ms, 200ms);
                break;
            }
            story.log("PROF. BIRCH: YES.");
            story.press(BUTTON_A, 100ms, 500ms);
            confirmed = true;
            break;
        }
        story.wait(100ms);
    }
    story.fail("The new game did not reach the truck in 5 minutes.");
}

}   //  namespace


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

    if (story.game == StoryGame::RUBY_SAPPHIRE){
        ruby_birch(story);
    }else{
        emerald_birch(story);
    }
}


}
}
}
