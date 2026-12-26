/*  AIPlaysAll Mega Man Star Force
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <string>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/Exceptions/OperationFailedExceptionWithScreenshot.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Notifications/ProgramNotifications.h"
#include "CommonFramework/ProgramStats/StatsTracking.h"
#include "CommonFramework/VideoPipeline/VideoOverlayScopes.h"
#include "CommonTools/Async/InferenceRoutines.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "AIPlaysAll_StarForce.h"

namespace PokemonAutomation{
namespace AIPlaysAll{

using namespace NintendoSwitch;


namespace{

//  A part of the picture, in the pixels of 1280 x 720.
ImageFloatBox part(int x, int y, int width, int height){
    return ImageFloatBox(x / 1280., y / 720., width / 1280., height / 720.);
}
const ImageFloatBox& cipher_bar(){
    static const ImageFloatBox BOX = part(800, 128, 80, 30);
    return BOX;
}
//  Where the red of the Custom Screen is: the OK at the upper right, and a
//  place more to the left, where Auto Controller 2 looks.
const ImageFloatBox& custom_ok(){
    static const ImageFloatBox BOX = part(1204, 8, 64, 32);
    return BOX;
}
const ImageFloatBox& custom_red(){
    static const ImageFloatBox BOX = part(1070, 50, 30, 50);
    return BOX;
}
const ImageFloatBox& lower_screen(){
    static const ImageFloatBox BOX = part(975, 20, 290, 200);
    return BOX;
}
const ImageFloatBox& upper_screen_corner(){
    static const ImageFloatBox BOX = part(15, 500, 290, 200);
    return BOX;
}
const ImageFloatBox& upper_screen_top(){
    static const ImageFloatBox BOX = part(200, 60, 560, 280);
    return BOX;
}
const ImageFloatBox& talk_corner(){
    static const ImageFloatBox BOX = part(800, 655, 140, 40);
    return BOX;
}
const ImageFloatBox& talk_face(){
    static const ImageFloatBox BOX = part(45, 530, 120, 150);
    return BOX;
}

//  The part of the pixels that are a lit red.
double red_share(const ImageViewRGB32& image){
    size_t red = 0;
    for (size_t y = 0; y < image.height(); y++){
        for (size_t x = 0; x < image.width(); x++){
            const Color color(image.pixel(x, y));
            const int r = color.red();
            const int g = color.green();
            const int b = color.blue();
            const int low = std::min(g, b);
            const int high = std::max(g, b);
            red += r >= 150 && high < r && (r - low) * 10 >= r * 6 && (high - low) * 2 <= r ? 1 : 0;
        }
    }
    const size_t total = image.width() * image.height();
    return total == 0 ? 0 : (double)red / (double)total;
}

//  The light ground of the talk.
bool light_ground(const ImageViewRGB32& image){
    const ImageStats stats = image_stats(image);
    return stats.count > 0 && stats.stddev.sum() <= 45
        && stats.average.r >= 210 && stats.average.g >= 210 && stats.average.b >= 210;
}


//  Any of the readers of the screen, to wait for.
class ReaderDetector : public StaticScreenDetector{
public:
    using Reader = bool (*)(const ImageViewRGB32&);
    ReaderDetector(Reader reader, const ImageFloatBox& box)
        : m_reader(reader)
        , m_box(box)
    {}
    virtual void make_overlays(VideoOverlaySet& items) const override{
        items.add(COLOR_RED, m_box);
    }
    virtual bool detect(const ImageViewRGB32& screen) override{
        return m_reader(screen);
    }

private:
    Reader m_reader;
    ImageFloatBox m_box;
};
using ReaderWatcher = DetectorToFinder<ReaderDetector>;

bool talk_started(const ImageViewRGB32& screen){
    return read_sf3_talk(screen) != Sf3Talk::NONE;
}
bool talk_text_over(const ImageViewRGB32& screen){
    return read_sf3_talk(screen) != Sf3Talk::TEXT;
}


constexpr int MAX_LIST_TRIES = 3;
constexpr int MAX_ENCOUNTERS = 4;
constexpr int MAX_TURNS = 6;

}



uint16_t sf_cipher_count(SfGame game){
    return game == SfGame::STAR_FORCE_3 ? 52 : 60;
}

PadPlan plan_sf_cipher_list(SfGame game){
    switch (game){
    case SfGame::STAR_FORCE_1:
        //  The menu, the mail, the ciphers.
        return {
            pad_button(BUTTON_X, 50, 800),
            pad_stick(0, -1, 50, 50),
            pad_stick(1, 0, 50, 50),
            pad_button(BUTTON_A, 50, 400),
            pad_button(BUTTON_Y, 50, 50),
        };
    case SfGame::STAR_FORCE_2:
        return {
            pad_button(BUTTON_X, 50, 800),
            pad_stick(0, -1, 50, 50),
            pad_button(BUTTON_A, 50, 400),
            pad_button(BUTTON_Y, 50, 50),
        };
    case SfGame::STAR_FORCE_3:
        //  The talk with Hang Ten.
        return {
            pad_button(BUTTON_A, 50, 50),
            pad_button(BUTTON_B, 800, 50),
            pad_button(BUTTON_A, 50, 50),
        };
    }
    return {};
}

uint32_t sf_cipher_reward_ms(SfGame game, bool first_reward){
    switch (game){
    case SfGame::STAR_FORCE_1:
        return 5500;
    case SfGame::STAR_FORCE_2:
        return first_reward ? 9000 : 6000;
    case SfGame::STAR_FORCE_3:
        return 14000;
    }
    return 14000;
}

PadPlan plan_sf2_item_cards(){
    return {
        pad_button(BUTTON_Y, 50, 50),
        pad_button(BUTTON_A, 100, 50),
        pad_button(BUTTON_A, 50, 1200),
        //  Two tabs further.
        pad_button(BUTTON_ZR, 50, 50),
        pad_button(BUTTON_ZR, 50, 50),
    };
}

PadPlan plan_sf1_wave_cards(){
    PadPlan plan;
    for (uint16_t card = 0; card < SF1_WAVE_CARDS; card++){
        if (card > 0){
            plan.emplace_back(pad_stick(0, -1, 50, 80));
        }
        const int copies = card + 1 < SF1_WAVE_CARDS ? 5 : 1;
        for (int copy = 0; copy < copies; copy++){
            plan.emplace_back(pad_button(BUTTON_A, 50, 80));
        }
    }
    return plan;
}

PadPlan plan_sf_down(uint32_t count){
    return PadPlan(count, pad_stick(0, -1, 50, 50));
}

PadPlan plan_sf3_encounter(){
    PadPlan plan;
    for (int step = 0; step < 10; step++){
        PadPress down = pad_stick(0, -1, 50, 0);
        PadPress right = pad_stick(1, 0, 50, 0);
        down.buttons = BUTTON_B | BUTTON_ZR;
        right.buttons = BUTTON_B | BUTTON_ZR;
        plan.emplace_back(down);
        plan.emplace_back(right);
    }
    //  Held, not pressed: it must not pick a card when the Custom Screen
    //  opens.
    plan.emplace_back(pad_button(BUTTON_A, 7000, 0));
    return plan;
}

PadPlan plan_sf3_pick_card(bool put_back){
    PadPlan plan;
    if (put_back){
        plan.emplace_back(pad_button(BUTTON_B, 50, 150));
        plan.emplace_back(pad_button(BUTTON_B, 50, 150));
    }
    //  Twice, in case a press is missed: a second A on a card that is picked
    //  does nothing.
    for (int time = 0; time < 2; time++){
        plan.emplace_back(pad_button(BUTTON_PLUS, 50, 80));     //  To OK.
        plan.emplace_back(pad_dpad(DPAD_DOWN, 50, 80));
        plan.emplace_back(pad_dpad(DPAD_RIGHT, 50, 80));
        plan.emplace_back(pad_button(BUTTON_A, 80, 120));
        plan.emplace_back(pad_button(BUTTON_PLUS, 50, 200));
    }
    return plan;
}



bool sf_cipher_list_open(const ImageViewRGB32& screen){
    const ImageStats stats = image_stats(extract_box_reference(screen, cipher_bar()));
    return stats.count > 0 && stats.stddev.sum() <= 45
        && stats.average.r >= 180
        && stats.average.g >= 95 && stats.average.g <= 185
        && stats.average.b <= 90;
}
bool sf3_custom_screen_open(const ImageViewRGB32& screen){
    return red_share(extract_box_reference(screen, custom_red())) >= 0.85
        || red_share(extract_box_reference(screen, custom_ok())) >= 0.40;
}
bool sf_lower_screen_black(const ImageViewRGB32& screen){
    return read_plain_screen(screen, lower_screen()) == PlainScreen::BLACK;
}
bool sf_upper_screen_white(const ImageViewRGB32& screen){
    return read_plain_screen(screen, upper_screen_corner()) == PlainScreen::WHITE
        && read_plain_screen(screen, upper_screen_top()) == PlainScreen::WHITE;
}
Sf3Talk read_sf3_talk(const ImageViewRGB32& screen){
    if (!light_ground(extract_box_reference(screen, talk_corner())) || sf_upper_screen_white(screen)){
        return Sf3Talk::NONE;
    }
    return light_ground(extract_box_reference(screen, talk_face())) ? Sf3Talk::TEXT : Sf3Talk::FACE;
}



namespace{

class Test_StarForce : public UnitTest{
public:
    Test_StarForce()
        : UnitTest("AIPlaysAll::StarForce - the ways to the lists and the readers of the screen")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };

        check(sf_cipher_count(SfGame::STAR_FORCE_1) == 60, "60 ciphers in 1");
        check(sf_cipher_count(SfGame::STAR_FORCE_2) == 60, "60 ciphers in 2");
        check(sf_cipher_count(SfGame::STAR_FORCE_3) == 52, "52 ciphers in 3");
        check(
            sf_cipher_reward_ms(SfGame::STAR_FORCE_2, true) > sf_cipher_reward_ms(SfGame::STAR_FORCE_2, false),
            "the first reward of 2 takes longer"
        );
        for (SfGame game : {SfGame::STAR_FORCE_1, SfGame::STAR_FORCE_2, SfGame::STAR_FORCE_3}){
            const PadPlan plan = plan_sf_cipher_list(game);
            check(!plan.empty() && plan_ms(plan) < 3000, "a short way to the list");
        }
        check(plan_sf_down(0).empty() && plan_sf_down(59).size() == 59, "the presses down");

        //  18 cards with five of each, one with one, and 18 downs.
        size_t downs = 0;
        size_t picks = 0;
        for (const PadPress& press : plan_sf1_wave_cards()){
            downs += press.stick_y == -1 ? 1 : 0;
            picks += press.buttons == BUTTON_A ? 1 : 0;
        }
        check(downs == 18 && picks == 18 * 5 + 1, "the Wave Cards: " + std::to_string(downs) + ", " + std::to_string(picks));

        //  Into a corner: never up or left, so the player stays there. And
        //  A is held at the end.
        const PadPlan encounter = plan_sf3_encounter();
        for (const PadPress& press : encounter){
            check(press.stick_x >= 0 && press.stick_y <= 0, "not out of the corner");
        }
        check(!encounter.empty() && encounter.back().buttons == BUTTON_A && encounter.back().hold_ms >= 5000, "A held");
        const PadPlan pick = plan_sf3_pick_card(false);
        const PadPlan pick_again = plan_sf3_pick_card(true);
        check(pick.back().buttons == BUTTON_PLUS && pick_again.back().buttons == BUTTON_PLUS, "on OK at the end");
        check(pick_again.size() == pick.size() + 2 && pick_again.front().buttons == BUTTON_B, "B first, later on");

        //  The screens, made up: the colours where they are in the game.
        auto fill = [](ImageRGB32& image, int x, int y, int width, int height, uint32_t color){
            for (int row = y; row < y + height; row++){
                for (int column = x; column < x + width; column++){
                    image.pixel((size_t)column, (size_t)row) = color;
                }
            }
        };
        auto game_screen = [&]{
            ImageRGB32 image(1280, 720);
            fill(image, 0, 0, 1280, 720, 0xff102050);
            fill(image, 0, 0, 960, 720, 0xff205030);
            fill(image, 300, 200, 200, 300, 0xffe0b020);
            fill(image, 960, 0, 320, 240, 0xff405060);
            fill(image, 1000, 60, 100, 100, 0xffe0e0a0);
            return image;
        };
        const ImageRGB32 game = game_screen();
        check(!sf_cipher_list_open(game) && !sf3_custom_screen_open(game), "the game: no list, no Custom Screen");
        check(!sf_lower_screen_black(game) && !sf_upper_screen_white(game), "the game: nothing black or white");
        check(read_sf3_talk(game) == Sf3Talk::NONE, "the game: no talk");

        ImageRGB32 list = game_screen();
        fill(list, 700, 120, 240, 45, 0xffe58e0e);
        check(sf_cipher_list_open(list), "the orange bar of the list");
        fill(list, 820, 130, 40, 20, 0xffffffff);
        check(!sf_cipher_list_open(list), "a bar with something in it is another one");

        //  OK: a red button with white letters. Dimmed after the battle.
        ImageRGB32 custom = game_screen();
        fill(custom, 1200, 5, 72, 36, 0xffd01818);
        fill(custom, 1220, 16, 30, 16, 0xffffffff);
        check(sf3_custom_screen_open(custom), "the lit OK");
        fill(custom, 1200, 5, 72, 36, 0xff640c0c);
        fill(custom, 1220, 16, 30, 16, 0xff808080);
        check(!sf3_custom_screen_open(custom), "the dimmed OK of the result");
        fill(custom, 1060, 45, 50, 60, 0xffe02030);
        check(sf3_custom_screen_open(custom), "the red more to the left");
        fill(custom, 1060, 45, 50, 60, 0xffe58e0e);
        check(!sf3_custom_screen_open(custom), "orange is not red");

        ImageRGB32 over = game_screen();
        fill(over, 960, 0, 320, 240, 0xff000000);
        check(sf_lower_screen_black(over), "the lower screen black");

        ImageRGB32 noise = game_screen();
        fill(noise, 0, 0, 960, 720, 0xffffffff);
        check(sf_upper_screen_white(noise), "the upper screen white");
        check(read_sf3_talk(noise) == Sf3Talk::NONE, "white all over is not a talk");

        ImageRGB32 talk = game_screen();
        fill(talk, 20, 510, 920, 200, 0xfff5fff3);
        check(!sf_upper_screen_white(talk), "a talk is not a white screen");
        check(read_sf3_talk(talk) == Sf3Talk::TEXT, "a talk without a face");
        fill(talk, 45, 530, 120, 150, 0xff2060c0);
        check(read_sf3_talk(talk) == Sf3Talk::FACE, "a talk with a face");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_StarForce(UnitTestDatabase& database){
    database.add<Test_StarForce>();
}


void add_star_force_programs(std::vector<PanelEntry>& list){
    list.emplace_back("---- Star Force ----");
    list.emplace_back(std::make_unique<SfCipherMail_Descriptor>());
    list.emplace_back(std::make_unique<SfCommandCards_Descriptor>());
    list.emplace_back(std::make_unique<SfBattleFarm_Descriptor>());
}



SfCipherMail_Descriptor::SfCipherMail_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MegaManSF:CipherMail",
        "Mega Man SF", "Cipher Mail",
        "",
        "Get the rewards of all the ciphers of Star Force 1, 2 or 3.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct SfCipherMail_Descriptor::Stats : public StatsTracker{
    Stats()
        : received(m_stats["Received"])
        , skipped(m_stats["Skipped"])
    {
        m_display_order.emplace_back("Received");
        m_display_order.emplace_back("Skipped");
    }

    std::atomic<uint64_t>& received;
    std::atomic<uint64_t>& skipped;
};
std::unique_ptr<StatsTracker> SfCipherMail_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> SfCipherMail_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<SfCipherMail>();
}


SfCipherMail::SfCipherMail()
    : HOW_TO(
        "<b>Before you start:</b> in the settings of the collection, leave Screen Layout at Left/Right. For Star "
        "Force 1 and 2, stand anywhere outside with nothing open. For Star Force 3, stand in front of Hang Ten "
        "(Ken's Wizard), facing him.<br><br>"
        "The program goes through the list from top to bottom and gets each reward: cards, abilities and items. "
        "A cipher whose reward you have already is skipped. All of them take 10 to 20 minutes. Some rewards "
        "are strong and make the story a lot easier. Save when it is done.<br><br>"
        "Experimental: not tried on a Switch yet with this program."
    )
    , GAME(
        "<b>Game:</b>",
        {
            {SfGame::STAR_FORCE_1, "sf1", "Star Force 1"},
            {SfGame::STAR_FORCE_2, "sf2", "Star Force 2"},
            {SfGame::STAR_FORCE_3, "sf3", "Star Force 3"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        SfGame::STAR_FORCE_1
    )
    , FIRST(
        "<b>Start with cipher:</b><br>1 for all of them. The log says which one it is at, so you can go on from "
        "there.",
        LockMode::LOCK_WHILE_RUNNING,
        1, 1, 60
    )
    , CHECK_LIST(
        "<b>Check that the list is open:</b><br>By its orange bar. Turn this off only if the program says that "
        "the list does not open while it does.",
        LockMode::LOCK_WHILE_RUNNING, true
    )
    , EXTRA_MS(
        "<b>Extra time after a reward (ms):</b><br>Make it longer if the next cipher starts too soon.",
        LockMode::LOCK_WHILE_RUNNING,
        0, 0, 30000
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(GAME);
    PA_ADD_OPTION(FIRST);
    PA_ADD_OPTION(CHECK_LIST);
    PA_ADD_OPTION(EXTRA_MS);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void SfCipherMail::open_list(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    for (int tries = 1;; tries++){
        press_plan(context, plan_sf_cipher_list(GAME));
        context.wait_for_all_requests();
        if (!CHECK_LIST){
            context.wait_for(Milliseconds(1200));
            return;
        }
        ReaderWatcher open(
            "CipherList", std::chrono::milliseconds(150), sf_cipher_list_open, cipher_bar()
        );
        if (wait_until(env.console, context, std::chrono::milliseconds(3000), {open}) >= 0){
            context.wait_for(Milliseconds(300));
            return;
        }
        if (tries >= MAX_LIST_TRIES){
            OperationFailedExceptionWithScreenshot::fire(
                ErrorReportMode::NO_ERROR_REPORT,
                "The list of ciphers does not open. Is Screen Layout at Left/Right, is this the right game, and "
                "is nothing else open?",
                env.console
            );
        }
        env.log("The list of ciphers is not there. Closing whatever is open.", COLOR_ORANGE);
        press_plan(context, plan_mash(BUTTON_B, 4000));
        context.wait_for_all_requests();
    }
}

//  After an entry that did not make the screen black. Always "no" without the
//  check of the list.
bool SfCipherMail::list_is_closed(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    if (!CHECK_LIST){
        return false;
    }
    context.wait_for_all_requests();
    ReaderWatcher open(
        "CipherList", std::chrono::milliseconds(50), sf_cipher_list_open, cipher_bar()
    );
    return wait_until(env.console, context, std::chrono::milliseconds(1000), {open}) < 0;
}

void SfCipherMail::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SfCipherMail_Descriptor::Stats& stats = env.current_stats<SfCipherMail_Descriptor::Stats>();
    const SfGame game = GAME;
    const uint16_t count = sf_cipher_count(game);

    bool in_list = false;
    bool first_reward = true;
    for (uint16_t index = (uint16_t)((uint16_t)FIRST - 1); index < count; index++){
        if (in_list){
            press_plan(context, plan_sf_down(1));
        }else{
            open_list(env, context);
            press_plan(context, plan_sf_down(index));
        }
        const std::string name = "Cipher " + std::to_string(index + 1) + " of " + std::to_string(count);
        if (press_until_plain_screen(env.console, context, {pad_button(BUTTON_A, 50, 1200)}, true, false)){
            env.log(name + ": received.", COLOR_BLUE);
            press_plan(context, plan_mash(BUTTON_B, sf_cipher_reward_ms(game, first_reward) + (uint16_t)EXTRA_MS));
            context.wait_for_all_requests();
            first_reward = false;
            in_list = false;
            stats.received++;
        }else if (list_is_closed(env, context)){
            env.log(name + ": no black screen, but the list is closed: received.", COLOR_BLUE);
            press_plan(context, plan_mash(BUTTON_B, sf_cipher_reward_ms(game, first_reward) + (uint16_t)EXTRA_MS));
            context.wait_for_all_requests();
            first_reward = false;
            in_list = false;
            stats.received++;
        }else{
            env.log(name + ": no black screen, so it was received before.");
            in_list = true;
            stats.skipped++;
        }
        env.update_stats();
    }
    press_plan(context, plan_mash(BUTTON_B, 3000));
    context.wait_for_all_requests();
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



SfCommandCards_Descriptor::SfCommandCards_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MegaManSF:CommandCards",
        "Mega Man SF", "Command Cards",
        "",
        "Get all the item cards of Star Force 2, or the Wave Cards of Star Force 1.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct SfCommandCards_Descriptor::Stats : public StatsTracker{
    Stats()
        : received(m_stats["Received"])
        , skipped(m_stats["Skipped"])
    {
        m_display_order.emplace_back("Received");
        m_display_order.emplace_back("Skipped");
    }

    std::atomic<uint64_t>& received;
    std::atomic<uint64_t>& skipped;
};
std::unique_ptr<StatsTracker> SfCommandCards_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> SfCommandCards_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<SfCommandCards>();
}


SfCommandCards::SfCommandCards()
    : HOW_TO(
        "<b>Before you start:</b> for the item cards of Star Force 2, be on the Omega-Xis screen. The program opens "
        "the Wave Command Cards, goes to the item cards and gets all 47; one that you have already is skipped. "
        "For the Wave Cards of Star Force 1, open their menu and put the cursor on the first one. The program "
        "gets five of each and then Andromeda, without looking at the screen.<br><br>"
        "Experimental: not tried on a Switch yet with this program."
    )
    , CARDS(
        "<b>Cards:</b>",
        {
            {Cards::SF2_ITEMS, "sf2-items", "Star Force 2: item cards"},
            {Cards::SF1_WAVE, "sf1-wave", "Star Force 1: Wave Cards"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Cards::SF2_ITEMS
    )
    , NOTIFICATIONS({
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(CARDS);
    PA_ADD_OPTION(NOTIFICATIONS);
}

void SfCommandCards::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SfCommandCards_Descriptor::Stats& stats = env.current_stats<SfCommandCards_Descriptor::Stats>();

    if (CARDS == Cards::SF1_WAVE){
        press_plan(context, plan_sf1_wave_cards());
        context.wait_for_all_requests();
        stats.received += SF1_WAVE_CARDS;
        env.update_stats();
        send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
        return;
    }

    bool in_list = false;
    for (uint16_t index = 0; index < SF2_ITEM_CARDS; index++){
        if (in_list){
            press_plan(context, plan_sf_down(1));
        }else{
            press_plan(context, plan_sf2_item_cards());
            press_plan(context, plan_sf_down(index));
        }
        const std::string name = "Item card " + std::to_string(index + 1) + " of " + std::to_string(SF2_ITEM_CARDS);
        if (press_until_plain_screen(env.console, context, {pad_button(BUTTON_A, 50, 1200)}, true, false)){
            env.log(name + ": received.", COLOR_BLUE);
            pbf_press_button(context, BUTTON_B, Milliseconds(2500), Milliseconds(100));
            context.wait_for_all_requests();
            in_list = false;
            stats.received++;
        }else{
            env.log(name + ": no black screen, so it was probably received before.");
            in_list = true;
            stats.skipped++;
        }
        env.update_stats();
    }
    if (stats.received == 0){
        env.log(
            "No card was received: you have them all, or the list was not open. The program starts on the "
            "Omega-Xis screen.",
            COLOR_ORANGE
        );
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



SfBattleFarm_Descriptor::SfBattleFarm_Descriptor()
    : SingleSwitchProgramDescriptor(
        "MegaManSF:BattleFarm",
        "Mega Man SF", "Battle Farm (SF3)",
        "",
        "Win battles in Star Force 3 with one card, for zenny, Noise Frags and abilities.",
        PanelQualityStanding::EXPERIMENTAL,
        ProgramControllerClass::StandardController_NoRestrictions,
        FeedbackType::REQUIRED,
        AllowCommandsWhenRunning::DISABLE_COMMANDS
    )
{}

struct SfBattleFarm_Descriptor::Stats : public StatsTracker{
    Stats()
        : battles(m_stats["Battles"])
        , noise(m_stats["Noise Changes refused"])
        , retries(m_stats["Retries"])
    {
        m_display_order.emplace_back("Battles");
        m_display_order.emplace_back("Noise Changes refused", HIDDEN_IF_ZERO);
        m_display_order.emplace_back("Retries", HIDDEN_IF_ZERO);
    }

    std::atomic<uint64_t>& battles;
    std::atomic<uint64_t>& noise;
    std::atomic<uint64_t>& retries;
};
std::unique_ptr<StatsTracker> SfBattleFarm_Descriptor::make_stats() const{
    return std::unique_ptr<StatsTracker>(new Stats());
}
std::unique_ptr<GameConsole::ConsoleProgramInstance> SfBattleFarm_Descriptor::make_instance(
    GameConsole::ConsoleSystemSession&
) const{
    return std::make_unique<SfBattleFarm>();
}


SfBattleFarm::SfBattleFarm()
    : HOW_TO(
        "<b>Before you start</b>, in the settings of the collection: Screen Layout at Left/Right with the other "
        "sliders as they were, Assist Controls at Hold to Activate (ZR), Speed Boost on and Encounter Rate at Maximum. On "
        "a Switch 2, turn off HDR.<br><br>"
        "In Star Force 3: make Radar Missile the regular card (REG) of your folder and use that folder. Go to "
        "School Gate CC, stand in the corner at the bottom, and start the program there.<br><br>"
        "Each battle uses the regular card, which finds the viruses by itself. A Noise Change is refused. With "
        "the ability Zenny Finder a battle gives about 1000 zenny.<br><br>"
        "Experimental: not tried on a Switch yet with this program."
    )
    , BATTLES(
        "<b>Battles:</b><br>0 goes on until you stop the program.",
        LockMode::UNLOCK_WHILE_RUNNING,
        0, 0, 60000
    )
    , NOTIFICATION_STATUS_UPDATE("Status Update", true, false, std::chrono::seconds(3600))
    , NOTIFICATIONS({
        &NOTIFICATION_STATUS_UPDATE,
        &NOTIFICATION_PROGRAM_FINISH,
        &NOTIFICATION_ERROR_FATAL,
    })
{
    PA_ADD_STATIC(HOW_TO);
    PA_ADD_OPTION(BATTLES);
    PA_ADD_OPTION(NOTIFICATIONS);
}

//  From the white screen of a Noise Change to the end of the battle.
void SfBattleFarm::refuse_noise(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    env.log("Noise Change: refusing it.", COLOR_BLUE);
    context.wait_for_all_requests();
    context.wait_for(Milliseconds(500));

    ReaderWatcher started("Talk", std::chrono::milliseconds(100), talk_started, talk_corner());
    int seen = wait_until(env.console, context, std::chrono::milliseconds(10000), {started});
    if (seen >= 0){
        //  B held: through the text, until the question.
        pbf_press_button(context, BUTTON_B, Milliseconds(500), Milliseconds(0));
        context.wait_for_all_requests();
        ReaderWatcher question("Question", std::chrono::milliseconds(50), talk_text_over, talk_face());
        seen = run_until<ProControllerContext>(
            env.console, context,
            [](ProControllerContext& scope){
                pbf_press_button(scope, BUTTON_B, Milliseconds(5000), Milliseconds(0));
            },
            {question}
        );
    }
    if (seen >= 0){
        //  "No" is at the right.
        PadPlan no{
            pad_button(BUTTON_NONE, 0, 1000),
            pad_dpad(DPAD_RIGHT, 50, 50),
        };
        const PadPlan mash = plan_mash(BUTTON_A, 8000);
        no.insert(no.end(), mash.begin(), mash.end());
        ReaderWatcher over("BattleOver", std::chrono::milliseconds(50), sf_lower_screen_black, lower_screen());
        seen = run_until<ProControllerContext>(
            env.console, context,
            [&no](ProControllerContext& scope){
                press_plan(scope, no);
            },
            {over}
        );
    }
    if (seen < 0){
        OperationFailedExceptionWithScreenshot::fire(
            ErrorReportMode::NO_ERROR_REPORT,
            "The Noise Change could not be refused.",
            env.console
        );
    }
}

void SfBattleFarm::program(SingleSwitchProgramEnvironment& env, ProControllerContext& context){
    SfBattleFarm_Descriptor::Stats& stats = env.current_stats<SfBattleFarm_Descriptor::Stats>();
    const PadPlan encounter = plan_sf3_encounter();

    for (uint32_t battles = 0; (uint16_t)BATTLES == 0 || battles < (uint16_t)BATTLES;){
        send_program_status_notification(env, NOTIFICATION_STATUS_UPDATE);

        //  Into a battle.
        for (int tries = 1;; tries++){
            ReaderWatcher custom("CustomScreen", std::chrono::milliseconds(100), sf3_custom_screen_open, lower_screen());
            const int seen = run_until<ProControllerContext>(
                env.console, context,
                [&encounter](ProControllerContext& scope){
                    press_plan(scope, encounter);
                },
                {custom}
            );
            if (seen >= 0){
                break;
            }
            stats.retries++;
            env.update_stats();
            if (tries >= MAX_ENCOUNTERS){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "No battle started, or its Custom Screen is not recognised. Is Encounter Rate at Maximum, with "
                    "Hold to Activate, and is Screen Layout at Left/Right?",
                    env.console
                );
            }
            env.log("No battle yet. Closing whatever is open.", COLOR_ORANGE);
            press_plan(context, plan_mash(BUTTON_B, 2000));
            context.wait_for_all_requests();
        }
        env.log("Battle " + std::to_string(battles + 1), COLOR_PURPLE);

        //  The card, and again when the Custom Screen comes back.
        bool over = false;
        for (int turn = 1; !over; turn++){
            if (turn > MAX_TURNS){
                OperationFailedExceptionWithScreenshot::fire(
                    ErrorReportMode::NO_ERROR_REPORT,
                    "The battle does not end. Is Radar Missile the regular card of the folder that is used?",
                    env.console
                );
            }
            context.wait_for_all_requests();
            context.wait_for(Milliseconds(1000));
            press_plan(context, plan_sf3_pick_card(turn > 1));
            context.wait_for_all_requests();

            ReaderWatcher black("BattleOver", std::chrono::milliseconds(50), sf_lower_screen_black, lower_screen());
            ReaderWatcher white("NoiseChange", std::chrono::milliseconds(50), sf_upper_screen_white, upper_screen_corner());
            ReaderWatcher custom("CustomScreen", std::chrono::milliseconds(100), sf3_custom_screen_open, lower_screen());
            //  At first the Custom Screen of this turn is still there. After
            //  that fewer A's: in the next one they pick a card.
            int seen = run_until<ProControllerContext>(
                env.console, context,
                [](ProControllerContext& scope){
                    press_plan(scope, plan_mash(BUTTON_A, 5000));
                },
                {black, white}
            );
            if (seen < 0){
                seen = run_until<ProControllerContext>(
                    env.console, context,
                    [](ProControllerContext& scope){
                        press_plan(scope, plan_mash(BUTTON_A, 15000, 50, 350));
                    },
                    {black, white, custom}
                );
            }
            switch (seen){
            case 0:
                over = true;
                break;
            case 1:
                stats.noise++;
                refuse_noise(env, context);
                over = true;
                break;
            case 2:
                env.log("The battle goes on: the card again.");
                break;
            default:
                stats.retries++;
                env.update_stats();
                env.log("Neither the end of the battle nor the Custom Screen was seen.", COLOR_ORANGE);
                break;
            }
        }
        battles++;
        stats.battles++;
        env.update_stats();
        context.wait_for_all_requests();
        context.wait_for(Milliseconds(1500));
    }
    send_program_finished_notification(env, NOTIFICATION_PROGRAM_FINISH);
}



}
}
