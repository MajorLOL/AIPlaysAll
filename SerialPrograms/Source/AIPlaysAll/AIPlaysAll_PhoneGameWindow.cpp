/*  AIPlaysAll Phone Game: the game in a window on this computer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <QCoreApplication>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/Concurrency/Mutex.h"
#include "Common/Cpp/Exceptions.h"
#include "Common/Cpp/Logging/GlobalLogger.h"
#include "Common/Cpp/Logging/TaggedLogger.h"
#include "Common/Qt/Redispatch.h"
#include "CommonFramework/Tools/ProgramEnvironment.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_PhoneGamePlayer.h"
#include "AIPlaysAll_WindowMouse.h"
#include "AIPlaysAll_WindowVideo.h"
#include "AIPlaysAll_PhoneGameWindow.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PhoneGame{


namespace{

//  Who moves the mouse further than this from where the program left it wants it back. (A desk that is bumped into does not.)
const int MOVED_PIXELS = 25;
//  How long the mouse has to be left alone before the program takes it.
const double STILL_SECONDS = 1;
const double STILL_AT_MOST = 60;
//  The window behind another one, or closed: the program waits this long.
const double WAIT_AT_MOST = 600;
const double PICTURE_AT_MOST = 60;
//  An anti-cheat may also start later than the game.
const double CHECK_EVERY = 60;
//  The game sees the pointer come before it is clicked.
const int POINTER_MSEC = 60;

bool is_endfield(const QString& text){
    return text.contains("endfield", Qt::CaseInsensitive);
}

//  Lets go of the button or the key, whatever happens in between.
class Held{
public:
    Held(Desk& desk, void (Desk::*press)(bool))
        : m_desk(desk)
        , m_press(press)
    {
        (m_desk.*m_press)(true);
    }
    ~Held(){
        (m_desk.*m_press)(false);
    }
    Held(const Held&) = delete;
    void operator=(const Held&) = delete;

private:
    Desk& m_desk;
    void (Desk::*m_press)(bool);
};

}


//  ---- What is decided without a computer

ChosenWindow choose_window(const QStringList& titles, const QString& wanted, const QString& game){
    ChosenWindow ret;
    if (wanted.isEmpty()){
        for (int c = 0; c < (int)titles.size() && ret.index < 0; c++){
            if (titles[c].trimmed().compare(game, Qt::CaseInsensitive) == 0){
                ret.index = c;
            }
        }
        if (ret.index < 0){
            ret.why = "No window called \"" + game + "\" is open. Open the game on this computer and sign in, or choose its window in the options.";
            return ret;
        }
    }else{
        ret.index = find_window_title(titles, wanted);
        if (ret.index < 0){
            ret.why = "The window \"" + wanted + "\" is not open. Open the game on this computer and sign in, or choose its window in the options again.";
            return ret;
        }
    }
    const QString title = titles[ret.index];
    if (is_endfield(title)){
        return {-1, "The window \"" + title + "\" is another game, which has an anti-cheat: it is not played."};
    }
    if (titles.count(title) > 1){
        return {-1, "More than one window is called \"" + title + "\". Close the one that is not the game (its launcher, for example)."};
    }
    return ret;
}

QRect inside_of(const WindowPlace& place){
    const WindowBorders& borders = place.borders;
    return QRect(
        place.x + borders.left, place.y + borders.top,
        std::max(0, place.width - borders.left - borders.right),
        std::max(0, place.height - borders.top - borders.bottom)
    );
}

QPoint place_on_screen(const QPoint& pixel, const QSize& picture, const PictureBox& part, const QRect& inside){
    //  (The middle of the pixel: on a window that is larger than the picture it is several of the screen.)
    const auto along = [](int at, int size, int start, int length, int from, int most){
        const double share = (std::clamp(at, 0, std::max(0, size - 1)) + 0.5) / std::max(1, size);
        return from + std::clamp((int)std::floor(start + share * length), 0, std::max(0, most - 1));
    };
    return QPoint(
        along(pixel.x(), picture.width(), part.x, part.width, inside.left(), inside.width()),
        along(pixel.y(), picture.height(), part.y, part.height, inside.top(), inside.height())
    );
}

bool is_small_window(const QSize& inside){
    return inside.width() < 1240 || inside.height() < 700;
}

QString said_of_window(QString text){
    text.replace("The phone has no room", "This computer has no room");
    text.replace("on the phone", "in the window of the game");
    text.replace("at the phone", "at the window of the game");
    return text;
}


//  ---- The host

WindowHost::WindowHost(Desk& desk, const QString& game, const QString& wanted)
    : m_desk(desk)
    , m_game(game)
{
    const QStringList titles = m_desk.titles();
    const ChosenWindow chosen = choose_window(titles, wanted, game);
    if (chosen.index < 0){
        throw WindowStopped{chosen.why};
    }
    const QString title = titles[chosen.index];
    m_window = m_desk.find(title);
    if (m_window == nullptr){
        throw WindowStopped{"The window \"" + title + "\" was closed. Open the game, and press Start again."};
    }
    check_anti_cheat(true);
    log("The game: the window \"" + title + "\" on this computer. The mouse is taken while it plays: move it, or press Stop, to have it back.", COLOR_BLUE);

    m_desk.show(title);
    m_desk.bring_to_front(m_window);
    (void)picture();
    if (is_small_window(m_view.inside)){
        log(
            QString("The window of the game is small: %1x%2 without its title bar. Make it 1280x720 or larger: smaller words are read wrong.")
                .arg(m_view.inside.width()).arg(m_view.inside.height()),
            COLOR_RED
        );
    }
}

double WindowHost::now(){
    return m_desk.now() - m_paused;
}

void WindowHost::log(const QString& text, Color color){
    m_desk.log(said_of_window(text), color);
}

void WindowHost::check_anti_cheat(bool with_files){
    AroundGame all = m_desk.look_around(m_window, with_files);
    if (with_files){
        m_files = all.files;
    }else{
        //  (Those of the start: some seconds of work for a large game.)
        all.files = m_files;
    }
    if (all.program && is_endfield(*all.program)){
        throw WindowStopped{"The window belongs to another game, which has an anti-cheat (Arknights: Endfield): it is not played."};
    }
    const AntiCheatAnswer answer = may_be_played(all);
    if (!answer.play){
        throw WindowStopped{answer.why};
    }
    if (with_files){
        log(
            "No known anti-cheat was found, among " + QString::number(all.files->size()) + " names in the folder of " + *all.program +
            ", " + QString::number(all.processes->size()) + " processes, and the services and drivers that run."
        );
        if (m_desk.refuses_input(m_window)){
            throw WindowStopped{
                "The game runs as administrator (or Windows does not say), and AIPlaysAll does not: Windows then keeps every "
                "click away from the game. Start the game without administrator rights. When its launcher does not allow that, "
                "AIPlaysAll has to be started as administrator too."
            };
        }
    }
    m_checked = m_desk.now();
}

void WindowHost::check_mouse(){
    if (!m_desk.in_front(m_window)){
        //  The player does something else on this computer: that is waited for, before the next click.
        m_mouse.reset();
        return;
    }
    if (m_mouse && (m_desk.mouse() - *m_mouse).manhattanLength() > MOVED_PIXELS){
        throw WindowStopped{"The mouse was moved: the program ends, and the mouse is yours.", true};
    }
}

void WindowHost::wait_for_still_mouse(){
    const double end = m_desk.now() + STILL_AT_MOST;
    QPoint last = m_desk.mouse();
    double since = m_desk.now();
    while (m_desk.now() - since < STILL_SECONDS){
        if (m_desk.now() >= end){
            throw WindowStopped{"The mouse is in use: the program ends, and the mouse is yours.", true};
        }
        m_desk.wait(200);
        const QPoint mouse = m_desk.mouse();
        if ((mouse - last).manhattanLength() > 3){
            last = mouse;
            since = m_desk.now();
        }
    }
    m_mouse = last;
}

void WindowHost::wait(int msec){
    int left = std::max(msec, 0);
    do{
        const int slice = std::min(left, 250);
        m_desk.wait(slice);
        left -= slice;
        check_mouse();
    }while (left > 0);
}

QImage WindowHost::picture(){
    const double end = now() + PICTURE_AT_MOST;
    bool told = false;
    for (;;){
        std::optional<Desk::View> view = m_desk.view();
        if (view && view->window != nullptr && !view->picture.isNull()){
            if (view->window != m_window){
                log("The game has another window now: it is looked at as at the start.");
                m_window = view->window;
                m_mouse.reset();
                check_anti_cheat(true);
            }
            m_view = std::move(*view);
            return m_view.picture;
        }
        if (now() >= end){
            throw WindowStopped{"There is no picture of the window of the game. Open it (it may not be minimized), and press Start again."};
        }
        if (!told && now() >= end - PICTURE_AT_MOST + 5){
            told = true;
            log("There is no picture of the window of the game: it is closed or minimized. The program waits for it.", COLOR_ORANGE);
        }
        m_desk.wait(250);
    }
}

std::vector<TextLine> WindowHost::read(const QImage& picture){
    return m_desk.read(picture);
}

WindowHost::Obstacle WindowHost::obstacle(const std::vector<QPoint>& pixels, std::vector<QPoint>& points){
    points.clear();
    const std::optional<WindowPlace> place = m_desk.place(m_window);
    if (!place || place->minimized || place->width <= 0){
        return Obstacle::GONE;
    }
    const QRect inside = inside_of(*place);
    if (std::abs(inside.width() - m_view.inside.width()) > 2 || std::abs(inside.height() - m_view.inside.height()) > 2){
        return Obstacle::RESIZED;
    }
    if (!m_desk.in_front(m_window)){
        return Obstacle::BEHIND;
    }
    for (const QPoint& pixel : pixels){
        points.push_back(place_on_screen(pixel, m_view.picture.size(), m_view.part, inside));
        if (!m_desk.is_at(m_window, points.back())){
            return Obstacle::COVERED;
        }
    }
    return Obstacle::NONE;
}

void WindowHost::wait_for_window(Obstacle first, const std::vector<QPoint>& pixels){
    QString what;
    switch (first){
    case Obstacle::GONE:
        what = "The window of the game is closed or minimized";
        break;
    case Obstacle::COVERED:
        what = "Another window lies over the game";
        break;
    default:
        what = "Another window is in front of the game";
        break;
    }
    log(what + ": nothing is clicked. The program waits until the game is in front again (click on it).", COLOR_ORANGE);
    const double from = m_desk.now();
    std::vector<QPoint> points;
    Obstacle now_there = first;
    while (now_there != Obstacle::NONE && now_there != Obstacle::RESIZED){
        if (m_desk.now() - from >= WAIT_AT_MOST){
            throw WindowStopped{what + ", and it stayed so for " + QString::number((int)std::lround(WAIT_AT_MOST / 60)) + " minutes. Put the game in front, and press Start again."};
        }
        m_desk.wait(500);
        if (!m_desk.place(m_window)){
            //  It was closed. The next picture is that of its new window, when there is one, and looks around it again.
            m_paused += m_desk.now() - from;
            return;
        }
        now_there = obstacle(pixels, points);
    }
    wait_for_still_mouse();
    m_paused += m_desk.now() - from;
    log("The game is in front again: the program goes on.");
}

std::optional<std::vector<QPoint>> WindowHost::to_click(const std::vector<QPoint>& pixels){
    if (m_view.window == nullptr){
        (void)picture();
    }
    check_mouse();
    if (m_desk.now() - m_checked >= CHECK_EVERY){
        check_anti_cheat(false);
    }
    std::vector<QPoint> points;
    Obstacle there = obstacle(pixels, points);
    if (there == Obstacle::NONE && !m_mouse){
        wait_for_still_mouse();
        there = obstacle(pixels, points);
    }
    if (there == Obstacle::NONE){
        return points;
    }
    if (there == Obstacle::RESIZED){
        log("The window of the game has another size now: it is looked at again.");
        m_desk.wait(500);
    }else{
        m_mouse.reset();
        wait_for_window(there, pixels);
    }
    return std::nullopt;
}

bool WindowHost::still_free(const std::vector<QPoint>& pixels, const std::vector<QPoint>& points){
    check_mouse();
    std::vector<QPoint> again;
    if (obstacle(pixels, again) == Obstacle::NONE && again == points && m_desk.is_at(m_window, m_desk.mouse())){
        return true;
    }
    log("Something came in the way of the click: it is not made.", COLOR_ORANGE);
    return false;
}

void WindowHost::tap(int x, int y, int msec){
    const std::vector<QPoint> pixels{QPoint(x, y)};
    const std::optional<std::vector<QPoint>> points = to_click(pixels);
    if (!points){
        return;
    }
    m_desk.move_mouse(points->front());
    m_mouse = points->front();
    m_desk.wait(POINTER_MSEC);
    if (!still_free(pixels, *points)){
        return;
    }
    const Held button(m_desk, &Desk::press_mouse);
    m_desk.wait(std::max(msec, POINTER_MSEC));
}

void WindowHost::swipe(int x1, int y1, int x2, int y2, int msec){
    const std::vector<QPoint> pixels{QPoint(x1, y1), QPoint(x2, y2)};
    const std::optional<std::vector<QPoint>> points = to_click(pixels);
    if (!points){
        return;
    }
    const QPoint from = points->front();
    const QPoint to = points->back();
    m_desk.move_mouse(from);
    m_mouse = from;
    m_desk.wait(POINTER_MSEC);
    if (!still_free(pixels, *points)){
        return;
    }
    const Held button(m_desk, &Desk::press_mouse);
    const int steps = std::max(2, msec / 15);
    for (int c = 1; c <= steps; c++){
        m_desk.wait(15);
        check_mouse();
        if (!m_mouse){
            //  Another window came to the front: the button is let go where it is.
            return;
        }
        const QPoint next = from + (to - from) * c / steps;
        m_desk.move_mouse(next);
        m_mouse = next;
    }
    //  (It stands still at the end, or the list would fly on.)
    m_desk.wait(POINTER_MSEC);
}

void WindowHost::back(){
    if (!to_click({})){
        return;
    }
    const Held key(m_desk, &Desk::press_escape);
    m_desk.wait(80);
}

void WindowHost::start_app(const QString&){
    m_desk.bring_to_front(m_window);
    m_desk.wait(700);
}

void WindowHost::stop_app(const QString&){
    log("The game stays open: the program does not close a window of this computer. Close it yourself when you are done.");
}

void WindowHost::keep_picture(const QImage& picture, const QString& what){
    m_desk.keep_picture(picture, what);
}


//  ---- This computer

namespace{

//  The picture of the window. It is made and taken down in the thread of the program's own window, and nothing waits for
//  that: Stop waits there for the program to end. So it has a logger that is there after the program.
struct WindowPicture{
    ~WindowPicture(){
        if (source && QCoreApplication::instance() == nullptr){
            //  AIPlaysAll itself is closing: there is no thread to take it down in any more.
            (void)source.release();
        }
    }

    //  (Never destroyed: at the end the source can still be at work.)
    TaggedLogger& logger = *[]{
        static TaggedLogger* log = new TaggedLogger(global_logger_raw(), "Game window");
        return log;
    }();
    Mutex lock;
    bool over = false;
    std::unique_ptr<VideoSource_Window> source;
};

class ComputerDesk : public Desk{
public:
    ComputerDesk(ProgramEnvironment& env, CancellableScope& scope, const PhoneOptions& game)
        : m_env(env)
        , m_scope(scope)
        , m_game(game)
    {}
    virtual ~ComputerDesk(){
        take_down();
    }

    virtual double now() override{
        return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    virtual void wait(int msec) override{
        m_scope.wait_for(std::chrono::milliseconds(std::max(msec, 0)));
        m_scope.throw_if_cancelled();
    }
    virtual void log(const QString& text, Color color) override{
        m_env.log(text.toStdString(), color);
    }

    virtual QStringList titles() override{
        QStringList ret;
        for (const std::wstring& title : other_window_titles()){
            ret << QString::fromStdWString(title);
        }
        return ret;
    }
    virtual WindowHandle find(const QString& title) override{
        return find_other_window(title.toStdWString());
    }
    virtual void show(const QString& title) override{
        take_down();
        m_picture = std::make_shared<WindowPicture>();
        queue_on_main_thread([picture = m_picture, called = title.toStdString()]{
            std::lock_guard<Mutex> lg(picture->lock);
            if (!picture->over){
                picture->source = std::make_unique<VideoSource_Window>(
                    picture->logger, called, Resolution(1920, 1080), true, std::chrono::milliseconds(100)
                );
            }
        });
    }
    virtual std::optional<View> view() override{
        m_scope.throw_if_cancelled();
        if (!m_picture){
            return std::nullopt;
        }
        VideoSource_Window::View seen;
        VideoSnapshot snapshot;
        {
            std::lock_guard<Mutex> lg(m_picture->lock);
            if (!m_picture->source){
                return std::nullopt;
            }
            snapshot = m_picture->source->snapshot_with_view(seen);
        }
        if (!snapshot || seen.window == nullptr){
            return std::nullopt;
        }
        const ImageRGB32& canvas = *snapshot.frame;
        const PictureBox on = place_on_canvas(seen.part, (int)canvas.width(), (int)canvas.height());
        View ret;
        ret.picture = QImage(
            (const uchar*)canvas.data(), (int)canvas.width(), (int)canvas.height(),
            (qsizetype)canvas.bytes_per_row(), QImage::Format_RGB32
        ).copy(on.x, on.y, on.width, on.height);
        ret.window = seen.window;
        ret.inside = QSize(seen.width, seen.height);
        ret.part = seen.part;
        return ret;
    }

    virtual std::optional<WindowPlace> place(WindowHandle window) override{
        return window_place(window);
    }
    virtual bool in_front(WindowHandle window) override{
        return window_is_in_front(window);
    }
    virtual void bring_to_front(WindowHandle window) override{
        bring_window_to_front(window);
    }
    virtual bool is_at(WindowHandle window, const QPoint& point) override{
        return window_is_at(window, point);
    }
    virtual bool refuses_input(WindowHandle window) override{
        return window_refuses_input(window);
    }
    virtual AroundGame look_around(WindowHandle window, bool with_files) override{
        return AIPlaysAll::look_around(window, with_files, [this]{ m_scope.throw_if_cancelled(); });
    }

    virtual QPoint mouse() override{
        return mouse_place();
    }
    virtual void move_mouse(const QPoint& point) override{
        move_mouse_to(point);
    }
    virtual void press_mouse(bool down) override{
        AIPlaysAll::press_mouse(down);
    }
    virtual void press_escape(bool down) override{
        AIPlaysAll::press_escape(down);
    }

    virtual std::vector<TextLine> read(const QImage& picture) override{
        std::vector<TextLine> ret = read_text(picture, m_game.language);
        m_scope.throw_if_cancelled();
        return ret;
    }
    virtual void keep_picture(const QImage& picture, const QString& what) override{
        if (picture.isNull()){
            return;
        }
        const KeptPicture kept = save_picture(picture, m_game.game, what);
        if (kept.saved){
            log("A picture of what the window showed: " + kept.file, Color());
        }else{
            log("A picture of what the window showed could not be saved: " + kept.file, COLOR_ORANGE);
        }
    }

private:
    void take_down(){
        if (!m_picture){
            return;
        }
        queue_on_main_thread([picture = m_picture]{
            std::unique_ptr<VideoSource_Window> source;
            {
                std::lock_guard<Mutex> lg(picture->lock);
                picture->over = true;
                source = std::move(picture->source);
            }
        });
        m_picture.reset();
    }

    ProgramEnvironment& m_env;
    CancellableScope& m_scope;
    const PhoneOptions m_game;
    std::shared_ptr<WindowPicture> m_picture;
};

}


//  ---- For the page of a game

WhereOption::~WhereOption(){
    CHOOSE.remove_listener(static_cast<ButtonListener&>(*this));
    WHERE.remove_listener(*this);
}
WhereOption::WhereOption()
    : BatchOption(LockMode::LOCK_WHILE_RUNNING)
    , WHERE(
        "<b>Where the game runs:</b>",
        {
            {Where::PHONE,  "phone",    "Android phone, over USB"},
            {Where::WINDOW, "window",   "A window on this computer (Windows, experimental)"},
        },
        LockMode::LOCK_WHILE_RUNNING,
        Where::PHONE
    )
    , WINDOW(
        false,
        "<b>The window of the game:</b><br>Its title. Empty: the window that has the name of the game.",
        LockMode::LOCK_WHILE_RUNNING,
        "", ""
    )
    , CHOOSE(
        "<b>Choose the window:</b><br>Open the game first.",
        "Show the open windows"
    )
    , ABOUT_WINDOW(
        "<b>The mouse is taken while it plays:</b> the program clicks in the window of the game with the mouse of this "
        "computer, so that window has to stay visible and in front. Move the mouse yourself, or press Stop, and the "
        "program ends. When another window comes to the front, the program waits and clicks nothing.<br>"
        "<b>Not with an anti-cheat:</b> before the first click the program looks at the names of the files in the folder "
        "of the game and of what runs on this computer. When a known anti-cheat is among them, or when it cannot look, it "
        "does not play. The rules of a game may forbid a program all the same."
    )
{
    PA_ADD_OPTION(WHERE);
    PA_ADD_OPTION(WINDOW);
    PA_ADD_STATIC(CHOOSE);
    PA_ADD_STATIC(ABOUT_WINDOW);
    WhereOption::on_config_value_changed(this);
    WHERE.add_listener(*this);
    CHOOSE.add_listener(static_cast<ButtonListener&>(*this));
}

std::string WhereOption::check_validity() const{
#ifndef _WIN32
    if (WHERE == Where::WINDOW){
        return tr_ui("A game in a window of this computer is played on Windows only. Choose the Android phone.").toStdString();
    }
#endif
    return BatchOption::check_validity();
}

void WhereOption::on_config_value_changed(void*){
    const ConfigOptionState state = WHERE == Where::WINDOW ? ConfigOptionState::ENABLED : ConfigOptionState::HIDDEN;
    WINDOW.set_visibility(state);
    CHOOSE.set_visibility(state);
    ABOUT_WINDOW.set_visibility(state);
}

void WhereOption::on_press(ButtonCell&){
    //  The menu of the video input: the titles of the windows that are open now.
    const VideoSourceDescriptor_Window now_chosen{std::string(WINDOW)};
    const std::shared_ptr<const VideoSourceDescriptor> chosen = now_chosen.run_post_select();
    if (chosen){
        WINDOW.set(static_cast<const VideoSourceDescriptor_Window&>(*chosen).title());
    }
}


void play_where(
    ProgramEnvironment& env, CancellableScope& scope,
    const WhereOption& where, const PhoneOptions& game,
    const std::function<void(Host&)>& what
){
    if (where.WHERE == Where::PHONE){
        AgentPhone phone(env, scope, game);
        play_program([&]{ what(phone); });
        return;
    }
    try{
        ComputerDesk desk(env, scope, game);
        WindowHost window(desk, game.game, QString::fromStdString(where.WINDOW).trimmed());
        play_program([&]{
            try{
                what(window);
            }catch (const GameStopped& stopped){
                throw GameStopped{said_of_window(stopped.why)};
            }catch (const PartFailed& failed){
                throw PartFailed{said_of_window(failed.why)};
            }
        });
    }catch (const WindowStopped& stopped){
        if (stopped.by_player){
            //  As good as Stop: what starts a program again after an error leaves the mouse alone then.
            env.log(stopped.why.toStdString(), COLOR_ORANGE);
            throw ProgramCancelledException();
        }
        throw UserSetupError(env.logger(), stopped.why.toStdString());
    }
}


}
}
}
