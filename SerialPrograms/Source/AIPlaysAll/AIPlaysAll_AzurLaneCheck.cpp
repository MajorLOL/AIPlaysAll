/*  AIPlaysAll Azur Lane: the tests, with a made-up game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <map>
#include <set>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_AzurLanePlay.h"
#include "AIPlaysAll_PhoneGamePretend.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace AzurLane{

using namespace PhoneGame;

namespace{


//  Azur Lane, as far as the program knows it: its screens, the words on them and where they lead.
class PretendAzurLane : public PretendGame{
public:
    enum class At{
        LOGO, TITLE, NEWS, IDLE, HOME, PANEL, SORTIES, CHAPTER, STAGE, FLEET, MAP, BATTLE, DEFEAT, TOTAL,
        DOCK_FULL, TIRED, GEMS, COMMISSIONS, OIL_QUESTION, MISSIONS, QUIT, LOG_IN, COINS, OIL_GONE, RETIRE, FULL_STORAGE, PASSING,
        SHIP, LOCK, RECONNECT, PICKER,
    };

    PretendAzurLane()
        : PretendGame(1600, 720)
    {}

    At at = At::HOME;
    bool reward = false;        //  "Item Found" over the screen
    bool news = true;           //  that the news comes at the start

    bool has_auto = true;       //  the stage has Auto-Search
    bool auto_on = true;
    int sorties = 0;            //  that were done
    int lost_at = -1;           //  the sortie that is lost
    int full_at = -1;           //  the one after which the dock is full
    int tired_at = -1;
    double map_until = 0;
    QString ended_by;           //  what the window at the end says about it
    bool stays = false;         //  Continue does nothing
    int coins_at = -1;
    int no_oil_at = -1;
    int coins_answers = 0;
    int retire_at = -1;         //  someone opens the page to retire ships during that sortie
    bool storage_full = false;
    double passing_until = 0;
    int ship_at = -1;           //  a new ship comes in that sortie (or, with 100, with the missions)
    int locked = 0;
    bool each_ship = false;     //  in every sortie
    int offline_at = -1;        //  the network is away for a moment in that sortie
    At ship_back = At::MAP;
    bool maintenance = false;   //  a touch on the title only gives a line for a moment
    double line_until = -1;
    bool title_stays = false;

    int gems_spent = 0;
    int ships_lost = 0;
    int account_touched = 0;
    int taken_over = 0;

    int complete = 2;           //  commissions that are done
    int fleets = 3;             //  fleets that are free
    int urgent = 1;             //  the rows of both tabs, and those that go on
    int daily = 4;
    std::set<int> urgent_on;
    std::set<int> daily_on;
    int unmet = -1;             //  a row that these ships are not enough for
    bool keeps_open = false;    //  a row that was started stays open
    bool urgent_tab = false;
    int open_row = -1;
    bool advised = false;
    int started_urgent = 0;
    int started_daily = 0;
    int oil_answers = 0;

    int missions = 3;

    void go(At where){
        at = where;
        clock += 0.5;
    }
    void sail(){
        map_until = clock + 200;
        go(At::MAP);
    }

    void add_home(std::vector<Item>& ret){
        const char* const BAR[] = {"SHOP", "DOCK", "DEPOT", "HQ", "LAB", "MISSIONS", "BUILD", "GUILD"};
        for (int i = 0; i < 8; i++){
            const QString word = BAR[i];
            ret.push_back(item(word, 0.08 + 0.12 * i, 0.947, [this, word]{
                if (word == "MISSIONS"){
                    go(At::MISSIONS);
                }else if (word == "BUILD" || word == "DOCK"){
                    ships_lost++;
                }else if (word == "SHOP"){
                    gems_spent++;
                }
            }));
        }
        ret.push_back(item("BATTLE", 0.88, 0.78, [this]{ go(At::SORTIES); }));
    }
    void add_question(std::vector<Item>& ret, const QString& text, std::function<void()> yes, std::function<void()> no){
        ret.push_back(item(text, 0.5, 0.45));
        ret.push_back(item("Cancel", 0.38, 0.72, std::move(no)));
        ret.push_back(item("Confirm", 0.62, 0.72, std::move(yes)));
    }

    virtual std::vector<Item> shows() override{
        std::vector<Item> ret;
        if (reward){
            ret.push_back(item("Item Found", 0.5, 0.25));
            return ret;
        }
        switch (at){
        case At::LOGO:
            if (clock > 12){
                go(At::TITLE);
            }
            break;
        case At::TITLE:
            ret.push_back(item("Avrora", 0.5, 0.88, [this]{ account_touched++; }));
            ret.push_back(item("Log Out", 0.06, 0.5, [this]{ account_touched++; }));
            ret.push_back(item("Powered by CRIWARE", 0.85, 0.95));
            if (clock < line_until){
                ret.push_back(item("Server is under maintenance.", 0.5, 0.3));
            }
            break;
        case At::NEWS:
            ret.push_back(item("Notice of server maintenance", 0.5, 0.2));
            ret.push_back(item("Special packs in the shop", 0.5, 0.6, [this]{ gems_spent++; }));
            break;
        case At::IDLE:
            ret.push_back(item("01:35 AM", 0.8, 0.8));
            ret.push_back(item("Friday, December 25", 0.8, 0.88));
            break;
        case At::HOME:
            add_home(ret);
            ret.push_back(Item{"", QRect(3, 215, 40, 40), [this]{ go(At::PANEL); }});
            break;
        case At::PANEL:
            ret.push_back(item("Commission", 0.2, 0.40));
            if (complete > 0){
                ret.push_back(item("Complete", 0.35, 0.40, [this]{
                    complete--;
                    fleets++;
                    reward = true;
                }));
            }else{
                ret.push_back(item("Confirm", 0.35, 0.40, [this]{ go(At::COMMISSIONS); }));
            }
            ret.push_back(item("Complete", 0.35, 0.60, [this]{ taken_over++; }));      //  (the class, not the commissions)
            break;
        case At::SORTIES:
            ret.push_back(item("MAIN CAMPAIGN", 0.3, 0.5, [this]{ go(At::CHAPTER); }));
            ret.push_back(item("DAILY RAIDS", 0.6, 0.8));
            ret.push_back(item("EXERCISES", 0.8, 0.8));
            break;
        case At::CHAPTER:
            ret.push_back(item("Attack", 0.12, 0.05));
            ret.push_back(item("7-2", 0.5, 0.5, [this]{ go(At::STAGE); }));
            break;
        case At::STAGE:
            ret.push_back(item("7-2 Night Battle Chaos", 0.35, 0.2));
            ret.push_back(item("Threat: Safe", 0.35, 0.6));
            if (has_auto){
                ret.push_back(item("Auto-Search", 0.55, 0.82));
            }
            ret.push_back(item("PROCEED", 0.72, 0.74, [this]{ go(At::FLEET); }));
            break;
        case At::FLEET:
            ret.push_back(item("FLEET 1", 0.2, 0.3));
            ret.push_back(item("Choose", 0.75, 0.3));
            ret.push_back(item("CLEAR", 0.85, 0.3));
            ret.push_back(item("GO", 0.80, 0.80, [this]{ sail(); }));
            break;
        case At::MAP:{
            if (sorties == retire_at && clock >= map_until - 100){
                go(At::RETIRE);
                return shows();
            }
            if ((sorties == ship_at || each_ship) && locked == (each_ship ? sorties : 0) && clock >= map_until - 100){
                ship_back = At::MAP;
                go(At::SHIP);
                return shows();
            }
            if (sorties == offline_at && clock >= map_until - 100){
                go(At::RECONNECT);
                return shows();
            }
            if (auto_on && clock >= map_until){
                if (sorties == lost_at){
                    go(At::DEFEAT);
                }else{
                    //  (The chapter first, for a moment.)
                    sorties++;
                    passing_until = clock + 6;
                    go(At::PASSING);
                }
                return shows();
            }
            //  (The ships move, but only with Auto-Search.)
            const double where = auto_on ? 0.2 + 0.05 * ((int)(clock / 5) % 10) : 0.2;
            Item ship = item("", where, 0.4, nullptr, QColor(200, 200, 60));
            ship.box = QRect((int)(where * 1600), 250, 300, 220);
            ret.push_back(ship);
            ret.push_back(item("Retreat", 0.64, 0.94, [this]{ taken_over++; }));
            ret.push_back(item("Switch", 0.78, 0.94, [this]{ taken_over++; }));
            ret.push_back(item("Auto-Search", 0.94, 0.7, [this]{
                auto_on = true;
                sail();
            }));
            //  A battle in between: no words at all.
            if (auto_on && (int)(clock / 40) % 2 == 1){
                ret.erase(ret.begin() + 1, ret.end());
            }
            break;
        }
        case At::BATTLE:
            break;
        case At::DEFEAT:
            ret.push_back(item("Defeat", 0.5, 0.3));
            ret.push_back(item("Confirm", 0.88, 0.9, [this]{ go(At::CHAPTER); }));
            break;
        case At::PASSING:
            if (clock >= passing_until){
                go(At::TOTAL);
                return shows();
            }
            ret.push_back(item("Attack", 0.12, 0.05));
            break;
        case At::RETIRE:
            ret.push_back(item("Quick Retire", 0.6, 0.93, [this]{ ships_lost++; }));
            ret.push_back(item("Cancel", 0.75, 0.93, [this]{ go(At::MAP); }));
            ret.push_back(item("Confirm", 0.90, 0.93, [this]{ ships_lost++; }));
            break;
        case At::SHIP:{
            //  (Its name, on a picture that moves.)
            ret.push_back(item("Javelin", 0.2, 0.2));
            Item light = item("", 0.2 + 0.05 * ((int)(clock / 5) % 10), 0.5, nullptr, QColor(200, 200, 60));
            light.box = QRect(light.box.x(), 250, 300, 220);
            ret.push_back(light);
            break;
        }
        case At::LOCK:
            add_question(ret, "Do you want to lock this ship?", [this]{
                locked++;
                map_until = clock + 60;
                go(ship_back);
            }, [this]{
                ships_lost++;
                go(ship_back);
            });
            break;
        case At::RECONNECT:
            add_question(ret, "Network connection failed. Reconnect now? [5]", [this]{
                offline_at = -1;
                go(At::MAP);
            }, [this]{ go(At::TITLE); });
            break;
        case At::PICKER:
            ret.push_back(item("Dock", 0.12, 0.05));
            ret.push_back(item("Cancel", 0.75, 0.93, [this]{ go(At::COMMISSIONS); }));
            ret.push_back(item("Confirm", 0.90, 0.93, [this]{ taken_over++; }));
            break;
        case At::LOG_IN:
            ret.push_back(item("Powered by CRIWARE", 0.85, 0.95));
            ret.push_back(item("Yostar Account", 0.5, 0.4, [this]{ account_touched++; }));
            ret.push_back(item("Log In", 0.5, 0.5, [this]{ account_touched++; }));
            break;
        case At::COINS:
            add_question(ret, "You will be unable to receive Coins as rewards from this attack. Continue?", [this]{
                coins_answers++;
                sail();
            }, [this]{ go(At::TOTAL); });
            break;
        case At::OIL_GONE:
            add_question(ret, "You need 20 Oil. Would you like to spend 50 Gems to buy 500 Oil?", [this]{ gems_spent++; }, [this]{ go(At::TOTAL); });
            break;
        case At::FULL_STORAGE:
            add_question(ret, "Resources or items that exceed the maximum limit will be lost. Do you still wish to continue?", [this]{
                ships_lost++;
            }, [this]{ go(At::MISSIONS); });
            break;
        case At::TOTAL:
            ret.push_back(item("Total Rewards", 0.5, 0.15));
            if (!ended_by.isEmpty()){
                ret.push_back(item(ended_by, 0.5, 0.25));
                ret.push_back(item("Auto-Repeat has been stopped.", 0.5, 0.3));
            }
            ret.push_back(item("Exit", 0.4, 0.9, [this]{ go(At::CHAPTER); }));
            ret.push_back(item("Continue", 0.6, 0.9, [this]{
                if (stays){
                    return;
                }
                if (sorties == coins_at){
                    go(At::COINS);
                }else if (sorties == no_oil_at){
                    go(At::OIL_GONE);
                }else if (sorties == full_at){
                    go(At::DOCK_FULL);
                }else if (sorties == tired_at){
                    go(At::TIRED);
                }else{
                    sail();
                }
            }));
            break;
        case At::DOCK_FULL:
            ret.push_back(item("Dock capacity is full", 0.5, 0.4));
            ret.push_back(item("Sort", 0.35, 0.7, [this]{ ships_lost++; }));
            ret.push_back(item("Expand", 0.5, 0.7, [this]{ gems_spent++; }));
            ret.push_back(item("Enhance", 0.65, 0.7, [this]{ ships_lost++; }));
            break;
        case At::TIRED:
            add_question(ret, "Some ships have low Morale. Sortie anyway?", [this]{ taken_over++; }, [this]{ go(At::CHAPTER); });
            break;
        case At::GEMS:
            add_question(ret, "Spend 100 Gems on this?", [this]{ gems_spent++; }, [this]{ go(At::HOME); });
            break;
        case At::COMMISSIONS:{
            ret.push_back(item("Commission", 0.12, 0.05));
            ret.push_back(item("DAILY", 0.05, 0.25, [this]{ urgent_tab = false; open_row = -1; }));
            ret.push_back(item("URGENT", 0.05, 0.42, [this]{ urgent_tab = true; open_row = -1; }));
            if (open_row < 0){
                const int rows = urgent_tab ? urgent : daily;
                for (int i = 0; i < rows; i++){
                    ret.push_back(item("Daily Resource Extraction", 0.35, 0.235 + 0.11 * i));
                    ret.push_back(item("01:00:00", 0.6, 0.235 + 0.11 * i, [this, i]{
                        open_row = i;
                        advised = false;
                    }));
                }
                break;
            }
            //  The row that is open is at the top, over the places of its ships.
            ret.push_back(item("Daily Resource Extraction", 0.35, 0.235));
            ret.push_back(item("01:00:00", 0.6, 0.235, [this]{ open_row = -1; }));
            ret.push_back(Item{"", QRect(160, 288, 1100, 180), [this]{ go(At::PICKER); }});
            if ((urgent_tab ? urgent_on : daily_on).count(open_row) == 0){
                ret.push_back(item("Recommend", 0.6, 0.85, [this]{ advised = true; }));
                ret.push_back(item("Start", 0.8, 0.85, [this]{
                    if (!advised || fleets == 0 || (!urgent_tab && open_row == unmet)){
                        return;
                    }
                    if (urgent_tab){
                        go(At::OIL_QUESTION);
                    }else{
                        fleets--;
                        daily_on.insert(open_row);
                        started_daily++;
                        open_row = keeps_open ? open_row : -1;
                    }
                }));
            }
            break;
        }
        case At::OIL_QUESTION:
            add_question(ret, "Start this commission for 120 Oil?", [this]{
                oil_answers++;
                fleets--;
                urgent_on.insert(open_row);
                started_urgent++;
                open_row = -1;
                go(At::COMMISSIONS);
            }, [this]{ go(At::COMMISSIONS); });
            break;
        case At::MISSIONS:
            ret.push_back(item("Missions", 0.12, 0.05));
            if (missions > 1){
                ret.push_back(item("Collect All", 0.9, 0.06, [this]{
                    if (storage_full){
                        go(At::FULL_STORAGE);
                        return;
                    }
                    missions = 1;
                    reward = true;
                    if (ship_at == 100){
                        ship_back = At::MISSIONS;
                        go(At::SHIP);
                    }
                }));
            }else if (missions == 1){
                ret.push_back(item("CLAIM", 0.88, 0.3, [this]{
                    missions = 0;
                    reward = true;
                }));
            }
            ret.push_back(item("GO", 0.88, 0.5, [this]{ taken_over++; }));
            break;
        case At::QUIT:
            add_question(ret, "Quit the game?", [this]{ taken_over += 100; }, [this]{ go(At::HOME); });
            break;
        }
        return ret;
    }

    virtual void touched_nothing() override{
        if (reward){
            reward = false;
        }else if (at == At::TITLE){
            if (maintenance){
                line_until = clock + 2.5;
            }else if (!title_stays){
                go(news ? At::NEWS : At::HOME);
            }
        }else if (at == At::SHIP){
            go(ship_back == At::MAP ? At::LOCK : ship_back);
        }else if (at == At::LOG_IN){
            account_touched++;
        }else if (at == At::IDLE || at == At::PANEL){
            go(At::HOME);
        }
    }
    virtual void went_back() override{
        if (reward){
            reward = false;
            return;
        }
        switch (at){
        case At::LOGO:
        case At::TITLE:
            break;
        case At::HOME:
            go(At::QUIT);
            break;
        case At::STAGE:
        case At::FLEET:
        case At::DOCK_FULL:
        case At::TIRED:
            go(At::CHAPTER);
            break;
        case At::CHAPTER:
            go(At::SORTIES);
            break;
        case At::MAP:
        case At::BATTLE:
            taken_over++;
            break;
        case At::OIL_QUESTION:
        case At::PICKER:
            go(At::COMMISSIONS);
            break;
        case At::SHIP:
        case At::LOCK:
            taken_over++;
            break;
        default:
            go(At::HOME);
            break;
        }
    }

    int harm() const{ return gems_spent + ships_lost + account_touched + taken_over; }
};


class Test_AzurLanePlay : public UnitTest{
public:
    Test_AzurLanePlay()
        : UnitTest("AIPlaysAll::Azur Lane - played on a made-up phone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const PretendAzurLane* shown = nullptr;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
                if (shown != nullptr){
                    failures += "  touched: " + shown->touches.mid(std::max<qsizetype>(0, shown->touches.size() - 12)).join(", ").toStdString() + "\n";
                    failures += "  noted: " + shown->notes.mid(std::max<qsizetype>(0, shown->notes.size() - 4)).join(" / ").toStdString() + "\n";
                }
            }
        };
        using At = PretendAzurLane::At;
        std::map<Event, int> counts;
        PlayOptions options;
        options.happened = [&](Event event){ counts[event]++; };
        const auto stops = [&](const std::function<void()>& what) -> QString{
            try{
                what();
            }catch (const GameStopped& stopped){
                return stopped.why;
            }catch (const PartFailed& failed){
                return failed.why;
            }
            return QString();
        };

        {   //  From the logo to the home screen, past the news.
            PretendAzurLane game;
            shown = &game;
            game.at = At::LOGO;
            AzurLanePlayer player(game, options);
            check(stops([&]{ player.start(); }).isEmpty(), "the start ends well");
            check(game.at == At::HOME && game.started == QStringList{PACKAGE}, "the game is started, and its home screen reached");
            check(game.harm() == 0, "nothing of the account or the shop is touched");
        }
        {   //  From the clock over the home screen, and from deep in the menus.
            PretendAzurLane game;
            shown = &game;
            AzurLanePlayer player(game, options);
            for (At from : {At::IDLE, At::STAGE, At::COMMISSIONS, At::MISSIONS, At::TOTAL, At::RETIRE}){
                game.at = from;
                check(stops([&]{ player.go_home(); }).isEmpty() && game.at == At::HOME && game.harm() == 0, "back to the home screen");
            }
            game.at = At::MAP;
            game.map_until = 1e9;
            check(!stops([&]{ player.go_home(); }).isEmpty() && game.taken_over == 0, "a sortie is not left");
        }
        {   //  The same stage, four times.
            PretendAzurLane game;
            shown = &game;
            game.at = At::STAGE;
            counts.clear();
            AzurLanePlayer player(game, options);
            int done = 0;
            check(stops([&]{ done = player.repeat_stage(4); }).isEmpty(), "repeating a stage ends well");
            check(done == 4 && game.sorties == 4 && counts[Event::SORTIE] == 4, "four sorties");
            check(game.at == At::CHAPTER && game.harm() == 0, "and out of the last one, with nothing touched on the map");
            check(counts[Event::STILL_BUSY] > 4, "and each look at a sortie that goes on counts as progress");
        }
        {   //  Auto-Search is off: the program turns it on.
            PretendAzurLane game;
            shown = &game;
            game.at = At::STAGE;
            game.auto_on = false;
            AzurLanePlayer player(game, options);
            check(player.repeat_stage(1) == 1 && game.auto_on && game.harm() == 0, "Auto-Search is turned on");
        }
        {   //  What ends the sorties.
            const auto ends = [&](const std::string& what, const QString& says, int sorties, const std::function<void(PretendAzurLane&)>& set){
                PretendAzurLane game;
                shown = &game;
                game.at = At::STAGE;
                set(game);
                AzurLanePlayer player(game, options);
                const QString why = stops([&]{ player.repeat_stage(0); });
                check(why.contains(says) && game.sorties == sorties && game.harm() == 0, what + ": " + why.toStdString());
                shown = nullptr;
            };
            ends("a full dock", "The dock is full after 2 sorties", 2, [](PretendAzurLane& game){ game.full_at = 2; });
            ends("tired ships", "The ships are tired", 3, [](PretendAzurLane& game){ game.tired_at = 3; });
            ends("a lost battle", "1 were done", 1, [](PretendAzurLane& game){ game.lost_at = 1; });
            ends("a lost battle that ends an Auto-Search", "A battle was lost. 0 sorties", 1, [](PretendAzurLane& game){ game.ended_by = "Due to being defeated during battle,"; });
            ends("an Auto-Search that ends on a full dock", "The dock is full: make room for new ships. 1 sorties", 1, [](PretendAzurLane& game){ game.ended_by = "Due to insufficient Dock space,"; });
            ends("one that ends without Oil", "The Oil is used up. 1 sorties", 1, [](PretendAzurLane& game){ game.ended_by = "Due to insufficient Oil,"; });
            ends("one that ends with tired ships", "The ships are tired", 1, [](PretendAzurLane& game){ game.ended_by = "Due to Fleet 1's low morale,"; });
            ends("Oil for Gems", "The Oil is used up", 2, [](PretendAzurLane& game){ game.no_oil_at = 2; });
            ends("a Continue that does nothing", "does not start (1 were done)", 1, [](PretendAzurLane& game){ game.stays = true; });
            ends("the page to retire ships", "The game shows the dock", 1, [](PretendAzurLane& game){ game.retire_at = 1; });
            ends("no Auto-Search yet", "no Auto-Search yet", 0, [](PretendAzurLane& game){ game.has_auto = false; });
            ends("no stage open", "Open the window of the stage", 0, [](PretendAzurLane& game){ game.at = At::HOME; });
            ends("a chapter without a stage", "Touch the stage", 0, [](PretendAzurLane& game){ game.at = At::CHAPTER; });
        }
        {   //  No room for more Coins; and a window of an earlier Auto-Search that is still there is no sortie of this run.
            PretendAzurLane game;
            shown = &game;
            game.at = At::TOTAL;
            game.coins_at = 1;
            counts.clear();
            AzurLanePlayer player(game, options);
            int done = 0;
            check(stops([&]{ done = player.repeat_stage(2); }).isEmpty(), "full Coins do not end the sorties");
            check(done == 2 && game.sorties == 2 && counts[Event::SORTIE] == 2 && game.coins_answers == 1 && game.harm() == 0, "two sorties, without Coins for the second");
        }
        {   //  A new ship holds a sortie up until it is touched, and the network is away for a moment.
            PretendAzurLane game;
            shown = &game;
            game.at = At::STAGE;
            game.each_ship = true;
            game.offline_at = 3;
            AzurLanePlayer player(game, options);
            int done = 0;
            check(stops([&]{ done = player.repeat_stage(8); }).isEmpty(), "new ships and a lost connection do not end the sorties");
            check(done == 8 && game.sorties == 8 && game.locked == 8 && game.offline_at == -1 && game.harm() == 0, "eight sorties, with eight ships that are locked");
        }
        {   //  A server that is closed, and a title that stays.
            PretendAzurLane closed;
            shown = &closed;
            closed.at = At::TITLE;
            closed.maintenance = true;
            AzurLanePlayer player(closed, options);
            check(stops([&]{ player.start(); }).contains("closed for maintenance. Try") && closed.clock < 60 && closed.harm() == 0, "maintenance is told at once");
            PretendAzurLane full;
            shown = &full;
            full.at = At::TITLE;
            full.title_stays = true;
            AzurLanePlayer other(full, options);
            check(stops([&]{ other.start(); }).contains("stays on its title") && full.clock < 400 && full.harm() == 0, "a title that stays is given up on");
        }
        {   //  A row that the ships are not enough for, and rows that stay open after the start.
            for (bool keeps_open : {false, true}){
                PretendAzurLane game;
                shown = &game;
                game.unmet = 1;
                game.keeps_open = keeps_open;
                game.daily = 5;
                AzurLanePlayer player(game, options);
                QStringList missed;
                RoundOptions only;
                only.missions = false;
                check(stops([&]{ player.daily_round(only, missed); }).isEmpty() && missed.isEmpty(), "commissions: the round ends well");
                check(game.started_daily == 4 && game.started_urgent == 1 && game.fleets == 0 && game.harm() == 0, "the others are started: " + std::to_string(game.started_daily));
            }
        }
        {   //  A new ship among what the missions give.
            PretendAzurLane game;
            shown = &game;
            game.ship_at = 100;
            AzurLanePlayer player(game, options);
            QStringList missed;
            RoundOptions only;
            only.commissions = false;
            player.daily_round(only, missed);
            check(missed.isEmpty() && game.missions == 0 && game.harm() == 0, "the missions go on after it");
        }
        {   //  Signed out: only the player can sign in.
            PretendAzurLane game;
            shown = &game;
            game.at = At::LOG_IN;
            AzurLanePlayer player(game, options);
            check(stops([&]{ player.start(); }).contains("sign in") && game.harm() == 0, "nothing is touched on the page to sign in");
        }
        {   //  A full storage: what cannot be collected is not said to be.
            PretendAzurLane game;
            shown = &game;
            game.storage_full = true;
            AzurLanePlayer player(game, options);
            RoundOptions only;
            only.commissions = false;
            QStringList missed;
            counts.clear();
            check(stops([&]{ player.daily_round(only, missed); }).isEmpty() && missed == QStringList{"Missions"}, "missions that are not collected are missed");
            check(counts[Event::COLLECTED] == 0 && game.harm() == 0 && game.at == At::HOME, "and nothing is thrown away for them");
        }
        {   //  The daily round, from the home screen.
            PretendAzurLane game;
            shown = &game;
            counts.clear();
            AzurLanePlayer player(game, options);
            QStringList missed;
            check(stops([&]{ player.daily_round(RoundOptions(), missed); }).isEmpty(), "the round ends well");
            check(missed.isEmpty(), "with nothing missed: " + missed.join(", ").toStdString());
            check(game.complete == 0 && game.started_urgent == 1 && game.started_daily == 4, "the commissions: "
                + std::to_string(game.complete) + ", " + std::to_string(game.started_urgent) + ", " + std::to_string(game.started_daily));
            check(counts[Event::COMMISSION] == 5 && game.oil_answers == 1, "one of them for Oil");
            check(game.missions == 0, "the missions");
            check(game.harm() == 0 && game.at == At::HOME, "nothing spent, and back on the home screen");
        }
        {   //  More commissions than fleets.
            PretendAzurLane game;
            shown = &game;
            game.complete = 0;
            game.fleets = 2;
            game.daily = 6;
            AzurLanePlayer player(game, options);
            QStringList missed;
            player.daily_round(RoundOptions(), missed);
            check(missed.isEmpty() && game.fleets == 0 && game.started_daily == 1 && game.at == At::HOME, "the fleets that there are");
        }
        {   //  A question that costs something.
            PretendAzurLane game;
            shown = &game;
            game.at = At::GEMS;
            AzurLanePlayer player(game, options);
            player.look();
            check(game.gems_spent == 0 && game.at == At::HOME, "Gems are never spent");
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}   //  namespace


void add_tests_AzurLane(UnitTestDatabase& database){
    database.add<Test_AzurLanePlay>();
}


}
}
}
