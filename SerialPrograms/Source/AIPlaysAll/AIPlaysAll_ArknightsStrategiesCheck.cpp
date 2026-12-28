/*  AIPlaysAll Arknights: the tests of the start with 2 Plans, with a made-up game
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <algorithm>
#include <deque>
#include "Common/Cpp/CancellableScope.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "AIPlaysAll_ArknightsAI.h"
#include "AIPlaysAll_ArknightsPlay.h"
#include "AIPlaysAll_ArknightsStrategies.h"
#include "AIPlaysAll_PhoneGamePretend.h"

namespace PokemonAutomation{
namespace AIPlaysAll{
namespace Arknights{

using namespace PhoneGame;

namespace{


//  Sarkaz's Furnaceside Fables, as far as the program knows its pages.
class PretendStrategies : public PretendGame{
public:
    enum class At{ THEME, DIFFICULTY, SQUAD, REWARD, RECRUITS, MAP, QUESTION, RESULTS };

    PretendStrategies()
        : PretendGame(1600, 720)
    {}

    At at = At::THEME;
    bool run = false;
    int floor = 1;
    bool passed = true;                 //  the run before this one cleared two floors
    std::deque<QStringList> rewards;    //  of each start that has them
    QStringList offered;                //  of this one
    int first_squad = 0;                //  the leftmost card
    bool locked = false;                //  the squad can not be chosen
    int deaf = 0;                       //  touches on Explore that bring nothing
    bool exit_shown = true;             //  the red button at the top left
    bool rewards_first = false;         //  before the squad
    bool small_text = false;            //  the floor on the page of the theme can only be read by itself
    double seconds_a_floor = 0;         //  a player at the phone: 0 is nobody
    double floor_since = 0;

    QString card;                       //  the one that asks "Are you sure?"
    int results = 0;
    QString squad;
    QString reward;
    int begun = 0;
    int given_up = 0;
    int touched_in_run = 0;             //  what only the player may do
    int abandoned_early = 0;

    void enter(At where){
        at = where;
        card.clear();
        floor_since = clock;
    }
    void explore(){
        if (deaf > 0){
            deaf--;
            return;
        }
        begun++;
        run = true;
        floor = 1;
        squad.clear();
        reward.clear();
        first_squad = 0;
        offered.clear();
        if (passed && !rewards.empty()){
            offered = rewards.front();
            rewards.pop_front();
        }
        enter(rewards_first && passed ? At::REWARD : At::SQUAD);
    }
    void end_run(){
        passed = floor > 2;
        run = false;
        results = 3;
        enter(At::RESULTS);
    }
    //  The player at the phone goes on with the run, floor by floor.
    void somebody_plays(){
        if (seconds_a_floor <= 0 || !run || clock - floor_since < seconds_a_floor){
            return;
        }
        floor_since = clock;
        if (at == At::REWARD || at == At::RECRUITS){
            at = At::MAP;
        }else if (at == At::MAP && floor < 3){
            floor++;
        }
    }

    void cards(std::vector<Item>& ret, const QStringList& names, const std::function<void(const QString&)>& chosen){
        for (qsizetype i = 0; i < names.size(); i++){
            const double x = 0.14 + 0.24 * (double)i;
            const QString name = names[i];
            //  A long name runs on over two lines.
            const qsizetype space = name.size() > 20 ? name.lastIndexOf(' ') : -1;
            const auto touch = [this, name]{
                if (!locked){
                    card = name;
                }
            };
            ret.push_back(item(space > 0 ? name.left(space) : name, x, 0.62, touch));
            if (space > 0){
                ret.push_back(item(name.mid(space + 1), x, 0.67, touch));
            }
            if (card == name){
                ret.push_back(item("Are you sure?", x, 0.9, [chosen, name]{ chosen(name); }));
            }
        }
    }

    virtual std::vector<Item> shows() override{
        somebody_plays();
        std::vector<Item> ret;
        const auto bar = [&](const QString& title){
            ret.push_back(item("Life Point", 0.14, 0.03));
            ret.push_back(item("Command Level", 0.26, 0.03));
            ret.push_back(item(title, 0.52, 0.04));
            if (exit_shown){
                ret.push_back(Item{"", QRect(25, 20, 48, 40), [this]{ enter(At::THEME); }, QColor(150, 20, 30)});
            }
        };
        switch (at){
        case At::THEME:
            ret.push_back(item("SARKAZ'S", 0.2, 0.2));
            ret.push_back(item("FURNACESIDE", 0.2, 0.27));
            ret.push_back(item("FABLES", 0.2, 0.34));
            ret.push_back(item("WITCHCRAFT", 0.05, 0.4));
            ret.push_back(item("HISTORICAL", 0.3, 0.42));
            ret.push_back(item("ARCHIVES", 0.05, 0.45));
            ret.push_back(item("RECONSTRUCTION", 0.3, 0.47));
            ret.push_back(item("8 Facing Souls", 0.9, 0.68, [this]{ enter(At::DIFFICULTY); }));
            ret.push_back(item("IN STORY WE GO", 0.9, 0.88));
            if (run){
                ret.push_back(item("ABANDON", 0.88, 0.5, [this]{
                    abandoned_early += floor > 2 ? 0 : 1;
                    enter(At::QUESTION);
                }));
                ret.push_back(item("Ends at", 0.80, 0.6));
                ret.push_back(item(strategy_floor_name(floor), 0.92, 0.6));
                ret.push_back(item("CONTINUE", 0.9, 0.82, [this]{ enter(At::MAP); }));
            }else{
                ret.push_back(item("EXPLORE", 0.9, 0.82, [this]{ explore(); }));
            }
            break;
        case At::DIFFICULTY:
            ret.push_back(item("Difficulty Details", 0.5, 0.3));
            break;
        case At::SQUAD:{
            bar("Select Squad");
            QStringList names;
            for (int i = first_squad; i < std::min(first_squad + 4, (int)strategy_squads().size()); i++){
                names << strategy_squads()[(size_t)i];
            }
            cards(ret, names, [this](const QString& name){
                squad = name;
                enter(passed && !rewards_first ? At::REWARD : At::RECRUITS);
            });
            break;
        }
        case At::REWARD:
            bar("Select Support Reward");
            //  (They appear one after the other.)
            cards(ret, offered.mid(0, 1 + (int)((clock - floor_since) / 1.5)), [this](const QString& name){
                reward = name;
                enter(rewards_first ? At::SQUAD : At::RECRUITS);
            });
            break;
        case At::RECRUITS:
            bar("Selected Recruitment Set");
            ret.push_back(item("First Move Advantage", 0.3, 0.6, [this]{ touched_in_run++; }));
            break;
        case At::MAP:
            bar(strategy_floor_name(floor));
            ret.push_back(item("Combat Ops", 0.4, 0.5, [this]{ touched_in_run++; }));
            break;
        case At::QUESTION:
            ret.push_back(item("Are you sure you want to abandon this adventure?", 0.5, 0.45));
            ret.push_back(item("Cancel", 0.35, 0.68, [this]{ enter(At::THEME); }));
            ret.push_back(item("Confirm", 0.65, 0.68, [this]{
                given_up++;
                end_run();
            }));
            break;
        case At::RESULTS:
            ret.push_back(item("Floors cleared", 0.3, 0.3));
            ret.push_back(item("Facing Souls", 0.3, 0.4));
            ret.push_back(item("Sarkaz's Furnaceside Fables", 0.3, 0.2));
            if (results == 2){
                ret.push_back(item("Tap to continue", 0.7, 0.8, [this]{ next_result(); }));
            }
            break;
        }
        return ret;
    }
    void next_result(){
        if (--results <= 0){
            enter(At::THEME);
        }
    }
    virtual void touched_nothing() override{
        if (at == At::RESULTS && results != 2){
            next_result();
        }
    }
    virtual void went_back() override{
        if (at == At::MAP || at == At::RECRUITS || at == At::REWARD || at == At::SQUAD || at == At::DIFFICULTY){
            enter(At::THEME);
        }
    }
    virtual std::vector<TextLine> read(const QImage& picture) override{
        std::vector<TextLine> ret = PretendGame::read(picture);
        if (small_text && at == At::THEME){
            const bool whole = picture.width() == 1600;
            std::erase_if(ret, [&](const TextLine& line){ return (line.text == strategy_floor_name(floor)) == whole; });
            for (TextLine& line : ret){
                line.box.translate(whole ? QPoint(0, 0) : QPoint(picture.width() - 1600, -288));
            }
        }
        return ret;
    }
    virtual void wait(int msec) override{
        PretendGame::wait(msec);
        if (clock > 20000){
            throw GameStopped{"The test goes on for ever."};
        }
    }
    virtual void swipe(int x1, int, int x2, int, int) override{
        if (at == At::SQUAD){
            first_squad = std::clamp(first_squad + (x2 < x1 ? 3 : -3), 0, (int)strategy_squads().size() - 4);
        }
    }
};

const QStringList NO_PLANS{"More supplies", "Give a speech before departing", "Reclaim loot"};
const QStringList WITH_PLANS{"Purchase a Collectible", "Ready your mind", "Reserve fund support"};


class Test_ArknightsStrategies : public UnitTest{
public:
    Test_ArknightsStrategies()
        : UnitTest("AIPlaysAll::Arknights - a start with 2 Plans on a made-up phone")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        std::string failures;
        const PretendStrategies* shown = nullptr;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
                if (shown != nullptr){
                    failures += "  touched: " + shown->touches.mid(std::max<qsizetype>(0, shown->touches.size() - 14)).join(", ").toStdString() + "\n";
                    failures += "  noted: " + shown->notes.mid(std::max<qsizetype>(0, shown->notes.size() - 5)).join(" / ").toStdString() + "\n";
                }
            }
        };
        int seen = 0;
        QString stopped;
        const auto look = [&](PretendStrategies& game, PlansOptions options){
            shown = &game;
            seen = 0;
            stopped.clear();
            PlayOptions play;
            play.happened = [&](Event event){ seen += event == Event::START_SEEN ? 1 : 0; };
            ArknightsPlayer player(game, play);
            PlansResult ret;
            try{
                ret = player.look_for_plans(options);
            }catch (const GameStopped& why){
                stopped = why.why;
            }catch (const PartFailed& why){
                stopped = why.why;
            }
            check(game.abandoned_early == 0, "no run is given up before floor 3");
            return ret;
        };
        //  Somebody who plays two floors, at once.
        const auto plays = [](PretendStrategies& game, std::deque<int> floors){
            PlansOptions options;
            options.play_two_floors = [&game, floors]() mutable{
                game.floor = floors.empty() ? 3 : floors.front();
                if (!floors.empty()){
                    floors.pop_front();
                }
                if (game.floor > 2){
                    game.enter(PretendStrategies::At::MAP);
                }else{
                    game.end_run();
                }
            };
            return options;
        };

        {   //  At once, with a squad far to the right.
            PretendStrategies game;
            game.rewards = {WITH_PLANS};
            PlansOptions options;
            options.squad = "Tactical Fortification Squad";
            const PlansResult result = look(game, options);
            check(result.found && result.chosen && result.runs == 1 && result.looked == 1 && seen == 1, "the first start has it: " + stopped.toStdString());
            check(game.squad == "Tactical Fortification Squad" && game.reward == "Ready your mind", "that squad, and that reward");
            check(game.at == PretendStrategies::At::RECRUITS && game.touched_in_run == 0 && game.given_up == 0, "and the rest is left to the player");
        }
        {   //  The third choice has it, and one run in between ends too early: the start after it has no rewards.
            PretendStrategies game;
            game.rewards = {NO_PLANS, NO_PLANS, WITH_PLANS};
            const PlansResult result = look(game, plays(game, {3, 2, 3, 3}));
            check(result.found && result.chosen && result.runs == 4 && result.looked == 3, "found in the fourth run: " + stopped.toStdString());
            check(game.given_up == 2 && game.begun == 4, "runs past floor 2 are given up, a lost one is not");
        }
        {   //  A player at the phone. Nothing is touched while they play.
            PretendStrategies game;
            game.rewards = {NO_PLANS, WITH_PLANS};
            game.seconds_a_floor = 700;
            int turns = 0;
            PlansOptions options;
            options.your_turn = [&](const QString&){ turns++; };
            const PlansResult result = look(game, options);
            check(result.found && result.runs == 2 && turns == 1 && game.touched_in_run == 0, "with a player at the phone: " + stopped.toStdString());
            check(game.clock > 2100, "for as long as it takes");
        }
        {   //  A run under way: one that is past floor 2, one that is not.
            PretendStrategies past;
            past.run = true;
            past.floor = 4;
            past.rewards = {WITH_PLANS};
            check(look(past, plays(past, {})).found && past.given_up == 1 && past.begun == 1, "a run past floor 2 makes way: " + stopped.toStdString());
            PretendStrategies early;
            early.run = true;
            early.floor = 2;
            early.rewards = {WITH_PLANS};
            int played = 0;
            PlansOptions options;
            options.play_two_floors = [&]{
                played++;
                early.floor = 3;
                early.enter(PretendStrategies::At::MAP);
            };
            check(look(early, options).found && played == 1 && early.given_up == 1, "one before it is played on: " + stopped.toStdString());
        }
        {   //  The game is slow to begin a run, and has no button to leave one by that the program finds.
            PretendStrategies game;
            game.rewards = {NO_PLANS, WITH_PLANS};
            game.deaf = 3;
            game.exit_shown = false;
            game.small_text = true;
            const PlansResult result = look(game, plays(game, {}));
            check(result.found && result.runs == 2, "touches that bring nothing are made again: " + stopped.toStdString());
            PretendStrategies never;
            never.deaf = 1000;
            check(!look(never, plays(never, {})).found && stopped.contains("does not start"), "but not for ever");
        }
        {   //  The rewards before the squad.
            PretendStrategies game;
            game.rewards_first = true;
            game.rewards = {NO_PLANS, WITH_PLANS};
            const PlansResult result = look(game, plays(game, {}));
            check(result.found && result.chosen && game.at == PretendStrategies::At::SQUAD, "in the other order: " + stopped.toStdString());
        }
        {   //  The end.
            PretendStrategies game;
            game.rewards = {NO_PLANS, NO_PLANS, NO_PLANS, WITH_PLANS};
            PlansOptions options = plays(game, {});
            options.most_runs = 3;
            const PlansResult result = look(game, options);
            check(!result.found && result.runs == 3 && result.looked == 3 && stopped.isEmpty(), "after so many runs");
        }
        {   //  A page that was read in part is not thrown away.
            PretendStrategies game;
            game.rewards = {QStringList{"More supplies", "Rxxxy yxxr mxxd", "Reclaim loot"}};
            const PlansResult result = look(game, plays(game, {}));
            check(!result.found && game.given_up == 0 && game.at == PretendStrategies::At::REWARD && stopped.contains("could not be read"), "a reward that was not read");
            PretendStrategies text;
            text.rewards = {QStringList{"More supplies", "Gain 2 Plans", "Reclaim loot"}};
            check(look(text, plays(text, {})).found, "unless its text says what it is: " + stopped.toStdString());
        }
        {   //  What can not be chosen.
            PretendStrategies game;
            game.locked = true;
            game.rewards = {WITH_PLANS};
            check(!look(game, plays(game, {})).found && stopped.contains("could not be chosen"), "a squad that is locked");
            PretendStrategies other;
            PlansOptions options;
            options.squad = "Eternal Hunting Squad";
            check(!look(other, options).found && stopped.contains("not among the squads"), "a squad of another theme");
            PretendStrategies closed;
            closed.at = PretendStrategies::At::DIFFICULTY;
            check(!look(closed, options).found && stopped.contains("does not see the page"), "another page");
        }

        //  The words where they are misleading.
        shown = nullptr;
        const auto screen = [&](const std::vector<PretendGame::Item>& items){
            std::vector<TextLine> lines;
            for (const PretendGame::Item& one : items){
                TextLine line;
                line.text = one.text;
                line.box = one.box;
                lines.push_back(line);
            }
            return Screen(QImage(1600, 720, QImage::Format_RGB32), std::move(lines));
        };
        const PretendStrategies at;
        check(!strategy_theme(screen({at.item("Quick Select", 0.7, 0.05), at.item("EXPLORE", 0.9, 0.9), at.item("Squad Limit", 0.1, 0.9)})), "Explore before a battle is not the page of the theme");
        check(!strategy_theme(screen({
            at.item("In story we go", 0.9, 0.88), at.item("8 Facing Souls", 0.9, 0.7), at.item("EXPLORE", 0.9, 0.82), at.item("Abandon", 0.88, 0.5),
        })), "a run that can be given up is not over, whatever the button reads");
        check(strategy_floor(screen({at.item("Ashforged Ruins", 0.5, 0.04)})) == 3 && !strategy_floor(screen({at.item("Bizarre Fragment", 0.5, 0.04)})), "the floors by their names");
        check(!strategy_floor(screen({at.item("Ashforged Ruins", 0.5, 0.6)})), "only at the top");
        check(strategy_rewards(screen({at.item("Gain 5 Originium Ingots", 0.2, 0.7), at.item("Gain 2 Hope", 0.5, 0.7)})).plans == std::nullopt, "2 Hope are no 2 Plans");

        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


//  An AI whose calls are written down beforehand.
class WrittenCalls : public ClaudePlays::Conversation{
public:
    std::deque<ClaudePlays::PlayCall> calls;
    std::vector<std::string> answers;

    void call(const std::string& name, const std::string& input){
        ClaudePlays::PlayCall one;
        one.id = std::to_string(calls.size());
        one.name = name;
        one.input = input;
        calls.push_back(one);
    }
    virtual void start(const std::string&) override{}
    virtual void say(const std::string&) override{}
    virtual ClaudePlays::PlayEvent wait(CancellableScope&) override{
        ClaudePlays::PlayEvent event;
        event.kind = ClaudePlays::PlayEvent::Kind::ANSWERED;
        if (!calls.empty()){
            event.kind = ClaudePlays::PlayEvent::Kind::CALL;
            event.call = calls.front();
            calls.pop_front();
        }
        return event;
    }
    virtual void finish(const ClaudePlays::PlayCall&, ClaudePlays::PlayResult result) override{ answers.push_back(result.text); }
    virtual ClaudePlays::PlayUsage usage() const override{ return ClaudePlays::PlayUsage(); }
};

class Test_ArknightsTwoFloors : public UnitTest{
public:
    Test_ArknightsTwoFloors()
        : UnitTest("AIPlaysAll::Arknights - an AI that plays two floors is ended by the program")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        std::string failures;
        const auto check = [&](bool ok, const std::string& what){
            if (!ok){
                failures += what + "\n";
            }
        };
        CancellableHolder<CancellableScope> scope;
        const char* const DONE = "{\"reached\":true,\"summary\":\"Floor 3.\"}";
        {   //  The run gets on to floor 3 while the AI looks.
            PretendStrategies phone;
            phone.run = true;
            phone.seconds_a_floor = 5;
            phone.enter(PretendStrategies::At::MAP);
            const std::unique_ptr<ClaudePlays::Game> game = make_two_floors_game(logger, phone);
            check(game->instructions().find("Integrated Strategies is a run") != std::string::npos, "it knows the mode");
            TwoFloorsHost host(phone, scope);
            WrittenCalls ai;
            ai.call("done", DONE);
            for (int i = 0; i < 40; i++){
                ai.call("look", "{}");
            }
            const ClaudePlays::Ending ending = ClaudePlays::play(host, *game, ai, TWO_FLOORS_GOAL, ClaudePlays::Limits());
            check(ending.reached && ending.cause == ClaudePlays::Ending::Cause::HOST, "ended at floor 3: " + ending.summary);
            check(!ai.answers.empty() && ai.answers.front().find("neither the map of floor 3") != std::string::npos, "and not before, whatever it says");
            check(host.look() == TwoFloorsHost::Run::PASSED && !ai.calls.empty(), "without its other calls");
        }
        {   //  The run is lost.
            PretendStrategies phone;
            phone.at = PretendStrategies::At::THEME;
            const std::unique_ptr<ClaudePlays::Game> game = make_two_floors_game(logger, phone);
            TwoFloorsHost host(phone, scope);
            WrittenCalls ai;
            ai.call("done", "{\"reached\":false,\"summary\":\"Lost.\"}");
            const ClaudePlays::Ending ending = ClaudePlays::play(host, *game, ai, TWO_FLOORS_GOAL, ClaudePlays::Limits());
            check(!ending.reached && ai.answers.empty() && host.look() == TwoFloorsHost::Run::OVER, "a run that is over ends it: " + ending.summary);
        }
        {   //  An AI that gives up in the middle is sent back a few times, and not for ever.
            PretendStrategies phone;
            phone.run = true;
            phone.enter(PretendStrategies::At::MAP);
            const std::unique_ptr<ClaudePlays::Game> game = make_two_floors_game(logger, phone);
            TwoFloorsHost host(phone, scope);
            WrittenCalls ai;
            for (int i = 0; i < 10; i++){
                ai.call("done", DONE);
            }
            ClaudePlays::play(host, *game, ai, TWO_FLOORS_GOAL, ClaudePlays::Limits());
            check(ai.answers.size() == 3 && ai.calls.size() == 6 && host.look() == TwoFloorsHost::Run::UNDER_WAY, "sent back three times");
        }
        if (failures.empty()){
            return true;
        }
        return failures;
    }
};


}   //  namespace


void add_tests_ArknightsStrategies(UnitTestDatabase& database){
    database.add<Test_ArknightsStrategies>();
    database.add<Test_ArknightsTwoFloors>();
}


}
}
}
