/*  AIPlaysAll New Pokemon Snap: photos of a course, again and again
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "Pokemon/Pokemon_Strings.h"
#include "AIPlaysAll_Macro.h"
#include "AIPlaysAll_StillPicture.h"
#include "AIPlaysAll_PokemonSnap.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


uint64_t plan_ms(const std::vector<SnapPress>& plan){
    uint64_t total = 0;
    for (const SnapPress& press : plan){
        total += (uint64_t)press.hold_ms + press.wait_ms;
    }
    return total;
}

std::vector<std::vector<SnapPress>> plan_course(const SnapCourse& course){
    const uint32_t PRESS = 120;
    const uint32_t TURN = 700;          //  after a turn: the camera moves
    const uint32_t SCAN = 1200;
    const uint32_t THROW = 900;         //  it has to fly
    const uint32_t PHOTO = 480;         //  the least between two photos

    std::vector<SnapButton> sides;
    switch (course.view){
    case SnapView::AHEAD:
        sides = {SnapButton::UP};
        break;
    case SnapView::SIDES:
        sides = {SnapButton::LEFT, SnapButton::UP, SnapButton::RIGHT, SnapButton::UP};
        break;
    case SnapView::AROUND:
        sides = {SnapButton::UP, SnapButton::RIGHT, SnapButton::DOWN, SnapButton::LEFT};
        break;
    }

    const uint32_t photos = std::clamp<uint32_t>(course.photos, 1, SNAP_MEMORY);
    const uint32_t a_side = std::max<uint32_t>(course.photos_a_side, 1);
    std::vector<std::vector<SnapPress>> parts;
    uint32_t taken = 0;
    for (size_t side = 0; taken < photos; side++){
        const uint32_t now = std::min(a_side, photos - taken);
        std::vector<SnapPress> part;
        if (side == 0 || sides.size() > 1){
            part.push_back({sides[side % sides.size()], PRESS, TURN});
        }
        if (course.scan){
            part.push_back({SnapButton::X, PRESS, SCAN});
        }
        if (course.thrown != SnapThrow::NOTHING){
            part.push_back({course.thrown == SnapThrow::ORB ? SnapButton::Y : SnapButton::B, PRESS, THROW});
        }
        //  The photos take what is left of this side's share of the course.
        const uint64_t share = (uint64_t)course.seconds * 1000 * now / photos;
        const uint64_t used = plan_ms(part);
        const uint64_t each = share > used ? (share - used) / now : 0;
        const uint32_t wait = each > PRESS + PHOTO ? (uint32_t)(each - PRESS) : PHOTO;
        for (uint32_t c = 0; c < now; c++){
            part.push_back({SnapButton::A, PRESS, wait});
        }
        parts.push_back(std::move(part));
        taken += now;
    }

    //  The rest of the memory and some more, quickly: the course ends.
    std::vector<SnapPress> last(SNAP_MEMORY + SNAP_EXTRA - photos, SnapPress{SnapButton::A, PRESS, PHOTO});
    parts.push_back(std::move(last));
    return parts;
}

std::vector<SnapPress> plan_hand_in(uint32_t load_ms, SnapButton hand_in, uint32_t seconds){
    const uint32_t PRESS = 120;
    const uint32_t EVERY = 2000;
    std::vector<SnapPress> plan{
        {SnapButton::NONE, 0, load_ms},
        {SnapButton::MINUS, PRESS, 2500},
    };
    if (hand_in != SnapButton::NONE){
        plan.push_back({hand_in, PRESS, 2500});
    }
    for (uint64_t ms = 0; ms < (uint64_t)seconds * 1000; ms += EVERY){
        plan.push_back({SnapButton::A, PRESS, EVERY - PRESS});
    }
    return plan;
}


void CourseLook::side(size_t changed){
    m_sides++;
    m_others += changed >= OTHER_PICTURE ? 1 : 0;
}
bool CourseLook::was_a_course() const{
    return m_sides < 8 || m_others * 4 >= m_sides;
}



namespace{

class Test_PokemonSnap : public UnitTest{
public:
    Test_PokemonSnap()
        : UnitTest("AIPlaysAll::PokemonSnap - the photos of a course, handing them in and what a course looks like")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        auto count = [](const std::vector<std::vector<SnapPress>>& parts, SnapButton button){
            size_t presses = 0;
            for (const std::vector<SnapPress>& part : parts){
                for (const SnapPress& press : part){
                    presses += press.button == button ? 1 : 0;
                }
            }
            return presses;
        };
        //  Without the last part, which only fills the memory.
        auto course_ms = [](const std::vector<std::vector<SnapPress>>& parts){
            uint64_t total = 0;
            for (size_t c = 0; c + 1 < parts.size(); c++){
                total += plan_ms(parts[c]);
            }
            return total;
        };

        {
            const std::vector<std::vector<SnapPress>> parts = plan_course(SnapCourse{});
            check(parts.size() == 34, "66 photos, two for each side, and the end: " + std::to_string(parts.size()));
            check(count(parts, SnapButton::A) == SNAP_MEMORY + SNAP_EXTRA, "more photos than fit, so that the course ends: " +
                std::to_string(count(parts, SnapButton::A)));
            check(count(parts, SnapButton::LEFT) == 9 && count(parts, SnapButton::UP) == 16 && count(parts, SnapButton::RIGHT) == 8,
                "left, ahead, right, ahead");
            check(count(parts, SnapButton::B) + count(parts, SnapButton::Y) + count(parts, SnapButton::X) == 0,
                "nothing is thrown or scanned by itself");
            const uint64_t ms = course_ms(parts);
            check(ms <= 240000 && ms > 239800, "spread over the course: " + std::to_string(ms));
            check(count(parts, SnapButton::PLUS) + count(parts, SnapButton::MINUS) == 0, "no pause on the course");
        }
        {
            SnapCourse course;
            course.seconds = 300;
            course.photos = 72;
            course.photos_a_side = 5;
            course.view = SnapView::AHEAD;
            course.thrown = SnapThrow::FLUFFRUIT;
            course.scan = true;
            const std::vector<std::vector<SnapPress>> parts = plan_course(course);
            check(parts.size() == 16 && count(parts, SnapButton::UP) == 1, "ahead: one turn, at the start");
            check(count(parts, SnapButton::B) == 15 && count(parts, SnapButton::X) == 15, "a fluffruit and a scan for each side");
            check(parts[0].size() == 8 && parts[1].size() == 7 && parts[1][0].button == SnapButton::X &&
                parts[1][1].button == SnapButton::B && parts[1][2].button == SnapButton::A, "scan, throw, then the photos");
            check(parts[14].size() == 4, "the last side has the two photos that are left");
            check(count(parts, SnapButton::A) == SNAP_MEMORY + SNAP_EXTRA && parts[15].size() == SNAP_EXTRA, "and the end");
            const uint64_t ms = course_ms(parts);
            check(ms <= 300000 && ms > 299800, "spread over five minutes: " + std::to_string(ms));
        }
        {
            //  More photos than a short course has time for.
            SnapCourse course;
            course.seconds = 10;
            course.photos = 200;
            course.photos_a_side = 0;
            course.view = SnapView::AROUND;
            course.thrown = SnapThrow::ORB;
            const std::vector<std::vector<SnapPress>> parts = plan_course(course);
            check(parts.size() == SNAP_MEMORY + 1 && count(parts, SnapButton::DOWN) == 18 && count(parts, SnapButton::Y) == SNAP_MEMORY,
                "one photo for each side, and never more than fit");
            check(parts[0].back().wait_ms == 480, "never faster than the camera");
        }

        const std::vector<SnapPress> hand_in = plan_hand_in(10000, SnapButton::PLUS, 90);
        check(hand_in.size() == 48 && hand_in[0].button == SnapButton::NONE && hand_in[0].wait_ms == 10000 &&
            hand_in[1].button == SnapButton::MINUS && hand_in[2].button == SnapButton::PLUS && hand_in[3].button == SnapButton::A,
            "MINUS, PLUS, then A");
        check(plan_ms(hand_in) == 10000 + 2 * 2620 + 90000, "the time until the camp: " + std::to_string(plan_ms(hand_in)));
        check(plan_hand_in(10000, SnapButton::NONE, 90).size() == 47, "without a button to hand in");

        {
            CourseLook look;
            for (size_t c = 0; c < 7; c++){
                look.side(0);
            }
            check(look.was_a_course(), "too few sides to say anything");
            look.side(20);
            check(!look.was_a_course(), "a cursor that moves is no course");
            look.side(400);
            look.side(576);
            check(!look.was_a_course(), "two other pictures of ten");
            look.side(OTHER_PICTURE);
            check(look.was_a_course() && look.sides() == 11 && look.others() == 3, "three of eleven are enough");
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PokemonSnap(UnitTestDatabase& database){
    database.add<Test_PokemonSnap>();
}


void add_pokemon_snap_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Photos ----");
    list.emplace_back(std::make_unique<SnapPhotoRounds_Descriptor>());
}



namespace{

void play(ProControllerContext& context, const std::vector<SnapPress>& plan){
    for (const SnapPress& press : plan){
        const Milliseconds hold(press.hold_ms);
        const Milliseconds wait(press.wait_ms);
        switch (press.button){
        case SnapButton::NONE:      pbf_wait(context, wait); break;
        case SnapButton::A:         pbf_press_button(context, BUTTON_A, hold, wait); break;
        case SnapButton::B:         pbf_press_button(context, BUTTON_B, hold, wait); break;
        case SnapButton::X:         pbf_press_button(context, BUTTON_X, hold, wait); break;
        case SnapButton::Y:         pbf_press_button(context, BUTTON_Y, hold, wait); break;
        case SnapButton::MINUS:     pbf_press_button(context, BUTTON_MINUS, hold, wait); break;
        case SnapButton::PLUS:      pbf_press_button(context, BUTTON_PLUS, hold, wait); break;
        case SnapButton::UP:        pbf_press_dpad(context, DPAD_UP, hold, wait); break;
        case SnapButton::DOWN:      pbf_press_dpad(context, DPAD_DOWN, hold, wait); break;
        case SnapButton::LEFT:      pbf_press_dpad(context, DPAD_LEFT, hold, wait); break;
        case SnapButton::RIGHT:     pbf_press_dpad(context, DPAD_RIGHT, hold, wait); break;
        }
    }
    context.wait_for_all_requests();
}

}


SnapPhotoRounds_Descriptor::SnapPhotoRounds_Descriptor()
    : SingleSwitchProgramDescriptor(
        "NewPokemonSnap:PhotoRounds",
        "New " + Pokemon::STRING_POKEMON + " Snap", "Photo rounds",
        "",
        "Ride the same course again and again, take photos in a rhythm and hand them in.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::OPTIONAL_,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct SnapPhotoRounds_Descriptor::Stats : public StatsTracker{
    Stats()
        : courses(m_stats["Courses"])
    {
        m_display_order.emplace_back("Courses");
    }

    std::atomic<uint64_t>& courses;
};
std::unique_ptr<StatsTracker> SnapPhotoRounds_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> SnapPhotoRounds_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<SnapPhotoRounds>();
}


SnapPhotoRounds::SnapPhotoRounds()
    : HOW_TO(
        "<b>Before you start:</b> play the course once by hand, with the photos and the visit to the professor. Then "
        "start that course again, and start this program when the ride begins. The buttons of the game have to be the "
        "first set of its settings (A takes a photo).<br><br>"
        "On the course the program looks to a side, takes some photos and looks to the next side. The camera holds 72 "
        "photos and a course ends when it is full, so at the end the program fills it up. Then it presses MINUS (the "
        "game picks the photos by itself), hands them in and goes on with A until the next course.<br><br>"
        "A photo that is better than the one you have takes its place, and the game may ask for a choice on the way: "
        "A takes what the cursor is on.<br><br>"
        "Experimental: made from guides, not tried on a Switch yet. Watch the first two rounds: the times and the "
        "button below may have to be changed."
    )
    , ROUNDS(
        "<b>Courses:</b><br>How many to ride. 0 goes on until you stop it.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 9999
    )
    , COURSE_SECONDS(
        "<b>Seconds of the course:</b><br>From the start of the ride to its end: time it once, they are not the same. "
        "The photos are spread over it. Rather a little too short than too long: the last photos end the course.",
        LockMode::LOCK_WHILE_RUNNING,
        240, 30, 1200
    )
    , PHOTOS(
        "<b>Photos on the way:</b><br>Of the 72 that fit. The rest is taken quickly at the end.",
        LockMode::LOCK_WHILE_RUNNING,
        66, 1, 72
    )
    , VIEW(
        "<b>Where to look:</b>",
        {
            {SnapView::AHEAD,   "ahead",    "Ahead"},
            {SnapView::SIDES,   "sides",    "Left, ahead, right, ahead"},
            {SnapView::AROUND,  "around",   "Ahead, right, behind, left"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        SnapView::SIDES
    )
    , PHOTOS_A_SIDE(
        "<b>Photos before it looks to the next side:</b>",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 36
    )
    , THROW(
        "<b>Throw something at each side:</b><br>Before the photos, to where the camera points.",
        {
            {SnapThrow::NOTHING,    "nothing",      "Nothing"},
            {SnapThrow::FLUFFRUIT,  "fluffruit",    "Fluffruit (B)"},
            {SnapThrow::ORB,        "orb",          "Illumina Orb (Y)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        SnapThrow::NOTHING
    )
    , SCAN(
        "<b>Scan at each side:</b><br>X, before the photos.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , HAND_IN(
        "<b>Button that hands in the photos:</b><br>After MINUS picked them. The game shows it at the bottom of the "
        "screen: look once which one it is.",
        {
            {SnapButton::PLUS,  "plus",     "PLUS"},
            {SnapButton::X,     "x",        "X"},
            {SnapButton::Y,     "y",        "Y"},
            //  (The presses of A come after it anyway.)
            {SnapButton::NONE,  "a",        "A"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        SnapButton::PLUS
    )
    , EVALUATION_SECONDS(
        "<b>Seconds with A after that:</b><br>Through what the professor says, back to the camp and into the next "
        "course. Rather a little too long than too short: an A too many only takes a photo on that course.",
        LockMode::LOCK_WHILE_RUNNING,
        120, 10, 1200
    )
    , START_MACRO(
        false,
        "<b>Macro to start the course:</b><br>Empty: A goes on from the camp to the same course. If that does not work "
        "on your screen: the name of a macro that you recorded with Macro, from the first screen of the camp to the "
        "start of the ride. The program goes back to that screen with B first.",
        LockMode::LOCK_WHILE_RUNNING,
        "", ""
    )
    , LOOK(
        "<b>Stop when it is not a course:</b><br>With a picture of the console: stop when hardly anything moved while "
        "the program took its photos.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(ROUNDS);
    PA_ADD_OPTION(COURSE_SECONDS);
    PA_ADD_OPTION(PHOTOS);
    PA_ADD_OPTION(VIEW);
    PA_ADD_OPTION(PHOTOS_A_SIDE);
    PA_ADD_OPTION(THROW);
    PA_ADD_OPTION(SCAN);
    PA_ADD_OPTION(HAND_IN);
    PA_ADD_OPTION(EVALUATION_SECONDS);
    PA_ADD_OPTION(START_MACRO);
    PA_ADD_OPTION(LOOK);
}

void SnapPhotoRounds::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    SnapPhotoRounds_Descriptor::Stats& stats = env.current_stats<SnapPhotoRounds_Descriptor::Stats>();

    SnapCourse course;
    course.seconds = (uint16_t)COURSE_SECONDS;
    course.photos = (uint8_t)PHOTOS;
    course.photos_a_side = (uint8_t)PHOTOS_A_SIDE;
    course.view = VIEW;
    course.thrown = THROW;
    course.scan = SCAN;
    const std::vector<std::vector<SnapPress>> parts = plan_course(course);
    //  From the last photo to the screen where they are picked.
    const std::vector<SnapPress> hand_in = plan_hand_in(12000, HAND_IN, (uint16_t)EVALUATION_SECONDS);
    const std::string start_macro = START_MACRO;
    const uint32_t rounds = (uint16_t)ROUNDS;
    const bool look = LOOK;
    if (!start_macro.empty()){
        //  Better now than after the first course.
        require_macro(env, start_macro);
    }

    ProControllerContext context(scope, env.console.controller<ProController>());
    for (uint32_t round = 0; rounds == 0 || round < rounds; round++){
        env.log("Course " + std::to_string(round + 1) + ".", COLOR_BLUE);

        CourseLook course_look;
        PictureGrid before{};
        for (size_t part = 0; part < parts.size(); part++){
            play(context, parts[part]);
            if (!look || part + 1 == parts.size()){
                continue;
            }
            const VideoSnapshot snapshot = env.console.video().snapshot();
            if (!snapshot){
                continue;
            }
            const PictureGrid now = picture_grid(*snapshot.frame);
            if (part > 0){
                course_look.side(changed_places(before, now));
            }
            before = now;
        }
        if (!course_look.was_a_course()){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "This was not a course: the picture was another one at only " + std::to_string(course_look.others()) +
                " of " + std::to_string(course_look.sides()) + " turns of the camera. Watch what the game asks after the "
                "photos, and change the button that hands them in, the seconds, or the macro that starts the course.",
                env.console
            );
        }
        env.log("The memory of the camera is full. Handing in the photos.");
        stats.courses++;
        env.update_stats();
        if (rounds != 0 && round + 1 == rounds){
            //  The last photos are for the user to pick.
            break;
        }

        play(context, hand_in);
        if (!start_macro.empty()){
            for (int c = 0; c < 6; c++){
                pbf_press_button(context, BUTTON_B, 120ms, 1200ms);
            }
            context.wait_for_all_requests();
            play_macro_once(env, scope, start_macro, 100);
        }
    }
    env.log("The courses are over. The photos of the last one are still there to hand in.", COLOR_BLUE);
}



}
}
