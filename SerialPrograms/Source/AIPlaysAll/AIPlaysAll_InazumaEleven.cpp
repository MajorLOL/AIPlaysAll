/*  AIPlaysAll Inazuma Eleven: Victory Road
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/Tools/DebugDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/Procon/NintendoSwitch_ProController.h"
#include "AIPlaysAll_InazumaEleven.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;



namespace{

//  The light blue-green of the highlighted button, with its lighter spots.
//  Wide enough for a card with other levels: blue and green far above red,
//  and green close to blue (the blue of a sea has less green).
bool is_button_colour(uint32_t argb){
    const int r = (argb >> 16) & 0xff;
    const int g = (argb >> 8) & 0xff;
    const int b = argb & 0xff;
    return b >= 120 && b - r >= 60 && g - r >= 50 && g * 100 >= b * 78 && g * 100 <= b * 104;
}

//  Where the button is: from here to the right edge, in the lowest part.
const double BUTTON_LEFT = 0.900;
const double BUTTON_RIGHT = 0.985;
const double BUTTON_TOP = 0.80;
//  It is 72 to 78 of 1080 rows high in the pictures of the PC version.
const double BUTTON_LEAST = 0.04;
const double BUTTON_MOST = 0.12;

}

double next_button_height(const ImageViewRGB32& image){
    const size_t width = image.width();
    const size_t height = image.height();
    if (width < 64 || height < 36){
        return 0;
    }
    const size_t left = (size_t)((double)width * BUTTON_LEFT);
    const size_t right = (size_t)((double)width * BUTTON_RIGHT);
    const size_t step = std::max<size_t>((right - left) / 40, 1);

    size_t most = 0;
    size_t rows = 0;
    //  Still in a colour that comes from above this part: a sky, a sea.
    bool from_above = true;
    for (size_t y = (size_t)((double)height * BUTTON_TOP); y < height; y++){
        size_t looked = 0;
        size_t button = 0;
        for (size_t x = left; x < right; x += step){
            looked++;
            button += is_button_colour(image.pixel(x, y)) ? 1 : 0;
        }
        const bool colour = button * 4 >= looked * 3;
        from_above = from_above && colour;
        rows = colour && !from_above ? rows + 1 : 0;
        most = std::max(most, rows);
    }
    return (double)most / (double)height;
}

bool sees_next_button(const ImageViewRGB32& image){
    const double height = next_button_height(image);
    return height >= BUTTON_LEAST && height <= BUTTON_MOST;
}



MatchLoop::MatchLoop(const MatchLoopOptions& options)
    : m_options(options)
{
    if (m_options.look && m_options.commander_ms != 0){
        m_options.commander_ms = std::max(m_options.commander_ms, SAME_END_MS);
    }
}

MatchLoop::Action MatchLoop::over(uint64_t now_ms){
    m_matches++;
    m_last_match_ms = now_ms - m_since;
    if (m_options.matches != 0 && m_matches >= m_options.matches){
        return Action::DONE;
    }
    m_ending = true;
    m_presses = 1;
    m_last_press = now_ms;
    return Action::PRESS_A;
}

MatchLoop::Action MatchLoop::next(uint64_t now_ms, bool button){
    m_looks = button ? m_looks + 1 : 0;

    if (m_ending){
        if (now_ms - m_last_press < m_options.press_ms){
            return Action::LOOK;
        }
        if (m_presses < m_options.presses || button){
            if (m_presses >= MOST_PRESSES){
                return Action::NO_NEXT;
            }
            m_presses++;
            m_last_press = now_ms;
            return Action::PRESS_A;
        }
        m_ending = false;
        m_since = now_ms;
        m_commander_done = m_options.commander_ms == 0;
        return Action::LOOK;
    }

    const uint64_t played = now_ms - m_since;
    if (!m_options.look){
        if (played >= m_options.match_ms){
            return over(now_ms);
        }
    }else if (m_looks >= LOOKS){
        if (played < SAME_END_MS){
            //  One more screen of the end that was gone through just now, or
            //  the program was started on such a screen: that is no match.
            if (m_presses >= MOST_PRESSES){
                return Action::NO_NEXT;
            }
            m_ending = true;
            m_presses = m_presses == 0 ? 1 : std::max(m_presses, m_options.presses) + 1;
            m_last_press = now_ms;
            return Action::PRESS_A;
        }
        return over(now_ms);
    }else if (played >= m_options.match_ms){
        if (played >= m_options.match_ms + NUDGE_MS){
            return Action::NO_END;
        }
        if (now_ms - m_last_press >= NUDGE_EVERY_MS){
            m_last_press = now_ms;
            return Action::PRESS_A;
        }
        return Action::LOOK;
    }

    if (!m_commander_done && played >= m_options.commander_ms){
        m_commander_done = true;
        return Action::COMMANDER;
    }
    return Action::LOOK;
}



uint64_t plan_ms(const std::vector<IePress>& plan){
    uint64_t total = 0;
    for (const IePress& press : plan){
        total += (uint64_t)press.hold_ms + press.wait_ms;
    }
    return total;
}

std::vector<IePress> plan_noodles(const NoodleTiming& timing){
    std::vector<IePress> plan;
    plan.reserve((size_t)timing.start_presses + timing.presses + timing.end_presses);
    auto add = [&](IeButton button, uint32_t times, uint32_t wait_ms, uint32_t then_ms){
        for (uint32_t c = 0; c < times; c++){
            plan.push_back({button, timing.press_ms, wait_ms + (c + 1 == times ? then_ms : 0)});
        }
    };
    add(IeButton::A, timing.start_presses, timing.start_ms, timing.load_ms);
    add(timing.button, timing.presses, timing.every_ms, timing.result_ms);
    add(IeButton::A, timing.end_presses, timing.end_ms, timing.again_ms);
    return plan;
}

std::vector<IePress> plan_stairs(StairsStart start, uint32_t load_ms, uint32_t rest_ms){
    const uint32_t press = 100;
    std::vector<IePress> plan{
        //  The training and its own menu, as on the PC.
        {IeButton::A, press, 1200},
        {IeButton::A, press, 700},
        {IeButton::UP, 200, 300},
        {IeButton::A, press, 300},
    };
    if (start != StairsStart::INSTEAD){
        plan.push_back({IeButton::A, press, 0});
    }
    if (start != StairsStart::PC_2025){
        //  The question whether to start: from No to Yes.
        plan.back().wait_ms = 700;
        plan.push_back({IeButton::UP, 200, 300});
        plan.push_back({IeButton::A, press, 0});
    }
    plan.back().wait_ms = load_ms;
    plan.insert(plan.end(), {
        //  Up the stairs: dash (Y), which costs stamina, and the easy run
        //  (B), which gives it back.
        {IeButton::Y, press, 4500},
        {IeButton::B, press, 8500},
        {IeButton::Y, press, 4000},
        {IeButton::B, press, 10000},
        {IeButton::Y, press, 3000},
        {IeButton::B, press, 5000},
        {IeButton::Y, press, 12000},
        //  The result and the beans.
        {IeButton::A, press, 1500},
        {IeButton::A, press, rest_ms},
    });
    return plan;
}



namespace{

//  For the tests: a picture of the game as far as the program looks at it.
//  "rows" of the button's colours at the bottom right, from "top" down.
ImageRGB32 picture_with_button(size_t width, size_t height, size_t top, size_t rows, uint32_t colour, uint32_t spots){
    ImageRGB32 image(width, height);
    image.fill(0xff2f7d46);     //  the grass
    for (size_t y = top; y < std::min(top + rows, height); y++){
        for (size_t x = width * 82 / 100; x < width; x++){
            image.pixel(x, y) = (x / 7 + y / 5) % 3 == 0 ? spots : colour;
        }
    }
    return image;
}

class Test_InazumaEleven : public UnitTest{
public:
    Test_InazumaEleven()
        : UnitTest("AIPlaysAll::InazumaEleven - the end of a match, the loop of the matches and the plans")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        using Action = MatchLoop::Action;

        //  The button: its colours, at 1080 and at 720 rows, and with the
        //  levels of a card set to the wrong range.
        const uint32_t colour = 0xff18a8c4;
        const uint32_t spots = 0xff50d0e0;
        check(sees_next_button(picture_with_button(1920, 1080, 960, 72, colour, spots)), "the button at 1080 rows");
        check(sees_next_button(picture_with_button(1280, 720, 640, 48, colour, spots)), "the button at 720 rows");
        check(sees_next_button(picture_with_button(1280, 720, 640, 48, 0xff25a0b8, 0xff55c3d0)), "the button, washed out");
        check(sees_next_button(picture_with_button(1280, 720, 640, 48, 0xff09b1d2, 0xff4adff2)), "the button, too much contrast");
        check(!sees_next_button(picture_with_button(1280, 720, 0, 0, colour, spots)), "no button on the grass");
        check(!sees_next_button(picture_with_button(1280, 720, 0, 720, colour, spots)), "a whole picture of its colour is no button");
        for (size_t down = 840; down <= 1080; down += 40){
            check(!sees_next_button(picture_with_button(1920, 1080, 0, down, 0xff87ceeb, 0xff87ceeb)),
                "a sky down to row " + std::to_string(down) + " is no button");
        }
        check(!sees_next_button(picture_with_button(1280, 720, 640, 10, colour, spots)), "a thin line is no button");
        check(!sees_next_button(picture_with_button(1280, 720, 640, 48, 0xff3399e8, 0xff3399e8)), "the blue of the sea is no button");
        check(!sees_next_button(picture_with_button(1280, 720, 640, 48, 0xff0a2fb0, 0xff0a2fb0)), "a dark blue button is not highlighted");
        check(!sees_next_button(ImageRGB32(8, 8)), "a picture that is too small");

        //  Two matches of five minutes, and the end of the second.
        //  Looks twice a second; the button goes away after the third press.
        auto play = [](MatchLoop& loop, uint64_t& now, uint64_t until, bool button, std::vector<Action>& did){
            for (; now < until; now += 500){
                const Action action = loop.next(now, button);
                if (action != Action::LOOK){
                    did.push_back(action);
                }
            }
        };
        {
            MatchLoopOptions options;
            options.matches = 2;
            MatchLoop loop(options);
            uint64_t now = 0;
            std::vector<Action> did;
            play(loop, now, 300000, false, did);
            check(did.empty() && loop.matches() == 0, "nothing is pressed during a match");
            const uint64_t looks_ms = (MatchLoop::LOOKS - 1) * 500;
            play(loop, now, now + looks_ms, true, did);
            play(loop, now, now + 500, false, did);
            check(did.empty() && loop.matches() == 0, "a flash of its colour in a match is not enough");
            play(loop, now, now + looks_ms, true, did);
            check(did.empty(), "nothing until it has been there for some looks");
            check(loop.next(now, true) == Action::PRESS_A && loop.matches() == 1, "and then the match is over");
            check(loop.last_match_ms() == 303500, "how long it took: " + std::to_string(loop.last_match_ms()));
            now += 500;
            play(loop, now, now + 2000, true, did);
            play(loop, now, now + 20000, false, did);
            check(did.size() == options.presses - 1, "the presses after a match: " + std::to_string(did.size() + 1));
            //  A late screen of the same end is no match.
            did.clear();
            play(loop, now, now + 2000, true, did);
            play(loop, now, now + 5000, false, did);
            check(did.size() == 1 && did[0] == Action::PRESS_A && loop.matches() == 1, "a late screen of the same end");
            did.clear();
            play(loop, now, now + 280000, false, did);
            check(did.empty(), "nothing is pressed during the second match");
            play(loop, now, now + 2000, true, did);
            check(did.size() == 1 && did[0] == Action::DONE && loop.matches() == 2, "the last match: nothing is pressed after it");
        }
        //  The button that stays.
        {
            MatchLoop loop(MatchLoopOptions{});
            uint64_t now = 0;
            std::vector<Action> did;
            play(loop, now, 2000 + 1000 * MatchLoop::MOST_PRESSES, true, did);
            check(did.size() == MatchLoop::MOST_PRESSES + 1 && did.back() == Action::NO_NEXT && loop.matches() == 0,
                "a button that stays ends it: " + std::to_string(did.size()));
        }
        //  A button that goes away with A and comes back each time: a message
        //  in a circle.
        {
            MatchLoopOptions options;
            options.matches = 2;
            MatchLoop loop(options);
            uint64_t now = 0;
            std::vector<Action> did;
            play(loop, now, 300000, false, did);
            for (int c = 0; c < 100 && (did.empty() || did.back() != Action::NO_NEXT); c++){
                play(loop, now, now + 2000, true, did);
                play(loop, now, now + 2000, false, did);
            }
            check(loop.matches() == 1 && !did.empty() && did.back() == Action::NO_NEXT && did.size() <= MatchLoop::MOST_PRESSES + 1,
                "a button that comes back again and again ends it: " + std::to_string(did.size()));
        }
        //  Started on the screen where it stopped the last time: that is not a
        //  match. And Commander Mode comes after the time for such screens.
        {
            MatchLoopOptions options;
            options.matches = 1;
            options.commander_ms = 10000;
            MatchLoop loop(options);
            uint64_t now = 0;
            std::vector<Action> did;
            play(loop, now, 3000, true, did);
            play(loop, now, 30000, false, did);
            check(did.size() == options.presses && did.back() == Action::PRESS_A && loop.matches() == 0,
                "started on the result of a match: " + std::to_string(did.size()));
            did.clear();
            play(loop, now, 300000, false, did);
            check(did.size() == 1 && did[0] == Action::COMMANDER, "one time down, after the time for the screens");
            play(loop, now, now + 2000, true, did);
            check(did.size() == 2 && did[1] == Action::DONE && loop.matches() == 1, "and then its own match");
        }
        //  An end that is never seen: A for a minute, then it says so.
        {
            MatchLoopOptions options;
            options.match_ms = 600000;
            MatchLoop loop(options);
            uint64_t now = 0;
            std::vector<Action> did;
            play(loop, now, 600000, false, did);
            check(did.empty(), "no presses before the time is up");
            play(loop, now, 660500, false, did);
            check(did.size() == MatchLoop::NUDGE_MS / MatchLoop::NUDGE_EVERY_MS + 1 && did.front() == Action::PRESS_A &&
                did.back() == Action::NO_END && loop.matches() == 0, "no end: A for a minute, then a stop: " + std::to_string(did.size()));
        }
        //  By the minutes, with Commander Mode turned on in each next match.
        {
            MatchLoopOptions options;
            options.matches = 2;
            options.look = false;
            options.match_ms = 360000;
            options.presses = 3;
            options.commander_ms = 40000;
            MatchLoop loop(options);
            uint64_t now = 0;
            std::vector<Action> did;
            play(loop, now, 800000, false, did);
            const std::vector<Action> wanted{
                Action::PRESS_A, Action::PRESS_A, Action::PRESS_A, Action::COMMANDER, Action::DONE
            };
            check(did.size() >= wanted.size() && std::equal(wanted.begin(), wanted.end(), did.begin()),
                "by the minutes: three presses, the d-pad, and done after the second match");
        }

        //  The noodles.
        const NoodleTiming timing;
        const std::vector<IePress> noodles = plan_noodles(timing);
        check(noodles.size() == 14, "one round of noodles: " + std::to_string(noodles.size()));
        if (noodles.size() == 14){
            check(noodles[3].button == IeButton::A && noodles[3].wait_ms == 6000, "the wait before the noodles");
            check(noodles[4].button == IeButton::X && noodles[4].wait_ms == 1500, "the first press of the noodles");
            check(noodles[11].button == IeButton::X && noodles[11].wait_ms == 17500, "the wait for the result");
            check(noodles[13].button == IeButton::A && noodles[13].wait_ms == 6500, "the wait before the next round");
        }
        check(plan_ms(noodles) == 14 * 100 + 4 * 1000 + 5000 + 8 * 1500 + 16000 + 2 * 1500 + 5000,
            "the time of a round: " + std::to_string(plan_ms(noodles)));

        //  The stairs.
        const std::vector<IePress> stairs = plan_stairs(StairsStart::PC_2025, 7000, 70000);
        size_t dashes = 0;
        size_t rests = 0;
        for (const IePress& press : stairs){
            dashes += press.button == IeButton::Y ? 1 : 0;
            rests += press.button == IeButton::B ? 1 : 0;
        }
        check(dashes == 4 && rests == 3, "four dashes with a rest between them");
        check(stairs.size() == 14 && stairs[2].button == IeButton::UP && stairs[4].wait_ms == 7000 &&
            stairs.back().wait_ms == 70000, "the start as on the PC, the wait for the run and the rest at the end");
        auto starts_with = [](const std::vector<IePress>& plan, const std::vector<IeButton>& buttons){
            for (size_t c = 0; c < buttons.size(); c++){
                if (c >= plan.size() || plan[c].button != buttons[c]){
                    return false;
                }
            }
            return plan.size() == buttons.size() + 9 && plan[buttons.size() - 1].wait_ms == 7000;
        };
        check(starts_with(stairs, {IeButton::A, IeButton::A, IeButton::UP, IeButton::A, IeButton::A}),
            "the start without a question");
        check(starts_with(plan_stairs(StairsStart::INSTEAD, 7000, 70000),
            {IeButton::A, IeButton::A, IeButton::UP, IeButton::A, IeButton::UP, IeButton::A}),
            "the start with the question in place of the last A");
        check(starts_with(plan_stairs(StairsStart::AFTER, 7000, 70000),
            {IeButton::A, IeButton::A, IeButton::UP, IeButton::A, IeButton::A, IeButton::UP, IeButton::A}),
            "the start with the question after it");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_InazumaEleven(UnitTestDatabase& database){
    database.add<Test_InazumaEleven>();
}


void add_inazuma_eleven_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Inazuma Eleven ----");
    list.emplace_back(std::make_unique<IeRepeatMatches_Descriptor>());
    list.emplace_back(std::make_unique<IeNoodles_Descriptor>());
    list.emplace_back(std::make_unique<IeStairs_Descriptor>());
}


namespace{

std::string minutes_text(uint64_t ms){
    const uint64_t seconds = ms / 1000;
    const std::string rest = std::to_string(seconds % 60);
    return std::to_string(seconds / 60) + ":" + (rest.size() < 2 ? "0" : "") + rest;
}

std::string percent_text(double share){
    char text[32];
    snprintf(text, sizeof(text), "%.1f%%", share * 100);
    return text;
}

void play_plan(ProControllerContext& context, const std::vector<IePress>& plan){
    for (const IePress& press : plan){
        const Milliseconds hold(press.hold_ms);
        const Milliseconds wait(press.wait_ms);
        switch (press.button){
        case IeButton::A:       pbf_press_button(context, BUTTON_A, hold, wait); break;
        case IeButton::B:       pbf_press_button(context, BUTTON_B, hold, wait); break;
        case IeButton::X:       pbf_press_button(context, BUTTON_X, hold, wait); break;
        case IeButton::Y:       pbf_press_button(context, BUTTON_Y, hold, wait); break;
        case IeButton::UP:      pbf_press_dpad(context, DPAD_UP, hold, wait); break;
        }
    }
    context.wait_for_all_requests();
}

//  Rounds of a plan: "rounds" of them, or until Stop with 0.
void play_rounds(
    SingleSwitchProgramEnvironment& env, CancellableScope& scope,
    const std::vector<IePress>& plan, uint32_t rounds, std::atomic<uint64_t>& count
){
    env.log(
        "One round takes " + minutes_text(plan_ms(plan)) + " minutes. " +
        (rounds == 0 ? std::string("It goes on until you stop it.") : "Rounds: " + std::to_string(rounds) + "."),
        COLOR_BLUE
    );
    ProControllerContext context(scope, env.console.controller<ProController>());
    for (uint32_t round = 0; rounds == 0 || round < rounds; round++){
        play_plan(context, plan);
        count++;
        env.update_stats();
    }
    env.log("The rounds are over.", COLOR_BLUE);
}

}



IeRepeatMatches_Descriptor::IeRepeatMatches_Descriptor()
    : SingleSwitchProgramDescriptor(
        "InazumaElevenVR:RepeatMatches",
        "Inazuma Eleven VR", "Repeat matches",
        "",
        "Play the same match against the game again and again in Commander Mode, for spirits, beans and experience.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::OPTIONAL_,
        //  With "Only look" the user plays the match, maybe with the keyboard.
        AllowCommandsWhenRunning::ENABLE_COMMANDS
    )
{}

struct IeRepeatMatches_Descriptor::Stats : public StatsTracker{
    Stats()
        : matches(m_stats["Matches"])
    {
        m_display_order.emplace_back("Matches");
    }

    std::atomic<uint64_t>& matches;
};
std::unique_ptr<StatsTracker> IeRepeatMatches_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> IeRepeatMatches_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<IeRepeatMatches>();
}


IeRepeatMatches::IeRepeatMatches()
    : HOW_TO(
        "<b>Before you start:</b> only for matches against the game itself that offer a rematch at their end: a "
        "Free Match, or some of the battles of Chronicle Mode. Not for matches against other people. Pick an "
        "opponent that you have beaten before and that your team beats easily: a lost match gives far less. Start the match, press down on the d-pad for Commander Mode, so "
        "the game plays by itself, and then start this program.<br><br>"
        "The program waits for the end of the match, goes through the screens after it with A and picks the "
        "rematch, again and again. The game needs version 6.0.0 or newer for the rematch and for a half time "
        "that goes on by itself. After the last match it presses nothing more: the result stays on the "
        "screen.<br><br>"
        "Turn off Screen Burn-In Reduction in the System Settings of the console: it darkens the picture after "
        "five minutes without a button, and then the program may not see the end of a long match.<br><br>"
        "Experimental: not tried on a Switch yet."
    )
    , MATCHES(
        "<b>Matches:</b><br>How many matches to play. 0 goes on until you stop it.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 9999
    )
    , LOOK(
        "<b>See the end of a match:</b><br>Look at the picture for the light blue button at the bottom right that "
        "comes after a match. Off: go by the minutes below, also without a capture card.",
        LockMode::LOCK_WHILE_RUNNING,
        true
    )
    , MINUTES(
        "<b>Minutes for a match:</b><br>The longest a match can take: after that the program presses A for a "
        "minute and then stops. When it does not look at the picture: how long every match takes, with some "
        "time to spare.",
        LockMode::LOCK_WHILE_RUNNING,
        15, 1, 120
    )
    , PRESSES(
        "<b>A after a match:</b><br>How many presses, one a second, from the end of a match to the rematch.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1, 30
    )
    , COMMANDER_SECONDS(
        "<b>Commander Mode in the next match (seconds):</b><br>0: Commander Mode stays on in a rematch, nothing "
        "is pressed. If it goes off on your console, fill in a number: the program then presses down on the d-pad "
        "that many seconds after it picked the rematch. Count the loading too: the ball has to be in play. When "
        "the program looks for the end of a match, it waits at least 45 seconds.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 600
    )
    , ONLY_LOOK(
        "<b>Only look:</b><br>Press nothing. The log says when the button is seen, and each time a picture is kept "
        "in DebugDumps. Use this once before the first real run, in Commander Mode or in a match that you play "
        "yourself, to see if the program sees its end.",
        LockMode::LOCK_WHILE_RUNNING,
        false
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(MATCHES);
    PA_ADD_OPTION(LOOK);
    PA_ADD_OPTION(MINUTES);
    PA_ADD_OPTION(PRESSES);
    PA_ADD_OPTION(COMMANDER_SECONDS);
    PA_ADD_OPTION(ONLY_LOOK);
}

void IeRepeatMatches::only_look(SingleSwitchProgramEnvironment& env, CancellableScope& scope) const{
    env.log("Only looking for the button at the bottom right: nothing is pressed. Stop it when you are done.", COLOR_BLUE);
    bool seen = false;
    uint64_t looks = 0;
    while (true){
        const VideoSnapshot snapshot = env.console.video().snapshot();
        const double height = snapshot ? next_button_height(*snapshot.frame) : 0;
        const bool sees = snapshot && sees_next_button(*snapshot.frame);
        if (sees != seen){
            seen = sees;
            env.log(
                sees ? "The button is there (" + percent_text(height) + " of the height)." : "The button is gone.",
                COLOR_BLUE
            );
            if (sees){
                dump_debug_image(env.logger(), "InazumaElevenVR", "Button", *snapshot.frame);
            }
        }else if (looks % 60 == 0){
            env.log(
                !snapshot ? "There is no picture of the console."
                : sees ? "The button is still there."
                : "No button. Most of its colour at the bottom right: " + percent_text(height) + " of the height."
            );
        }
        looks++;
        scope.wait_for(std::chrono::milliseconds(500));
    }
}

void IeRepeatMatches::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    IeRepeatMatches_Descriptor::Stats& stats = env.current_stats<IeRepeatMatches_Descriptor::Stats>();

    MatchLoopOptions options;
    options.matches = (uint16_t)MATCHES;
    options.look = LOOK;
    options.match_ms = (uint64_t)(uint16_t)MINUTES * 60000;
    options.presses = (uint8_t)PRESSES;
    options.commander_ms = (uint64_t)(uint16_t)COMMANDER_SECONDS * 1000;

    if ((options.look || ONLY_LOOK) && !env.console.video().snapshot()){
        throw UserSetupError(
            env.logger(),
            ONLY_LOOK
                ? "There is no picture of the console: check the capture card. \"Only look\" needs a picture."
                : "There is no picture of the console: check the capture card, or turn off \"See the end of a match\"."
        );
    }
    if (ONLY_LOOK){
        only_look(env, scope);
        return;
    }

    ProControllerContext context(scope, env.console.controller<ProController>());
    MatchLoop loop(options);
    //  (Not the clock of the computer: that one can be set back.)
    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    while (true){
        bool button = false;
        if (options.look){
            const VideoSnapshot snapshot = env.console.video().snapshot();
            button = snapshot && sees_next_button(*snapshot.frame);
        }
        const uint64_t now = (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start
        ).count();

        const uint32_t before = loop.matches();
        const MatchLoop::Action action = loop.next(now, button);
        if (loop.matches() != before){
            env.log(
                "Match " + std::to_string(loop.matches()) + " is over, after " +
                minutes_text(loop.last_match_ms()) + " minutes.",
                COLOR_BLUE
            );
            stats.matches++;
            env.update_stats();
        }

        switch (action){
        case MatchLoop::Action::LOOK:
            break;
        case MatchLoop::Action::PRESS_A:
            pbf_press_button(context, BUTTON_A, Milliseconds(100), Milliseconds(100));
            context.wait_for_all_requests();
            break;
        case MatchLoop::Action::COMMANDER:
            env.log("Commander Mode: down on the d-pad.");
            pbf_press_dpad(context, DPAD_DOWN, Milliseconds(250), Milliseconds(100));
            context.wait_for_all_requests();
            break;
        case MatchLoop::Action::DONE:
            env.log("The matches are over. The result is on the screen.", COLOR_BLUE);
            return;
        case MatchLoop::Action::NO_END:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The end of the match was not seen in " + std::to_string((uint16_t)MINUTES) +
                " minutes, also not after pressing A for a minute. Maybe the game offers no rematch for this battle, or "
                "Screen Burn-In Reduction of the console darkened the picture. If the button was on the screen: run "
                "\"Only look\" once, or turn off \"See the end of a match\" and fill in the minutes.",
                env.console
            );
        case MatchLoop::Action::NO_NEXT:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The button at the bottom right does not go away with A: the game asks something else.",
                env.console
            );
        }
        scope.wait_for(std::chrono::milliseconds(500));
    }
}



IeNoodles_Descriptor::IeNoodles_Descriptor()
    : SingleSwitchProgramDescriptor(
        "InazumaElevenVR:RyryNoodles",
        "Inazuma Eleven VR", "Ryry Noodles",
        "",
        "Play the noodle shop in South Cirrus again and again, for the cards.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct IeNoodles_Descriptor::Stats : public StatsTracker{
    Stats()
        : rounds(m_stats["Rounds"])
    {
        m_display_order.emplace_back("Rounds");
    }

    std::atomic<uint64_t>& rounds;
};
std::unique_ptr<StatsTracker> IeNoodles_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> IeNoodles_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<IeNoodles>();
}


IeNoodles::IeNoodles()
    : HOW_TO(
        "<b>Before you start:</b> go into Ryry Noodles in South Cirrus and stand in front of the person who starts "
        "the noodle battle, without talking. Your team has to be so strong that one button, pressed again and again, is enough to win: play "
        "it once by hand to see that, and which button it is.<br><br>"
        "Each round the program talks to that person and starts with A, presses the button of the noodles, waits "
        "for the result and closes it with A.<br><br>"
        "Experimental: not tried on a Switch yet. The times come from a program for the PC, and this program does "
        "not look at the screen: watch the first rounds, and make a wait longer if a press comes too early."
    )
    , ROUNDS(
        "<b>Rounds:</b><br>How many times to play it. 0 goes on until you stop it.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 9999
    )
    , BUTTON(
        "<b>Button of the noodles:</b>",
        {
            {IeButton::A, "a", "A"},
            {IeButton::B, "b", "B"},
            {IeButton::X, "x", "X"},
            {IeButton::Y, "y", "Y"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        IeButton::X
    )
    , PRESSES(
        "<b>Presses of that button:</b><br>How many in one round.",
        LockMode::LOCK_WHILE_RUNNING,
        8, 1, 100
    )
    , EVERY_MS(
        "<b>Wait after each of them (ms):</b>",
        LockMode::LOCK_WHILE_RUNNING,
        1500, 100, 10000
    )
    , START_PRESSES(
        "<b>A at the start:</b><br>How many presses, one a second, to talk and start the noodle battle.",
        LockMode::LOCK_WHILE_RUNNING,
        4, 1, 30
    )
    , LOAD_MS(
        "<b>Wait before the noodles (ms):</b><br>After the last A of the start, until the noodle battle begins and the button works.",
        LockMode::LOCK_WHILE_RUNNING,
        5000, 0, 60000
    )
    , RESULT_MS(
        "<b>Wait for the result (ms):</b><br>After the last press of the noodles.",
        LockMode::LOCK_WHILE_RUNNING,
        16000, 0, 60000
    )
    , END_PRESSES(
        "<b>A at the end:</b><br>How many presses to close the result and the cards.",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 30
    )
    , AGAIN_MS(
        "<b>Wait before the next round (ms):</b><br>Until you can talk to that person again.",
        LockMode::LOCK_WHILE_RUNNING,
        5000, 0, 60000
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(ROUNDS);
    PA_ADD_OPTION(BUTTON);
    PA_ADD_OPTION(PRESSES);
    PA_ADD_OPTION(EVERY_MS);
    PA_ADD_OPTION(START_PRESSES);
    PA_ADD_OPTION(LOAD_MS);
    PA_ADD_OPTION(RESULT_MS);
    PA_ADD_OPTION(END_PRESSES);
    PA_ADD_OPTION(AGAIN_MS);
}

void IeNoodles::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    IeNoodles_Descriptor::Stats& stats = env.current_stats<IeNoodles_Descriptor::Stats>();

    NoodleTiming timing;
    timing.start_presses = (uint8_t)START_PRESSES;
    timing.load_ms = (uint16_t)LOAD_MS;
    timing.button = BUTTON;
    timing.presses = (uint8_t)PRESSES;
    timing.every_ms = (uint16_t)EVERY_MS;
    timing.result_ms = (uint16_t)RESULT_MS;
    timing.end_presses = (uint8_t)END_PRESSES;
    timing.again_ms = (uint16_t)AGAIN_MS;
    play_rounds(env, scope, plan_noodles(timing), (uint16_t)ROUNDS, stats.rounds);
}



IeStairs_Descriptor::IeStairs_Descriptor()
    : SingleSwitchProgramDescriptor(
        "InazumaElevenVR:HecatonStairway",
        "Inazuma Eleven VR", "Hecaton Stairway",
        "",
        "Run up the stairs of the special training again and again, for Toughness beans.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::NONE,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct IeStairs_Descriptor::Stats : public StatsTracker{
    Stats()
        : rounds(m_stats["Rounds"])
    {
        m_display_order.emplace_back("Rounds");
    }

    std::atomic<uint64_t>& rounds;
};
std::unique_ptr<StatsTracker> IeStairs_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> IeStairs_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<IeStairs>();
}


IeStairs::IeStairs()
    : HOW_TO(
        "<b>Before you start:</b> stand in front of the training Hecaton Stairway, without starting it. Each "
        "round the program starts it with the presses below, dashes with Y and runs easily with B in turn until "
        "the top, and closes the result with A.<br><br>"
        "Experimental: not tried on a Switch yet. The times come from a program for the PC, and this program does "
        "not look at the screen: watch the first rounds. If the first dash comes too early or too late, change "
        "the wait for the start."
    )
    , ROUNDS(
        "<b>Rounds:</b><br>How many times to run up the stairs. 0 goes on until you stop it.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 9999
    )
    , START(
        "<b>Presses to start:</b><br>Start the training once by hand and pick the order that fits. The first one is "
        "how it went on the PC in November 2025. Since January 2026 the game is said to ask whether to start, with "
        "the cursor on No: the second one goes up to Yes in place of the last A, the third one after it.",
        {
            {StairsStart::PC_2025, "pc-2025", "A, A, Up, A, A"},
            {StairsStart::INSTEAD, "instead", "A, A, Up, A, Up, A"},
            {StairsStart::AFTER,   "after",   "A, A, Up, A, A, Up, A"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        //  Without the question the last two come while the run is loading.
        StairsStart::AFTER
    )
    , LOAD_MS(
        "<b>Wait for the start (ms):</b><br>After the last A, until the run starts.",
        LockMode::LOCK_WHILE_RUNNING,
        7000, 0, 60000
    )
    , REST_SECONDS(
        "<b>Wait before the next round (seconds):</b><br>Until the training can be done again.",
        LockMode::LOCK_WHILE_RUNNING,
        70, 0, 600
    )
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(ROUNDS);
    PA_ADD_OPTION(START);
    PA_ADD_OPTION(LOAD_MS);
    PA_ADD_OPTION(REST_SECONDS);
}

void IeStairs::program(SingleSwitchProgramEnvironment& env, CancellableScope& scope){
    IeStairs_Descriptor::Stats& stats = env.current_stats<IeStairs_Descriptor::Stats>();
    play_rounds(
        env, scope,
        plan_stairs(START, (uint16_t)LOAD_MS, (uint32_t)(uint16_t)REST_SECONDS * 1000),
        (uint16_t)ROUNDS, stats.rounds
    );
}



}
}
