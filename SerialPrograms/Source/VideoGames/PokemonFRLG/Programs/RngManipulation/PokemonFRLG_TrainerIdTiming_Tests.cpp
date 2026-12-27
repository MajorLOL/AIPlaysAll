/*  Trainer ID Timing Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  The searches here run on a made-up game: it gives IDs the way the real one
 *  does (18,752 more for each frame on the naming screen, plus a part for the
 *  frames on which it opens and closes, plus a scatter), and some presses come
 *  a frame early or late. How large those parts are on a console is not known,
 *  so there are easy and hard ones.
 *
 */

#include <cmath>
#include <algorithm>
#include <string>
#include <vector>
#include "PokemonFRLG_TrainerIdTiming.h"
#include "PokemonFRLG_TrainerIdTiming_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonFRLG{


namespace{


//  Random numbers that are the same with every compiler.
class Dice{
public:
    Dice(uint32_t seed)
        : m_state(seed * 2654435761u + 1)
    {}
    //  0 to 1.
    double number(){
        m_state = m_state * 6364136223846793005ull + 1442695040888963407ull;
        return (double)(m_state >> 40) / (double)(1 << 24);
    }
    int below(int limit){
        return std::min((int)(number() * limit), limit - 1);
    }
    //  A bell around 0 with a standard deviation of 1.
    double bell(){
        double sum = -6;
        for (int c = 0; c < 12; c++){
            sum += number();
        }
        return sum;
    }

private:
    uint64_t m_state;
};

struct GameModel{
    std::string name;
    double difference;          //  Between the frames of opening and closing, in ticks.
    double noise;               //  Between two tries at the same frames.
    double late;                //  The part of the tries with a press a frame off.
    bool same_music;            //  The music is at the same point in each try.
    int most_tries;             //  To find an ID, on average.
};

class MadeUpGame{
public:
    MadeUpGame(const GameModel& model, uint32_t seed)
        : m_model(model)
        , m_dice(seed)
        , m_base(m_dice.below(65536))
        , m_slow_frame(m_dice.below(8))
    {
        for (int c = 0; c < TrainerIdTiming::OPENINGS + 2; c++){
            m_opening.emplace_back(m_dice.bell() * model.difference);
        }
        for (int c = 0; c < TrainerIdTiming::OPENINGS + TrainerIdTiming::WAITS + 4; c++){
            //  One frame in 8 the game draws the arrow as well.
            m_closing.emplace_back(m_dice.bell() * model.difference + (c % 8 == m_slow_frame ? 1700 : 0));
        }
        for (int c = 0; c < 15; c++){
            m_music.emplace_back(m_dice.bell() * (c < 9 ? 8 : 200));
        }
    }

    uint16_t play(TrainerIdTiming::Moment moment){
        const double luck = m_dice.number() / m_model.late;
        if (luck < 0.25){
            moment.wait = std::max(moment.wait - 1, 0);
        }else if (luck < 0.5){
            moment.wait++;
        }else if (luck < 0.75){
            moment.opening++;
            moment.wait = std::max(moment.wait - 1, 0);
        }else if (luck < 1 && moment.opening > 0){
            moment.opening--;
            moment.wait++;
        }
        const int closing = moment.opening + moment.wait;
        const double rest = m_opening[moment.opening] + m_closing[closing]
            + m_music[m_model.same_music ? closing % 15 : m_dice.below(15)]
            + m_dice.bell() * m_model.noise;
        return (uint16_t)((m_base + (int64_t)TrainerIdTiming::TICKS_PER_FRAME * moment.wait + std::llround(rest)) & 0xffff);
    }

private:
    GameModel m_model;
    Dice m_dice;
    int m_base;
    int m_slow_frame;
    std::vector<double> m_opening;
    std::vector<double> m_closing;
    std::vector<double> m_music;
};


class Test_TrainerIdSearch : public UnitTest{
public:
    Test_TrainerIdSearch(GameModel model)
        : UnitTest("PokemonFRLG::TrainerIdTiming - search, " + model.name)
        , m_model(std::move(model))
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const int SEARCHES = 12;
        const int GIVE_UP = 1500;
        int total = 0;
        for (int c = 0; c < SEARCHES; c++){
            MadeUpGame game(m_model, (uint32_t)(c + 1));
            const uint16_t target = (uint16_t)(c * 5461);
            TrainerIdTiming timing({target}, 90);
            int tries = 0;
            while (tries < GIVE_UP){
                const TrainerIdTiming::Choice choice = timing.next();
                if (choice.moment.opening < 0 || choice.moment.opening >= TrainerIdTiming::OPENINGS ||
                    choice.moment.wait < 0 || choice.moment.wait >= TrainerIdTiming::WAITS ||
                    !(choice.chance > 0 && choice.chance <= 1)
                ){
                    return "A choice that makes no sense.";
                }
                const uint16_t tid = game.play(choice.moment);
                tries++;
                timing.add({choice.moment, tid});
                if (timing.is_target(tid)){
                    break;
                }
            }
            total += tries;
        }
        if (total > SEARCHES * m_model.most_tries){
            return std::to_string(total / SEARCHES) + " new games for one ID on average, more than " +
                std::to_string(m_model.most_tries) + ".";
        }
        return true;
    }

private:
    GameModel m_model;
};


//  Tries of an earlier run: told apart from those of another game, and worth
//  something for another ID.
class Test_TrainerIdLearned : public UnitTest{
public:
    Test_TrainerIdLearned()
        : UnitTest("PokemonFRLG::TrainerIdTiming - what was learned before")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const GameModel model{"", 60, 7, 0.2, false, 0};
        const int GAMES = 8;
        int same_forgotten = 0;
        int other_forgotten = 0;
        int first = 0;
        int second = 0;
        int third = 0;
        for (int c = 0; c < GAMES; c++){
            MadeUpGame game(model, (uint32_t)(100 + c));
            TrainerIdSearch before({(uint16_t)(1000 + 7000 * c)}, 90, {});
            if (search(before, game, first)){
                return "Something was forgotten, but nothing was learned before.";
            }
            const std::vector<TrainerIdTiming::Try> learned = before.timing().tries();

            TrainerIdSearch same({(uint16_t)(60000 - 7000 * c)}, 90, learned);
            same_forgotten += search(same, game, second) ? 1 : 0;

            MadeUpGame another(model, (uint32_t)(200 + c));
            TrainerIdSearch other({(uint16_t)(60000 - 7000 * c)}, 90, learned);
            const int tries = third;
            if (search(other, another, third)){
                other_forgotten++;
                if (other.timing().tries().size() != (size_t)(third - tries)){
                    return "The tries of the other game are still there.";
                }
            }
        }
        if (same_forgotten > 1){
            return "The same game was taken for another one in " + std::to_string(same_forgotten) + " of " + std::to_string(GAMES) + " searches.";
        }
        if (other_forgotten < GAMES - 2){
            return "Another game was noticed in only " + std::to_string(other_forgotten) + " of " + std::to_string(GAMES) + " searches.";
        }
        if (first > GAMES * 300 || second > GAMES * 300 || third > GAMES * 300){
            return "Searches took " + std::to_string(first / GAMES) + ", then " + std::to_string(second / GAMES) +
                ", and " + std::to_string(third / GAMES) + " tries in another game.";
        }
        return true;
    }

private:
    //  Adds the tries it took to "tries". True: what was learned before was
    //  forgotten.
    static bool search(TrainerIdSearch& search, MadeUpGame& game, int& tries){
        bool forgotten = false;
        for (int c = 0; c < 2000; c++){
            const TrainerIdTiming::Moment moment = search.next().moment;
            const uint16_t tid = game.play(moment);
            tries++;
            forgotten |= !search.add({moment, tid});
            if (search.timing().is_target(tid)){
                break;
            }
        }
        return forgotten;
    }
};


//  A search that is stopped and started again goes on as if it had not been:
//  also with what it knows of pairs that should have hit by now.
class Test_TrainerIdResumed : public UnitTest{
public:
    Test_TrainerIdResumed()
        : UnitTest("PokemonFRLG::TrainerIdTiming - a search that goes on later")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        MadeUpGame game(GameModel{"", 40, 2, 0.2, true, 0}, 32);
        const std::vector<uint16_t> targets{38219};
        TrainerIdTiming timing(targets, 90);
        for (int tries = 1; tries <= 400; tries++){
            const TrainerIdTiming::Moment moment = timing.next().moment;
            timing.add({moment, game.play(moment)});
            if (tries % 50 != 0){
                continue;
            }
            const TrainerIdSearch later(targets, 90, timing.tries());
            const TrainerIdTiming::Choice a = timing.next();
            const TrainerIdTiming::Choice b = TrainerIdTiming(later.timing()).next();
            if (a.moment.opening != b.moment.opening || a.moment.wait != b.moment.wait || std::abs(a.chance - b.chance) > a.chance * 1e-6){
                return "After " + std::to_string(tries) + " tries it goes on with another pair.";
            }
        }
        return true;
    }
};


class Test_TrainerIdText : public UnitTest{
public:
    Test_TrainerIdText()
        : UnitTest("PokemonFRLG::TrainerIdTiming - the IDs a person writes")
    {}

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            std::string text;
            size_t count;       //  0: not understood.
            uint16_t first;
            uint16_t last;
        };
        const Case CASES[] = {
            {"00000", 1, 0, 0},
            {"77777", 0, 0, 0},         //  Above 65535.
            {"65535", 1, 65535, 65535},
            {"65536", 0, 0, 0},
            {"12345, 00007;\n54321 12345", 3, 7, 54321},
            {"?7777", 6, 7777, 57777},
            {"123??", 100, 12300, 12399},
            {"6553?", 6, 65530, 65535},
            {"?????", 65536, 0, 65535},
            {"", 0, 0, 0},
            {" , ", 0, 0, 0},
            {"7777", 0, 0, 0},
            {"123456", 0, 0, 0},
            {"1234a", 0, 0, 0},
            {"12345-", 0, 0, 0},
            {"12345,99999", 0, 0, 0},
        };
        for (const Case& item : CASES){
            std::vector<uint16_t> ids;
            std::string error;
            const bool good = parse_trainer_ids(item.text, ids, error);
            if (good != (item.count > 0) || good != error.empty()){
                return "\"" + item.text + "\": " + (good ? "understood" : error);
            }
            if (good && (ids.size() != item.count || ids.front() != item.first || ids.back() != item.last)){
                return "\"" + item.text + "\": " + std::to_string(ids.size()) + " IDs";
            }
        }
        if (trainer_id_text(7) != "00007" || trainer_id_text(65535) != "65535"){
            return "trainer_id_text()";
        }
        if (trainer_id_distance(65535, 2) != 3 || trainer_id_distance(2, 65535) != 3 || trainer_id_distance(100, 32868) != 32768){
            return "trainer_id_distance()";
        }
        const TrainerIdTiming timing({10, 500, 65000}, 90);
        if (timing.closest_target(65500) != 10 || timing.closest_target(65200) != 65000 || timing.closest_target(400) != 500){
            return "closest_target()";
        }
        if (!timing.is_target(500) || timing.is_target(501)){
            return "is_target()";
        }
        return true;
    }
};


}   //  namespace


void add_tests_TrainerIdTiming(UnitTestDatabase& database){
    database.add<Test_TrainerIdText>();
    database.add<Test_TrainerIdSearch>(GameModel{"every try the same", 40, 2, 0.2, true, 250});
    database.add<Test_TrainerIdSearch>(GameModel{"nearly the same", 150, 7, 0.3, true, 300});
    database.add<Test_TrainerIdSearch>(GameModel{"the music elsewhere", 40, 7, 0.2, false, 300});
    database.add<Test_TrainerIdSearch>(GameModel{"large differences", 600, 7, 0.4, false, 900});
    database.add<Test_TrainerIdLearned>();
    database.add<Test_TrainerIdResumed>();
}


}
}
}
