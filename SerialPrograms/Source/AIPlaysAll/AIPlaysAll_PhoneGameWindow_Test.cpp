/*  AIPlaysAll Phone Game: the test of the game in a window
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  With a computer that is only made up: its windows, its mouse and what runs
 *  on it. No window is opened and no mouse is moved.
 *
 */

#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_WindowMouse.h"
#include "AIPlaysAll_PhoneGameWindow.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneGame{


namespace{

//  Windows of a computer that is not there: only their addresses are used.
int a_game = 0;
int another_game = 0;

class PretendDesk : public Desk{
public:
    PretendDesk(){
        around.program = "C:\\YostarGames\\Arknights_EN\\Arknights.exe";
        around.files = QStringList{"Arknights.exe", "UnityPlayer.dll", "Arknights_Data"};
        around.processes = QStringList{"System", "explorer.exe", "Arknights.exe"};
        around.services = QStringList{"Dhcp", "Tcpip"};
        //  1600x900 with a title bar of 32 and a border of 1, on a second screen on the left.
        window_place.x = -1900;
        window_place.y = 100;
        window_place.width = 1602;
        window_place.height = 933;
        window_place.borders = {1, 32, 1, 1};
        shown.picture = QImage(1920, 1080, QImage::Format_RGB32);
        shown.window = &a_game;
        shown.inside = QSize(1600, 900);
        shown.part = {0, 0, 1600, 900};
    }

    //  Does "what" when the clock comes there.
    void later(double seconds, std::function<void()> what){
        plans.emplace_back(clock + seconds, std::move(what));
    }
    //  What the mouse and the keyboard did since the last time this was asked.
    QStringList did(){
        return std::exchange(events, QStringList());
    }

    virtual double now() override{ return clock; }
    virtual void wait(int msec) override{
        clock += msec / 1000.;
        for (size_t c = 0; c < plans.size(); c++){
            if (plans[c].second && clock >= plans[c].first){
                std::exchange(plans[c].second, nullptr)();
            }
        }
        if (stopped){
            throw OperationCancelledException();
        }
    }
    virtual void log(const QString& text, Color) override{ notes << text; }

    virtual QStringList titles() override{ return open; }
    virtual WindowHandle find(const QString& title) override{ return open.contains(title) ? &a_game : nullptr; }
    virtual void show(const QString& title) override{ asked_for = title; }
    virtual std::optional<View> view() override{
        if (closed || window_place.minimized){
            return std::nullopt;
        }
        return shown;
    }

    virtual std::optional<WindowPlace> place(WindowHandle window) override{
        if (closed || window != shown.window){
            return std::nullopt;
        }
        return window_place;
    }
    virtual bool in_front(WindowHandle window) override{ return !closed && front && window == shown.window; }
    virtual void bring_to_front(WindowHandle window) override{
        came_to_front++;
        front = window == shown.window;
    }
    virtual bool is_at(WindowHandle window, const QPoint& point) override{
        return !closed && window == shown.window && inside_of(window_place).contains(point) && !cover.contains(point);
    }
    virtual bool refuses_input(WindowHandle) override{ return administrator; }
    virtual AroundGame look_around(WindowHandle, bool with_files) override{
        looks++;
        looks_in_folder += with_files;
        AroundGame ret = around;
        if (!with_files){
            ret.files.reset();
        }
        return ret;
    }

    virtual QPoint mouse() override{ return pointer; }
    virtual void move_mouse(const QPoint& point) override{
        pointer = point;
        events << QString("to %1,%2").arg(point.x()).arg(point.y());
    }
    virtual void press_mouse(bool down) override{ events << QString("%1 %2,%3").arg(down ? "down" : "up").arg(pointer.x()).arg(pointer.y()); }
    virtual void press_escape(bool down) override{ events << (down ? "escape down" : "escape up"); }

    virtual std::vector<TextLine> read(const QImage&) override{ return {}; }
    virtual void keep_picture(const QImage&, const QString&) override{}

    double clock = 1000;
    std::vector<std::pair<double, std::function<void()>>> plans;
    bool stopped = false;
    QStringList notes;
    QStringList events;

    QStringList open{"Mail", "Arknights", "Notes"};
    QString asked_for;
    View shown;
    WindowPlace window_place;
    bool closed = false;
    bool front = false;
    int came_to_front = 0;
    QRect cover;
    bool administrator = false;
    AroundGame around;
    int looks = 0;
    int looks_in_folder = 0;
    QPoint pointer = QPoint(700, 400);
};

//  How "what" ended: empty when it did not end the program.
struct Ended{
    bool ended = false;
    bool by_player = false;
    QString why;
};
Ended ended(const std::function<void()>& what){
    try{
        what();
    }catch (const WindowStopped& stopped){
        return {true, stopped.by_player, stopped.why};
    }
    return {};
}


class Test_GameWindow_Places : public UnitTest{
public:
    Test_GameWindow_Places()
        : UnitTest("AIPlaysAll::PhoneGameWindow - which window, and where in it")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += std::string(what) + "\n";
            }
        };

        //  Which window.
        const auto chosen = [](const QStringList& titles, const QString& wanted){
            return choose_window(titles, wanted, "Arknights").index;
        };
        check(chosen({"Mail", "Arknights", "Arknights wiki - Browser"}, "") == 1, "the window that is called as the game");
        check(chosen({"Mail", "Arknights wiki - Browser"}, "") < 0, "not one that only has the game in its title");
        check(chosen({"Arknights", "Arknights"}, "") < 0 && choose_window({"Arknights", "Arknights"}, "", "Arknights").why.contains("launcher"), "two of that name: neither");
        check(chosen({"Arknights", "Arknights - Google Play Games"}, "Arknights - Google Play Games") == 1, "the one that the player chose");
        check(chosen({"Arknights"}, "Arknights - Google Play Games") < 0, "and no other when that one is not there");
        check(chosen({"Arknights: Endfield"}, "Arknights: Endfield") < 0 && chosen({"Arknights: Endfield"}, "") < 0, "never Endfield");
        check(!choose_window({}, "", "Arknights").why.isEmpty(), "and it says so");

        //  Where the inside of the window is.
        WindowPlace place;
        place.x = 100;
        place.y = 50;
        place.width = 1302;
        place.height = 753;
        place.borders = {1, 32, 1, 1};
        check(inside_of(place) == QRect(101, 82, 1300, 720), "without the title bar and the borders");
        check(!is_small_window(QSize(1280, 720)) && !is_small_window(QSize(1264, 711)) && is_small_window(QSize(1100, 720)) && is_small_window(QSize(1280, 600)), "what is too small");

        //  From the picture to the screen.
        const QSize picture(1920, 1080);
        const QRect inside(101, 82, 1300, 720);
        check(place_on_screen({0, 0}, picture, {0, 0, 1300, 720}, inside) == QPoint(101, 82), "the first pixel");
        check(place_on_screen({1919, 1079}, picture, {0, 0, 1300, 720}, inside) == QPoint(1400, 801), "the last pixel");
        check(place_on_screen({960, 540}, picture, {0, 0, 1300, 720}, inside) == QPoint(101 + 650, 82 + 360), "the middle");
        check(place_on_screen({-20, 5000}, picture, {0, 0, 1300, 720}, inside) == QPoint(101, 801), "outside of the picture: the nearest place in it");
        //  A 16:9 game with black bars on the left and the right.
        check(place_on_screen({0, 0}, picture, {240, 0, 1920, 1080}, QRect(0, 0, 2400, 1080)) == QPoint(240, 0), "beside a black bar");
        //  A window of 4K, and one on a screen left of the first.
        check(place_on_screen({960, 540}, picture, {0, 0, 3840, 2160}, QRect(0, 0, 3840, 2160)) == QPoint(1921, 1081), "a window that is larger than the picture");
        check(place_on_screen({10, 10}, picture, {0, 0, 1920, 1080}, QRect(-1920, -200, 1920, 1080)) == QPoint(-1910, -190), "a screen at negative numbers");
        //  A wide window keeps its shape: the picture is 1920 wide and lower.
        const PictureBox wide = place_on_canvas({0, 0, 2560, 1080}, 1920, 1080);
        check(wide == PictureBox{0, 135, 1920, 810}, "where a wide window is on the canvas");
        check(place_on_screen({1919, 809}, QSize(wide.width, wide.height), {0, 0, 2560, 1080}, QRect(0, 0, 2560, 1080)) == QPoint(2559, 1079), "and back on the screen");

        //  As Windows takes them: each pixel is that pixel again.
        bool same = true;
        for (const std::pair<int, int>& screens : std::vector<std::pair<int, int>>{{0, 1366}, {0, 1920}, {-1920, 3840}, {-2560, 6400}, {0, 7680}}){
            for (int at = screens.first; at < screens.first + screens.second; at++){
                const int64_t units = to_mouse_units(at, screens.first, screens.second);
                same &= screens.first + (int)(units * screens.second / 65536) == at;
            }
        }
        check(same, "a pixel in the numbers of the mouse is the same pixel");
        check(to_mouse_units(-5, 0, 1920) == 0 && to_mouse_units(5000, 0, 1920) == 65535 && to_mouse_units(5, 0, 0) == 0, "and never outside of the screens");

        check(said_of_window("Do that on the phone, and press Start again. Look at the phone.") == "Do that in the window of the game, and press Start again. Look at the window of the game.", "no phone in what is said");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_GameWindow_Clicks : public UnitTest{
public:
    Test_GameWindow_Clicks()
        : UnitTest("AIPlaysAll::PhoneGameWindow - only the window of the game is clicked")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        const auto text = [](const QStringList& events){ return " (" + events.join(" | ").toStdString() + ")"; };

        {
            //  What it is there for.
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            check(desk.asked_for == "Arknights" && desk.came_to_front == 1 && desk.did().isEmpty(), "the window is found and comes to the front");
            check(host.picture().size() == QSize(1920, 1080), "its picture");
            host.tap(960, 540);
            //  (The inside of the window starts at (-1899, 132).)
            QStringList did = desk.did();
            check(did == QStringList({"to -1099,582", "down -1099,582", "up -1099,582"}), "a tap is a click there" + text(did));
            host.swipe(192, 540, 1728, 540, 300);
            did = desk.did();
            check(did.size() > 6 && did[0] == "to -1739,582" && did[1] == "down -1739,582" && did.back() == "up -459,582" && did.count("down -1739,582") == 1, "a swipe is a drag from the one to the other" + text(did));
            host.back();
            did = desk.did();
            check(did == QStringList({"escape down", "escape up"}), "back is Escape" + text(did));
            const double before = desk.clock;
            host.wait(1000);
            check(desk.clock - before > 0.99 && desk.clock - before < 1.01, "a wait is as long as it was asked");
            host.start_app("package");
            check(desk.came_to_front == 2, "to start is to come to the front");
            host.stop_app("package");
            check(!desk.closed && desk.notes.back().contains("stays open") && desk.did().isEmpty(), "and the game is not closed");
            check(!desk.notes.join(" ").contains("small"), "a window that is large enough");
        }
        {
            PretendDesk desk;
            desk.window_place.width = 1002;
            desk.window_place.height = 596;
            desk.shown.inside = QSize(1000, 563);
            desk.shown.part = {0, 0, 1000, 563};
            WindowHost host(desk, "Arknights", "");
            check(desk.notes.join(" ").contains("1000x563"), "a small window is warned about");
        }

        //  Another window comes to the front, or lies over the place.
        {
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.front = false;
            desk.later(60, [&]{ desk.front = true; });
            //  (The player uses the mouse there.)
            desk.later(20, [&]{ desk.pointer = QPoint(50, 60); });
            const double before = desk.clock;
            const double game_before = host.now();
            host.tap(960, 540);
            check(desk.did().isEmpty() && desk.clock - before >= 60 && desk.clock - before < 70, "behind another window: nothing is clicked, and it waits");
            check(host.now() >= game_before && host.now() - game_before < 1, "and that time does not count for the game");
            check(desk.notes.join(" ").contains("nothing is clicked"), "and says so");
            host.tap(960, 540);
            check(desk.did().size() == 3, "in front again: the next tap is made");
            desk.front = false;
            host.wait(2000);
            desk.pointer = QPoint(50, 60);
            host.wait(2000);
            check(desk.did().isEmpty(), "the mouse is the player's in another window");
            const Ended end = ended([&]{ host.back(); });
            check(end.ended && !end.by_player && desk.did().isEmpty(), "for ever behind another window: it ends, without a key");
        }
        {
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            desk.cover = QRect(-1200, 500, 200, 200);
            desk.later(30, [&]{ desk.cover = QRect(); });
            host.tap(960, 540);
            check(desk.did().isEmpty(), "a small window over the place: not clicked");
            desk.cover = QRect(-1200, 500, 200, 200);
            host.tap(100, 100);
            check(desk.did().size() == 3, "beside it is fine");
            desk.later(30, [&]{ desk.cover = QRect(); });
            host.swipe(100, 540, 960, 540);
            check(desk.did().isEmpty(), "nor is it dragged into");
        }
        {
            //  Between the pointer that goes there and the click.
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.later(0.03, [&]{ desk.cover = QRect(-1200, 500, 200, 200); });
            host.tap(960, 540);
            check(desk.did() == QStringList({"to -1099,582"}), "a window that comes up at the last moment is not clicked");
        }
        {
            //  In the middle of a drag.
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.later(0.15, [&]{ desk.front = false; });
            host.swipe(192, 540, 1728, 540, 300);
            const QStringList did = desk.did();
            check(did.back().startsWith("up ") && did.back() != "up -459,582", "the button is let go when another window comes" + text(did));
        }

        //  The player's mouse.
        {
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            //  Still on its way from the Start button.
            for (int c = 1; c <= 10; c++){
                desk.later(c * 0.2, [&desk, c]{ desk.pointer = QPoint(700 + 30 * c, 400); });
            }
            const double before = desk.clock;
            host.tap(960, 540);
            check(desk.did().size() == 3 && desk.clock - before >= 3, "the first click waits until the mouse is let go");
            desk.pointer += QPoint(6, 4);
            check(!ended([&]{ host.wait(3000); host.tap(960, 540); }).ended && desk.did().size() == 3, "a desk that is bumped into");
            desk.later(1, [&]{ desk.pointer += QPoint(200, 0); });
            const Ended end = ended([&]{ host.wait(600000); });
            check(end.ended && end.by_player && desk.clock - before < 60, "a mouse that is moved ends it, also in a long wait");
            check(desk.did().isEmpty(), "and nothing is clicked any more");
        }
        {
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.pointer += QPoint(0, 300);
            const Ended end = ended([&]{ host.tap(960, 540); });
            check(end.ended && end.by_player && desk.did().isEmpty(), "moved since the last click: no click");
        }
        {
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.later(0.15, [&]{ desk.pointer += QPoint(0, 300); });
            const Ended end = ended([&]{ host.swipe(192, 540, 1728, 540, 300); });
            check(end.by_player && desk.did().back().startsWith("up "), "moved in a drag: the button is let go");
        }
        {
            //  Stop, with the button down.
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.later(0.1, [&]{ desk.stopped = true; });
            bool stopped = false;
            try{
                host.tap(960, 540, 1000);
            }catch (const OperationCancelledException&){
                stopped = true;
            }
            check(stopped && desk.did() == QStringList({"to -1099,582", "down -1099,582", "up -1099,582"}), "Stop lets go of the button");
        }

        //  The window changes.
        {
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.window_place.x += 300;
            host.tap(960, 540);
            check(desk.did().value(0) == "to -799,582", "a window that was moved is clicked where it is now");
            desk.window_place.width = 1282;
            desk.window_place.height = 753;
            host.tap(960, 540);
            check(desk.did().isEmpty(), "a window of another size than on the picture is not clicked");
            desk.shown.inside = QSize(1280, 720);
            desk.shown.part = {0, 0, 1280, 720};
            (void)host.picture();
            host.tap(960, 540);
            check(desk.did().size() == 3, "until there is a picture of it");
            desk.window_place.minimized = true;
            const Ended end = ended([&]{ (void)host.picture(); });
            check(end.ended && !end.by_player && end.why.contains("minimized"), "a window without a picture is not waited for for ever");
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_GameWindow_AntiCheat : public UnitTest{
public:
    Test_GameWindow_AntiCheat()
        : UnitTest("AIPlaysAll::PhoneGameWindow - not with an anti-cheat")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += std::string(what) + "\n";
            }
        };
        const auto refused = [&](const std::function<void(PretendDesk&)>& change, const QString& says, const char* what){
            PretendDesk desk;
            change(desk);
            const Ended end = ended([&]{ WindowHost host(desk, "Arknights", ""); });
            check(end.ended && !end.by_player && end.why.contains(says), what);
            check(desk.did().isEmpty() && desk.came_to_front == 0 && desk.asked_for.isEmpty(), "and its window is left alone");
        };
        refused([](PretendDesk& desk){ desk.around.processes->append("SGuard64.exe"); }, "Anti-Cheat Expert", "one that runs");
        refused([](PretendDesk& desk){ desk.around.services->append("ACE-BASE"); }, "Anti-Cheat Expert", "its driver");
        refused([](PretendDesk& desk){ desk.around.files->append("EasyAntiCheat"); }, "Easy Anti-Cheat", "one in the folder of the game");
        refused([](PretendDesk& desk){ desk.around.program.reset(); }, "could not be checked", "a program that cannot be looked at");
        refused([](PretendDesk& desk){ desk.around.services.reset(); }, "could not be checked", "services that cannot be looked at");
        refused([](PretendDesk& desk){ desk.around.program = "D:\\Endfield Game\\Endfield.exe"; }, "another game", "Endfield, whatever its title says");
        refused([](PretendDesk& desk){ desk.around.program = "C:\\Windows\\explorer.exe"; }, "one of Windows itself", "the folder of the game, open in the Explorer");
        refused([](PretendDesk& desk){ desk.administrator = true; }, "administrator", "a game that Windows gives no clicks");
        refused([](PretendDesk& desk){ desk.open.clear(); }, "No window", "a game that is not open");

        {
            //  One that starts while the program plays.
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.around.services->append("ACE-GAME");
            host.wait(90000);
            const Ended end = ended([&]{ host.tap(960, 540); });
            check(end.ended && !end.by_player && end.why.contains("Anti-Cheat Expert") && desk.did().isEmpty(), "one that starts later: the next click is not made");
        }
        {
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            for (int c = 0; c < 20; c++){
                host.tap(960, 540);
            }
            check(desk.looks == 1, "it is not looked at for every click");
            host.wait(90000);
            host.tap(960, 540);
            check(desk.looks == 2 && desk.did().size() == 63, "but now and then");
            //  The game was closed and opened again, now with one.
            desk.shown.window = &another_game;
            desk.around.files->append("AntiCheatExpert");
            const Ended end = ended([&]{ (void)host.picture(); });
            check(end.ended && end.why.contains("Anti-Cheat Expert"), "another window is looked at again, with its folder");
        }
        {
            //  Closed while a click waits for it, and opened again.
            PretendDesk desk;
            WindowHost host(desk, "Arknights", "");
            host.tap(960, 540);
            desk.did();
            desk.front = false;
            desk.plans.emplace_back(desk.clock + 20, [&]{ desk.closed = true; });
            desk.plans.emplace_back(desk.clock + 40, [&]{
                desk.closed = false;
                desk.front = true;
                desk.shown.window = &another_game;
            });
            host.tap(960, 540);
            check(desk.did().isEmpty() && desk.clock < 1040, "a click that waits for a window that is closed is given up");
            (void)host.picture();
            check(desk.looks_in_folder == 2, "the new window is looked at as at the start");
            host.tap(960, 540);
            check(desk.did().size() == 3, "and it is played on in there");
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


class Test_GameWindow_Option : public UnitTest{
public:
    Test_GameWindow_Option()
        : UnitTest("AIPlaysAll::PhoneGameWindow - the option where the game runs")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const char* what){
            if (!ok){
                failures += std::string(what) + "\n";
            }
        };
        WhereOption option;
        check(option.WHERE == Where::PHONE && option.check_validity().empty(), "the phone, unless something else is chosen");
        check(option.WINDOW.visibility() == ConfigOptionState::HIDDEN && option.ABOUT_WINDOW.visibility() == ConfigOptionState::HIDDEN, "and nothing about windows then");
        option.WHERE.set(Where::WINDOW);
        option.WINDOW.set("Arknights - Google Play Games");
        check(option.WINDOW.visibility() == ConfigOptionState::ENABLED && option.CHOOSE.visibility() == ConfigOptionState::ENABLED && option.ABOUT_WINDOW.visibility() == ConfigOptionState::ENABLED, "with the window: which one, and what it means");
#ifdef _WIN32
        check(option.check_validity().empty(), "on Windows it can be played");
#else
        check(!option.check_validity().empty(), "elsewhere it cannot, and that is said before it starts");
#endif
        WhereOption again;
        again.load_json(option.to_json());
        check(again.WHERE == Where::WINDOW && std::string(again.WINDOW) == "Arknights - Google Play Games", "the choice is kept");
        //  The settings from before this option.
        WhereOption old;
        old.load_json(JsonValue());
        check(old.WHERE == Where::PHONE, "older settings: the phone");
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};

}

void add_tests_PhoneGameWindow(UnitTestDatabase& database){
    database.add<Test_GameWindow_Places>();
    database.add<Test_GameWindow_Clicks>();
    database.add<Test_GameWindow_AntiCheat>();
    database.add<Test_GameWindow_Option>();
}


}
}
}
