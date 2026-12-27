/*  AIPlaysAll Let Go
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <QSettings>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "CommonFramework/ImageTools/ImageBoxes.h"
#include "CommonFramework/ImageTools/ImageDiff.h"
#include "CommonFramework/ImageTools/ImageStats.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "CommonFramework/ImageTypes/ImageViewRGB32.h"
#include "CommonFramework/Tools/DebugDumper.h"
#include "CommonFramework/VideoPipeline/VideoFeed.h"
#include "Controllers/ControllerDescriptor.h"
#include "Controllers/ControllerSession.h"
#include "Controllers/ControllerTypeStrings.h"
#include "Controllers/PABotBase2/PABotBase2_Connection.h"
#include "Controllers/PABotBase2/SerialPABotBase2_Descriptor.h"
#include "NintendoSwitch/Commands/NintendoSwitch_Commands_PushButtons.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_OemController.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch_PABotBase2_WiredController.h"
#include "NintendoSwitch/Controllers/PABotBase2/NintendoSwitch2_PABotBase2_OemController.h"
#include "AIPlaysAll_Instances.h"
#include "AIPlaysAll_OldSettings.h"
#include "AIPlaysAll_LetGo.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


namespace{

std::mutex g_lock;
//  In a run of the tests: what is kept otherwise in the settings.
std::map<std::string, ControllerType> g_kept_in_test;
//  The ports of the boards that got their type again, and when, until a program
//  starts.
std::map<std::string, WallClock> g_taken_back;
std::atomic<bool> g_message{false};

//  One place for all installations: the board is the same one in each.
QString kept_key(const std::string& port){
    QString name = QString::fromStdString(port);
    name.replace('/', '_');
    return "board_let_go-" + name;
}

//  Empty: this session has no board.
std::string port_of(const ControllerSession& session){
    const std::shared_ptr<ControllerDescriptor> descriptor = session.descriptor();
    if (descriptor == nullptr || descriptor->interface_type != ControllerInterface::SerialPABotBase2){
        return "";
    }
    return static_cast<const SerialPABotBase::SerialPABotBase2_Descriptor&>(*descriptor).name();
}

//  A controller on a cable. A wireless one has to find its console again after
//  "None", and may have to be paired again: not known, so that one stays.
bool can_let_go(ControllerType type){
    switch (type){
    case ControllerType::NintendoSwitch_WiredController:
    case ControllerType::NintendoSwitch_WiredProController:
    case ControllerType::NintendoSwitch_WiredLeftJoycon:
    case ControllerType::NintendoSwitch_WiredRightJoycon:
    case ControllerType::NintendoSwitch2_WiredController:
    case ControllerType::NintendoSwitch2_WiredProController:
    case ControllerType::NintendoSwitch2_WiredLeftJoycon:
    case ControllerType::NintendoSwitch2_WiredRightJoycon:
        return true;
    default:
        return false;
    }
}

}


void keep_let_go(const std::string& port, ControllerType type){
    if (is_test_run()){
        std::lock_guard<std::mutex> lg(g_lock);
        g_kept_in_test[port] = type;
        return;
    }
    QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    if (type == ControllerType::None){
        settings.remove(kept_key(port));
    }else{
        settings.setValue(kept_key(port), QString::fromStdString(CONTROLLER_TYPE_STRINGS.get_string(type)));
    }
}
ControllerType kept_let_go(const std::string& port){
    if (is_test_run()){
        std::lock_guard<std::mutex> lg(g_lock);
        auto iter = g_kept_in_test.find(port);
        return iter == g_kept_in_test.end() ? ControllerType::None : iter->second;
    }
    QSettings settings(QString::fromStdString(settings_store("Setup")), QSettings::IniFormat);
    const QString type = settings.value(kept_key(port)).toString();
    return type.isEmpty()
        ? ControllerType::None
        : CONTROLLER_TYPE_STRINGS.get_enum(type.toStdString(), ControllerType::None);
}


bool let_go_of_console(Logger& logger, ControllerSession& session){
    const std::string port = port_of(session);
    if (port.empty()){
        return false;
    }
    const ControllerType now = session.controller_type();
    if (!can_let_go(now)){
        if (now != ControllerType::None){
            logger.log(
                "Controller: the board on " + port + " stays connected to the console: as " +
                CONTROLLER_TYPE_STRINGS.get_string(now) + " it is not let go of after Stop."
            );
        }
        return false;
    }
    //  Kept first: a board that lets go and is not known here would have no type
    //  at the next Start. (One that did not let go still has its type then, and
    //  what is kept is forgotten.)
    keep_let_go(port, now);
    if (session.let_go_of_console() == ControllerType::None){
        keep_let_go(port, ControllerType::None);
        logger.log("Controller: the board on " + port + " cannot let go of the console. It stays its controller.", COLOR_ORANGE);
        return false;
    }
    logger.log(
        "Controller: the board on " + port + " let go of the console (it was " + CONTROLLER_TYPE_STRINGS.get_string(now) +
        "), so that another controller can connect. The next start makes it the controller again.",
        COLOR_BLUE
    );
    g_message.store(true, std::memory_order_release);
    return true;
}
bool take_let_go_message(){
    return g_message.exchange(false, std::memory_order_acq_rel);
}


void take_back_console(Logger& logger, PABotBase2::Connection& connection, const std::string& port){
    const ControllerType type = kept_let_go(port);
    if (type == ControllerType::None){
        return;
    }
    const bool taken = connection.take_back(type);
    keep_let_go(port, ControllerType::None);
    if (!taken){
        logger.log("Controller: the board on " + port + " let go of the console before, and has a type again by itself.", COLOR_BLUE);
        return;
    }
    logger.log(
        "Controller: the board on " + port + " is the controller of the console again: " + CONTROLLER_TYPE_STRINGS.get_string(type) + ".",
        COLOR_BLUE
    );
    std::lock_guard<std::mutex> lg(g_lock);
    g_taken_back[port] = current_time();
}



//
//  The page that asks for a controller
//

bool is_console_page(const ImageViewRGB32& screen){
    if (!screen){
        return false;
    }
    //  Above its title, left and right of what is on it (and of the bar to
    //  scroll), and below the hints of the buttons.
    const ImageFloatBox EDGES[] = {
        {0.010, 0.006, 0.980, 0.026},
        {0.004, 0.050, 0.024, 0.830},
        {0.987, 0.050, 0.008, 0.830},
        {0.010, 0.978, 0.950, 0.012},
    };
    FloatPixel first;
    for (size_t c = 0; c < 4; c++){
        const ImageStats stats = image_stats(extract_box_reference(screen, EDGES[c]));
        //  Which grey it is differs a lot: 2 to 45 for the dark theme and 187 to
        //  255 for the light one, by the console and the capture card.
        const FloatPixel& color = stats.average;
        const double grey = color.sum() / 3;
        if (stats.stddev.sum() > 12 ||
            std::abs(color.r - grey) > 15 || std::abs(color.g - grey) > 15 || std::abs(color.b - grey) > 15
        ){
            return false;
        }
        if (c == 0){
            first = color;
        }else if (euclidean_distance(first, color) > 12){
            return false;
        }
    }
    //  Not a black picture between two screens of a game.
    return image_stats(extract_box_reference(screen, ImageFloatBox(0.10, 0.15, 0.80, 0.70))).stddev.sum() > 10;
}

bool pass_controller_page(ControllerPage& page, bool just_back){
    ControllerPage::Look look = page.look();
    const bool known = look.console_page;
    if (!known && !(just_back && look.still)){
        return true;
    }
    page.log(
        known
            ? "Controller: a page of the console is in front, probably the one that asks for a controller. Pressing L + R..."
            : "Controller: the picture stands still, so the console probably asks for a controller. Pressing L + R...",
        COLOR_ORANGE
    );
    const auto gone = [&]{
        return known ? !look.console_page : !look.still;
    };
    //  The first press can be lost: the console takes the controller with it.
    for (int tries = 0; tries < (known ? 3 : 2); tries++){
        page.press_l_r();
        look = page.look();
        if (!gone() && look.changed){
            page.press_a();
            look = page.look();
            if (!known){
                //  A game that stands still looks the same from here.
                return true;
            }
        }
        if (gone()){
            page.log("Controller: that page is gone.", COLOR_BLUE);
            return true;
        }
    }
    page.log(
        known ? "Controller: that page stays. The program goes on." : "Controller: L + R did nothing. The program goes on.",
        known ? COLOR_RED : COLOR_BLUE
    );
    return !known;
}


namespace{

class SessionPage final : public ControllerPage{
public:
    SessionPage(Logger& logger, NintendoSwitch::ProControllerContext& context, VideoFeed& video)
        : m_logger(logger)
        , m_context(context)
        , m_video(video)
    {}

    virtual Look look() override{
        Look ret;
        const VideoSnapshot first = m_video.snapshot();
        m_context.wait_for(std::chrono::milliseconds(400));
        const VideoSnapshot second = m_video.snapshot();
        if (!first || !second){
            m_last = ImageRGB32();
            return ret;
        }
        ImageRGB32 before = first->scale_to(160, 90);
        ImageRGB32 now = second->scale_to(160, 90);
        //  The frame around what is chosen on a page glows: that is no change.
        const double moves = ImageMatch::pixel_RMSD(before, now);
        ret.console_page = is_console_page(second);
        ret.still = moves <= 3;
        ret.changed = m_last && ImageMatch::pixel_RMSD(m_last, now) > std::max(5.0, 2 * moves);
        m_last = std::move(now);
        m_picture = second->scale_to(640, 360);
        return ret;
    }
    virtual void press_l_r() override{
        save_picture("BeforeLR");
        press(NintendoSwitch::BUTTON_L | NintendoSwitch::BUTTON_R);
    }
    virtual void press_a() override{
        save_picture("BeforeA");
        press(NintendoSwitch::BUTTON_A);
    }
    virtual void log(const std::string& text, Color color) override{
        m_logger.log(text, color);
    }

private:
    //  What the page looks like is not known yet: a tester's folder has it then.
    void save_picture(const std::string& label){
        if (m_picture && !is_test_run()){
            dump_debug_image(m_logger, "ControllerPage", label, m_picture);
        }
    }
    void press(NintendoSwitch::Button button){
        NintendoSwitch::pbf_press_button(m_context, button, std::chrono::milliseconds(160), std::chrono::milliseconds(1200));
        m_context.wait_for_all_requests();
    }

private:
    Logger& m_logger;
    NintendoSwitch::ProControllerContext& m_context;
    VideoFeed& m_video;
    ImageRGB32 m_last;
    ImageRGB32 m_picture;
};

//  The console uses the board. (A Pro Controller: it greeted it.)
template <typename OemControllerType>
bool greeted(AbstractController* controller, CancellableScope& scope){
    auto* oem = dynamic_cast<OemControllerType*>(controller);
    return oem != nullptr && oem->get_player_number(scope) != NintendoSwitch::ControllerPlayerNumber::UNKNOWN;
}
bool used_by_console(AbstractController* controller, CancellableScope& scope){
    if (auto* wired = dynamic_cast<NintendoSwitch::PABotBase2_WiredController*>(controller)){
        return wired->console_connected();
    }
    return greeted<NintendoSwitch::PABotBase2_OemController>(controller, scope)
        || greeted<NintendoSwitch2::PABotBase2_OemController>(controller, scope);
}

}

void reach_console_again(
    Logger& logger, CancellableScope& scope,
    ControllerSession& session, VideoFeed& video
){
    const std::string port = port_of(session);
    WallClock taken_back;
    {
        std::lock_guard<std::mutex> lg(g_lock);
        auto iter = g_taken_back.find(port);
        if (iter == g_taken_back.end()){
            return;
        }
        taken_back = iter->second;
        g_taken_back.erase(iter);
    }
    if (!session.ready()){
        return;
    }

    try{
        AbstractController* controller = session.controller();
        const WallClock start = current_time();
        //  Longer ago: the keyboard played with it since, on past that page.
        const bool just_back = start - taken_back < std::chrono::seconds(15);
        while (!used_by_console(controller, scope)){
            if (current_time() - start >= std::chrono::seconds(8)){
                logger.log("Controller: the console does not use the board yet. The program goes on.", COLOR_RED);
                return;
            }
            scope.wait_for(std::chrono::milliseconds(100));
        }
        //  (A single Joy-Con has no L + R.)
        auto* pro = dynamic_cast<NintendoSwitch::ProController*>(controller);
        if (pro == nullptr){
            return;
        }
        NintendoSwitch::ProControllerContext context(scope, *pro);
        SessionPage page(logger, context, video);
        pass_controller_page(page, just_back);
    }catch (...){
        scope.throw_if_cancelled();
        //  The board was lost, for example. The program finds that out itself.
        logger.log("Controller: it is not known whether the console uses the board again. The program goes on.", COLOR_RED);
    }
}



//
//  Tests
//

namespace{


//  A made-up console that asks for a controller.
class TestPage final : public ControllerPage{
public:
    bool page = true;
    int lost = 0;               //  the first presses that do nothing
    bool wants_a = true;        //  it closes with A, after L + R
    bool other_page = false;    //  a page of the settings: L + R does nothing there
    bool known = true;          //  it looks like the other pages of the console
    bool game_moves = true;
    std::string pressed;

    virtual Look look() override{
        Look ret;
        ret.console_page = page && known;
        ret.still = page || !game_moves;
        ret.changed = m_changed;
        m_changed = false;
        return ret;
    }
    virtual void press_l_r() override{
        pressed += "L";
        if (other_page || lost-- > 0 || !page){
            return;
        }
        m_changed = true;
        m_taken = true;
        page = wants_a;
    }
    virtual void press_a() override{
        pressed += "A";
        if (m_taken){
            m_changed = true;
            page = false;
        }
    }
    virtual void log(const std::string&, Color) override{}

private:
    bool m_changed = false;
    bool m_taken = false;
};

class Test_LetGo : public UnitTest{
public:
    Test_LetGo()
        : UnitTest("AIPlaysAll::LetGo - the page of the console that asks for a controller")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string errors;
        const auto check = [&](TestPage& page, bool passed, const std::string& pressed, const std::string& what, bool just_back = true){
            const bool now = pass_controller_page(page, just_back);
            if (now != passed || page.pressed != pressed){
                errors += what + ": pressed \"" + page.pressed + "\" instead of \"" + pressed + "\".\n";
            }
        };
        {
            TestPage page;
            page.page = false;
            check(page, true, "", "A game is in front");
        }
        {
            TestPage page;
            check(page, true, "LA", "The page closes with A");
        }
        {
            TestPage page;
            page.wants_a = false;
            check(page, true, "L", "The page closes with L + R");
        }
        {
            TestPage page;
            page.lost = 1;
            check(page, true, "LLA", "The first press is lost");
        }
        {
            TestPage page;
            page.other_page = true;
            check(page, false, "LLL", "Another page of the console: A is not pressed");
        }
        {
            TestPage page;
            page.known = false;
            check(page, true, "LA", "A page that is not known closes with A");
        }
        {
            TestPage page;
            page.known = false;
            page.wants_a = false;
            page.lost = 1;
            check(page, true, "LL", "A page that is not known closes with L + R");
        }
        {
            TestPage page;
            page.page = false;
            page.game_moves = false;
            check(page, true, "LL", "The home menu: A is not pressed");
        }
        {
            TestPage page;
            page.page = false;
            page.game_moves = false;
            check(page, true, "", "A menu of a game, long after the board came back", false);
        }

        const auto picture = [](uint32_t edge, uint32_t middle){
            ImageRGB32 image(640, 360);
            image.fill(edge);
            for (size_t y = 80; y < 280; y++){
                for (size_t x = 120; x < 520; x++){
                    image.pixel(x, y) = middle;
                }
            }
            return image;
        };
        const auto looks = [&](const ImageRGB32& image, bool expected, const std::string& what){
            if (is_console_page(image) != expected){
                errors += what + ": wrong.\n";
            }
        };
        looks(picture(0xff2d2d2d, 0xffffffff), true, "A page in the dark theme");
        looks(picture(0xffebebeb, 0xff2d2d2d), true, "A page in the light theme");
        looks(picture(0xff0d0f13, 0xffffffff), true, "A page in the dark theme, on a capture card that is darker");
        looks(picture(0xff000000, 0xff000000), false, "A black picture");
        looks(picture(0xff2060a0, 0xffffffff), false, "Blue edges");
        {
            ImageRGB32 image = picture(0xff2d2d2d, 0xffffffff);
            for (size_t x = 0; x < 640; x++){
                for (size_t y = 340; y < 360; y++){
                    image.pixel(x, y) = 0xffebebeb;
                }
            }
            looks(image, false, "Two themes at once");
        }

        if (!errors.empty()){
            return errors;
        }
        return true;
    }
};


}

void add_tests_LetGo(UnitTestDatabase& database){
    database.add<Test_LetGo>();
}


}
}
