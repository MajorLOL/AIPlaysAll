/*  TotK Dragon Parts
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <atomic>
#include <chrono>
#include <string>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "AIPlaysAll/AIPlaysAll_StillPicture.h"
#include "ZeldaTotK_DragonParts.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace ZeldaTotK{


std::vector<DragonPress> plan_dragon_part(DragonPart part, uint32_t swings, uint32_t fall_ms, uint32_t picks){
    std::vector<DragonPress> plan;
    if (part == DragonPart::HIT){
        for (uint32_t c = 0; c < swings; c++){
            plan.push_back({DragonButton::Y, 120, 1000});
        }
        if (!plan.empty()){
            plan.back().wait_ms += fall_ms;
        }
    }
    for (uint32_t c = 0; c < picks; c++){
        plan.push_back({DragonButton::A, 120, 700});
    }
    return plan;
}


double hearts_share(const ImageViewRGB32& image){
    const size_t width = image.width();
    const size_t height = image.height();
    if (width < 320 || height < 180){
        return 0;
    }
    const size_t left = width * 2 / 100;
    const size_t right = width * 32 / 100;
    const size_t top = height * 3 / 100;
    const size_t bottom = height * 16 / 100;
    const size_t step = width / 640 + 1;
    size_t looked = 0;
    size_t red = 0;
    for (size_t y = top; y < bottom; y += step){
        for (size_t x = left; x < right; x += step){
            const uint32_t argb = image.pixel(x, y);
            const int r = (argb >> 16) & 0xff;
            const int g = (argb >> 8) & 0xff;
            const int b = argb & 0xff;
            looked++;
            red += r >= 150 && r - g >= 90 && r - b >= 80 ? 1 : 0;
        }
    }
    return (double)red / (double)looked;
}

bool sees_hearts(const ImageViewRGB32& image){
    //  One heart is about a hundredth of it; three hearts are the least that
    //  the game has. (A quarter of a heart left counts as well.)
    return hearts_share(image) >= 0.003;
}


DragonRounds::DragonRounds(uint32_t rounds, uint64_t every_ms)
    : m_rounds(rounds)
    , m_every_ms(every_ms)
{}

DragonRounds::Action DragonRounds::next(uint64_t now_ms, bool hearts){
    if (m_rounds != 0 && m_taken >= m_rounds){
        return Action::DONE;
    }
    if (!m_looking){
        if (now_ms < m_due_ms){
            return Action::WAIT;
        }
        m_looking = true;
        m_woke_ms = now_ms;
        return Action::WAKE;
    }
    const uint64_t looked_ms = now_ms - m_woke_ms;
    if (looked_ms < WAKE_MS){
        return Action::WAIT;
    }
    const bool first = m_taken == 0 && m_misses == 0;
    if (hearts){
        m_watch = m_watch || first;
        m_misses = 0;
        m_looking = false;
        return Action::TAKE;
    }
    //  (In the first round it is not known yet if they can be seen at all.)
    if (!m_watch && !first){
        m_looking = false;
        return Action::TAKE;
    }
    if (looked_ms < WAKE_MS + LOOK_MS){
        return Action::WAIT;
    }
    m_looking = false;
    if (!m_watch){
        return Action::TAKE;
    }
    m_misses++;
    if (m_misses >= MISSES){
        return Action::HEARTS_GONE;
    }
    m_due_ms = now_ms + AGAIN_MS;
    return Action::WAIT;
}

void DragonRounds::taken(uint64_t now_ms){
    m_taken++;
    m_due_ms = now_ms + m_every_ms;
}



namespace{

class Test_DragonParts : public UnitTest{
public:
    Test_DragonParts()
        : UnitTest("NintendoSwitch::ZeldaTotK::DragonParts - the presses, the rounds and the hearts")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        using Action = DragonRounds::Action;

        //  The presses.
        const std::vector<DragonPress> spike = plan_dragon_part(DragonPart::SPIKE, 2, 1500, 5);
        check(spike.size() == 5 && spike[0].button == DragonButton::A && spike[4].button == DragonButton::A,
            "a spike: only A");
        const std::vector<DragonPress> horn = plan_dragon_part(DragonPart::HIT, 2, 1500, 5);
        check(horn.size() == 7 && horn[0].button == DragonButton::Y && horn[1].button == DragonButton::Y &&
            horn[0].wait_ms == 1000 && horn[1].wait_ms == 2500 && horn[2].button == DragonButton::A,
            "a horn: the swings, the fall, then A");

        //  The hearts: "count" of them on a sky.
        auto picture = [](size_t width, size_t height, size_t count, uint32_t heart, uint32_t ground){
            ImageRGB32 image(width, height);
            image.fill(ground);
            for (size_t c = 0; c < count; c++){
                const size_t x0 = width * 4 / 100 + c % 14 * (width * 2 / 100);
                const size_t y0 = height * 6 / 100 + c / 14 * (height * 4 / 100);
                for (size_t y = 0; y < height * 26 / 1000; y++){
                    for (size_t x = 0; x < width * 15 / 1000; x++){
                        image.pixel(x0 + x, y0 + y) = heart;
                    }
                }
            }
            return image;
        };
        const uint32_t sky = 0xff7fb2e6;
        check(sees_hearts(picture(1920, 1080, 3, 0xffff3a2c, sky)), "three hearts at 1080 rows");
        check(sees_hearts(picture(1280, 720, 1, 0xffff3a2c, sky)), "one heart at 720 rows");
        check(sees_hearts(picture(1280, 720, 26, 0xffe5463c, 0xfff4f4f4)), "two rows of hearts, washed out, in front of a cloud");
        check(!sees_hearts(picture(1920, 1080, 0, 0, sky)), "a sky has no hearts");
        check(!sees_hearts(picture(1920, 1080, 0, 0, 0xffc77b4a)), "the sky of a sunset has no hearts");
        check(!sees_hearts(picture(1920, 1080, 0, 0, 0xff000000)), "a black screen has no hearts");
        check(!sees_hearts(ImageRGB32(16, 16)), "a picture that is too small");

        //  The rounds, looked at every half second.
        struct Did{
            Action action;
            uint64_t at;
        };
        auto play = [](DragonRounds& rounds, uint64_t& now, uint64_t until, bool hearts, std::vector<Did>& did){
            for (; now < until; now += 500){
                const Action action = rounds.next(now, hearts);
                if (action == Action::WAIT){
                    continue;
                }
                did.push_back({action, now});
                if (action == Action::TAKE){
                    now += 5000;
                    rounds.taken(now);
                }else if (action != Action::WAKE){
                    now += 500;
                    return;
                }
            }
        };
        {
            DragonRounds rounds(3, 610000);
            uint64_t now = 0;
            std::vector<Did> did;
            play(rounds, now, 3000000, true, did);
            check(did.size() == 7 && did[0].action == Action::WAKE && did[1].action == Action::TAKE &&
                did[1].at == 1500 && did[3].action == Action::TAKE && did[6].action == Action::DONE &&
                rounds.rounds() == 3 && rounds.watches_hearts(), "three rounds and done: " + std::to_string(did.size()));
            if (did.size() == 7){
                check(did[2].at - did[1].at >= 615000 && did[2].at - did[1].at < 617000,
                    "ten minutes and a bit between two parts: " + std::to_string(did[2].at - did[1].at));
            }
        }
        //  The hearts go away for half a minute (a cutscene), and later for
        //  good: nothing is taken without them.
        {
            DragonRounds rounds(0, 610000);
            uint64_t now = 0;
            std::vector<Did> did;
            play(rounds, now, 100000, true, did);
            check(did.size() == 2 && rounds.rounds() == 1, "the first part");
            did.clear();
            play(rounds, now, 640000, false, did);
            check(did.size() == 1 && did[0].action == Action::WAKE && rounds.rounds() == 1, "without hearts it only looks");
            play(rounds, now, 720000, true, did);
            check(did.size() == 3 && did[1].action == Action::WAKE && did[2].action == Action::TAKE && rounds.rounds() == 2,
                "a minute later they are back, and it takes the part");
            did.clear();
            play(rounds, now, 5000000, false, did);
            check(did.size() == 4 && did[0].action == Action::WAKE && did[2].action == Action::WAKE &&
                did[3].action == Action::HEARTS_GONE && rounds.rounds() == 2,
                "three times without hearts, and it stops: " + std::to_string(did.size()));
        }
        //  Hearts that are never seen: it goes on without them.
        {
            DragonRounds rounds(2, 610000);
            uint64_t now = 0;
            std::vector<Did> did;
            play(rounds, now, 3000000, false, did);
            check(did.size() == 5 && did[1].action == Action::TAKE && did[1].at == 11500 && did[3].action == Action::TAKE &&
                did[4].action == Action::DONE && !rounds.watches_hearts(), "without the check: " + std::to_string(did.size()));
        }

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_DragonParts(UnitTestDatabase& database){
    database.add<Test_DragonParts>();
}



DragonParts_Descriptor::DragonParts_Descriptor()
    : SingleSwitchProgramDescriptor(
        "ZeldaTotK:DragonParts",
        "Zelda: TotK", "Dragon Parts",
        "",
        "Stand on the Light Dragon and take a part of it every ten minutes.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::OPTIONAL_,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct DragonParts_Descriptor::Stats : public StatsTracker{
    Stats()
        : rounds(m_stats["Rounds"])
    {
        m_display_order.emplace_back("Rounds");
    }
    std::atomic<uint64_t>& rounds;
};
std::unique_ptr<StatsTracker> DragonParts_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}

DragonParts::DragonParts()
    : HOW_TO(
        "<b>Before you start:</b> glide down onto the Light Dragon, with clothes or food against the cold for as "
        "long as you want to stay. It is the only dragon that never leaves the sky. Then stand still in one of "
        "these places:<br>"
        "- For the shard of a spike: on its back, against a spike that glows, so that the game offers to pick it up "
        "with A.<br>"
        "- For a piece of its horn: on its head, close in front of a horn and facing it, with a weapon that you can "
        "spare: every round wears it down. The piece can also fall off the dragon, so a spike is the surer choice.<br><br>"
        "The program takes the part, waits until the dragon has a new one, takes that one, and so on. It does not "
        "walk or aim, so Link has to stand right. Talons and fangs need aiming and are not for this program. The ten "
        "minutes only count while the game goes on, not in a menu.<br><br>"
        "Turn off the companions (the avatars of the sages) first, and save the game yourself before you go.<br><br>"
        "Experimental: made from guides, not tried on a Switch yet. Watch the first two rounds."
    )
    , PART(
        "<b>What to take:</b>",
        {
            {DragonPart::SPIKE, "spike", "Spike: pick up with A"},
            {DragonPart::HIT,   "hit",   "Horn or scale: hit with Y, pick up with A"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        DragonPart::SPIKE
    )
    , ROUNDS(
        "<b>Rounds:</b><br>How many parts to take. 0 goes on until you stop it. When you hit a horn: no more than your "
        "weapon can take.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 9999
    )
    , EVERY_SECONDS(
        "<b>Seconds from one part to the next:</b><br>The game needs 600. A little more makes sure of it.",
        LockMode::LOCK_WHILE_RUNNING,
        610, 30, 3600
    )
    , SWINGS(
        "<b>Swings:</b><br>How many times Y in one round. The first one may only draw the weapon.",
        LockMode::LOCK_WHILE_RUNNING,
        2, 1, 10
    )
    , FALL_MS(
        "<b>Wait after the last swing (ms):</b><br>Until the piece lies still at Link's feet.",
        LockMode::LOCK_WHILE_RUNNING,
        1500, 0, 30000
    )
    , PICKS(
        "<b>A to pick up:</b><br>How many presses in one round.",
        LockMode::LOCK_WHILE_RUNNING,
        5, 1, 30
    )
    , GO_HOME_WHEN_DONE(false)
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(PART);
    PA_ADD_OPTION(ROUNDS);
    PA_ADD_OPTION(EVERY_SECONDS);
    PA_ADD_OPTION(SWINGS);
    PA_ADD_OPTION(FALL_MS);
    PA_ADD_OPTION(PICKS);
    PA_ADD_OPTION(GO_HOME_WHEN_DONE);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void DragonParts::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    DragonParts_Descriptor::Stats& stats = env.current_stats<DragonParts_Descriptor::Stats>();

    const std::vector<DragonPress> plan = plan_dragon_part(PART, (uint8_t)SWINGS, (uint16_t)FALL_MS, (uint8_t)PICKS);
    DragonRounds rounds((uint16_t)ROUNDS, (uint64_t)(uint16_t)EVERY_SECONDS * 1000);
    //  On a dragon the sky goes by: a picture that stands still for this long
    //  is a menu, or a console that sleeps.
    AIPlaysAll::StillPicture still(180000);

    const std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
    auto now_ms = [&]{
        return (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start
        ).count();
    };

    while (true){
        const VideoSnapshot snapshot = env.console.video().snapshot();
        if (snapshot && still.look(now_ms(), *snapshot.frame)){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The picture has not changed for three minutes: the game does not go on. Is a menu open, or does the "
                "console sleep?",
                env.console
            );
        }
        const bool hearts = snapshot && sees_hearts(*snapshot.frame);
        switch (rounds.next(now_ms(), hearts)){
        case DragonRounds::Action::WAIT:
            break;
        case DragonRounds::Action::WAKE:
            pbf_press_button(context, BUTTON_ZL, 120ms, 100ms);
            context.wait_for_all_requests();
            break;
        case DragonRounds::Action::TAKE:
            for (const DragonPress& press : plan){
                pbf_press_button(
                    context, press.button == DragonButton::Y ? BUTTON_Y : BUTTON_A,
                    Milliseconds(press.hold_ms), Milliseconds(press.wait_ms)
                );
            }
            context.wait_for_all_requests();
            rounds.taken(now_ms());
            if (rounds.rounds() == 1){
                env.log(
                    rounds.watches_hearts()
                        ? "The hearts are at the top left: before each round the program looks if they are still there."
                        : "No hearts are seen at the top left: the program goes on without looking for them.",
                    COLOR_BLUE
                );
            }
            env.log("Round " + std::to_string(rounds.rounds()) + " is done.");
            stats.rounds++;
            env.update_stats();
            send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);
            break;
        case DragonRounds::Action::DONE:
            GO_HOME_WHEN_DONE.run_end_of_program(context);
            send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
            return;
        case DragonRounds::Action::HEARTS_GONE:
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The hearts at the top left are gone: Link fell off the dragon, or a menu is open. The program pressed "
                "nothing but ZL since then.",
                env.console
            );
        }
        context.wait_for(std::chrono::milliseconds(500));
    }
}



}
}
}
