/*  AIPlaysAll Inazuma Eleven: Victory Road
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The programs of Inazuma Eleven: Victory Road, in its own tile
 *  (ClaudePlays::GameOnlyList), next to AI Plays and Macro. All of them are
 *  for playing alone: nothing here is for matches against other people.
 *
 *    - Repeat matches: the same match against the game again and again. The
 *      game's own Commander Mode (d-pad down in a match) plays; since version
 *      6.0.0 of the game it goes through half time by itself and the match can
 *      be played again right after it (Rematch, in Free Matches and in some
 *      battles of Chronicle Mode). The program waits for the end of a match and goes through
 *      the screens after it to the next one. The end is the highlighted
 *      button at the bottom right of the picture, light blue-green up to the
 *      edge (sees_next_button()); or, without looking, a number of minutes.
 *    - Ryry Noodles: the noodle shop in South Cirrus, for the cards. The
 *      order of the presses and the waits are options.
 *    - Hecaton Stairway: the special training on the stairs, for Toughness
 *      beans, the same way.
 *
 *  Where it comes from (CREDITS.md): the order and the times of the noodle
 *  shop and of the stairs from IEVR Helper (veerack, MIT), a program for the
 *  PC; from Arekushi's macro only the idea of waiting for that button,
 *  and what it looks like. Both were made on the PC version.
 *
 *  For the reaction time: nothing here needs a quick answer. The presses go
 *  to the board ahead of time, and the picture is looked at twice a second.
 *
 *  Experimental: not tried on a Switch yet.
 *
 *  The plans, the loop of the matches and the look at the picture have no
 *  controller, and are tested (add_tests_InazumaEleven()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_InazumaEleven_H
#define PokemonAutomation_AIPlaysAll_InazumaEleven_H

#include <cstdint>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{

class ImageViewRGB32;

namespace AIPlaysAll{


//
//  The end of a match, in the picture
//

//  The height of the highlighted button at the bottom right, as a share of
//  the picture's height: the most rows in a row, next to the right edge, that
//  are the light blue-green of it. A sky or a sea that comes down into this
//  part from above does not count. 0: none.
double next_button_height(const ImageViewRGB32& image);

//  Whether that is the button: as high as one, not a whole sea or sky.
bool sees_next_button(const ImageViewRGB32& image);


//
//  One match after the other
//

struct MatchLoopOptions{
    //  Stop at the end of this many matches; 0: never.
    uint32_t matches = 0;
    //  Whether the button is looked for.
    bool look = true;
    //  With the button: the longest a match takes. Without: how long each
    //  match takes.
    uint64_t match_ms = 15 * 60000;
    //  The presses of A from the end of a match to the next one, and the time
    //  between two of them.
    uint32_t presses = 5;
    uint64_t press_ms = 1000;
    //  D-pad down this long after the last A of the screens after a match (so
    //  the loading and the kick-off are in it); 0: never. When it looks for
    //  the button: at least SAME_END_MS, or it could come in those screens.
    uint64_t commander_ms = 0;
};

//  What to do between two looks at the picture. No controller and no clock of
//  its own: next() gets the time.
class MatchLoop{
public:
    enum class Action{
        LOOK,           //  Nothing: look again.
        PRESS_A,
        COMMANDER,      //  D-pad down.
        DONE,           //  The last match is over; its screen is left as it is.
        NO_END,         //  No end of the match was seen, also after pressing A.
        NO_NEXT,        //  The button did not go away.
    };

    explicit MatchLoop(const MatchLoopOptions& options);

    //  "now_ms": since the start. "button": sees_next_button() of the picture
    //  (without looking: false).
    Action next(uint64_t now_ms, bool button);

    //  The matches that are over, and how long the last one took from the
    //  presses before it (the first: from the start of the program).
    uint32_t matches() const{ return m_matches; }
    uint64_t last_match_ms() const{ return m_last_match_ms; }

    //  The button in this many looks in a row: not a flash in a match, and not
    //  a picture halfway a change. The real one waits for A.
    static constexpr uint32_t LOOKS = 4;
    //  A button this soon after the presses is another screen of the end; this
    //  soon after the start, the screens of a match before the program.
    static constexpr uint64_t SAME_END_MS = 45000;
    //  After match_ms without the button: A every NUDGE_EVERY_MS (something
    //  may wait for it), for NUDGE_MS.
    static constexpr uint64_t NUDGE_MS = 60000;
    static constexpr uint64_t NUDGE_EVERY_MS = 3000;
    //  The most presses of A at one end.
    static constexpr uint32_t MOST_PRESSES = 40;

private:
    Action over(uint64_t now_ms);

    MatchLoopOptions m_options;
    //  Going through the screens after a match.
    bool m_ending = false;
    //  In a match: since when.
    uint64_t m_since = 0;
    uint64_t m_last_press = 0;
    uint32_t m_presses = 0;
    //  The looks in a row with the button, up to this one.
    uint32_t m_looks = 0;
    bool m_commander_done = true;
    uint32_t m_matches = 0;
    uint64_t m_last_match_ms = 0;
};


//
//  The plans without looking
//

enum class IeButton : uint8_t{
    A,
    B,
    X,
    Y,
    UP,
};

//  One press of a plan: a button held for "hold_ms", then a pause of
//  "wait_ms".
struct IePress{
    IeButton button;
    uint32_t hold_ms;
    uint32_t wait_ms;
};

//  How long a plan takes, in milliseconds.
uint64_t plan_ms(const std::vector<IePress>& plan);

struct NoodleTiming{
    uint32_t press_ms = 100;        //  how long a press is held
    uint32_t start_presses = 4;     //  A: talk and start the noodle battle
    uint32_t start_ms = 1000;       //  after each of them
    uint32_t load_ms = 5000;        //  until the noodle battle begins
    IeButton button = IeButton::X;  //  the button of the noodles
    uint32_t presses = 8;
    uint32_t every_ms = 1500;       //  after each of them
    uint32_t result_ms = 16000;     //  until the result can be closed
    uint32_t end_presses = 2;       //  A: the result and the cards
    uint32_t end_ms = 1500;         //  after each of them
    uint32_t again_ms = 5000;       //  until the next one can be started
};

//  One round in the noodle shop.
std::vector<IePress> plan_noodles(const NoodleTiming& timing);

//  The presses that start the training on the stairs. The program for the PC
//  that they come from is of November 2025; since January 2026 the game is said
//  to ask whether to start, with the cursor on No. Nobody has told us yet
//  where that question comes, so the user picks the order that fits.
enum class StairsStart : uint8_t{
    PC_2025,        //  A, A, up, A, A
    INSTEAD,        //  The question in place of the last A: A, A, up, A, up, A
    AFTER,          //  The question after it: A, A, up, A, A, up, A
};

//  One round on the Hecaton Stairway: the start, then dash and rest in turn
//  until the top. "load_ms": until the run starts. "rest_ms": until the
//  training can be done again.
std::vector<IePress> plan_stairs(StairsStart start, uint32_t load_ms, uint32_t rest_ms);


void add_tests_InazumaEleven(UnitTestDatabase& database);

//  Adds the section of the game's own programs to its list.
void add_inazuma_eleven_programs(std::vector<PanelEntry>& list);



class IeRepeatMatches_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    IeRepeatMatches_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class IeRepeatMatches : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    IeRepeatMatches();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Without looking there may be no picture at all.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    void only_look(NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope) const;

    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> MATCHES;
    BooleanCheckBoxOption LOOK;
    SimpleIntegerOption<uint16_t> MINUTES;
    SimpleIntegerOption<uint8_t> PRESSES;
    SimpleIntegerOption<uint16_t> COMMANDER_SECONDS;
    BooleanCheckBoxOption ONLY_LOOK;
};



class IeNoodles_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    IeNoodles_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class IeNoodles : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    IeNoodles();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> ROUNDS;
    EnumDropdownOption<IeButton> BUTTON;
    SimpleIntegerOption<uint8_t> PRESSES;
    SimpleIntegerOption<uint16_t> EVERY_MS;
    SimpleIntegerOption<uint8_t> START_PRESSES;
    SimpleIntegerOption<uint16_t> LOAD_MS;
    SimpleIntegerOption<uint16_t> RESULT_MS;
    SimpleIntegerOption<uint8_t> END_PRESSES;
    SimpleIntegerOption<uint16_t> AGAIN_MS;
};



class IeStairs_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    IeStairs_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class IeStairs : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    IeStairs();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  Whatever is on the screen: the program does not look at it.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> ROUNDS;
    EnumDropdownOption<StairsStart> START;
    SimpleIntegerOption<uint16_t> LOAD_MS;
    SimpleIntegerOption<uint16_t> REST_SECONDS;
};



}
}
#endif
