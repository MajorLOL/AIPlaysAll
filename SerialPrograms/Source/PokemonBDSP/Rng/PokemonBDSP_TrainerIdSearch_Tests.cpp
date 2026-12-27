/*  BDSP Trainer ID Search Tests
 *
 *  From: AIPlaysAll
 *
 *  The intro is played by a small game of its own here, with its own RNG. It is not a console.
 *
 */

#include <stddef.h>
#include <stdint.h>
#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <string>
#include <vector>
#include "Common/Cpp/Color.h"
#include "Common/Cpp/TestRunners/UnitTest.h"
#include "Common/Cpp/TestRunners/UnitTestDatabase.h"
#include "CommonFramework/ImageTypes/ImageRGB32.h"
#include "PokemonBDSP/Programs/RngManipulation/PokemonBDSP_MunchlaxWatch.h"
#include "PokemonBDSP_TrainerIdSearch.h"
#include "PokemonBDSP_TrainerIdSearch_Tests.h"

namespace PokemonAutomation{
namespace NintendoSwitch{
namespace PokemonBDSP{

using Pokemon::Xorshift128State;


namespace{


//  The same state as in the tests of SID Search, and two of its IDs from there.
const Xorshift128State STATE(0xC9B47572, 0xA33E9DD3, 0x233B508B, 0x67023DE1);

std::string id_text(uint32_t id){
    return shown_id_to_string(id);
}


class Test_Kinds : public UnitTest{
public:
    Test_Kinds()
        : UnitTest("PokemonBDSP::TrainerIdSearch - Kinds")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            uint32_t id;
            bool same, straight, palindrome, two;
        };
        const Case CASES[] = {
            {     0, true,  false, true,  true},
            {777777, true,  false, true,  true},
            {123456, false, true,  false, false},
            { 12345, false, true,  false, false},
            {987654, false, true,  false, false},
            {543210, false, true,  false, false},
            {890123, false, false, false, false},
            {123321, false, false, true,  false},
            { 10010, false, false, true,  true},
            {122121, false, false, false, true},
            {999990, false, false, false, true},
            {112233, false, false, false, false},
            {123457, false, false, false, false},
        };
        for (const Case& item : CASES){
            if (is_same_digits(item.id) != item.same || is_straight(item.id) != item.straight
                || is_palindrome(item.id) != item.palindrome || is_two_digits(item.id) != item.two
            ){
                return "Wrong kind: " + id_text(item.id);
            }
        }
        return true;
    }
};


class Test_Counts : public UnitTest{
public:
    Test_Counts()
        : UnitTest("PokemonBDSP::TrainerIdSearch - Counts")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TrainerIdWishes same;
        same.same_digits = true;
        TrainerIdWishes straights;
        straights.straights = true;
        TrainerIdWishes palindromes;
        palindromes.palindromes = true;
        TrainerIdWishes two_digits;
        two_digits.two_digits = true;
        TrainerIdWishes below;
        below.below_1000 = true;
        TrainerIdWishes numbers;
        numbers.numbers = {42, 123456, 42};
        TrainerIdWishes all = numbers;
        all.same_digits = all.straights = all.palindromes = all.two_digits = all.below_1000 = true;

        struct Case{
            const TrainerIdWishes& wishes;
            size_t count;
        };
        //  Two digits: 10 with one digit, and for each of 45 pairs 2^6 - 2.
        //  All of them: a straight is none of the others, but some are in more than one kind.
        for (const Case& item : {
            Case{TrainerIdWishes(), 0},
            Case{same, 10},
            Case{straights, 10},
            Case{palindromes, 1000},
            Case{two_digits, 10 + 45 * 62},
            Case{below, 1000},
            Case{numbers, 2},
        }){
            const size_t count = WantedTrainerIds(item.wishes).count();
            if (count != item.count){
                return std::to_string(count) + " instead of " + std::to_string(item.count);
            }
        }

        const WantedTrainerIds wanted(all);
        size_t count = 0;
        for (uint32_t id = 0; id < SHOWN_ID_COUNT; id++){
            const std::string text = id_text(id);
            const std::set<char> digits(text.begin(), text.end());
            const bool expected =
                std::string("0123456789").find(text) != std::string::npos ||
                std::string("9876543210").find(text) != std::string::npos ||
                std::equal(text.begin(), text.end(), text.rbegin()) ||
                digits.size() <= 2 || text.substr(0, 3) == "000";
            if (wanted.wants(id) != expected){
                return "Wrong: " + text;
            }
            count += expected;
        }
        if (wanted.count() != count){
            return "All kinds: " + std::to_string(wanted.count()) + " instead of " + std::to_string(count);
        }
        return !wanted.wants(SHOWN_ID_COUNT) && !wanted.wants(4294967295);
    }
};


class Test_ParseNumbers : public UnitTest{
public:
    Test_ParseNumbers()
        : UnitTest("PokemonBDSP::TrainerIdSearch - ParseNumbers")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        struct Case{
            const char* text;
            std::vector<uint32_t> ids;
        };
        const Case CASES[] = {
            {"", {}},
            {" , ", {}},
            {"123456", {123456}},
            {"000042,777777", {42, 777777}},
            {" 123456, 000042;\n999999 ", {123456, 42, 999999}},
        };
        for (const Case& item : CASES){
            const std::optional<std::vector<uint32_t>> ids = parse_shown_ids(item.text);
            if (!ids || *ids != item.ids){
                return std::string("Not read: ") + item.text;
            }
        }
        for (const char* text : {"42", "777 777", "1234567", "123456, abc", "12345x", "123,456"}){
            if (parse_shown_ids(text)){
                return std::string("Read: ") + text;
            }
        }
        return true;
    }
};


class Test_FindTarget : public UnitTest{
public:
    Test_FindTarget()
        : UnitTest("PokemonBDSP::TrainerIdSearch - FindTarget")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        MunchlaxTimeline timeline(STATE);

        //  Known from the tests of SID Search: 470060 at 137, TID 29612, SID 6568.
        TrainerIdWishes one;
        one.numbers = {470060};
        const WantedTrainerIds wanted_one(one);
        std::optional<TrainerIdTarget> target = find_trainer_id(timeline, wanted_one, {0, 0}, 0, 500);
        if (!target || target->advance != 137 || target->blink != 136 || target->id.tid() != 29612 || target->id.sid() != 6568){
            return "470060 must be made after blink 136.";
        }
        target = find_trainer_id(timeline, wanted_one, {5, 0}, 0, 500);
        if (!target || target->advance != 137 || target->blink != 131){
            return "With a correction of 5, 470060 must be made after blink 131.";
        }
        target = find_trainer_id(timeline, wanted_one, {-2, 0}, 0, 500);
        if (!target || target->advance != 137 || target->blink != 138){
            return "With a correction of -2, 470060 must be made after blink 138.";
        }
        if (find_trainer_id(timeline, wanted_one, {0, 0}, 137, 500) || find_trainer_id(timeline, wanted_one, {0, 0}, 0, 135)){
            return "Found 470060 where it is not.";
        }
        const double gap = timeline.gap_after(136);
        if (!find_trainer_id(timeline, wanted_one, {0, gap - 0.01}, 0, 500) || find_trainer_id(timeline, wanted_one, {0, gap + 0.01}, 0, 500)){
            return "The pause after the blink is not looked at.";
        }
        if (std::abs(timeline.seconds_at(137) - timeline.seconds_at(136) - gap) > 1e-6){
            return "The pause and the times of the blinks are not the same.";
        }

        //  Many at once must be what SID Finder's own search says.
        TrainerIdWishes many;
        many.palindromes = true;
        many.two_digits = true;
        const WantedTrainerIds wanted_many(many);
        std::set<uint32_t> shown;
        for (uint32_t id = 0; id < SHOWN_ID_COUNT; id++){
            if (wanted_many.wants(id)){
                shown.insert(id);
            }
        }
        size_t found = 0;
        uint64_t next_blink = 0;
        for (const SidMatch& match : search_sids(STATE, shown, 5000)){
            //  The first number is the one of blink 0 itself.
            if (match.advances < 1){
                continue;
            }
            target = find_trainer_id(timeline, wanted_many, {0, 0}, next_blink, 5000);
            if (!target || (int64_t)target->advance != match.advances || target->id.full != match.id.full){
                return "Not the same as SID Search at " + std::to_string(match.advances) + ".";
            }
            next_blink = target->blink + 1;
            found++;
        }
        if (found < 5){
            return "Too few to compare: " + std::to_string(found);
        }

        if (next_advances_correction(0, 137, 140) != 3 || next_advances_correction(3, 137, 136) != 2 || next_advances_correction(-1, 137, 137) != -1){
            return "Wrong correction.";
        }
        return true;
    }
};


class Test_Averages : public UnitTest{
public:
    Test_Averages()
        : UnitTest("PokemonBDSP::TrainerIdSearch - Averages")
    {}
    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const double advance = munchlax_seconds_per_advance();
        if (std::abs(advance - 7.785) > 1e-9){
            return "Seconds per advance: " + std::to_string(advance);
        }
        if (munchlax_gap_share(0) != 1 || munchlax_gap_share(20) != 0 || std::abs(munchlax_gap_share(7.785) - 0.5) > 1e-9){
            return "Wrong share of the pauses.";
        }

        //  By adding everything up.
        const double chance = 0.1;
        const uint64_t wait = 5;
        double found = 0;
        double distance = 0;
        double none = 1;
        for (uint64_t c = 1; c <= wait; c++){
            found += none * chance;
            distance += none * chance * (double)c;
            none *= 1 - chance;
        }
        const double expected = 100 / found + distance / found * advance;
        const double seconds = average_search_seconds(chance, wait, 100);
        if (std::abs(seconds - expected) > 1e-6){
            return std::to_string(seconds) + " instead of " + std::to_string(expected);
        }

        //  The best longest wait is better than a shorter and a longer one.
        for (double rare : {1e-6, 2e-5, 1e-3, 1e-2}){
            const uint64_t best = best_longest_wait(rare, 720);
            const double at_best = average_search_seconds(rare, best, 720);
            if (at_best > average_search_seconds(rare, best * 4 / 5, 720) || at_best > average_search_seconds(rare, best * 5 / 4, 720)){
                return "Not the best longest wait: " + std::to_string(best);
            }
            if (at_best > advance / rare + 720){
                return "Beginning again must not be slower than waiting.";
            }
        }
        return true;
    }
};


//  Munchlax in the intro, written apart from the code that is tested.
class SimulatedIntro{
public:
    SimulatedIntro(uint32_t seed, size_t extra_numbers)
        : m_extra_numbers(extra_numbers)
        , m_noise(seed * 2654435761u + 1)
    {
        //  Any four words will do.
        for (uint32_t& word : m_words){
            word = random();
        }
        m_first_state = Xorshift128State(m_words[0], m_words[1], m_words[2], m_words[3]);
    }

    const Xorshift128State& first_state() const{ return m_first_state; }

    //  Blinks until this time, and what the program sees of them.
    void run_until(double seconds){
        while (m_next_blink <= seconds){
            const double blink = m_next_blink;
            const double part = (double)(next_number() & 0x7fffff) / 8388607.0;
            const double pause = part * 3.0 + (1 - part) * 12.0 + 0.285;
            //  The game acts on whole frames.
            m_next_blink = std::ceil((blink + pause) * 60 - 0.5) / 60;

            const double read_at = blink + 0.05 * (chance() - 0.5);
            //  The first ones are read well: the state came from them.
            if (m_blinks < 45 || chance() >= 0.03){
                m_seen.emplace_back(read_at);
            }
            if (m_blinks >= 45 && chance() < 0.02){
                m_seen.emplace_back(read_at + 1 + chance());
            }
            m_blinks++;
        }
    }
    //  Something in the game that takes numbers, such as opening the looks.
    void open_looks(double seconds){
        run_until(seconds);
        for (size_t c = 0; c < m_extra_numbers; c++){
            next_number();
        }
    }
    uint32_t make_id(double seconds){
        run_until(seconds);
        m_id_number = m_numbers;
        const uint32_t number = next_number();
        return (uint32_t)(number % 0xffffffffu + 0x80000000u);
    }

    //  The blinks that the program saw from one time until another.
    std::vector<double> seen(double from, double until) const{
        std::vector<double> ret;
        for (double blink : m_seen){
            if (from <= blink && blink <= until){
                ret.emplace_back(blink);
            }
        }
        return ret;
    }
    //  Which number made the ID.
    uint64_t id_number() const{ return m_id_number; }

private:
    uint32_t next_number(){
        const uint32_t t = m_words[0] ^ (m_words[0] << 11);
        m_words[0] = m_words[1];
        m_words[1] = m_words[2];
        m_words[2] = m_words[3];
        m_words[3] = m_words[3] ^ (m_words[3] >> 19) ^ t ^ (t >> 8);
        m_numbers++;
        return m_words[3];
    }
    uint32_t random(){
        m_noise = m_noise * 1664525 + 1013904223;
        return m_noise ^ (m_noise >> 15);
    }
    double chance(){ return random() / 4294967296.0; }

private:
    size_t m_extra_numbers;
    uint32_t m_noise;
    uint32_t m_words[4]{};
    Xorshift128State m_first_state;
    double m_next_blink = 4.5;
    uint64_t m_blinks = 0;
    uint64_t m_numbers = 0;
    uint64_t m_id_number = 0;
    std::vector<double> m_seen;
};


class Test_SimulatedIntro : public UnitTest{
public:
    Test_SimulatedIntro()
        : UnitTest("PokemonBDSP::TrainerIdSearch - SimulatedIntro")
    {}

    //  Does what the program does. Returns an empty text if the ID is the one that was aimed at.
    //  "after_pick" is how many seconds after picking the look the game makes the ID.
    //  "aimed" and "made" are the numbers of the RNG, as SID Finder counts them.
    static std::string play(
        const WantedTrainerIds& wanted, uint32_t seed, size_t extra_numbers, int32_t correction,
        double after_pick,
        uint64_t& aimed, uint64_t& made
    ){
        const double AFTER_BLINK = 0.6;
        const double OPEN_LOOKS = 1.5;
        SimulatedIntro intro(seed, extra_numbers);

        double now = 480;
        intro.run_until(now);
        MunchlaxTracker tracker(intro.first_state());
        if (!tracker.start(intro.seen(0, now))){
            return "The blinks don't fit the state";
        }
        const std::optional<TrainerIdTarget> target = find_trainer_id(
            tracker.timeline(), wanted, {correction, AFTER_BLINK + OPEN_LOOKS + after_pick + 0.4},
            tracker.last_blink() + 2, tracker.last_blink() + 20000
        );
        if (!target){
            return "No target";
        }

        double press = 0;
        while (true){
            intro.run_until(now);
            tracker.update(intro.seen(now - 130, now));
            if (tracker.lost(now)){
                return "Lost at " + std::to_string(now);
            }
            press = tracker.expected_seconds(target->blink) + AFTER_BLINK;
            if (press - now <= 0.3){
                break;
            }
            now += press - now > 15 ? 1.0 : 0.1;
        }
        intro.open_looks(press);
        const uint32_t id = intro.make_id(press + OPEN_LOOKS + after_pick);
        aimed = target->advance;
        made = intro.id_number();
        return id == target->id.full ? "" : "ID " + id_text(id % 1000000) + " instead of " + id_text(target->id.shown());
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        TrainerIdWishes wishes;
        wishes.palindromes = true;
        wishes.two_digits = true;
        const WantedTrainerIds wanted(wishes);

        for (uint32_t seed = 1; seed <= 40; seed++){
            const std::string name = "Seed " + std::to_string(seed) + ": ";
            uint64_t aimed = 0;
            uint64_t made = 0;
            std::string error = play(wanted, seed, 0, 0, 0.1, aimed, made);
            if (!error.empty()){
                return name + error;
            }
            if (aimed != made){
                return name + "aimed at " + std::to_string(aimed) + ", made at " + std::to_string(made);
            }

            //  The game makes the ID at Yes after the name instead.
            error = play(wanted, seed, 0, 0, 5.6, aimed, made);
            if (!error.empty() || aimed != made){
                return name + "Yes after the name: " + error;
            }

            //  Opening the looks takes three numbers, which the program does not know yet.
            error = play(wanted, seed, 3, 0, 0.1, aimed, made);
            if (error.empty() || made != aimed + 3){
                return name + "the ID must be three too late.";
            }
            const int64_t correction = next_advances_correction(0, aimed, (int64_t)made);
            error = play(wanted, seed, 3, (int32_t)correction, 0.1, aimed, made);
            if (!error.empty()){
                return name + "corrected by " + std::to_string(correction) + ": " + error;
            }
        }
        return true;
    }
};


class Test_IntroText : public UnitTest{
public:
    Test_IntroText()
        : UnitTest("PokemonBDSP::TrainerIdSearch - IntroText")
    {}

    static void fill(ImageRGB32& image, size_t x, size_t y, size_t width, size_t height, uint32_t color){
        for (size_t r = y; r < y + height; r++){
            for (size_t c = x; c < x + width; c++){
                image.pixel(c, r) = color;
            }
        }
    }
    //  Rowan's text box, with black blocks for the letters.
    static ImageRGB32 draw(size_t letters, size_t spacing, bool arrow, uint32_t background){
        ImageRGB32 image(1920, 1080);
        image.fill(background);
        fill(image, 360, 875, 1245, 180, 0xff303838);
        fill(image, 366, 882, 1233, 166, 0xff90a4ac);
        fill(image, 398, 882, 1142, 166, 0xffffffff);
        for (size_t c = 0; c < letters; c++){
            fill(image, 440 + c * spacing, 910 + (c * 7) % 13, spacing / 2, 40 - (c * 5) % 17, 0xff000000);
        }
        if (arrow){
            fill(image, 1566, 1008, 24, 16, 0xffffffff);
            fill(image, 1566, 1024, 24, 6, 0xff303838);
        }
        return image;
    }

    virtual UnitTestResult run(Logger&, CancellableScope&) const override{
        const ImageRGB32 last = draw(24, 34, false, 0xff8aa8d8);
        const ImageRGB32 text = read_intro_text(last);
        if (!text){
            return "The text box is not found.";
        }
        if (read_intro_text(ImageRGB32()) || eye_crop_similarity(text, ImageRGB32()) != -1){
            return "Read a text without a picture.";
        }
        ImageRGB32 no_box(1920, 1080);
        no_box.fill(0xff8aa8d8);
        if (read_intro_text(no_box)){
            return "Read a text without a box.";
        }
        if (!is_same_intro_text(text, read_intro_text(draw(24, 34, false, 0xffd8c0e8)))){
            return "The same text with another background is not the same.";
        }
        for (const ImageRGB32& other : {draw(0, 34, false, 0xff8aa8d8), draw(12, 34, false, 0xff8aa8d8), draw(24, 30, true, 0xff8aa8d8)}){
            if (is_same_intro_text(text, read_intro_text(other))){
                return "Another text is the same.";
            }
        }
        if (intro_text_has_arrow(last) || !intro_text_has_arrow(draw(24, 34, true, 0xff8aa8d8))){
            return "The arrow is not read.";
        }
        return true;
    }
};


}  //  namespace


void add_tests_TrainerIdSearch(UnitTestDatabase& database){
    database.add<Test_Kinds>();
    database.add<Test_Counts>();
    database.add<Test_ParseNumbers>();
    database.add<Test_FindTarget>();
    database.add<Test_Averages>();
    database.add<Test_SimulatedIntro>();
    database.add<Test_IntroText>();
}


}
}
}
