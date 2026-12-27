/*  AIPlaysAll Wake or Restart the Switch
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A player who is away from home: the Switch sleeps, or a game hangs, and
 *  nobody can press a button. This program looks at the picture and does the
 *  least that helps, one step at a time:
 *
 *    - no picture: HOME, a few times;
 *    - the picture comes back: B three times, for the lock screen;
 *    - a picture that stands still: HOME, then B or A (a message of the
 *      console), then HOME again;
 *    - the HOME menu: that is where a player can go on. When asked for, the game
 *      is closed and started again, with the functions that all programs use
 *      (NintendoSwitch_GameEntry.h);
 *    - nothing of this helps: it stops with an error that says what does. The
 *      message of that error (Discord) has a picture.
 *
 *  What it cannot do, and says:
 *
 *    - Wake a console with an ordinary board. A sleeping Switch only listens to
 *      a controller that is paired with it, which sends a special message; the
 *      firmware of Pokemon Automation does not have that message (their
 *      Controller Guide says so), and controllers of other makers on a cable do
 *      not wake it either. HOME is pressed here all the same: a game on a black
 *      screen looks like a console that sleeps, and a console that somebody
 *      else wakes is then taken along at once.
 *      A Switch 2 can be woken: by HOME, when the board that plays has the
 *      firmware of "Wireless Switch 2 Board" (AIPlaysAll_Switch2Wireless.h: one
 *      short press calls the console for 20 seconds), or with a second board,
 *      "Wake the Switch 2" (AIPlaysAll_SwitchWake.h).
 *    - Restart the console itself. A controller only reaches Sleep Mode; Restart
 *      is behind its power button, and one that hangs needs that button held.
 *
 *  A console that sleeps takes no buttons: the board then never says that one
 *  is done. So each press here has a limit, and is taken back after it. (Without
 *  that the program would wait for ever, and ButtonWatch would end it with
 *  another message.)
 *
 *  Experimental: only tried with a made-up console and drawn screens.
 *
 *  WakePlan, the rules, has no controller and no clock, and is tested
 *  (add_tests_WakeOrRestart()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_WakeOrRestart_H
#define PokemonAutomation_AIPlaysAll_WakeOrRestart_H

#include <stdint.h>
#include <string>
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Notifications/EventNotificationsTable.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{


//
//  The rules
//

enum class WakeTask{
    WAKE,               //  Only wake it, or get out of a game that hangs.
    WAKE_AND_RESTART,   //  And start the game again.
    RESTART,            //  Start the game again, on a console that is awake.
};

//  What the picture shows.
enum class WakePicture{
    NOTHING,            //  No picture, black, or what a capture card shows without one.
    STILL,
    MOVING,
    HOME_MENU,
};

enum class WakeStep{
    LOOK,               //  Nothing now: look again.
    PRESS_HOME,
    PRESS_B,            //  Three times: the lock screen.
    PRESS_A,            //  Once: a message that only has OK.
    RESTART_GAME,       //  From the HOME menu. The last step.

    //  The end:
    AWAKE,              //  A player can go on.
    NO_PICTURE,         //  Asleep, off, or black for good.
    STUCK,              //  A picture that stands still, whatever is pressed.
    NO_HOME_MENU,       //  It moves, but HOME does not lead to the HOME menu.
};

class WakePlan{
public:
    //  "try_ms": how long to try, on each of the two: a console without a
    //  picture, and one with a picture that does not get to the HOME menu.
    WakePlan(WakeTask task, uint64_t try_ms);

    //  "now_ms": since the start.
    WakeStep next(uint64_t now_ms, WakePicture picture);

    //  The picture was gone, HOME was pressed, and then it was there.
    bool came_back() const{ return m_came_back; }
    uint32_t home_presses() const{ return m_presses_dark + m_presses; }

    //  A game that loads or fades is black for a moment.
    static constexpr uint64_t DARK_MS = 5000;
    //  A menu or a talk of a game stands still too.
    static constexpr uint64_t STILL_MS = 6000;
    //  After HOME: how long the console may take. A TV or a capture card needs
    //  some seconds for a picture that comes back.
    static constexpr uint64_t WAKE_WAIT_MS = 10000;
    static constexpr uint64_t WAKE_WAIT_LATER_MS = 30000;
    static constexpr uint64_t HOME_WAIT_MS = 6000;
    static constexpr uint64_t UNLOCK_WAIT_MS = 3000;
    //  The least presses of HOME before it says that nothing helps.
    static constexpr uint32_t LEAST_PRESSES = 4;

private:
    WakeStep dark(uint64_t now_ms);
    WakeStep with_picture(uint64_t now_ms, bool moves);

    WakeTask m_task;
    uint64_t m_try_ms;

    bool m_started = false;
    bool m_dark = false;
    uint64_t m_since = 0;           //  dark, or not
    uint64_t m_still_since = 0;
    uint64_t m_wait_until = 0;      //  what the last press did has to show first

    uint32_t m_presses_dark = 0;    //  HOME without a picture,
    uint64_t m_dark_start = 0;      //  and the first of them
    bool m_came_back = false;
    bool m_unlocked = false;        //  B was pressed for the lock screen

    uint32_t m_presses = 0;         //  HOME on a picture,
    uint64_t m_picture_start = 0;   //  and the first of them
    bool m_cleared = false;         //  B or A was pressed before the next HOME
    bool m_moved = false;           //  it moved since the first of them
};


//
//  The picture
//

//  No picture of a console: none at all, black, colour bars, or one colour with
//  at most a small text or icon on it ("No signal").
bool is_no_picture(const ImageViewRGB32& screen);


//
//  What is said at the end
//

enum class WakeConsole{
    UNKNOWN,
    SWITCH1,
    SWITCH2,
    SWITCH2_BOARD_WAKES,    //  The board has the firmware of "Wireless Switch 2 Board".
};

//  The error for NO_PICTURE, STUCK and NO_HOME_MENU. "taken": the console took
//  the last button.
std::string wake_error(WakeStep end, WakeTask task, WakeConsole console, bool taken, uint32_t home_presses);


void add_tests_WakeOrRestart(UnitTestDatabase& database);


//
//  The program
//

class WakeOrRestart_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    WakeOrRestart_Descriptor();
};

class WakeOrRestart : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    using Descriptor = WakeOrRestart_Descriptor;
    WakeOrRestart();

    //  A picture is what this program may have to wait for.
    virtual void run_start_program_checks(const ProgramDescriptor& descriptor, ProgramEnvironment& env) override;
    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env,
        NintendoSwitch::ProControllerContext& context
    ) override;

private:
    void restart_game(
        NintendoSwitch::SingleSwitchProgramEnvironment& env,
        NintendoSwitch::ProControllerContext& context
    );

    StaticTextOption HOW_TO;
    EnumDropdownOption<WakeTask> TASK;
    SimpleIntegerOption<uint16_t> MINUTES;
    SimpleIntegerOption<uint8_t> GAME_SLOT;
    SimpleIntegerOption<uint8_t> USER_SLOT;
    EventNotificationsOption NOTIFICATIONS;
};


}
}
#endif
