/*  AIPlaysAll: tester pictures, kept as tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A fault a tester sent in (an ErrorDumps picture, a frame of a debug
 *  report's video) becomes a test, so that the fix stays fixed: every build
 *  runs the program's own readers on the picture again and checks they read
 *  what a person saw on it. The frame replay (AIPlaysAll_FrameReplay.h) does
 *  the same for a few seconds of frames and a watcher; this is for one frame
 *  and the readers.
 *
 *  A case is a JSON file in the repository's folder TesterPictures (next to
 *  Source), any sub folder:
 *      {
 *          "why":       "what went wrong, and in which build",
 *          "from":      "who sent it and when (no names of testers who did
 *                        not ask for it: 'external tester, Discord')",
 *          "fixed_in":  "#273",
 *          "picture":   "save-question.png",
 *          "checks": {
 *              "frlg_yes_arrow": true,
 *              "frlg_fight_moves": ["GROWL", "TACKLE", "", ""]
 *          }
 *      }
 *  "picture" is a file next to the JSON, or "CommandLineTests/<path>": a
 *  picture of Pokemon Automation's test repository (the one CI checks out),
 *  without copying it. Without "picture", the JSON's own name with .png,
 *  .jpg or .jpeg is taken. The picture is a whole capture frame, as the
 *  program got it (16:9, the game screen where the console puts it), not a
 *  screenshot of the program's window.
 *
 *  The checks (each one what the program itself uses):
 *      black_screen            BlackScreenDetector                 true/false
 *      frlg_white_dialog       AdvanceWhiteDialogDetector          true/false
 *      frlg_selection_dialog   SelectionDialogDetector             true/false
 *      frlg_yes_arrow          the arrow on YES of a YES/NO box    true/false
 *                              (story_save() waits for it)
 *      frlg_no_arrow           the arrow on NO                     true/false
 *      frlg_battle_menu        BattleMenuDetector (FIGHT/BAG/...)  true/false
 *      frlg_battle_dialog      AdvanceBattleDialogDetector         true/false
 *      frlg_battle_text_box    BattleTextBoxDetector               true/false
 *      frlg_option_menu        read_option_value() (English)
 *                              {"text_speed": "slow|mid|fast",
 *                               "battle_scene": "on|off",
 *                               "battle_style": "shift|set"}, any of the three
 *      frlg_fight_moves        read_fight_menu_move(), 4 slots     ["GROWL", ...]
 *                              ("" = nothing read, "*" = not checked)
 *      frlg_bag_text           read_story_bag_text() (English): the words
 *                              that must be in it, lower case      ["a very", ...]
 *  Pokemon GO (the readers of the bot of the phone, on a screenshot of the
 *  phone, upright, as the bot keeps it in PokemonGo/pictures/), each
 *  true/false:
 *      go_map                  Loop::map_visible(): the map
 *      go_encounter            Throw::in_encounter(): the catch screen
 *      go_dimmed               Lock::is_dimmed(): the game's own dim lock
 *      go_stop_spun            Map::ring_spun(): a PokeStop already spun
 *      go_bag_full             Map::bag_full(): "Your Item Bag is full."
 *      go_gift_screen          Gifts::is_gift_screen(): a gift's screen
 *      go_quest_gold           Quests::quest_gold(): the quest button gold
 *      go_versus               Vision::is_versus(): the VS of a battle
 *      go_fight_hud            Vision::hud_visible(): the fight's name boxes
 *  An unknown check, a case without checks or a picture that is not there
 *  fails, so that a mistake in a case is not a silent pass.
 *
 *  Each case is its own unit test, "AIPlaysAll::TesterPictures - <file>",
 *  run with --command-line-test-mode (in CI after Pokemon Automation's
 *  tests). How to add one: TesterPictures/README.md.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_TesterPictures_H
#define PokemonAutomation_AIPlaysAll_TesterPictures_H

#include <string>
#include <vector>
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  The names of the checks, in the order above.
const std::vector<std::string>& tester_picture_checks();

//  Runs check "check" on "frame" and compares with "expected" (its value in
//  the case, e.g. true or ["GROWL", "*", "", "*"]): empty if it reads as
//  expected, else what it read.
std::string run_tester_picture_check(
    Logger& logger, const ImageViewRGB32& frame,
    const std::string& check, const JsonValue& expected
);

//  A case file (above): empty if every check came out as expected, else why
//  not, check after check. "skipped" (if given) is set when the case cannot
//  run here: its picture is in Pokemon Automation's test repository, which
//  is not next to the program (it is in CI).
std::string run_tester_picture_case(Logger& logger, const std::string& json_file, bool* skipped = nullptr);

//  The folder of the cases: "TesterPictures" in the working folder or one of
//  the four above it, or the environment's AIPLAYSALL_TESTER_PICTURES. Empty
//  if there is none.
std::string find_tester_pictures();


//  One unit test per case in the folder, and one that checks the checks
//  themselves on made-up frames.
void add_tests_TesterPictures(UnitTestDatabase& database);


}
}
#endif
