/*  AIPlaysAll Macro Share
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Macros for others: one file with everything that the program Macro
 *  (AIPlaysAll_Macro.h) needs to play a macro, or the table "Steps with
 *  pictures", on another computer: the macros, the pictures it looks for and
 *  the settings of the page. This file has the format, what is allowed in it
 *  and how it is added; the buttons and panels are in
 *  AIPlaysAll_MacroSharePanel.h.
 *
 *  The file is JSON, "<title>.macro.json":
 *
 *    "aiplaysall_macro": 1               the version of the format
 *    "title", "about", "author"          for people
 *    "game", "console"                   the list it was made in
 *    "play": "what" ("macro" or "steps"), "name", "rounds", "pause_ms",
 *        "speed", "until" ("rounds" or "goal"), "difference", "steps"
 *    "macros": "name", "controller_class", "history" (as in the file that
 *        Record writes)
 *    "pictures": "name", "screen_width", "screen_height", "x", "y", "width",
 *        "height" (the part that counts) and "png" (base64)
 *
 *  Of a picture only the part that counts is in the file, and no larger than
 *  it takes to compare: the rest of the screen never leaves the computer.
 *  Where it is added, the rest is black.
 *
 *  A file comes from a stranger. So every step is read as the buttons and
 *  sticks of a Switch pad and written anew, the names become file names by
 *  macro_file_name(), nothing that is there is ever written over, and
 *  recordings of a keyboard (the iPhone) are refused both ways: a keyboard
 *  can type anything, and what was typed while it recorded is in them.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_MacroShare_H
#define PokemonAutomation_AIPlaysAll_MacroShare_H

#include <string>
#include <utility>
#include <vector>
#include <QByteArray>
#include <QString>
#include "Common/Cpp/Json/JsonArray.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "Controllers/ControllerTypes.h"
#include "AIPlaysAll_MacroSteps.h"

namespace PokemonAutomation{

class Logger;

namespace AIPlaysAll{


//  The settings of the page of Macro that a shared file carries.
struct MacroPage{
    enum class What{
        MACRO,      //  "Play": one macro.
        STEPS,      //  "Play the steps with pictures": the table.
    };
    What what = What::MACRO;
    //  "Name of the macro": the macro to play, and the goal picture.
    std::string name;
    //  False: a file of Record, that has no settings of a page. The rest is then
    //  left as it is on the page.
    bool has_settings = true;
    uint32_t rounds = 1;
    uint32_t pause_ms = 0;
    uint32_t speed = 100;
    //  Stop as soon as the screen looks like the goal picture.
    bool until_goal = false;
    uint32_t difference = 10;
    std::vector<MacroStep> steps;
};

struct SharedMacro{
    std::string name;
    ControllerClass controller = ControllerClass::NintendoSwitch_ProController;
    JsonArray history;
    //  How long it takes at 100%.
    uint64_t ms = 0;
    //  The buttons it presses, by the names of the Switch, each once.
    std::vector<std::string> buttons;
};

struct SharedPicture{
    std::string name;
    //  The size of the picture of the whole screen, and the part that counts.
    size_t screen_width = 0;
    size_t screen_height = 0;
    ImageFloatBox part{0, 0, 1, 1};
    //  That part.
    ImageRGB32 cut;

    //  The picture of the whole screen: black around the part.
    ImageRGB32 screen() const;
};

struct MacroShare{
    QString title;
    QString about;
    QString author;
    QString game;
    std::string console;
    MacroPage page;
    std::vector<SharedMacro> macros;
    std::vector<SharedPicture> pictures;
};

//  The most of the texts, in characters.
constexpr int MACRO_SHARE_TITLE = 80;
constexpr int MACRO_SHARE_ABOUT = 2000;
constexpr int MACRO_SHARE_AUTHOR = 40;


//  Collects what "page" needs from the folder of the macros: "out" gets the
//  page, the macros and the pictures. Returns what is wrong, for the user:
//  empty when nothing is.
QString collect_macro_share(Logger& logger, const MacroPage& page, MacroShare& out);

//  The goal picture as it goes into a file: only the part that counts, as
//  small as it can be without the comparison noticing.
SharedPicture make_shared_picture(const std::string& name, const ImageViewRGB32& picture, const ImageFloatBox& part);

QByteArray write_macro_share(const MacroShare& share);

//  Reads a file: one of write_macro_share(), or the file of a single macro as
//  Record writes it ("file_name" gives it its name). Returns what is wrong,
//  for the user: empty when nothing is.
QString read_macro_share(const QByteArray& bytes, const QString& file_name, MacroShare& out);
//  Larger files are not read at all.
constexpr qint64 MACRO_SHARE_BYTES = 16 * 1024 * 1024;


struct MacroShareAdded{
    //  Empty: it worked. Otherwise nothing was added.
    QString problem;
    //  The page, with the names that the macros and pictures have here.
    MacroPage page;
    //  What got another name, as there was something else with that name: from, to.
    std::vector<std::pair<std::string, std::string>> renamed;
    size_t macros = 0;
    size_t pictures = 0;
    //  How many of those two were here already, the same.
    size_t same = 0;
};
//  Puts the macros and the pictures in the folder of the macros.
MacroShareAdded add_macro_share(Logger& logger, const MacroShare& share);


void add_tests_MacroShare(UnitTestDatabase& database);



}
}
#endif
