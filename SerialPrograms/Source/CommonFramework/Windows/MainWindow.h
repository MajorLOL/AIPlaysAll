/*  Main Window UI
 *
 *  From: https://github.com/PokemonAutomation/
 *
 */

#ifndef PokemonAutomation_MainWindow_H
#define PokemonAutomation_MainWindow_H

#include <memory>
#include <string>
#include <vector>
#include <QMainWindow>
#include "Common/Cpp/Options/ConfigOption.h"
#include "PanelLists.h"
#include "CommonFramework/Environment/SystemSleep.h"
#include "CommonFramework/Panels/PanelTools.h"
#include "CommonFramework/Panels/PanelSession.h"

class QVBoxLayout;

namespace PokemonAutomation{

class LoggerWindow;
class WallpaperWidget;
namespace AIPlaysAll{
    class AppView;
    class PanelOverlay;
    struct AboutInfo;
    namespace Assistant{
        class HttpTransport;
        class Panel;
        class Service;
    }
}


class MainWindow
    : public QMainWindow
    , public PanelHolder
    , public ConfigOption::Listener
    , public SystemSleepController::Listener
{
public:
    //  The window's screen is the one of the setup: the games, the programs,
    //  the program itself (see AIPlaysAll_Setup.h).
    //  "app_test": the screens have no clock of their own and nothing opens
    //  outside the window (the test of the interface drives them).
    explicit MainWindow(QWidget* parent = nullptr, bool app_test = false);
    ~MainWindow();

    //  The screens.
    AIPlaysAll::AppView* app_view(){ return m_app; }

    //  What the buttons along the top do. Also for the test of the interface
    //  (AIPlaysAll_SelfTest.cpp).
    void show_games();
    void show_settings();
    //  A button of the top bar of the screen at the start (a window of its
    //  own, before this one took over): "settings", "claude", "log",
    //  "buttons", "consoles" or "about" (see AIPlaysAll::SetupResult::open_panel).
    void open_start_panel(const QString& panel);
    //  Opens a program by the name of its game and its own name. False if
    //  a program runs or there is no such game.
    bool open_program(const std::string& game, const std::string& program);
    //  The game as a click on its cartridge shows it, and then one of its
    //  programs (empty: none).
    bool open_game(const QString& game, const QString& program);
    //  Shows a game by its name in the list of games, as a click on its
    //  cartridge does. False if a program runs or there is no such game.
    bool open_game(const QString& game);
    //  The program of the last time, picked on the page with its game's
    //  programs (not started). Nothing when there is none or one is open.
    void open_last_program();

    AIPlaysAll::AboutInfo about_info() const;
    LoggerWindow& output_window(){ return *m_output_window; }

    //  What the buttons "About", "Output" and "Buttons" show: a panel that lies over this
    //  window (AIPlaysAll_Panel.h), not a window of its own. Everything is one program in one
    //  window, and closes with it.
    enum class WindowPanel{
        NONE,
        ABOUT,
        OUTPUT,
        BUTTONS,
        CONSOLES,   //  the guide of the consoles
        TWITCH,     //  the Twitch stream (AIPlaysAll_StreamPanel.h)
        DISCORD,    //  messages to Discord and the status (AIPlaysAll_Discord.h)
        RUNS,       //  the statistics of the runs (AIPlaysAll_RunStats.h)
        PLAYER2,    //  player 2 over the internet (AIPlaysAll_RemotePlay.h)
    };
    void show_window_panel(WindowPanel panel);
    //  AIPlaysAll: the whole log, the file on disk, in the editor that
    //  opens .log files (the button "Output" is gone: Copy for Claude has
    //  what matters).
    void open_log_file();
    WindowPanel window_panel() const{ return m_window_panel; }
    AIPlaysAll::PanelOverlay& panel_overlay(){ return *m_panel; }

    //  The panel with Claude at the right: shown or hidden.
    void show_assistant(bool show);
    AIPlaysAll::Assistant::Service& assistant(){ return *m_assistant; }
    AIPlaysAll::Assistant::Panel& assistant_panel(){ return *m_assistant_panel; }
    //  Makes the assistant anew with another connection than the network
    //  and its files in another folder: for the test of the interface,
    //  which answers for Claude and GitHub itself and has no keys.
    void remake_assistant(
        std::unique_ptr<AIPlaysAll::Assistant::HttpTransport> transport,
        const std::string& settings_folder
    );


private:
    virtual void changeEvent(QEvent* event) override;
    virtual void closeEvent(QCloseEvent* event) override;
    virtual void resizeEvent(QResizeEvent* event) override;
    virtual void moveEvent(QMoveEvent* event) override;

    void close_panel() noexcept;
    //  AIPlaysAll: before the open panel is closed (AIPlaysAll/AIPlaysAll_LetGo.h).
    void let_go_of_consoles();

    // implements PanelHolder::report_new_panel_intent()
    virtual bool report_new_panel_intent(const PanelDescriptor& descriptor) override;
    // implements PanelHolder::load_panel()
    virtual void load_panel(
        std::shared_ptr<const PanelDescriptor> descriptor,
        std::unique_ptr<PanelSession> panel
    ) override;

private:
    // implements PanelHolder::on_busy()
    // called when an automation program is running
    virtual void on_busy() override;
    // implements PanelHolder::on_idle()
    // called when no automation program is not running
    virtual void on_idle() override;
    virtual void on_config_value_changed(void* object) override;
    virtual void sleep_suppress_state_changed(SleepSuppress new_state) override;

    void update_wallpaper();
    //  The screens, with what the buttons along the top do.
    void make_app_view(bool test);
    //  The program of the last time, for "Continue with ..." on the games.
    void update_resume();
    //  AIPlaysAll: which controller the open program has and whether it is
    //  connected, for the header of its page (asked twice a second).
    void update_controllers();
    //  AIPlaysAll: player 2 over the internet gets the controller of the program that is open.
    void connect_player2();
    //  AIPlaysAll: "Running <program> 12:34" in the header and the title of
    //  the window (so that the taskbar says it too), once a second.
    void update_busy_text();
    //  AIPlaysAll: the program that is open is started, as with its Start
    //  button (Start, or a double-click, on the page with the programs). While it is still getting
    //  ready, tried again a little later ("tries": how often so far).
    void start_open_program(int tries);
    void set_sleep_label(const QString& text);
    void make_assistant(
        std::unique_ptr<AIPlaysAll::Assistant::HttpTransport> transport,
        const std::string& settings_folder
    );

private:
    WallpaperWidget* centralwidget = nullptr;
//    QStatusBar* statusbar;

    //  The window's own screen (a child of the central widget), and the games
    //  it shows (the same order as the list of programs has).
    AIPlaysAll::AppView* m_app = nullptr;
    std::vector<AIPlaysAll::HomeGame> m_game_list;
    //  Claude: what it needs to work, and its panel at the right.
    std::unique_ptr<AIPlaysAll::Assistant::Service> m_assistant;
    AIPlaysAll::Assistant::Panel* m_assistant_panel = nullptr;

    //  The programs and the panel of each, kept out of sight: the screens show
    //  them.
    ProgramSelect* m_program_list = nullptr;

    //  Keep a reference to the panel descriptor since it is referenced by the
    //  panel instance and the original descriptor may destroyed at any time.
    std::shared_ptr<const PanelDescriptor> m_current_panel_descriptor;
    std::unique_ptr<PanelSession> m_current_panel;
    QWidget* m_current_panel_widget;

    //  The panel over the window, and what it shows. (The diagram and the log are held in
    //  it while it shows them: they are made here and deleted here, before the window's
    //  children are.)
    AIPlaysAll::PanelOverlay* m_panel = nullptr;
    WindowPanel m_window_panel = WindowPanel::NONE;
    std::unique_ptr<LoggerWindow> m_output_window;

    std::unique_ptr<SleepSuppressScope> m_sleep_scope;

    bool m_pending_resize = false;
    bool m_pending_move = false;
    bool m_panel_transition = false;
    //  A program runs.
    bool m_busy = false;
    //  AIPlaysAll: since when the program runs (milliseconds since the epoch),
    //  and its name, for the state in the header and the window's title.
    qint64 m_busy_since = 0;
    QString m_busy_name;
    //  AIPlaysAll: the options of the program as it was opened, and whether it
    //  ran since: the way back asks first when they changed and it never ran.
    std::string m_opened_options;
    bool m_ran_since_open = false;
    bool m_close_confirmed = false;
    //  AIPlaysAll: the keyboard played the console since the program was opened
    //  (AIPlaysAll/AIPlaysAll_LetGo.h).
    bool m_keyboard_played = false;
    QString m_base_title;
};

// returns given X value, but bounded by 0 and screen_width
int32_t move_x_within_screen_bounds(int32_t x_pos);
// returns given y value, but bounded by 0 and screen_height
int32_t move_y_within_screen_bounds(int32_t y_pos);


}
#endif
