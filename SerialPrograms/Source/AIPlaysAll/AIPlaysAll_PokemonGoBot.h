/*  AIPlaysAll Pokemon GO Bot (AIPlaysAll itself plays Pokémon GO on the phone: the steps of the bot over the agent)
 *
 *  Part of AIPlaysAll (AIPlaysAll before), which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The parts of Mobile/gamebot.py that are ported to C++ (the step, the map, the stop, ...: issue #31) are given a Host and know nothing of
 *  the phone.  PhoneBot is that Host for the phone on USB: what it sees and taps goes through Phone::AgentHost (the agent of
 *  Mobile/agent), the map and the screens are read with the ONNX models of the folder of the bot, and the parts that are not ported yet are
 *  switched off in a way that leaves the game alone:
 *
 *  - catching: the ported catch screen (Catch::do_encounter) with the ported throw (Throw::throw_ball: a single touch through /v1/touch of
 *    agent 0.2.2, or a plain swipe), the berries read with Tesseract; when catching is off, a catch screen is left with the run-away button;
 *  - Team GO Rocket (Rocket::rocket_battle: the speech bubbles, BATTLE, the radar question, the party, the summary; RocketFight::rocket_fight: the
 *    fast taps, the shield, the little game of the charged attack, over the live video when there is one): the ported code when the
 *    switch "rocket_fight" is on; when it is off the step goes back out of it and leaves that stop alone for 30 minutes;
 *  - only here: the Revives for the three that lost such a fight (Revive::give, at the next look at the map, twice at most; the switch "rocket_revive");
 *  - the gifts of the friends (Gifts::gifts_round: open the ones that wait, send one to every friend; the memory of the day is a file in the
 *    folder of the bot) and the clean-up of a full bag (Bag::clean_bag, the red FULL marks of the main menu): the ported code, with the keys
 *    and the closing of the game that the bag needs sent to the agent (see shell()); when the storage and the bag are both full and the game
 *    has been closed, the bot stops (gamebot.py waits there until it sees the game running again - `pidof` -, which the agent cannot tell);
 *  - the GO Pass (Quests::claim_quests: the quest button that turns gold, the tab GO PASS, VIEW REWARDS, CLAIM ALL; the memory of the last look is in
 *    the program): the ported code, over the same touches and swipes; only here: the rest of the research when that had nothing (Quests::claim_rest);
 *  - the temperatures: from the agent (0.2.4 and later: /v1/heat); with an older agent the pause when it gets hot does not happen;
 *  - the layout of the screen: taken to be the one of the canvas (the agent brings every screenshot to the canvas);
 *  - the camera that turns while the next picture is looked at: the swipe is made right away and waited for, which is slower but the same
 *    swipe;
 *  - the live video: not used for looking or throwing yet (screenshots only);
 *  - only here, not in gamebot.py: the sight diary (AIPlaysAll_PokemonGoSight.h, in the folder of the bot) and the vote over pictures for
 *    weak hits on the map (the switch "sight_vote", on unless the program says otherwise).
 *
 *  The commands for the phone that the throw makes (Throw::Host::adb_start(), adb()) are the shell lines of gamebot.py; PhoneBot reads the
 *  touch events and swipes out of them and sends those to the agent (nothing else is sent), the ones that the throw does not wait for in a
 *  thread of their own.
 *
 *  run() is the loop of gamebot.py around step(): a step, its wait, and an error in a step is told and waited out (10 s).  Experimental: not
 *  tried on a real phone yet.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_PokemonGoBot_H
#define PokemonAutomation_AIPlaysAll_PokemonGoBot_H

#include <functional>
#include <memory>
#include <mutex>
#include <map>
#include <optional>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>
#include <opencv2/core.hpp>
#include <QByteArray>
#include <QHash>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include "AIPlaysAll_PokemonGoBag.h"
#include "AIPlaysAll_PokemonGoBrain.h"
#include "AIPlaysAll_PokemonGoDaily.h"
#include "AIPlaysAll_PokemonGoGifts.h"
#include "AIPlaysAll_PokemonGoLayout.h"
#include "AIPlaysAll_PokemonGoLineups.h"
#include "AIPlaysAll_PokemonGoLock.h"
#include "AIPlaysAll_PokemonGoParts.h"
#include "AIPlaysAll_PokemonGoPhone.h"
#include "AIPlaysAll_PokemonGoQuests.h"
#include "AIPlaysAll_PokemonGoRevive.h"
#include "AIPlaysAll_PokemonGoRocket.h"
#include "AIPlaysAll_PokemonGoSight.h"
#include "AIPlaysAll_PokemonGoStep.h"
#include "AIPlaysAll_PokemonGoStorage.h"
#include "AIPlaysAll_PokemonGoTeams.h"
#include "AIPlaysAll_PokemonGoTeamsFiles.h"
#include "AIPlaysAll_PokemonGoThrowPlay.h"
#include "AIPlaysAll_PokemonGoVivillon.h"
#include "AIPlaysAll_PoolThread.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace PokemonGo{
namespace Bot{

using Loop::Point;
using Models::Detection;


//  The map detector of the models of the phone, for Brain::Eyes (the part `box` of the picture is looked at on its own).
class PhoneDetector : public Brain::Detector{
public:
    explicit PhoneDetector(Phone::AgentHost& phone) : m_phone(phone){}
    std::vector<Detection> map(const cv::Mat& img, const cv::Rect& box, double threshold, int top) override;
    std::vector<std::vector<Detection>> maps(const cv::Mat& img, const std::vector<cv::Rect>& boxes, double threshold, int top) override;

private:
    Phone::AgentHost& m_phone;
};


//  What the bot is asked to do: the switches of the program ("spin", "catch", "fast_look", ...), as they are given to the Python bot.
using Switches = std::map<QString, bool>;

//  The switches that PhoneBot plays with: those of the program, with what is not ported yet switched off.  `heat`: the agent can tell the
//  temperatures (0.2.4 and later); the pause for the heat is switched off when it cannot.
Switches playable(const Switches& asked, bool heat = false);


//  What the person chose that is not a switch: "throw_target" (realistic, nice, great, excellent, off), "ball" and "berries" (the order,
//  comma separated, as BERRY_ORDER of gamebot.py).
using Texts = std::map<QString, QString>;


//  What stands in front on the phone, from the windows that have the focus and the apps in front (MobileAgent::power_front()).
enum class Front{
    GAME,                   //  Pokémon GO, also with something small over it (the bar of a game mode, a call in a banner)
    UNKNOWN,                //  the phone does not say it: no reason to stop playing
    SHADE,                  //  the notifications, or the lock screen
    HOME,                   //  the home screen or the recent apps: the game stopped, or somebody left it
    BROKEN,                 //  Android says that the game does not answer, or stopped
    CALL,                   //  a phone call or a video call on the whole screen
    OTHER,                  //  another app, or a question of Android
};
Front what_is_in_front(const QStringList& focus, const QStringList& app, const QString& package);

//  Seconds.  While it plays the bot asks what is in front after a screen that it does not know (at most once in `every`) and before a screenshot (once in
//  `sometimes`).  While it waits it looks again after `look`; another app that is in front for `bring_back` gets the game in front of it, and after
//  `start_again` the game is started again.  A lock screen that stays is tried once more after `unlock_again`.  Waiting for another app is not time played,
//  up to `not_played` for each app that is played: an app that comes back every time must not keep a run of two hours going for days.
struct Waits{
    double every = 5;
    double sometimes = 20;
    double look = 5;
    double bring_back = 60;
    double start_again = 600;
    double unlock_again = 300;
    double not_played = 1800;
};


class PhoneBot : public Step::Host, public Throw::Host, public virtual Bag::Host, public Gifts::Host, public Rocket::Host, public Daily::Host, public Lock::Host, public Layout::Host, public Teams::Host{
public:
    //  `folder`: where what the throws learn is kept (gamebot_throw.json); empty: nowhere.
    PhoneBot(Phone::AgentHost& phone, const Switches& switches, const Texts& texts = Texts(), const QString& folder = QString());
    ~PhoneBot() override;

    Map::State& map_state(){ return m_map; }
    Step::State& step_state(){ return m_step; }
    Daily::State& daily_state(){ return m_daily; }
    //  The pauses that were given to the timers (the full bag, the full storage) are over: switch it on again.  Called before every step.
    void timers();
    //  "(this run: 3 stops, 1 caught, 0 fled)".
    QString counts() const;
    //  Where the time of the phone went since the last call (Phone::AgentHost::take_timing()).
    QString take_timing(){ return m_phone.take_timing(); }
    //  The phone itself (the live video of the parts 'video' and 'look' of Chapter).
    Phone::AgentHost& phone(){ return m_phone; }

    //  ---- Loop::Host
    double monotonic() override{ return m_phone.monotonic(); }
    double play_clock() override;                       //  stands still while the bot waits for the person, a call or another app
    void sleep(double seconds) override{ m_phone.settle(seconds); }
    void log(const QString& text) override{ m_phone.log(text); }
    Loop::Stream* stream() override{ return m_phone.stream(); }
    std::unique_ptr<Loop::Tapper> make_tapper(Point fast, int ms) override{ return m_phone.make_tapper(fast, ms); }
    bool on_map(const cv::Mat& canvas) override{ return m_phone.on_map(canvas); }
    Nav::Lines ocr_lines(const cv::Mat& img, int y0 = 0, std::optional<int> y1 = {}, double scale = 1.0) override{
        return m_phone.ocr_lines(img, y0, y1, scale);
    }
    QString ocr_line(const cv::Mat& img, int lines = 1) override{ return m_phone.ocr_line(img, lines); }
    bool give_up_enabled() override{ return m_phone.give_up_enabled(); }
    bool aim_enabled() override{ return m_phone.aim_enabled(); }
    void aim_disabled() override{ m_phone.aim_disabled(); }
    bool lead_switch_enabled() override{ return m_phone.lead_switch_enabled(); }
    std::map<QString, QStringList> load_mine() override{ return m_phone.load_mine(); }
    void save_mine(const std::map<QString, QStringList>& mine) override{ m_phone.save_mine(mine); }
    QString league() override{ return m_phone.league(); }
    Fight::Known load_seen() override{ return m_phone.load_seen(); }
    void save_seen(const Fight::Known& known) override{ m_phone.save_seen(known); }
    std::map<QString, Minigame::Learned> load_minigames() override{ return m_phone.load_minigames(); }
    void save_minigames(const std::map<QString, Minigame::Learned>& learned) override{ m_phone.save_minigames(learned); }
    void save_picture(const QString& name, const cv::Mat& img) override{ m_phone.save_picture(name, img); }
    void beat() override{ m_phone.beat(); }
    bool stop() override{ return m_phone.stop(); }

    //  ---- Flow::Host
    double wall() override{ return m_phone.wall(); }
    void tap(int x, int y) override{ m_phone.tap(x, y); }
    void swipe(int x1, int y1, int x2, int y2, int ms) override{ m_phone.swipe(x1, y1, x2, y2, ms); }
    void back() override{ m_phone.back(); }
    std::pair<QString, double> screen_class(const cv::Mat& img) override{ return m_phone.screen_class(img); }
    //  First the phone is woken up and its lock screen taken away: the start of a planned run, or of the next app, finds it asleep.
    void restart_game() override{ wake_for_start(); m_phone.restart_game(); }
    void wake_for_start();
    bool repaired(const cv::Mat& img, const QString& screen) override{ return m_phone.repaired(img, screen); }

    //  ---- Start::Host
    void stop_game() override{ m_phone.stop_game(); }
    void start_game() override{ m_phone.start_game(); }
    Start::Launch start_state() override{ return m_phone.start_state(); }
    void start_end() override{ m_phone.start_end(); }

    //  ---- Map::Host
    cv::Mat quick_screenshot() override;
    void swipe_async(int x1, int y1, int x2, int y2, int ms) override{ m_phone.swipe(x1, y1, x2, y2, ms); }
    double uniform(double lo, double hi) override;
    double unit() override;
    bool setting(const QString& key, bool fallback) override;
    bool wanted(const QString& key) override;
    QString count(const QString& key) override;
    bool gifts_round() override;
    void check_menu_full() override;
    void check_all_full() override;
    int clean_bag() override;
    void bag_to_map() override;
    void resume_spin_later() override;
    Sight::Diary* sight() override{ return m_sight.get(); }

    //  ---- Bag::Host
    void swipes(const std::vector<Loop::Stroke>& strokes) override{ m_phone.swipes(strokes); }
    //  The shell lines of the bag as the agent can do them: `am force-stop <package>` (/v1/app) and `input keyevent KEYCODE_X` (/v1/key).
    //  `pidof <package>` cannot be answered: the bot says so and stops (Flow::Interrupted).  Any other line throws std::runtime_error.
    QString shell(const QStringList& args) override;
    QJsonValue bag_keep_saved() override;
    void run_done() override;

    //  ---- Gifts::Host  (package() is that of the bag too)
    void tap_press(int x, int y, int ms) override{ m_phone.press(x, y, ms); }
    QString package() override{ return m_phone.package(); }
    QString today() override{ return Phone::today_text(); }
    //  The memory of the day is a file in the folder of the bot (in the memory of the program when there is no folder).
    std::optional<QByteArray> gift_state_read(const QString& file) override;
    void gift_state_write(const QString& file, const QByteArray& json) override;
    //  The postcard of a gift is pinned first when it gives the pattern of Vivillon that is wanted (set_vivillon(); nothing without it).
    Gifts::Card gift_card(const cv::Mat& img, const QString& name, const Gifts::Button& open) override{
        return m_vivillon.has_value() ? m_vivillon->gift(*this, img, name, open) : Gifts::Card::OPEN;
    }
    void set_vivillon(const Vivillon::Wish& wish){ m_vivillon.emplace(wish); }

    //  ---- Catch::Host
    std::vector<Detection> buttons(const cv::Mat& img) override{ return m_phone.buttons(img); }
    bool quick_live() override{ return m_quick_live; }
    double throw_ball(std::optional<bool>& hit) override;
    QString ball() override;
    QStringList berry_order() override;
    std::optional<QString> tray_table(const cv::Mat& gray) override{ return m_phone.ocr_table(gray); }
    double step() override{ return Step::step(*this, m_map, m_step); }

    //  ---- Throw::Host
    QStringList input_cmd() override{ return {"input"}; }
    Point to_real(double x, double y) override;
    double gauss(double mu, double sigma) override;
    QString setting_text(const QString& key, const QString& fallback) override;
    double quick_time() override{ return m_quick_t; }
    bool live_on() override{ return m_phone.live_stream() != nullptr; }
    std::vector<std::pair<double, cv::Mat>> live_frames(double seconds, double every) override{ return m_phone.live_frames(seconds, every); }
    Throw::Later screenshot_later() override;
    int adb_start(const QStringList& argv, bool capture) override;
    QString adb_communicate(int handle) override;
    void adb_wait(int handle) override;
    void adb(const QStringList& args) override;
    std::vector<Detection> encounter_objects(const cv::Mat& img) override{ return m_phone.encounter_objects(img); }
    std::pair<double, double> throw_params(double cx, double cy, double w, double h) override;
    void save_cal(const Throw::Cal& cal) override;

    //  ---- Rocket::Host
    QString screen_state(const cv::Mat& small) override;
    void rocket_fight() override;
    bool type_in(const QString& text, int erase) override{ return m_phone.type_in(text, erase); }
    //  The best three of this game's own Pokémon (the last scan of its storage) against this one, with the line-ups given with set_lineups() (none
    //  without them, or when the switch "rocket_counters" is off).
    bool picks_party() override{ return m_lineups != nullptr && wanted("rocket_counters"); }
    std::optional<Lineups::Choice> best_party(const QString& who, const Lineups::Party& now) override;
    void leave_out(const QString& name, int cp) override;
    void set_lineups(Lineups::Book* lineups){ m_lineups = lineups; }
    //  The Pokémon of a lost fight get a Revive (AIPlaysAll_PokemonGoRevive.h) at the next look at the map: the switch "rocket_revive", off when it is not
    //  there, because it takes something out of the bag.
    bool revives_party() override{ return setting("rocket_revive", false); }
    void party_fights(const std::array<int, 3>& cps) override;
    void party_lost() override;                         //  (Rocket::Host and Step::Host: whoever sees it)
    //  What came of a way through the bag for them.
    void revived(const Revive::Result& res);

    //  ---- Step::Host
    std::pair<std::optional<double>, std::optional<double>> read_heat() override;
    //  The shape of the screen and the check of the layout (AIPlaysAll_PokemonGoLayout.h).
    //  (An agent before 0.2.6 cannot change the display or read the switch files: the check is off then, as it was before it was ported.)
    bool layout_active() const{ return m_phone.reads_display(); }
    bool screen_ok() override{ return !layout_active() || m_layout.screen.ok; }
    QString layout_state() override{ return layout_active() ? m_layout.state : QString("confirmed"); }
    bool layout_adapt(const QString& why) override{ return layout_active() && Layout::layout_adapt(m_layout, *this, why); }
    void wait_unsupported() override{
        if (layout_active()){
            Layout::wait_unsupported(m_layout, *this);
        }else{
            sleep(5);
        }
    }
    void layout_watch() override{
        if (layout_active()){
            Layout::layout_watch(m_layout, *this);
        }
    }
    void layout_verify(const cv::Mat& img) override{
        if (layout_active()){
            Layout::layout_verify(m_layout, *this, img);
        }
    }
    //  What `dumpsys power` says: "mWakefulness=Awake" or not (the agent says which; an agent before 0.2.5 cannot: the phone is taken as awake).
    QString power_state() override;
    void key_wakeup() override{ m_phone.wake(); }
    //  The swipe lock screen and the game that dims and locks itself (AIPlaysAll_PokemonGoLock.h).
    //  (A lock screen that stays has a PIN or a pattern: the person is told and the run waits for them, without a touch.)
    void unlock() override;
    cv::Mat unlock_game(const cv::Mat& img) override{ return Lock::unlock_game(*this, img); }

    //  ---- Layout::Host  (/v1/info and /v1/display of the agent; an agent before 0.2.6 cannot change the display or read the switch files)
    QString wm_size_text() override;
    void wm_size_set(const QString& size) override;
    void wm_size_reset() override;
    std::optional<QString> record_text() override;
    QString record_write(const QJsonObject& record) override;
    void record_forget() override;
    bool file_exists(const QString& which) override;
    QString file_path(const QString& which) override;
    std::optional<Layout::ScreenRead> read_screen(bool wake) override;
    void reset_same_screen() override{ m_step.same_screen.name.reset(); m_step.same_screen.count = 0; }
    //  The start of a run: look at the screen of the phone (the log says what it is) and take over a display change that an earlier run did not put back.
    void layout_start();
    //  The end of a run: put the display size back when this bot changed it.
    void layout_end();
    //  The Pokémon, PokéStops and gyms on a picture of the map (Brain.map_objects).
    std::vector<Detection> map_objects(const cv::Mat& img){ return m_eyes.map_objects(img); }
    //  Layout::screen_seen() for the size of the last screenshot: called after every screenshot of the bot.
    cv::Mat screenshot() override;

    //  ---- Lock::Host  (/v1/power and /v1/unlock of the agent; an agent before 0.2.5 has none: no lock screen is seen then)
    bool keyguard_showing() override;
    void dismiss_keyguard() override;
    cv::Mat quick_screenshot_grab(const std::function<void()>& on_grab) override;
    bool quests_due(const cv::Mat& img) override;
    QString claim_quests() override;
    bool eggs_due(const cv::Mat& img) override;
    QString incubate_eggs() override;
    QString rocket_battle() override;
    double do_map(const cv::Mat& img) override;
    double do_pokestop(const cv::Mat& img) override;
    double do_encounter(const cv::Mat& img) override;
    void resume_catch_later(double seconds) override;

    //  ---- Daily::Host  (the daily run: see AIPlaysAll_PokemonGoDaily.h; what the person set is in the texts "daily_time", "daily_max_min",
    //  "battle_app", "battle_league", "battle_count" and "daily_force")
    double daily_step() override;
    //  The file of the run is gamebot_daily.json in the folder of the bot (in the memory of the program when there is no folder).
    std::optional<QJsonObject> read_daily() override;
    void write_daily(const QJsonObject& daily) override;
    QJsonValue setting_value(const QString& key) override;
    //  The apps that the agent lists (agent 0.2.3), the Play Store one first; the Play Store one alone when it cannot.
    QStringList game_packages() override;
    //  Are battles chosen (every app fights its own), and the app that is played first then.
    bool battle_wanted() override;
    QString battle_app() override;
    //  The team that the app that is played fights with: made from its own Pokémon, never that of another app.
    std::vector<Battle::Mon> battle_team();
    void set_package(const QString& package) override{ m_phone.set_package(package); }
    void reset_for_game() override;
    //  `am force-stop`, then the recent apps ("close all"), then the home screen: the game is gone, not running in the background.
    void close_game_completely() override;
    //  The battles of the run (Start::auto_battle: GO Battle League through Flow::battle_run of the phone's host).  The run's beat() and time_up()
    //  are the phone's hooks while they go on; the person's stop (the program is stopped) ends them; a Pokémon of a reward is caught by the steps.
    Start::AutoBattle auto_battle(const QString& package, const Daily::Beat& beat, const Daily::Ask& stop, const Daily::Ask& time_up) override;
    //  The weekly teams (Teams::teams_refresh()): due when "teams_weekly" is on and the last round of the game is 6.5 days ago (never without
    //  PvPoke's data, see set_pvpoke()).
    void bag_before_battles() override{ Map::bag_before_battles(*this, m_map); }
    bool teams_due(const QString& package) override;
    void teams_refresh(const QString& package, const Daily::Ask& stop) override;
    //  The battle parties (Teams::make_battle_parties()): due when "battle_parties" is not off and a team has no party that holds it.
    bool parties_due(const QString& package) override;
    void make_parties(const QString& package, const Daily::Beat& beat, const Daily::Ask& stop) override;
    //  With a full Pokémon storage: a look at the Battle screen first.  A reward of the last set that does not fit is remembered for the rest of this
    //  run, as long as the storage stays full (without such a reward the battles go on as usual, also with a full storage).
    bool battles_wait() override;
    //  There is no watchdog: the program is stopped by the person, and every call to the phone has a time limit.
    //  (What does hang on it: while a game is played the phone has to be there.)
    void watchdog(const QString&, bool on) override{ if (on){ m_phone.needed(true); } }
    double slot_time(double now, int hours, int minutes) override;
    QString local_text(double moment) override;
    //  The events of Pokémon GO from the calendar given with set_events() (none without one, or when the switch "events" is off).
    std::vector<Events::Window> event_windows(double now) override;
    QStringList event_notes(double now) override;
    void set_events(Events::Calendar* calendar){ m_events = calendar; }

    //  ---- Teams::Host  (your Pokémon: the collection and the teams of each game are files in the folder of the bot, see
    //  AIPlaysAll_PokemonGoTeamsFiles.h; PvPoke's data comes from set_pvpoke())
    QString tess_line(const cv::Mat& img, const QString& chars) override{ return m_phone.tess_line(img, chars); }
    QString digits_line(const cv::Mat& img) override{ return m_phone.digits_line(img); }
    QJsonObject load_collection() override;
    void save_collection(const QJsonObject& collection) override;
    QJsonObject load_teams() override;
    void make_teams(const QJsonObject& collection) override;
    //  Teams::renew_teams() with its trouble in the log: the teams of an earlier build, or with a Pokémon that is not there, are made again.
    void renew_teams();
    const Collection::Table& table() override;
    QJsonArray formats() override;
    QString game() override{ return package(); }
    QString now_text() override{ return local_text(wall()); }
    //  The team of the league that is fought in becomes battle_team.json in the folder of the bot, when this game is the one that fights.
    bool write_battle_team(const QJsonObject& teams) override;
    void set_pvpoke(Teams::PvPoke* pvpoke){ m_pvpoke = pvpoke; }
    //  The special Pokémon of the last day in the storage, each by its own word in the search of the game (the same in every language): looked at
    //  when a game is closed after a catch (close_game_completely()).  Set: the new ones of the kinds in `kinds` are told to it (which kind, the
    //  app, the new ones as (name, cp), how many there are in the last day, the picture of the result in the folder of the bot); no kinds (the
    //  standard): no look.  (The program sets it when a Discord channel takes them, gamebot's setting 'shiny_check'.)
    enum class Find{
        SHINY,
        PERFECT,                                        //  4 stars: 15/15/15, 100%
        XXL,
        XXS,
    };
    typedef std::function<void(Find find, const QString& package, const std::vector<std::pair<QString, int>>& fresh, int found, const QString& picture)> FindReport;
    void set_find_report(std::vector<Find> kinds, FindReport report){
        m_find_kinds = std::move(kinds);
        m_find_report = std::move(report);
    }
    //  The search for these kinds of the last day: "shiny,4*&age0" (a comma is "or").
    static QString find_search(const std::vector<Find>& kinds);
    //  The Pokémon storage of an app is full, or almost (AIPlaysAll_PokemonGoStorage.h): only the person can make room, so it is told.
    typedef std::function<void(const QString& package, const Storage::News& news)> StorageReport;
    void set_storage_report(StorageReport report){ m_storage_report = std::move(report); }
    //  The run waits for the person: what is in the way, and what to do about it (once each time that it is in the way).
    void set_waits(const Waits& waits){ m_waits = waits; }
    //  Look from now on whether the game is in front (while run() plays): in another app nothing is touched, and what the caller was doing throws.
    //  `game_up`: false when the game is still to be started.
    void watch_front(bool on, bool game_up = true);
    using PersonReport = std::function<void(const QString& title, const QString& what)>;
    void set_person_report(PersonReport report){ m_person_report = std::move(report); }
    //  Told of every count of the run ("stops", "caught", "fled", "won", "lost"): the counters of the program (the history of the days of
    //  the bot's web page, now the Runs panel of AIPlaysAll).
    void set_on_count(std::function<void(const QString&)> on_count){ m_on_count = std::move(on_count); }
    //  The look itself: the new ones (the report is told of them).
    //  One look at the storage for all kinds together; only with something new in it a look for each of them.
    void check_finds();

private:
    //  How the parts of the bot go, for "What failed" (AIPlaysAll_PartCounts.h, AIPlaysAll_PokemonGoParts.h).  on_line(): every line of the log;
    //  lines_since(): those after the `count` that lines_told() said before.  counted(): a go at `part`: `run` does it, `judge` says how it went
    //  from what that returned and the lines (nothing: no go).  An error is a failure, and goes on.
    void on_line(const QString& text);
    //  watch_storage(): what such a line says of the Pokémon storage.  storage_done(): another app comes, or the run ends.
    void watch_storage(const QString& text);
    void storage_done();
    uint64_t lines_told();
    QStringList lines_since(uint64_t count);
    //  Each app is an account of its own, and its parts can fail on their own.  (Those that fail now and then by themselves are counted together.)
    std::string part_name(const char* part, PartCounts::Kind kind){
        return std::string(part) + (kind == PartCounts::Kind::NORMAL && package().endsWith(".ares") ? " (second app)" : "");
    }
    template <typename Run, typename Judge>
    auto counted(const char* part, PartCounts::Kind kind, Run run, Judge judge) -> decltype(run()){
        const uint64_t before = lines_told();
        PartCounts::Go go(part_name(part, kind), kind);
        try{
            auto out = run();
            const std::optional<Parts::Result> result = stop() ? std::nullopt : std::optional<Parts::Result>(judge(out, lines_since(before)));
            if (result.has_value()){
                switch (result->outcome){
                case PartCounts::Outcome::WORKED:
                    go.worked();
                    break;
                case PartCounts::Outcome::FAILED:
                    go.failed(result->why);
                    break;
                case PartCounts::Outcome::NOTHING:
                    go.nothing();
                    break;
                }
            }
            return out;
        }catch (const Flow::Interrupted&){                  //  (the person stopped the program: not a go)
            throw;
        }catch (const std::exception& e){
            go.failed(e.what());
            throw;
        }
    }

    //  The files of the bot (the memory of the day of the gifts, the file of the daily run): in the folder, or in the memory of the program.
    std::optional<QByteArray> read_file(const QString& file);
    bool write_file(const QString& file, const QByteArray& data);
    Start::Settings battle_settings();
    //  When the daily run started that goes on now (0: none).
    double daily_start();
    //  A command of the throw for the phone, sent to the agent: what the phone wrote (throws std::runtime_error when the agent says no).
    QString send(const QStringList& args);
    struct Running{
        PoolThread thread;
        QString out;
        QString error;
    };

    Phone::AgentHost& m_phone;
    Switches m_switches;
    Texts m_texts;
    QString m_folder;
    Throw::Memory m_memory;
    double m_quick_t = 0.0;
    bool m_quick_live = false;          //  the last quick look was a picture of the live video (spin_stop.quick_screenshot.live)
    std::mutex m_running_lock;
    std::map<int, std::unique_ptr<Running>> m_running;
    int m_next_handle = 1;
    PhoneDetector m_detector;
    Brain::Eyes m_eyes;
    std::optional<Brain::Thresholds> m_usual_th;        //  of the looks at the map without the repairs; empty: sight-thresholds.json says them
    std::unique_ptr<Sight::Diary> m_sight;              //  the sight diary (in the folder of the bot)
    Map::State m_map;
    Step::State m_step;
    Bag::State m_bag;
    Quests::State m_quests;                             //  when the quests were looked at last
    Quests::EggState m_eggs;                            //  when the eggs were looked at last
    Daily::State m_daily;                               //  what the daily run remembers between two calls
    Events::Calendar* m_events = nullptr;               //  the calendar of the events of the game (owned by the program)
    Teams::PvPoke* m_pvpoke = nullptr;                  //  PvPoke's species, formats and rankings (owned by the program)
    std::optional<Vivillon::Pins> m_vivillon;           //  the postcards to pin (nothing: none)
    //  A JSON object kept in the folder of the bot (in the memory of the program when there is no folder).
    QJsonObject read_json(const QString& file);
    void write_json(const QString& file, const QJsonObject& object);
    std::map<QString, QByteArray> m_files;              //  the files of the gifts and of the daily run when there is no folder
    QStringList m_team_names;                           //  the team of the battles
    int m_won = 0;
    int m_lost = 0;
    bool m_told_packages = false;
    bool m_told_teams = false;
    QHash<QString, double> m_parties_tried;             //  the start of the daily run in which the battle parties of an app were made, or tried
    QHash<QString, double> m_teams_looked;              //  the same: the teams of the app were looked at (renew_teams())
    QHash<QString, double> m_reward_waits;              //  the same: a reward of the battles of the app does not fit in its full storage
    bool reward_waits();
    std::optional<bool> m_look_left;                    //  battles_wait() left its screen as it is; true: a Pokémon to catch is on it
    std::mt19937_64 m_random;
    std::optional<double> m_spin_at;
    std::optional<double> m_catch_at;
    bool m_told_heat = false;
    bool m_told_power = false;
    void told_no_power();
    Layout::State m_layout;
    std::optional<MobileDisplayFiles> display_files();   //  the files of the agent for the display (nothing when the agent cannot say)
    int m_stops = 0;
    int m_caught = 0;
    int m_fled = 0;
    std::mutex m_lines_lock;                            //  (the throw logs from a thread of its own)
    QStringList m_lines;                                //  the last lines of the log, and how many there were in all
    uint64_t m_lines_count = 0;
    Parts::LineWatch m_line_watch;
    Lineups::Book* m_lineups = nullptr;                 //  the line-ups of Team GO Rocket (owned by the program)
    struct LeftOut{
        Lineups::LeftOut mons;
        double since = 0;                               //  (after LEFT_OUT_FOR they are tried again: the person can have healed them)
    };
    std::map<QString, LeftOut> m_left_out;              //  by game: the Pokémon that are not chosen against Team GO Rocket
    std::array<int, 3> m_in_fight = {0, 0, 0};          //  the CP of the party that went into the fight against them since the map was seen (0: not read)
    bool m_lost_told = false;                           //  ... and that this fight was lost is known
    Revive::Waiting m_fainted;                          //  the Pokémon that a lost fight left without HP
    bool revive_fainted();                              //  gives them their Revives, from the map and back; false: there is nobody
    int m_rocket_fights = 0;                            //  the fights that were on the screen in this go at Team GO Rocket
    double m_encounter_s = 0;                           //  the time on the catch screen of this Pokémon, without the look at it that goes on:
    std::optional<double> m_encounter_from;             //  since when that goes on
    bool m_ran_away = false;                            //  the bot itself left it, after its last ball
    FindReport m_find_report;
    std::vector<Find> m_find_kinds;
    std::optional<Teams::StorageLook> search_finds(const std::vector<Find>& kinds);     //  none: the storage was not searched
    bool tell_new(Find find);                           //  false: the storage was not searched
    std::vector<std::pair<QString, int>> new_finds(const std::vector<std::pair<QString, int>>& found, const QString& memory, bool keep);
    StorageReport m_storage_report;
    PersonReport m_person_report;
    bool m_locked_told = false;                         //  the person was told of the lock screen that is there now
    Waits m_waits;
    //  The bot waits for the person, a call or another app: that is not time played.
    void hold(bool on, double played = 0);              //  `played`: s of it that do count
    int m_holding = 0;
    double m_held_from = 0;
    double m_held = 0;                                  //  s that the bot waited: not played
    double m_app_held = 0;                              //  s of that for another app in front, since this app is played
    QString m_app_told;                                 //  the app in front that the person was told of last, and when (monotonic())
    double m_app_told_at = 0;
    void tell_person(const QString& title, const QString& what);
    void look_later();
    bool wake(const QString& why);                      //  true: it slept
    bool locked_now();                                  //  the lock screen is what stands on the phone
    bool front(Front& now, QString& name);              //  what is in front now, and the name of it for the log; false: the phone did not answer
    void look_front(bool unknown);
    //  Empty: the game is in front again; else why it has to be started again.  `aside`: s of a call and of a lock screen.
    QString wait_for_game(Front now, QString name, double& aside);
    std::optional<double> m_full_since;                 //  the Pokémon storage is full since then
    std::string m_room_part = Storage::PART;            //  that part, with the app that the last line about the storage was of
    int m_caught_before = 0;                            //  the catches of this run before this app
    std::function<void(const QString&)> m_on_count;
    int m_finds_checked = -1;                           //  m_caught at the last look at the special ones (gamebot.SHINY_STATE)
};


//  The phone did not answer for `phone_gone_after` seconds: no request came through in that time, whatever part of the bot asked (testlog
//  12 Dec 2026: the phone fell away at 01:20 and the run went on failing, without a word to the person, until it was closed at 02:11).
//  (AgentHost::give_up_after(). Until 25 December 2026 only two texts of an agent on a Raspberry Pi counted, not what adb says of a cable
//  that is out, and nothing counted during a daily run.)
class PhoneGone : public std::runtime_error{
public:
    using std::runtime_error::runtime_error;
};
const double PHONE_GONE_AFTER = 10 * 60;            //  s

//  The loop of the bot: step after step (the daily run when "daily_cycle" is on: Daily::daily_cycle() instead of a step) until the person stops it
//  (Flow::Interrupted is thrown then).  Every step `beat` is told how it goes (it may be empty).  A phone that does not answer for
//  `phone_gone_after` seconds ends it with PhoneGone; one that comes back before that is played on.
void run(PhoneBot& bot, const std::function<void()>& beat = std::function<void()>(), double phone_gone_after = PHONE_GONE_AFTER);


}
}
}
}
#endif
