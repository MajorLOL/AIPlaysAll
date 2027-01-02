/*  AIPlaysAll Error Help
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A program stopped by an error: what is wrong, in plain words, and what to do
 *  about it, in short steps with a picture (AIPlaysAll_ErrorPictures.h). The
 *  error itself is written for who makes the program ("enter_menu(): No
 *  recognized state after 5 minutes."), and a tester had to send a log to hear
 *  that the cable was loose.
 *
 *  The errors that are known come from the logs of testers and from the source.
 *  Another one gets what fits its kind:
 *
 *    - the setup (UserSetupError): its own words say what to do, so those are
 *      the step;
 *    - the game: it was not where the program expected it;
 *    - the program itself: start it again, and report it.
 *
 *  No window and no setting is needed for this, so that the message in the
 *  corner of the screen, Discord and the test log say the same.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_ErrorHelp_H
#define PokemonAutomation_AIPlaysAll_ErrorHelp_H

#include <string>
#include <utility>
#include <vector>
#include <QString>
#include <QStringList>
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


//  What the picture of a help shows. All drawn by this program: no pictures of games.
enum class HelpPicture{
    CARD_CABLE,         //  the USB cable of the capture card is out
    CARD_TAKEN,         //  two programs want the capture card
    NO_PICTURE,         //  from console to capture card to computer: look at both cables
    BLACK_PICTURE,      //  the console sleeps, or its HDMI cable is out
    SCREEN_SIZE,        //  a picture with a black edge, to 100%
    RESOLUTION,         //  a picture that is too small
    SOUND,
    PHONE_ALLOW,        //  the question on the phone
    PHONE_CABLE,
    PHONE_SETTING,      //  a switch in the settings of the phone
    PHONE_LOCK,
    WIRED_SETTING,      //  the switch in the settings of the console
    GRIP_ORDER,         //  the screen on which a console pairs
    JOYCONS_OFF,
    BOARD_COMPUTER,     //  the cable between the board and the computer
    BOARD_CONSOLE,      //  the cable between the board and the console
    BOARD_RESET,        //  its reset button
    BOARD_TAKEN,        //  two programs want the board
    CONTROLLER,         //  another kind of controller
    OPTIONS,            //  something in the options of the program
    HOME_MENU,
    EMULATOR,
    CLOCK,
    DS3_LIGHT,          //  a 3DS of which the light flashes
    NETWORK,            //  a console over the network
    INTERNET,
    DISK,
    AI_KEY,
    TEAM,
    BAG,
    BOX,
    SAVE,
    LANGUAGE,
    IN_THE_WAY,         //  something stands in the way
    GAME,               //  a menu is open over the game
    GRAPHICS_CARD,
    PROGRAM,            //  AIPlaysAll itself
    COUNT,
};

//  Of which kind a failure is, when its words are not known.
enum class FailureKind{
    UNKNOWN,
    SETUP,      //  something to set or to do first: the error says what
    GAME,       //  the program did not see what it expected
    PROGRAM,    //  a fault in the program
};

struct ErrorHelp{
    QString id;             //  For the tests and the logs; the same in every language.
    QString title;          //  What is wrong.
    QStringList steps;      //  What to do, in order.
    HelpPicture picture = HelpPicture::GAME;
    //  Of the game itself: the picture of the console says more than a drawing.
    bool in_game = false;
    //  The error was recognized; false: by its kind alone.
    bool known = false;
    //  A step is the error itself: it need not be shown again.
    bool own_words = false;
};


//  ProgramSession says of a failure which kind it is, before anybody asks for its help.
void note_failure(const std::string& error, FailureKind kind);

//  In the language of the interface. "by_itself": the program starts again
//  without a press of Start, so that is not one of the steps.
ErrorHelp error_help(const QString& error, bool by_itself = false);
//  In English, for a message that goes out (Discord) and for a log.
ErrorHelp error_help_english(const QString& error);

//  The step about the button Report on GitHub, as it is in the steps.
QString report_step();
//  The steps as one text, "1. ... 2. ...".
QString help_steps_text(const ErrorHelp& help);
//  For a message that goes out: {"What to do:", ...}; empty text when the error was not recognized.
std::pair<std::string, std::string> help_field(const std::string& error);
extern const char* const HELP_FIELD;

//  Every error that is known: its id and an example of its words. For the
//  tests: each help has to fit on the card in each language.
std::vector<std::pair<QString, QString>> error_help_examples();


void add_tests_ErrorHelp(UnitTestDatabase& database);


}
}
#endif
