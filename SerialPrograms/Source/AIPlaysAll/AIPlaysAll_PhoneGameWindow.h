/*  AIPlaysAll Phone Game: the game in a window on this computer
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Some games of the phone also run on a PC: with a version of their own
 *  (Arknights), or in Google Play Games on PC. WindowHost is the Host of
 *  AIPlaysAll_PhoneGame.h for such a window, so the same program plays there:
 *
 *    - the picture is that of the window (AIPlaysAll_WindowVideo.h);
 *    - a tap is a click of this computer's own mouse, a swipe is a drag, BACK
 *      is the Escape key.
 *
 *  The player's things stay the player's:
 *
 *    - A game with an anti-cheat is not played (AIPlaysAll_AntiCheat.h). That
 *      is looked at before the first click, and again while it plays.
 *    - Only the window of the game is clicked: right before every click Windows
 *      is asked whether that window is in front and is what lies at that place.
 *      With another window in front, or over the game, the program waits.
 *    - A player who moves the mouse has it back: the program ends, as with Stop.
 *    - The game is not started and not closed.
 *
 *  What a WindowHost asks of the computer goes through a Desk, which a test
 *  makes up. Windows only; experimental, and not tried with a game yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PhoneGameWindow_H
#define PokemonAutomation_AIPlaysAll_PhoneGameWindow_H

#include <functional>
#include <optional>
#include <vector>
#include <QImage>
#include <QPoint>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include "Common/Cpp/Options/BatchOption.h"
#include "Common/Cpp/Options/ButtonOption.h"
#include "Common/Cpp/Options/EnumDropdownOption.h"
#include "Common/Cpp/Options/StaticTextOption.h"
#include "Common/Cpp/Options/StringOption.h"
#include "AIPlaysAll_AntiCheat.h"
#include "AIPlaysAll_PhoneGame.h"
#include "AIPlaysAll_WindowPicture.h"
#include "AIPlaysAll_WindowPlace.h"

namespace PokemonAutomation{
    class CancellableScope;
    class ProgramEnvironment;
    class UnitTestDatabase;
namespace AIPlaysAll{
namespace PhoneGame{


//  The program ends here: "why" says what the player can do. "by_player": the player took the mouse, which is as good as Stop.
struct WindowStopped{
    QString why;
    bool by_player = false;
};


//  Which of the open windows is the game. "wanted" is the title that the player chose; empty: the window that is called as
//  the game. Never a guess: with two of that title, or none, "why" says what to do.
struct ChosenWindow{
    int index = -1;
    QString why;
};
ChosenWindow choose_window(const QStringList& titles, const QString& wanted, const QString& game);

//  The window without its title bar and borders, on the screen.
QRect inside_of(const WindowPlace& place);

//  The place on the screen of a pixel of the picture. "picture": its size. "part": what it shows of the inside of the
//  window. "inside": where that is on the screen. A pixel outside of the picture becomes the nearest one in it.
QPoint place_on_screen(const QPoint& pixel, const QSize& picture, const PictureBox& part, const QRect& inside);

//  Smaller than this the words of a game are too small to be read well.
bool is_small_window(const QSize& inside);

//  What a program says about "the phone", for a player who has the game in a window.
QString said_of_window(QString text);


//  What a WindowHost asks of this computer.
class Desk{
public:
    //  A picture of the game, without black around it, and what it shows.
    struct View{
        QImage picture;
        WindowHandle window = nullptr;
        QSize inside;
        PictureBox part;
    };

    virtual ~Desk() = default;

    virtual double now() = 0;
    //  Throws when the program is stopped.
    virtual void wait(int msec) = 0;
    virtual void log(const QString& text, Color color) = 0;

    //  The titles of the open windows of other programs, and the window of one.
    virtual QStringList titles() = 0;
    virtual WindowHandle find(const QString& title) = 0;
    //  From now on view() shows the window with this title.
    virtual void show(const QString& title) = 0;
    //  Nothing: there is no picture (not open, minimized, or not drawn yet).
    virtual std::optional<View> view() = 0;

    virtual std::optional<WindowPlace> place(WindowHandle window) = 0;
    virtual bool in_front(WindowHandle window) = 0;
    virtual void bring_to_front(WindowHandle window) = 0;
    virtual bool is_at(WindowHandle window, const QPoint& point) = 0;
    virtual bool refuses_input(WindowHandle window) = 0;
    virtual AroundGame look_around(WindowHandle window, bool with_files) = 0;

    virtual QPoint mouse() = 0;
    virtual void move_mouse(const QPoint& point) = 0;
    virtual void press_mouse(bool down) = 0;
    virtual void press_escape(bool down) = 0;

    virtual std::vector<TextLine> read(const QImage& picture) = 0;
    virtual void keep_picture(const QImage& picture, const QString& what) = 0;
};


class WindowHost : public Host{
public:
    //  Finds the window, looks for an anti-cheat, puts the window in front and waits for its first picture. "wanted": see
    //  choose_window(). Throws WindowStopped, as everything here does, when it cannot be played.
    WindowHost(Desk& desk, const QString& game, const QString& wanted);

    //  Without the time that the program waited for another window to go away: no time limit of a game should count that.
    virtual double now() override;
    virtual void wait(int msec) override;
    virtual void log(const QString& text, Color color = Color()) override;
    virtual QImage picture() override;
    virtual std::vector<TextLine> read(const QImage& picture) override;
    using Host::tap;
    virtual void tap(int x, int y, int msec = 120) override;
    virtual void swipe(int x1, int y1, int x2, int y2, int msec = 300) override;
    virtual void back() override;
    //  The window comes to the front. The player starts the game, and closes it.
    virtual void start_app(const QString& package) override;
    virtual void stop_app(const QString& package) override;
    virtual void keep_picture(const QImage& picture, const QString& what) override;

private:
    enum class Obstacle{
        NONE,
        GONE,       //  closed or minimized
        BEHIND,     //  another window has the keyboard
        COVERED,    //  another window lies at that place
        RESIZED,    //  it has another size than on the picture
    };

    void check_anti_cheat(bool with_files);
    //  Has the player moved the mouse since the program left it?
    void check_mouse();
    //  Waits until nobody moves the mouse.
    void wait_for_still_mouse();

    //  Where these pixels of the last picture are on the screen now, when they may be clicked. Waits as long as something
    //  is in the way. Nothing: not now, because the picture that they came from is out of date after that.
    std::optional<std::vector<QPoint>> to_click(const std::vector<QPoint>& pixels);
    //  Once more, with the mouse in its place: right before the button goes down.
    bool still_free(const std::vector<QPoint>& pixels, const std::vector<QPoint>& points);
    Obstacle obstacle(const std::vector<QPoint>& pixels, std::vector<QPoint>& points);
    void wait_for_window(Obstacle first, const std::vector<QPoint>& pixels);

    Desk& m_desk;
    const QString m_game;
    WindowHandle m_window = nullptr;
    Desk::View m_view;
    //  When it was last looked for an anti-cheat, and what the game's folder has.
    double m_checked = 0;
    std::optional<QStringList> m_files;
    double m_paused = 0;
    //  Where the program left the mouse. Nothing: the player may have it.
    std::optional<QPoint> m_mouse;
};


//  ---- For the page of a game

enum class Where{
    PHONE,
    WINDOW,
};

class WhereOption : public BatchOption, private ConfigOption::Listener, private ButtonListener{
public:
    WhereOption();
    ~WhereOption();

    virtual std::string check_validity() const override;

    EnumDropdownOption<Where> WHERE;
    StringOption WINDOW;
    ButtonOption CHOOSE;
    StaticTextOption ABOUT_WINDOW;

private:
    virtual void on_config_value_changed(void* object) override;
    virtual void on_press(ButtonCell& button) override;
};

//  Runs "what" with the host of that choice, as play_program() does.
void play_where(
    ProgramEnvironment& env, CancellableScope& scope,
    const WhereOption& where, const PhoneOptions& game,
    const std::function<void(Host&)>& what
);


void add_tests_PhoneGameWindow(UnitTestDatabase& database);


}
}
}
#endif
