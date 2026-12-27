/*  AIPlaysAll Window Video: its tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Two kinds: small ones without a window (add_tests_WindowVideo()), and
 *  "--window-test", which looks at a real window of another process. That one
 *  is the program itself, started again as a window with a known picture; it
 *  does what stands in a small file ("game", "bars", "moving", "large",
 *  "large moving", "minimize", "restore", "quit"), with the number of the step
 *  in front. That number is in its picture as a color. What is clicked and
 *  typed in it, it writes in a file: on Windows the test does that too, as the
 *  programs do that play a game in a window (AIPlaysAll_PhoneGameWindow.h).
 *
 */

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <optional>
#include <set>
#include <QApplication>
#include <QCapturableWindow>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QProcess>
#include <QScreen>
#include <QStringList>
#include <QThread>
#include <QTimer>
#include <QWidget>
#include <QWindowCapture>
#include "Common/Cpp/Json/JsonObject.h"
#include "Common/Cpp/Json/JsonValue.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/Logging/Logger.h"
#include "CommonFramework/VideoPipeline/VideoSourceOption.h"
#include "AIPlaysAll_AntiCheat.h"
#include "AIPlaysAll_PhoneGameWindow.h"
#include "AIPlaysAll_WindowMouse.h"
#include "AIPlaysAll_WindowPlace.h"
#include "AIPlaysAll_WindowVideo.h"

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const WINDOW_TEST_OPTION        = "--window-test";
const char* const WINDOW_TEST_WINDOW_OPTION = "--window-test-window";


namespace{

//  The four quarters of the game in the window: red, green, blue, yellow.
constexpr QRgb TOP_LEFT     = 0xffc81e28;
constexpr QRgb TOP_RIGHT    = 0xff28c83c;
constexpr QRgb BOTTOM_LEFT  = 0xff3250dc;
constexpr QRgb BOTTOM_RIGHT = 0xffe6d232;

QString argument_after(int argc, char* argv[], const char* option, int places = 1){
    for (int c = 1; c + places < argc; c++){
        if (std::strcmp(argv[c], option) == 0){
            return QString::fromLocal8Bit(argv[c + places]);
        }
    }
    return QString();
}

QString read_text(const QString& path){
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll()).trimmed() : QString();
}
bool write_text(const QString& path, const QString& text){
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(text.toUtf8()) >= 0;
}

//  What the window that is looked at got from the mouse and the keyboard.
QString input_file(const QString& command_file){
    return command_file + ".input";
}

//  The step of the test as a color.
QRgb step_as_color(int step){
    const int shade = 40 * (step % 6);
    return qRgb(shade, 255 - shade, 128);
}
//  The time as a color: what a picture shows of it tells how old it is.
uint32_t time_as_color(){
    return (uint32_t)(QDateTime::currentMSecsSinceEpoch() & 0xffffff);
}


//  Windows and Linux do not draw the part of a window that is outside of the
//  screen: white, on Windows. So the window, its black bars and the page next to
//  it (see_display()) have to fit on it, and the screen of GitHub's Windows has
//  only 1024x768.
QRect screen_to_use(){
    return QGuiApplication::primaryScreen()->availableGeometry();
}
QSize normal_game(){
    const QSize screen = screen_to_use().size();
    return screen.width() < 1920 || screen.height() < 860 ? QSize(640, 360) : QSize(1280, 720);
}
//  Larger than 2560x1440: not every picture of such a window is taken.
constexpr QSize LARGE_GAME(2816, 1584);

//  The window that is looked at.
class TestWindowOfGame : public QWidget{
public:
    explicit TestWindowOfGame(QString command_file)
        : m_command_file(std::move(command_file))
    {
        set_size();
        connect(&m_timer, &QTimer::timeout, this, [this]{
            follow();
            if (m_moving){
                update();
            }
        });
        m_timer.setTimerType(Qt::PreciseTimer);
        m_timer.start(16);
    }

private:
    void follow(){
        if (++m_ticks % 4 != 0){
            return;
        }
        const QString line = read_text(m_command_file);
        const int space = (int)line.indexOf(' ');
        if (space < 0 || line == m_line){
            return;
        }
        m_line = line;
        m_step = line.left(space).toInt();
        const QString command = line.mid(space + 1);
        if (command == "quit"){
            QCoreApplication::quit();
        }else if (command == "minimize"){
            showMinimized();
        }else if (command == "restore"){
            showNormal();
        }else{
            m_moving = command.endsWith("moving");
            m_bars = command == "bars";
            m_large = command.startsWith("large");
            set_size();
            update();
        }
    }
    void set_size(){
        m_game = QRect(QPoint(0, m_bars ? 40 : 0), m_large ? LARGE_GAME : normal_game());
        setFixedSize(m_game.width(), m_game.height() + (m_bars ? 80 : 0));
        move(screen_to_use().topLeft());
    }
    virtual void mousePressEvent(QMouseEvent* event) override{
        got(QString("down %1 %2").arg(qRound(event->position().x())).arg(qRound(event->position().y())));
    }
    virtual void mouseReleaseEvent(QMouseEvent* event) override{
        got(QString("up %1 %2").arg(qRound(event->position().x())).arg(qRound(event->position().y())));
    }
    virtual void keyPressEvent(QKeyEvent* event) override{
        got(event->key() == Qt::Key_Escape ? QString("escape") : QString("key %1").arg(event->key()));
    }
    void got(const QString& what){
        m_got << what;
        write_text(input_file(m_command_file), m_got.join("|"));
    }
    virtual void paintEvent(QPaintEvent*) override{
        QPainter painter(this);
        painter.fillRect(rect(), Qt::black);
        const QSize quarter = m_game.size() / 2;
        const QPoint middle = m_game.topLeft() + QPoint(quarter.width(), quarter.height());
        painter.fillRect(QRect(m_game.topLeft(), quarter), QColor(TOP_LEFT));
        painter.fillRect(QRect(QPoint(middle.x(), m_game.top()), quarter), QColor(TOP_RIGHT));
        painter.fillRect(QRect(QPoint(m_game.left(), middle.y()), quarter), QColor(BOTTOM_LEFT));
        painter.fillRect(QRect(middle, quarter), QColor(BOTTOM_RIGHT));
        painter.fillRect(
            QRect(m_game.topLeft() + QPoint(quarter.width() * 3 / 8, quarter.height() * 3 / 8), quarter / 4),
            QColor(step_as_color(m_step))
        );
        if (m_moving){
            painter.fillRect(
                QRect(middle - QPoint(quarter.width() / 6, quarter.height() / 6), quarter / 3),
                QColor(QRgb(0xff000000 | time_as_color()))
            );
        }
    }

private:
    const QString m_command_file;
    QTimer m_timer;
    QString m_line;
    QStringList m_got;
    int m_step = 0;
    int m_ticks = 0;
    bool m_moving = false;
    bool m_bars = false;
    bool m_large = false;
    //  Where the game is in the window.
    QRect m_game;
};


bool about(uint32_t x, uint32_t y){
    for (int shift : {0, 8, 16}){
        if (std::abs((int)((x >> shift) & 0xff) - (int)((y >> shift) & 0xff)) > 12){
            return false;
        }
    }
    return true;
}

//  The game of this step must fill the whole picture: no title bar, no borders,
//  no black bars. Empty: it does. (Not the very corners: Windows 11 makes them
//  round.)
QString check_picture(const VideoSnapshot& snapshot, int step){
    if (!snapshot){
        return "there is no picture";
    }
    const int width = (int)snapshot->width();
    const int height = (int)snapshot->height();
    if (width != 1920 || height != 1080){
        return QString("the picture is %1x%2").arg(width).arg(height);
    }
    struct Point{
        int x;
        int y;
        QRgb color;
    };
    for (const Point& point : {
        Point{30, 4, TOP_LEFT},                 Point{4, 30, TOP_LEFT},
        Point{width - 30, 4, TOP_RIGHT},        Point{width - 5, 30, TOP_RIGHT},
        Point{30, height - 5, BOTTOM_LEFT},     Point{4, height - 30, BOTTOM_LEFT},
        Point{width - 30, height - 5, BOTTOM_RIGHT}, Point{width - 5, height - 30, BOTTOM_RIGHT},
        Point{width / 2 - 200, height / 2 - 8, TOP_LEFT},
        Point{width / 2 + 200, height / 2 + 8, BOTTOM_RIGHT},
        Point{width / 4, height / 4, step_as_color(step)},
    }){
        const uint32_t pixel = snapshot->pixel((size_t)point.x, (size_t)point.y);
        if (!about(pixel, point.color)){
            return QString("the pixel at (%1, %2) is %3, not %4")
                .arg(point.x).arg(point.y)
                .arg(pixel, 8, 16, QChar('0')).arg((uint32_t)point.color, 8, 16, QChar('0'));
        }
    }
    return QString();
}


//  What is where in a picture, in some lines of letters: the log of a build shows
//  no pictures.
QStringList picture_in_letters(const ImageRGB32& picture, int step){
    constexpr int COLUMNS = 64;
    constexpr int ROWS = 18;
    struct Letter{
        QRgb color;
        char letter;
    };
    const Letter letters[] = {
        {TOP_LEFT, 'R'}, {TOP_RIGHT, 'G'}, {BOTTOM_LEFT, 'B'}, {BOTTOM_RIGHT, 'Y'},
        {step_as_color(step), 's'}, {0xffffffff, 'w'}, {0xff000000, '.'},
    };
    QStringList lines;
    for (int r = 0; r < ROWS; r++){
        QString line;
        for (int c = 0; c < COLUMNS; c++){
            const uint32_t pixel = picture.pixel(
                (2 * c + 1) * picture.width() / (2 * COLUMNS),
                (2 * r + 1) * picture.height() / (2 * ROWS)
            );
            char letter = '?';
            for (const Letter& known : letters){
                if (about(pixel, known.color)){
                    letter = known.letter;
                    break;
                }
            }
            line += QChar(letter);
        }
        lines << line;
    }
    return lines;
}


//  How often the picture is drawn in the program's own window.
class DrawCounter : public VideoSource::RenderedFrameListener{
public:
    virtual void on_rendered_frame(WallClock) override{
        m_drawn++;
    }
    int drawn() const{
        return m_drawn;
    }

private:
    int m_drawn = 0;
};


class WindowTest{
public:
    WindowTest(QApplication& application, const QString& folder)
        : m_application(application)
        , m_folder(folder.isEmpty() ? QDir::tempPath() : folder)
        , m_title("AIPlaysAll window test " + QString::number(QCoreApplication::applicationPid()))
        , m_command_file(QDir(m_folder).filePath("window-test-command.txt"))
    {
        QDir().mkpath(m_folder);
    }
    ~WindowTest(){
        stop_window();
    }

    int run(){
        const int code = look();
        stop_window();
        QFile::remove(m_command_file);
        say(code == 0
            ? "RESULT: OK"
            : code == 2 ? "RESULT: NOT SUPPORTED on this computer" : "RESULT: FAILED"
        );
        write_text(QDir(m_folder).filePath("window-test.txt"), m_report.join("\n") + "\n");
        return code;
    }

private:
    void say(const QString& line){
        m_report << line;
        global_logger_tagged().log("Window test: " + line.toStdString());
    }
    //  "done" within this time?
    bool wait(int milliseconds, const std::function<bool()>& done){
        QElapsedTimer timer;
        timer.start();
        while (!done()){
            if (timer.elapsed() > milliseconds){
                return false;
            }
            m_application.processEvents(QEventLoop::AllEvents, 10);
            QThread::msleep(2);
        }
        return true;
    }
    void command(const QString& text){
        write_text(m_command_file, QString("%1 %2").arg(++m_step).arg(text));
    }
    bool start_window(const QString& first_command){
        command(first_command);
        m_window.start(QCoreApplication::applicationFilePath(), {WINDOW_TEST_WINDOW_OPTION, m_title, m_command_file});
        return m_window.waitForStarted(20000);
    }
    void stop_window(){
        if (m_window.state() == QProcess::NotRunning){
            return;
        }
        command("quit");
        if (!wait(5000, [this]{ return m_window.state() == QProcess::NotRunning; })){
            m_window.kill();
            m_window.waitForFinished(5000);
        }
    }
    //  Waits for the whole game in the picture, and says so.
    bool see_game(VideoSource_Window& source, const QString& what, int milliseconds){
        QElapsedTimer timer;
        timer.start();
        QString error;
        const bool ok = wait(milliseconds, [&]{
            error = check_picture(source.snapshot_latest_blocking(), m_step);
            return error.isEmpty();
        });
        const VideoSnapshot snapshot = source.snapshot_latest_blocking();
        if (snapshot){
            snapshot->save(QDir(m_folder).filePath(QString("window-test-%1.png").arg(++m_pictures)).toStdString());
        }
        say(ok
            ? QString("ok: %1, after %2 ms").arg(what).arg(timer.elapsed())
            : QString("FAILED: %1: %2").arg(what, error)
        );
        if (!ok){
            say_window();
            if (snapshot){
                for (const QString& line : picture_in_letters(*snapshot.frame, m_step)){
                    say("  " + line);
                }
            }
        }
        return ok;
    }
    //  Where it went wrong: does Qt know the window, and is it on the screen?
    void say_window(){
        int known = 0;
        for (const QCapturableWindow& window : QWindowCapture::capturableWindows()){
            known += window.description() == m_title ? 1 : 0;
        }
        QString line = QString("  the process of the window %1; Qt knows %2 with its title")
            .arg(m_window.state() == QProcess::Running ? "runs" : "does not run").arg(known);
        const std::optional<WindowPlace> place = window_place(find_other_window(m_title.toStdWString()));
        if (place){
            line += place->minimized
                ? QString("; it is minimized")
                : QString("; %1x%2 at (%3, %4)").arg(place->width).arg(place->height).arg(place->x).arg(place->y);
        }
        say(line);
    }

    //  The picture on the page of a program: it has to draw itself again for
    //  each new picture. (Beside the window that is looked at, not over it.)
    bool see_display(VideoSource_Window& source){
        const QSize game = normal_game();
        QWidget page;
        page.setGeometry(QRect(
            screen_to_use().topLeft() + QPoint(game.width() + 20, 60),
            QSize(game.width() / 2 - 20, game.height() / 2)
        ));
        DrawCounter counter;
        source.add_rendered_frame_listener(counter);
        QWidget* display = source.make_display_QtWidget(&page);
        display->setGeometry(page.rect());
        page.show();
        wait(500, []{ return false; });
        const int before = counter.drawn();
        wait(2000, []{ return false; });
        const int drawn = counter.drawn() - before;
        const QImage seen = page.grab().toImage();
        const uint32_t shown = seen.pixel(seen.width() / 2, seen.height() / 2) & 0xffffff;
        const int late = (int)((time_as_color() - shown) & 0xffffff);
        delete display;
        source.remove_rendered_frame_listener(counter);
        if (drawn < 10 || late > 1000){
            say(QString("FAILED: the page of a program drew it %1 times in 2 s, %2 ms late").arg(drawn).arg(late));
            return false;
        }
        say(QString("ok: the page of a program draws it %1 times a second").arg((double)drawn / 2, 0, 'f', 1));
        return true;
    }

#ifdef _WIN32
    //  The mouse and the keyboard in the window, by the places on its picture.
    bool click_in_it(VideoSource_Window& source){
        VideoSource_Window::View view;
        const VideoSnapshot snapshot = source.snapshot_with_view(view);
        const std::optional<WindowPlace> place = window_place(view.window);
        if (!snapshot || !place){
            say("FAILED: it does not say which window the picture is of");
            return false;
        }
        const QRect inside = PhoneGame::inside_of(*place);
        say(QString("  the picture is %1x%2 at (%3, %4) of %5x%6; inside of the window: %7x%8 at (%9, %10)")
            .arg(view.part.width).arg(view.part.height).arg(view.part.x).arg(view.part.y).arg(view.width).arg(view.height)
            .arg(inside.width()).arg(inside.height()).arg(inside.x()).arg(inside.y()));
        if (inside.size() != QSize(view.width, view.height)){
            say("FAILED: the picture and Windows do not say the same size");
            return false;
        }

        //  The window is this program itself: nothing of an anti-cheat, and everything can be looked at.
        const AntiCheatAnswer answer = may_be_played(look_around(view.window, true));
        say(QString(answer.play ? "ok: no anti-cheat was found around it" : "FAILED: ") + answer.why);
        if (!answer.play){
            return false;
        }

        const QPoint point = PhoneGame::place_on_screen(QPoint(480, 270), QSize(1920, 1080), view.part, inside);
        bring_window_to_front(view.window);
        if (window_refuses_input(view.window) || !wait(3000, [&]{ return window_is_in_front(view.window) && window_is_at(view.window, point); })){
            say("not tried: the mouse (Windows does not put the window in front here)");
            return true;
        }
        QFile::remove(input_file(m_command_file));
        const QPoint before = mouse_place();
        move_mouse_to(point);
        wait(100, []{ return false; });
        const QPoint there = mouse_place();
        const auto still_there = [&]{ return window_is_in_front(view.window) && window_is_at(view.window, point); };
        if (still_there()){
            press_mouse(true);
            wait(100, []{ return false; });
            press_mouse(false);
        }
        if (still_there()){
            press_escape(true);
            wait(80, []{ return false; });
            press_escape(false);
        }
        QString got;
        wait(5000, [&]{
            got = read_text(input_file(m_command_file));
            return got.contains("escape");
        });
        move_mouse_to(before);
        QFile::remove(input_file(m_command_file));

        //  A quarter of the game from its corner, in the pixels of Qt.
        const QStringList parts = got.split('|');
        const QStringList down = parts.value(0).split(' ');
        const QSize game = normal_game();
        const bool ok = parts.size() == 3 && down.value(0) == "down" && parts[1].startsWith("up ") && parts[2] == "escape" &&
            std::abs(down.value(1).toInt() - game.width() / 4) <= 2 && std::abs(down.value(2).toInt() - game.height() / 4) <= 2 &&
            (there - point).manhattanLength() <= 2;
        say(QString("%1: a click at a quarter of the picture, and Escape: the pointer went to (%2, %3) for (%4, %5), the window got: %6")
            .arg(ok ? "ok" : "FAILED").arg(there.x()).arg(there.y()).arg(point.x()).arg(point.y()).arg(got));
        return ok;
    }
#endif

    int look(){
        VideoSource_Window source(global_logger_tagged(), m_title.toStdString(), Resolution(1920, 1080));
        if (source.state() == VideoSource_Window::State::NOT_SUPPORTED){
            return 2;
        }
        const QRect screen = screen_to_use();
        say(QString("the screen has %1x%2 for windows: a game of %3x%4 in the window")
            .arg(screen.width()).arg(screen.height()).arg(normal_game().width()).arg(normal_game().height()));
        wait(1500, []{ return false; });
        if (source.state() != VideoSource_Window::State::WAITING || source.snapshot_latest_blocking()){
            say("FAILED: there is something to see before the window is open");
            return 1;
        }
        say("ok: it waits for a window that is not open");

        if (!start_window("game")){
            say("FAILED: the window did not start: " + m_window.errorString());
            return 1;
        }
        if (!see_game(source, "the window, without its title bar and borders", 30000)){
            return source.state() == VideoSource_Window::State::NOT_SUPPORTED ? 2 : 1;
        }

        //  A window that stands still.
        wait(1500, []{ return false; });
        const auto age = std::chrono::duration_cast<std::chrono::milliseconds>(
            current_time() - source.snapshot_latest_blocking().timestamp
        ).count();
        if (age > 400){
            say(QString("FAILED: the picture of a window that stands still is %1 ms old").arg(age));
            return 1;
        }
        say(QString("ok: the picture of a window that stands still is %1 ms old").arg(age));
#ifdef _WIN32
        if (!click_in_it(source)){
            return 1;
        }
#endif

        //  How fast it follows. (Measured, not judged: it depends on the computer.)
        command("moving");
        wait(1000, []{ return false; });
        std::set<uint32_t> times;
        std::vector<int> late;
        wait(4000, [&]{
            const VideoSnapshot snapshot = source.snapshot_latest_blocking();
            if (snapshot){
                const uint32_t shown = snapshot->pixel(960, 540) & 0xffffff;
                if (times.insert(shown).second){
                    late.push_back((int)((time_as_color() - shown) & 0xffffff));
                }
            }
            return false;
        });
        std::sort(late.begin(), late.end());
        if (late.size() < 10 || late[late.size() / 2] > 1000){
            say(QString("FAILED: a window that moves gives %1 pictures in 4 s").arg(late.size()));
            return 1;
        }
        say(QString("ok: a window that moves: %1 pictures a second, half of them within %2 ms, 95% within %3 ms")
            .arg((double)late.size() / 4, 0, 'f', 1).arg(late[late.size() / 2]).arg(late[late.size() * 95 / 100]));
        if (!see_display(source)){
            return 1;
        }

        //  The last picture before a large window stands still may be one of
        //  those that are not taken at once.
        for (int c = 0; c < 3 && screen.width() > LARGE_GAME.width() && screen.height() > LARGE_GAME.height() + 60; c++){
            command("large moving");
            wait(1200, []{ return false; });
            command("large");
            wait(300, []{ return false; });
            if (!see_game(source, "a large window, right after it stood still", 1000)){
                return 1;
            }
        }

        command("bars");
        if (!see_game(source, "a window with black bars, without them", 15000)){
            return 1;
        }
        command("game");
        if (!see_game(source, "the first size again", 15000)){
            return 1;
        }

#ifdef _WIN32
        command("minimize");
        if (!wait(10000, [&]{ return source.state() == VideoSource_Window::State::MINIMIZED; }) ||
            source.snapshot_latest_blocking()
        ){
            say("FAILED: a minimized window still gives a picture");
            return 1;
        }
        say("ok: it says so when the window is minimized");
        command("restore");
        if (!see_game(source, "the window after it was minimized", 15000)){
            return 1;
        }
#endif

        stop_window();
        if (!wait(10000, [&]{
            return source.state() == VideoSource_Window::State::WAITING && !source.snapshot_latest_blocking();
        })){
            say("FAILED: a window that was closed still gives a picture");
            return 1;
        }
        say("ok: it waits again after the window was closed");
        if (!start_window("game")){
            say("FAILED: the window did not start again: " + m_window.errorString());
            return 1;
        }
        return see_game(source, "the window that was opened again", 30000) ? 0 : 1;
    }

private:
    QApplication& m_application;
    const QString m_folder;
    const QString m_title;
    const QString m_command_file;
    QProcess m_window;
    QStringList m_report;
    int m_step = 0;
    int m_pictures = 0;
};

}


bool is_window_test(int argc, char* argv[]){
    for (int c = 1; c < argc; c++){
        if (std::strcmp(argv[c], WINDOW_TEST_OPTION) == 0 || std::strcmp(argv[c], WINDOW_TEST_WINDOW_OPTION) == 0){
            return true;
        }
    }
    return false;
}
int run_window_test(QApplication& application, int argc, char* argv[]){
    const QString title = argument_after(argc, argv, WINDOW_TEST_WINDOW_OPTION);
    if (!title.isEmpty()){
        TestWindowOfGame window(argument_after(argc, argv, WINDOW_TEST_WINDOW_OPTION, 2));
        window.setWindowTitle(title);
        window.show();
        return application.exec();
    }
    return WindowTest(application, argument_after(argc, argv, WINDOW_TEST_OPTION)).run();
}



namespace{

class Test_WindowOption : public UnitTest{
public:
    Test_WindowOption()
        : UnitTest("AIPlaysAll::WindowVideo - the window is saved with the video input")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const std::string title = "PS Remote Play \xe2\x80\x93 \"1\" & 2";
        JsonValue json;
        {
            VideoSourceOption option;
            option.set_descriptor(std::make_shared<const VideoSourceDescriptor_Window>(title));
            json = option.to_json();
        }
        //  As it goes to the settings file and comes back.
        VideoSourceOption option;
        option.load_json(parse_json(json.dump()));
        const auto* window = dynamic_cast<const VideoSourceDescriptor_Window*>(option.descriptor().get());
        if (window == nullptr){
            return "it is no window any more";
        }
        if (window->title() != title){
            return "the title is \"" + window->title() + "\"";
        }
        const auto same = [](const VideoSourceDescriptor& x, const VideoSourceDescriptor& y){
            return x == y;
        };
        if (!same(*window, VideoSourceDescriptor_Window(title)) ||
            same(*window, VideoSourceDescriptor_Window("Mail")) ||
            same(*window, VideoSourceDescriptor_Window())
        ){
            return "two windows are the same when they have the same title, and only then";
        }
        if (!VideoSourceDescriptor_Window::from_json(JsonValue())->title().empty()){
            return "nothing that was saved is no window";
        }
        return true;
    }
};

class Test_WindowNotChosen : public UnitTest{
public:
    Test_WindowNotChosen()
        : UnitTest("AIPlaysAll::WindowVideo - no window is chosen yet")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        struct Case{
            Resolution asked;
            Resolution made;
        };
        for (const Case& test : {
            Case{{1920, 1080}, {1920, 1080}},
            Case{{1280, 720}, {1280, 720}},
            Case{{3840, 2160}, {1920, 1080}},
            Case{{}, {1920, 1080}},
        }){
            VideoSource_Window source(logger, "", test.asked);
            if (source.current_resolution() != test.made){
                return "asked for " + test.asked.to_string() + ", got " + source.current_resolution().to_string();
            }
            if (source.state() != VideoSource_Window::State::NOT_CHOSEN || source.snapshot_latest_blocking() ||
                source.snapshot_recent_nonblocking(WallClock::min())
            ){
                return "there is a picture of no window";
            }
        }
        return true;
    }
};

}

void add_tests_WindowVideo(UnitTestDatabase& database){
    database.add<Test_WindowOption>();
    database.add<Test_WindowNotChosen>();
}


}
}
