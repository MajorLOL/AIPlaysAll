/*  AIPlaysAll New Pokemon Snap: photos of a course, again and again
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  New Pokemon Snap has a tile of its own (ClaudePlays::GameOnlyList), next to
 *  AI Plays and Macro, with one program: Photo rounds.
 *
 *  The NEO-ONE drives a course by itself, so a rhythm is enough: look to a
 *  side, take some photos, look to the next side. A round:
 *
 *    1. The course: the photos, spread over its length (plan_course()).
 *    2. The end: the memory of the camera holds 72 photos, and a course ends
 *       at once when it is full. So a few photos more than fit always end the
 *       course, wherever it is (part of plan_course()).
 *    3. Professor Mirror: MINUS picks the photos (the game's own Auto Select),
 *       a button hands them in, and A goes through what the professor says
 *       (plan_hand_in()).
 *    4. The next course: A, which picks what the cursor of the game is still
 *       on; or a macro that the user recorded, from the camp to the course.
 *
 *  A picture is not needed. With one, the program stops when it does not look
 *  like a course: on a course every new side is another picture altogether,
 *  in a menu only a cursor moves (CourseLook).
 *
 *  For the reaction time: nothing here needs a quick answer.
 *
 *  Experimental: made from guides, not tried on a Switch. The guides do not
 *  say which button hands in the photos, nor how long a course takes: both
 *  are options.
 *
 *  The plans and CourseLook have no controller and no clock, and are tested
 *  (add_tests_PokemonSnap()).
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonSnap_H
#define PokemonAutomation_AIPlaysAll_PokemonSnap_H

#include <stdint.h>
#include <vector>
#include "Common/Cpp/Options/BooleanCheckBoxOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/SimpleIntegerOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "NintendoSwitch/NintendoSwitch_SingleSwitchProgram.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


enum class SnapButton : uint8_t{
    NONE,       //  Only the wait.
    A,
    B,
    X,
    Y,
    MINUS,
    PLUS,
    UP,
    DOWN,
    LEFT,
    RIGHT,
};

//  A button held for "hold_ms", then a pause of "wait_ms".
struct SnapPress{
    SnapButton button;
    uint32_t hold_ms;
    uint32_t wait_ms;
};
uint64_t plan_ms(const std::vector<SnapPress>& plan);

enum class SnapView : uint8_t{
    AHEAD,
    SIDES,      //  Left, ahead, right, ahead.
    AROUND,     //  Ahead, right, behind, left.
};

enum class SnapThrow : uint8_t{
    NOTHING,
    FLUFFRUIT,      //  B
    ORB,            //  Y, an Illumina Orb
};

struct SnapCourse{
    uint32_t seconds = 240;         //  the photos are spread over this
    uint32_t photos = 66;           //  in that time
    uint32_t photos_a_side = 2;     //  before it looks to the next side
    SnapView view = SnapView::SIDES;
    SnapThrow thrown = SnapThrow::NOTHING;      //  once for each side
    bool scan = false;                          //  once for each side
};

//  The photos that fit on the camera; the course ends when it is full.
constexpr uint32_t SNAP_MEMORY = 72;
//  How many more than that are pressed, for the ones that did not count.
constexpr uint32_t SNAP_EXTRA = 8;

//  The course, a part for each side: the turn, the throw, the scan and the
//  photos. The last part is the presses that fill the memory, without the
//  turns. The parts together, without the last, take "seconds" (more, when
//  the photos do not fit in it).
std::vector<std::vector<SnapPress>> plan_course(const SnapCourse& course);

//  From the end of the course until the camp: the screen has to come, MINUS,
//  the button that hands in (NONE: no such press), and A until "seconds" are
//  over.
std::vector<SnapPress> plan_hand_in(uint32_t load_ms, SnapButton hand_in, uint32_t seconds);


//  Whether the time on the course looked like a course. Tell it of a picture
//  after each turn.
class CourseLook{
public:
    //  "changed": the places that changed since the last side
    //  (changed_places() of AIPlaysAll_StillPicture.h).
    void side(size_t changed);

    //  At least a quarter of the sides were another picture. With fewer than
    //  8 sides: always true.
    bool was_a_course() const;

    uint32_t sides() const{ return m_sides; }
    uint32_t others() const{ return m_others; }

private:
    uint32_t m_sides = 0;
    uint32_t m_others = 0;
};


void add_tests_PokemonSnap(UnitTestDatabase& database);

//  Adds the section of the game's own programs to its list.
void add_pokemon_snap_programs(std::vector<PanelEntry>& list);



class SnapPhotoRounds_Descriptor : public NintendoSwitch::SingleSwitchProgramDescriptor{
public:
    SnapPhotoRounds_Descriptor();

    struct Stats;
    virtual std::unique_ptr<StatsTracker> make_stats() const override;
    virtual std::unique_ptr<GameConsole::ConsoleProgramInstance> make_instance(
        GameConsole::ConsoleSystemSession& system
    ) const override;
};

class SnapPhotoRounds : public NintendoSwitch::SingleSwitchProgramInstance{
public:
    SnapPhotoRounds();

    virtual void program(
        NintendoSwitch::SingleSwitchProgramEnvironment& env, CancellableScope& scope
    ) override;
    //  It also works without a picture.
    virtual void start_program_border_check(
        VideoStream& stream,
        FeedbackType feedback_type
    ) override{}

private:
    StaticTextOption HOW_TO;
    SimpleIntegerOption<uint16_t> ROUNDS;
    SimpleIntegerOption<uint16_t> COURSE_SECONDS;
    SimpleIntegerOption<uint8_t> PHOTOS;
    EnumDropdownOption<SnapView> VIEW;
    SimpleIntegerOption<uint8_t> PHOTOS_A_SIDE;
    EnumDropdownOption<SnapThrow> THROW;
    BooleanCheckBoxOption SCAN;
    EnumDropdownOption<SnapButton> HAND_IN;
    SimpleIntegerOption<uint16_t> EVALUATION_SECONDS;
    StringOption START_MACRO;
    BooleanCheckBoxOption LOOK;
};



}
}
#endif
