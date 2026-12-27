/*  LGPE Hidden Item RNG - Tests
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  A made-up game with the real rules, played the way the program plays it.
 *
 */

#include <string>
#include <vector>
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "PokemonLGPE_HiddenItemRNG.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonLGPE{

namespace{


class Checks{
public:
    void operator()(bool ok, const std::string& what){
        if (!ok){
            m_failures += what + "\n";
        }
    }
    UnitTestResult result() const{
        return m_failures.empty() ? UnitTestResult(true) : UnitTestResult(m_failures);
    }
private:
    std::string m_failures;
};

bool same(const Xoroshiro128PlusState& a, const Xoroshiro128PlusState& b){
    return a.s0 == b.s0 && a.s1 == b.s1;
}
void use(Xoroshiro128Plus& rng, uint64_t numbers){
    for (uint64_t c = 0; c < numbers; c++){
        rng.next();
    }
}


class Test_HiddenItemRNG_Numbers : public UnitTest{
public:
    Test_HiddenItemRNG_Numbers()
        : UnitTest("NintendoSwitch::PokemonLGPE::HiddenItemRNG - the numbers of the game")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;

        //  Of the 301 numbers.
        size_t poke = 0, great = 0, ultra = 0, master = 0, ten = 0;
        for (uint64_t roll = 0; roll < ITEM_ROLLS; roll++){
            const std::string item = item_of_roll(roll);
            poke += item == "Poke Ball";
            great += item == "Great Ball";
            ultra += item == "Ultra Ball";
            master += item == "Master Ball";
            ten += item == "10 Ultra Balls";
        }
        check(
            poke == 50 && great == 100 && ultra == 125 && master == 1 && ten == 25,
            "the chances of the items"
        );
        check(std::string(item_of_roll(MASTER_BALL_ROLL)) == "Master Ball", "the number of the Master Ball");

        //  A text uses two numbers, and one more for each second try.
        Xoroshiro128Plus rng(0x0123456789abcdef, RNG_FIXED_HALF);
        size_t peaceful = 0;
        uint64_t used = 0;
        for (size_t c = 0; c < 20000; c++){
            Xoroshiro128Plus before = rng;
            peaceful += next_sleep_text(rng);
            used += before.advances_to_state(rng.get_state()).second;
        }
        check(peaceful > 9700 && peaceful < 10300, "half of the texts: " + std::to_string(peaceful));
        //  7 of 121 more.
        check(used > 40900 && used < 41400, "the numbers of 20000 texts: " + std::to_string(used));

        //  Once in 510 numbers: a number of nine bits, again from 301 on.
        size_t found = 0;
        for (uint64_t at = 0; at < 1000000;){
            const uint64_t next = next_master_ball(rng, 2, 100000);
            check(
                next < 100000 && item_after([&]{ Xoroshiro128Plus there = rng; use(there, next); return there; }(), 2)
                    == std::string("Master Ball"),
                "the next Master Ball is one"
            );
            use(rng, next + 1);
            at += next + 1;
            found++;
        }
        check(found > 1800 && found < 3600, "the Master Balls in a million numbers: " + std::to_string(found));

        //  As text and back.
        const Xoroshiro128PlusState state(0x0123456789abcdef, RNG_FIXED_HALF);
        Xoroshiro128PlusState back(1, 1);
        check(state_to_text(state) == "0123456789abcdef-82a2b175229d6a5b", "a state as text: " + state_to_text(state));
        check(state_from_text(" 0123456789ABCDEF 82a2b175229d6a5b", back) && same(state, back), "and back");
        check(!state_from_text("", back), "nothing is no state");
        check(!state_from_text("0123456789abcdef-82a2b175229d6a5", back), "one digit short");
        check(!state_from_text("0123456789abcdef-82a2b175229d6a5b0", back), "one digit more");
        check(!state_from_text("0123456789abcdeg-82a2b175229d6a5b", back), "not a digit");
        check(!state_from_text("0000000000000000-0000000000000000", back), "zeros are no state");
        return check.result();
    }
};


class Test_HiddenItemRNG_FindState : public UnitTest{
public:
    Test_HiddenItemRNG_FindState()
        : UnitTest("NintendoSwitch::PokemonLGPE::HiddenItemRNG - the state from the texts")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        size_t found = 0;
        const size_t GAMES = 12;
        for (uint64_t game = 0; game < GAMES; game++){
            //  (Each start of the game has a number of its own.)
            Xoroshiro128Plus rng(Xoroshiro128Plus(game + 1, 0x9e3779b97f4a7c15).next() * 0xd1342543de82ef95, RNG_FIXED_HALF);
            TextSearchOptions options;
            options.max_start = 2;
            options.max_steps = 600000;
            use(rng, game % 3);
            std::vector<bool> texts;
            for (size_t c = 0; c < MIN_TEXTS; c++){
                texts.emplace_back(next_sleep_text(rng));
            }
            const TextSearchResult result = find_state(texts, options);
            for (const Xoroshiro128PlusState& state : result.after){
                check(same(state, rng.get_state()), "a wrong state in game " + std::to_string(game));
            }
            found += !result.after.empty();

            //  The two texts the wrong way around: nothing is found.
            if (game < 2){
                texts.flip();
                check(find_state(texts, options).after.empty(), "the wrong way around, game " + std::to_string(game));
            }
        }
        //  (The others need more texts or another start of the game.)
        check(found >= GAMES / 2, "found " + std::to_string(found) + " of " + std::to_string(GAMES));

        check(find_state(std::vector<bool>(20, true), TextSearchOptions()).after.empty(), "too few texts");
        TextSearchOptions stopped;
        stopped.stop = []{ return true; };
        stopped.max_steps = uint64_t(1) << 40;
        std::vector<bool> nonsense;
        for (size_t c = 0; c < 72; c++){
            nonsense.emplace_back((c * c / 3) % 2 == 0);
        }
        check(find_state(nonsense, stopped).steps < 5000000, "it stops when it is asked to");
        return check.result();
    }
};


class Test_HiddenItemRNG_Hunt : public UnitTest{
public:
    Test_HiddenItemRNG_Hunt()
        : UnitTest("NintendoSwitch::PokemonLGPE::HiddenItemRNG - until the Master Ball")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        Checks check;
        uint64_t texts = 0;
        uint64_t days = 0;
        const uint64_t GAMES = 40;
        for (uint64_t game = 0; game < GAMES; game++){
            const std::string name = "game " + std::to_string(game) + ": ";
            Xoroshiro128Plus rng(0xabcdef0123456789 * (game + 1), RNG_FIXED_HALF);
            const Xoroshiro128PlusState known = rng.get_state();
            //  The way to the cave.
            use(rng, 1000 + game * 1237);

            HiddenItemOptions options;
            options.skip_days = game % 4 != 3;
            HiddenItemHunt hunt(options, known, game % 5 == 4 ? 500 : 100000);
            HiddenItemHunt::Action action = hunt.next();
            size_t steps = 0;
            for (; action != HiddenItemHunt::Action::PICK_UP && steps < 5000; action = hunt.next(), steps++){
                switch (action){
                case HiddenItemHunt::Action::READ:{
                    bool text = next_sleep_text(rng);
                    texts++;
                    //  One text is read the wrong way, in some games.
                    if (steps == 60 && game % 7 == 0){
                        text = !text;
                    }
                    hunt.read(text);
                    break;
                }
                case HiddenItemHunt::Action::SKIP_DAYS:
                    check(hunt.days() >= 1 && hunt.days() <= options.max_days, name + "some days");
                    days += hunt.days();
                    for (uint32_t c = 0; c < hunt.days(); c++){
                        use(rng, 129 + (steps + c) % 6);
                    }
                    hunt.skipped_days(hunt.days());
                    break;
                case HiddenItemHunt::Action::LOST:
                    if (!hunt.look_again(true)){
                        check(false, name + "it does not find the place");
                        return check.result();
                    }
                    break;
                case HiddenItemHunt::Action::PICK_UP:
                    break;
                }
            }
            check(action == HiddenItemHunt::Action::PICK_UP, name + "it comes to the item");
            check(hunt.sure() && same(hunt.state(), rng.get_state()), name + "it knows the state");
            //  Closing the menus.
            use(rng, options.lead);
            check(rng.nextInt(ITEM_ROLLS) == MASTER_BALL_ROLL, name + "it is a Master Ball");
        }
        //  Setting the date is what keeps it short.
        check(texts < GAMES * 300 && days > GAMES / 2, std::to_string(texts) + " texts, " + std::to_string(days) + " days");

        //  Without a place: looked for in a wider range, and then no more.
        HiddenItemHunt lost(HiddenItemOptions(), Xoroshiro128PlusState(1, 2), 1000);
        size_t rounds = 0;
        uint64_t noise = 88172645463325252ull;
        for (; rounds < 20; rounds++){
            while (lost.next() == HiddenItemHunt::Action::READ){
                noise ^= noise << 13;
                noise ^= noise >> 7;
                noise ^= noise << 17;
                lost.read((noise & 1) != 0);
            }
            if (lost.next() != HiddenItemHunt::Action::LOST || !lost.look_again(true)){
                break;
            }
        }
        check(rounds >= 4 && rounds <= 8, "it gives up: " + std::to_string(rounds));

        //  Texts that could not be read only used a few numbers.
        HiddenItemHunt unread(HiddenItemOptions(), Xoroshiro128PlusState(1, 2), 1000000);
        for (int c = 0; c < 10; c++){
            unread.read(true);
            check(unread.look_again(false), "it looks again");
        }
        check(unread.range() < 1002000, "not much further: " + std::to_string(unread.range()));

        //  Days that do not count: a Master Ball that is far away is read to.
        HiddenItemOptions no_walk;
        no_walk.max_walk = 0;
        HiddenItemHunt reading(no_walk, Xoroshiro128PlusState(1, 2), 0);
        check(reading.next() == HiddenItemHunt::Action::SKIP_DAYS, "it is some numbers away");
        reading.stop_skipping();
        check(reading.next() == HiddenItemHunt::Action::READ, "no days any more");
        return check.result();
    }
};


class Test_HiddenItemRNG_Texts : public UnitTest{
public:
    Test_HiddenItemRNG_Texts()
        : UnitTest("NintendoSwitch::PokemonLGPE::HiddenItemRNG - the two texts")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        using Kind = SleepTextSorter::Kind;
        Checks check;
        //  (Made up in the way of the game: its own words are only known from
        //  the notes of players.)
        const std::string PEACEFUL = "Pikachu is sleeping peacefully...";
        const std::string DEEP = "Pikachu is in a deep sleep...";
        {
            SleepTextSorter sorter;
            check(sorter.add("") == Kind::NONE, "nothing");
            check(sorter.add("Zz") == Kind::NONE, "the letters above a sleeping partner");
            check(sorter.add(DEEP) == Kind::FIRST, "the first text");
            check(sorter.add("Pikachu is in a deep s1eep..") == Kind::FIRST, "the first one again, read a bit differently");
            check(!sorter.both_seen(), "only one of them yet");
            check(sorter.add(PEACEFUL) == Kind::SECOND, "the second text");
            check(sorter.both_seen(), "both of them");
            check(sorter.add("Pikachu is sleeping peacefu11y") == Kind::SECOND, "the second one again");
            check(sorter.add(DEEP) == Kind::FIRST, "the first one again");
            check(sorter.add("Where would you like to go?") == Kind::OTHER, "something else");
            check(sorter.first_is_peaceful() == 0, "the second one is the peaceful one");
        }
        {
            //  Pikachu wa gussuri nemutte iru / bakusui shite iru.
            SleepTextSorter sorter;
            sorter.add("\xE3\x83\x94\xE3\x82\xAB\xE3\x83\x81\xE3\x83\xA5\xE3\x82\xA6\xE3\x81\xAF\x20\xE3\x81\x90\xE3\x81\xA3\xE3\x81\x99\xE3\x82\x8A\x20\xE7\x9C\xA0\xE3\x81\xA3\xE3\x81\xA6\xE3\x81\x84\xE3\x82\x8B");
            check(sorter.first_is_peaceful() == 1, "Japanese: the first one is the peaceful one");
            check(sorter.add(
                "\xE3\x83\x94\xE3\x82\xAB\xE3\x83\x81\xE3\x83\xA5\xE3\x82\xA6\xE3\x81\xAF\x20\xE7\x88\x86\xE7\x9D\xA1\x20\xE3\x81\x97\xE3\x81\xA6\xE3\x81\x84\xE3\x82\x8B"
            ) == Kind::SECOND, "Japanese: the other one");
            check(sorter.first_is_peaceful() == 1, "Japanese: still the first one");
        }
        {
            SleepTextSorter sorter;
            sorter.add("Pikachu dort paisiblement...");
            sorter.add("Pikachu dort profondement...");
            check(sorter.first_is_peaceful() == -1, "a language that is not known here");
        }
        check(text_likeness("Pikachu", "pikachu !") > 0.99, "capitals and marks do not count");
        check(text_likeness(PEACEFUL, DEEP) < 0.7, "the two are not alike");
        return check.result();
    }
};


}


void add_tests_HiddenItemRNG(UnitTestDatabase& database){
    database.add<Test_HiddenItemRNG_Numbers>();
    database.add<Test_HiddenItemRNG_FindState>();
    database.add<Test_HiddenItemRNG_Hunt>();
    database.add<Test_HiddenItemRNG_Texts>();
}


}
}
}
