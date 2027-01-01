/*  VS Seeker Trainer Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The decisions of the VS Seeker Trainer: what it reads in the battle texts,
 *  what it counts, when it goes back to the nurse and when it stops (played on a
 *  pretend game), and the walks it takes from the AutoStory.
 *
 */

#include <algorithm>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
#include "Common/Cpp/Logging/AbstractLogger.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStory.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryPlace.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryRescue.h"
#include "VideoGames/PokemonFRLG/Programs/AutoStory/PokemonFRLG_AutoStoryWords.h"
#include "PokemonFRLG_VsSeekerSession.h"
#include "PokemonFRLG_VsSeekerTrainer_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{

//  The first thing that is wrong. Empty: nothing.
class Checks{
public:
    void operator()(bool good, const std::string& what){
        if (!good && m_failed.empty()){
            m_failed = what;
        }
    }
    void same(int is, int should, const std::string& what){
        (*this)(is == should, what + ": " + std::to_string(is) + ", not " + std::to_string(should));
    }
    UnitTestResult result() const{
        return m_failed.empty() ? UnitTestResult(true) : UnitTestResult(m_failed);
    }
private:
    std::string m_failed;
};


class Test_VsSeekerTexts : public UnitTest{
public:
    Test_VsSeekerTexts()
        : UnitTest("PokemonFRLG::VsSeeker - battle texts")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        story_set_language(Language::English);
        Checks check;
        const std::vector<int> any;
        const std::vector<int>& known = vs_seeker_route13_prizes();

        check.same(vs_seeker_prize("red got $2088 for winning!", known), 2088, "Sheila");
        check.same(vs_seeker_prize("red got $1944 for winning!", known), 1944, "Lola");
        check.same(vs_seeker_prize("red got $3528 for winning!", known), 3528, "Sheila after the League");
        check.same(vs_seeker_prize("red got $4176 for winning!", known), 4176, "Sheila, AMULET COIN");
        check.same(vs_seeker_prize("red got $2,088 for winning!", known), 2088, "a comma");
        check.same(vs_seeker_prize("red got 82088 for winning!", known), 2088, "the sign read as an 8");
        check.same(vs_seeker_prize("r2 got $2088 for winning!", known), 2088, "a digit in the name");
        check.same(vs_seeker_prize("red got $2068 for winning!", known), 0, "a wrong digit");
        check.same(vs_seeker_prize("red got $ for winning!", known), 0, "no number");
        check.same(vs_seeker_prize("clefairy gained 278 exp. points!", known), 0, "another text");
        check.same(vs_seeker_prize("", known), 0, "no text");

        check.same(vs_seeker_prize("red got $480 for winning!", any), 480, "any trainer");
        check.same(vs_seeker_prize("red got $9800 for winning!", any), 9800, "a LADY");
        check.same(vs_seeker_prize("red got $19600 for winning!", any), 19600, "a LADY, AMULET COIN");
        check.same(vs_seeker_prize("red got $19600000000000 for winning!", any), 0, "too long");
        check.same(vs_seeker_prize("red got $481 for winning!", any), 0, "not 4 times something");

        check.same(vs_seeker_level("venusaur grew to lv. 45!"), 45, "a level");
        check.same(vs_seeker_level("venusaur grew to lv.100!"), 100, "level 100");
        check.same(vs_seeker_level("venusaur grew to lv. 450!"), -1, "no such level");
        check.same(vs_seeker_level("venusaur grew to lv."), -1, "a level not read");
        check.same(vs_seeker_level("venusaur gained 45 exp. points!"), -1, "no level");

        check(vs_seeker_worn_out(0.2, false), "20% HP is worn out");
        check(vs_seeker_worn_out(0.9, true), "few attacks left is worn out");
        check(!vs_seeker_worn_out(0.5, false), "50% HP is not worn out");
        check(!vs_seeker_worn_out(-1, false), "no HP bar seen is not worn out");

        const std::string dry = "story_rematch(): No battle in the first 3 rounds, and nothing won on this trip yet";
        check(vs_seeker_try_again(dry, 0) && vs_seeker_try_again(dry, 1), "bad luck: again");
        check(!vs_seeker_try_again(dry, 2), "bad luck: not a third time");
        check(!vs_seeker_try_again("story_rematch(): The VS SEEKER found no trainer in reach", 0), "nobody there: not again");
        check(!vs_seeker_try_again("The party fainted", 0), "a loss: not again");
        return check.result();
    }
};


class Test_VsSeekerTally : public UnitTest{
public:
    Test_VsSeekerTally()
        : UnitTest("PokemonFRLG::VsSeeker - what is counted")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        story_set_language(Language::English);
        Checks check;
        const std::vector<int>& known = vs_seeker_route13_prizes();
        const std::string sheila = "red got $2088 for winning!";
        const std::string lola = "red got $1944 for winning!";

        VsSeekerGoals goals;
        goals.battles = 5;
        goals.money = 8000;
        goals.level = 40;
        VsSeekerTally tally(goals, 1944);
        check(tally.wanted(12) == 5 && tally.wanted(3) == 3 && tally.wanted(0) == 1, "battles for a trip");
        tally.battle({"venusaur used cut!", sheila}, known);
        tally.battle({lola}, known);
        tally.battle({"venusaur gained 100 exp. points!"}, known);
        check(tally.wins() == 3 && tally.money() == 2088 + 1944 + 1944 && tally.unread() == 1, "three battles");
        check(tally.wanted(12) == 2 && !tally.enough(), "two battles to go");

        //  A loss: said by the texts, or only by what follows.
        tally.battle({"red is out of usable pokemon!", "red whited out!"}, known);
        check(tally.wins() == 3, "a loss is no win");
        tally.lost(false);
        check(tally.wins() == 3 && tally.losses() == 1 && tally.unread() == 1, "a loss that was read");
        tally.battle({"clefairy used double slap!"}, known);
        tally.lost(false);
        check(tally.wins() == 3 && tally.money() == 2088 + 1944 + 1944 && tally.losses() == 2 && tally.unread() == 1,
            "a loss that was not read");
        tally.battle({lola}, known);
        tally.lost(true);
        check(tally.wins() == 4 && tally.losses() == 3, "a loss to a wild Pokemon");
        tally.lost(false);
        tally.lost(false);
        check(tally.wins() == 3, "one battle is taken off once");

        //  The level: the text ends a trip, the summary decides.
        tally.read_level(38);
        tally.look_for_level({"venusaur grew to lv. 39!"});
        check(!tally.enough(), "level 39 is not 40");
        tally.look_for_level({"pidgey grew to lv. 40!"});
        check(tally.enough() && tally.goal() == VsSeekerEnd::NONE, "somebody has level 40");
        tally.read_level(39);
        check(!tally.enough(), "it was another Pokemon");
        tally.read_level(-1);
        check(tally.level() == 39 && tally.first_level() == 38, "a level that is not read");
        tally.read_level(40);
        check(tally.goal() == VsSeekerEnd::LEVEL, "the level is reached");

        VsSeekerGoals money;
        money.money = 4000;
        VsSeekerTally rich(money, 0);
        rich.battle({"nothing to read"}, {});
        check(rich.money() == 0 && rich.unread() == 1, "no amount known yet");
        rich.battle({sheila}, {});
        check(rich.goal() == VsSeekerEnd::NONE, "2088 is not 4000");
        rich.battle({"nothing to read"}, {});
        check(rich.goal() == VsSeekerEnd::MONEY, "the money is reached, by the last amount");
        check(rich.summary() == "3 battles won, 4176 prize money (2 of the amounts not read, counted low)",
            "the summary: " + rich.summary());

        const VsSeekerTally endless(VsSeekerGoals(), 0);
        check(endless.goal() == VsSeekerEnd::NONE && endless.wanted(12) == 12, "no goal");
        return check.result();
    }
};


//  A pretend game. It checks that the session does things in the right order.
class PretendGame : public VsSeekerIO{
public:
    struct Rules{
        bool nurse = true;
        bool seeker = true;
        bool level_reads = true;
        int level = 40;
        //  Battles until the team is worn out.
        int stamina = 9;
        //  Trips until something happens. 0: never.
        int seeker_gone = 0;
        int nobody_from = 0;
        int lost_at = 0;
        bool lost_on_the_way = false;
        int button_at = 0;
        int level_up_every = 3;
    };

    PretendGame(const Rules& rules, VsSeekerTally& tally)
        : m_rules(rules)
        , m_tally(tally)
    {}

    virtual void begin() override{
        need(!m_begun, "two starts");
        m_begun = true;
    }
    virtual bool has_vs_seeker() override{
        need_free();
        return m_rules.seeker;
    }
    virtual int read_level() override{
        need_free();
        return m_rules.level_reads ? m_rules.level : -1;
    }
    virtual void go_to_trainers() override{
        need_free();
        need(m_rules.nurse && !m_at_trainers, "to the trainers from there");
        trips++;
        m_at_trainers = true;
        if (m_rules.lost_on_the_way && trips == m_rules.lost_at){
            lose(true);
        }
    }
    virtual VsSeekerVisit battles(int wanted) override{
        need_free();
        need(m_at_trainers || !m_rules.nurse, "battles without the trainers");
        need(wanted >= 1, "no battle asked for");
        need(!m_worn_out, "battles with a worn out team");
        if (!m_rules.nurse){
            trips++;
        }
        if (trips == m_rules.seeker_gone){
            return VsSeekerVisit::NO_VS_SEEKER;
        }
        if (m_rules.nobody_from > 0 && trips >= m_rules.nobody_from){
            return VsSeekerVisit::NO_BATTLES;
        }
        for (int won = 0; won < wanted;){
            if (!m_rules.lost_on_the_way && trips == m_rules.lost_at && won == 1){
                m_tally.battle({"red is out of usable pokemon!"}, vs_seeker_route13_prizes());
                lose(false);
            }
            won++;
            fought++;
            std::vector<std::string> texts;
            if (fought % m_rules.level_up_every == 0){
                m_rules.level++;
                texts.push_back("venusaur grew to lv. " + std::to_string(m_rules.level) + "!");
            }
            texts.push_back("red got $1944 for winning!");
            m_tally.battle(texts, vs_seeker_route13_prizes());
            m_tally.look_for_level(texts);
            m_worn_out = --m_left <= 0;
            if (m_worn_out){
                return VsSeekerVisit::WORN_OUT;
            }
            if (m_tally.enough() || stop_wanted()){
                break;
            }
        }
        return VsSeekerVisit::DONE;
    }
    virtual void go_to_nurse() override{
        need_free();
        need(m_rules.nurse && m_at_trainers, "to the nurse from there");
        m_at_trainers = false;
        m_worn_out = false;
        m_left = m_rules.stamina;
    }
    virtual void trip_done() override{
        done++;
    }
    virtual bool stop_wanted() override{
        return m_rules.button_at > 0 && fought >= m_rules.button_at;
    }

    bool at_trainers() const{ return m_at_trainers; }

    int trips = 0;
    int done = 0;
    int fought = 0;

private:
    static void need(bool good, const std::string& what){
        if (!good){
            throw std::runtime_error(what);
        }
    }
    void need_free() const{
        need(m_begun, "something before the start");
        need(!m_lost, "something after a loss");
    }
    [[noreturn]] void lose(bool wild){
        m_lost = true;
        throw VsSeekerLost{wild};
    }

private:
    Rules m_rules;
    VsSeekerTally& m_tally;
    int m_left = m_rules.stamina;
    bool m_begun = false;
    bool m_at_trainers = false;
    bool m_worn_out = false;
    bool m_lost = false;
};


class Test_VsSeekerSession : public UnitTest{
public:
    Test_VsSeekerSession()
        : UnitTest("PokemonFRLG::VsSeeker - the session")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        story_set_language(Language::English);
        Checks check;
        using Rules = PretendGame::Rules;
        struct Played{
            VsSeekerEnd end;
            uint64_t wins;
            uint64_t money;
            uint64_t losses;
            int trips;
            int level;
        };
        const auto play = [&](const Rules& rules, const VsSeekerGoals& goals){
            VsSeekerTally tally(goals, 1944);
            PretendGame game(rules, tally);
            const VsSeekerEnd end = run_vs_seeker_session(game, tally, goals, rules.nurse);
            check(end == VsSeekerEnd::LOST || !game.at_trainers(), "it ends at the nurse");
            check(end != VsSeekerEnd::NONE && std::string(vs_seeker_end_text(end)) != "", "an end with a text");
            return Played{end, tally.wins(), tally.money(), tally.losses(), game.trips, tally.level()};
        };
        const auto is = [&](VsSeekerEnd end, VsSeekerEnd should, const std::string& what){
            check(end == should, what + ": \"" + vs_seeker_end_text(end) + "\"");
        };

        VsSeekerGoals battles;
        battles.battles = 20;
        Played p = play(Rules(), battles);
        is(p.end, VsSeekerEnd::BATTLES, "20 battles");
        check(p.wins == 20 && p.trips == 3, "20 battles in trips of 9 (worn out)");

        Rules strong;
        strong.stamina = 1000;
        p = play(strong, battles);
        check(p.wins == 20 && p.trips == 2, "20 battles in trips of 12");

        VsSeekerGoals money;
        money.money = 10000;
        p = play(strong, money);
        is(p.end, VsSeekerEnd::MONEY, "10000 money");
        check(p.wins == 6 && p.money == 6 * 1944 && p.trips == 1, "10000 money in 6 battles");

        VsSeekerGoals level;
        level.level = 45;
        p = play(strong, level);
        is(p.end, VsSeekerEnd::LEVEL, "level 45");
        check(p.level == 45 && p.wins == 15, "level 45 in 15 battles");
        Rules high;
        high.level = 60;
        p = play(high, level);
        is(p.end, VsSeekerEnd::LEVEL, "level 60 already");
        check(p.trips == 0, "level 60 already: no trip");

        Rules blind;
        blind.level_reads = false;
        is(play(blind, level).end, VsSeekerEnd::LEVEL_NOT_READ, "no level");
        is(play(blind, battles).end, VsSeekerEnd::BATTLES, "no level, and none needed");

        Rules none;
        none.seeker = false;
        p = play(none, battles);
        is(p.end, VsSeekerEnd::NO_VS_SEEKER, "no VS SEEKER");
        check(p.trips == 0, "no VS SEEKER: no trip");
        Rules gone;
        gone.seeker_gone = 2;
        is(play(gone, battles).end, VsSeekerEnd::NO_VS_SEEKER, "no VS SEEKER on the second trip");

        Rules button;
        button.button_at = 4;
        p = play(button, battles);
        is(p.end, VsSeekerEnd::BUTTON, "the button");
        check(p.wins == 4 && p.trips == 1, "the button: after that battle");

        Rules nobody;
        nobody.nobody_from = 2;
        p = play(nobody, battles);
        is(p.end, VsSeekerEnd::NO_BATTLES, "nobody battles");
        check(p.trips == 3, "nobody battles: two trips");

        Rules lost;
        lost.lost_at = 2;
        p = play(lost, battles);
        is(p.end, VsSeekerEnd::LOST, "a loss");
        check(p.wins == 10 && p.losses == 1, "a loss after 10 battles");
        lost.lost_on_the_way = true;
        p = play(lost, battles);
        is(p.end, VsSeekerEnd::LOST, "a loss on the way");
        check(p.wins == 9 && p.losses == 1, "a loss on the way: the battles before it stay");

        //  Beside a trainer.
        Rules here;
        here.nurse = false;
        p = play(here, battles);
        is(p.end, VsSeekerEnd::WORN_OUT, "worn out without a nurse");
        check(p.wins == 9, "worn out without a nurse: 9 battles");
        here.stamina = 1000;
        p = play(here, battles);
        is(p.end, VsSeekerEnd::BATTLES, "20 battles without a nurse");
        check(p.wins == 20 && p.trips == 4, "20 battles without a nurse, 5 at a time");
        here.nobody_from = 1;
        is(play(here, battles).end, VsSeekerEnd::NO_BATTLES, "nobody without a nurse");

        //  Anything together: it ends, for a reason, and in order (PretendGame
        //  throws otherwise).
        std::mt19937 random(13);
        const auto roll = [&](int from, int to){
            return from + (int)(random() % (uint32_t)(to - from + 1));
        };
        for (int c = 0; c < 20000; c++){
            Rules rules;
            rules.nurse = roll(0, 1) == 0;
            rules.seeker = roll(0, 20) != 0;
            rules.level_reads = roll(0, 5) != 0;
            rules.level = roll(5, 60);
            rules.stamina = roll(1, 30);
            rules.seeker_gone = std::max(0, roll(-20, 10));
            rules.nobody_from = std::max(0, roll(-20, 10));
            rules.lost_at = std::max(0, roll(-20, 10));
            rules.lost_on_the_way = roll(0, 1) == 0;
            rules.button_at = std::max(0, roll(-30, 30));
            rules.level_up_every = roll(1, 9);
            VsSeekerGoals goals;
            goals.battles = (uint64_t)roll(1, 100);
            goals.money = (uint64_t)(roll(0, 1) * roll(1, 200000));
            goals.level = roll(0, 1) * roll(2, 100);
            goals.battles_per_trip = roll(2, 50);
            p = play(rules, goals);
            check(p.wins <= goals.battles, "not more battles than asked for");
            check(p.end != VsSeekerEnd::BATTLES || p.wins == goals.battles, "as many battles as asked for");
            check(p.end != VsSeekerEnd::MONEY || p.money - 1944 < goals.money, "no battle after the money");
            check(p.end != VsSeekerEnd::LEVEL || p.level >= goals.level, "the level");
        }
        return check.result();
    }
};


bool screen_at(AutoStoryScroll::Screen& screen, const StoryTile& tile){
    int16_t cells[AutoStoryPlace::CELLS_X * AutoStoryPlace::CELLS_Y];
    if (!AutoStoryPlace::view_from(cells, tile.map, tile.x, tile.y)){
        return false;
    }
    for (int y = 0; y < AutoStoryScroll::SCREEN_HEIGHT; y++){
        for (int x = 0; x < AutoStoryScroll::SCREEN_WIDTH; x++){
            const int16_t cell = cells[
                y / AutoStoryPlace::CELL_PIXELS * AutoStoryPlace::CELLS_X + x / AutoStoryPlace::CELL_PIXELS
            ];
            screen.pixels[y * AutoStoryScroll::SCREEN_WIDTH + x] = cell < 0 ? 0 : (uint8_t)cell;
        }
    }
    return true;
}

class Test_VsSeekerRoutes : public UnitTest{
public:
    Test_VsSeekerRoutes()
        : UnitTest("PokemonFRLG::VsSeeker - the walks")
    {}
    virtual UnitTestResult run(Logger& logger, CancellableScope&) const override{
        Checks check;
        const StoryScript& script = autostory_routes();
        VsSeekerRound round;
        if (!vs_seeker_route13(script, round)){
            return "The Auto Story has no round to Route 13.";
        }
        const auto starts = [&](const StoryStep* step, const std::string& where){
            const std::string start = script.leg_start(script.leg(step->leg));
            check(start == where, "a walk starts at " + start + ", not at " + where);
        };
        const auto steps_of = [&](const StoryScript& from, const StoryLeg& leg){
            int steps = 0;
            for (uint16_t r = 0; r < leg.run_count; r++){
                steps += from.leg_runs(leg)[r].count;
            }
            return steps;
        };

        check(round.there.size() >= 2 && round.heal != nullptr, "walks there, and the nurse");
        if (round.there.size() < 2){
            return check.result();
        }
        //  The round starts and ends in front of the nurse.
        const std::string nurse = "Fuchsia City Pokemon Center 1F (7, 4)";
        starts(round.there[0], nurse);
        starts(round.there[1], "Fuchsia City (25, 32)");
        check(round.back.back()->type == StepType::WALK, "the way back ends with a walk");
        const StoryTile home = story_leg_end_tile(script, script.leg(round.back.back()->leg));
        check(home.words() == nurse, "the way back ends at " + home.words());

        //  The rematch: at Sheila's side, back there after the walk, 100 steps.
        const std::vector<int32_t> walk = script.leg_list(round.rematch->legs_a);
        check(!walk.empty() && round.rematch->p4 == 1, "a walk for the VS SEEKER");
        if (walk.empty()){
            return check.result();
        }
        const StoryTile side = story_leg_start_tile(script, script.leg(walk.front()));
        check(side.words() == "Route 13 (42, 8)", "the side of the trainer: " + side.words());
        StoryTile at_end = side;
        int charge = 0;
        for (int32_t leg : walk){
            check(story_leg_start_tile(script, script.leg(leg)).words() == at_end.words(), "the walk goes on where it is");
            at_end = story_leg_end_tile(script, script.leg(leg));
            charge += steps_of(script, script.leg(leg));
        }
        check(at_end.words() == side.words(), "the walk ends where it starts");
        check(charge >= 100, "100 steps");
        const StoryTile arrived = story_leg_end_tile(script, script.leg(round.there.back()->leg));
        //  (Counted from the corner of Route 15, where that walk starts: Route 13
        //  lies 96 tiles to the right of it and 40 up.)
        check(
            arrived.map == "Route 15" && arrived.x - 96 == side.x && arrived.y + 40 == side.y,
            "the way there ends at " + arrived.words()
        );
        check(
            (int)round.rematch->p2 == 2088 && (int)round.rematch->p3 == 1944,
            "what the two pay"
        );

        //  In front of another Pokemon Center it does not go on.
        AutoStoryScroll::Screen screen;
        const StoryTile door = story_leg_start_tile(script, script.leg(round.there[1]->leg));
        check(screen_at(screen, door), "Fuchsia City on the video");
        AutoStoryPlace::Place place = AutoStoryPlace::find_place(screen, door.map, door.x, door.y);
        check(place.clear && place.x == 0 && place.y == 0, "Fuchsia City: " + place.summary());
        check(screen_at(screen, side), "Route 13 on the video");
        place = AutoStoryPlace::find_place(screen, side.map, side.x, side.y);
        check(place.clear && place.x == 0 && place.y == 0, "Route 13: " + place.summary());
        std::set<std::string> others;
        for (size_t s = 0; s + 1 < script.step_count; s++){
            const StoryLeg* out = story_step_leg(script, script.steps[s]);
            const StoryLeg* next = story_step_leg(script, script.steps[s + 1]);
            if (out == nullptr || next == nullptr){
                continue;
            }
            const StoryTile from = story_leg_start_tile(script, *out);
            const StoryTile to = story_leg_start_tile(script, *next);
            if (from.map.find("Pokemon Center 1F") == std::string::npos || to.map.find("Pokemon Center") != std::string::npos ||
                to.map == door.map || !others.insert(to.words()).second || !screen_at(screen, to)
            ){
                continue;
            }
            place = AutoStoryPlace::find_place(screen, door.map, door.x, door.y);
            check(!(place.clear && place.x == 0 && place.y == 0), to.words() + " is taken for Fuchsia City: " + place.summary());
        }
        logger.log("Looked at " + std::to_string(others.size()) + " other places outside a Pokemon Center.");
        check(others.size() >= 5, "only " + std::to_string(others.size()) + " other Pokemon Centers");

        //  The line beside a trainer.
        const DpadPosition ways[] = {DPAD_UP, DPAD_DOWN, DPAD_LEFT, DPAD_RIGHT};
        for (DpadPosition trainer : ways){
            check(!VsSeekerLine::possible(trainer, trainer), "not into the trainer");
            check(!VsSeekerLine::possible(DPAD_NONE, trainer) && !VsSeekerLine::possible(trainer, DPAD_NONE), "a direction");
            for (DpadPosition way : ways){
                if (!VsSeekerLine::possible(trainer, way)){
                    continue;
                }
                for (int length = 2; length <= 12; length++){
                    const VsSeekerLine line(trainer, way, length);
                    const std::vector<int32_t> legs = line.script().leg_list(line.rematch().legs_a);
                    check(legs == std::vector<int32_t>{0}, "the line has one walk");
                    check(line.script().leg_list(line.rematch().legs_b).empty(), "and one trainer");
                    const StoryLeg& leg = line.script().leg(0);
                    check(
                        leg.end == LegEnd::INTERACT && leg.face == trainer && line.rematch().p4 == 1 &&
                        line.rematch().type == StepType::REMATCH,
                        "it ends facing the trainer"
                    );
                    check(line.steps() >= 100 && line.steps() < 130, "steps of the line: " + std::to_string(line.steps()));
                    check(line.steps() == steps_of(line.script(), leg), "all of its steps");
                    int at = 0;
                    for (uint16_t r = 0; r < leg.run_count; r++){
                        const StoryRun& run = line.script().leg_runs(leg)[r];
                        check(run.kind == RunKind::CHECKED, "it looks for wild Pokemon");
                        check(run.direction != trainer || way != trainer, "never into the trainer");
                        at += run.direction == way ? run.count : -(int)run.count;
                        check(at >= 0 && at < length, "it stays on the line");
                    }
                    check.same(at, 0, "where the line ends");
                }
            }
        }
        return check.result();
    }
};


}   //  namespace


void add_tests_VsSeekerTrainer(UnitTestDatabase& database){
    database.add<Test_VsSeekerTexts>();
    database.add<Test_VsSeekerTally>();
    database.add<Test_VsSeekerSession>();
    database.add<Test_VsSeekerRoutes>();
}


}
}
}
