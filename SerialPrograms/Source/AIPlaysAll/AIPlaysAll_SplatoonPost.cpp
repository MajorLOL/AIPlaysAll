/*  AIPlaysAll Splatoon 3: Draw a post
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <random>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_Superscalar.h"
#include "NintendoSwitch/Controllers/NintendoSwitch_ControllerWithScheduler.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_SplatoonPost.h"
#include "AIPlaysAll_Tableturf.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



size_t PostPicture::count() const{
    size_t total = 0;
    for (uint8_t pixel : ink){
        total += pixel != 0 ? 1 : 0;
    }
    return total;
}


PostPicture post_from_image(const ImageViewRGB32& image, int threshold, bool invert){
    PostPicture post;
    const size_t width = image.width();
    const size_t height = image.height();
    if (width == 0 || height == 0){
        return post;
    }
    //  Fitted inside the post, keeping its shape, and centered.
    const double scale = std::min((double)POST_WIDTH / (double)width, (double)POST_HEIGHT / (double)height);
    const int fit_w = std::max(1, std::min(POST_WIDTH, (int)((double)width * scale + 0.5)));
    const int fit_h = std::max(1, std::min(POST_HEIGHT, (int)((double)height * scale + 0.5)));
    const int left = (POST_WIDTH - fit_w) / 2;
    const int top = (POST_HEIGHT - fit_h) / 2;
    for (int y = 0; y < fit_h; y++){
        //  The pixels of the picture that fall in this pixel of the post.
        const size_t y0 = (size_t)y * height / (size_t)fit_h;
        const size_t y1 = std::max(y0 + 1, (size_t)(y + 1) * height / (size_t)fit_h);
        for (int x = 0; x < fit_w; x++){
            const size_t x0 = (size_t)x * width / (size_t)fit_w;
            const size_t x1 = std::max(x0 + 1, (size_t)(x + 1) * width / (size_t)fit_w);
            uint64_t opaque = 0;
            uint64_t all = 0;
            uint64_t light = 0;
            for (size_t sy = y0; sy < y1 && sy < height; sy++){
                for (size_t sx = x0; sx < x1 && sx < width; sx++){
                    const uint32_t argb = image.pixel(sx, sy);
                    all++;
                    if ((argb >> 24) < 128){
                        continue;
                    }
                    opaque++;
                    const uint32_t r = (argb >> 16) & 0xff;
                    const uint32_t g = (argb >> 8) & 0xff;
                    const uint32_t b = argb & 0xff;
                    light += (299 * r + 587 * g + 114 * b) / 1000;
                }
            }
            if (all == 0 || opaque * 2 < all){
                continue;
            }
            const bool dark = (int)(light / opaque) < threshold;
            post.set(left + x, top + y, dark != invert);
        }
    }
    return post;
}


std::vector<PostPress> plan_post(const PostPicture& picture, Milliseconds press, Milliseconds pause){
    const Milliseconds slot = press + pause;
    std::vector<PostPress> presses;
    int cx = 0;
    int cy = 0;
    for (int y = 0; y < POST_HEIGHT; y++){
        int first = -1;
        int last = -1;
        for (int x = 0; x < POST_WIDTH; x++){
            if (picture.at(x, y)){
                if (first < 0){
                    first = x;
                }
                last = x;
            }
        }
        if (first < 0){
            continue;
        }
        for (; cy < y; cy++){
            presses.push_back({DPAD_DOWN, press, slot, false});
        }
        //  From the end that is nearest, to the other.
        const bool rightwards = std::abs(cx - first) <= std::abs(cx - last);
        const int start = rightwards ? first : last;
        const int end = rightwards ? last : first;
        const int step = rightwards ? 1 : -1;
        const DpadPosition forward = rightwards ? DPAD_RIGHT : DPAD_LEFT;
        while (cx != start){
            presses.push_back({cx < start ? DPAD_RIGHT : DPAD_LEFT, press, slot, false});
            cx += cx < start ? 1 : -1;
        }
        for (;;){
            if (picture.at(cx, y)){
                //  The run of ink that starts here: A is alone for one press,
                //  stays down over the steps to the last pixel and the pause
                //  after them, and is up for a pause before the next press.
                int steps = 0;
                while (cx != end && picture.at(cx + step, y)){
                    cx += step;
                    steps++;
                }
                presses.push_back({DPAD_NONE, press + steps * slot, steps == 0 ? slot : press, true});
                for (int c = 1; c <= steps; c++){
                    presses.push_back({forward, press, c < steps ? slot : slot + pause, true});
                }
            }
            if (cx == end){
                break;
            }
            presses.push_back({forward, press, slot, false});
            cx += step;
        }
    }
    return presses;
}

std::vector<PostPress> corner_presses(Milliseconds press, Milliseconds pause){
    std::vector<PostPress> presses;
    for (int c = 0; c < POST_WIDTH + 10; c++){
        presses.push_back({DPAD_LEFT, press, press + pause, false});
    }
    for (int c = 0; c < POST_HEIGHT + 10; c++){
        presses.push_back({DPAD_UP, press, press + pause, false});
    }
    return presses;
}



namespace{

//  The presses played on an empty post. They go through the scheduler that
//  makes the states for the board, and those states are played as the game
//  does: the d-pad going down moves the cursor one pixel, the edges stop it,
//  and A inks the pixel under the cursor for as long as it is held.
class Replay : private NintendoSwitch::ControllerWithScheduler{
public:
    Replay(Logger& logger, RecursiveThrottler& throttler, Milliseconds press, Milliseconds pause)
        : NintendoSwitch::ControllerWithScheduler(logger, throttler)
        , m_press(press)
        , m_pause(pause)
    {}

    void play(const std::vector<PostPress>& presses){
        for (const PostPress& press : presses){
            if (press.dpad == DPAD_NONE){
                issue_buttons(nullptr, press.next, press.hold, Milliseconds(0), BUTTON_A);
            }else{
                issue_dpad(nullptr, press.next, press.hold, Milliseconds(0), press.dpad);
            }
        }
        //  Nothing is held at the end, and the last pause is over.
        in_time &= !m_a && m_dpad == DPAD_NONE && m_since >= m_needed;
    }

    PostPicture painted;
    int x = 0;
    int y = 0;
    bool off = false;           //  The cursor was pushed past an edge.
    bool in_time = true;        //  One button at a time, each press and each pause long enough.
    WallDuration time{0};

private:
    virtual void execute_state(Cancellable*, const SuperscalarScheduler::ScheduleEntry& entry) override{
        SwitchControllerState state;
        for (const auto& item : entry.state){
            static_cast<const SwitchCommand&>(*item).apply(state);
        }
        const bool a = state.buttons == BUTTON_A;
        const bool a_changes = a != m_a;
        const bool dpad_changes = state.dpad != m_dpad;
        if (a_changes || dpad_changes){
            in_time &= a_changes != dpad_changes && m_since >= m_needed;
            in_time &= !dpad_changes || state.dpad == DPAD_NONE || m_dpad == DPAD_NONE;
            const bool down = a_changes ? a : state.dpad != DPAD_NONE;
            m_needed = down ? m_press : m_pause;
            m_since = WallDuration::zero();
            m_a = a;
            m_dpad = state.dpad;
            if (dpad_changes){
                move();
            }
        }
        if (a){
            painted.set(x, y, true);
        }
        m_since += entry.duration;
        time += entry.duration;
    }
    void move(){
        const int nx = x + (m_dpad == DPAD_RIGHT ? 1 : 0) - (m_dpad == DPAD_LEFT ? 1 : 0);
        const int ny = y + (m_dpad == DPAD_DOWN ? 1 : 0) - (m_dpad == DPAD_UP ? 1 : 0);
        x = std::clamp(nx, 0, POST_WIDTH - 1);
        y = std::clamp(ny, 0, POST_HEIGHT - 1);
        off |= x != nx || y != ny;
    }

    const Milliseconds m_press;
    const Milliseconds m_pause;
    bool m_a = false;
    DpadPosition m_dpad = DPAD_NONE;
    WallDuration m_since{0};    //  Since the last button went down or up.
    WallDuration m_needed{0};   //  How long that has to last.
};

class Test_SplatoonPost : public UnitTest{
public:
    Test_SplatoonPost()
        : UnitTest("AIPlaysAll::SplatoonPost - a picture made into a post and the presses that draw it")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        //  No line in the log for each press.
        RecursiveThrottler throttler;
        ThrottleScope quiet(throttler);

        const Milliseconds press(50);
        const Milliseconds pause(45);

        //  An empty post: nothing to press.
        check(plan_post(PostPicture(), press, pause).empty(), "an empty post has no presses");

        //  Each picture: its ink and nothing else, never past an edge, with A
        //  held along each run, and never slower than A for every pixel.
        auto check_picture = [&](const std::string& name, const PostPicture& picture){
            const std::vector<PostPress> plan = plan_post(picture, press, pause);
            size_t runs = 0;
            for (int y = 0; y < POST_HEIGHT; y++){
                for (int x = 0; x < POST_WIDTH; x++){
                    runs += picture.at(x, y) && (x == 0 || !picture.at(x - 1, y)) ? 1 : 0;
                }
            }
            size_t moves = 0;
            size_t inks = 0;
            for (const PostPress& item : plan){
                moves += item.dpad != DPAD_NONE ? 1 : 0;
                inks += item.inks ? 1 : 0;
            }
            Replay played(logger, throttler, press, pause);
            played.play(plan);
            check(played.painted.ink == picture.ink, name + ": exactly its ink is drawn");
            check(!played.off, name + ": never past an edge");
            check(played.in_time, name + ": one button at a time, each press and pause long enough, none held at the end");
            check(plan.size() - moves == runs, name + ": A goes down once a run: " + std::to_string(plan.size() - moves));
            check(inks == picture.count(), name + ": the pixels are counted: " + std::to_string(inks));
            check(played.time == (int64_t)plan.size() * (press + pause), name + ": the time in the log");
            check(plan.size() <= moves + picture.count(), name + ": not slower than A for every pixel");
            return moves;
        };

        //  Row 0 goes right to 319; row 3 starts from its nearest end (300).
        PostPicture dots;
        dots.set(0, 0, true);
        dots.set(319, 0, true);
        dots.set(5, 3, true);
        dots.set(300, 3, true);
        dots.set(160, 119, true);
        const size_t moves = check_picture("single pixels", dots);
        check(moves == 319 + 3 + 19 + 295 + 116 + 155, "the shortest way through the rows: " + std::to_string(moves));

        //  A full post, in a zigzag: one press a pixel and one for each next row.
        PostPicture full;
        std::fill(full.ink.begin(), full.ink.end(), (uint8_t)1);
        check_picture("solid", full);
        const size_t all = plan_post(full, press, pause).size();
        check(all == (size_t)POST_WIDTH * POST_HEIGHT + (POST_HEIGHT - 1), "a full post: " + std::to_string(all));

        PostPicture lines;
        PostPicture checkerboard;
        PostPicture edges;
        PostPicture noise;
        std::mt19937 random(3);
        for (int y = 0; y < POST_HEIGHT; y++){
            for (int x = 0; x < POST_WIDTH; x++){
                //  A frame, a flat and a steep line.
                const bool frame = (y == 10 || y == 100) ? (x >= 20 && x <= 250) : (y > 10 && y < 100 && (x == 20 || x == 250));
                lines.set(x, y, frame || y == x / 4 || x == y / 3 + 260);
                checkerboard.set(x, y, (x + y) % 2 == 0);
                edges.set(x, y, x <= y % 5 || x >= POST_WIDTH - 1 - y % 3);
                noise.set(x, y, random() % 2 == 0);
            }
        }
        check_picture("line art", lines);
        check_picture("checkerboard", checkerboard);
        check_picture("runs at both edges", edges);
        check_picture("random", noise);

        //  The corner: from anywhere to (0, 0).
        Replay cornered(logger, throttler, press, pause);
        cornered.x = POST_WIDTH - 1;
        cornered.y = POST_HEIGHT - 1;
        cornered.play(corner_presses(press, pause));
        check(cornered.x == 0 && cornered.y == 0 && cornered.painted.count() == 0, "the corner from the far end");

        //  A picture: dark is ink, light is not, transparent is never; the
        //  shape is kept and the picture centered.
        ImageRGB32 image(64, 24);
        image.fill(0xffffffff);
        for (size_t y = 0; y < 24; y++){
            for (size_t x = 0; x < 32; x++){
                image.pixel(x, y) = 0xff000000;
            }
            image.pixel(63, y) = 0x00000000;
        }
        const PostPicture post = post_from_image(image, 128, false);
        //  64 x 24 fits as 320 x 120: the left half is black.
        check(post.at(0, 0) && post.at(159, 119) && !post.at(160, 0) && !post.at(319, 60), "the left half is ink");
        check(post.count() == (size_t)160 * 120, "only the left half: " + std::to_string(post.count()));
        const PostPicture inverted = post_from_image(image, 128, true);
        check(!inverted.at(0, 0) && inverted.at(200, 50) && !inverted.at(319, 60), "inverted, and transparent stays empty");
        ImageRGB32 tall(10, 40);
        tall.fill(0xff000000);
        const PostPicture narrow = post_from_image(tall, 128, false);
        check(narrow.count() == (size_t)30 * 120 && narrow.at(145, 0) && !narrow.at(144, 0) && narrow.at(174, 119) && !narrow.at(175, 0),
            "a tall picture is kept narrow and centered: " + std::to_string(narrow.count()));

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_SplatoonPost(UnitTestDatabase& database){
    database.add<Test_SplatoonPost>();
}



void add_splatoon_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Splatoon 3 ----");
    list.emplace_back(std::make_unique<SplatoonPost_Descriptor>());
    list.emplace_back(make_tableturf());
}


SplatoonPost_Descriptor::SplatoonPost_Descriptor()
    : SingleSwitchProgramDescriptor(
        "Splatoon3:DrawPost",
        "Splatoon 3", "Draw a post",
        "",
        "Draw a picture on a post of Splatoon 3, pixel by pixel: open the post, pick the smallest pen and start.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct SplatoonPost_Descriptor::Stats : public StatsTracker{
    Stats()
        : pixels(m_stats["Pixels"])
        , presses(m_stats["Presses"])
    {
        m_display_order.emplace_back("Pixels");
        m_display_order.emplace_back("Presses");
    }

    std::atomic<uint64_t>& pixels;
    std::atomic<uint64_t>& presses;
};
std::unique_ptr<StatsTracker> SplatoonPost_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> SplatoonPost_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<SplatoonPost>();
}


SplatoonPost::SplatoonPost()
    : HOW_TO(
        "<b>Before you start:</b> open a post in Splatoon 3 (at the mailbox in the plaza), clear it, and pick "
        "the smallest pen. The program moves the cursor to the top left corner itself, then draws the picture "
        "row by row: the d-pad moves one pixel a press, and A is held down over each run of ink. Only the rows "
        "with ink are drawn. How long it takes depends on the picture: the log gives the time before it draws.<br><br>"
        "Experimental: not tried on a Switch yet. If pixels are missed, make the press and the pause longer: "
        "try 50 and 45 ms first."
    )
    , PICTURE(
        false,
        "<b>Picture:</b><br>The path of a PNG, JPG or BMP. It is fitted inside 320 by 120 pixels and made black "
        "and white.",
        LockMode::LOCK_WHILE_RUNNING,
        "",
        "C:\\Pictures\\post.png"
    )
    , THRESHOLD(
        "<b>Threshold:</b><br>A pixel darker than this (0 to 255) gets ink.",
        LockMode::LOCK_WHILE_RUNNING,
        128, 1, 255
    )
    , INVERT(
        "<b>Invert:</b><br>Ink on the light pixels instead of the dark ones.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
    , CORNER_FIRST(
        "<b>Go to the top left corner first:</b><br>Turn off only if the cursor is there already.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , PRESS_MS(
        "<b>Press (ms):</b><br>How long each press is held. Two frames of the game are about 34 ms.",
        LockMode::LOCK_WHILE_RUNNING,
        40, 10, 500
    )
    , RELEASE_MS(
        "<b>Pause (ms):</b><br>The pause after each press.",
        LockMode::LOCK_WHILE_RUNNING,
        40, 10, 500
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PICTURE);
    PA_ADD_OPTION(THRESHOLD);
    PA_ADD_OPTION(INVERT);
    PA_ADD_OPTION(CORNER_FIRST);
    PA_ADD_OPTION(PRESS_MS);
    PA_ADD_OPTION(RELEASE_MS);
}


void SplatoonPost::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    SplatoonPost_Descriptor::Stats& stats = env.current_stats<SplatoonPost_Descriptor::Stats>();

    const std::string path = PICTURE;
    if (path.empty()){
        throw UserSetupError(env.logger(), "Pick a picture first.");
    }
    ImageRGB32 image;
    try{
        image = ImageRGB32(path);
    }catch (const std::exception&){
        throw UserSetupError(env.logger(), "The picture could not be read: " + path);
    }
    if (!image){
        throw UserSetupError(env.logger(), "The picture could not be read: " + path);
    }
    const PostPicture post = post_from_image(image, THRESHOLD, INVERT);
    if (post.count() == 0){
        throw UserSetupError(env.logger(), "The picture has no ink at this threshold: change the threshold or Invert.");
    }

    const Milliseconds press_ms((uint16_t)PRESS_MS);
    const Milliseconds release_ms((uint16_t)RELEASE_MS);
    std::vector<PostPress> presses = CORNER_FIRST ? corner_presses(press_ms, release_ms) : std::vector<PostPress>();
    const std::vector<PostPress> plan = plan_post(post, press_ms, release_ms);
    presses.insert(presses.end(), plan.begin(), plan.end());

    const uint64_t seconds = (uint64_t)presses.size() * (uint64_t)(press_ms + release_ms).count() / 1000;
    env.log(
        "Post: " + std::to_string(post.count()) + " pixels of ink, " + std::to_string(presses.size()) +
        " presses, about " + std::to_string(seconds / 60) + " min " + std::to_string(seconds % 60) + " s.",
        COLOR_BLUE
    );

    ProControllerContext context(scope, env.console.controller<ProController>());
    uint64_t sent = 0;
    for (const PostPress& press : presses){
        //  Not pbf_*: the d-pad steps on while A is held.
        if (press.dpad == DPAD_NONE){
            ssf_press_button(context, BUTTON_A, press.next, press.hold, 0ms);
        }else{
            ssf_press_dpad(context, press.dpad, press.next, press.hold, 0ms);
        }
        stats.pixels += press.inks ? 1 : 0;
        stats.presses++;
        //  The stats now and then, not every press.
        if (++sent % 500 == 0){
            env.update_stats();
        }
    }
    context.wait_for_all_requests();
    env.update_stats();
    env.log("The post is drawn.", COLOR_BLUE);
}



}
}
